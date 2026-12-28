# FASE 2/4 — Watchdog espontáneo: qué dice la captura de v3.6.0, qué estaba roto y qué se corrigió

Fecha: 2026-12-27/28. Firmware de la unidad: **v3.6.0** (mismo build verificado en la Fase 1: el `.fwsc` local y el
publicado son el mismo, SHA-256 `268c3ecc…`). Correcciones en **v3.6.5**.

## 1. La captura, campo por campo, contra el código que los escribe

`main.c` escribe el registro de un cuelgue en el arranque siguiente, desde las migas que dejó el run muerto:

| palabra | viene de | la foto |
|---|---|---|
| `vec` | 0xFFFFFFFF, "hubo cuelgue y no se tomó vector" | `VEC FFFFFFFF NO VECTOR` |
| `etm[0]` | `felucca_dbg.loop_ms` — uptime del **último latido** del bucle | `LOOP 69916ms` = 0x1111C |
| `etm[1]` | `felucca_dbg.loop_halves` — mitades de audio que el bucle había visto | — |
| `etm[2]` | `felucca_dbg.halves` — mitades en el momento del reset | — |
| `etm[3]` | `felucca_dbg.prev_in_audio` — el reset cayó dentro de la ISR de audio | 0 |
| `emu` | `timer_irqs − loop_t5`: ticks de TIMER5 **después** del último latido | `0000000E` = 14 |
| `dbg` | `fm1_c1_beat`: pasadas del bucle de core 1 | `00000000` |
| `stage`,`page` | `felucca_dbg.prev_stage`, `prev_page` | `CORE 0 PAGE 0` |

Lo que la pantalla imprime y lo que eso significa:

| fila | campo | lectura |
|---|---|---|
| `LOOP 69916ms` | `etm[0]` | el bucle latió por última vez a los 69,916 s de uptime |
| `AUD+0 TOGETHER` | `etm[2] − etm[1]` = 0, `etm[3]` = 0 | **no** se renderizó ninguna mitad después de ese latido: el audio no sobrevivió al bucle. La marca `IN ISR` no aparece porque `etm[3]` es 0 |
| `TR 00011110 / 000394EB / 000394EB / 00000000` | `etm[0..3]` | página 2 imprime **los mismos cuatro words**. `TR[0]` y `LOOP` son el mismo dato |
| `PV 11 00000000` | `fm1_cr_prev[0]`, `[1]` | el incidente anterior fue el número 11 y su `pc` era 0: el anterior también fue un cuelgue |
| `EMU 0000000E DBG 00000000` | `emu`, `dbg` | 14 ticks de reloj, 1,4 ms; beat de core 1 = 0 |
| `STK 0 ENG 0 AUD 20` | `stk_used`, bits de `icfg` | `icfg` en un cuelgue es `(wdt_con & 0xFF) << 8 | pe << 16` con `pe` el EMU del registro anterior: **no** son cifras de audio de este incidente |
| `GR 0 H0 L0` | `gx`, que un cuelgue llena con el `dbg` del registro anterior | no es el grafo dibujado |

### Los 12 ms entre `LOOP` y `TR[0]`

No existen. Las dos filas imprimen `etm[0]` (`ui_dxb_crash.c`: `af(b, "LOOP ", c->etm[0], …)` y
`af(b, "TR ", c->etm[i], …)`), así que un mismo word no puede dar 69 916 y 69 904: 0x1111C frente a 0x11110 es el
último dígito (C leído como 0). Se deja anotado, no se "corrige": no hay desfase de muestreo que arreglar.

## 2. Los ~70 s no son un plazo

`LOOP` es el uptime del último latido, no una cuenta atrás. El watchdog que reseteó la unidad es el del bucle,
`fm1_wdt_arm(0x0D)` = 8 s, y la unidad se quedó muda justo después de ese latido: el reset llegó 8 s más tarde.
Los tres cuelgues de v3.5.100 (LOOP 176 984 / 176 565 / 169 165 ms) y este (69 916) son el mismo hecho a distintas
horas de uptime: no hay contador de 70 s ni ciclo de 2^n que buscar. Es la razón por la que la fase no encuentra
"el plazo": no existe, y buscarlo habría inventado una causa.

## 3. La familia: el reloj murió con el bucle

`emu = 14` dice que TIMER5 —un reloj independiente, interrupción 63— dio **14 ticks (1,4 ms)** después del último
latido del bucle. Si la interrupción siguiera viva los 8 s del watchdog, `emu` valdría ~80 000. Sumado a
`AUD+0 TOGETHER` (la ISR de audio tampoco avanzó), el cuadro es: **bucle, TIMER5 y audio se detuvieron dentro de
1,4 ms**, y `DBG 0x00000000` no muestra ningún error del unit de debug (no fue un fetch ni una escritura inválida).

Eso deja dos familias que una foto no puede separar:

1. interrupciones enmascaradas y un camino que no las devuelve (el bucle se quedó dentro de una sección crítica);
2. el chip entero detenido (reloj o alimentación), donde tampoco corre nada.

Y la captura **no podía decir cuál**: `FM1_CR_IROFF` sólo lo levantaba `fl_enter()` (la ventana de flash). Un
cuelgue con el mask puesto en cualquier otro sitio no dejaba marca, y éste no muestra `/XIP` ni `/IRQ`.
**Ese era el defecto de instrumentación**, y se corrigió (§4).

## 4. Los dos testigos que estaban mudos por construcción

