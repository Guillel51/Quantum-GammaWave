# Fase 3/16 — RAM, DATA, BSS y STACK: segunda ronda de margen

Fecha: 2026-12-31
Base: v3.6.26 (`d203ba0e`, cierre Fase 2/16). Commits de árbol: `fec57f17` y `5748cea6`.
Evidencia de build: run target `52910038514` (commit `5748cea6`, AC791N + presupuestos + WASM).
Estado físico FM-1: **[NO MEDIDO]** (no hay unidad conectada; no se flasheó ni se tocó la FM-1).

No se cambiaron límites del linker, presupuestos, caps, pisos, reservas ni flags `--allow-growth` del
workflow. Todo el margen se ganó con código, tamaños de arena y una simplificación de temporales de stack.

## 1. Auditoría de memoria (ELF AC791N v3.6.26 y run `52910038514`)

### 1.1 Ventanas y secciones

Evidencia **[ELF AC791N]**: `build/f3check/run_5748/ac/felucca.elf` (artefacto `ac791n-5748cea6...`),
`resources.json` y `budget.json` del mismo run.

| Sección / ventana | v3.6.26 (Fase 2) | Fase 3 run `52910038514` | Delta |
|---|---:|---:|---:|
| `.data` | 876 B | 876 B | 0 |
| `.bss` | 87 740 B | 87 592 B | **−148 B** |
| `.data + .bss` (suma de secciones) | 88 616 B | 88 468 B | −148 B |
| Ventana RAM usada / libre (incluye 20 B de hueco de alineación) | 88 636 / 9 668 B | **88 488 / 9 816 B** | **+148 B libres** |
| `.pool` usado / ventana POOL libre | 308 300 / 12 192 B | 308 300 / 12 192 B | 0 |
| `.lowbuf` usado / libre | 26 844 / 5 924 B | 26 844 / 5 924 B | 0 |
| `.noinit` usado / libre | 11 812 / 3 884 B | 11 812 / 3 884 B | 0 |
| `.ram_text` usado / libre | 3 904 / 1 072 B | 3 904 / 1 072 B | 0 |
| Imagen / XIP libre | 580 980 / 3 326 B | **580 948 / 3 358 B** | **−32 B imagen / +32 B libres** |
| `.text` | 578 084 B | 578 052 B | −32 B |

Pisos y reservas: RAM libre 9 816 B (piso 4 096), POOL libre 12 192 B (piso 8 192), LOWBUF libre 5 924 B
(piso 1 024), NOINIT libre 3 884 B, RAMTEXT libre 1 072 B, XIP libre 3 358 B (reserva 2 304; quedan
1 054 B sobre la reserva; 738 B bajo el ideal de 4 096, aceptado en el snapshot para la ronda
`param_desc_t` 12→8 B).

### 1.2 Objetos y buffers principales (RAM estática)

Evidencia **[ELF AC791N]**, `tools/mem_report.py --elf ... --top N --check`:

- `.bss` (mayores): `AF_S_DATA_B` 10 070, `trk[5]` 10 040 (`track_t` 2 008 B/pista), `WT_GEN` 6 192,
  `eng_arena[5]` 6 000 (1 200 B/pista), `fm6_exp2_tab` 4 100, `upf` 3 728, `SINE` 2 050, `abuf` 2 048,
  `AI16_DATA_B` 1 955, `vpool[17]` 1 768 (104 B/voz), `rc` 1 688, `slot_arena[17]` 1 564 (92 B/slot),
  `lz4_arena` 1 408, `song_idx` 1 320, `dx_core[2]` 1 320.
- `.pool`: `dly_buf` 131 072, `cv_buf` 59 520, `rv_buf` 32 768, `sl_buf` 32 768, `AF_M_DATA_B` 7 654,
  `up_bank` 6 160, `reel` 4 992, `cho_buf` 4 096, `undo_st` / `song_keep` / `proj_wire_u` /
  `proj_slot_cold3` / `mut_anchor` 3 840 cada uno, `comb_ring` 3 072, `main_scratch` 1 368.
- `.noinit`: `proj_slot_hot[2]` 7 680, `proj_slot_cold2` 3 840, crash/debug/panel/settings.
- `.lowbuf`: `qg_scratch` 8 144, `sec_stage` 7 946, `AI12_DATA_B` 3 835, `AF_L_DATA_B` 1 985,
  `KC_DATA_B` 1 982, `DSTYLE_B` 1 218, `fm6_patch[5]` 780, `scope_snap` 512, `pc_orig` 436.

