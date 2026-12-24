# Dieta de XIP: inventario medido y qué falta (2026-12-24)

Todo lo de abajo sale del objeto de la unidad que sube `target.yml` cuando el enlace falla
(`build/felucca.o`, artefacto `objects-*`), leído con `llvm-nm -S --print-size` y `llvm-readelf -SW`. No hay
toolchain pi32v2 en este host: la clase de esta medición es **objeto compilado por el compilador del target**, no
un ELF enlazado.

## 1. Dónde están los bytes

| qué | tamaño | secciones |
|---|---:|---:|
| código (`.text.*`) | 475 374 B | 1 600 |
| datos de solo lectura (`.rodata.*`) | 108 763 B | 641 |
| suma del objeto (código + rodata) | **584 309 B** | — |
| región XIP del área de aplicación | **584 306 B** | — |

El desborde del enlace es **1 926 B** (run `51589262351`, commit `95344af3`). Para una release hay que sumar el
piso de la región que exige `tools/resource_map.py` (`XIP floor 2 304`), y para dejar el mismo margen que la última
versión publicada (4 226 B libres) hacen falta **6 152 B**. Es 1,3 % del código.

## 2. Las 25 funciones más grandes (33,6 % del código)

| # | función | bytes | acumulado |
|---|---|---:|---:|
| 1 | `ui_input_frame` | 20 036 | 4,2 % |
| 2 | `fm1_main` | 17 892 | 7,9 % |
| 3 | `draw_columns` | 10 784 | 10,2 % |
| 4 | `gen_make` | 9 746 | 12,2 % |
| 5 | `ed_handle` | 9 468 | 14,2 % |
| 6 | `draw_layer` | 8 058 | 15,8 % |
| 7 | `draw_gen_page` | 7 708 | 17,5 % |
| 8 | `edit_param` | 7 138 | 18,9 % |
| 9 | `part_dice` | 6 852 | 20,4 % |
| 10 | `graph_tech` | 6 520 | 21,7 % |
| 11 | `gen_confirm_frame` | 5 922 | 23,0 % |
| 12 | `events_block` | 5 766 | 24,2 % |
| 13 | `draw_graph` | 5 626 | 25,3 % |
| 14 | `seq_step` | 4 496 | 26,3 % |
| 15 | `graph_home_view` | 3 920 | 27,1 % |
| 16 | `proj_import` | 3 702 | 27,9 % |
| 17 | `mix_part_m` | 3 696 | 28,6 % |
| 18 | `fx_run` | 3 540 | 29,4 % |
| 19 | `dx_run` | 3 200 | 30,1 % |
| 20 | `draw_column` | 3 138 | 30,7 % |
| 21 | `gen_drums` | 2 924 | 31,3 % |
| 22 | `graph_fx_buses` | 2 782 | 31,9 % |
| 23 | `gw_draw_system` | 2 760 | 32,5 % |
| 24 | `draw_foot` | 2 698 | 33,0 % |
| 25 | `splash_sig` | 2 626 | 33,6 % |

1 841 funciones en total. Ninguna es un cadáver: `--gc-sections` ya descarta lo que nadie llama.

## 3. Lo que ya se midió y no da más

| palanca | resultado medido |
|---|---|
| ICF (`--icf=all`) | el `ld` de JieLi no lo conoce |
| `-mllvm -mergefunc` | no existe en clang 4.0.1 (`Unknown command line argument`) |
| deduplicación de código | 318 B duplicados byte a byte en 1 600 secciones |
| tablas duplicadas en rodata | 1 088 B aparentes, **falsos positivos**: son arrays de punteros con los mismos ceros y relocalizaciones distintas |
| empaquetado LZ4 de GENRE y RECIPE | 2 352→2 226 y 1 044→886: **252 B netos**, esas tablas son numéricas y casi no comprimen |
| transposición de bytes antes de LZ4 | GENRE 1 939, RECIPE 816 (641 B en total, con un decodificador nuevo): no paga |
| relleno de alineación | 2 811 B es el **máximo teórico** (1 600 secciones de código a 2 B y 641 de rodata a 4 B); el real es ~1 300 B y el código **no puede** bajar de 2 B porque pi32v2 usa instrucciones de 16 bits |

## 4. Lo que queda por hacer, con números

El camino es código (§9 de `docs/FASE_RECURSOS_2026-12-24.md`), no tablas: no queda ninguna tabla en XIP que sea a
la vez sin punteros y compresible, y el RAM libre sobre el piso de cada ventana es 248 B (.lowbuf), 76 B (pool) y
116 B (.data+.bss), así que no entra un cuarto buffer.

Los dos trabajos con más bytes medidos, en orden:

1. **`ui_input_frame` (20 036 B) y `ed_handle` (9 468 B)**: los dos son despachadores gigantes. Si el patrón es el
   de `draw_columns` (13 956 → 10 784 al sacar las tarjetas a funciones propias), hay kilobytes ahí.
2. **`TP` (1 524 B) y `PAGES` (1 104 B)**: siguen con punteros. Pasarlos a offsets de 16 bits sobre un blob, como se
   hizo con los nombres de preset en FASE 8, es la única tabla grande que todavía puede dar XIP; su texto comprime
   cerca de 0,6.

Ninguno de los dos se hizo en este turno: los dos tocan la disposición de todas las pantallas y se verifican sólo
en el ELF del target.
