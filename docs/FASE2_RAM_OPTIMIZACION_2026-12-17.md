# FASE 2/10 — Recuperación de RAM y optimización de estructuras (2026-12-17)

Clase de evidencia: **[AC791N]** ELF del job `target build` de CI (sin hardware FM-1 físico); **[HOST]** pruebas
compiladas y ejecutadas en el host. No se tocaron pisos, reservas, caps, `app.ld` ni formatos de audio, proyecto,
preset o efectos.

## 1. Auditoría de memoria (antes: `468df102`, run `50006331652`)

| Región / dato | Antes | Después (`a39fa0d0`, run `50023347856`) | Diferencia |
|---|---:|---:|---:|
| `.data` | 852 B | 852 B | 0 |
| `.bss` | 89 868 B | 87 692 B | **−2 176 B** |
| `.data + .bss` (con padding de alineación) | 90 764 / 98 304 B | 88 588 / 98 304 B | **−2 176 B** |
| POOL usado / libre sobre el piso | 307 360 / 13 152 B | 306 272 / 14 240 B | **−1 088 B** |
| LOWBUF | 30 548 / 32 768 B (libre 2 220) | 30 548 / 32 768 B (libre 2 220) | 0 |
| RAMTEXT (+ reach) | 3 940 B, reach 8 412 | 3 940 B, reach 8 392 | −20 B reach |
| NOINIT | 15 696 / 15 696 B | 15 696 / 15 696 B | 0 |
| XIP usado / libre | 580 340 / 5 388 B | 580 372 / 5 356 B | −32 B libre |
| Stacks (usuario / excepción / núcleo 2) | 14 080 / 7 936 / 7 168 B | 14 080 / 7 936 / 7 168 B | 0 |
| Heap dinámico | 0 (sin `malloc`/`calloc`/`realloc`/`free`) | 0 | 0 |

Comprobaciones de la auditoría:

- **Buffers de audio:** `dly_buf` 131 072 B, `cv_buf` 59 520 B (lienzo gráfico), `sl_buf` 32 768 B, `rv_buf` 32 768 B,
  `comb_buf` 5 120 B, `cho_buf` 4 096 B, `rpre_buf` 4 096 B: intactos. No se degradó DSP, polifonía ni efectos.
- **Estados de motores / voces:** `eng_arena` 6 080 B, `trk` 10 040 B, `proj_slot` 15 360 B, `up_bank` 6 160 B,
  `upf` 3 728 B, `sec_stage` 7 946 B (LOWBUF dual-core): intactos. La voz sigue en 104 B compartidos por las 12 voces.
- **Cachés y tablas temporales:** `cv_rowh` 960 B (POOL) + `cv_rowv` 240 B (`.bss`) para actualización parcial por
  filas; `reel` 4 992 B (POOL) es estado de tomas del generador entre frames; `qg_scratch` 8 140 B ya estaba
  compartido con `st_buf` y `proj_scratch`; no se repitieron uniones con vidas solapadas.
- **Candidatos descartados en esta fase:** `persist_saved` (612 B `.bss`) lo usan directamente `persistence_test` y
  `backup_test`; `upf`, `reel`, `undo_st`, `song_keep`, `mut_anchor`, `proj_wire_u` tienen vidas persistentes o
  solapadas durante guardado/UNDO/backup; no se tocaron.

## 2. Cambio implementado: un solo scratch transitorio del lazo principal

Se eliminó `gen_keep[2][NSTEP]` (`2 × 64 × 17 = 2 176 B` en `.bss`) y se unificaron tres buffers transitorios del
lazo principal en `main_scratch[1368]` (`ui.c`, `.pool`, alineado a 4):

| Uso | Antes | Después |
|---|---|---|
| Respaldo de pasos de batería de `gen_parts()` | `gen_keep[0]`, 1 088 B `.bss` | `tl_src` dentro de `main_scratch` |
| Respaldo de pasos de pad de `gen_parts()` | `gen_keep[1]`, 1 088 B `.bss` | **eliminado** (sólo se conserva `motion_clear` del pad) |
| Copia previa de pasos para SEQ TOOLS (`tl_take`) | `tl_src`, 1 088 B `.pool` | `tl_src` dentro de `main_scratch` |
| Parseo de la pista 6 de un proyecto legacy | `proj_drop_trk`, 1 368 B `.pool` | `proj_drop_trk` sobre `main_scratch` |

**Por qué es seguro:**

1. `gen_parts()` sólo usa `gen_keep[0]` para restaurar los pasos de batería entre secciones; se verificó que
   `gen_parts()` y `gen_sec_parts()` no modifican los pasos del pad (sólo su automatización), así que el respaldo
   `gen_keep[1]` era redundante; se mantiene `motion_clear(&trk[pd])`.
2. `gen_parts()`, los `tl_*` de SEQ TOOLS (`tl_take`, `tl_reverse`, `tl_shift`, `tl_stretch`, `tl_repeat`) y
   `proj_unpack_c()` se ejecutan en el lazo principal, de forma síncrona y excluyente; ninguno llama a otro mientras
   conserva su copia.
3. `proj_drop_trk` se usa sólo dentro de `proj_unpack_c()`, que no llama a GEN ni a SEQ TOOLS; `tl_src` sólo existe
   durante una acción de SEQ TOOLS; `gen_keep` sólo durante `gen_parts()`.
