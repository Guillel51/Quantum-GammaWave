# RAM / POOL / LOWBUF / NOINIT — auditoría BEFORE (2026-12-02)

Commit auditado: `f395c1fe` (v2.42.16). Evidencia **estática del ELF del build AC791N**
(`readelf -SW build/felucca.elf`, `readelf -sW`, `build/felucca.map`) más `tools/resource_map.py` y
`tools/mem_budget.py`. **No hay mediciones de una FM-1 en este documento** y no se presentan como tales.
`tools/ram_report.py` no pudo ejecutarse: requiere `JIELI_TOOLCHAIN` en el entorno y aquí el build corre en
contenedor, así que el símbolo se leyó del ELF con `readelf` (la tabla de símbolos es independiente de la
arquitectura).

## 1. Regiones

| región | usado | ventana | libre | piso | procedencia |
| --- | --- | --- | --- | --- | --- |
| `.data` | 852 | — | — | — | ELF §6 |
| `.bss` | 92 124 | — | — | — | ELF §7 |
| `.data+.bss` | 92 976 | 98 304 | **5 328** | 4 096 | `resource_map` |
| `.pool` | 310 496 | 317 664 | 10 016 | 8 192 | `resource_map` |
| `.lowbuf` | 30 196 | 32 768 | 2 572 | 1 024 | `resource_map` |
| `.noinit` | 15 696 | 15 696 | **0** | 0 | ELF §11 |
| `.c1_stacks` | 7 168 | — | — | — | ELF §9 |
| RAMTEXT | 11 116 | 11 360 | 244 | — | `resource_map` |
| XIP (imagen) | 582 620 | 584 306 | 1 686 | 2 048 (corto 362) | `resource_map` |

## 2. Mayores consumidores, por símbolo (ELF real, no el mapa global)

`.bss` — 790 objetos, 108 812 B contados: `trk` 10 040, `WT_GEN` 6 192, `eng_arena` 6 080,
`fm6_exp2_tab` 4 100, `AI12_DATA_B` 4 024, `ANALOG_PRESETS` 2 482, `SINE` 2 050, `abuf` 2 048,
`WT_COEF` 2 048, `KC_DATA_B` 1 982, `AI16_DATA_B` 1 954, `slot_arena` 1 632.

`.pool` — 41 objetos, 179 415 B: `cv_buf` 59 520, `sl_buf` 32 768, `rv_buf` 32 768, `undo_st` 7 680,
`AF_M_DATA_B` 6 316, `up_bank` 6 160, `comb_buf` 5 120, `reel` 4 992, `rpre_buf` 4 096, `cho_buf` 4 096,
`song_keep` 3 840, `proj_wire_u` 3 840.

`.lowbuf` — 12 objetos, 30 194 B: `proj_scratch` 8 140, `sec_stage` 7 946, `AF_L_DATA_B` 4 948, `st_buf` 3 840,
`midi_sel_on` 1 024, el resto por debajo de 1 KB.

`.noinit` — 10 objetos, 15 696 B: `proj_slot` **15 360** (los cuatro slots persistentes) y 336 B de récords de
crash, `felucca_dbg`, `panel`, `settings`, `bootguard`.

## 3. Candidatos, y qué se decidió con cada uno

| candidato | B | estado | por qué |
| --- | --- | --- | --- |
| `midi_sel_on[16][64]` | 1 024 | **PASS (ya óptimo)** | 16 canales × 128 notas × 4 bits, empaquetado a mano: no hay byte que quitar sin perder información |
| `SINE` 1 024 entradas + `fm6_exp2_tab` | 6 150 | **SKIPPED** | se generan en el arranque y los leen los ISR de audio: moverlas a Flash costaría 6 150 B de XIP (que está 362 B bajo su piso) y las rutas de audio no pueden leer Flash |
| `AI12_DATA_B`/`AI16_DATA_B`/`KC_DATA_B` | 7 960 | **FAIL como ahorro de RAM** | existen para devolver 456 B de XIP (v2.42.13). Revertirlas devuelve 7 960 B de RAM pero se lleva 456 B de XIP, que hoy no hay: el cambio empeora la región más comprometida |
| `ANALOG_PRESETS` (`.bss`) | 2 482 | **SKIPPED** | es la biblioteca de fábrica ya decodificada (`preset_t` escribible). El original `const` está en Flash tras `QG_PRESET_SOURCE`: moverla costaría 2 482 B de XIP |
| `proj_slot[4]` (NOINIT) | 15 360 | **SKIPPED** | el pedido prohíbe reducir slots persistentes sin autorización y sin demostrar alternativas |
| `cv_buf`/`sl_buf`/`rv_buf`/`comb_buf`/`rpre_buf`/`cho_buf` | 138 368 | **SKIPPED** | buffers de audio simultáneos; compartirlos exige demostrar solape temporal en el ISR y en el segundo núcleo. Sin esa prueba no se tocan |
| `undo_st`/`song_keep`/`proj_wire_u`/`reel` | 20 352 | **NOT MEASURED** | hace falta el ciclo de vida de undo/autosave por estado; no se dedujo del nombre |
| `proj_scratch`/`sec_stage` | 16 086 | **NOT MEASURED** | su tamaño máximo real depende de `proj_pack`/OTA: hay que medirlo con proyectos del tamaño máximo |
| pilas `.c1_stacks` | 7 168 | **NOT MEASURED** | el high-water mark necesita la unidad; el host no sirve como prueba |
| `up_bank` | 6 160 | **SKIPPED** | es la banca de presets de usuario que lee la copia de seguridad (`editor_backup.c`); cargarla bajo demanda cambia el contrato de backup |

## 4. Conclusión de esta revisión

No hay un ahorro de RAM **seguro y demostrado** que se pueda aplicar hoy sin empeorar XIP o sin cambiar el
contrato de persistencia o de audio. Lo que sí queda hecho: la tabla BEFORE por símbolo (que no existía a este
nivel de detalle), la lista de candidatos con su tamaño real y la razón de cada descarte. Los tres que merecen la
próxima fase, en orden de valor:

1. `proj_scratch` (8 140) y `sec_stage` (7 946): medir su uso máximo real con un proyecto de tamaño máximo y con
   una actualización OTA; si sobra, recortar es RAM ganada sin tocar audio.
2. `undo_st` + `song_keep` (11 520): definir el ciclo de vida (¿existe undo cuando no hay edición abierta?).
3. `up_bank` (6 160): banco bajo demanda con la copia de seguridad adaptada, no al revés.
