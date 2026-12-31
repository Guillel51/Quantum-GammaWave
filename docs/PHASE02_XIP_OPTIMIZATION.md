# Fase 2/16 — Optimización real de XIP (primera ronda) y rango visible en EDIT DEST

Fecha: 2026-12-31
Base: v3.6.25 (`2317e7d9`, run CI `52882609660`), rama desechable `measure/phase02-xip`, commit final `79843d68`.
Estado físico FM-1: **[NO MEDIDO]** (no hay unidad conectada; no se flasheó ni se tocó la FM-1).

## 1. Auditoría de partida (ELF v3.6.25)

Evidencia **[ELF AC791N]** en `build/phase02_base/`:

- ELF `felucca.elf` sha256 `eec66b6592d9883605dfe6fdce95831f38336b6804feed32bf91ea40fad45048`.
- Imagen 581 232 B, XIP libre 3 074 B, `.text` 578 336 B.
- Funciones 1 588 / 471 362 B; constantes 721 / 88 788 B.
- `budget.json`: reach 8 628 B, code 471 484 B; sin márgenes negativos.
- Módulos con poco margen: `ui (the rest)` 133 360/133 376 (**16 B libres**), `core` 176 B, `graph pages` 236 B, `engines` 150 B, `graph + seq` 308 B.
- `dup_code.py`: 0 B de código duplicado.
- `dupdata.py --min 32`: 224 B en ventanas de 32 B (descriptores `TP`/`GP`, bloque `wt_render`, etc.).
- `xip_audit.py`: ventana duplicada de 64 B `N_FM6_PATCH <-> N_BYTE`.
- Funciones mayores: `ui_input_frame` 19 816 B, `fm1_main` 18 010 B, `draw_columns` 10 738 B, `gen_make` 9 500 B, `ed_handle` 9 400 B, `draw_layer` 7 942 B, `draw_gen_page` 7 694 B, `edit_param` 7 002 B, `part_dice` 6 828 B, `graph_tech` 6 490 B, `draw_column` 3 102 B, `draw_foot` 2 234 B.
- Constantes mayores: `LZ4_TAB_BLOB` 29 479 B, `PRESET_BLOB` 7 245 B, `GENRE` 2 352 B, `TP` 1 524 B, `GP` 912 B, `N_DTIME` 232 B, `N_FM6_PATCH` 168 B, `N_BYTE` 132 B.
- Descriptores `param_desc_t`: 12 B cada uno, 189 entradas, 2 268 B. El plan de reducirlo a 8 B (~756 B) es un refactor grande y queda para una ronda posterior.

No se repitieron intentos ya medidos y revertidos: `PAGES` por offset (`c5d0df90`, +182 B) ni `gen_pd_pool.py` (medido en 3.3.39, +1 528 B de código).

## 2. Cambios aplicados

No se tocaron presupuestos, límites, floors ni flags de ningún tipo. Todo el margen proviene de código y datos del firmware.

### 2.1 Primer lote (commit `35ca3157`, corregido en `0fbb58ab` y `79843d68`)

| Cambio | Archivo | Efecto esperado |
|---|---|---|
| `N_DIV` pasa a alias de `N_DTIME`; se elimina `DIV_ORDER` y `DTIME_ORDER` se reutiliza | `params.c` | −40 B de datos, −10 B de tabla |
| `draw_empty()` extraído como helper noinline y usado en las 7 llamadas repetidas de columna vacía | `ui_draw.c` | menos código repetido en UI |
| `enum_orig()` eliminado: era identidad; las 2 llamadas de `editor.c` y las de `params.c` usan `clamp()` directo | `params.c`, `editor.c` | menos función y saltos |
| `enum_order()` simplificado (sin rama `max <= 9`) y sin `DIV_ORDER` | `params.c` | −18 B medidos |
| `fmt_plus()` formatea una sola vez los positivos | `params.c` | −30 B medidos |
| Rama `F_TIME` evita doble `fmt_fix()` | `params.c` | incluido en el ahorro de formato |

El error del run 1/2 (`draw_empty` recursivo, `enum_orig` faltante en `editor.c`) se corrigió antes de la medición final; no queda en el árbol.

### 2.2 Deduplicación de tablas constantes (commit `79843d68`)