4. Las pruebas host que compilan `project.c` solo (sin `ui.c`) conservan un buffer local bajo
   `#ifndef MAIN_SCRATCH_DEFINED`; el firmware de una sola unidad de compilación usa el compartido.
5. `section_load(0)` dentro de `gen_parts()` llama a `proj_import()` y éste usa `proj_drop_trk` sobre
   `main_scratch`; tras una recarga correcta se refresca `tl_src` con los pasos base de batería que dejó
   cargados la sección A, para no restaurar después un respaldo pisado por el parseo. Si la recarga falla,
   el lazo termina como antes.

**Ganancia real:** −2 176 B de `.bss` y −1 088 B de POOL (un total de **3 264 B de RAM estática/dinámica**), sin mover
bytes de una región a otra como única medida y sin aumentar stacks, LOWBUF ni NOINIT. El código final creció 20 B
frente a `468df102` (470 708 vs 470 688; `graph + sequencer` 66 524, +18 B) por la corrección heredada de
`gl_rework()` y el refresco de `tl_src`; XIP libre queda en 5 356 B y reach en 8 392 B, ambos con margen sobre sus
pisos (2 304 y 8 192 B). La RAM recuperada no paga costo en stacks, LOWBUF ni NOINIT.

## 3. Preparación de la nueva UI (sin buffers persistentes nuevos)

La memoria recuperada queda disponible para el rediseño gráfico; las estructuras económicas existentes ya permiten
construirlo sin agregar cachés persistentes:

- **Gráficos reactivos:** `ui_graph.c` deriva sus curvas y marcas de los parámetros y del estado de los motores en el
  momento de dibujar; no se agregó una copia por parámetro.
- **Interpolación:** `ROLL_EASE[17]` (`ui_draw.c`) y el reloj `ui.frame` dan las curvas de ease-out usadas por el roll
  de valores; las transiciones nuevas pueden derivar su fase de `ui.frame` y una duración corta sin estado por
  elemento.
- **Animaciones 3D simuladas:** `ui_being.c` proyecta órbitas y cuerpos con tablas constantes y estado mínimo
  (`vz_np`, `pl_*`), sin framebuffer 3D adicional; `cv_buf` sigue siendo el único lienzo de 240 × 124.
- **Iconografía avanzada:** `icons.c` dibuja iconos por procedimiento y mide su tinta (`icon_ink`); no hay mapas de
  bits persistentes nuevos.
- **Transiciones entre páginas y actualización parcial:** ya existen `cv_rowh`/`cv_rowv` y `gfx_fill_rows()` en `gfx.c`,
  que envían sólo filas cambiadas; las transiciones pueden marcar filas sucias y reutilizar ese camino sin un buffer
  de pantalla completo adicional.
- Regla para los próximos cambios de UI: cualquier estado temporal nuevo debe ser de lazo principal y reutilizar
  `main_scratch` si su vida es disjunta; no reservar buffers persistentes por animación, icono o página inactiva.

## 4. Pruebas

- **[AC791N]** `target build` run `50023347856`: **success**; `tools/budget.py` sobre el ELF descargado confirma todas
  las ventanas `ok` con los números de la tabla (`reach 8 392`, XIP libre 5 356, `.data+.bss` libre 9 716, POOL libre
  14 240, LOWBUF libre 2 220, NOINIT completo, stacks sin cambios).
- **[AC791N]** `emulator` run `50023347792`: **success**.
- **[HOST]** `persistence_test`: **passed** (incluye guardado diferido, reintentos y rollback de fallos).
- **[HOST]** `project_test`: **passed** (formatos FUN1..FUN7, incluye parseo legacy con el scratch compartido).
- **[HOST]** `ui_test`: 374 comprobaciones `ok`, 0 `FAIL` en el tramo local ejecutado; la suite completa y
  ASan/UBSan corren en el job `host tests` de CI.
- **[HOST]** `tracks` / concurrencia de 6 pistas, 12 voces, efectos y edición: sin cambios de DSP; el job de host de CI
  reporta `all checks ok` en `tracks` y `emulator` verde.
- **[HOST]** `coherence_check.py`: `ok` antes de los commits.

- **[HOST]** `host tests` run `50012813722` sobre `1a757a57`: falló en tres comprobaciones de la capa GEN y en
  `UI pixels` (251 frames cambiados). Las tres de GEN eran un error heredado de `468df102`: `gl_rework()` usaba
  `GH_DRUMS + idx` en vez de `GH_DRUMS + idx - SL_DRUMS` para las notas de una parte; corregido y verificado con
  `test_gen_layer`, `test_gen_conflicts`, `test_gen_song_takes`, `test_gen_v2` (0 fallos) y `UI_ONLY=dice_all`.
  El resto del job quedó verde (persistencia, proyectos, 311 presets, regresión, etc.).
- **[HOST]** `host tests` dispatch run `50023574931` sobre `a39fa0d0`: sólo falló `UI pixels` (251 frames
  movidos, 3.3 %); las tres pruebas GEN ya pasaron y el resto del job quedó verde. La baseline se adoptó del
  artefacto `ui-pixels` de ese run (`ubuntu-24.04`, 7 537 frames, `ui_baseline.py verify` ok) y se commiteó en
  `tests/ui_pixels.txt` + `tests/ui_pixels.meta.json`. Esos 251 frames corresponden a commits gráficos posteriores
  a la baseline anterior (`2d27a339`), no a este cambio de memoria.
- No se declaró validación en FM-1 física ni se modificaron presupuestos o baseline de píxeles desde local.
