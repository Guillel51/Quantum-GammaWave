# Estabilidad, diez fases: el plan y dónde está

Este documento es el índice del plan de diez fases. Cada fase deja acá su estado, su evidencia y la tarea concreta
que sigue. No declara estable el hardware: ninguna prueba física se hizo en esta máquina, y la unidad FM-1 no se
tocó.

La regla del repositorio manda sobre este plan: una clase de evidencia por afirmación (HOST, CI AC791N, WASM,
unidad física), y ningún gate obligatorio en rojo se saltea para publicar. Por eso la fase 1 **no publica** una
release.

## Fase 1 — recuperación, bloqueos y base técnica (2026-12-24)

Trabajo efectivo medido: 11:10 a 13:00 (hora local), sesión única sobre la rama `measure/fase1-div`.

### Estado del repositorio, comprobado en esta sesión

| comprobación | resultado |
|---|---|
| rama de trabajo | `measure/fase1-div`, 124 commits sobre `main` |
| `main` en el origen | `393a2400`, y **ya está contenido** en la rama (`git merge-base --is-ancestor`) |
| `main` detrás de la rama | 124 commits de trabajo sin fusionar; ninguna divergencia |
| última release publicada | `v3.5.52` (2026-12-23) |
| última etiqueta git | `v3.5.36` |
| versión del árbol | `v3.5.54` (`FELUCCA_VERSION`), sin etiquetar |
| `tools/coherence_check.py` | **ok** después del cambio de esta fase (antes: 1 problema) |
| `assets` del paquete | no hay paquete de `v3.5.54` en el árbol, así que los controles de conjunto de release no corren acá |

### Cambios de esta fase

1. **`README.md` nombraba `v3.5.52` y el árbol es `v3.5.54`** (commit `f11913d7`). `coherence_check.py` fallaba por
   eso: quien leyera el README creería que el árbol es un build más viejo. El sitio y `versions.json` siguen
   nombrando 3.5.52 a propósito: nombran el paquete **publicado**, no el árbol. Corrida `coherence` `51601217046`,
   **success**; la anterior (`51599738061`, sobre `77bcb21a`) había fallado por este motivo.
2. **Las diferencias de píxeles son intencionales, no una regresión** (medido, ver abajo). Se revirtió la
   actualización local que hice antes de esta fase (commit `77bcb21a`): la lista base es la del runner.
3. **Guardia nueva para el registro de crasheo** en `tests/crash_report_test.c`: `cr_stopped` —la máscara que
   decide si el arranque abre la página roja— no tenía ninguna prueba. Ahora fija, en el mismo archivo, que la
   página se abre para el perro guardian y las tres caídas de riel (VDDIO, VCM, 1V2), y que **no** se abre para
   encendido, reset propio ni pulsación larga; además clava el valor exacto de `CR_RST_STOP` y que la máscara no
   toca los tres resets del dueño. Antes de `v3.6.1` sólo el perro guardian abría la página, y una caída de riel
   reiniciaba **en silencio**: ése es el "se reinicia de la nada sin pantalla de crasheo". La prueba corre con
   `crash_report: ok`, 0 fallas.

### Píxeles: la diferencia, medida

- 7 569 cuadros en la lista, **1 580 movidos**, 0 que falten, 0 nuevos (21 %).
- Todos los cuadros movidos son **las 26 variantes** de **61 pantallas**: la diferencia no depende de la paleta ni
  del estado, es geometría.
- Entre la lista base (`10df92e7`, corrida `51503901735`) y la cabeza hay **32 commits** y **tres** cambios de
  dibujo: el límite de fichas del *slicer* (`NTRK + 2` → `NTRK + 1`, una ficha se dibujaba fuera del panel), el
  ancho de columna del mezclador (`T6_W` 46 → 38 para que entren seis) y la leyenda de la vista que se movió de
  la fila 183 a la 140 porque los arcos de cuatro perillas la tapaban.
- **La causa mayor es la función de seis pistas** (`3f72f831`, `NPART 6`). La prueba es directa: el
  `ui_graph.c` de la lista base **no compila** contra el `core.h` actual —
  `_Static_assert(T6_X(NTRK - 1) + T6_W <= 240)` falla con `T6_W` 46 y `NTRK` 6. Es decir, entre la lista base y
  hoy el instrumento pasó de cinco pistas a seis. Las pantallas movidas son las que dibujan o cuentan pistas.
- **No se regeneró la lista a ciegas.** El re-basado se hace con `tools/ui_baseline.py fetch`, que despacha
  `c-cpp.yml` **sobre `main`** por diseño: la lista base pertenece a `main`, y esta rama todavía no está en `main`.
  Hacerlo desde acá habría dejado en el árbol una lista de otra rama. Queda como paso del día que esta rama se
  fusione.

### Crasheos y reinicios: qué está cubierto y qué no

Cubierto, con evidencia de host:

| clase | dónde | prueba |
|---|---|---|
| fallo con vector (excepción de CPU, audio, escaneo) | `fm1_vec.S` + `fm1_fault_c`, en RAMTEXT | `crash_record_test`, `isr_flash_test` |
| cuelgue (perro guardian) | bit `CR_RST_WDT`, página roja al arrancar siguiente | `crash_report_test` |
| caída de riel (VDDIO, VCM, 1V2) | `CR_RST_STOP`, página roja; antes reinicio silencioso | **prueba nueva de esta fase** |
| corte de alimentación después del fallo | registro A/B en flash (`crash_flash.c`), CRC-32 y relectura | `crash_flash_test` (10 comprobaciones) |
| bucle de arranque por fallo temprano | guarda de dos rondas y contador `crash_rounds` | `boot_order_test`, `crash_stability_test.py` |

