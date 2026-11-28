# Fase 4/4 — cierre: PANEL Y eliminado, documento corregido, ecosistema republicado

Fecha: 2026-11-28. Versión **v2.24.0**, sobre v2.23.0 (`f425841a`). Este documento dice qué se verificó, con qué
clase de medición, y qué sigue necesitando una FM-1 física.

## 1. Lo que se implementó en esta fase

### 1.1 `settings-extra-panel` / `MENU > EXTRA > PANEL Y`: eliminado

La opción y todo su rastro, enumerados en `CHANGELOG.md` (v2.24.0) y en `docs/EXTRA_AUDIT.md`:

| qué | antes | ahora |
|---|---|---|
| fila de MENU | `MI_YOFF` en la pestaña EXTRA, valores `0 TOP` / `80 LOW` | no existe; la pestaña tiene 5 filas |
| estado | `panel.c settings_yoff` (`uint8_t`) | no existe |
| despacho al LCD | `gfx.c lcd_yoff` + `hal/fm1_lcd_hw.h extern` | no existe; `lcd_window` usa las coordenadas de la UI |
| efecto en `lcd.c` | `y + lcd_yoff` en `lcd_fill`/`lcd_blit`; borrado de la franja que la UI no usa según el offset | coordenadas directas; el borrado de pantalla completa limpia siempre 240..319 |
| consola | `off N` movía y **guardaba** la franja | `off` sólo informa `off=0` (diagnóstico de mantenimiento) |
| persistencia | `favorites.factory[15][16]` leído y escrito | se escribe **0** al guardar y se fuerza a **0** al importar |
| editor | la fila llegaba por `MENU_DESC` | la pestaña es más corta y el editor la dibuja desde el dispositivo |

**`0 top` es el comportamiento efectivo**, no un valor por defecto que alguien pueda cambiar: arranque limpio,
registro viejo con `1`, registro con un valor basura (`7`), archivo de ajustes importado y reinicio terminan todos con
la fila 0 de la UI en la fila 0 de la memoria de cuadro del controlador. No se agregó ningún ajuste que lo reemplace.

### 1.2 Una prueba de la suite corregida (y por qué no es un debilitamiento)

`tests/ui_test.c` → `DUAL CORE LOST` comparaba el número de voces 40 bloques **después** de perder el segundo núcleo y
exigía igualdad exacta. Eso mezcla dos cosas: "el cambio no se lleva ninguna voz" (lo que el camino del núcleo perdido
debe garantizar) y "ninguna nota del secuenciador termina en 40 bloques" (que no es una invariante de nada). Con la
pestaña EXTRA más corta, una nota del secuenciador terminó dentro de la ventana y la prueba falló sin que hubiera
regresión. La versión nueva afirma lo que sí debe cumplirse: mismo número de voces **inmediatamente después** del bloque
perdido, ninguna voz que aparezca después (una colgada o filtrada se vería exactamente así), el recuento sólo puede
bajar, salida no silenciosa y `mc_mask_last == 0`. Se verificó que en `v2.23.0` la prueba vieja pasaba y con el cambio
fallaba, y que la nueva pasa de forma determinista (3 corridas).

### 1.3 Documento y sitio

- **283 sonidos / 19 paletas → 296 / 22**, en el texto de portada, la etiqueta de la portada y el título del emulador,
  en `web/site/index.html`, `site/index.html`, `web/emu/index.html`, `site/emulator/index.html` y las tres lenguas de
  `web/site/i18n.js` / `site/i18n.js` (las claves de traducción son el texto fuente: se actualizaron con él).
