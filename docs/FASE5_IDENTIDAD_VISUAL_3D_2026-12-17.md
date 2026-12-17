# FASE 5/10 — Nueva identidad visual 3D de Quantum GammaWave (2026-12-17)

Clase de evidencia: **[HOST]** compilación local llvm-mingw, barrido `tests/ui_render` y capturas reales
del renderer; **[AC791N]/[WASM]** los mide el run de CI que dispara `tools/ship.py` para esta fase; la
**FM-1 física no se tocó ni se validó** en esta sesión. No se modificó audio, DSP, polifonía (12 voces),
pistas (6), motores (10), presets ni formatos de proyecto.

## 1. Auditoría de lo existente

Se revisaron `gfx.c`, `icons.c`, `deco.c`, `ui_draw.c`, `ui_graph.c`, `ui_being.c`, `ui_tech.c`,
`ui_input.c`, `ui_layer.c`, `ui_menu.c`, `ui_homeviews.c`, las herramientas `gen_aa_icons.py`,
`gen_aa_font.py`, `gen_ui_palettes.py`, `generate_screenshots.py` y `fw_shots.py`.

Lo que ya estaba implementado y no se duplicó:

- tipografía con relieve en `cv_text_depth` / `title_3d` (cara, sombra y cresta);
- iconos por bandas en `cv_icon_bands` y `cv_icon_card`, placa biselada de motor en `cv_icon_eng`;
- knobs redondos de tarjeta (`draw_column`), knobs de mezclador (`knob_arc`) y bakelita
  (`gw_mini_bakelite_knob`);
- fondos/plateado (`cv_plate_ground`, `cv_plate_rows`, `ground_col`, `ux_ground_rows`, `gw_dither`),
  superficie levantada de temas negros (`plate_base`);
- microanimaciones existentes: dígitos rodantes, tarjeta caliente, pop-up de preset, chispa de bus FX,
  destellos de página, contador y visualizadores;
- batería de cuatro estados (`BATT_LOW`, `BATT_NORMAL`, `BATT_FULL`, `BATT_USB`).

## 2. Cambios aplicados

### Tipografía 3D

- `cv_text_depth` y `title_3d` usan una curva dura (`CURVE_HARD`, `cv_hard`) para las pasadas de sombra y
  cresta: la cobertura baja se descarta y el resto es tinta sólida. La cara sigue siendo la única pasada
  antialias, así que el relieve ya no es tres copias borrosas superpuestas.
- La cara M (valores, BPM, encabezados) recibe sombra y cresta de 1 px; la cara L añade un segundo escalón
  de extrusión oscuro. La cara S de etiquetas sigue plana para conservar la jerarquía.
- `title_3d` se mantiene para el nombre del motor y el título de página del pie, y `pg_head` para las
  cabeceras de páginas de motor. El relieve es silencioso para el lint de alineación (misma caja de tinta).

### Iconografía

- `cv_icon_bands` conserva las tres bandas (pie, cuerpo, parte superior iluminada) y sube el contraste
  entre la luz superior y el pie, con el borde cálido de la paleta. No se añadió una cuarta pasada de
  decodificación ni tablas nuevas.
- La familia existente (navegación, motores, FX, modulación, secuenciador, voice, drum, sistema, batería,
  play/stop/REC) se mantiene y se pinta con el mismo tratamiento; no se inventaron glifos nuevos.

### Knobs

- El knob redondo de tarjeta (`draw_column`) gana un pozo sombreado, una cara con luz superior/sombra
  inferior, el cuerpo existente, anillo y arco de valor, aguja con punta iluminada y eje con reflejo.
- El indicador sigue el valor real en el mismo cuadro: no hay retardo ni temporizador.
- `gw_mini_bakelite_knob` y `knob_arc` conservan su relieve, arco de valor, aguja y marcas MIN/MAX.

### Microanimaciones

