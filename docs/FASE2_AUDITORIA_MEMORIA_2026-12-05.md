# Fase 2 — memoria, código y rendimiento: la auditoría con números

Clase de todas las cifras de este documento: **build AC791N de CI** (`target build`, artefacto
`ac791n-faecd544…`, commit `faecd544`) leído desde `build/felucca.map` y `build/felucca.dis`, y **host x86-64**
(clang `-O2`, este equipo) para los tiempos. Nada se midió en la FM-1 física.

## 1. Las ventanas, tal como salieron del enlazador

| sección | tamaño | ventana / techo | libre |
| --- | --- | --- | --- |
| `.text` (XIP) | 577 016 B | 585 728 (572 KiB de área de app) | 8 712 B |
| `.pool` | 311 456 B | 327 680 | 16 224 B (reserva 8 192) |
| `.bss` | 92 748 B | 98 304 con `.data` | 4 704 B |
| `.lowbuf` | 31 412 B | 32 768 | 1 356 B |
| `.noinit` | 15 696 B | 15 696 | 0 B (es una ventana exacta) |
| `.ram_text` | 3 792 B | — | — |
| `.c1_stacks` | 7 168 B | — | — |
| `.ramdata` | 3 728 B | — | — |
| `.data` | 852 B | — | — |

Ninguna ventana está por debajo de su reserva. XIP es la que manda: **8 712 B** libres sobre el área de la
aplicación, con el piso de publicación de 2 560 B, o sea que hay ~6 KiB de margen real para trabajo nuevo.

## 2. Dónde vive el código (los símbolos más grandes de XIP)

| bytes | símbolo |
| --- | --- |
| 30 718 | `ui_input_frame` |
| 18 474 | `fm1_main` |
| 13 276 | `draw_columns` |
| 9 702 | `gen_make` |
| 9 504 | `ed_handle` |
| 9 136 | `graph_tech` |
| 8 250 | `draw_gen_page` |
| 7 388 | `draw_layer` |
| 7 034 | `edit_param` |
| 6 778 | `part_dice` |
| 5 546 | `events_block` |
| 5 386 | `draw_graph` |
| 4 486 | `seq_step` |
| 3 954 | `graph_home_view` |
| 3 830 | `proj_import` |
| 3 740 | `mix_part_m` |
| 3 556 | `fx_run` |

El reparto dice dónde está el dinero: la **interfaz** (dibujo + entrada) es la mayor parte de XIP, no el DSP. Un
ahorro de 1 % en `ui_input_frame` da más que reescribir un motor entero.

## 3. Lo que ya se corrigió en esta ronda (con la medición que lo obligó)

| cambio | medición antes | después | clase |
| --- | --- | --- | --- |
| one-poles de LOFI en 64 bits | `lofi_byte_render` **121** instr. en lazos, presupuesto 83 (**+46 %**) | vuelta a 32 bits acotando el paso (`|d| <= 65536`) | estático del destino (`tests/target_budget.py`) |
| `svf_mode` con estado ajeno | UBSan: `2096 * 915175824` | entrada acotada a un sample (262143) | host ASan/UBSan |
| `mulq15_i` con `a = -8,7e8` | UBSan, sitio siguiente del barrido | **pendiente** | host ASan/UBSan |

La lección del primero es la que hay que recordar en toda la fase: **una corrección de comportamiento indefinido
puede costar tiempo del destino**, y la única forma de saberlo es el conteo de instrucciones del build real. El
mismo arreglo, hecho acotando el operando en vez del producto, es igual de definido y no cuesta nada.

## 4. Los instrumentos que quedaron instalados

- `tests/load_bench.c` (nuevo): costo por bloque con las cinco partes, doce voces, motor por motor, en **mono y
  polifonía**, y cada bus de efecto solo (DIST / CHORUS / DELAY / REVERB) contra una escena sin efectos.
- El artefacto `ac791n-<sha>` ahora viaja con `felucca.dis`, `felucca.map` **y `felucca.elf`**: con eso
  `tests/target_budget.py`, `tools/budget.py` y `tools/xip_audit.py` corren en cualquier checkout sobre el código
  del destino, que era la pieza que faltaba para que la fase tuviera mediciones de la clase correcta.

## 5. Estado y pendientes

- **Bloqueante del release**: el presupuesto del destino volvió a verde sólo si el build de `3bc260bf` lo confirma.
- **Barrido UBSan sin terminar**: el reproductor de estrés para en `dsp.c:13` (`mulq15_i` con un operando de
  8,7·10⁸). Hasta que la serie corra limpia, el test no entra al CI con sanitizers.
- **Sin medir todavía**, y por eso no hay cifras ni promesas: LTO y *section GC* en el enlazador del SDK (hay que
  verificar que el SDK no invalide los mapas ni la ventana de XIP), compresión de la cara S de la fuente, y el
  movimiento de tablas de RAM a flash con su costo de latencia.
- Los números de `load_bench` de esta ronda (host) son **ruidosos**: ±20 % entre corridas del mismo escenario en
  este equipo compartido (p. ej. DIST solo midió menos que "sin efectos"). Para publicar una tabla hacen falta
  bloques suficientes y más repeticiones; el instrumento está, la cifra estable todavía no.
