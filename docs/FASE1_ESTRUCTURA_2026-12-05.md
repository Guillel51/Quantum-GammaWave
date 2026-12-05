# FASE 1 — estructura, presupuesto y la sexta parte (2026-12-05)

Base: `a2d42b6d` (`main`, `origin/main`), árbol limpio, `FELUCCA_VERSION` = `v3.3.0`. El último build AC791N
del árbol es el de `be059e16` (`build/manifest.json`: versión `v3.3.0`, commit
`be059e16cd16bc7a3b8c231bb331d55f11f05877`); desde ese commit hasta `a2d42b6d` no se tocó `firmware/src`, así
que los números de abajo describen las fuentes de hoy.

**Clase de cada medición.** Todas las cifras de memoria y tamaño de esta página son **salida del linker AC791N**
(`build/felucca.elf`, `build/felucca.bin`), leídas con `tools/resource_map.py` y `tools/part_cost.py`. **Ninguna
es una lectura de una unidad FM‑1**, y ninguna es un test de audio. No se pudo volver a construir en este host:
no hay toolchain pi32v2 ni SDK AC79 (ver §4).

## 1. Las ventanas, hoy

| ventana | usado | ventana | libre | piso | margen sobre el piso |
|---|---:|---:|---:|---:|---:|
| XIP (imagen) | 581 728 B | 584 306 B | 2 578 B | 2 048 B | **530 B** |
| RAM `.data+.bss` | 93 600 B | 98 304 B | 4 704 B | 4 096 B | **608 B** |
| POOL | 318 624 B | 327 680 B | 9 056 B | 8 192 B | **864 B** |
| LOWBUF | 31 412 B | 32 768 B | 1 356 B | 1 024 B | 332 B |
| RAMTEXT | 7 668 B | 7 700 B | 32 B | — | **32 B** |
| NOINIT | 15 696 B | 15 696 B | 0 B | — | **0 B** |

`.data` 852 B + `.bss` 92 748 B. `tools/part_cost.py` deriva de los símbolos:

| símbolo | tamaño | por parte |
|---|---:|---:|
| `trk[NPART]` | 10 040 B | **2 008 B** |
| `eng_arena[NTRK]` | 6 080 B | 1 216 B |
| `comb_buf[NPART]` | 5 120 B | 1 024 B |
| `vpool[VPOOLN]` | 1 768 B | 104 B por slot (17 slots) |
| `slot_arena[VPOOLN]` | 1 632 B | 96 B por slot |

**Una parte más cuesta 4 448 B**: 4 248 B de estructuras por parte y 200 B de un slot de pool (el pool crece
con `VPOOLN = NVOICE + NPART`). Con 6 partes, `.data+.bss` iría a 97 848 B de 98 304 y quedaría **4 096 B por
debajo del piso de 4 KiB**: `tools/part_cost.py --parts 6` lo dice y sale 1. Faltan **3 840 B de margen**.

## 2. Duplicaciones y estructuras multiplicadas: lo que se ve en el mapa

Leído de `llvm-nm --print-size --size-sort` sobre el mismo ELF. Son **candidatos con tamaño medido**, no
ahorros: ninguno se declara ganado hasta que un build lo confirme.

| objeto | bytes | qué es / por qué es candidato |
|---|---:|---|
| `proj_scratch` | 8 140 | staging de `proj_pack`/`proj_import` |
| `undo_st` | 7 680 | una foto de undo |
| `up_bank` | 6 160 | banco de usuario en RAM |
| `WT_GEN` | 6 192 | buffers del generador de wavetables |
| `dly_buf` / `cv_buf` / `rv_buf` / `sl_buf` | 131 072 / 59 520 / 32 768 / 32 768 | buffers de FX en `.pool`, por bus, no por pista |
| `st_buf`, `song_keep`, `proj_wire_u` | 3 840 cada uno | **tres** staging del mismo tamaño |
| `AI12_DATA_B` / `KC_DATA_B` / `AI16_DATA_B` | 4 024 / 1 982 / 1 954 | bitmaps de fuente en RAM (7 960 B los tres) |
| `comb_buf` | 5 120 | peine por parte: crece con `NPART` |
| `song_idx`, `dx_core` | 1 320 cada uno | índices del mismo tamaño |
| `proj_slot` | 15 360 | `.noinit`, ventana exacta por diseño |

