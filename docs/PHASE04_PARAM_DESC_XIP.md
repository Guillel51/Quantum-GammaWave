# Fase 4/16 — `param_desc_t` de 12 a 7 B y XIP libre ≥ 4 096 B

Fecha: 2026-12-31
Base: v3.6.27 (`da794471`, Fase 3/16). Commits: `76024407`, `e4b75a80`, `2de25629`, `d5d7a8e4`.
Evidencia de build: run target `52963065156` (commit `d5d7a8e4`, AC791N + presupuestos + WASM).
Estado físico FM-1: **[NO MEDIDO]** (no hay unidad conectada; no se flasheó ni se tocó la FM-1).

No se cambiaron límites del linker, presupuestos, caps, pisos, reservas ni flags `--allow-growth`.
No cambió ningún texto visible, opción, rango, defecto, motor, voz, preset ni ruta de audio.

## 1. Qué cambió

`param_desc_t` tenía dos punteros (etiqueta y tabla de nombres) y 12 B por descriptor:

| Campo | Antes | Ahora |
|---|---|---|
| etiqueta | `const char *` (4 B) | `uint16_t label` (offset en `PD_LABELS[]`, 2 B) |
| formato / mín / máx / def | 4 × 1 B | 4 × 1 B (igual) |
| nombres | `const char *const *` (4 B) | `uint8_t names` (id `PN_*`, 1 B) |
| **total** | **12 B** | **7 B** (`#pragma pack(push, 1)`, `_Static_assert` = 7) |

- `tools/gen_param_desc.py` lee `firmware/src/param_labels.inc` (228 etiquetas únicas, de las cuales 223
  son del build por defecto), escanea los descriptores `PD(...)`, `PE(...)` y `PN(...)` de `firmware/src`
  y escribe `build/gen/param_desc.h` y `build/gen/param_names.h`. `tools/build.py generate()` lo ejecuta
  antes de `gen_preset_categories.py`.
- `PD_LABELS[]` es un blob `char` con `\0`; el offset 0 es "sin etiqueta" (así los huecos `TP[P_E0..]`
  en cero siguen dando `param_label == NULL`, igual que el puntero nulo anterior). Las etiquetas que son
  sufijo de otra apuntan dentro de la etiqueta más larga (62 B menos).
- `PN_NONE = 0`; las tablas de nombres son las `N_*` existentes (68 entradas en el build por defecto,
  272 B de tabla de punteros). `N_DIV`, `N_RT`, `N_PD_WAVE`, `N_CLOCK_1` y `N_FMALG` se resuelven como
  alias; `N_RATIO` y `N_FMALG` solo se emiten bajo `#if FELUCCA_FM4` porque solo los usa `eng_digital.c`.
- Los accesos usan `param_label()` / `param_names()` fuera de línea en `params.c` (42 B de código) para
  que los módulos con cap ajustado no crezcan con el acceso. `param_name` local se eliminó: sus dos usos
  ya comprueban la tabla antes y llaman a `param_names()`.
- `N_CHRDN` de `ui_scl.c` era la misma lista de 12 acordes que `N_CHRD` de `params.c`; `ui_scl.c` usa
  ahora `extern const char *const N_CHRD[]` y desaparece la segunda copia (48 B).
- Las comparaciones de identidad pasan a `d->names == PN_N_*`; el censo de 12 B (`tools/param_desc_census.py`)
  queda como histórico de la línea base.

## 2. Medición antes / después **[ELF AC791N]**

Artefactos: `resources.json`, `budget.json`, `felucca.elf` del run `52963065156`, comparados con la
medición de la Fase 3 (`build/f3check/run_5748`).

| Medida | v3.6.27 (`da794471`) | `d5d7a8e4` | Delta |
|---|---:|---:|---:|
| Imagen flash | 580 948 B | **580 184 B** | **−764 B** |
| `.text` (XIP) | 578 052 B | **577 288 B** | **−764 B** |
| XIP libre | 3 358 B | **4 122 B** | **+764 B** |
| Margen sobre reserva XIP (2 304 B) | 1 054 B | **1 818 B** | +764 B |
| Ideal 4 096 B | no alcanzado (−738 B) | **alcanzado (+26 B)** | — |
| RAM ventana libre | 9 816 B | **9 836 B** | +20 B |
| POOL libre | 12 192 B | **12 192 B** | 0 |
| LOWBUF libre | 5 924 B | **5 924 B** | 0 |

