# Fase independiente 1 (2026-12-26) — Arranque: qué rompía el firmware publicado y qué se corrigió

Clases de evidencia: **HOST x86-64** (pruebas que corren en esta PC), **ELF/build AC791N (CI)** y **lectura del
código**. **No hay evidencia física**: la unidad del propietario no enumera en el USB de esta PC. Nada de este
documento dice que el FM-1 arranque.

## 1. El síntoma del propietario, y qué firmware lo produce

El propietario informa: con **v3.5.79** (la última release publicada) aparece el bootsplash, la unidad se reinicia y
después no vuelve a arrancar normalmente. La unidad corre v3.5.79, **no** el árbol actual: todo lo que se describe
como "corregido" aquí no está en su unidad hasta que se publique una release nueva.

## 2. Causa 1 — el supervisor de audio juzgaba el bring-up (está en v3.5.79)

En v3.5.79 la llamada es de tres argumentos (`firmware/src/main.c:52`):

```
if (fm1_audio_sup_step(&audio_sup, fm1_audio_running(), felucca_dbg.halves)) { ... reset ... }
```

**No existía la condición de armado.** El detector empieza a contar desde el primer tick de TIMER5, y el arranque
tiene una ventana en la que ALNK0 ya está encendido (`audio_init`) y la primera mitad todavía no llegó (lecturas de
flash, el DAC asentándose, el primer bloque del motor). Si esa ventana pasa de 500 ticks, el supervisor pide un reset de
núcleo: la pantalla vuelve al splash, el arranque siguiente hace lo mismo. Con el guardián de arranque muerto (causa 2)
nada corta la repetición: la unidad se reinicia sola y no llega a HOME.

Corregido en el árbol: `fm1_audio_sup_step(..., int armed)` — antes de que el bucle dibuje su primer cuadro el
detector no mira nada y no guarda ventana; después del armado un atasco sigue reseteando, que es su razón de existir.

## 3. Causa 2 — el guardián de arranque era código muerto (está en v3.5.79)

`bootguard.h` describe: el arranque deja `pending` arriba, el bucle lo baja a los 30 s, un fallo da arranque seguro y
dos dan UBOOT. En el árbol, `firmware/src/main.c` tenía **tres** escrituras del flag y **ninguna lo subía** (líneas 308,
620, 779 de entonces: todas a 0). `bg_step()` abre con `if (!*pending) return BG_GO;`, así que contestaba BG_GO en
**todos** los arranques: ni arranque seguro, ni UBOOT, ni salida de un bucle de arranque. Una unidad que se reinicia
cada dos segundos reintenta la misma sesión rota para siempre.

Corregido: `bootguard.pending = 1;` en `fm1_cstart`, más el arranque seguro real y la salida a UBOOT con su cartel.

## 4. Causa 3 — el supervisor se armaba con una palabra de `.noinit` que nadie limpiaba

Desde v3.5.85 el armado pasaba a ser `felucca_dbg.ui_frames != 0`. Esa palabra vive en `.noinit` y **no se limpiaba
al arrancar**: en un encendido en frío valía 0 y la regla funcionaba; en **todo arranque con RAM sobreviviente** (reset
del watchdog, caída de riel, reset por software) traía el número del run anterior, así que el supervisor juzgaba el
bring-up desde el primer tick — exactamente la ventana de la causa 1. Corregido: el arranque guarda el valor en
`prev_frames` (que el registro de cuelgue ya imprimía) y pone `ui_frames = 0`.

## 5. Causa 4 — el watchdog se armaba para 8 s sobre un bring-up que no es de 8 s

`fm1_wdt_arm(0x0D)` (8 s) era la **segunda sentencia** del arranque, y el primer `fm1_wdt_feed()` está dentro del bucle
del splash. Entre los dos corren: los clears de `.bss`, pool y lowbuf, `fm1_irq_init`, la secuencia de init del panel,
las lecturas de flash, **la página de crash que sobrevive a un reset** (su retención de 2,2 s sí se alimenta), el
splash, el arranque de los motores y el arranque de audio. Un part NOR gastado o un DAC lento estiran eso, y un arranque
que pasa la ventana **se resetea a sí mismo antes de dibujar HOME**: vuelve el splash y el run siguiente empieza en el
mismo lugar.

Corregido: el arranque arma **0x0F (32 s, el máximo del chip)** y el bucle arma **0x0D (8 s)** en su primera línea, que
es el contrato que cada etapa del bucle ya alimenta.

## 6. Causa 5 — un reset intencional contaba como fallo, y un fallo tardío no contaba