### 1.3 Motores, voces, FX, UI y secuenciador

- **Por voz**: `vpool` 1 768 B (17 × 104 B). Se revisaron `V()` y `voice_t`: campos como `t_on`,
  `t_off` y `prio` los usa la política de robo (tests `timing_out_test.c`, `voice_steal_test.c`);
  no se retiraron.
- **Por pista**: `eng_arena` guarda un solo motor activo por pista (unión), `slot_arena` un solo motor por
  slot. `trk[5]` es el estado de pista; no se añadió estado duplicado.
- **Motores**: `fm6_note_t` mide exactamente 300 B (4 notas = 1 200 B); `drum_lane_t` 8 × 112 B = 896 B;
  `drw_vc_t` 92 B; `ad_vc_t` 68 B; `nz_slot_t` 12 B. Todos con alineación máxima 4, verificada con
  `_Static_assert(_Alignof(...) <= 4)`.
- **FX y buffers de audio**: `dly_buf`, `rv_buf`, `sl_buf`, `cho_buf`, `cv_buf`, `abuf`, `SINE` y
  `comb_ring` no se comprimieron ni se movieron; no se agregó coste en tiempo real.
- **UI**: `AF_S_DATA_B`/`AI16_DATA_B` (fuentes), `ed_out` 600, `favorites` 520 y `cv_buf` 59 520 se
  mantienen. El estado de backup `ed_bk_settings` 612 B (`.pool`) y `persist_saved` 612 B (`.bss`)
  coexisten a propósito: `ed_bk_settings` es la foto de settings exportable durante un backup y
  `persist_saved` la copia viva de recuperación; no se solaparon.
- **Secuenciador**: `dk` 1 124 B en `ui_input.c` (dados/undo), `step_t` 17 B, `step_t[64]` = 1 088 B;
  `main_scratch` 1 368 B en `.pool` ya compartido por GEN/SEQ/legacy/backup. No se movió `dk` a
  `.pool`/`.noinit` (sin margen para el gate y sin garantía de no conflicto con SysEx/backup).

### 1.4 Stacks y llamadas

Evidencia **[ELF AC791N]** con `tools/stack_scan.py`, `stack_depth.py`, `stack_worst.py` sobre el
disassembly del mismo run (`build/f3check/run_5748/ac/felucca.dis`).

| Medida | v3.6.26 (Fase 2) | Fase 3 | Delta |
|---|---:|---:|---:|
| Peor cadena usuario (lower bound por llamada indirecta) | 7 636 B (54 % de 14 080) | **5 512 B (39 %)** | **−2 124 B** |
| Frame `edit_param` | 3 564 B | **1 388 B** | **−2 176 B** |
| Frame `ed_handle` | 2 572 B | 2 572 B | 0 |
| Frame `fm1_main` | 1 376 B | 1 376 B | 0 |
| Frame `ui_input_frame` | 1 116 B | 1 116 B | 0 |
| Frame `up_load` | 800 B | 800 B | 0 |
| ISR ALNK0 (cadena con FX/reverb) | 756 B | 756 B | 0 |
| ISR TIMER5 (SysEx/anuncio) | 472 B | 472 B | 0 |
| Supervisor anidado ALNK0 + TIMER5 | 1 228 / 7 808 B (16 %) | 1 228 / 7 808 B (16 %) | 0 |
| Core 1 `fm1_c1_main` | desconocido estático | desconocido estático | — |

La causa principal del frame de `edit_param` era `seq_tool_apply` inlineado con tres arrays
`step_t[NSTEP]` (`tmp`, `pool`, `out`, 3 × 1 088 B). `ed_handle` conserva su frame de 2 572 B por
ramas con buffers inlineados; su cadena real es la nueva peor cadena (5 512 B), con llamada por
registro en `up_load`/`lz4` (lower bound).

Recursión: no se encontró recursión accidental en las cadenas; el test existente
`a function that only calls itself` queda en verde en CI.

High-water / canary: el firmware ya pinta las pilas de core 0 y core 1 al arranque
(`hal/fm1_stack.h`, `fm1_stk_paint`, `fm1_c1_stk_report`) y conserva la marca en el registro de
crash/consola `stack`; los tests `c1_stack_test.c`, `c1_stack_paint_test.py`,
`crash_report_test.c` y `stack_tools_agree_test.py` cubren el plan y el escaneo. No se añadió estado
persistente ni se redujo esa instrumentación. El valor físico de core 0/core 1 en la FM-1 sigue siendo
**[NO MEDIDO]**; el número estático no sustituye la lectura de la pila pintada en la unidad.

