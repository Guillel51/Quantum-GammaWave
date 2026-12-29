# FASE 6/12 — RAM, POOL, LOWBUF, NOINIT, BUFFERS Y DISTRIBUCIÓN

Fecha: 2026-12-29. Versión que entrega: **v3.6.15** (el reparto de las cuatro imágenes entre ventanas, §3.1). Clases de medición: **AC791N
estático** (`build/elf/felucca.elf`, el ELF del último build de destino) y **HOST** (`python3`, tests). No hay unidad:
nada de este documento es una medida del FM-1.

## 1. El mapa, medido hoy

AC791N estático, ELF de v3.6.14 (`tools/budget.py`, `tools/memmap.py`, `tools/resource_map.py`):

| Ventana | Usado | Longitud | Libre | Piso | Estado |
|---|---|---|---|---|---|
| XIP (app slot) | 581 072 → 581 136 | 584 306 | **3 234 → 3 170** | 2 304 | ok — **866 B sobre el piso** |
| RAM (`.data` + `.bss`) | 88 648 → **92 488** | 98 304 | **9 656 → 5 816** | 4 096 | ok |
| POOL (incluye `.c1_stacks` 7 188) | 311 648 → **308 300** | 320 512 | **16 032 → 12 212** | 8 192 | ok |
| LOWBUF | 26 840 | 32 768 | **5 928** | 1 024 | ok |
| NOINIT | 15 652 → **7 972** | 15 696 | **44 → 7 724** | — | ok — **v3.6.15 libera 7 680 B acá** (§3.1) |
| RAMTEXT | 3 848 | 5 008 | 1 160 | — | ok, alcance de llamada 8 600 (piso 8 192) |

Pilas: usuario 14 080 B, excepción 7 936 B (con 128 B de hueco sobre NOINIT desde v3.5.99), `.c1_stacks` 7 188 B
dentro de POOL.

Contra el mapa histórico de v3.6.12 que pidió el plan: RAM 9 656 → **9 656**, POOL 16 032 → **16 032**, LOWBUF
5 928 → **5 928**, y XIP sobre el piso 1 038 → **866** (‑172: la fase 3 de esta campaña gastó
esos bytes en el gate del watchdog y la recuperación del core 1). La distribución no cambió; el margen de XIP sí.

## 2. Inventario de buffers (tamaños del ELF)

| Buffer | Bytes | Ventana | Vida | Compartido |
|---|---|---|---|---|
| `dly_buf` | 131 072 | POOL | la sesión | no: es la línea de delay de 4 s, funcional |
| `cv_buf` | 59 520 | POOL | la sesión | no: canvas 240×248 |
| `rv_buf` / `sl_buf` | 32 768 cada uno | POOL | la sesión | no: reverb y slicer |
| `proj_slot[4]` | **15 360** | **NOINIT** | la sesión | no: cuatro proyectos residentes |
| `trk` | 10 040 | `.bss` | la sesión | no: estado por pista |
| `qg_scratch` | 8 140 | LOWBUF | por llamada | **sí**: es `proj_scratch` y el `st_buf` del driver de flash |
| `sec_stage` | 7 946 | LOWBUF | una sección | no: la sección que entra, escrita por el lazo y leída por el ISR |
| `WT_GEN` | 6 192 | `.bss` | la sesión | no |
| `up_bank[4]` | 6 160 | POOL | la sesión | no: bancos de presets de usuario para el navegador |
| `eng_arena` | 6 080 | `.bss` | la sesión | no: arena de motores |
| `undo_st` / `proj_wire_u` / `song_keep` / `mut_anchor` | 3 840 cada uno | POOL | la sesión | **no: las cuatro co-viven** (ver §3) |
| `upf` | 3 728 | `.bss` | entre callbacks | no: espejo de los presets FM6 |
| `abuf` | 2 048 | `.bss` | la sesión | no: doble buffer del audio del ISR |
| `rc` | 1 688 | `.bss` | la sesión | no |
| `song_idx` | 1 320 | `.bss` | la sesión | no |
| `fm1_crash` + `felucca_dbg` | 96 + 96 | NOINIT | entre reinicios | **diagnóstico: no se toca** |

