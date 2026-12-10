# UI: el pop-up del MIXER, el recorte de partículas y el baseline de píxeles (2026-12-10)

Clases de cada número, según `AGENTS.md` §4: **HOST x86** es `ui_render`/`ui_test` compilados con clang en Windows;
**AC791N** es el ELF que escribe `target.yml` con el `pi32v2` de JieLi. No hay unidad física en este entorno.

## 1. El pop-up de preset dejaba tinta sobre el MIXER — resuelto

`ui_render --regions` caso A dibuja el MIXER de QUANTUM, abre el pop-up del preset, lo cierra y compara el panel
con el frame de antes.

- Causa: **dos ventanas**. `graph_preset_pop_in_panel` (ui_graph.c) pinta la tarjeta con edad `< 1500 ms`, pero
  `ui_draw` cerraba en `>= 1700u` y la lista de filas tapadas usaba el mismo 1700. Entre 1500 y 1700 ms la tarjeta
  ya no se pintaba y el código seguía creyendo que estaba arriba: `draw_columns` se saltaba sus cinco filas
  («nada cambió en esta») y el nombre del preset quedaba sobre la zona dB.
- Arreglo: una sola ventana, la 1.5 s que el propio comentario del campo (`ui.c`: «non-blocking 1.5s popup timer»)
  declara. Los tres sitios leen 1500.
- Medido (**HOST**), `c6eef623`/`6eef623d`, binario compilado de este árbol:

```
A. pop-up de preset sobre el MIXER (QUANTUM, cinco columnas)
  el pop-up: 17888 px escritos
  el pop-up, un frame después y sin cambios: 0 px escritos
  al cerrarse: 28060 px escritos
  panel del MIXER (Y_GRAPH .. +H_GRAPH)           0 px distintos      (antes 17 850)
  la caja del pop-up (16..224 x 96..182)          0 px distintos
  la zona dB de las columnas (y 118..148)         0 px distintos
  la cabecera (no la toca)                        0 px distintos
  el frame entero, forzado: 52828 px escritos
R=0
```

No se tocó ningún golden: el cambio es de temporización y el frame de referencia es el mismo de antes.

## 2. El sondeo de partículas pedía una forma que ya no existe — resuelto

`tests/particle_bounds_test.py` exigía un **cuerpo** llamado `gw_ring_clip`. En la unificación de `gw_ring` esa
función pasó a la macro `#define gw_ring_clip(...) gw_ring(..., sys_line)`, así que el chequeo no podía pasar
nunca. El sondeo ahora comprueba la propiedad y no el nombre:

- la macro nombra `sys_line`, y `gw_ring` llama a la primitiva que recibe (no a una fija);
- `sys_line` descarta el segmento si **cualquiera** de sus dos extremos cae fuera del cuadrado de la bahía;
- `sys_pset` y `sys_rect` toman el mismo recorte;
- el cuadrado sale de la bahía dibujada (`sys_x0 = (int16_t)(x0 + 1)`), no de una constante del cuerpo.

Resultado (**HOST**): `particles: 0 failed checks`.

## 3. `ui_fonts.h` difiere entre Windows y Linux: finales de línea — resuelto

`tools/gen_aa_font.py` escribía con `Path.write_text(...)` sin `newline=`, que usa el separador del sistema: el
mismo generador producía **CRLF** aquí y **LF** en CI. Medido (**HOST**): el contenido es idéntico byte a byte
salvo el salto (`sed 's/\r$//' build/gen/ui_fonts.h | md5sum` = el del archivo recién generado), y dos corridas
seguidas dan el mismo md5. El generador ahora escribe `newline="\n"` y el archivo sale `C source, ASCII text`
sin CRLF.

La misma falta estaba en `gen_aa_icons.py`, `gen_aa_keycaps.py`, `gen_fm6_patches.py`, `gen_lz4_tables.py`,
`gen_tables.py`, `gen_uac_fir.py`, `gen_gw_signature.py`, `build.py` (`loader.dis`) y el `release/SHA256SUMS`
del empaquetado — este último es el que más dolía, porque sus hashes se leen en otra máquina. Todos escriben LF.

**El baseline no se toca desde aquí.** `tests/ui_pixels.txt` se re-basa solo desde el artefacto `ui-pixels` de un
`workflow_dispatch` de `c-cpp.yml`, que es la máquina de referencia; este host no reproduce sus frames.

## 4. Estado de los pendientes medidos

| Qué | Cómo | Resultado |
|---|---|---|
| Pop-up del MIXER | `ui_render --regions` (**HOST**) | 0 px fuera del frame de antes; `R=0` |
| Partículas | `tests/particle_bounds_test.py` (**HOST**) | 0 fallos (antes 1) |
| Generadores | dos corridas + `file` (**HOST**) | LF, contenido idéntico |
| `engine_size_test.py` (helpers inlinados) | `python3 tests/engine_size_test.py` | all passed |
| `resources_test.py` (ventanas y snapshot) | `python3 tests/resources_test.py` | 14 checks, 0 FAILED |
| `xip_gate.py` | `python3 tests/xip_gate.py` | ok, `.text` +0 B |
| SYNC (`graph_sync`) | barrido completo (**HOST**) | 7505 cuadros idénticos, 0 lint (commit `cee03d45`) |

## 5. Números del ELF de AC791N de este árbol (build `58b8f5fe`)

Del job «AC791N build + memory budgets + manifest» de `target.yml`. Son los **actuales**; los de fases anteriores
quedan como históricos y no se mezclan con estos:

```
XIP code 469308 B, constants 105264 B       image 577272 B of 584306 B (7034 B free)
RAM 94080 / 98304   POOL 311200 / 320512   LOWBUF 29144 / 32768   NOINIT 15696 / 15696
reach 9776 B;  RAM code 3940 of 5988
ui (the rest)      131986 / 132800  +814 ok
graph (the pages)  116098 / 117000  +902 ok
core + unatt.       60392 /  60400    +8 ok
storage + ota       19600 /  19600     0 ok
usb + midi           4224 /   4204   -20 FAIL
```

`usb + midi` sigue 20 B por encima de su cap y es el único módulo en rojo. Candidatos sin medir: los prólogos
repetidos de `sie_rd`/`sie_wr` en `usb.c`.
