# FASE 2 — el camino de idle: TIMER5, el feed del watchdog y los heartbeats

Fecha: 2026-12-23. Version: v3.5.44. Clase de evidencia: **lectura de fuentes + aritmetica sobre constantes del
arbol (HOST)** y **build AC791N** para los bytes. No hay unidad fisica: nada de esto se afirma del hardware.

## 1. Como late el equipo, leido en el arbol

| pieza | fuente | periodo |
|---|---|---|
| TIMER5, IRQ 63, prio 4 | `hal/fm1_timer.h`, `fm1_timer5_irq` en `main.c` | 10 kHz (PRD 600, OSC/4) |
| contador de ms | `t5_ms_account`, desde TIMER4 de 24 MHz | 1 ms |
| escaneo de teclas y LEDs | `t5_key_scan` → `fm1_input_tick` | un renglon por tick |
| audio | ALNK0, IRQ 11, prio 3 (TIMER5 anida dentro) | bloque de 32 muestras |
| heartbeats del loop | `felucca_dbg.loop_ms`, `loop_halves`, `halves`, `timer_irqs` | una vez por frame |
| watchdog | `fm1_wdt_arm(0x0D)` en `fm1_cstart`, `fm1_wdt_feed()` en el loop | ventana de **8 s**, modo reset |

El watchdog se arma como **primera cosa del arranque** y el unico feed antes del loop principal era el del
**tope** de ese loop (`main.c`, `fm1_wdt_feed();` junto a los heartbeats).

## 2. Lo que se midio: el arranque no estaba alimentado

Constantes reales del arbol:

| dato | valor | fuente |
|---|---|---|
| `SPL_WRITE` + `SPL_HOLD` (splash FULL) | 2 500 + 2 000 = **4 500 ms** | `ui_draw.c` |
| tope del loop del splash | `span/4 + 400` frames de 4 ms = **6 100 ms** | `main.c` |
| ventana del watchdog | **8 000 ms** | `fm1_sys.h` (`t = 0xA 1 s .. 0xF 32 s`) |

Con una ventana de 8 s y un tramo de 6,1 s **sin un solo feed**, al arranque le quedaban **menos de 1,9 s** para
todo lo demas: init de LCD, init de audio, autosave del proyecto, la cinta de TAKES, los dados de la sesion y el
dibujo de cada frame (un `splash_write` completo por frame). Un NOR gastado que tarde en leer, o un frame lento,
cruza la ventana: el equipo **se resetea solo**, con la pantalla en el splash y sin que nadie toque nada, y a la
segunda vez el boot-guard lo manda a UBOOT. Ese es el reporte "se reinicia sin interaccion".

## 3. El arreglo (v3.5.44)

Un `fm1_wdt_feed()` por frame, al tope del loop del splash, antes de correr la etapa de flash de ese frame. El
total deja de importar: la cota pasa a ser **un frame mas una etapa de flash**, no el arranque entero. Cuesta una
llamada en el modulo `core + unattributed`, que tenia 38 B libres.

## 4. La segunda causa del camino de idle, ya arreglada en esta fase

El contador de interrupciones (`hal/fm1_irq.h`, v3.5.40): `on()` y `restore()` lo cambiaban fuera de la mascara,
una interrupcion anidada perdia la actualizacion, el contador no llegaba a cero y las interrupciones quedaban
apagadas **para siempre**. Con IRQ apagadas el audio para, el contador de ms deja de avanzar y el loop sigue
girando: un equipo mudo con el loop vivo, o un reset de watchdog sin causa visible. Ahora es `volatile`, toda
actualizacion va tras `cli`, el incremento satura y `restore` tiene techo.

## 5. Pruebas

- `tests/boot_order_test.py` (nuevo bloque, corre en HOST): el arranque arma `0x0D`; el loop del splash alimenta
  antes de correr su etapa; y la aritmetica se verifica contra las constantes leidas de `ui_draw.c`
  — imprime `watchdog 8 000 ms; splash span 4 500 ms; loop bound 6 100 ms` y falla si el splash o su loop pasan
  la ventana.
- `tests/irq_guard_test.py` `counter_is_race_safe()`: el contador, sus tres defectos y su techo.
- `tests/crash_stability_test.py`: el registro de hang, los heartbeats y la pagina.

## 6. Lo que esto no prueba

No hay unidad fisica. Esta version **no** demuestra que los reinicios aleatorios terminen: demuestra que el
arranque ya no puede cruzar la ventana del watchdog por su propio largo, y deja el registro listo (`loop_ms`,
`loop_halves`, `halves`, `stage`, `page`) para que la proxima captura diga si el que se colgo fue el loop y en que
paso. Un bloqueo dentro de una sola etapa de flash sigue siendo un reset legitimo del watchdog: eso es un fallo
real y el registro lo nombra.