## 3. Lo que se evaluó, con su número

### 3.1 Entregado en v3.6.15: las cuatro imágenes dejan de vivir en la ventana llena

`proj_slot[4]` ocupaba **15 360 B** de los 15 696 de `.noinit` (98 %), mientras `.bss` tenía 9 656 B libres y POOL
16 032. Las cuatro imágenes no tienen por qué estar en la ventana que está llena:

| Imagen | Antes | Después |
|---|---|---|
| proyecto 0 y 1 (los de la sesión) | `.noinit` | `.noinit` (7 680 B) |
| proyecto 2 | `.noinit` | `.bss` (3 840 B) |
| proyecto 3 | `.noinit` | `.pool` (3 840 B) |

`proj_slot` deja de ser un arreglo: `proj_slot_at(k)` es una tabla de cuatro punteros y `(k & 3u)` mantiene todo acceso
dentro. Es un caché, no la fuente de verdad: la flash lo es, `persist_boot()` llena las cuatro al arrancar y
`proj_import()` valida el hash de cada una. Lo único que cambia es el costo de una imagen fría tras un reinicio: una
lectura de 3 840 B de flash, exactamente lo que ya pasa cuando el hash de una imagen no cierra. `live.dirty` vive en
`.bss` y el arranque lo pone a cero, así que una imagen sin guardar nunca se escribía de vuelta desde RAM aunque
sobreviviera en `.noinit`: no se pierde nada que antes se conservara.

**Medido en el build de destino (`target build` de v3.6.15):** NOINIT 15 652 → **7 972 B** usados (44 → **7 724 B
libres**), RAM 88 648 → **92 488** (9 656 → 5 816 libres), POOL 311 648 → **308 300** (16 032 → 12 212 libres; de paso
bajó el uso, no subió), y el código **no crece**: `storage + ota` 19 802 → **19 790 B** (‑12) y `ui (the rest)` 133 236 →
133 146 (‑90), la tabla de punteros es más barata que la aritmética de índice por 3 840. XIP 581 072 → 581 136 B (3 170 B
libres sobre un piso de 2 304). Ningún cap, piso ni límite se tocó.

**Host:** `project_test`, `persistence_test` (corte de energía incluido), `backup_test`, `editor_test`, `fm6bank_test`,
`motion_test`, `robust_test` y `ui_test` **verdes** con el cambio.

### 3.1bis El registro del primer intento, porque costó encontrarlo

La primera versión llamaba a una función `proj_slot_at()` de verdad y el reparto se escribió a mano sobre ~30 usos.
Compilaba, pero `ui_test` quedó con **4 checks en rojo** («old GM projects load as DRUM's kit», «OCT+ overwrites it»,
«KNOB 3 LOAD, OCT+», «SONG source projects stay unchanged») mientras el árbol sin el cambio pasaba. La causa no era el
reparto: era la migración mecánica de los usos — `sizeof proj_slot[k]` convertido en `sizeof proj_slot_at(k)` (el
tamaño de un puntero, 4 B, en lugar de 3 840) y paréntesis comidos en dos `st_save()`. Corregido eso, y con la tabla de
punteros en lugar de la llamada, las ocho suites pasan y el código incluso encoge. Queda escrito para que la próxima
migración mecánica no repita el camino: los siete suites de persistencia no ven un `sizeof` equivocado, `ui_test` sí.

### 3.2 Unir imágenes de proyecto de 3 840 B: descartado, ya medido

Las cuatro (`undo_st`, `proj_wire_u`, `song_keep`, `mut_anchor`) tienen vidas que **se solapan**: `undo_do` usa
`proj_wire` mientras `undo_st` existe; MUTATE conserva su ancla mientras la canción suena; `song_keep` guarda la
música del PLAY hasta que termina. `docs/RAM_POOL_CONSUMERS_2026-12-09.md §93` midió el corte de `mut_anchor`
contra el escenario de serialización y **no existe**. Unirlas rompe UNDO o la vuelta de la canción.

### 3.3 `upf` contra `proj_wire_u`: descartado

`upf` (3 728, `.bss`) vive entre callbacks durante una sesión de backup, y `proj_wire_u` es justo el staging que usa
el backup (`ED_BK_RAW`). Co-viven.