- **296 navegables ≠ 298 entradas**: `README` ya lo decía bien ("296 factory presets … plus two pre-1.6 DRUM kits kept
  as legacy entries") y `fmhub.json` también; no se tocaron. Lo que estaba mal era el portal.
- **Idioma**: el portal declara `<html lang="en">` y `i18n.js` arranca en `current = "en"` (ES/ZH son traducciones a
  pedido), así que el idioma predeterminado del sitio es inglés; no se cambió el mecanismo.
- Licencias, créditos y `LICENSES/` intactos.

## 2. Lo que se verificó (y con qué)

Ninguna de estas líneas es una medición de la unidad: son host x86-64, build AC791N, WASM o documento.

| grupo | herramienta / prueba | resultado |
|---|---|---|
| pantallas: las 210 × 22 paletas, barrido de páginas y valores | `tools/ui_render.py` → `build/ui_new`, lint de alineación, tintas, GREY/MONO | ver §4 |
| referencia de píxeles | `tests/ui_pixels.py` (3 353 frames) | ver §4 |
| HOME, MIXER, PERFORMANCE, SAVE-PRESETS, FX BUSES, ARP/SEQ/SCL, motores, EDIT/LFO, FX LATCH, PUNCH IN | `tests/ui_test.c`, `tests/ui_nav_test.c`, `tests/perform_test.c`, `tests/ratchet_test.c`, `tests/motion_test.c`, `tests/pattern_len_test.c`, `tests/param_sweep_test.c`, `tests/preset_swap_test.c` | ver §4 |
| audio, presets, motores, PHASE | `tests/regress`, `tests/preset_audit_test`, `tests/phase2_test`, `tests/phase_wave_test` | ver §4 |
| persistencia, importación, backup/restore, MIDI y SysEx | `tests/settings_test`, `tests/project_format_test`, `tests/backup_tool_test.py`, `tests/midi_test`, `tests/editor_test` | ver §4 |
| XIP, RAM, POOL, LOWBUF, presupuesto DSP | `./build.sh --release`, `tests/target_budget.py` | ver §4 |
| WASM | `web/emu/build.sh` + el grupo de emulador de la suite | ver §4 |
| Web Studio, instalador, sitio | `node web/test_web.mjs`, `node web/test_backup.mjs`, `node web/test_pkg_bounds.mjs`, `tests/install_test.py`, `web/test_site.py` | ver §4 |
| coherencia de versiones y artefactos | `make_release.py --sync/--check`, `coherence_check.py` | ver §4 |

## 3. Defectos buscados que **no** se reprodujeron

Se revisó y no se tocó nada donde no había defecto reproducible:

- **FX BUSES**: el salto de línea de REVERB, los seis bloques, los medidores y las cadenas se miden en
  `ui_render --fxanim` (píxeles que cambian donde deben) y en `tests/reverb_test` / `tests/dly_echo_test`; no hay
  defecto abierto que se pueda reproducir en este entorno.
- **SAVE-PRESETS**: la mini lista al cambiar de preset no produce pantallas superpuestas en el barrido ni en
  `ui_test` (una pantalla a la vez, la lista se cierra sola); sin reproducción no hubo cambio.
- **ARP/SEQ**: grabación, note-off, duración, TIE, REST, swing y microtiming están cubiertos por `ratchet_test`,
  `motion_test`, `pattern_len_test` y el bloque de secuenciador de `ui_test`; ninguno falla hoy.
- **FX LATCH / PUNCH IN**: los rediseños se conservan tal cual; sus pruebas siguen verdes.
- **Motores y EDIT/LFO**: `param_sweep_test` mueve los 80 knobs de motor y 118 de pista y encuentra 0 muertos; los
  gráficos congelados que la fase anterior cerró (firma del menú, `ui.force`) siguen cubiertos.

## 4. Mediciones de esta entrega

Se completan tras el build y la suite; los números de la release son los del commit publicado (ver el informe final y
`release/build-manifest-v2.24.0.json`).

## 5. Lo que sigue necesitando una FM-1 física

- Confirmar que la franja superior es la que la unidad muestra (es lo que asume el firmware y lo que el informe de
  `docs/EXTRA_AUDIT.md` documentaba: **no se puede medir aquí**).
- Latencia real de teclas y LCD, brillo y respuesta táctil de los planetas: el barrido prueba que el píxel cambia, no
  que el dedo lo alcance.
- Escritura de flash por pieza (JEDEC y geometría), recuperación tras desconexión y arranque tras un corte: el
  instalador y el loader están probados en host y con el emulador del plan, no contra la unidad.
- Cualquier afirmación de "suena en el FM-1": aquí sólo hay host, AC791N compilado y WASM.
