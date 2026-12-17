# FASE 6/10 — EDIT y gráficos por parámetro (2026-12-17)

Clase de evidencia: **[HOST]** compilación llvm-mingw y `tests/ui_render --fase6` (106 pruebas ok, 0 FAIL);
**[AC791N]/[WASM]** pendientes del run de CI de `v3.4.49`; **FM-1 física no se tocó ni se validó**.
No se modificó audio, DSP, polifonía (12 voces), pistas (6), motores (10), presets ni formatos.

## 1. Gráficos implementados

- `graph_filter` compartido entre ANALOG EDIT 2 y FILTER de los demás motores: eje 100 / 1K / 10K,
  marcador de corte, riel INT, capa media de formantes, riel de DRIVE, guías y transición CUT/RES
  (`flt_moving`, 3 puntos por cuadro) para que el cambio se vea y no salte.
- `graph_analog_chr`: tres curvas KTR+ / TONE sobre la respuesta real del filtro, con perspectiva.
- `graph_analog`: traza de NOISE además de las curvas de DETUNE y MIX.
- `graph_tilt`: barras M.STRT y GLIDE además de las capas de profundidad y DETUNE.
- `graph_levels`: lee el descriptor de cada slot, aplica `F_PCTINV`, pinta guía, piso, bloque iluminado,
  valor y etiqueta del parámetro.
- `graph_glide`: ramas VOICE y VOICE 2; modo TIME/RATE visible, unidades de voz, GLMODE visible y curva
  GLIDE aun en 0; VOICE 2 con M.STRT, N.RATE, VEL y ALLOC.
- `graph_noise` / `graph_noise_tail` y el resto de páginas EDIT mantienen su dibujo propio.

## 2. Recursos recuperados y funciones restauradas

- Caché de rampas: `CURVE_HARD` vuelve a la caché general con la curva en la clave (`ckey` bit 4);
  `NRAMP` pasa a 43 slots. Se elimina `rc_hard` (40 B) y el código especial de `ramp`.
  RAM estimada de la caché: ~1 677 B frente a 1 878 B de la referencia FASE 4 (~200 B de margen extra).
- FASE 5 restaurada completa: animación REC y de cambio de motor, bisel de header y batería, barra LOW,
  discos (pozo, cuerpo, cara) del knob, segundo escalón L en `cv_text_depth`, `ground_col` más oscuro.
- FASE 6 restaurada: curvas por voz en `graph_glide`, etiquetas de `graph_levels`, capa media de
  formantes en `graph_filter`, tres etiquetas del eje del filtro.
- `fx_emblem_ph` usa helpers compactos (`emb_heat`, `emb_mix`) y `anim_age` comparte el temporizador de
  REC y del pie; el emblema y el pie conservan su dibujo.

## 3. Verificación

- **[HOST]** `build/t5/ui_render.exe --fase6`: 106 ok, 0 FAIL. Cubre LEVELS ANALOG/DRUM/LEVELS 2,
  EDIT 1/2, CHARACTER, TILT, VOICE/VOICE 2, NOISE/MIX/DETUNE/KTR/TONE/M.STRT/GLIDE/RES/DRIVE,
  transición CUT, FILTER compartido en 16 motores y cero píxeles fuera del panel (`ob == 0`).
- **[HOST]** deltas de `.text` frente a `v3.4.48` (x86-64, `-Oz`): `graph (the pages)` +915 B y
  `ui (the rest)` +870 B antes de escalar a AC791N; el presupuesto final lo mide el ELF de CI.
- Capturas anteriores/después en `assets/screenshots`, `assets/ui-art/art`, `web/site/assets/fw-*.png`
  y `docs/FASE5_IDENTIDAD_VISUAL_3D_2026-12-17.md`.
- **[AC791N]** ELF del run 50181376525 (commit `1709fb7a`): imagen 577 928 B (-108 vs v3.4.48), XIP
  código 470 480 B, constantes 104 748 B, libre XIP 5 684 B (+108 vs 5 576), reach 8 620 B (+108 vs
  8 512), RAM `.data+.bss` 88 240 B (-160 vs 88 400). Módulos: `ui (the rest)` 131 872 / 132 800 B
  (+928 libres), `graph (the pages)` 116 716 / 117 000 B (+284 libres), `core + unattributed`
  60 380 / 60 400 B (+20), `engines` 28 250 / 28 300 B (+50), `voice + mod` 15 270 / 15 400 B (+130,
  `voice + mod=40` declarado por el corrimiento de LTO y basado en medición), `usb + midi`
  4 168 / 4 204 B (+36). `ram_holes`: 311 B medido en CI, baseline actualizada en el mismo cambio.
  Para lograrlo se compactaron splash, popup de presets y pantalla de crash, y rutas USB/MIDI; no se
  quitaron voces, motores, pistas, parámetros ni features de FASE 5/6.
- **[WASM]/instalador/sitio**: la versión `v3.4.49` entra por push a `main`; el pipeline de CI
  construye el paquete, el emulador y el sitio desde el mismo commit. En este host no hay toolchain
  JieLi ni emsdk, por lo que esa parte queda a cargo de CI.
- **No verificado (FM-1 física)**: pantalla, audio, batería y regresión en hardware.
