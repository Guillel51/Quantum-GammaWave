# Fase 4/16 — POOL y LOWBUF: inventario, liberación segura, pruebas y FX RACK

Fecha: 2026-12-31
Base: v3.6.28 (`fa982455`, cierre de `param_desc_t` 12→7 B).
Commits de árbol: `c09c6f8c`, `f682e5aa`, `d36d6c86`, `b7b6689c`, `dc7cd024`.
Evidencia de build: run target `52971909457` (commit `dc7cd024`, AC791N + presupuestos + WASM).
Estado físico FM-1: **[NO MEDIDO]** (no hay unidad conectada; no se flasheó ni se tocó la FM-1).

No se cambiaron límites del linker, presupuestos, caps, pisos, reservas, flags `--allow-growth` ni
tamaños máximos de ventana. No se tocó ningún buffer de audio (delay, reverb, chorus, slicer,
DRUM-X, motores, voces, buses) ni su calidad, rango o ruta de mezcla. No hay memoria compartida
entre CPU y DMA ni entre el ISR de audio y el lazo principal.

## 1. Inventario de POOL y LOWBUF

Evidencia **[ELF AC791N]**: `build/f4check/run_dc7/felucca.elf` (artefacto
`ac791n-dc7cd02446f4a0b9618e24ad03d3b72c38687614`) y el `.map` del mismo build. Tamaños en bytes.

### 1.1 POOL (`.pool`, ventana 320 512 B; con pilas `c1_stacks` el spare es 14 176 B)

| Consumidor / categoría | Símbolo | Tamaño | Vida útil | Alineación | Dueño / acceso |
|---|---|---:|---|---|---|
| Delay | `dly_buf` | 131 072 | sesión completa; se limpia por bloques (`fx.c:2099/2133`) | 4 B (`int16_t[]`, base de `.pool` alineada) | `fx.c`; ISR de audio (escritura/lectura por bloque) |
| Reverb | `rv_buf` | 32 768 | sesión; unión de los 4 modelos; `rev_clear()` al cambiar modelo | 4 B (`uint32_t raw[]` como miembro ancho) | `fx.c`; ISR de audio |
| Chorus | `cho_buf` | 4 096 | sesión; línea de retardo del coro | 4 B (`int16_t[]`) | `fx.c`; ISR de audio |
| Slicer | `sl_buf` | 32 768 | sesión; `SL_FR×2` de samples del slice | 4 B (`int16_t[]`) | `slicer.c`; ISR/transporte de audio |
| DRUM-X / motores | `comb_ring` | 3 072 | sesión; `COMB_RINGS×COMB_LEN` de `voice.c` | 4 B (`int16_t[]`) | `voice.c`; DSP de audio |
| Audio buses | — | 0 en POOL | estado y medidores en `.bss` (`fx_vu`, `fx_hold`, `track_t`, `song.g`); no hay buffer propio de bus | — | `fx.c` / `ui_graph.c`; ISR mide, UI lee |
| DMA | — | 0 en POOL | `abuf` (2 048 B) vive en `.bss` del SDK de audio; no se comparte con CPU | — | SDK / audio; uso real de DMA **[NO MEDIDO]** |
| Buffers de mezcla | `dly_buf`, `rv_buf`, `cho_buf`, `sl_buf` | (ya contados) | sin doble buffering añadido ni copia intermedia nueva | — | `fx.c` / `slicer.c`; ISR |
| Proyectos | `proj_slot_cold3` | 3 840 | slot frío de proyecto; se desaloja entre cambios | 4 B (`aligned(4)`) | `project.c`; lazo principal / storage |
| Proyectos | `proj_wire_u` | 3 840 | serialización y backup de editor; por operación | 4 B | `project.c` / `editor_backup.c`; lazo principal |
| Proyectos | `undo_st` | 3 840 | se toma mientras suena la canción; vive hasta el siguiente undo | 4 B | `project.c`; lazo principal |
| Proyectos | `mut_anchor` | 3 840 | ancla de MUTATE mientras está encendido | 4 B | `project.c`; lazo principal (coexiste con `proj_wire_u`, ver §2.3) |
| Proyectos / secuenciador | `song_keep` | 3 840 | copia de la música antes de PLAY; vive hasta restauración | 4 B | `song_main.c`; lazo principal |
| Proyectos / tomas | `reel` | 4 992 | tomas de REEL; persiste en sesión y flash | 4 B | `gen_reel.c`; lazo principal |
| Proyectos / presets | `up_bank` | 6 160 | banca de user presets; persiste en sesión y flash | 4 B | `upreset.c` / `editor_backup.c`; lazo principal |
| Secuenciador / MIDI | `midi_sel_on` | 1 024 | selección de canales MIDI; persiste | 4 B (`uint8_t[][]`) | `midi_control.c`; lazo principal |
| Secuenciador / tomas | `now_h`, `now_t` | 576 / 156 | historial y toma actual de REEL | 4 B | `gen_reel.c`; lazo principal |
| UI / gráficos | `cv_buf` | 59 520 | canvas de dibujo; se redibuja cada frame | 4 B (`aligned(4)`) | `gfx.c`; solo lazo principal |
| UI / gráficos | `cv_rowh` | 960 | caché de filas del canvas; por frame | 4 B | `gfx.c`; solo lazo principal |
| UI / editor | `ed_bk_settings` | 612 | ajustes empaquetados de backup; por operación | 4 B (`persist_t`) | `editor_backup.c`; lazo principal |
| UI / editor | `main_scratch` | 1 368 | scratch transitorio del lazo principal (GEN/SEQ tools, drop de pista, backup, **scope** y **OTA** desde esta fase) | 4 B (`aligned(4)`, `.pool`) | `ui.c`; solo lazo principal |
| OTA (antes) | `ota_stage.hdr`, `.b`, `.mine` | 944 + 512 + 512 = **1 968** | staging de una sesión OTA bloqueante | 4 B | `ota.c`; **eliminado de `.pool`**, ahora en `main_scratch` |
| Motores / fuentes | `AF_M_DATA_B` | 7 654 | datos de la fuente 15 px; solo lectura tras el boot | 4 B | `lz4_tab.c` / `gfx.c`; lazo principal |
| Otros menores | `proj_name`, `nm`, `kr`, enlaces y relleno | < 200 | — | — | — |

