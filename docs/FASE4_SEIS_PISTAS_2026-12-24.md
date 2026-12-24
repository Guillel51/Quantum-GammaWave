# FASE 4 — seis pistas, 12 voces compartidas

Clase de cada cifra: **AC791N, estático** (ventanas de memoria y recuentos de instrucciones del ELF de CI) o
**host x86-64** (renderizado, lint, audio renderizado). **No hay ninguna cifra de la FM-1 física**: no se midió FPS
en la unidad, ni latencia, ni carga por núcleo en tiempo real. Lo que no se midió se dice.

## 1. Qué frenaba la sexta pista, y qué se hizo

`docs/FASE2_PREPARACION_SEIS_PISTAS.md` dejó dos aserciones del árbol en pie. Una ya no existe y la otra se
resolvió en esta fase:

| lo que frenaba | estado hoy |
|---|---|
| `MC_PM` no direccionaba la sexta pista (`6 <= 5`) | **resuelto antes de esta fase**: la máscara es `(1u << NPART) - 1u`, `_Static_assert(NPART <= 6)`. `tests/mc_six_test` imprime `MC_PM 0x3F` |
| el MIXER no entraba con seis columnas (284 px de 240) | **resuelto aquí**: `T6_W` 46 -> 38 px; `T6_X(5) + 38 = 236` |
| la UI limitaba `trk_live` a 5 | **resuelto aquí**: MENU > TRACKS ofrece 4 ECO / 5 BAL / 6 BAL, el byte 0..2 |
| el formato de proyecto guardaba cinco pistas | **no era un límite**: el formato `FUNC` (JIANT 0.6) ya empaqueta **seis** pistas en sus 3 840 B, y `proj_slot` son 4 x 3 840 B de `.noinit`. La sexta pista no pide un byte más de `.noinit` |

## 2. Lo que cambió

- `core.h`: `NPART` 5 -> 6. Todo lo que cuenta pistas ya estaba escrito sobre `NTRK` / `trk_live`
  (secuenciador, MIDI, automatización, generadores, gráficos, guardado), así que la sexta pista los usa sin
  cambios propios.
- `ui.c`, `menu_items.c`, `params.c`, `ui_input.c`, `settings_persist.c`: TRACKS con tres valores, el byte 0..2,
  el bit de "seis" de un registro viejo **sube** a seis (antes se borraba), un byte desconocido lee cuatro, y el
  consola dice cuál de las tres está puesta.
- `ui_graph.c`: columnas del MIXER de 38 px; las fichas del SLICER / SL BUS dibujan una por pista más FX (el
  tope era `NTRK + 2`, que con seis pistas dibujaba una octava ficha en x 232, fuera del panel).
- `ui_homeviews.c`: el escritorio de HOME cierra sus filas a 18 px con seis pistas, para que la sexta no pise la
  banda de MASTER.
- `storage.c`: `QG_SCRATCH_BYTES` 8 140 -> 9 644 B (`sizeof(project_t)` con seis pistas, medido en host), el
  scratch del proyecto decodificado en LOWBUF.

## 3. Memoria: el margen de cada ventana

Coste de una pista más, de `tools/part_cost.py` (`docs/FASE2_PREPARACION_SEIS_PISTAS.md`): **4 448 B**, de los
cuales 3 420 son RAM (`.data+.bss`) y el resto POOL (`comb_buf` 1 024 y un slot más de `VPOOLN`, 200).

| ventana | con cinco | con seis | total | margen sobre el piso |
|---|---|---|---|---|
| `.data+.bss` | 88 636 | 92 060 | 98 304 | **2 148** (piso 4 096) |
| POOL | 313 696 | 314 720 | 327 680 | **4 768** (piso 8 192) |
| LOWBUF | 26 840 | 28 344 | 32 768 | **3 400** (piso 1 024) |
| XIP | 580 464 | 580 464 | 584 306 | 3 842 (el slot del packer), sin cambio por la pista |

Las tres primeras son la proyección de `part_cost.py` sobre el ELF de la fase anterior; la de LOWBUF incluye el
crecimiento medido del scratch (1 504 B). Las ventanas reales de este commit las imprime `tools/budget.py` en el
build de destino (`target.yml`), y son las que vale.

**Ninguna ventana queda a unos pocos bytes del tope**: la más ajustada es RAM, con 2 148 B sobre su piso.

## 4. Lo que se comprobó, y con qué clase

- **Lint del barrido de UI (host x86-64)**: encontró dos defectos de geometría con seis pistas — `T6` encima de
  `MASTER` en el escritorio de HOME (16,158) y la ficha `FX` del SLICER fuera del panel (238..252) — y los dos
  están corregidos. El barrido de este commit corre en `host tests`; su resultado se lee allí, no aquí.
- **`tests/mc_six_test` (host)**: `MC_PM` tiene un bit por pista, cubre la sexta, no se solapa con `MC_FX` y
  sobrevive a la palabra del trabajo.
- **`tests/load_max_test` (host, x86-64)**: con seis pistas el peor bloque sube (la escena de robo de voces pasó
  de p99 7-15 µs a 25-35 µs en esta máquina) y **la medición de este host no es fiable**: tres corridas seguidas
  dieron máximos de 46 µs, 2 676 µs y 1 791 µs sobre el mismo binario. Esa cifra es ruido de la máquina, no del
  firmware. El gate vale en el corredor (`host tests`, ubuntu), donde el mismo escenario es estable.
- **Orden de trabajo de notas y voces**: `voice_victim` ya hace un pase por pista (12 ranuras) y `vshare()`
  reparte `voice_cap()` entre las pistas vivas; con seis pistas el reparto es 2 por pista en vez de 3, y sigue
  sin reservar nada (una pista sola puede llegar a las 12).

## 5. Qué falta para declarar las seis pistas de producción

1. **`host tests` del commit con seis pistas en verde** (barrido + lint, `load_max` en el corredor, golden
   renders de 329 escenas). Sin eso, seis pistas no se publican.
2. **Repetir el barrido de escenas musicales de §3 de la fase** (1..10 pistas/presets/efectos) en el corredor.
3. **La unidad física**: FPS sostenidos y mínimos, carga por núcleo, latencia de controles, overruns. Nada de
   esto se midió aquí y nada de esto se puede medir sin la FM-1.

Si (1) y (2) pasan, la configuración de producción es **seis pistas, 12 voces compartidas**, con MENU > TRACKS en
6 BAL. Si no pasan, el número que falla se dice con su medición y no se publica.
