# FASE ADICIONAL 3 — estabilidad, el pitido del Delay y la captura del fallo

`v2.42.3` sobre `v2.42.2`. Bump incremental; no se abre la 3.0 y no se toca ningún dato, preset ni proyecto.
Todas las medidas son de host (`tests/hostsim.c`, el mismo `fx.c`, `voice.c` y `seq.c` que compila el firmware).
Lo que solo puede decir una unidad se declara NOT MEASURED al final.

## 1. El pitido del Delay: causa, no síntoma

Dos causas, las dos medidas.

**a. El bucle podía tener ganancia mayor que uno.** `dly_fb()` (`firmware/src/fx.c`) mapeaba FEEDBK 0..120 a
0 .. 37 660 en Q15: **desde 100 el repetidor volvía más fuerte de lo que entró**, a propósito, y el bucle lo
sostenía saturando en `dly_sat()`. Con el filtro TONE resonante dentro del mismo bucle (su pico en el corte es
~unidad y el estado Chamberlin se pasa unos puntos en los ajustes extremos), el bus se convertía en un oscilador:
FEEDBK por encima de 100, una nota, y un tono fijo se quedaba en la línea para siempre, en el techo del saturador.

Corrección: `DLY_FB_MAX = 32 000` (0.977 de la unidad). El carácter se conserva — 100 en el mando sigue siendo
una cola enorme (60 dB abajo en ~250 repeticiones a una negra) — pero **siempre termina**.

**b. Nada borraba la línea.** `fx_preset_flush()` limpia todas las líneas cortas menos la del delay: 128 KB dentro
de un bloque cuesta más que el bloque, y el propio código lo decía como límite honesto. Ahora la línea se borra
**en 64 rebanadas de 1 KB, una por bloque** (~46 ms) con la salida del delay en silencio mientras dura: ningún
memset largo, ningún bloque pasado de tiempo, y el tono desaparece antes de sonar el preset nuevo. Se dispara:

