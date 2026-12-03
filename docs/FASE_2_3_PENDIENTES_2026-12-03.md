# FASE 2/3 (2026-12-03) — Matriz de pendientes, presupuesto real y lo que la pared de código deja pasar

Versión `v2.42.26`. Evidencia: **build AC791N** (mapa y ventanas), **host x86** (la suite completa,
`NO_PACKAGE=1 ./tests/run_tests.sh`), lectura del árbol y de los 347 documentos de `docs/`. Ninguna medida es de
una unidad FM-1: no hay FM-1 en este entorno y nada de lo que sigue se afirma sobre ella.

---

## 0. El hallazgo que ordena la fase: el código XIP está en su techo, no la imagen

La Fase 1 recuperó **316 B de imagen** (2 634 libres, suelo 2 048). Lo que no recuperó es margen de **código**:
`tools/build.py` mide `reach = _rt_start + 4 MiB − _ecode` y exige ≥ 8 192 B. En `v2.42.25` vale **8 220**: quedan
**28 B** de código XIP disponibles, no 586. `RAMTEXT` no puede subir más (su extremo está en la banda de guarda
`0x01C76800`), así que el margen sólo se compra quitando código.

Esto no es una excusa: es la razón por la que la Fase 2/3 **no** puede ser «añadir ocho gráficos». Medido, no supuesto:

| intento | coste | resultado |
|---|---|---|
| `graph_dist()` completa (curva de transferencia de los 6 modelos DIST) | +616 B de código | `reach` 7 604 → **build en rojo**, revertido |
| `-Oz` global | ya es el nivel del build | 0 B |
| `-inline-threshold` | ya está en 1 | 0 B |
| tablas auxiliares | imagen, no código | no mueven `reach` |

Lo que sí entra sin tocar el techo: **datos** (constantes, tablas de páginas, textos) hasta 586 B de imagen,
**POOL** 1 824 B gastables, **LOWBUF** 332 B, **RAM** 160 B, **NOINIT** 0.

---

## 1. Inventario verificado (lo que existe, medido en el árbol de `v2.42.26`)

| cosa | cifra | cómo se comprobó |
|---|---|---|
| Páginas de parámetros (`PAGES[]`) | **92** | lectura de `firmware/src/params.c` |
| Páginas con gráfico propio (`GR_*`) | **69** | 43 `case` en `draw_graph`, 92 − 23 |
| Páginas planas (`GR_NONE`) | **23** | FAM_FX 9, FAM_EDIT 8, FAM_GLO 3, FAM_LFO 2, FAM_ENV 1 |
| `TODO` / `FIXME` / `XXX` en `firmware/src` | **0** | `grep -rn` |
| Parámetros definidos y no listados en `PAGES[]` | **4** | `P_ED_FX` (alias de `P_ELOOP`, sí está), `P_LEVEL`, `P_PAN`, `P_MUTE` (los dibuja MIXER, no una página) |
| Tablas grandes fuera del LZ4 | **0** | tras la Fase 1/3, el dado es la última que quedaba |
| Golden renders | 3 481 fotogramas, 218 pantallas × 22 paletas | `tests/ui_pixels.py` |

---

## 2. La matriz

Estado real, no el que dice un informe. «Bloqueado» significa que hoy no hay presupuesto del recurso que pide.

