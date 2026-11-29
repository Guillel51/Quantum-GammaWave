# FASE 1/10 — XIP: la geometría de las gráficas, medida (2026-11-29)

Clase de cada medición, como manda AGENTS.md §4:

- **build AC791N**: toolchain `pi32v2` (jieli-linux-toolchains-20260730.1, sha256 `a1545cdd…`), `./build.sh`
  desde cero, `build/felucca.elf` / `build/felucca.map` / `build/felucca.bin`. Todos los bytes de este
  informe salen de ahí.
- **host x86-64**: `NO_PACKAGE=1 tests/run_tests.sh` (compiladores nativos, `tests/ui_render`).
- **WASM / emulador**: no se ejecutó en esta entrega (ver §7).
- **Ninguna cifra es de la FM-1 física**, que no se tocó.

## 1. Punto de partida medido (HEAD `3265934b`, v2.27.0, `rm -rf build && ./build.sh`)

```
XIP: code 452 976 B + constants 118 936 B = 571 912 B from 0x2000120
RAM: .data+.bss 90 648 B of 98 304 B (7 656 B free)
image: 576 692 B of 583 612 B (6 920 B free in the app slot)
```

| ventana | usado | ventana | libre | suelo |
|---|---|---|---|---|
| XIP | 576 692 | 583 612 | **6 920** | 2 048 |
| RAM `.data+.bss` | 90 648 | 98 304 | 7 656 | 4 096 |
| POOL | 303 836 | 327 680 | 16 672 (spare) | 8 192 |
| LOWBUF | 28 408 | 32 768 | 4 360 | 1 024 |
| NOINIT | 15 620 | 15 696 | 76 | 64 |
| RAMTEXT | 12 916 | 17 408 | 4 492 | — |

Los objetos más grandes del linker:

| objeto | XIP |
|---|---|
| `ui_input_frame` | 30 668 B |
| `fm1_main` | 18 020 B |
| `draw_columns` | 13 974 B |
| `graph_tech` | 9 682 B |
| `gen_make` | 9 490 B |
| `ed_handle` | 9 442 B |
| `AF_S_DATA` | 8 920 B |
| `draw_gen_page` | 8 282 B |

Coste estático de los caminos críticos (`tests/target_budget.py`, build AC791N):

| camino | coste | presupuesto |
|---|---|---|
| `DRUM_PATH` | 1 016 | 1 153 |
| `BLOCK_PATH` | 34 107 | 34 380 |
| `FM6_PATH` | 404 | 404 |
| `fm1_timer5_irq` | 17 342 | 17 664 |
| `slicer_bus` | 806 | 806 |

No se repitió el ajuste del inliner de v2.21.0 (`-mllvm -inline-threshold=1` sigue como estaba) ni la
compactación de presets de esa versión.

## 2. Dónde NO está el XIP: medido, no supuesto

Estas comprobaciones se hicieron sobre el ELF real y descartan las vías baratas antes de tocar código.

| comprobación | resultado |
|---|---|
| **duplicación de código** (bloques idénticos de 64 B en `.text`, ELF real) | 128 B en total, en dos funciones DSP pequeñas (`analog_morph`, `analog_dirty`); el resto de las coincidencias está en tablas constantes. `-Oz` ya no emite copias de cuerpo. |
| **funciones idénticas** (blobs de datos con los mismos bytes y símbolo distinto) | 4 pares, **128 B** recuperables (`ad_part`/`trk_index`, `ad_slot`/`drw_slot`, `drw_part`/`snd_trk`/`xp_kt`, `dx_tri`/`osc_tri`). No se fusionaron: son tablas de pantallas distintas que hoy coinciden, y unirlas convierte una decisión de diseño en un acoplamiento invisible. |
| **relleno de alineación entre funciones** | **0 B** en 1 424 funciones; arrancan a 2 B de alineación, no a 16. |
| **secciones muertas** (`tools/xip_audit.py`) | **0**; `--gc-sections` ya se las llevó todas. |
| **`.rodata` fragmentada** | 0 B de padding; 118 940 B en secciones con dueño. |
| **`dly_tunnel` y `rev_tick`** (dos llamadores cada uno) | ya estaban **fuera de línea**: tienen símbolo propio (716 B y 110 B) desde antes. Marcar `noinline` no cambió ni un byte; el intento se revirtió en lugar de dejar un atributo que sugiere un ahorro inexistente. |
| **`draw_column` vs `draw_column_tall`** (2 836 / 816 B) | no son la misma geometría: `_tall` es MENU > LARGE (píldora K1, valor en L). Unificarlas es un rediseño, no una optimización. |
| **`graph_tech` = suma de las pantallas** | sí: `graph_tech` (9 682 B) contiene **todas** las `tech_*` inlineadas; sólo `tech_dest` (1 162 B) tiene símbolo propio, porque tiene dos llamadores. Es el motivo de que sea grande, y también de que no tenga cuerpo repetido: **0 bloques repetidos de 24 y de 32 B** dentro de ella. |
| **`draw_columns`** | 28 bloques repetidos de 24 B (864 B de copias). No son cuerpos: son la preparación de argumentos de llamadas a `draw_column` con etiquetas distintas. Al compartir el más claro (§3) el resultado fue **peor**, así que se revirtió. |
| **`ui_input_frame`** | 4 bloques de 24 B (96 B); 0 de 32 B. Es despacho con sitios de llamada distintos, como ya concluyó v2.25.0. No se dividió. |

