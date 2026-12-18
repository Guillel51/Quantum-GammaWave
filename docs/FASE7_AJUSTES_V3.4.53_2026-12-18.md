# FASE 7 — Ajustes de UI, splash restaurado y medición AC791N (v3.4.53, 2026-12-18)

Clase de evidencia: **[HOST]** compilación llvm-mingw, `tests/ui_test` completo (0 FAIL, "all passed") y
barrido `tests/ui_render` (7 537 PPM, 0 lint findings, 0 fallos de alineación en 4 492 525 mediciones de
71 lugares); **[AC791N]** build y presupuestos del ELF de CI (run 50295998470, commit `b4d4f6c9`).
**[WASM]/emulador**, instalador, sitio y paquete los publica el CI de `v3.4.53`. **FM-1 física no se tocó ni
se validó**. No se cambió audio, DSP, polifonía (12 voces), pistas (6), motores (10), presets ni formatos.

## 1. Cabecera 1 px más abajo

- `H_HEAD` pasa de 16 a 17 px; `HEAD_CY = (H_HEAD + 1) / 2 = 9` centra los iconos, el track, REC, play,
  metronome, BPM, lock, canción y octava en la nueva franja.
- `draw_load` centra sus cinco celdas en `HEAD_CY` (filas 2..15) y el redibujo incremental de la carga usa
  `cv_begin(3, 14)` + `cv_oy = -2` + `cv_blit(HEAD_LOAD_X, Y_HEAD + 2)`.
- `draw_battery` pasa a `y = (H_HEAD - 13) / 2 = 2` (cuerpo 20x13 y pico 2 px) y el icono de MENU usa el
  mismo centro. El test de cabecera y el test de píxeles de la batería se actualizan a la nueva fila.

## 2. Batería cargando (USB)

- El rayo de 3 bloques de 4x3 se reemplaza por un zigzag de 9 filas: cabeza arriba a la derecha, codo que
  alcanza la derecha en la fila central, cola abajo a la izquierda y punta inferior de 2 px, en el dorado de
  la rampa (`heat_col(170)`). Sigue siendo una forma sólida dentro del marco de 20x13 y no toca las celdas.

## 3. GLO / MONITOR 3/3

- `graph_diag`: la fila POLYPHONY tenía un valor que crecía al tocar (REL/FADE/PK/STL/DEN/POOL) y pisaba la
  etiqueta. Ahora la línea principal (y 43) lleva `sounding/cap V POOL usados/VDEAD` y `PK`; los
  contadores REL/FADE/STL/DEN van en una línea propia (y 55) que solo aparece si alguno no es cero.
- Las filas MULTICORE, CPU LOAD, CORE SPLIT, POLYPHONY, pistas T1..T6, SEQ y FX RET se recompactan en
  y 5, 18, 31, 43, 55, 68, 78 y 90 dentro de la placa local y 4..105 (pantalla 93..194), con huecos de
  ink box verificados por el lint y por `ui_test` (`qg_monitor_follows` pasa).
- Los formatos compactos (`12/12V POOL 15/16 PK 12`, `REL 12 FADE 12 STL 4211 DEN 87`) caben en 208 px.

## 4. SCL TUNE 3/3

- La placa negra de fondo crece hacia abajo 6 px: `scl_plate(8, 16, 224, 94)` → `(8, 16, 224, 100)`.
  Sigue terminando antes del pie (`Y_FOOT = 204`) y encierra el texto `TAP HUB: EQUAL`.

## 5. MASTER BIQUAD EQ 1/2

- El título `MASTER BIQUAD EQ` y el modo usaban `y0 + 4`, dejando el descendente de la Q fuera del strip
  gris de 14 px: pasan a `y0 + 2 + CAP_IN(S, 14)` para que el ink quede dentro del cuadro.
- El chip de lectura (`20 Hz +11.8 dB`) usaba `chip_y + 1` y sobresalía 2 px; pasa a
  `chip_y + CAP_IN(S, 11)`. Lint y alineación en 0; captura HOST revisada.

## 6. Splash restaurado

- Se aplica el parche inverso del recorte `7d4eaa24` en `firmware/src/ui_draw.c`: vuelven `spl_cloud` con
  sus tres nebulosas (`BAY[16]`), cruces de estrellas, polvo, estrella fugaz, pulso del riel, cráteres y
  lunas del planeta, handover y luz del riel final.
- `tests/ui_render` confirma el splash con versión `FELUCCA_VERSION`, la línea de tiempo (1 125 pasos de
  4 ms, 244 con cambio, racha quieta máxima de 20 ms) y que MENU > ANIM OFF no congela el splash. El
  barrido completo mantiene 0 lint findings y 0 fallos de alineación.

## 7. Recursos AC791N medidos (run 50295998470, commit `b4d4f6c9`)

- Imagen **580 344 / 585 728 B** (5 384 libres; piso 2 304, ideal 4 096: +1 288 sobre el ideal),
  código 467 864 B, reach 11 236 B (>= 8 192).
- XIP app (resources.json): 578 228 / 584 306 B, 6 078 libres (+3 774 sobre el piso 2 304, +1 982 sobre
  el ideal 4 096).
- Módulos: `ui (the rest)` **131 860 / 132 800** (940 libres; +1 408 vs v3.4.52, costo del splash
  restaurado); `graph (the pages)` **114 558 / 117 000** (2 442 libres; +100 vs v3.4.52, línea extra de
  POLYPHONY); `core + unattributed` 60 198 / 60 400 (-170); `engines` 28 260 / 28 300 (+852 acumulado,
  declarado en `target.yml`); `fx + slicer` 26 324 / 26 500; `graph + sequencer` 66 464 / 67 200;
  `usb + midi` 4 152 / 4 204; `voice + mod` 15 266 / 15 400 (16 libre).
- RAM `.data+.bss` 89 376 / 98 304 (8 928 libres), LOWBUF 26 840 / 32 768 (5 928 libres), POOL
  310 604 / 320 512 (9 908 libres), RAMTEXT 3 940 / 5 988 (2 048 libres), NOINIT 15 696 / 15 696.
- `margin_gate.py` con los `--allow-growth` vigentes: **0 fallos**. Ningún cap ni piso se movió.
- `tests/xip_snapshot.json` rebasado con el ELF AC791N real del run (`tests/xip_gate.py --update`).

## 8. Release

- `tools/ship.py` sube a `v3.4.53`, actualiza README/CHANGELOG, adopta el baseline de píxeles del runner
  `ubuntu-24.04` y publica; CI construye el paquete, el instalador, el emulador WASM y el sitio sobre el
  mismo commit. En este host no hay toolchain JieLi ni emsdk, por lo que AC791N/WASM/emulador solo se
  miden en CI.
- **No verificado (FM-1 física)**: pantalla, audio, batería y regresión en hardware.
