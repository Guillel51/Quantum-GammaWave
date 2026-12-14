# XIP de las páginas de EDIT: tres intentos, dos quedan

Clase de evidencia: **build AC791N** (`target.yml`, `budget.py` sobre el ELF recién enlazado). La única medición de
píxeles es **HOST x86** (`tests/ui_render.c --editpages`, 149 cuadros). Ninguna cifra es del emulador ni de la unidad.

## Punto de partida

`main` en `3ce8f11e`, del artefacto `ac791n-3ce8f11e`:

| Módulo | Usado | Tope | Margen |
|---|---:|---:|---:|
| `ui (the rest)` | 132 680 | 132 800 | +120 |
| `graph (the pages)` | 116 392 | 117 000 | +608 |

Imagen 579 220 B de 585 728; **6 508 libres** en el área de la app.

## Los tres intentos, cada uno en su rama y su run

| intento | qué cambia | `ui (the rest)` | `graph (the pages)` | imagen | resultado |
|---|---|---:|---:|---:|---|
| `measure/valcol` (run 49278003542) | `VAL` deja de ser macro: `val_col()` en `ui.c` | 132 680 → **130 438** (−2 242) | 116 392 | 577 060 (−2 160) | **se queda** |
| `measure/p127` (run 49277998889) | `p127()` para el recorte 0..127 de un knob, 47 sitios | 132 606 (−74) | 116 392 → **116 240** (−152) | 579 076 (−144) | **se queda** |
| `measure/ratio` (run 49278854563) | `RATIO` deja de ser macro: `ratio_1000()` | 132 680 → **132 942** (+262) | 116 378 | 579 540 (+320) | **se descarta** |

Por qué `VAL` ahorra y `RATIO` no: `VAL` era `(c) == ui.hot_col && ui.hot_t ? T_ACCENT : T_THEME`, cinco
instrucciones copiadas en 115 cartas (93 de ellas en las cartas de EDIT de `ui_draw.c` y `ui_layer.c`); una llamada
de un argumento las reemplaza. `RATIO` era una división que la ISA hace en una instrucción (`r0 = r0 / r1 (s)`):
la macro costaba menos que pasar dos argumentos por una llamada, y el helper puso `ui` 142 B sobre su tope.

## Lo que se junta

Rama `measure/combo`, run del commit `0c5c4c38`:

| Módulo | Antes | Después | Margen |
|---|---:|---:|---:|
| `ui (the rest)` | 132 680 | **130 438** | +2 362 (era +120) |
| `graph (the pages)` | 116 392 | **116 240** | +760 (era +608) |
| `usb + midi` | 4 180 | 4 180 | +24, sin tocar |
| `fx + slicer` | 26 422 | 26 422 | +78, sin tocar |

Imagen 579 220 → **576 900 B** (−2 320); XIP libre 6 508 → **8 828 B**. Es la primera vez en esta línea que el
área de la app queda por encima de la banda ideal de 8 192 B sin tocar las ventanas de RAM.

## Los píxeles no se movieron (HOST)

`./build/ui_render.exe --editpages` dibuja las 149 páginas de EDIT de los diez motores. Se corrió sobre `main`
(`3ce8f11e`) y sobre la rama del conjunto, con el mismo clang y los mismos ajustes, y se compararon los md5 de los
149 `.ppm`: **idénticos**. Los tres cambios son aritmética y color ya calculados, sin geometría nueva.

## Lo que se probó antes y no se repite

- `grid_ctx`, `grid_map`, `ep1_put`/`cv_corner4`, el disco del MASTER sobre `knob_arc` (docs/FASE_INTEGRAL).
- `ratio_1000()` (esta fase, run 49278854563): +262 B en `ui`, sobre su tope.
- El árbol no tiene funciones ni tablas duplicables: `xip_audit` sobre el ELF de `3ce8f11e` da **0 B** en funciones
  duplicadas y una sola ventana de constantes de 64 B (`N_FM6_PATCH` / `N_BYTE`); `xip_blocks` no encuentra
  bloques repetidos fuera de los stubs de fallo; no hay funciones ni constantes globales sin referencia.

## 6. Margen para la fase 2: `draw_columns` lee una vez (v3.4.29, 2026-12-14)

`draw_columns` (11 164 B, el tercer dibujante del árbol por tamaño) probaba la página 38 veces y nombraba la pista
27 veces, y cada uso volvía a llamar a `cur_page()` (`page_over ? page_over : &PAGES[ui.page]`) o a
`TSEL` (`&trk[song.sel]`, con el índice de un arreglo de 2 008 B por pista). Un dibujo no navega: ni `ui.page`,
ni `page_over`, ni `song.sel` cambian entre la entrada y la salida de la función. Los dos punteros se leen al entrar.

| | ui (the rest) | imagen |
|---|---:|---:|
| baseline `1cb0dc2e` | 130 438 | 576 900 |
| `b03d9ce6`: la página una vez (38 sitios) | 130 240 (**−198**) | 576 702 |
| `419979db`: la pista una vez (27 sitios) | **130 094** (**−344** en total) | **576 564** (−336) |

Medido en el ELF de CI: run 49291457679 (`b03d9ce6`) y 49293889531 (`419979db`), `budget.json` del artefacto
`resources-<sha>`, clase AC791N. Los gates del build quedaron verdes, incluido el margen por módulo: el tope de
`ui (the rest)` es 132 800, así que pasan de **2 362 B a 2 706 B** de margen. Píxeles: 149 frames de EDIT
byte a byte idénticos al baseline (HOST x86, `ui_render --editpages`).
