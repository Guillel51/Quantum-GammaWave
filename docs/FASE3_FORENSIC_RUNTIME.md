# FASE 3/10 — Sistema forense de runtime: qué entra, cuánto cuesta y qué no entra

Fecha: 2026-12-27. Línea 3.6.1.

Nueve capturas físicas de v3.5.100 devolvieron siempre lo mismo — WATCHDOG, `vec FFFFFFFF`, STAGE 5 DRAW, sin
marcas. Ese `5` nombra el frame entero: la página, su grafo, el framebuffer y el envío al panel.

**Lo que entró:** el hito de DRAW. **Lo que no entró, con su número:** el avance del cable (DMA/SPI) después del
loop; el snapshot por frame costó **+342 B en `fm1_main`** y dejó `core + unattributed` **130 B sobre su tope** en el
build AC791N de `4f2e909a`. Se retiró entero.

## 1. Lo implementado

### 1.1 Hitos de DRAW

`firmware/hal/fm1_crash.h` define la escala y **un word de `.noinit`** (`fm1_draw_step`, +4 B):

| valor | nombre | escritor |
|---|---|---|
| 0 | NONE | nadie (arranque, o build anterior) |
| 1 | ENTRY | sin escritor |
| 2 | PAGE | sin escritor |
| 3 | RENDERER | sin escritor |
| 4 | GRAPH | `ui_graph.c`, justo antes de `GR_TAB[k].fn(t, c)` |
| 5 | FRAMEBUF | sin escritor |
| 6 | WIRE | `lcd_blit()`, los píxeles van al panel |
| 7 | DONE | sin escritor |

**Dos escritores, no seis, y por qué.** La primera versión escribía ENTRY, PAGE, GRAPH, WIRE y DONE. El build AC791N
de `4f2e909a` dejó `ui (the rest)` en **132 908 / 132 890 (−18 B)** y `core + unattributed` en **60 830 / 60 700
(−130 B)**. Con la ventana más apretada del árbol la regla es la de siempre: entra lo que se paga. GRAPH y WIRE son
los dos que contestan la pregunta útil —¿se quedó dentro de un renderer o dentro del envío al panel?—, y quitar
ENTRY, PAGE y DONE devuelve `ui (the rest)` a donde estaba.

Escala con huecos a propósito: RENDERER y FRAMEBUF quedan definidos y sin escritor hasta que existan los bytes; el
número se lee como "se quedó entre PAGE y GRAPH". No se asumió que `graph_pop_plate` fuera el culpable.

### 1.2 Progreso del cable: escrito, medido, retirado

Se implementó `fm1_dma_n` (`.noinit`, incrementado en `lcd_sync()`, donde una transferencia **termina**, no donde un
ISR late) y un snapshot por frame en el loop (`felucca_dbg.loop_dma`). El build de `4f2e909a` lo midió: +16 B en
`lcd_sync`, +16 en `lcd_blit`, **+342 B en `fm1_main`** — la función del loop entera se realineó — y `core +
unattributed` 130 B sobre su tope. Se retiró completo. Un contador que la ventana no paga no es evidencia.

### 1.3 Nada nuevo en el protocolo

El registro sigue en **96 bytes** (`_Static_assert` intacto) y SysEx 0x14 no cambia. El hito vive en bits que un
cuelgue no usaba: `etm[3]` bit 0 ya era `in_audio`, **los bits 1-3 llevan el hito** (`prev_in_audio | (hito << 1)`),
así que un decodificador viejo que lea bit 0 obtiene la misma respuesta. El camino de **fallo** no se toca: su
`etm` es la traza y su `icfg` es `cr_pack()`; los lectores nuevos devuelven NONE para cualquier `vec` que no sea
`0xFFFFFFFF`.

### 1.4 Decoder

`tools/fm1_crash.py`:

- **Defecto corregido que esta fase destapó**: `explain()` probaba `if rec["etm"][3]:` y respondía "HANG INSIDE THE
  AUDIO ISR". Con el hito en los bits altos, un frame a mitad de página habría respondido "dentro del ISR de audio".
  Ahora prueba `& 1`.