**Conclusión de la investigación**: en este árbol el compilador ya deduplica; el XIP que queda no son copias,
son sitios de llamada distintos y tablas que el producto necesita. La vía "geometría repetida" no tiene
kilobytes, y este informe lo deja medido para que las fases siguientes no la recorran otra vez.

## 3. Lo que se cambió (y lo que se revirtió tras medirlo)

### Se queda: el relleno del EQ es un solo cuerpo (`firmware/src/ui_tech.c`, `tech_master_eq`)

El cuerpo del relleno en tres pasos de EDIT > GLOBAL > EQ estaba escrito **dos veces palabra por palabra**:
una para el realce (`T_THEME`) y otra para el corte (`T_ACCENT`). El compilador emitía el lazo dos veces.
Ahora el lado del eje decide el tramo y el token, y el relleno se escribe una sola vez.

No es un cambio algebraico: `top3`, `span3`, `a3`, `b3` y `fr` se calculan con las mismas expresiones en el
mismo orden, y el token que se mezcla es el mismo que antes en cada lado, así que los píxeles no pueden
moverse. Lo confirma `tests/ui_pixels.py` (§4).

| objeto | antes | después | Δ |
|---|---|---|---|
| `graph_tech` (contiene `tech_master_eq` inlineada) | 9 682 B | 9 632 B | **−50 B** |
| código XIP | 452 976 B | 452 924 B | **−52 B** |
| constantes XIP | 118 936 B | 118 940 B | +4 B (colocación de literales) |
| **XIP total** | **571 912 B** | **571 864 B** | **−48 B** |
| **imagen / libre** | 576 692 / 6 920 B | **576 644 / 6 968 B** | **−48 B / +48 B** |

### Se revirtió: el par "n/len" de la tarjeta STEP (`firmware/src/ui_draw.c`, `draw_columns`)

La rejilla de batería y el editor de pasos imprimían las mismas cuatro líneas (`fmt_int` + `str_cpy` +
`fmt_int`) para el mismo par. Se extrajo a `card_step()` y se midió: `draw_columns` **−52 B**, pero la
función nueva costaba **66 B** y el total subía **+16 B** (576 660 B). Un ahorro que no es ahorro se revierte:
`ui_draw.c` quedó como en HEAD.

Esto también es un dato para las fases siguientes: en esta cadena una llamada cuesta más que las tres que
sustituye, porque `fmt_int`/`str_cpy` ya son llamadas y sólo se ahorra la preparación de argumentos.

## 4. Verificación ejecutada

| comprobación | resultado |
|---|---|
| `./build.sh` en limpio (AC791N) | rc 0; `build/felucca.bin` 576 644 B; `.fwsc` 610 946 B, identidad `FM-1_965` |
| `tests/target_budget.py` | **rc 0**, todos los caminos dentro de presupuesto (`DRUM_PATH` 1 016/1 153, `BLOCK_PATH` 34 107/34 380, `FM6_PATH` 404/404) — sin tocar umbrales |
| `tools/resource_map.py --check` | ok: XIP, RAM, POOL, LOWBUF, NOINIT por encima de su suelo |
| `tools/mem_map.py` | `.data+.bss` 90 648/98 304; LOWBUF 28 408/32 768; POOL 303 836 con 16 676 B de spare; NOINIT 15 620/15 696 |
| `NO_PACKAGE=1 tests/run_tests.sh` (host x86-64) | todo verde salvo el gate de **baseline de CPU**, que es del entorno (§4.2) |
| `tests/ui_render` | 220 pantallas x 22 paletas + barrido de páginas/valores: **0 hallazgos de lint**, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris/neutro |
| `tests/ui_pixels.py` | **3 353 frames idénticos** a `tests/ui_pixels.txt`; **la referencia no se rebasó** |
| `tests/resources_test.py`, `tests/memory_map_test.py`, `tests/panel_table_test.py`, `tests/release_gate_test.py` | rc 0 |
| `tests/manifest_test.py` | rc 0: el manifiesto **nombra este commit y verifica** |
| reconstrucción | segundo `rm -rf build && ./build.sh` desde el commit: **cifras idénticas** (571 864 XIP, 576 644 imagen, `.fwsc` 610 946 B, identidad `FM-1_965`) |
| golden renders de `tests/regress` | **316 renders, 0 cambiados, 0 desaparecidos** |