Con el guardián armado en cada arranque, un reset pedido dentro de los primeros 30 s (salida a UBOOT del bucle, commit
de la actualización) se contaba como arranque fallido. Y al revés: una falla o un cuelgue **después** de los 30 s dejaba
`pending` en 0 y el arranque siguiente restauraba la sesión que acababa de caer.

Corregido: `bg_intentional()` en `bootguard.h` y los dos caminos intencionales lo usan; el camino de falla arma
`pending = 1` antes de resetear; y un reset **ambiente** (`CR_RST_AMBIENT`: watchdog, VDDIO bajo, VCM, 1V2) lo arma en
`fm1_cstart`, porque un reset que nadie pidió es un arranque fallido.

## 7. Archivos modificados en esta fase

| archivo | cambio |
|---|---|
| `firmware/src/bootguard.h` | `bg_intentional()`: el reset pedido no cuenta como fallo |
| `firmware/src/main.c` | `pending = 1` al armar el run; arma el guardián en un reset ambiente; el camino de falla lo arma antes de resetear; `prev_frames` + `ui_frames = 0`; watchdog 32 s en el arranque y 8 s desde el bucle |
| `firmware/src/ota_hw.c` | el commit de la actualización limpia el guardián con `bg_intentional()` (y su include, que faltaba) |
| `firmware/hal/fm1_audio_sup.h` | `armed`: el supervisor no adjudica el bring-up (era la forma de v3.5.79) |
| `tests/bootguard_test.c` | casos 8 y 9: reset intencional y falla tardía |
| `tests/crash_stability_test.py` | guardas del arranque, del armado, del reset intencional y de la ventana del watchdog |
| `tests/irq_priority_test.py` | TIMER5 sobre ALNK0, un nibble por fuente, contador de máscara seguro |

## 8. Pruebas ejecutadas (HOST, esta PC)

| prueba | resultado |
|---|---|
| `tests/bootguard_test.c` | 119 comprobaciones, 0 fallidas |
| `tests/crash_stability_test.py` | verde, con las guardas nuevas |
| `tests/audio_sup_test.c` | 55 628 comprobaciones, 0 fallidas |
| `tests/irq_priority_test.py` | verde; probado por mutación (prioridad de TIMER5 a 2 → falla nombrando la regla) |
| `tests/blocking_waits_test.py` | verde |
| mutación de la ventana del watchdog (0x0F → 0x0D en el arranque) | el test falla nombrando las dos reglas |

No corridas: la suite host completa (necesita el runner y ~40 min), el build AC791N de este último cambio, y cualquier
prueba física.

## 8 bis. Cómo se publicó: v3.5.92 rota, v3.5.93 limpia (2026-12-26)

v3.5.92 (`2e59c6bd`) debía llevar sólo la regla del guardián (riel registrado pero no contado). Los seis archivos de los
clamps de audio de la rama `wip/clamps` viajaron con el commit, y dos gates lo dijeron antes que ninguna persona:

- **build AC791N**: `engines` 28 458 de 28 300 (−158) y `voice + mod` 15 408 de 15 400 (−8), dos módulos sobre su tope;
- **emulador**: *a key sounds (peak 0.006) FAIL* — una tecla apagada, porque la cota de la entrada del SVF de la voz
  (±150 000) es el rango interno del filtro en `eng_analog`, y en `voice.c` la señal entra a escala de muestra.

v3.5.93 (`2ca35303`) devuelve esos seis archivos al estado de v3.5.91 y conserva la regla del guardián. Medido en CI:
`target build` verde, `emulator` verde, `coherence` verde, y los márgenes de todas las ventanas dentro de su tope
(`core + unattributed` 60 648/60 700, `engines` 28 268/28 300, `fx + slicer` 26 342/26 500, `voice + mod` 15 366/15 400,
imagen 580 976 B).

Lección para la próxima vez que alguien aplique los clamps: dos ramas abiertas en el mismo clon hacen que un commit
de `main` se lleve archivos que no eran suyos. Los clamps viven en `wip/clamps` con su diagnóstico, y no vuelven a
`main` hasta que el build AC791N los acepte y el emulador diga que la tecla suena.

## 9. Pendientes que necesitan la unidad

1. Ciclo de arranque repetido (10 encendidos) y comprobar que llega a HOME cada vez.
2. Cuelgue provocado dentro de los primeros 30 s: el arranque siguiente debe salir en defaults, y el segundo debe
   entrar en UBOOT con su cartel.
3. Sesión corrupta: la unidad debe arrancar en defaults, no en bucle.
4. Confirmar el reset cause que la página imprime en cada uno de los tres casos.
5. Confirmar que el periodo de 32 s del arranque no lo corta nada y que el bucle vuelve a 8 s.
6. Que el watchdog no borre la página de crash (hoy: 3,5 s de página contra 8 s de watchdog, y ambas alimentadas).