- `hang_draw(rec)`: imprime `DRAW stopped at WIRE (milestone 6): the numbers below it in the frame finished`, y nada
  para un registro de fallo.
- `cr_hang_draw_step()` y `cr_draw_step_name()` en `firmware/src/crash_info.h` dan la misma respuesta al firmware,
  a la pantalla roja y a las pruebas.

## 2. Coste

| ventana | antes | después | clase |
|---|---|---|---|
| registro 0x14 | 96 B | 96 B | fuente |
| `.noinit` | 15 648 / 15 696 | **15 652 / 15 696** (+4: `fm1_draw_step`) | fuente |
| `ui (the rest)` | 132 888 / 132 890 | igual (los tres stores retirados) | **sin confirmar en el ELF final** |
| `core + unattributed` | 60 700 | igual (el bloque del cable retirado) | **sin confirmar en el ELF final** |

Lo medido es el build de `4f2e909a` con los cinco escritores: `ui (the rest)` −18, `core + unattributed` −130,
`graph (the pages)` 116 994 / 117 020 ok. **El ELF del commit final —con dos escritores— es el que dice si quedó en
verde, y hasta que CI lo publique no se afirma.** No hay toolchain pi32v2 en este host.

Sin locks, sin allocations, sin llamadas nuevas desde el ISR: dos stores de una constante por frame como máximo.

## 3. Pruebas

- `tests/hang_draw_test.c` (nuevo, en `tests/run_tests.sh`): 8 comprobaciones verdes en host — los 8 hitos
  sobreviven el viaje por `etm[3]`, el bit de `in_audio` no los mueve, un registro de fallo responde NONE, `icfg`
  conserva `wdt_con`, `cr_pack()` sigue leyéndose, y el ancho es 96 B.
- `tests/ui_test.c` compila y corre entero con los hitos puestos (`ui: all passed`).
- `tools/fm1_crash.py` parsea; la máscara nueva no se probó contra una unidad, porque no hay captura nueva.

**No probado:** nada en la unidad física. Sigue en v3.5.100, no contesta 0x12 y no se toca (§3 de AGENTS.md).

## 4. Compatibilidad

- Registros viejos: mismo ancho y mismos campos. Un registro de v3.5.100 tiene `etm[3]` ∈ {0,1} (solo `in_audio`),
  así que el hito lee 0 = NONE, que es la verdad: esa versión no lo escribía.
- SysEx 0x14: 96 bytes, sin CRC distinto.
- `fm1_crash.h` define `fm1_draw_step`; el firmware es una unidad de compilación (felucca.c), igual que
  `fm1_crash`, así que no hay símbolo duplicado. El emulador compila (run de `4f2e909a`, verde tras mover la
  declaración al header).

## 5. Pendientes de la fase, nombrados

- **Hitos ENTRY, PAGE, RENDERER, FRAMEBUF, DONE**: la escala existe, los escritores no. Necesitan bytes en
  `ui (the rest)`.
- **Avance del cable después del loop**: implementado y retirado por +342 B en `fm1_main`. Vuelve cuando haya una
  forma de snapshot que no realinee el loop (una palabra que ya se escriba por frame y quede libre).
- **Heartbeat propio del audio ISR**, independiente de TIMER5: hoy `emu` es ticks de TIMER5 después del latido.
- **IRQ deshabilitadas como clase**: el registro ya lleva `psr` (bit I) y las marcas `FM1_CR_IROFF`, pero no hay
  clase que lo nombre ni el decoder lo imprime.
- **Preservación completa de la excepción anterior**: `fm1_cr_prev[3]` guarda count, pc y rets; `usp`, `vec` y `core`
  del incidente anterior se pierden cuando el siguiente es un cuelgue.
- **Medición del ELF final** (XIP por módulo y POOL): la da el build de este commit en CI.