Datos ganados (símbolos del ELF): `TP` 1 524 → 889 B (−635), `GP` 912 → 532 B (−380),
`ENG_*` 168 → 128 B cada uno (−480 en los 12), `AD_DRAW` 96 → 56 B (−40), más los descriptores
sueltos de páginas/módulos; se suman `PD_LABELS` 1 078 B y `PD_NAMES_TAB` 272 B (el antiguo pool de
cadenas queda absorbido) y se elimina `N_CHRDN` (48 B). Funciones: +262 B netos frente a la línea base
(`param_label` 22 B, `param_names` 20 B y +52 B en `param_format`, +54 B en `draw_layer`, +42 B en
`draw_columns`, resto en sitios que llaman al acceso). El intento de marcar `param_label`/`param_names`
como `pure` midió 0 B de código y se retiró.

Caps de módulo (usado / cap, libres): `core + unattributed` 47 206 / 47 360 (154), `engines`
30 570 / 30 720 (150), `fx + slicer` 26 800 / 26 880 (80), `graph (the pages)` 120 054 / 120 064 (10),
`graph + sequencer` 71 386 / 71 680 (294), `libc` 330 / 512 (182), `storage + ota` 20 058 / 20 224
(166), `ui (the rest)` 133 280 / 133 376 (96), `usb + midi` 4 210 / 4 352 (142), `voice + mod`
17 576 / 17 664 (88). Ninguno se pasó; no se tocó ningún cap.

## 3. Pruebas

- **[HOST]** `tools/gen_param_desc.py build/gen` verde (228 etiquetas, 223 del build por defecto, 70
  tablas de nombres, 68 por defecto).
- **[HOST]** `tests/param_format_test`: `ok (127 TP + 76 GP descriptors x 65536 values, 9-byte contract
  held)`.
- **[HOST]** `tests/descdump` (compilado con clang local y generado con el build por defecto) produce un
  JSON **idéntico byte a byte** al de la línea base (`build/f3check/desc.json`, 119 442 B), y la variante
  `-DFELUCCA_FM4=1` compila y ejecuta con las tablas condicionales.
- **[HOST]** Compilación con clang local de `analog_sync_test`, `chorus_rate_test`, `control_map_test`,
  `editor_test`, `engine_param_test`, `noise_test`, `param_sweep_test`, `additive_test`, `drumx_test`,
  `engine_options_test`, `fm6_test`, `mod_test`, `motion_test`, `preset_audit_test`, `wavetable_test`
  (sin errores de sintaxis; `mod_test` no enlaza en Windows por `pipe()` POSIX, igual que antes).
- **[CI]** `target build` run `52963065156`: success, AC791N + presupuestos + `margin_gate` + WASM nativo.
- **[CI]** `coherence`: success. `emulator` y `release package`: ver run del commit de release.
- **[WASM]** La construcción y comparación nativa/WASM corren dentro de `target build` (ver run).
- **[FÍSICO]** **[NO MEDIDO]**: no hay FM-1 conectada; no se flasheó.

## 4. Pendientes que pasan a la siguiente fase

- `graph (the pages)` queda con 10 B libres y `core` con 154: cualquier cambio de código en esas rutas
  necesita medir en `target.yml` antes de acumular.
- La Fase 4/16 de POOL y LOWBUF (documento `docs/PHASE04_POOL_LOWBUF.md`) empieza con estos números:
  POOL libre 12 192 B (piso 8 192), LOWBUF libre 5 924 B (piso 1 024), RAM libre 9 836 B.
- Pendientes heredados sin cambio: H1/H2, issue #113, JEDEC `0xB36014`, pilas pintadas/core 1 en FM-1,
  todos **[NO MEDIDO]** sin unidad física.