1. **`fm1_c1_beat` estaba en `.bss`.** El único lector del contador es el arranque que escribe el registro de
   cuelgue, y ese arranque ya ha limpiado `.bss` con crt0. Por eso **todo** registro de cuelgue lleva
   `DBG 00000000`, hubiera core 1 girando o estuviera aparcado: el campo que existe para responder eso no podía
   responderlo. Ahora vive en `.noinit` (4 B), el arranque lo lee antes de limpiarlo y lo pone a 0 después del
   bloque del registro.
2. **La marca de interrupciones no se ponía fuera del flash**, y la corrección **no se pudo entregar por bytes**.
   Se escribió y se midió: el read-modify-write del mask, inlineado en cada sitio de `fm1_irq_off/save`, puso la
   imagen por encima de dos gates duros del build de destino (`per-module XIP caps and the memory reserves` y
   `el margen de cada ventana`). Se revirtió, y el motivo queda escrito en `firmware/hal/fm1_irq.h`. El testigo
   barato es el contador mismo: `fm1_irq_depth` ya es el número de la sección más externa, y el arranque puede
   leerlo si el contador vive en `.noinit` — cero instrucciones en el camino del mask. Queda como el paso
   siguiente, con su coste ya conocido: 1 byte de `.noinit` y la limpieza en el arranque, más el ajuste de los
   tres tests que hoy exigen la declaración exacta del contador.

## 5. La clasificación que leía mal 14 ticks

`cr_stop_class()` (y su gemelo `tools/fm1_crash.py`) usaba `emu != 0` como "el reloj sigue vivo". Con
`emu = 14` eso decía **LOOP SPIN**, es decir "el tick siguió corriendo dentro de la misma iteración", justo
lo contrario de lo que el propio testigo dice. Ahora el umbral es `CR_HANG_CLOCK_ALIVE = 1000` ticks (100 ms):
por encima, el reloj sobrevivió al bucle (LOOP SPIN / AUDIO DEAD); por debajo, el reloj murió con el bucle y lo
único que queda es el beat de core 1 (CORE 1 ONLY / CPU GONE). La captura de la unidad pasa de LOOP SPIN a
**CPU GONE**, que es la lectura que sus datos sostienen.

## 6. Cambios

| archivo | cambio | por qué |
|---|---|---|
| `firmware/src/crash_info.h` | `CR_HANG_CLOCK_ALIVE`, `cr_stop_class()` con el umbral | 14 ticks no son un reloj que sobrevivió 8 s |
| `tools/fm1_crash.py` | la misma regla y el mismo número | el decodificador no puede contradecir al firmware |
| `firmware/src/audio.c` | `fm1_c1_beat` en `.noinit` | el testigo de core 1 llegaba siempre 0 |
| `firmware/src/main.c` | `fm1_c1_beat = 0` después del registro | este run cuenta lo suyo |
| `firmware/hal/fm1_irq.h` | el mask pone y quita `FM1_CR_IROFF` — **escrito, medido y revertido**: el build de destino lo pasó de dos caps. El motivo y el camino barato (contador en `.noinit`) quedan en el archivo | un cuelgue enmascarado debe poder decir `/IRQ` sin gastar un cap |

## 7. Pruebas

- `tests/hang_capture_test.c` (nuevo, host, 11 comprobaciones): la captura real de v3.6.0; `AUD+0 TOGETHER`;
  `emu = 14` **no** es un reloj vivo; la clase es CPU GONE; con core 1 vivo es CORE 1 ONLY; 80 000 ticks son
  LOOP SPIN / AUDIO DEAD; dos testigos a cero son NOT DETERMINED; la frontera 999/1000.
- `tests/watchdog_marks_test.py` (nuevo, host): `fm1_c1_beat` en `.noinit` y limpiado **después** del registro,
  y el pin a 255 del bloque de fault. La parte de `/IRQ` se retiró con la corrección que la motivaba.
- `tests/diag_class_test.c`: los casos "tick vivo" pasan a un emu realista (80 000) y se añaden los tres de la
  frontera. La regla se actualizó a la forma nueva; no se debilitó ninguna comprobación.
- Verdes en host: `irq_guard`, `irq_priority`, `xip_off`, `crash_stability`, `ram_fault`, `flash_marks`,
  `crash_tool_layout`, `hang_capture`, `watchdog_marks`, `diag_class`.

## 8. Recursos

| ventana | antes (v3.6.4) | ahora | clase |
|---|---|---|---|
| `.noinit` | 15 652 / 15 696 (44 libres) | 15 656 / 15 696 (40 libres) | medido en el ELF de CI |
| `.bss` | 87 8xx | −4 B (el beat salió de ahí) | `budget.py` sobre el ELF |
| `.text` / `.ram_text` | — | pendiente del build de este commit | CI |

## 9. Lo que falta, y el dato exacto que lo cierra

La causa raíz del cuelgue **no está demostrada**: la captura no distingue "mask puesto" de "chip detenido", y la
marca `/IRQ` en el mask no se entregó por bytes. El paso siguiente es el contador de profundidad en `.noinit`
(coste conocido: 1 byte y la limpieza en el arranque); con eso la próxima captura dirá:

- `/IRQ` presente → un camino se quedó en una sección crítica; el siguiente paso es el mapa de secciones y el
  catálogo de `fm1_irq_off/save` del camino de DRAW.
- `/IRQ` ausente y `dbg` con valor → core 1 seguía vivo y core 0 se detuvo sin máscara: reloj o alimentación.
- `/IRQ` ausente y `dbg` = 0 → nada de core 0 ni de core 1 corrió.

Ningún cuelgue se arregló por ampliar un timeout ni por resetear más seguido, y el watchdog sigue en 8 s.