| # | Encargo original | Módulo | Estado | Motivo | Recursos que pide | Solución propuesta | Prueba de fin |
|---|---|---|---|---|---|---|---|
| 2.1 | Curva de transferencia en DIST (página plana, 3 parámetros y un hueco) | `ui_graph.c`, `params.c` | **bloqueado** | +616 B de código contra 28 B de margen de llamada | 616 B de código XIP, o 616 B liberados de otro sitio | liberar ~600 B de `draw_graph`/`ui_*` y volver a medir | `ui_render` S_DIST_PAGE con golden nuevo |
| 2.2 | Curva de cola en REVERB / DLY / MASTER / AUTO PAN / STEREO M/S (9 páginas FX planas) | `ui_graph.c` | **pendiente** | igual que 2.1, una por una | ~400-600 B cada una | tras liberar código, empezar por REVERB (TYPE/SIZE/DAMP/PRE) | golden por página |
| 2.3 | LOFI: resolución, degradación y textura | `eng_lofi.c`, páginas LOFI | **parcial** | la página tiene gráfico; CRUSH ya se añadió al DSP (FASE 5) | 0 B medido | revisar que la página muestre la tasa y los bits reales | render + lectura de `ui_graph.c` |
| 2.4 | PHASE: relaciones de fase y armónicos | `eng_phase.c`, `GR_WTPHASE` | **parcial** | el gráfico existe desde FASE 3 | 0 B | evaluar segunda fase del gráfico | golden |
| 2.5 | VOICE/FORMANT: articulación | `eng_voice.c`, `GR_GLIDE` | **implementado** | portamento en perspectiva (FASE 1/10) | 0 B | — | `ui_render` S_GLIDE |
| 2.6 | FM6: operadores, relaciones y feedback | `ui_fm6op.c`, `GR_FMOP/2`, `GR_FMENV` | **implementado** | tres páginas con gráfico propio | 0 B | — | `ui_render` S_FM_OP_ENV |
| 2.7 | WTABLE: recorrido y transiciones | `eng_wtable.c`, `GR_WTPHASE` | **parcial** | posición dibujada; transición no | ~300 B | reutilizar el trazador de `graph_echo` | golden |
| 2.8 | DRUM-X: capas y transitorios | `ui_dx.c`, `GR_DXSND`, `GR_DXIMG` | **implementado** (SONIDO) / **parcial** (transitorio) | 4 páginas SOUND con gráfico; el transitorio es texto | ~250 B | barra de ataque/decay en SOUND 2 | golden |
| 2.9 | NOISE: densidad y evolución | `eng_noise.c` | **pendiente** | sin página propia de densidad | ~350 B | gráfico de densidad espectral en la página NOISE | golden |
| 2.10 | ANALOG/ADDTV/WHEEL: páginas secundarias | `ui_graph.c` | **parcial** | ADDITIVE y WHEEL ya renovadas (no se rehacen) | variable | sólo `SYNC` (ANALOG, GR_NONE) tiene hueco claro | golden |
| 3.1 | MORPH A/B: comparación y persistencia | `ui_morph`, `GR_MORPH` | **implementado** | rail dibujado; A/B guardado en `song` | 0 B | — | `morph_test` |
| 3.2 | SCL: teclado, acordes, escalas | `ui_scl.c`, `GR_SCL_*` | **implementado** | 3 gráficos propios | 0 B | — | `ui_render` S_SCL_* |
| 3.3 | ARP: patrón y controles | `GR_ARP` | **implementado** | panel completo de 122 px | 0 B | — | `ui_render` |
| 3.4 | LFO/MOD: destinos y asignaciones | `GR_LFO`, `GR_MOD`, `GR_MACROS` | **implementado** | MODMAP retirado a propósito (nueve pantallas en FAM_LFO) | 0 B | — | `ui_render` S_LFO, S_MACROS |
| 3.5 | Punch-In FX / FX LATCH | `GR_FX`, `ui_fxb` | **implementado** | consola de buses y página FX con gráfico | 0 B | — | `ui_render` S_FX_BUSES |
| 3.6 | HOME: cinco vistas | `graph_home_view` | **implementado** | OVERVIEW/SYSTEM y el visualizador | 0 B | — | `ui_render` HOME |
| 3.7 | Preset Browser: familias y favoritos | `GR_BROWSE`, `GR_USER` | **implementado** | 311 presets, 19 paletas verificados en v2.42.22 | 0 B | — | `preset_library_test` |
| 3.8 | MIDI, GLO, CPU MODE | `GR_DIAG`, GLO | **parcial** | MONITOR y SYSTEM son texto | ~200 B | barras de carga por núcleo en MONITOR | golden |
| 5.1 | Control expresivo sin DSP nuevo | varios | **implementado** | TILT, MACROS, HUMAN, CHANCE en su sitio | 0 B | — | tests de host |
| 6 | Reconciliación de presets y docs | `docs/`, `site/` | **implementado** | 311 presets / 19 paletas en firmware, sitio y emulador | 0 B | — | `site_check`, `preset_*` |
| 7.1 | La suite podía mentir (ver §3) | `tests/run_tests.sh` | **implementado en esta fase** | fichero compartido en `/tmp` | 0 B de firmware | `mktemp` por ejecución | dos ejecuciones en paralelo no se pisan |
| 7.2 | Inventario de presets contra una constante a mano (ver §3b) | `tests/preset_slots_test.py` | **implementado en esta fase** | `TOTAL = 310` fijo frente a 319 reales | 0 B de firmware | total derivado de `build/gen/preset_counts.h` | `preset_slots_test.py` verde con 319 |
| 7.3 | DRUM: los dos ids legacy desplazan la lista de kits | `tests/ui_test.c:2047`, `ui_dx.c` | **pendiente** | el test falla en el árbol actual | por medir | leer los ids y el índice de la lista | `ui_test` verde |
| 7.4 | MONO: 8 píxeles no neutros, `MONO/edit_phase 37,137 = be37` | `ui_graph.c` / PHASE | **pendiente** | color crudo en una página, bajo MONO | por medir | localizar el trazo y pasar el color por la paleta | 0 píxeles fuera en `ui_new/report.txt` |