- al apagar el efecto (MIX 0), para que volver a encenderlo sea un efecto limpio;
- al cambiar de preset **solo si el bucle está sonando** (`fx_dly_flush_if_ringing()`, umbral `DLY_GUARD/4`), para
  no cortar la cola normal de otra pista (el issue #106, que ya tenía su propia prueba y se comprueba aquí también).

**c. Y un guardia por si algo más amplifica.** Un seguidor de pico sobre la señal que alimenta la realimentación
(ataque 1/4, caída 1/512) y, por encima de `DLY_GUARD = 22 000`, la ganancia del bloque se divide por cuánto se ha
pasado el bucle: por debajo del guardia no cambia **nada** (cada delay normal es bit a bit el de antes) y por encima
converge al guardia en vez de trepar al saturador.

Medido (`tests/delay_stability_test.c`, 10 comprobaciones, todas PASS):

| | |
|---|---|
| ganancia máxima del bucle para FEEDBK 0..127 | **32 000 / 32767** (unidad 32 768) |
| FEEDBK 120 tras un golpe fuerte, 2.2 s después | **264** (antes: un tono fijo en el techo) |
| FEEDBK 100 tras 23 ms / 0.9 s | 20 186 / 19 662 → sigue sonando y termina |
| entrada continua a FEEDBK 120 | nivel del bucle **5 656**, guardia 22 000 |
| cambio de preset con el bucle sonando | el delay responde **0** después |
| MIX 0 → MIX 127 | **0**: no queda tono viejo |
| cola normal + `fx_dly_flush_if_ringing` | **8 999**: la cola de otra pista sobrevive (#106) |

## 2. La pantalla roja: más información, sin coste

El registro de fallo ya traía vector, PC, RETS, EMU, DBG, SP, pila usada, boot, uptime y reset, y una segunda
página con la traza ETM. Faltaba lo único que convierte un fallo "aleatorio" en reproducible: **qué se acababa de
pedir**. `core.h` lleva ahora un anillo de 8 códigos de un byte (`dbg_evt_ring`, 36 B de `.bss`, un contador y un
byte por evento, sin bloqueo), escrito en las transiciones que el informe señala:

- `PST` cambio de preset (`apply_preset_to`), `ENG` cambio de motor (`set_engine_of`),
- `FX` cambio de modelo del chorus (`fx.ct_ty`), `VOI` voz robada (`voice_start`),
- `SCR` cambio de página (bucle principal), `TRA` arranque del transporte (`seq_start`).

La segunda página de la pantalla roja imprime `EVT <contador>` y las cuatro últimas en tres letras; el comando
`crash` de la consola imprime las mismas cuatro. La pantalla roja no se oculta, no se desactiva ninguna protección y
no hay reinicios silenciosos nuevos: el fallo sigue terminando en reset, con más datos.

## 3. Estrés (tests/stress_test.c)

Escenarios del encargo, como audio real:

| caso | resultado |
|---|---|
| NTRK 4 y 5, 11 y **12 voces** a la vez, cambios de preset/motor/FX **bajo el secuenciador**, batería, transporte parado y arrancado | PASS: ninguna voz fuera del pool, salida dentro de 16 bits, `fx_bad` nunca puesto, bucle del delay bajo su guardia |
| FEEDBK alto con cambios de preset debajo y luego silencio | PASS: no se fija, decae (`fx_vu[4]` 83 tras 0.65 s) |
| delay encendido/apagado 200 veces | PASS: sin tono residual (nivel 2, pico 14) |
| pantalla roja real, watchdog, DMA y reloj de audio | **NOT MEASURED** (necesitan la AC791N; el host no puede) |

ASan/UBSan sobre el test de estrés: **0 errores de memoria**. UBSan sí señala desbordamientos enteros con signo
**preexistentes** en aritmética fija de motores (`dsp.c`, `eng_lofi.c`, `eng_phase.c`, `eng_analog.c`,
`eng_formant.c`): son el idioma de saturación del DSP, no de esta fase, y no se tocan aquí porque cambiarían el
sonido. Queda declarado.

## 4. Lo que costó (AC791N build, `build.sh --release 2.42.3`; no es una medida del FM-1)

| | v2.42.2 | v2.42.3 | |
|---|---|---|---|
| imagen | 581 284 B (3 022 libres) | **581 824 B (2 482 libres)** | +540 B |
| RAM `.data+.bss` | 89 492 B de 98 304 | 89 524 B de 98 304 | +32 B |
| XIP código | 463 332 B | **463 804 B** | +472 B |
| XIP constantes | 113 160 B | 113 228 B | +68 B |

`app.ld`: RAMTEXT sube 512 B (`0x01C733A0` → `0x01C735A0`, longitud `0x3460` → `0x3260`); la guarda en
`0x01C76800` no se mueve y la ventana de llamada vuelve a 8 388 B de los 8 192 exigidos.

## 5. Regresión de lo que ya existía

- `dly_echo_test` (tren de ecos del FX>DLY), `pops_test` (19 escenarios sin discontinuidad), `chorus_rate_test`:
  **PASS** con los cambios aplicados.
- Sweep de UI completo tras el bump: 216 pantallas × 22 paletas, **0 hallazgos**, 0 píxeles GREY/MONO fuera de
  neutral, 4 259 224 medidas de alineación con **0 desviaciones**; `tests/ui_pixels.txt` rebasado (versión) y
  después **3 449/3 449 idénticos**.

## 6. Pendiente real

- El crash de la pantalla roja **no tiene todavía una causa reproducida**: se ha mejorado la captura (breadcrumbs)
  y se han corrido los escenarios de estrés sin reproducirlo. Un fallo que solo aparece en la unidad sigue
  necesitando la unidad y su registro (`crash` / página 2).
- El delay conserva su carácter, pero el rango 100..120 ya no es "infinito": es una cola de minutos que decae.
  Si se quisiera un drone de verdad haría falta un modo explícito, no un exceso de ganancia.
- Los desbordamientos enteros de UBSan en los motores siguen ahí (preexistentes).
