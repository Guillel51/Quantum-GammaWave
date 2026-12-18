# Tipografía plana Space Grotesk y cierre de recursos (2026-12-18)

**Clase de medición:** HOST x86-64 (renders reales, lint y alineación), **[AC791N]** build de CI
(run 50239871957, commit `ca09d1f1`), **[WASM]** build de CI del mismo commit. **FM-1 física no se
tocó ni se validó.**

## 1. Pedido

Volver a la tipografía plana anterior a cualquier efecto 3D, cambiar a una fuente más adecuada para el
proyecto y aplicarla en todas las pantallas y textos posibles, revisar bugs/solapes/ilegibilidad, liberar
recursos si faltan, resolver el release y actualizar emulador, instalador e imágenes del repositorio y sitio.

## 2. Cambios de firmware

- **Sin relieve 3D en texto:** en `firmware/src/gfx.c` se eliminan `cv_text_depth`, `cv_hard` y
  `CURVE_HARD`; `cv_text_face` vuelve a una pasada plana y `cv_text_flags` la llama directa. `title_3d`
  queda como título plano con `text_fit` (misma API, sin sombra ni picos).
- **Nueva familia:** Space Grotesk variable (`assets/fonts/SpaceGrotesk[wght].ttf`, SIL OFL 1.1;
  `assets/fonts/OFL-SpaceGrotesk.txt` y `LICENSES/OFL-SpaceGrotesk.txt`). `tools/gen_aa_font.py`
  añade el preset `space-grotesk` y lo deja como `UI_PRESET`: S 12 px @500 tracking -0.04, M 15 px @600
  tracking -0.05, L 18 px @700 tracking 0.0; `DEEP["M"]` pasa a `a-z` para fases mixtas. `tools/build.py`
  genera con `--preset space-grotesk --kern-min 4`.
- **Cabeceras generadas:** S 95 glifos, datos 10 113 B + tablas 2 752 B = 12 866 B; M 95 glifos,
  7 699 + 1 576 = 9 276 B; L 41 glifos, 2 033 + 328 = 2 401 B; total 24 543 B. `tests/theme_test.c`
  actualiza la métrica de L a h 24 / asc 18; `firmware/src/lz4_tab.c` deja de fijar `LZ4_AFS_LEN` a un
  tamaño constante para que la cara S pueda cambiar de fuente.
- **Correcciones de legibilidad/solapes con la nueva métrica** (0-2 px, sin tocar audio/DSP):
  etiqueta de módulos FX subida 2 px para el descendente de Q sobre BYP; leyenda SYNC/FREE de DLY
  subida 2 px dentro de su celda; chips de ARP y teclado desplazados 2 px para separar la fila INV/NEXT;
  filas POLYPHONY/FX RET de MONITOR separadas de la fila de bloques; `cv_oy = GOY` para el gráfico FM6
  desde EDIT (la etiqueta ALG salía cortada); chip de MACROS 1 px arriba; nombre de carril DRUM centrado
  en su celda; etiquetas verticales de FX/PERFORMANCE a 12 px de paso para que `/` y cifras no se pisen.
- **Sin cambios de audio/DSP:** no se tocan voces, 6 pistas, 10 motores, presets, formatos ni DSP; no se
  escribe en la FM-1 física. No se quitaron umbrales, reducciones, caps ni pisos.

## 3. Pruebas HOST y recursos

- `build/t5/theme.exe` (HOST, `tests/theme_test.c`): **THEME_OK**, paletas, contraste (peor margen x1.02),
  rampas, métricas y elipsis OK.
- `build/t5/ui_f7.exe --selftest fase7` (HOST): **9/9 ok, 0 FAIL**.
- Barrido completo `build/t5/ui_f7.exe build/ui_new build/ui_slot` (HOST, 231 pantallas x 27 paletas +
  barrido de páginas/valores): **0 lint findings**, 0 inks sobre su propio color, 0 píxeles GREY/MONO
  fuera de neutro, **0 fallos de alineación en 4 492 525 mediciones de 71 lugares**; `STYLE LINE` 0 y
  `MENU > LARGE` 0. Quedan 5 textos libres elipsados (mensajes/nombres por diseño, no son findings).
- **AC791N** (run 50239871957, commit `ca09d1f1`): imagen 582 888 / 585 728 B (2 840 libres, piso
  2 304), código 470 404 B, resto 112 484 B, reach 8 696 B; RAM `.data+.bss` 89 388 / 98 304 B
  (8 916 libres; bss 88 492 + data 876); LOWBUF 26 840 / 32 768 B (5 928 libres); POOL 310 604 /
  320 512 B (9 908 libres); RAMTEXT 3 940 / 5 988 B (2 048 libres). Módulos: `ui (the rest)` 131 618 /
  132 800, `graph (the pages)` 116 896 / 117 000, `core + unattributed` 60 380 / 60 400, `engines`
  28 250 / 28 300, `fx + slicer` 26 384 / 26 500, `graph + sequencer` 66 606 / 67 200, `storage + ota`
  19 492 / 19 600, `usb + midi` 4 168 / 4 204, `voice + mod` 15 270 / 15 400.
- El `margin_gate` del run midió el costo real de las tablas nuevas (XIP libre 2 840 contra baseline
  6 248: `--allow-growth XIP=3408`, y `graph (the pages)=780`); se declaran en `.github/workflows/target.yml`
  sin mover ningún cap ni piso. Las ventanas justas son XIP (536 B sobre el piso preventivo de 1 024) y
  NOINIT (0 B, ya existente); el intercambio LOWBUF/POOL/RAM por XIP se informa como trasvase. El gate de
  padding (`ram_holes`) midió en el ELF de CI 315 B en 72 huecos contra 311 B del baseline: se actualiza
  `tests/ram_holes_baseline.json` con esa medición real (el `nm` local da 293 B en 71 huecos).
- **WASM** (run 50239871957): el job de WASM compiló y coincidió con el render nativo.
- **Imágenes:** `tools/generate_screenshots.py` regeneró `assets/screenshots` y `assets/ui-art/art`, y
  `tools/fw_shots.py` regeneró `web/site/assets` desde los renders HOST de este mismo código. Se
  revisaron capturas GREY de HOME, FX, ARP, DLY, MONITOR, PERFORM, MACROS, FM6 y LAYER: texto plano legible
  y sin solapes.

## 4. Release

- Se publica con `python3 tools/ship.py` la versión siguiente (`v3.4.51`), que incluye la FASE 7 y esta
  renovación tipográfica; el paquete AC791N, el emulador/WASM, el instalador y el sitio se construyen y
  publican en el pipeline de CI del commit de release. La FM-1 física queda sin validar.