Total `.pool` usado: **306 332 B** (antes 308 300 B; −1 968 B).

### 1.2 LOWBUF (`.lowbuf`, ventana 32 768 B)

| Consumidor / categoría | Símbolo | Tamaño | Vida útil | Alineación | Dueño / acceso |
|---|---|---:|---|---|---|
| Proyectos / storage / OTA | `qg_scratch` | 8 144 | unión de scratch del lazo principal: `st_buf` (storage) y `proj_scratch` (proyecto/import) | 4 B (`aligned(4)`) | `storage.c` / `project.c`; lazo principal |
| Secuenciador / canción | `sec_stage` | 7 946 | escena de sección preparada por el lazo principal y tomada por el ISR (`ready`) | 4 B | `song_chain.c`; main escribe, ISR lee con protocolo `ready` |
| Motores / FM6 | `fm6_patch` | 780 | parches FM6 de las 5 pistas; el lazo principal los escribe y marca `fm6_pgen` | 4 B (`uint8_t[][]`) | `eng_fm6.c`; main escribe, ISR consume el parche efectivo |
| UI / iconos | `AI12_DATA_B` | 3 835 | iconos 12 px descomprimidos en boot; solo lectura | 4 B (`aligned(4)`) | `lz4_tab.c` / `gfx.c`; lazo principal |
| UI / fuentes | `AF_L_DATA_B` | 1 985 | fuente 15 px descomprimida en boot; solo lectura | 4 B | `lz4_tab.c` / `gfx.c`; lazo principal |
| UI / teclas | `KC_DATA_B` | 1 982 | glifos de teclas; solo lectura tras boot | 4 B | `lz4_tab.c` / `gfx.c`; lazo principal |
| UI / dados | `DSTYLE_B` | 1 218 | estilos de los dados; solo lectura tras boot | 4 B | `lz4_tab.c` / `song_dice.c`; lazo principal |
| UI / A-B compare | `pc_orig` | 436 | sonido de referencia A/B; vive hasta el siguiente `pc_arm` | 4 B (`ab_snd_t`) | `ui.c`; lazo principal, nunca el ISR |
| UI / scope (antes) | `scope_snap` | **512** | copia lineal de `scope_buf` para un solo dibujo | 4 B | `ui_graph.c`; **eliminado de `.lowbuf`**, ahora en `main_scratch` |
| Otros | relleno de alineación | 6 | — | — | — |

Total `.lowbuf` usado: **26 332 B** (antes 26 844 B; −512 B).

## 2. Liberar margen: cortes aplicados y candidatos descartados