### 4.1 Renders dorados

`tests/ui_pixels.py` compara el SHA-256 de cada frame que dibuja el barrido real contra `tests/ui_pixels.txt`.
El cambio es invisible por construcción y la referencia **no se rebasó**: si un solo píxel del EQ se hubiera
movido, el test lo habría reportado. Los 316 renders dorados de `tests/regress` salieron **0 cambiados**: no
hubo diferencias de píxeles que justificar.

### 4.2 El único rojo: el baseline de CPU del host, no este cambio

`tests/regress` termina con `1 CPU budget failures`: *"every job on this host is 196 % slower than its
baseline: a build flag, a shared loop or a slower machine"*. El propio test dice cuál es el motivo leyendo
la clave del baseline, y no hay bloque para este host:

```
regress: CPU ns: the exact key 'Linux x86_64|unknown|13.3.0' has no block; using the only block for this
         architecture and compiler: 'Linux x86_64|19/01 |13.3.0'
```

Es decir: mide contra el tiempo de **otra máquina**. Se comprobó con un **experimento de control**: se
apartó el cambio (`git stash`), se compiló `tests/regress` desde HEAD limpio y se corrió en este mismo host
— mismo resultado, `1 CPU budget failures`, mismos 316 renders sin cambios. El rojo es del entorno y está
presente sin este cambio; **no se tocó ningún umbral** para taparlo (AGENTS.md §4).
Los presupuestos de CPU del objetivo, que son los que esta fase debe respetar, son los de
`tests/target_budget.py` y están verdes (§1, §4).

## 5. Qué habilita esta fase

Margen en el slot: **6 968 B** (suelo 2 048 B; la fase anterior lo dejó en 5 588 B y el árbol creció hasta
6 920 B). Las fases 2–10 tienen ese margen para gastar, y ahora saben —con números— que no lo van a
encontrar en deduplicar geometría de pantallas: `graph_tech` y `draw_columns` no tienen copias, sólo
despacho.

## 6. Dónde sí queda XIP, para quien venga después (medido, no prometido)

- **`.pool` y las constantes**: 118 940 B de constantes en XIP; el mayor objeto individual es `AF_S_DATA`
  (8 920 B, la fuente S). Reducirla es degradar la tipografía: prohibido por esta fase.
- **`ui_input_frame` (30 668 B) y `fm1_main` (18 020 B)**: son despacho; 96 y 0 B de copias
  respectivamente. Partirlos no ahorra y cuesta saltos.
- **Las cuatro tablas coincidentes (128 B)**: recuperables si alguna fase acepta unificarlas con su
  justificación funcional.
- **`RAMTEXT` (4 492 B libres)**: mover código de arranque ahí gasta RAM para ganar flash; no es ganancia
  neta y no se hizo.

## 7. Lo que no se pudo ejecutar aquí

- **WASM / emulador**: este entorno no tiene `emcc` (Emscripten v6.0.11), así que `web/emu/build.sh` no se
  ejecutó y no hay `build/emu/` nuevo. Se reporta como bloqueado, no como hecho.
- **Publicación**: el ciclo sincronizado (paquete `.fwsc` → WASM → emulador → Web Studio → instalador →
  manifiestos → checksums → sitio → Firmware Hub) depende del artefacto WASM; sin él no se publica nada.

### 7.1 Estado del ciclo, paso por paso

| paso | estado | evidencia |
|---|---|---|
| firmware AC791N | **hecho** | `./build.sh` rc 0, dos veces, mismas cifras |
| paquete `.fwsc` | **hecho** | `build/felucca.fwsc` 610 946 B, identidad `FM-1_965` |
| manifiesto del build | **hecho** | `build/manifest.json` nombra el commit de este informe; `tests/manifest_test.py` rc 0 |
| checksums del build | **hecho** | escritos por `tools/build.py` junto al paquete |
| WASM / emulador | **bloqueado** | no hay `emcc` (Emscripten v6.0.11) en este entorno; `build/emu/` no existe |
| Web Studio / instalador / sitio / Firmware Hub | **no ejecutado** | `tools/make_release.py --sync` exige `build/emu/` y se niega a inventarlo |
| publicación | **no ejecutada** | faltan los pasos anteriores, y el gate de baseline de CPU está en rojo **por esta máquina** (§4.2); la fase prohíbe publicar sin todos los gates verdes |

El árbol publicado sigue coherente y sin tocar: `python3 tools/make_release.py --check` → *"ok -- v2.27.0:
release/, site/, the installer, the editor and both SHA256SUMS describe one package"*. Esta entrega no reescribe
esa release ni cambia su versión: no hay artefacto WASM que la respalde y publicar un paquete v2.27.0 con otros
bytes contradiría la release ya publicada.
