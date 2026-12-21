# Ventanas críticas al 2026-12-21 (medido en el ELF del corredor)

Clase de evidencia: `[ELF]` del `target build` de `d3388dd9` (artefacto `ac791n-d3388dd9…`, leído con
`tools/budget.py`, `llvm-nm` y el desensamblado que viaja con la imagen). Nada de esto es una medición de la unidad.

## Estado de las ventanas

| ventana | usado | tope | libre |
|---|---|---|---|
| ui (the rest) | 132 790 | 132 800 | **10** |
| libc | 330 | 334 | **4** |
| engines | 28 254 | 28 300 | **46** |
| usb + midi | 4 152 | 4 204 | **52** |
| NOINIT | 15 616 | 15 696 | **80** |
| storage + ota | 19 480 | 19 600 | **120** |
| core + unattributed | 60 268 | 60 400 | **132** |
| fx + slicer | 26 322 | 26 500 | 178 |
| voice + mod | 15 222 | 15 400 | 178 |
| graph (the pages) | 116 816 | 117 000 | 184 |
| graph + sequencer | 66 738 | 67 200 | 462 |

Recordatorio que ya costó un rojo del host: el tope por módulo cuenta **sólo funciones**. Las constantes
(`PAGES[]`, los BLOB) no se cargan a ningún módulo; viven en el total de XIP, que tenía 3 808 B libres (medido
en el mismo run: 581 920 de 585 728).

## Dónde están los bytes de `ui (the rest)` (389 funciones, 132 864 B con la atribución de este árbol)

| bytes | función | archivo |
|---|---|---|
| 21 386 | `ui_input_frame` | ui_input.c |
| 10 764 | `draw_columns` | ui_draw.c |
| 9 346 | `ed_handle` | editor.c |
| 7 948 | `draw_layer` | ui_layer.c |
| 7 024 | `edit_param` | ui_input.c |
| 6 828 | `part_dice` | ui_input.c |
| 5 924 | `gen_confirm_frame` | ui_input.c |
| 3 102 | `draw_column` | ui_draw.c |
| 2 622 | `splash_sig` | ui_draw.c |
| 2 506 | `draw_menu` | ui_menu.c |
| 2 234 | `draw_foot` | ui_draw.c |
| 2 042 | `confirm_yes` | ui_input.c |
| 1 898 | `draw_head` | ui_draw.c |
| 1 880 | `cv_rrect` | gfx.c |

Suma de las catorce: 84 000 B.

## Lo que se descartó con la medición, no con una corazonada

- **`--icf=all`**: el enlazador pi32v2 no lo conoce (`tools/build.py:341` ya lo documenta).
- **`-flto`**: medido peor en esta misma ventana (`tools/build.py:51`).
- **Funciones gemelas**: `tools/xip_audit.py` compara flujos normalizados y da **0 B** recuperables; no hay dos
  funciones idénticas en la imagen.
- **Ventanas compartidas dentro del módulo**: el análisis de `build/felucca.dis` (ventanas de 6-7 instrucciones
  entre funciones distintas, 228 encontradas) da prólogos del compilador, no bloques de fuente que se puedan
  extraer a un helper: los pares son `lock_id`/`select_engine`, `preset_favorite`/`rec_clearable`,
  `draw_head`/`layer_btn`, `cv_free_text`/`cv_text_fit_bold`. Extraerlos en C no cambia el prólogo.
- **Código muerto**: de las funciones del módulo, sólo tres no tienen llamada directa en el desensamblado y las
  tres están referenciadas por dirección: `voice_env` (contexto de `gw_plot`), `wt_chrq_samp` (lo mismo) y
  `gfx_panel_forget` (llamada débil desde `lcd.c`, `gfx.c:529`). No son 114 B recuperables; son 0.

## El siguiente candidato, y por qué no está hecho

`ui_input_frame` (21 386 B) y `draw_columns` (10 764 B) son despachos grandes: el camino para bajarlos es
tabla + un cuerpo, que mueve cientos de bytes de **función** a **constantes**. Eso libera la ventana `ui (the
rest)` y gasta XIP total (3 808 B libres), que es el intercambio que este repositorio ya declaró para
LOWBUF/POOL/RAM. Necesita una sesión propia porque el desensamblado AC791N sólo se obtiene por CI: cada intento
cuesta un `target build`, y reescribir un despacho de 21 KB sin poder medir antes de empujar es exactamente lo
que la política llama una conjetura.