### 2.1 OTA staging dentro de `main_scratch` (−1 968 B en `.pool`)

En `firmware/src/ota.c`, `ota_stage()` tenía tres arrays estáticos propios en `.pool`:
`hdr[944]`, `b[512]` y `mine[512]` (1 968 B). El staging vive ahora en `main_scratch` (1 368 B,
`.pool`, `aligned(4)`, ya existente en `ui.c`):

| Región | Offset en `main_scratch` | Tamaño | Uso |
|---|---:|---:|---|
| `OTA_HDR` | 0 | 944 B | solo `ota_ufw(...)` al principio de la sesión; queda muerto antes de `b`/`mine` |
| `OTA_B` | 0 | 512 B | bloques de lectura/CRC/programación del loader y de la app |
| `OTA_MINE` | 512 | 512 B | lectura espejo del loader oficial en flash para comparar con `OTA_B` |

Prueba de exclusión: `ota_session()` corre bloqueante en el lazo principal
(`main.c: ota_service -> ota_session -> ota_stage`), no llama a `storage.c`, `project.c`,
`editor_backup.c` ni a `graph_home_viz`/`graph_scope`, y el ISR de audio no lee `main_scratch`.
`hdr` se consume una sola vez antes de que empiecen `b`/`mine`; `b` y `mine` no se solapan entre sí.
`_Static_assert(QG_MAIN_SCRATCH_BYTES >= OTA_UFW_HDR && QG_MAIN_SCRATCH_BYTES >= 1024u)` falla el
build si `main_scratch` crece o se encoge. En tests host que incluyen `ota.c` sin `ui.c` no existe
`QG_MAIN_SCRATCH_BYTES` y se usa un único array privado de 1 024 B en `.pool` (mismo solapamiento).

Se midió primero `qg_scratch.b` de `storage.c`: cabía (1 024 ≤ 8 144 B) pero el acceso a través de
la unión `may_alias` hizo crecer `fm1_main` +204 B y rompió el cap de `core` (47 410 > 47 360).
Se descartó por esa medición; `main_scratch` es un `uint8_t[1368]` normal y deja el crecimiento en
+120 B (dentro del cap, 34 B libres).

### 2.2 `scope_snap` dentro de `main_scratch` (−512 B en `.lowbuf`)

`graph_home_viz()` y `graph_scope()` copiaban `scope_buf` a `scope_snap[256]` (512 B en `.lowbuf`)
y sólo usaban esa copia durante el dibujo. Ahora `scope_snap` es un alias de `main_scratch`:

- ambas funciones rellenan los 256 `int16_t` desde `scope_buf` antes de leer la primera muestra
  (`scope_snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)]`), así que no hay estado entre frames;
- dentro del dibujo no se llama a ningún otro usuario de `main_scratch`;
- `_Static_assert(sizeof main_scratch >= SCOPE_N * sizeof(int16_t))` fija 512 ≤ 1 368 B;
- el ISR sólo escribe `scope_buf` (ring existente); el snapshot sigue siendo del lazo principal.

### 2.3 Revisado y no aplicado

- **Audio (delay, reverb, chorus, slicer, DRUM-X, buses)**: no se tocó ningún tamaño ni unión;
  `rv_buf` ya unifica sus cuatro modelos y `dly_buf`/`cho_buf`/`sl_buf`/`comb_ring` se leen y
  escriben por bloque en el ISR. Unirlos entre sí o con CPU/DMA exigiría sincronización que no existe
  y cambiaría la calidad o el comportamiento; prohibido por el enunciado.
- **`mut_anchor` con `proj_wire_u` / `undo_st` / `song_keep` / `sec_stage`**: coexisten (MUTATE
  mientras suena, undo tomado con canción sonando, cable lleno con undo vivo, escena leída por el
  ISR). Es el mismo rechazo medido en `docs/PHASE11_MEMORY_NOInit_REBALANCE.md`; no se repite.
- **`qg_scratch`**: ya es la unión probada de `st_buf`/`proj_scratch`; no se añadió otro dueño.
- **Doble buffering / copias intermedias de mezcla**: no hay copias nuevas; no se añadió doble
  buffering ni se retiró el que protege audio (no hay tearing ni pérdida de audio).
- **Scratch por motor**: `eng_arena`, `vpool`, `slot_arena`, `trk` están en `.bss` y son estado
  vivo; no se movieron ni se recortaron tamaños de configuración fija.