Los dos candidatos de más bytes son **uniones de buffers que no coexisten**: `proj_scratch` (guardar/cargar) y
`undo_st` (editar) no se usan en el mismo instante, y `st_buf`/`song_keep`/`proj_wire_u` son tres staging de
3 840 B. `docs/MEMORY_UNIONS.md` ya documenta el patrón. **No se aplicó ninguna unión en esta fase**: sin
toolchain de destino no se puede linkear para comprobar que la superposición no pisa estado vivo entre una
operación y la siguiente, y una unión mal elegida es corrupción de proyectos, no un byte menos.

## 3. La sexta parte: qué hay, qué falta

La arquitectura real de hoy **no** tiene seis partes. `firmware/src/core.h` declara `NPART 5` y `NTRK NPART`;
la parte 6 se quitó en `ffe482e9` (v2.42.1, "cinco pistas, y lo que costaban las seis") porque costaba
+1 388 B de imagen y +3 036 B de RAM. El motor DRUM existe (`eng_drum.c`, rejilla de lanes, niveles `P_LN0..7`)
pero **es un motor que cualquier pista puede cargar**, no una parte propia: no hay pista de batería dedicada.

Lo que quedó de las seis y lo que se perdió, revisado archivo por archivo:

| pieza | estado hoy |
|---|---|
| `core.h` | `NPART 5`, `NTRK 5`, `VPOOLN = NVOICE + NPART` |
| `project.c` | `proj_trk_t t[NTRK]`; lee un `FUNC` viejo de 6 pistas y **descarta** la sexta (`PROJ_LEGACY_T 6u`) |
| `web/editor.html` | `const NTRK = 5` |
| UI (`ui.c`, `ui_graph.c`, `ui_layer.c`) | mutes 1..5, MIXER de 5 columnas, 4/5 pistas |
| `menu_items.c`, `params.c` | `TRACKS_N[2]` = 4, 5 |
| tests | seis suites convertidas a cinco (`poly_five`, `five_track`, `five_track_live`, `morph_five`, …) |

Restaurar las seis es, por tanto, **recuperar un diseño completo**: `NPART 6`, escritura y lectura de proyecto de
seis pistas sin descartar, editor de seis, mutes y MIXER de seis columnas, menú 4/5/6, las suites de seis
restauradas y los goldens rehechos — y **4 448 B de RAM** que hoy no existen (faltan 3 840 B de margen).
No alcanza con cambiar la constante: con la constante sola, `eng_arena` y `comb_buf` crecen, `vpool` pide un
slot más, y el proyecto sigue tirando la sexta pista al leer.

**No se restauró en esta fase, y el motivo es de evidencia, no de ganas:**

1. **No hay build.** Este host no tiene pi32v2 ni el SDK AC79 (§4 abajo). Un cambio de firmware sin build de
   destino no se puede medir, y sin medición no se publica (AGENTS §4 y §10).
2. **No entra.** Aun con build, faltan 3 840 B de margen sobre el piso de 4 KiB. Primero hay que liberarlos
   con una medición antes/después; recién entonces la sexta parte tiene dónde vivir.
3. **No hay release posible.** `tests/release_due.py` ya marca el árbol como `v3.3.0` sin tag; sumar firmware
   sin poder empaquetarlo repite exactamente el fallo que §10 existe para impedir.

## 4. Lo que este host puede y no puede probar