- **Cambio de página**: `page_flash_draw` barre una regla iluminada bajo el nombre durante `PF_MS`.
- **Selección de motor**: el pie barre una regla bajo el nombre del motor durante 10 cuadros cuando cambia.
- **Grabación**: `draw_rec_mark` dibuja una subrayado iluminado de 10 cuadros al armar/desarmar REC.
- **Preset**: la tarjeta de preset barre el riel superior durante 220 ms; la firma incluye solo esos pasos.
- **Parámetro**: se mantienen tarjeta caliente, dígitos rodantes, gauge y borde de acento.
- **Actividad**: se mantienen la chispa de bus FX, la carga del encabezado, los medidores y los
  visualizadores existentes.

Todas son funciones de `ui.frame` / `fm1_ms` con estado mínimo; no añaden temporizadores ni tareas.

### Identidad Quantum, fondos y gradientes

- Paleta QUANTUM intacta en `build/gen/ui_palettes.h`:
  `{"QUANTUM", 0x0022, 0x10a5, 0xef9f, 0x3eff, 0xfd44}`.
- `cv_plate_ground`, `cv_plate_rows` y `cv_plate_cut_ground` profundizan el degradado de placa
  (luz superior 12–13 %, pie 86 % hacia `T_BG`).
- `ground_col` arranca más oscuro que `T_SURF` y lleva el acento más lejos en el pie, manteniendo el
  levantamiento especial de temas con `T_BG == 0` (THERMAL, GRAPHITE, OXIDE, NIGHT) y la neutralidad de
  GREY/MONO.
- El encabezado y el pie reciben un labio superior y un pie sombreado para que los controles superiores
  no queden sin tratamiento; se mantiene la alineación interior existente.
- No se cambió ninguna paleta ni se hizo de SOLARIS el tema dominante.

### Batería

- `draw_battery` mantiene los cuatro estados y añade bisel a la carcasa (borde superior iluminado, pie
  sombreado, laterales), celdas con luz y sombra, punta iluminada en `BATT_FULL`, barra de aviso en
  `BATT_LOW` y borde iluminado en el rayo de `BATT_USB`.
- `BATT_USB` sigue significando solo host USB configurado y no suspendido; no afirma carga.

### Capturas y documentación

- `assets/screenshots`, `assets/ui-art/art` y `web/site/assets/fw-*.png` se regeneraron desde el dibujo
  real del firmware con `tools/generate_screenshots.py` y `tools/fw_shots.py`.
- `tools/generate_screenshots.py` usa el directorio temporal del sistema y respeta `CC`, para poder
  regenerar capturas también en Windows.

## 3. Verificación

- **[HOST]** `tests/ui_render` (7 537 cuadros, 231 pantallas × 27 paletas + barrido de páginas/valores):
  lint, GREY/MONO y alineación por tinta; ver el resultado del run de esta fase en el reporte de CI y en
  `build/t5/ui_new/report.txt` de la sesión local.
- **[HOST]** `python3 tools/gen_ui_palettes.py --report`: 0 fallos de contraste; QUANTUM conserva sus cinco
  valores.
- **[HOST]** Capturas reales regeneradas para HOME, EDIT, FM6, track map, secuenciador, roll, DRUM-X,
  morph, macros, MSEQ, FX, mezclador, SONG, SCL, ARP, automatización, visualizador, proyectos,
  performance, MASTER, preset, GLO 2, ABOUT, splash, DLY, REVERB, LATCH, temas SOLARIS/CYBERPUNK/NORDIC/
  GAMMA y las vistas de HOME.
- **[AC791N]/[WASM]** pendientes de la ejecución de `tools/ship.py` sobre este árbol; el resultado queda
  en los jobs de CI de la versión publicada.
- **No verificado (FM-1 física)**: la pantalla física, el audio físico, la carga de batería y la regresión
  visual que no siempre reproduce el emulador no se pudieron medir en hardware; todo lo anterior es
  HOST/CI. La mitigación aplicada en datos es la de no dejar los temas negros sin superficie ni gradiente
  y mantener el contraste y la neutralidad GREY/MONO, comprobados en el barrido.