- **Memoria reservada sin uso**: no se encontró ningún array muerto además del solapamiento de
  `hdr`; `DSTYLE_B`, `AI12_DATA_B`, `AF_L_DATA_B`, `KC_DATA_B` y `AF_M_DATA_B` son datos de solo
  lectura usados por el dibujo/boot y se quedan donde estaban.
- **DMA**: no hay región DMA separada en `app.ld`; no se compartió `abuf` ni ningún buffer con DMA.

## 3. Medición antes / después **[ELF AC791N]**

Antes: v3.6.28 `fa982455` (run target `52965024755`). Después: `dc7cd024` (run target
`52971909457`). Ambos con AC791N, presupuestos, `margin_gate`, `image layout` y WASM.

| Medida | v3.6.28 (`fa982455`) | `dc7cd024` | Delta |
|---|---:|---:|---:|
| Imagen flash | 580 184 B | **580 296 B** | +112 B |
| `.text` (XIP) | 577 288 B | **577 400 B** | +112 B |
| XIP libre | 4 122 B | **4 010 B** | −112 B |
| Margen sobre reserva XIP (2 304 B) | 1 818 B | **1 706 B** | −112 B |
| Ideal 4 096 B | alcanzado (+26 B) | **86 B por debajo** | −112 B |
| `.data + .bss` / RAM ventana libre | 88 468 / 9 836 B | **88 468 / 9 836 B** | 0 |
| `.pool` usado / ventana `.pool` libre (320 512 B) | 308 300 / 12 212 B | **306 332 / 14 180 B** | **+1 968 B libres** |
| POOL spare con pilas (`c1_stacks`) | 12 192 B | **14 176 B** | +1 984 B |
| `.lowbuf` usado / libre (32 768 B) | 26 844 / 5 924 B | **26 332 / 6 436 B** | **+512 B libres** |
| `.noinit` libre | 3 884 B | **3 884 B** | 0 |

Ganancia total de RAM estática: **−1 968 B en `.pool` y −512 B en `.lowbuf`**; se eliminan
`ota_stage.hdr` (944), `ota_stage.b` (512), `ota_stage.mine` (512) y `scope_snap` (512) del
inventario del ELF. `main_scratch` y `qg_scratch` no cambian de tamaño.

Caps de módulo (usado / cap, libres): `core + unattributed` 47 326 / 47 360 (34), `engines`
30 570 / 30 720 (150), `fx + slicer` 26 800 / 26 880 (80), `graph (the pages)` 120 060 / 120 064 (4),
`graph + sequencer` 71 386 / 71 680 (294), `libc` 330 / 512 (182), `storage + ota` 20 058 / 20 224
(166), `ui (the rest)` 133 280 / 133 376 (96), `usb + midi` 4 210 / 4 352 (142), `voice + mod`
17 576 / 17 664 (88). Ningún cap, piso o reserva se movió; los gates de `budget.py`,
`margin_gate.py`, `image layout` y `manifest` pasaron en el run `52971909457`.
`tests/xip_snapshot.json` se actualizó a `.text` 577 400 B.

### 3.1 Comparativa con las fases anteriores

| Fase / commit | XIP libre | RAM ventana libre | `.pool` usado / libre (320 512) | LOWBUF usado / libre (32 768) |
|---|---:|---:|---:|---:|
| Base Fase 1/16 v3.6.24 (`40d368a9`/v3.6.24) | 2 658 B | 9 668 B | 308 300 / 12 212 B | 26 844 / 5 924 B |
| Fase 2/16 (cierre XIP, v3.6.25) | 3 326 B | 9 668 B | 308 300 / 12 212 B | 26 844 / 5 924 B |
| Fase 3/16 v3.6.26 (`5748cea6`) | 3 358 B | 9 816 B | 308 300 / 12 212 B | 26 844 / 5 924 B |
| Fase 4/16 `param_desc` v3.6.28 (`fa982455`) | 4 122 B | 9 836 B | 308 300 / 12 212 B | 26 844 / 5 924 B |
| **Fase 4/16 POOL/LOWBUF `dc7cd024`** | **4 010 B** | **9 836 B** | **306 332 / 14 180 B** | **26 332 / 6 436 B** |

POOL gana +1 968 B y LOWBUF +512 B respecto de todas las fases anteriores; RAM se mantiene en el
máximo de la línea (9 836 B de ventana; la fila de presupuesto descuenta 20 B de hueco de
alineación: 9 816 B). XIP baja 112 B por el código de la fase (4 010 B libres, 1 706 B sobre la
reserva de 2 304 B y 86 B bajo el ideal de 4 096 B; ver §5).

