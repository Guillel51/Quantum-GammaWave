# FASE 3/10 — Sistema forense de runtime: qué entra, cuánto cuesta y qué falta

Fecha: 2026-12-27. Línea 3.6.1.

Contexto: nueve capturas físicas de v3.5.100 devolvieron siempre lo mismo — WATCHDOG, STAGE 5 DRAW, sin marcas.
Ese `5` nombra el frame entero: la página, su grafo, el framebuffer y el cable. La fase 3 agrega las tres cosas
que faltaban para que la próxima foto diga algo nuevo: **en qué hito de DRAW se detuvo**, **si el cable siguió
moviéndose después del loop** y **cuántos bloques alcanzó a mandar**.

## 1. Lo implementado

### 1.1 Hitos de DRAW, en el código que los dibuja

`firmware/hal/fm1_crash.h` define la escala y **un solo word de `.noinit`** (`fm1_draw_step`):

| valor | nombre | quién lo escribe |
|---|---|---|
| 0 | NONE | nadie (arranque) |
| 1 | ENTRY | `ui_draw()` primera línea |
| 2 | PAGE | `ui_draw_page()` entrada: la página ya está elegida |
| 3 | RENDERER | reservado (los bandas dibujan dentro de PAGE → GRAPH) |
| 4 | GRAPH | `ui_graph.c`: justo antes de `GR_TAB[k].fn(t, c)`, junto al dispatch que ya existía |
| 5 | FRAMEBUF | reservado |
| 6 | WIRE | `lcd_blit()`: los píxeles van al panel |
| 7 | DONE | fin de `ui_draw()`, después de `scr_shown()` |

Seis stores de una constante por frame como máximo, ninguno por píxel ni por iteración. RENDERER y FRAMEBUF
quedan en la escala y sin escritor **a propósito**: cada store cuesta XIP y todavía no hay una ubicación que no
sea arbitraria; el número intermedio se lee como "se quedó entre PAGE y GRAPH", que es lo que la captura necesita.
No se asumió que `graph_pop_plate` fuera el culpable, y el hito lo va a decir.

### 1.2 Progreso real del cable (DMA/SPI)

`firmware/src/lcd.c`: `fm1_dma_n` (`.noinit`) se incrementa en `lcd_sync()`, que es el punto exacto donde una
transferencia **termina**. No es un latido del ISR: es el contador de bloques que el motor completó. El loop guarda
su valor al escribir el latido (`felucca_dbg.loop_dma`, +4 B) y el arranque pone la diferencia en el byte bajo de
`icfg` del registro de cuelgue, saturada a 255.

### 1.3 Nada nuevo en el protocolo

El registro sigue en **96 bytes** (`_Static_assert` intacto) y SysEx 0x14 no cambia. Los dos datos nuevos viven en
bits que un cuelgue no usaba:

- `etm[3]` bit 0 ya era `in_audio`; **los bits 1-3 llevan el hito** (`prev_in_audio | (hito << 1)`). Un decodificador
  viejo que lea bit 0 obtiene la misma respuesta.
- `icfg` byte bajo: libre en un cuelgue (bits 8-15 son `wdt_con`, 16-23 el EMU del registro reemplazado). Ahora
  lleva los bloques del cable.
- El camino de **fallo** no se toca: su `icfg` sigue siendo `cr_pack()` y su `etm` la traza. Los lectores nuevos
  devuelven 0/NONE para cualquier registro cuyo `vec` no sea `0xFFFFFFFF`.

### 1.4 Decoder

`tools/fm1_crash.py`:

- **Corregido un defecto que esta fase destapó**: `explain()` probaba `if rec["etm"][3]:` y respondía "HANG INSIDE
  THE AUDIO ISR". Con el hito en los bits altos, un frame a mitad de página (hito 5 → `etm[3] = 10`) se habría
  leído como "dentro del ISR de audio". Ahora prueba `& 1`.
- Nuevo `hang_draw(rec)`: imprime `DRAW stopped at WIRE (milestone 6), and the panel's wire completed N blocks after
  the loop's last heartbeat`, y nada para un registro de fallo.
- `cr_hang_draw_step()` / `cr_draw_step_name()` / `cr_hang_dma_after()` en `firmware/src/crash_info.h` dan la misma
  respuesta al firmware, a la pantalla roja y a las pruebas.

## 2. Coste

| ventana | antes | después | clase |
|---|---|---|---|
| registro 0x14 | 96 B | 96 B | fuente |
| `.noinit` | 15 648 / 15 696 | **15 656 / 15 696** (+8: `fm1_draw_step`, `loop_dma`) | fuente |
| XIP, `.bss`, POOL, LOWBUF, RAMTEXT | — | **sin medir** | — |

**Lo que no se midió, y no se declara:** el ELF AC791N de este cambio (XIP, POOL, el reparto por módulo y el tiempo
de audio). Este host no tiene el toolchain pi32v2; lo produce CI. Los +8 B de `.noinit` son una suma de tipos, no
una lectura de MAP. El store por frame es un `mov` de constante a un word de `.noinit`: no hay llamadas, ni locks,
ni allocations, ni funciones XIP nuevas desde el ISR.

## 3. Pruebas

- `tests/hang_draw_test.c` (nuevo, cableado en `tests/run_tests.sh`): **10 comprobaciones verdes en host** —
  los 8 hitos sobreviven el viaje por `etm[3]`, el bit de `in_audio` no los mueve, el byte del cable se lee y se
  satura, y un registro de fallo responde NONE/0 y conserva `cr_pack()`. El ancho de 96 B se comprueba también.
- `tests/ui_test.c` compila y corre con los hitos puestos (misma cobertura de dibujo; los hitos no tocan píxeles).
- `tools/fm1_crash.py` parsea; el cambio de máscara se probó con el registro de la prueba, no contra la unidad.

**No probado:** ninguna captura física. La unidad está en v3.5.100, no contesta 0x12 y no se toca (§3 de AGENTS.md).
Las clasificaciones nuevas se verán en la próxima foto, no antes.

## 4. Compatibilidad

- Registros viejos: mismo ancho, mismos campos. Un registro de v3.5.100 tiene `etm[3]` ∈ {0,1} (solo `in_audio`),
  así que el hito lee 0 = NONE, que es la verdad: esa versión no lo escribía.
- SysEx 0x14: 96 bytes, sin campos nuevos, sin CRC distinto.
- `fm1_crash.h` ahora define `fm1_draw_step`; el firmware es una unidad de compilación (felucca.c), igual que
  `fm1_crash`, así que no hay símbolo duplicado.

## 5. Pendientes de la fase, nombrados

- **Hitos RENDERER y FRAMEBUF**: la escala existe, los escritores no. Necesitan una ubicación que se pueda defender
  y su coste en XIP medido en destino.
- **Heartbeats independientes de TIMER5 y audio ISR por separado**: hoy `emu` es ticks de TIMER5 después del latido
  y el audio se mide por medias mitades renderizadas; un latido propio del ISR de audio que no dependa de TIMER5
  sigue sin existir.
- **IRQ deshabilitadas como clase propia**: el registro ya lleva `psr` (donde vive el bit I) y las marcas
  `FM1_CR_IROFF`, pero no hay una clase que lo nombre; el decoder no la imprime todavía.
- **Preservación de la excepción anterior**: `fm1_cr_prev[3]` guarda count, pc y rets; `usp`, `vec` y `core` del
  incidente anterior se pierden si el siguiente es un cuelgue (el cuelgue reusa `early`, `gx` e `icfg`).
- **Medición en destino** del coste real (XIP y módulo) — CI lo da en el build de este commit.