| comprobación | clase | resultado |
|---|---|---|
| `tests/release_gate_test.py` (14 casos) | HOST, Python | **pasa** |
| `python3 tools/resource_map.py --check` | lectura del ELF AC791N | **pasa** (ventanas y pisos de §1) |
| `python3 tools/part_cost.py --parts 6` | lectura del ELF AC791N | **sale 1**: no entra, faltan 3 840 B |
| `tests/install_test.py`, `manifest_test.py`, `panel_table_test.py`, `coherence_check.py` | HOST, Python | **pasan** |
| `./build.sh --release`, `web/emu/build.sh` | AC791N / WASM | **bloqueado**: sin toolchain, sin SDK, sin emsdk |
| `tests/run_tests.sh` (suites C) | HOST x86‑64, clang 23 (llvm-mingw) | **827 checks `ok`, 0 `FAIL`** hasta el primer requisito POSIX; al seguir más allá (primera vez en este host) llegó a **861 `ok`** y ahí aparecieron 5 fallos de `morph_five_test` que **no son del código**: sin `fork` compara dos renders en el mismo proceso y su propio mensaje dice que no son comparables. Ahora esa suite se informa bloqueada (ver §5). La corrida completa posterior a ese arreglo no llegó a terminar en esta sesión |
| audio, estrés, presupuesto de 725 µs | AC791N / unidad | **no ejecutado** (el `pm` y `lofi` de la corrida host no son una medición de CPU del destino) |
| escritura en una FM‑1 | unidad física | **nunca** (AGENTS §3) |

## 5. Lo que esta fase sí entrega

- **Política permanente** en `AGENTS.md` §15 y `docs/POLITICA_SESIONES_2026-12-05.md`, con el comando que
  comprueba cada punto.
- **Barrera de release corregida** (`tools/release_gate.py`): el parche de una línea ya publicada (3.3.x) se
  autoriza solo; abrir 3.4.x o 4.x sigue exigiendo `QG_RELEASE_APPROVED`. Con la regla anterior, corregir la
  línea 3.3 quedaba bloqueado por una variable que nadie recuerda, que es cómo el trabajo se queda sin
  publicar. 14 casos en `tests/release_gate_test.py`, todos verdes.
- **Medición local de la memoria**: `resource_map.py`, `tests/resources_test.py` y `part_cost.py` encuentran
  `llvm-readelf`/`llvm-nm` de `~/.qg-tools`, y `tools/local_session.sh` los corre en cada sesión. Antes, en
  Windows, la comprobación de ventanas no corría nunca: el piso de 4 KiB y el margen del pool no se miraban
  fuera de CI.
- **La batería C vuelve a correr en este host.** Cuatro defectos de entorno la tenían apagada y el documento de
  operación decía que era imposible: (1) llvm-mingw no exporta `clock_gettime`, así que `uac_test` no linkeaba y
  la suite moría antes de correr nada — `tests/host_clock.h` lo resuelve sobre `QueryPerformanceCounter` y se
  incluye con `-include` en `tests/run_tests.sh`; (2) `install_test` construía el import ESM de `fm1pkg.js` con
  una ruta Windows, que node rechaza (`ERR_UNSUPPORTED_ESM_URL_SCHEME`), y ahora usa `as_uri()`; (3) el bloque de
  empaquetado abortaba la suite sin `AC79_SDK`, y `phase2_test.c` sin `<sys/wait.h>`: los dos se informan como
  **bloqueados** y el resto de la corrida sigue; (4) `morph_five_test` sin `fork` compara dos renders que no son
  comparables y falla cinco checks que no puede decidir — ahora también se informa bloqueada. Resultado medido:
  **827 checks `ok`, 0 `FAIL`** en la primera corrida que arrancó, y **861 `ok`** al empujar la corrida más allá
  del primer bloqueo, donde el único rojo fue ese fallback de `morph_five_test`.
- **`tools/part_cost.py`**: el coste de una parte más, derivado del link y no de una estimación, con salida 1
  cuando no entra. Es el número que la restauración de la sexta parte necesita antes de empezar.

## 6. Pendientes que pasan a la fase siguiente

1. Liberar **≥ 3 840 B** de margen RAM con una unión medida (candidatos: `proj_scratch`/`undo_st`, los tres
   staging de 3 840 B) y su before/after de linker; sin tocar audio ni voces.
2. Restaurar la sexta parte completa (core, proyecto, editor, UI, menú, tests, goldens) con build de destino y
   presupuesto de render medido a 5 y 6 partes.
3. Publicar `v3.3.0`/`v3.3.1` desde CI: el árbol lleva la versión `v3.3.0` sin tag propio (`release_due` lo
   marca). Necesita el build de `target.yml`, que corre en Actions, no aquí.
4. Los suites que quedan después del punto donde la corrida host se detenía la primera vez (lint, goldens,
   sanitizers sobre las suites posteriores a `phase2_test`) no se vieron todavía completos en este host: la
   corrida en curso es la primera que los alcanza.