## 4. Mini mejora de UI en FX RACK

En `graph_fx()` (`ui_graph.c`) la lámpara de estado de cada tarjeta (DIST / CHORUS / DELAY /
REVERB) era de tres estados sólo por el retorno (`lvl`): clip (acento), sonando (tema), silencio
(línea). Un efecto **encendido pero en silencio** (`val > 0`, sin retorno en ese bloque) se veía
igual que uno apagado. Ahora la misma lámpara, con los datos que ya existían (`lvl` de `fx_vu` y
`val` del send de la tarjeta), tiene tres lecturas:

| Estado | Color de la lámpara |
|---|---|
| clip a fondo de escala (`lvl >= 32700`) | `T_ACCENT` |
| sonando (`lvl > 64`) **o** encendido (`val > 0`, aunque calle) | `T_THEME` |
| apagado / bypass (`val == 0`) | `T_LINE` |

Los medidores de actividad de bus (barra segmentada con ataque/release y hold), la marca de envío
(`inpx`) y la cabeza de clip no cambian: reutilizan los mismos `fx_vu`, `fxm_*` y `send[]`. El
cambio es una sola llamada `cv_rect(...)` con la condición ternaria (antes tres `cv_rect`): costo
medido en `graph (the pages)` +6 B (120 054 → 120 060, cap 120 064; 4 B libres). No se añadió
estado ni texto nuevo. El baseline de píxeles de la UI se re-basa desde el runner en el commit de
release.

## 5. Pruebas

- **[HOST]** `tests/pool_lowbuf_test.py` (nuevo, enlazado en `tests/run_tests.sh`): contrato de
  asignación/liberación (`ota_stage` y `scope_snap` no poseen arrays propios en `#ifdef` de
  firmware), solapamiento (`hdr`/`b` sólo comparten mientras `hdr` está muerto; `scope_snap` se
  rellena entero antes de leerse), límites (1 024 ≤ 1 368 y 512 ≤ 1 368; `SCOPE_N` 256 y
  `main_scratch` 1 368 conservados), alineación (`main_scratch` y `qg_scratch` `aligned(4)`),
  acceso concurrente (sólo lazo principal; `ota_session` en `main.c`; ni `audio.c` ni el ISR tocan
  `qg_scratch`/`main_scratch`), reutilización (`st_buf`/`proj_scratch` en `qg_scratch.b`),
  saturación (los `_Static_assert` de build y los tamaños 8 144/9 680 y 1 368), recuperación de
  errores (cada dibujo del scope rellena el snapshot completo; OTA reescribe su staging en cada
  sesión y no guarda estado entre sesiones). Verde en local y en el run de release.
- **[HOST]** Compilación con clang local de `tests/ota_cut_test.c` en las dos ramas (con
  `QG_MAIN_SCRATCH_BYTES` y sin él, fallback de 1 024 B) y `-fsyntax-only` de `tests/ui_test.c`;
  sin errores. `tests/memory_layout_test.py`, `tests/xip_gate.py` y `tests/pool_lowbuf_test.py`
  verdes en local. Las pruebas de almacenamiento/corte/OTA y la suite completa corren en `host
  tests` del commit de release (ver run del release).
- **[CI]** `target build` run `52971909457`: success — AC791N, `budget.py --gate`,
  `margin_gate.py`, `image layout`, `manifest`, `FELUCCA_FLASH=0` y WASM nativo.
  `coherence`, `emulator`, `host tests` y `release package`: ver run del commit de release.
- **[WASM]** La construcción y comparación nativo/WASM corren dentro de `target build` (run
  `52971909457`: job WASM success).
- **[FÍSICO]** **[NO MEDIDO]**: no hay FM-1 conectada; no se flasheó ni se tocó la unidad.

## 6. Pendientes: estado al cerrar v3.6.31

1. **[CERRADO v3.6.30]** **XIP**: `graph (the pages)` 120 060 → 119 854 B (−206 B, 210 B libres,
   cap 120 064 sin tocar); imagen 580 072 B, `.text` 577 176 B, XIP libre 4 234 B (138 B sobre el
   ideal de 4 096 B y 1 930 B sobre la reserva de 2 304 B). Snapshot `tests/xip_snapshot.json`
   actualizado y `margin_gate` verde en `target build` del commit de release.
