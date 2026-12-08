# Recuperación de XIP: auditoría, compactación y reutilización (2026-12-08)

Etapa sobre la rama desechable `fx-339` (main intacto en `5205b1c8`, v3.3.38 publicado). Todo número de
esta página sale del **ELF AC791N real** que produce `target.yml` en CI, nunca de estimaciones HOST: la
clase de cada medición se dice en cada línea, y lo que no se midió se dice que no se midió.

## 1. El diagnóstico, medido sobre el ELF

Herramientas: `tools/xip_audit.py` (símbolos, `.text` code/constants, `--diff` contra
`tests/xip_snapshot.json`), `tools/resource_map.py` (ventanas y pisos), `tools/budget.py`.

| | v3.3.38 (publicado) | fx-339 antes de esta etapa | fx-339 ahora |
|---|---|---|---|
| `.text` (código + constantes) | 576 900 B | 577 972 B | 577 924 B |
| code / constants | 468 644 / 108 256 | 468 808 / 108 200 | 469 672 / 108 252 |
| imagen | 581 692 B | 582 764 B | 582 716 B |
| XIP libre (piso 2 048) | 2 614 B | 1 542 B | **1 590 B** |
| RAMTEXT: llamadas más allá del fin del código | — | 8 156 B ✗ | **8 228 B ✓ (8 KiB)** |

El `--diff` por símbolo (run 47960761314) atribuye el crecimiento de la etapa anterior: `draw_layer`
7 984 → 8 502 (**+518**, la capa REC de tres filas), `ui_input_frame` 30 232 → 30 578 (**+346**, el
despacho y los LEDs de REC), `fm1_main` +212, `palette_set` +22, `cv_rrect` +28; y las filas de tablas de
salto nuevas de `ui_input_frame` (+12/+16/+16/+24).

Falsos positivos del auditor, comprobados leyendo el código y no el desensamblado:

- **`gch` (gen.c, 159) y `chance` (song_dice.c, 209)**: 30 B de diferencia, mismo cuerpo aparente, pero
  `gch` tira de `gr()` (el LCG del generador) y `chance` de `rng()` (libc). Unificarlos cambiaría las
  secuencias que producen los dados y las variaciones: no es una duplicación, es dos generadores.
- **`mut_rr`/`dk_rr`**: ya medido en otra sesión, fundirlos sin `noinline` costaba **+100 B** por inlining.
- **`slot_arena_at`**: ver §3, medido dos veces.

## 2. Lo que sí se recuperó (medido en CI, clase AC791N)

| cambio | commits | antes | después | delta |
|---|---|---|---|---|
| `rng_range()` `noinline` + `slot_arena_at` + `drum_lane_txt(t,l,abbr)` | `c9415035`, `624afde2` | code 469 788, const 108 200 | code 469 744, const 108 228 | **−16 B netos** |
| `slot_arena_at` de `static inline` a macro; REC: las dos filas de acción en un solo cuerpo; tabla `REC_CAP`/`REC_ICON` | `3d85a95d` | code 469 744, const 108 228 | code 469 724, const 108 248 | **−20 code, +20 const** |
| tarjeta STEPS desde `P_SLEN` en vez de recorrer `NSTEP` | `3c96703a` | code 469 724 | code 469 672 | **−52 B code**, +4 const |
| **total de la etapa** | | 469 788 / 108 200 | 469 672 / 108 252 | **−116 code, +52 const, −64 B netos** |

Y el gate de colocación pasó de rojo a verde: `RAM code reaches 8 228 B past the XIP code's end` (el
mínimo son 8 192), que era el otro rojo del build.

### El intento que no convino, con su número

`slot_arena_at` como `static inline` en `core.h` parecía gratis: una dirección, dos casts. El compilador
la emitió como **función de 26 B más un thunk de 4 B por cada nombre** (`drw_slot`, `ad_slot`), es decir
34 B para reemplazar dos cuerpos de 26 B: **cero ahorro, 34 B de envoltorio**. Se cambió a macro, que no
tiene cuerpo; los dos nombres siguen existiendo y los cuatro puntos de llamada pagan el módulo y la suma
que ya pagaban dentro.