### 3.4 `qg_scratch` / `proj_scratch` / `st_buf`: ya está hecho

Las fases anteriores unieron el scratch del proyecto con el del driver de flash en un solo buffer de LOWBUF
(`storage.c:91`, alias `proj_scratch` sobre `qg_scratch.b`), con la prueba de no-coincidencia escrita al lado y el
`_Static_assert` del tamaño.

### 3.5 Buffers musicales: no se tocan

`dly_buf` (delay de 4 s), `rv_buf`, `sl_buf`, `cv_buf` (canvas) y `sec_stage` se quedan como están: el plan lo
prohíbe sin una alternativa que conserve la función, y no hay ninguna medida.

### 3.6 Diagnóstico: no se toca

`fm1_crash` (96 B) y `felucca_dbg` (96 B) son la evidencia de los cuelgues. Los 44 B libres de NOINIT son para
instrumentación nueva, no un fondo de reserva.

## 4. Stacks (parser unificado, medido hoy)

`tools/stack_depth.py` sobre el `felucca.dis` del último build de destino, con el modelo de `tools/stack_parse.py`
(el mismo que `stack_worst.py` y `stack_scan.py`, que discrepaban en 4 288 contra 7 636 B y quedaron unificados en la
fase 4/10). Ventana de pila de usuario: **14 080 B**.

| Raíz | Peor camino | % de la ventana |
|---|---|---|
| `_start` (arranque completo) | **7 636 B**, 19 cuadros | 54 % |
| `fm1_main` | 7 632 B, 17 cuadros | 54 % |
| `edit_param` | 5 124 B, 13 cuadros | 36 % |
| `ed_handle` | 4 116 B, 11 cuadros | 29 % |
| `up_load` | 1 544 B, 10 cuadros | 10 % |
| `graph_tech` | 460 B, 12 cuadros | 3 % |

El camino más profundo lo arma `preset_go → up_load → apply_preset_to → fm4_load_preset → fm4_apply → fm6_adopt →
lz4_arena_get → lz4_expand`. Son **cotas inferiores**: las llamadas indirectas no se resuelven, así que el número
real puede ser mayor, y así se reporta. La pila de excepción tiene 7 936 B con 128 B de hueco antes de NOINIT
(v3.5.99) y `.c1_stacks` 7 188 B dentro de POOL. No hay cambio de pila en esta fase.

## 5. Lo que esta fase deja

- `tests/memory_layout_test.py` (nuevo, en la suite): fija los hechos del mapa — las cuatro imágenes de proyecto a
  3 840 B, `proj_slot` a 4 × 3 840, `upf` a 3 728, `qg_scratch` a 8 140, `dly_buf` a 128 KiB, los
  `_Static_assert` de `project.c` que congelan esos números, los dos `ASSERT` de `app.ld` que hacen fallar el link
  cuando una ventana se llena (LOWBUF, NOINIT), y que `app.ld` y `tools/memmap.py` digan la misma longitud de
  ventana. Un cambio futuro que mueva cualquiera de esos números falla acá antes de llegar al build.
- Este documento con el mapa, el inventario y las tres palancas evaluadas con su número.

## 6. Riesgos y pendientes

1. **NOINIT con 44 B libres** sigue siendo la ventana crítica. La palanca real (3 residentes) necesita el desalojo
   completo y ~500 B de código que hoy no existen: el camino es liberar código primero (fase 7) o subir el tope de
   un módulo con autorización del propietario, que este plan prohíbe.
2. **XIP a 930 B del piso**: cada fase que agregue código gasta de acá. La fase 5 no gastó (revirtió) y la 3 gastó
   108 B netos.
3. **POOL con 16 032 B libres** es el colchón sano: 7 840 B sobre su piso de 8 192. Ahí no hay nada que liberar.
4. **Riesgo de la palanca pendiente**: el caché toca la fuente de verdad de los proyectos del usuario. Cualquier
   intento necesita las siete pruebas de `docs/FASE1_NOINIT_PROJ_SLOT.md §5` verdes **y** la prueba de corte de
   energía (`persistence_test`), antes de tocar `proj_slot`.