**Clase conocida sin cobertura, dicha sin adornos:** cuando el arranque falla dos veces seguidas en sus primeros
30 s, el tercer arranque entra en el cargador (`fm1_enter_uboot`, `main.c` línea 647) **antes** de copiar el bloque
de arranque a RAM, así que en ese camino el registro no se puede guardar ni la página dibujar: se pierde el tercer
incidente y la unidad aparece como `ota-FM-1_…` sin video. Es recuperación por encima de evidencia, y es
deliberado: la alternativa es un instrumento que no arranca nunca. Fase 2 debe decidir si el registro en flash
alcanza (guardaría los dos primeros) o si hace falta un peaje antes del cargador.

### Bloqueos vivos al cerrar la fase

| bloqueo | medida | clase de evidencia |
|---|---|---|
| enlace AC791N: XIP desborda | **1 926 B** (corrida `51589262351`) | CI AC791N |
| entrada mínima, con piso `XIP_FLOOR` 2 304 | **4 230 B** | CI AC791N + `tools/memmap.py` |
| sobre la reserva recomendada 3 072 | 4 998 B | idem |
| igualar el margen publicado (4 226 B libres) | 6 152 B | idem |
| WASM / emulador público | depende del paquete, y el paquete depende del enlace: **bloqueado por XIP** | CI |
| árbol en `main` | 124 commits sin fusionar; fusionarlos hoy deja `main` con el enlace en rojo | decisión, no defecto |
| etiquetas | `v3.5.52`, `.53` y `.54` no tienen etiqueta; `release_due.py` lo dice | HOST |
| suite de host | ver el cierre de la fase, abajo | HOST |

No se movió ningún tope ni presupuesto para hacer pasar un control, y no se publicó nada.

### La brecha, atribuida por primera vez (medido en la corrida `51607095671`)

La misma corrida construyó las dos configuraciones del árbol, y eso parte el problema en dos:

| configuración | resultado del enlace | bytes |
|---|---|---|
| `FELUCCA_FLASH=0` (sin almacenamiento ni OTA) | **enlaza y empaqueta** | imagen 554 480 B de 584 306: **29 826 B libres** |
| `FELUCCA_FLASH=1` (el build que se publica) | **desborda** | `ld: region 'XIP' overflowed by 1926 bytes` |

Es decir: el árbol entra con 30 KB de aire **sin** el subsistema de almacenamiento y actualización, y se pasa por
1 926 B **con** él. El subsistema de almacenamiento y OTA cuesta del orden de **31,7 KB de XIP**, y el margen que
falta para el piso sale de ahí, no de las tablas ni de las pantallas.

Coste por motor en el build sin almacenamiento (la tabla que imprime `target.yml` en la misma corrida; el total
de esa tabla es 535 127 B de código):

| motor | XIP | símbolo más grande |
|---|---:|---|
| LOFI | 7 722 | `lofi_float` 2 330 |
| FM6 | 5 624 | `fm6_render` 1 912 |
| ANALOG | 4 324 | `analog_ext` 1 052 |
| DRUM | 3 562 | `dx_core` 1 320 |
| VOICE | 2 551 | `formant_render` 1 752 |
| WTABLE | 2 474 | `wt_render` 1 350 |
| NOISE | 2 474 | `noise_render` 1 666 |
| WHEEL | 2 296 | `wheel_render` 712 |
| PHASE | 1 920 | `phase_render_impl` 906 |
| ADDTV | 1 798 | `add_render` 778 |
| DIGITAL | 0 | retirado, reservado |
| (resto) | 500 382 en 2 778 símbolos | — |

El mismo build de destino avisa de 23 variables locales sin usar (`ui_graph.c`: `BW`, `base`, `col`, `k`, `span`;
`ui_draw.c`: `j`). El compilador ya las descarta: son **0 B** y se limpian como higiene de fuente, nunca como ahorro.

### Inventario de recursos (para la fase 2)

Medido en el objeto del target: código **475 374 B** en 1 600 secciones, datos de sólo lectura **108 763 B** en
641; suma 584 309 B contra una región de 584 306 B. Las cinco funciones más grandes: `ui_input_frame` 20 036,
`fm1_main` 17 892, `draw_columns` 10 784, `gen_make` 9 746, `ed_handle` 9 468. Detalle y palancas ya descartadas
en `docs/DIETA_XIP_INVENTARIO_2026-12-24.md`.

### Siguiente tarea concreta (fase 2)

Sacar **4 230 B** de XIP sin quitar funciones, con la brecha ya atribuida: el exceso vive en el build **con**
almacenamiento y OTA, y no en los motores ni en las tablas. Orden de trabajo, cada paso medido en el ELF del
target (`target.yml` sobre la rama) y con la suite de host verde:

1. **`storage.c` + `ota` + `console`**: 31,7 KB entre las dos configuraciones. Buscar allí los caminos que sólo
   existen para el modo desarrollo (comandos de consola que no se publican, rutas de recuperación dobles) antes de
   tocar el camino caliente de escritura.
2. **`ui_input_frame` (20 036 B) y `ed_handle` (9 468 B)**: los dos son despachadores gigantes; el precedente es
   `draw_columns` (13 956 → 10 784).
3. **`TP` (1 524 B) y `PAGES` (1 104 B)**: pasarlos a desplazamientos de 16 bits, como los nombres de preset en
   FASE 8. El cálculo sobre las estructuras de hoy da ~600 B netos (127 entradas de 12 B y 92 de 12 B, menos el
   código de los accesos): es la última palanca de tabla, y no alcanza sola.

Nada se publica hasta que el enlace entre con el piso y la reserva recomendada.