## 3. Fuente S (empaquetado por glifo): evaluada, **no implementada**

Estado: **sin medir**. No se escribió el prototipo, así que no hay ningún número que lo respalde y esta
sección no lo presenta como una oportunidad demostrada.

Lo que sí está medido: la cara S viaja como un solo bloque LZ4 (`AF_S_G`, 1 708 B) sobre 8 920 B de
glifos expandidos, 5,2× de compresión, y `LZ4_TAB_BLOB` entero ocupa 28 658 B de `.text`. La propuesta de
la política (bloques LZ4 por glifo + tabla de offsets + caché del último glifo) tiene que ganarle a esa
relación con el mismo presupuesto: los bloques independientes pierden las coincidencias entre glifos
vecinos, y a cambio suman la tabla de offsets (2 B por glifo), el decodificador por glifo y la caché. Con
el margen que hay hoy (**542 B** hasta el piso) no hay espacio para pagar esa apuesta sin medirla primero.
Queda como el ítem grande abierto de la etapa siguiente, con la condición de siempre: si ocupa más XIP o
más RAM, no se implementa.

## 4. Reutilización de recursos: lo revisado

- `qg_scratch` y `sec_stage` ya son uniones vivas y no se tocaron.
- `LZ4_TAB_BLOB`, `PRESET_BLOB` (7 245 B), `GENRE` (2 548 B), `PN_PACK` (2 461 B) son datos ya empaquetados:
  no hay una segunda copia que compartir.
- Buffers de UI, gráficos y fuente: `cv_buf`, `dly_buf`, `sl_buf`, `rv_buf`, undo, voces y pistas quedan
  como están, por la restricción de la etapa. NOINIT intacto (15 696 B usados, 0 libres, sin reserva
  artificial).
- Ventanas ahora: RAM 93 512/98 304 (4 792 libres), POOL 318 368/327 680 (9 312), LOWBUF 31 596/32 768
  (1 172), RAMTEXT 3 940/7 188 (3 248), XIP 582 716/584 306 (1 590).

## 5. Estado y pendientes (bloqueado, no publicado)

**No se publica 3.3.39.** El gate de XIP sigue rojo: libre 1 590 B contra el piso de 2 048, y el de
publicación de 2 560. Faltan **458 B** de imagen para el piso y 970 B para el mínimo de publicación.

Verde y medido en CI (run 47965217705, commit `67cd4e21`/`3c96703a`):

- `FELUCCA_FLASH=0 build` ✔
- `WASM builds and matches the native render` ✔ (equivalencia de render host/WASM)
- `tests/run_tests.sh` en este host: 0 hallazgos de lint, 4 422 505 medidas de alineación, 0 desalineadas
- `RAMTEXT`: 8 228 B ✔

Rojo y por qué:

- `resource_map: FAIL XIP free 1590 < floor 2048`. Las dos vías para cerrarlo, sin bajar pisos:
  1. Compactar la capa REC que la etapa anterior agregó (`draw_layer` +518, `ui_input_frame` +346). Es
     donde está el gasto y donde hay margen de reescritura sin perder función.
  2. La fuente S por glifo (§3), que necesita prototipo y medición antes de tocar el firmware.
- `coherence_check` y `make_release --check` fallan sólo por lo esperado en una rama sin publicar:
  CHANGELOG sin sección v3.3.39, `release/`, manifiestos y `site/*` todavía en v3.3.38.

El árbol queda con los cuatro commits de la etapa en `fx-339`, `main` en `5205b1c8` sirviendo v3.3.38: no
hay firmware nuevo sin publicar en `main`. La etapa siguiente empieza por el punto 1 de arriba.
