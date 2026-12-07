# El cuadrado blanco de EDIT FILTER — 2026-12-07 (v3.3.25)

## Lo que el propietario reportó

En la página EDIT de un motor, el gráfico de FILTER mostraba **un cuadrado blanco** donde va la respuesta del
filtro. El barrido de frames no lo mostraba en ninguna parte: ninguna de sus capturas era esa página.

## Por qué el barrido no lo veía

`tests/ui_render.c` dibujaba uno o dos frames de EDIT por motor, y los dos eran **EDIT 1**. La página FILTER es
la 5/9 de ADDITIVE y la 5/10 de ANALOG, así que nunca apareció en una imagen de referencia: el defecto existió
sin que ninguna comprobación lo mirara.

Antes de tocar el gráfico se añadieron los frames que faltaban, que era el orden pedido:

- `ed_count()` / `ed_index()` / `ed_goto()` enumeran las páginas EDIT **con la regla del panel**
  (`page_visible()` sobre `PAGES[]`, familia `FAM_EDIT`), no con una lista a mano: el "k/n" que el header
  escribe es el mismo n que nombra el frame.
- El modo `--editpages [DIR]` lista y escribe el conjunto completo para mirarlo suelto.
- Esas 149 páginas (motores 0..15, entre 7 y 15 páginas cada uno) más `MASTER_1`/`MASTER_2` se escriben ahora
  **en el barrido oficial** (`build/ui_new/ppm`) y están en `tests/ui_pixels.txt`.

## El defecto, medido

`firmware/src/ui_graph.c`, `filter_pass()`: cada columna del muro se rellenaba con **una sola tinta**, la que
`heat_y()` devuelve en la fila de la curva. `heat_y()` → `heat_col(24 + (y1 - y) * 232 / (y1 - y0))` y
`heat_col()` termina en `0xFFFF`: en la fila más alta de su span la tinta es **blanca pura**.

Resultado en el frame `QUANTUM_EDIT_15_5.ppm` (ADDITIVE, FILTER 5/9): una banda de **214 × 69 px** de
(255,255,255) desde el techo del panel hasta el piso, en **10 de las 16 páginas FILTER** de todos los motores
(10 486 px blancos por frame). No era un motor: era el relleno.

## El arreglo

El muro se rellena **por filas**, no por columnas:

- cada columna deja su fila de curva en `row_y[]` (220 B estáticos);
- cada fila `r` toma su color de `FLT_HEAT(r)` = `heat_col(24 + (bot - r) * 212 / (bot - top))`, que tope en
  236 y **nunca llega al blanco** de la rampa;
- la fila se pinta como un rectángulo por cada corrida de columnas cuya curva está por encima de ella.

El muro conserva el gradiente caliente-arriba/frío-abajo que decía tener, el alto sigue mandando el color, la
pasada frontal conserva su cresta iluminada, y cuesta menos rectángulos que antes (uno por corrida y fila en
lugar de uno por columna con el alto completo).

## La prueba

Modo `--editsquare` en `tests/ui_render.c`: recorre la página FILTER de cada motor y exige del panel

1. que no haya una zona blanca sólida (una franja son miles de píxeles; la cresta son decenas),
2. que el muro siga dibujado (no se puede pasar vaciando la página),
3. que el panel no quede en blanco.

Resultado en HOST x86: **16 páginas FILTER, 0 con franja blanca**; antes, 10 486 px blancos por página.

## Clase de evidencia y pendientes

- Frames, enumeración y comprobación: **HOST x86** (`ui_render`, `ui_pixels.py`). Ninguna afirmación sobre la
  imagen AC791N ni sobre el panel físico.
- El release de firmware sigue **bloqueado**: la imagen no alcanza el piso de XIP de 2 560 B (pendiente de
  v3.3.24: empaquetar `AF_S_DATA`, 432 B, y recortar ~40 B). Este cambio suma 220 B de `.bss` y no se midió en
  el ELF de CI porque esta máquina no tiene el compilador pi32v2 (§12/§13 de `AGENTS.md`).