## 2. Optimizaciones aplicadas

### 2.1 Arenas de motor y slot: −148 B de `.bss`

- `ENG_ARENA_BYTES`: 1 216 → **1 200 B**. FM6 ocupa exactamente 4 × 300 B = 1 200 B y DRUM
  8 × 112 B = 896 B; los 16 B sobrantes por pista eran reserva sin uso (5 × 16 = 80 B).
- `SLOT_ARENA_BYTES`: 96 → **92 B** (17 slots). `drw_vc_t` mide 92 B (9 parciales WHEEL);
  `ad_vc_t` 68 B; `nz_slot_t` 12 B. La unión pasa de `uint64_t align` a `uint32_t align`: todos los
  miembros tienen alineación ≤ 4, ahora probado con `_Static_assert(_Alignof(...) <= 4)` en
  `eng_wheel.c`, `eng_additive.c` y `eng_noise.c`; no hay acceso desalineado ni cambio de precisión
  (se conservan todos los campos y tipos). Ahorro 17 × 4 = 68 B.
- Total: **−148 B** en `.bss` (RAM libre 9 668 → 9 816 B). `tests/six_parts_size_test.py` y
  `docs/SIX_PARTS_READINESS.md` se actualizaron a 1 200 B y 92 B; el coste de una sexta parte baja de
  4 462 a 4 442 B.

### 2.2 Stack: un temporal compartido y EUCLID in-place en `seq_tool_apply`

En `firmware/src/seq.c`:

- Un solo `step_t tmp[NSTEP]` para `SQOP_ROTL`/`SQOP_ROTR` y `SQOP_EUCLID` (antes tres arrays:
  `tmp`, `pool`, `out`).
- `SQOP_EUCLID` escribe el resultado in-place sobre `t->step` después de copiar el material a `tmp`;
  ya no necesita `out[NSTEP]` ni el `memcpy` de vuelta. El resultado es el mismo que antes
  (`tests/seq_tools_test.c` en verde).
- Se probó `__attribute__((noinline))` para aislar todavía más el frame; se descartó porque movió
  ~896 B de cuerpo a `seq.c` y rompió los caps de módulo (`graph + sequencer` +598 B y
  `graph (the pages)` +136 B). Sin `noinline`, la cadena de `edit_param` baja igualmente y el código
  baja 32 B de XIP.
- Resultado **[ELF AC791N]**: frame `edit_param` 3 564 → 1 388 B (−2 176 B); `edit_param` en XIP
  7 002 → 6 972 B; peor cadena de usuario 7 636 → 5 512 B (−2 124 B, 54 % → 39 % de 14 080 B).

### 2.3 Mini mejora UI: distribución de voces en MIXER

En `firmware/src/ui_homeviews.c` (`hv_mix`):

- Cada pista muestra ahora sus voces como **`N/12`** (antes `NV`), es decir, su parte del presupuesto
  compartido de 12 voces; las pistas muteadas conservan la píldora `MUTE`.
- Sin buffers persistentes nuevos, sin cambios en el audio y sin coste de módulo (`graph_home_view`
  mide 3 862 B antes y después; `graph (the pages)` queda en 120 000/120 064 B, 64 B libres; el
  literal algo más largo solo suma bytes de constantes ya dentro de XIP).
- El valor se actualiza con la firma existente (`hv_view_sig` ya incluye `hv_voices`); no se tocó
  el contrato de refresco.

### 2.4 Corrección necesaria de Fase 2 (div 0..9)

El alias `N_DIV -> N_DTIME` de Fase 2 dejó `P_ARATE`, `P_SDIV` y `P_MSDIV` con `max = 57` (58 nombres)
en vez de 9 (10 divisiones), porque `PE()` toma el máximo de `sizeof(N_DTIME)`. Eso rompía el orden
#48 (`ui_test`), disparaba UBSan (`1 << v` con v=57) y hacía fallar el mock del editor web en 3
descriptores. Se fija explícitamente `{..., F_ENUM, 0, 9, 2, N_DTIME}` en los tres; se conserva la
deduplicación de la tabla (40 B de datos) y `N_DTIME`/`DTIME_ORDER` sin cambios.

## 3. Evidencia y gates

- **[HOST]** `tests/seq_tools_test.c`: rc=0, todos los operadores (DUP, HALF, ROT, REV, CLEAR,
  EUCLID, MIRROR, THIN, CRESC) en verde, incluido EUCLID in-place y el clamp de longitud.