| Tabla eliminada | Reutiliza | Archivo | Bytes de tabla |
|---|---|---|---|
| `N_APWAVE[7]` | `N_LWAVE` (primeras 7, max 6 explícito) | `params.c` | 28 B |
| `N_MIDI_INPUT[2]` | `N_CLOCK + 1` | `params.c` | 8 B |
| `N_PD_WAVE[10]` | `N_PD_WAVE2 + 1` | `eng_phase.c` | 40 B |
| `N_FMALG[8]` | `N_FM6_ALG + 1` | `fm4_convert.c` | 32 B |
| `REEL_KEY[12]` | `N_NOTE[12]` | `gen_reel.c` | 48 B |
| `SL_SAY[6]` | `GH_NAME + 4` | `gen_reel.c` | 24 B |
| `WTM[4]` | `N_WTMODE[4]` | `ui.c` | 16 B |
| `N[4]` | `N_WTMODE[4]` | `deco.c` | 16 B |
| `RT[9]` (RATE de X-MOD) | `N_APDIV[8]` + `"OFF"` | `ui_dx.c` | 36 B |
| `M[4]` (macros) | `N_MSRC + 9` | `ui_layer.c` | 16 B |

Se verificó que las tablas reutilizadas tienen exactamente los mismos textos y orden en los índices usados; los límites (`max`) se fijaron explícitos donde el alias apunta a una tabla más larga. `N_DLYTYPE` no se aliasó a `N_ENGNAME` porque el segundo cambia `"DIGITAL"` por `"-"` cuando `FELUCCA_FM4=0`.

### 2.3 Mini mejora de EDIT DEST / LFO DEST

`firmware/src/ui_tech.c` (`tech_dest`):

- Cada fila es una placa de 2 líneas: etiqueta y **valor actual** arriba; **rango mínimo/máximo** formateado con `param_format()` en los extremos del raíl.
- El raíl muestra el punto actual y el resaltado del knob caliente usa `ui.hot_t` / `ui.hot_col` en color de acento.
- Los parámetros de tipo enum conservan su chip y glifos (p. ej. LOOP `OFF`).
- Se elimina `tk_amt()` y se reutiliza el renderer existente (`draw_column`, `ui_draw`).

Coste medido: `tech_dest` pasa de 1 060 a 1 232 B (**+172 B** en `graph (the pages)`), que pasa de 236 B a 64 B libres. El módulo sigue dentro de su cap de 120 064 B.

Evidencia **[HOST]**: `tests/ui_render.c` compilado con clang local (`-O1`) y ejecutado con `--only` sobre QUANTUM/GREY/MONO y escenas `env_dest`, `song_empty`, `layer_edit_peek`, `comp`, `fugue`, `motion`, `edit_phase`, `edit_lofi`, `edit_char`, `dx_sound`, `dx_sound2`, `drumx`, `phase_line`: rc=0, sin avisos de lint. Imágenes en `build/localtest/ui_only/ppm/*_env_dest.png` (revisadas QUANTUM y MONO: rango `-100..+100` y valor `+76%`, `0%`, `OFF` visibles y legibles).

## 3. Medición final (ELF de CI, run `52898997870`, commit `79843d68`)

Evidencia **[ELF AC791N]** en `build/phase02_run3/` (artefactos `ac791n-79843d68...` y `resources-79843d68...`):

- ELF sha256 `49b3add0b4b3a44bc8672cd7446412943dae63b2fb98f77a3187d6819073daee`.
- `felucca.bin` sha256 `77920e98f4009c5ba42b16a92de87b06f84ad0b1730097d8427d997b555632bc`.
- `resources.json` sha256 `d0dfee7276e0d98f7d838cb7afc4aa5e8fbdd94d3b30049eead8895254e5673b`.

| Métrica | v3.6.25 base | Fase 2 run 3 | Delta |
|---|---:|---:|---:|
| Imagen | 581 232 B | 580 980 B | **−252 B** |
| XIP libre | 3 074 B | 3 326 B | **+252 B** |
| `.text` | 578 336 B | 578 084 B | −252 B |
| Funciones | 471 362 B | 471 312 B | −50 B |
| Constantes en `.text` | 88 788 B | 88 586 B | −202 B |
| Reach (`budget.json`) | 8 628 B | 8 676 B | +48 B (dentro de 10 416 B, libres 6 512 B) |
| RAM `data+bss` | 88 616 B | 88 616 B | 0 B |
| `code` | 471 484 B | 471 436 B | −48 B |