---

## 3. El defecto encontrado y corregido: la suite compartía su fichero de salida

`tests/run_tests.sh` redirigía cada grupo a **`/tmp/qg-test.out`**, un nombre fijo de la máquina. En un host donde
ese fichero ya pertenece a otro usuario (`Permission denied` al truncarlo), cada grupo se marcaba **FAIL** mientras
`cat` imprimía **el resultado de otro proyecto** — mentira en las dos direcciones. Reproducido aquí: la primera
pasada completa de la suite reportó fallos de un árbol que no es éste (`v2.41.0`, etiquetas 3.x) y 0 líneas `ok`.

Corregido con un `mktemp` por ejecución (`build/qg-test.XXXXXX`), borrado en el `EXIT`. Es la clase de arreglo que
la fase 11 del AGENTS pide: una herramienta que contradice la realidad se arregla, no se rodea.

---

## 3b. El segundo defecto: el inventario de presets no cuadraba con la constante del test

`tests/preset_slots_test.py` llevaba **`TOTAL = 310`** escrito a mano mientras la biblioteca real tiene **319**
(`build/gen/preset_counts.h`: ANALOG 73, PHASE 34, LOFI 29, FORMANT 25, WHEEL 25, DRUM 21, NOISE 24, FM6 37,
WT 26, AD 17, **DIGITAL 8**). La suite llevaba tiempo roja en un árbol correcto, con el mensaje
`preset_slots: read 319 factory presets, the library has 310`. Es la misma clase de fallo que el sitio sirviendo
una versión vieja: un número a mano que envejece sin avisar.

Corregido: el test **deriva** el total del header generado del que el propio firmware dimensiona sus arrays
`.bss`, y su ausencia es un error, no un valor por defecto. `preset_slots: 319 factory presets, all inside their
6 slots` → verde.

---

## 4. Lo que queda abierto, con su precio

1. **Liberar ~600 B de código XIP.** Es la puerta de las 23 páginas planas. Candidatos medidos a ojo de tamaño, no
   todavía a golpe de compilador: el `switch` de 43 casos de `draw_graph` (cada uno repite `cv_oy = 0;`), y las
   copias de trazado que `graph_echo`/`graph_chorus` comparten. Sin ese margen, cualquier gráfico nuevo deja el
   build en rojo por `reach`, y bajar el umbral de 8 KiB sería mover una puerta para que el rojo desaparezca.
2. **AF_S_DATA no se comprime más.** Medido: 8 920 B → 8 438 B (482 B, 5,4 %) porque ya viene en Huffman
   (`95 glyphs x 8 phases, 8920 B data (Huffman; 10212 B as nibbles)`); y su copia decodificada de 8 920 B no cabe
   en ninguna ventana (gastables: RAM 160, LOWBUF 332, POOL 1 824, NOINIT 0).
3. **Dos fallos reales de la suite, localizados y no arreglados en esta entrega** (quedan como pendientes con
   evidencia, no como «ok»): `ui: DRUM lists its 16 kits, the two legacy ids stay out and do not shift the ones
   after them` falla (`tests/ui_test.c:2047`), y el barrido de píxeles marca **8 píxeles no neutros en GREY/MONO**,
   el primero en `MONO/edit_phase: pixel 37,137 = be37` (`build/ui_new/report.txt`): algo escribe un color crudo en
   la página PHASE bajo MONO. Son los dos primeros encargos de la Fase 3/3.
4. **RAMTEXT** sostiene 10 084 de 10 416 B (código RAM + `.bss.ramdata` frío) y termina en la banda de guarda: no
   hay B que subir de origen sin mover sus inquilinos, que hoy no caben en `.bss` (160 B gastables).
