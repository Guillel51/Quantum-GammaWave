# XIP desde el código: auditoría y estado (2026-12-09)

Etapa independiente de reducción estructural. **No se liberó XIP**: este informe dice qué se midió, qué se
descartó con datos y por qué no se tocó el árbol. Ninguna cifra aquí es una estimación.

## Baseline (medido, no supuesto)

- Rama `fx-339`, HEAD `0e0990e1`, árbol limpio, `origin/fx-339` igual. Versión `v3.3.39`.
- ELF AC791N de CI del **mismo commit**: `target.yml` **48295345833** (`success`), artefacto
  `ac791n-0e0990e1…`, descargado a `build/host/felucca_base.elf` con su `.dis` (`build/host/base.dis`).
- Imagen **580 400 B** = código **470 396** + constantes **105 212** + `.data` y código en RAM **4 792**.
- XIP (área de app) 580 400 usados, **5 328 libres** de 585 728. RAMTEXT (+reach) 3 940 / 10 416, reach 8 208;
  módulos: `ui (the rest)` 122 726 / 123 008 (+282), `graph (the pages)` 119 482 / 119 808 (+326).
- Piso de esta etapa: 2 560 B libres (ya cumplido), objetivo 3 072, ideal 4 096. **No se recuperó ni un byte
  neto respecto del baseline**, y así se declara.

## Símbolos más grandes (del ELF, `.text` + `.rodata` de código)

| símbolo | bytes |
|---|---|
| `ui_input_frame` | 30 492 |
| `LZ4_TAB_BLOB` | 27 014 |
| `fm1_main` | 18 086 |
| `draw_columns` | 13 356 |
| `gen_make` | 9 668 |
| `ed_handle` | 9 446 |
| `draw_layer` | 8 300 |
| `draw_gen_page` | 8 058 |
| `graph_tech` | 7 756 |
| `PRESET_BLOB` | 7 245 |
| `edit_param` | 6 964 |
| `part_dice` | 6 694 |
| `events_block` | 5 524 |
| `draw_graph` | 5 464 |

Los 22 primeros suman 193 167 B; el total de símbolos de código es 557 742 B en 2 458 símbolos.

**Dato que cambia la lectura de todas las auditorías anteriores:** `LZ4_TAB_BLOB` (27 014 B) y `PRESET_BLOB`
(7 245 B) **no son código**: son los banco de presets comprimidos y las tablas de presets, emitidos en `.text`.
Son 34 259 B de datos. El código real es ~436 KB. Moverlos a `.rodata` no libera un byte de la imagen (ambos
viven en el área de app), así que no es una vía: se descarta con la razón, no por intuición.

## Qué se buscó y qué se descartó

1. **Duplicación de bloques dentro del binario.** Se analizaron las 154 069 instrucciones del `.dis` con ventanas
   de 14 instrucciones normalizadas (direcciones y símbolos sustituidos): ventanas con **≥ 6 repeticiones: 4**,
   y dos de ellas son los 122 stubs deliberados de `fm1_fatal_stubs`. El compilador ya fusiona lo que se repite
   dentro de una unidad; no hay bloques comunes que rescatar a mano. Resultado **negativo, medido**.
2. **Funciones gemelas** (misma operación, pequeñas diferencias). El barrido por tamaños iguales sobre 2 458
   símbolos no muestra parejas por encima de ~350 B: las coincidencias de tamaño son tablas y funciones cortas.
3. **Despachadores**: `draw_columns` y `draw_graph` ya se vaciaron en fases anteriores (las tarjetas y los
   gráficos salieron a funciones `noinline`); lo que queda en ellos son llamadas, no copias.
4. **`ui_input_frame` (30 KB)**: es monólito de verdad, no duplicación. Dividirlo no ahorra XIP (§2 lo dice) y
   una extracción añade prólogo y parámetros en cada llamada. Sin una medición que lo respalde, no se toca.
5. **Banderas del compilador**: `-Oz`, LTO, `--gc-sections`, ICF, `-fno-jump-tables`, `-fmerge-all-constants`
   están evaluadas o prohibidas por el encargo. No se repiten.

## Lo que queda preparado para la próxima sesión

Los tres candidatos con más bytes por esfuerzo, en orden, con lo que hay que medir antes de escribirlos:

1. **`ui_input_frame`: las dos cadenas de `else if` de confirmación y de páginas.** No se parten por estética:
   se busca el caso repetido (por ejemplo, el patrón `chain_busy()` + `load_begin/…/load_end` + `ui_message`)
   y se mide una extracción contra el tamaño final. 10 sitios × ~40 B = ~400 B, no 2 KB: hay que confirmar el
   número antes de tocar nada.
2. **`graph_tech` (7,7 KB) y `draw_layer` (8,3 KB)**: leer los dos y buscar geometría repetida (marcos, reglas,
   filas de valores) como se hizo en `ui_graph.c` con `pg_head`/`pg_tower`/`ag_col`, que sí dieron ahorro.
3. **Banco de presets**: si el binario admite una tabla de nombres compartida entre `engines.c` y las vistas, se
   puede mover texto repetido de `.text` a una sola tabla. Se mide antes: duplicados reales de cadenas en el
   `.elf`, no supuestos.

## Por qué no se entrega más en esta sesión

El objetivo mínimo era recuperar neto respecto de este baseline. Con las mediciones de arriba no apareció una
reducción de ≥ 2 560 B que no cambie comportamiento ni borre funciones. Escribir una refactorización a ciegas
de `ui_input_frame` (30 KB, la ruta de todos los controles) sin presupuesto de sesión para probarla era el
camino a una regresión de navegación. Preferí dejar el árbol **idéntico y verde** y entregar la evidencia.

**Estado entregado:** sin cambios de código, sin subida de versión, sin tag, sin release. El árbol sigue en
`0e0990e1`, CI AC791N verde, y `/e2-ui-wip` sigue guardando el rediseño de la etapa 2.

## Tests

- `target.yml` 48295345833 sobre `0e0990e1`: **success** (build AC791N, presupuestos, manifiesto).
- Auditoría de símbolos y de duplicación: scripts en `build/host/` (no versionados), sobre el ELF de CI.
- **No ejecutados:** `tools/local_session.sh` completo (necesita más de lo que queda de sesión), suite HOST,
  barrido de renders, pruebas de audio y estrés de pistas. No se declaran.