- **[HOST]** `tests/six_parts_size_test.py`: verde; `eng_arena[]` +1 200, `slot_arena[]` +92, total
  sexta parte 4 442 B (antes 4 462 B).
- **[HOST]** `tests/descdump.c`: `TP[18]` (RATE), `TP[30]` (DIV), `TP[94]` (DIV) con `max=9`,
  10 nombres; 52 listas `SHOWN`.
- **[HOST]** `tests/ui_render.c` (`--only QUANTUM home_mix`, lint + `mono_check`): rc=0, sin avisos;
  imagen revisada en `build/f3check/mixfinal/ppm/QUANTUM_home_mix.ppm (y GREY/MONO)` con las filas `0/12` legibles y
  sin solapes.
- **[ELF AC791N]** `tests/xip_gate.py` sobre run `52910038514` con snapshot actualizado: `.text`
  578 052 B (+0), XIP 580 948/584 306 B, libre 3 358 B (+1 054 sobre reserva 2 304; −738 bajo ideal
  4 096); `tools/resource_map.py --check`: RAM/LOWBUF/POOL/NOINIT/RAMTEXT/XIP sobre piso.
- **[ELF AC791N]** `tools/mem_report.py --check`: RAM libre 9 816 B, POOL 12 192, LOWBUF 5 924,
  NOINIT 3 884; `tools/stack_scan.py --gate`: peor cadena 5 512 B (39 %), ISR ALNK0 756 B, TIMER5
  472 B, supervisor anidado 1 228/7 808 B.
- **[CI]** run target `52910038514` (commit `5748cea6`): verde (AC791N, presupuestos, márgenes,
  módulos, manifiesto, WASM parity); run emulator `52910038525`: verde; run coherence `52910038469`:
  verde.
- **[WASM]** build WASM/paridad del mismo run `52910038514`: verde.
- **[FÍSICO] [NO MEDIDO]**: sin unidad FM-1 conectada; no se midió pila pintada real, ni latencia, ni
  audio en hardware, ni se flasheó nada.

## 4. Comparación Fase 1 → Fase 2 → Fase 3

| Métrica | Fase 1 (v3.6.25) | Fase 2 (v3.6.26) | Fase 3 (run `52910038514`) |
|---|---:|---:|---:|
| Imagen | 581 232 B | 580 980 B | **580 948 B** |
| XIP libre | 3 074 B | 3 326 B | **3 358 B** |
| `.text` | 578 336 B | 578 084 B | **578 052 B** |
| `.bss` | 87 740 B | 87 740 B | **87 592 B** |
| RAM ventana libre | 9 668 B | 9 668 B | **9 816 B** |
| Reach | 8 628 B | 8 676 B | 8 708 B (límite 10 416) |
| Peor pila usuario estática | 7 636 B (54 %) | 7 636 B (54 %) | **5 512 B (39 %)** |
| Frame `edit_param` | 3 564 B | 3 564 B | **1 388 B** |
| `graph (the pages)` libres | 236 B | 64 B | 64 B (sin cap nuevo) |
| `ui (the rest)` libres | 16 B | 200 B | 230 B |

## 5. Descartes y pendientes

- **`dk` (1 124 B) a `.pool`/`.noinit` o solapado con `main_scratch`**: descartado. El margen de
  POOL/NOINIT no admite el movimiento sin `--allow-growth`, y solapar `dk` con `main_scratch`
  arriesga corrupción con SysEx/backup/editor concurrente (1 124 + 256 > 1 368 B).
- **`ed_bk_settings` / `persist_saved`**: no se fusionaron; son estados con vidas distintas (foto de
  backup vs. copia persistente de recuperación). Queda como candidato de fase posterior con prueba de
  concurrencia.
- **`voice_t` 104 B**: no se recortaron `t_on`/`t_off`/`prio`; los tests de robo y timing dependen de
  ellos.
- **`noinline` de `seq_tool_apply`**: descartado por caps de módulo, no por stack (el inlining con un
  solo temporal ya reduce el frame).
- **Compresión de buffers de audio**: descartada por coste en tiempo real; no se tocó el DSP.
- **Pendiente de siguiente ronda**: `param_desc_t` 12→8 B (~756 B de datos) para alcanzar el ideal de
  4 096 B de XIP; reducir el frame de `ed_handle` (2 572 B) fraccionando sus ramas con buffers;
  lectura física de pilas pintadas/core 1 en FM-1 y pendientes heredados H1/H2, issue #113 y JEDEC
  `0xB36014`, todos **[NO MEDIDO]**.