2. **[CERRADO v3.6.31]** **Caps**: `graph (the pages)` sigue en 119 854/120 064 B (210 libres) y
   `core` en 47 326/47 360 B (34 libres). El cambio de dinámica de barras no añadió XIP (mismas
   secciones en el ELF del run target `53000432998`: imagen 580 072 B, `.text` 577 176 B). Todo
   cambio de UI o lazo principal sigue midiéndose en `target.yml`.
3. **[CERRADO]** **Baseline de píxeles**: adoptado en `6c9d104e` (run `52979796730`) y re-basado
   en el mismo commit de v3.6.31 para los 300 frames de HOME y sus overlays que cambian con las
   barras (7601 frames, 0 gone, 0 new; `ui_pixels.py` verde tras `--update`).
4. **FM-1 física**: alta-water de pilas, DMA real y latencia de audio siguen **[NO MEDIDO]** sin
   unidad; no se flasheó.
5. Pendientes heredados sin cambio: H1/H2, issue #113, JEDEC `0xB36014`, pilas pintadas/core 1 en
   FM-1, todos **[NO MEDIDO]** sin unidad física.

## 7. v3.6.31 — barras de HOME más dinámicas y liberación de RAM

### 7.1 Barras del gráfico superior de HOME

En `wf_advance()` (`firmware/src/ui_being.c`), que alimenta las 28 barras de
`gw_draw_forge_bay()`:

- Techo de escala 9 000 → **12 000** (`p255(s * 255 / 12000)`): la música fuerte ya no queda
  clavada en 255 y las barras recorren todo el alto con los picos reales. La espiga de prueba de
  `test_home_viz` (9 000) sigue encendiendo exactamente una banda (`wf_lvl` ≈ 191 > 40).
- Release de 1/4 → **1/2 del hueco por frame**, con los dos últimos niveles de una vez y llegada
  exacta al objetivo. Las barras bajan al ritmo de cada golpe en vez de quedar sostenidas; la
  misma música congelada sigue dibujando la misma imagen (sin reloj ni deriva).
- **Evidencia [HOST]**: `build/host/ui_test_31.exe` → `ui: all passed` (incluye `test_home_viz`:
  una espiga = una banda, 200 frames congelados sin cambio, ida y vuelta de KNOB 1 idéntica,
  KNOB 2..4 sin paneo). `ui_render` local → 0 hallazgos de lint, 0 desalineaciones; 300 frames
  cambiados (los 10 nombres de HOME/overlays × 30 paletas) y baseline `tests/ui_pixels.txt`
  actualizado; los goldens de audio (`tests/golden.txt`) no cambian.

### 7.2 Liberación de RAM: caché de rampas a `.pool`

`rc` en `firmware/src/gfx.c` (caché de rampas de texto, `NRAMP 43` slots) pasa de `.bss` a
`.pool`. No cambia ningún algoritmo, tamaño de caché, texto ni píxel; el `.pool` tenía spare de
sobra y la ventana RAM era la más apretada de la línea.

Evidencia **[ELF AC791N]** del run target `53000432998` (commit `83d4c9e9`, artefactos
`ac791n-83d4c9e9…` y `resources-83d4c9e9…`):

| Ventana | v3.6.30 | v3.6.31 | Cambio |
|---|---:|---:|---:|
| RAM libre (`/98 304`) | 9 816 B | **11 504 B** | **+1 688 B** |
| `.bss` | 87 592 B | 85 904 B | −1 688 B |
| POOL libre (ventana con pilas) | 14 180 B | 12 492 B | −1 688 B (280 B sobre baseline 12 212 y 4 300 B sobre piso 8 192; usado 308 020 B) |
| LOWBUF libre (`/32 768`) | 6 436 B | 6 436 B | 0 |
| XIP libre (`/584 306`) | 4 234 B | 4 234 B | 0 (imagen 580 072 B, `.text` 577 176 B) |
| RAMTEXT / NOINIT | 1 072 / 3 884 B | 1 072 / 3 884 B | 0 |

`margin_gate.py`, `budget.py --gate`, layout de imagen, manifest y `FELUCCA_FLASH=0`:
**[CI]** run `53000432998` success (job AC791N). **[WASM]** job WASM del mismo run success.
`tests/xip_snapshot.json` se actualizó desde el ELF de ese run (`.pool` 308 020 B,
`.c1_stacks` 7 180 B, `.bss` 85 904 B y los tamaños de símbolos al día; XIP libre 4 234 B).
**[FÍSICO] [NO MEDIDO]**: sin FM-1 conectada; no se flasheó ni se tocó la unidad.
