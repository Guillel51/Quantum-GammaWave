# El disco de 1,5 s del MASTER: tres versiones medidas en el ELF de CI

Clase de evidencia: **build AC791N** (`target.yml`, `budget.py` y `margin_gate.py` sobre el ELF recién
enlazado). Ninguna cifra de aquí es de host, de emulador ni de la unidad física.

## Qué es el disco

El pot MASTER de la FM-1 no tiene knob en pantalla. Cuando su nivel cambia —lo lee `master_poll()` y lo
escribe KNOB 4—, la página del panel lo muestra 1,5 s en la esquina inferior derecha. Vive en
`graph (the pages)` (`firmware/src/ui_graph.c`), porque pinta en el lienzo del panel que `draw_graph()`
manda una vez por fila.

## Las tres versiones y lo que costaron

| versión | cómo dibuja el arco | graph | ui (the rest) | usb + midi | resultado |
|---|---|---|---|---|---|
| tabla `MASTER_ARC[114]` + lazo de 57 `cv_rect` (run de `fd110c7e`) | 57 puntos propios | 116 284 → 116 822 (+178) | 132 748 → **132 946** (+198) | 4 204 → 4 216 (+12) | **rojo**: ui 146 B bajo su tope, usb 12 B sobre el suyo |
| `knob_arc` (el anillo de KNOB 1..3) + un `cv_rrect` de placa (run 49220709173) | reuso del anillo de la página | 116 284 → **116 936** (+652) | 132 642 → 132 700 (+58) | 4 180 → 4 216 (+36) | **rojo**: usb 12 B sobre su tope, `voice + mod` +36 |
| árbol de hoy (revertida, run 49219118948) | — | 116 284 | 132 642 | 4 180 | verde |

## Por qué reusar el anillo no abarata

`knob_arc()` es `static` en `ui_graph.c` y ya tiene dos llamadores (los knobs de MIXER). El compilador la
**copia dentro de cada llamador**, así que una tercera llamada no comparte el cuerpo: trae su lazo de
`s × s` con la tabla de 289 B de ángulos. El disco con tabla propia costaba 178 B; con el anillo reusado,
652. La copia de la tabla de puntos (`MASTER_ARC`, 114 B) era lo barato.

## Lo que además se movió sin ser del disco

En las dos versiones rojas, `usb + midi` creció 36 B y `voice + mod` 36 B, y en la primera también
`gfx.c` (`cv_rrect` +48, `palette_set` +48, `ramp` +10), `menu_tabs` +18 y `draw_column` +28. Ninguno de
esos símbolos dibuja el disco: es el inliner global del archivo moviéndose cuando una función nueva entra
en `ui_graph.c`. Por eso una medición de «sólo el disco» no existe: se mide el árbol entero.

## Estado que deja

`main` vuelve al árbol medido en el run 49219118948: `ui (the rest)` 132 642 / 132 800 (+158),
`graph (the pages)` 116 284 / 117 000 (+716), `usb + midi` 4 180 / 4 204 (+24). Ningún tope ni piso se
movió.

## Lo que el disco necesita para entrar

- `usb + midi` tiene 24 B libres y en la primera medición pidió 12: entra. En las dos versiones rojas
  pidió 36, y 36 > 24.
- `ui (the rest)` tiene 158 B y en las dos versiones perdió 58: entra, aunque queda en 100.
- `graph (the pages)` tiene 716 B y el disco con tabla pidió 178: entra. Con `knob_arc` pidió 652 y deja
  64 B, que no es margen para el resto de las actualizaciones.

La versión con tabla, medida en el árbol de hoy con sus 198 B de `ui`: 132 642 + 198 = **132 840**, 40 B
sobre el tope de 132 800. `graph` (116 462 de 117 000) y `usb + midi` (4 192 de 4 204) sí entran. Es decir:
faltan esos 40 B en `ui (the rest)`, y son los mismos 40 que se buscaron sin éxito en los intentos de
`grid_ctx` y de `grid_map`. Con los 40 libres, la versión con tabla es la que hay que medir de nuevo antes
de darla por buena: es la más barata de las dos (178 B contra 652).