Módulos (XIP/cap, libres):

| Módulo | Base | Run 3 | Delta |
|---|---:|---:|---:|
| `core + unattributed` | 47 184 (176) | 47 136 (224) | −48 B |
| `engines` | 30 570 (150) | 30 570 (150) | 0 |
| `fx + slicer` | 26 800 (80) | 26 800 (80) | 0 |
| `graph (the pages)` | 119 828 (236) | 120 000 (64) | +172 B (UI DEST) |
| `graph + sequencer` | 71 372 (308) | 71 382 (298) | +10 B |
| `storage + ota` | 20 062 (162) | 20 062 (162) | 0 |
| `ui (the rest)` | 133 360 (16) | 133 176 (200) | **−184 B** |
| `usb + midi` | 4 210 (142) | 4 210 (142) | 0 |
| `voice + mod` | 17 572 (92) | 17 572 (92) | 0 |

Cambios por símbolo (`xip_audit --diff`):

- `draw_columns` −194 B; `gen_confirm_frame` −32 B; `fmt_plus` −30 B; `enum_order` −18 B.
- `draw_gen_page` +10 B; `page_desc.D.1420` +16 B; `draw_empty` +42 B; `tech_dest` +172 B.

Auditoría final:

- `dup_code.py`: 0 B de código duplicado.
- `dupdata.py --min 32`: 256 B en ventanas de 32 B (bloques de tablas de descriptores y `N_FM6_PATCH`/`N_BYTE`; residual conocido, no se añadió ninguna tabla nueva).
- `xip_audit.py`: 0 B de funciones duplicadas; sigue el solapamiento de 64 B `N_FM6_PATCH <-> N_BYTE` (preexistente, textos visibles distintos `B01..` frente a `B1..`).
- `tests/xip_snapshot.json` actualizado desde este ELF con `accepted_below_ideal` (3 326 B libres, 770 B bajo el ideal de 4 096 B).

Evidencia **[CI]**: run target `52898997870` en `79843d68` completado en verde (build, presupuestos, manifiesto y gates); run emulator `52898892819` en verde; run coherence `52898892930` en verde. El run previo `52896942946` falló por `enum_orig` (llamada restante en `editor.c`), corregido en `79843d68`.

Evidencia **[WASM]**: emulator build del push en `79843d68` verde (mismo run `52898892819`).

Evidencia **[FÍSICO]**: **[NO MEDIDO]**. No se modificó audio, motores, voces, pistas, efectos ni calidad visual; no hay medición física de latencia o audio en esta ronda.

## 4. Impacto

- **Audio**: sin cambios en rutas DSP, motores, voces, pistas, efectos ni en la tabla de parámetros en tiempo de ejecución; las tablas reutilizadas son `const` de solo lectura con los mismos valores. No se añadió trabajo en rutas de audio.
- **Render UI**: `tech_dest` añade 172 B y dibuja dos líneas por fila (valor y rango), reutilizando el renderer; el resto de páginas no cambia. `draw_empty` reduce el código de columnas vacías en UI.
- **Instrucciones/tiempo**: `fmt_plus`, `enum_order` y `F_TIME` hacen menos formateos; `enum_orig` desaparece del camino de edición; el resto no cambia el número de operaciones de audio.
- **RAM**: 0 B adicionales de `data`/`bss` (88 616 B antes y después).

## 5. Descartes y pendientes

- `noinline` genérico y extracción de `edit_param`: no repetidos (antecedente +144 B).
- `PAGES` por offset: descartado (ya revertido en `c5d0df90`, +182 B).
- `gen_pd_pool.py`: descartado en 3.3.39 (+1 528 B de código).
- `N_MIDI_INPUT`, `N_APWAVE`, `N_DLYTYPE`, etc.: aplicados solo los alias verificados; `N_DLYTYPE` descartado por la diferencia condicional de `N_ENGNAME` con `FELUCCA_FM4=0`.
- **Siguiente ronda candidata**: reducir `param_desc_t` de 12 a 8 B (189 descriptores, ~756 B de datos) para superar el ideal de 4 096 B de XIP libre; es un refactor de estructuras y accesos que requiere medición propia.
- **Pendientes heredados**: H1/H2 crash v3.6.17, issue #113, JEDEC `0xB36014` y pruebas físicas FM-1 quedan **[NO MEDIDO]** por falta de unidad/captura.
