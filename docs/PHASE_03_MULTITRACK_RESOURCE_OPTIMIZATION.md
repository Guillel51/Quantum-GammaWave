# FASE 3/4 — Segunda ronda de optimización y liberación de recursos

Fecha: 2027-01-01. Base: **v3.7.5** (`3e2e3c13`, tras el cierre de Fase 2/4).
Cierre previsto: **v3.7.6** de la línea 3.7.x, publicado desde `main` con `tools/ship.py`
y CI. No se movieron caps, pisos, reservas, umbrales, presupuestos ni `--allow-growth`;
no se flasheó ni se tocó la FM-1 física.

Clases de evidencia, sin mezclarlas:

- **[ELF AC791N]**: ELF, mapa, `resources.json` y `budget.json` del runner `target build` en
  `ubuntu-24.04` (no son lecturas de una FM-1).
- **[CI]**: runs de GitHub Actions.
- **[HOST]**: build y ejecución local x86-64 con clang del host (las cifras de tiempo son
  ruidosas y no predicen el ciclo del AC791N).
- **[NO MEDIDO]**: todo lo físico (DMA/ISR reales, underruns, watchdog, pilas en ejecución); el
  ELF AC791N de seis partes sí se midió en esta fase (enlaza y pasa sus gates), pero sigue
  experimental y no se habilita en el firmware distribuido.

## 1. Medición del coste real por pista

### 1.1 Benchmark multipista reproducible [HOST]

`tests/multitrack_bench.c` compila las fuentes reales con `hostsim.c` (`-DNPART=3/4/5/6`) y
ejecuta una escena fija de 240 bloques de 32 muestras: DRUM-X en T1, motores distintos en el
resto, 12 voces, FX/sends activos, secuenciador y automatización (`motion_set_event`), con
notas nuevas periódicas para forzar reuso y robo. El resultado se alta en `tests/run_tests.sh`
para los cuatro valores de `NPART`; falla si el audio deja de ser finito, el pico sale de rango,
se supera el pool o un bloque pasa de 725 µs.

| medida HOST (240 bloques) | NPART=3 | NPART=4 | NPART=5 | NPART=6 |
|---|---:|---:|---:|---:|
| `VPOOLN` | 15 | 16 | 17 | 18 |
| `track_t` / `voice_t` / `eng_arena_t` / `slot_arena_t` (B) | 2008 / 104 / 1200 / 92 | igual | igual | igual |
| `trk[]` / `vpool[]` (B) | 6024 / 1560 | 8032 / 1664 | 10040 / 1768 | 12048 / 1872 |
| bloque completo 12 voces + FX (µs) | 30,74 | 30,97 | 33,36 | 36,50 |
| bloque sin FX (µs) | 27,00 | 27,55 | 29,22 | 32,41 |
| delta FX (µs) | 3,74 | 3,42 | 4,14 | 4,10 |
| bloque silencioso (µs) | 5,72 | 6,11 | 6,15 | 6,39 |
| pico / hash FNV-1a de la escena | 20941 / `ccc75380b1e9f20b` | 20801 / `5210cb658ab31262` | 19155 / `b26b4197c95c9489` | 19297 / `456d3f7cd2f7163c` |

Motores (µs/bloque, 4 notas, sin restar el silencio):

| motor | NPART=3 | NPART=4 | NPART=5 | NPART=6 |
|---|---:|---:|---:|---:|
| ANALOG | 8,78 | 7,56 | 8,07 | 8,53 |
| FM6 | 10,70 | 9,93 | 12,55 | 10,88 |
| PHASE | 7,30 | 7,13 | 7,78 | 7,57 |
| WTABLE | 9,29 | 8,87 | 9,31 | 8,87 |
| ADDTV | 6,52 | 6,09 | 6,73 | 6,96 |
| NOISE | 7,24 | 6,85 | 7,54 | 7,19 |

DRUM-X y asignación (HOST):

| medida | NPART=3 | NPART=4 | NPART=5 | NPART=6 |
|---|---:|---:|---:|---:|
| DRUM-X 1 lane (µs/bloque) | 4,53 | 3,84 | 4,50 | 4,07 |
| DRUM-X 8 lanes (µs/bloque) | 12,87 | 12,28 | 13,20 | 12,30 |
| alloc reuso / libre / robo (ns/nota) | 147,1 / 942,8 / 355,9 | 142,9 / 416,3 / 381,6 | 149,2 / 418,8 / 357,9 | 155,1 / 429,1 / 365,2 |

La variación de los motores y de `alloc` entre corridas es ruido del host Windows; el orden de
magnitud es estable. El margen de tiempo local de HOST no es una promesa para el AC791N.

### 1.2 Estructuras que crecen con `NPART` y con `NVOICE` [HOST]

`tests/six_parts_size.c` con `-DNPART=3/4/5/6` mide los arrays estáticos reales del hostsim
(sin los arrays propios de cada motor, que se miden en el ELF):

| magnitud | NPART=3 | NPART=4 | NPART=5 | NPART=6 | pendiente |
|---|---:|---:|---:|---:|---:|
| suma de arrays estáticos (B) | 15 690 | 20 132 | 24 574 | 29 016 | **+4 442 B por pista** |
| `trk[]` (B) | 6 024 | 8 032 | 10 040 | 12 048 | +2 008 B/pista (`track_t`) |
| `eng_arena[]` (B) | 3 600 | 4 800 | 6 000 | 7 200 | +1 200 B/pista |
| `slot_arena[]` (B) | 1 380 | 1 472 | 1 564 | 1 656 | +92 B/pista |
| `vpool[]` (B) | 1 560 | 1 664 | 1 768 | 1 872 | **+104 B por `NPART`** (1 slot más; `voice_t`=104 B) |

Lo que crece con `NVOICE` es `voice_t` (104 B) y las estructuras de 12 voces dentro de cada pista
(`fl_cnt`, `xp_more`, etc.); lo que crece con `NPART` es `track_t` (2008 B), `eng_arena_t`
(1200 B), `slot_arena_t` (92 B), un slot extra de `vpool` (104 B) y las tablas de pista.
`vpart_taken[NPART]` y `vpart_denied[NPART]` nuevas son 4 B por pista (20 B con cinco): caben en
el relleno de alineación de `.bss` y **no** cambian `.data+.bss` (86 856 B de `.bss` y 868 B de
`.data`, igual que en Fase 1).

### 1.3 ELF real de cinco pistas y seis pistas [ELF AC791N]

Run **`53184719790`** (`measure/variants`, commit `806ca906`, misma fuente de Fase 3/4 y
`tools/build.py` con `-mllvm -global-merge-ignore-single-use=false`), perfil de cinco pistas:

| magnitud | v3.7.5 (`3e2e3c13`) | Fase 3/4 (`806ca906`) | delta |
|---|---:|---:|---:|
| imagen / XIP usado | 580 344 B | **577 572 B** | −2 772 B |
| XIP libre (ventana 584 306) | 3 962 B | **6 734 B** | +2 772 B |
| `.text` | 577 448 B | **574 684 B** | −2 764 B |
| funciones / constantes en `.text` | 1599 / 715 | **1599 / 715** | 0 |
| RAM `.data+.bss` | 86 752 / 98 304 B | **86 916 / 98 304 B** | +164 B (11 388 libres) |
| POOL (incluye stacks) | 315 200 / 327 680 B | **315 200 / 327 680 B** | 0 |
| LOWBUF | 26 332 / 32 768 B | **26 332 / 32 768 B** | 0 |
| NOINIT | 11 840 / 15 696 B | **11 840 / 15 696 B** | 0 |
| RAMTEXT | 3 904 / 4 976 B | **3 900 / 4 976 B** | −4 B; reach 10 392 → **11 144 B** |
| stacks user / exception / core 1 | 14 080 / 7 936 / 7 180 B | **14 080 / 7 936 / 7 180 B** | 0 |

Módulos XIP del ELF final:

| módulo | v3.7.5 | Fase 3/4 | delta | cap | libre |
|---|---:|---:|---:|---:|---:|
| `ui (the rest)` | 133 364 | 133 170 | −194 | 133 376 | **206** |
| `graph (the pages)` | 119 988 | 119 088 | −900 | 120 064 | **976** |
| `graph + sequencer` | 71 314 | 70 702 | −612 | 71 680 | **978** |
| `core + unattributed` | 47 332 | 46 922 | −410 | 47 360 | **438** |
| `engines` | 30 602 | 30 494 | −108 | 30 720 | **226** |
| `fx + slicer` | 26 844 | 26 650 | −194 | 26 880 | **230** |
| `storage + ota` | 20 062 | 20 010 | −52 | 20 224 | **214** |
| `voice + mod` | 17 530 | 17 450 | −80 | 17 664 | **214** |
| `usb + midi` | 4 172 | 3 964 | −208 | 4 352 | **388** |
| `libc` | 330 | 326 | −4 | 512 | **186** |

El primer intento de monitor dejó `graph (the pages)` en **120 070 B** (run `53165969545`,
6 B sobre el cap); se recortó la barra de carga y un ternario de la fila `DX`. Después, para
liberar las seis pistas sin mover caps, se midieron variantes del pase GlobalMerge de LLVM
(run `53184719790`):

| variante | 5 pistas imagen / libre | 6 pistas imagen / libre | `fx + slicer` 5 / 6 | resultado |
|---|---:|---:|---:|---|
| merge por defecto | 580 492 / 3 814 | 583 380 / 926 (no enlaza, +950) | 26 844 / — | 6 pistas fuera |
| `-enable-global-merge=false` | 578 316 / 5 990 | 578 496 / 5 810 | 27 088 / 27 088 | FAIL −208 en FX |
| **`-global-merge-ignore-single-use=false`** | **577 572 / 6 734** | **577 784 / 6 522** | **26 650 / 26 652** | **verde en ambos** |

La variante elegida fusiona también los globales de un solo uso, lo que cambia la
agrupación/offset en pi32v2: libera XIP en ambos perfiles y a la vez deja `fx + slicer` con
+230 B (5) y +228 B (6) bajo su cap. No se tocó ningún cap, piso, reserva ni umbral; el audio
y los datos no cambian (solo la dirección de los estáticos que el compilador agrupa). El
`.data+.bss` sube 164 B en 5 pistas por el relleno de los grupos fusionados, con 11 388 B
libres (reserva 4 096 B).

### 1.4 Seis pistas: ELF real y gates [CI + ELF AC791N]

Run **`53184719790`** (`measure/variants`, commit `806ca906`), perfil `FELUCCA_NPART=6` con
`app.ld` original (sin ampliar la ventana XIP), `tools/build.py` completo y `tools/budget.py --gate`:

| seis pistas | Fase 1/4 (`76fe4fb3`) | v3.7.5 | Fase 3/4 antes (`a8788b54`) | **Fase 3/4 final (`806ca906`)** |
|---|---:|---:|---:|---:|
| imagen / XIP usado | — | — | sin enlace (+950 B) | **577 784 B** |
| XIP libre (ventana 584 306) | — | — | −950 B | **6 522 B** (sobre ideal 4 096 por +2 426) |
| `.text` | — | — | — | **574 896 B** |
| RAM `.data+.bss` | — | — | — | **91 740 / 98 304 B** (6 564 libres) |
| LOWBUF | — | — | — | **29 524 / 32 768 B** (3 244 libres) |
| RAMTEXT / reach | — | — | — | **3 900 / 10 416 B; reach 10 932 B** |
| estado | cuarentena | cuarentena | cuarentena | **enlaza; checks, bootpack y caps verdes (experimental)** |

Módulos XIP de seis pistas (todos dentro de su cap, sin mover ninguno): `ui (the rest)`
133 166/133 376 (+210), `graph (the pages)` 119 112/120 064 (+952), `graph + sequencer`
70 652/71 680 (+1 028), `core + unattributed` 46 940/47 360 (+420), `engines`
30 502/30 720 (+218), `fx + slicer` 26 652/26 880 (+228), `storage + ota` 20 214/20 224
(**+10**, el más ajustado), `voice + mod` 17 462/17 664 (+202), `usb + midi`
3 962/4 352 (+390), `libc` 326/512 (+186). `build.py` verificó bootpack, reach y checks de
memoria; el paquete de 6 pistas se generó (identidad FM-1_965). El build de seis sigue
experimental y no se habilita en el firmware distribuido hasta Fase 4; no se tocaron
`NVOICE`, `ENG_ARENA_BYTES` ni `SLOT_ARENA_BYTES`.

## 2. Optimización de voice allocation

Todo en `firmware/src/voice.c` y `firmware/src/core.h`, sin cambiar prioridades, acordes, MONO,
LEGATO, UNISON, colas de release, notas sostenidas, duración ni timing MIDI:

- `voices_busy()` recorre `vpool[0..VDEAD-1]` una sola vez (17 slots con cinco pistas) en vez
  de `NPART × vn` por pista: `voices_busy` 80 → 50 B en el ELF.
- Los barridos de `lowest_held`, `voice_victim`, `trk_note_on` (gate de pista),
  `trk_note_off`, `trk_all_off`, `xf_held`, `engine_block` (pistas activas y limpieza) y
  `trk_fade_out` pasan de `NVOICE` a la ventana real `t->vn`: los slots `VDEAD` no pueden estar
  activos; se evitan comparaciones repetidas y direcciones fuera de la ventana.
- `voice_victim` salta una pista con `cnt == 0` antes de recorrer su ventana (no hay candidato
  activo que pesar) y conserva el reparto por `share` y la prioridad `soft`.
- `vpart_taken[]` y `vpart_denied[]` se mantienen como telemetría saturada de 16 bits por pista,
  escritas donde ya se contaban `voice_kills`/`voice_denied`; el monitor las lee sin recorrer la
  pool por frame.

No se tocó `voice_alloc`, `voice_start`, `voice_kill` ni los presupuestos de voces. El audio de
`drumx_multitrack_test` (NPART=5 y NPART=6) conserva **byte a byte** los mismos WAV que antes del
cambio en el compilador local:

- `drumx_mt5.wav`: `716cb5ad3b569f8d6e10853bc5b0f9d1db647218482cc138dd4a61e934b80d1d`
- `drumx_mt6.wav`: `c128cbb608bfe8733808fb76f87b11f04c69b322b1cef76438099950a7405e21`

Los hashes canónicos del runner Linux siguen siendo los de `tests/data/drumx_multitrack_wav.sha256`
(`2de112ef…` y `9fc41dfc…`) y se comprueban en el CI de la release.

## 3. Motores, DRUM-X y FX

- **Motores**: no se cambió ninguna ruta DSP ni se añadieron tablas. El benchmark mide los seis
  motores usados en la escena multipista (§1.1); el delta de coste con `NPART` es el de añadir
  pistas y voces, no un cambio de render. Los WAV y goldens de audio se mantienen.
- **DRUM-X**: la corrección de Fase 2 (`voice_window_grow` sin reempaquetar slots) se conserva;
  las lanes inactivas ya no se renderizan y sus colas siguen su curso. El coste medido de 1 a 8
  lanes (≈4–4,5 → ≈12–13 µs/bloque HOST) no cambió. No se cambió calidad, filtros, envelopes,
  interpolación, MORPH ni LAYER.
- **FX y buses**: no se cambió reverb, delay, chorus, distorsión, limiter ni rutas mono/stereo.
  El benchmark separa `full` y `dry` (delta FX de ≈3,4–4,1 µs/bloque HOST con sends en todas las
  pistas); las pruebas de audio multpista cubren cambios de preset/motor con pistas sonando y el
  CI ejecuta los goldens. No se recortó procesamiento de buses con colas activas.

No se encontró una optimización segura adicional de memoria en motores/DRUM-X/FX sin tocar el
audio o el formato; las rutas se dejaron intactas y el coste XIP real es el de §1.3.

## 4. Segunda liberación de memoria

Auditoría repetida sobre el ELF final (§1.3) y las estructuras HOST (§1.2):

- **XIP**: **6 734 B libres** (5 pistas), sobre el piso 2 304 (+4 430) y sobre el recomendado
  3 072 (+3 662), y **+2 638 B sobre el ideal 4 096** (el ideal se supera; ya no hace falta
  `--accept-below-ideal`). Frente a v3.7.5 (3 962) el margen sube 2 772 B. El cambio es la
  bandera medida `-mllvm -global-merge-ignore-single-use=false`; no se movieron caps, pisos,
  reservas ni umbrales.
- **RAM / `.data` / `.bss` / POOL / LOWBUF / NOINIT / RAMTEXT / stacks**: `.data+.bss`
  86 916 B de 98 304 (11 388 libres, +164 B respecto a v3.7.5 por el relleno de los grupos
  que fusiona el compilador; sigue muy por encima de la reserva de 4 096). POOL 315 200/327 680
  y LOWBUF 26 332/32 768 sin cambio; NOINIT 11 840/15 696; RAMTEXT 3 900/4 976 con reach
  **11 144 B** (+752); stacks 14 080/7 936/7 180 B.
- **Seis pistas**: enlaza con `app.ld` original y **6 522 B libres de XIP** (sobre ideal 4 096
  por +2 426), RAM `.data+.bss` 91 740/98 304 (6 564 libres), LOWBUF 29 524/32 768 (3 244
  libres), reach 10 932 B; todos los módulos bajo su cap (`storage + ota` +10 B, `ui +210`,
  `fx +slicer +228`). Se explica en §1.4; `NVOICE`, `ENG_ARENA_BYTES` y `SLOT_ARENA_BYTES`
  no se tocaron. Sigue experimental hasta Fase 4 y la medición física.
- `tests/xip_snapshot.json` se rebasó desde el ELF AC791N de `806ca906` (run `53184719790`)
  con `tools/xip_audit.py --save` sin `--accept-below-ideal`: 6 734 B libres, por encima del
  ideal 4 096. Refleja `.text` 574 684, `.data` 884 y `.bss` 86 020.

## 5. Mini mejora UI (GLO > MONITOR)

En `firmware/src/ui_graph.c`, con telemetría existente y un solo barrido de `vpool`:

- carga por pista: cada bloque T1..T6 muestra una barra de voces sonando (alto 6) dentro del
  bloque, y el acento de la etiqueta `Tn` si la pista sufrió robos (`vpart_taken[i]`);
- voces activas: se conservan `ACT/FREE/PK`, `REL/FADE/STL/DEN` y el pico de voces;
- estado de DRUM-X: `DX n` en la segunda línea de VOICES con las lanes DRUM-X activas;
- fila MULTICORE con un solo constructor `rowb` para los tres estados (CORES/TRIP/J).
- No se añaden estadísticas pesadas por frame; el barrido de la pool es de 17 slots y el render
  no cambia.

La baseline de píxeles se tomó del runner `ubuntu-24.04` (run `53170300612`, barrido completo
de `tests/ui_render`): **30 frames cambiados, 0 perdidos, 0 nuevos** de 7 601; solo afecta al
MONITOR y a las pantallas DRUM-X, como en la release anterior.

## 6. Tests y comprobaciones

| prueba | clase | resultado |
|---|---|---|
| `tests/multitrack_bench.c` NPART=3/4/5/6, alta en `run_tests.sh` | HOST | **all passed** en los cuatro; audio, timing, engines, DRUM-X, alloc y estructuras |
| `tests/drumx_multitrack_test.c` NPART=5 y 6 tras los cambios de voz | HOST | **all passed**; WAV locales byte a byte iguales a antes |
| `tests/poly_parts_test.c` / `tests/poly_test.c` | HOST | **all passed** / **all checks ok** |
| `tests/six_parts_size.c` NPART=3/4/5/6 | HOST | sumas y pendientes de §1.2 |
| `tools/build.py` + `budget.py --gate` 5 y 6 pistas, variante `ignsingle` `53184719790` | CI + ELF AC791N | **verde**; 5: imagen 577 572, libre 6 734, fx 26 650 (+230), todos los caps ok; 6: imagen 577 784, libre 6 522, fx 26 652 (+228), todos los caps ok, reach 10 932 B |
| `tools/build.py` + `budget.py --gate` variantes `nogm`/`off*`/`grpuse` `53184719790` | CI + ELF AC791N | `nogm` p5/p6 578 316/578 496 libre pero `fx + slicer` 27 088 **FAIL −208**; `off255/1024/4096` no mejoran 5 y rompen reach en 6; `grpuse` rompe reach; descartadas |
| `target build` 5 partes `53167013381` (medición previa) | CI + ELF AC791N + WASM | verde histórico; imagen 580 492, libre 3 814; superado por la variante final |
| `target build` 6 partes `53167015961` (medición previa) | CI + ELF AC791N | fallo histórico de enlace: `XIP overflowed by 950 bytes`; resuelto en `806ca906` |
| `xip_audit.py --save tests/xip_snapshot.json` | HOST sobre ELF AC791N | snapshot guardado; 6 734 B libres (> ideal 4 096), sin deuda declarada |
| verificación final `build.sh` + `budget.py --gate` + `target_budget.py` + `image_layout` + `stack_scan` 5 y 6 pistas, run `53187457011` (`9fa8bee5`) | CI + ELF AC791N | **todo rc=0**; 5: 577 572 / 6 734 libres, `xip_gate` rc=0 (0 B de crecimiento); 6: 577 784 / 6 522 libres; `BLOCK_PATH` 8243/8247 ≤ 8305, `DRUM_PATH` 1099 ≤ 1001 con +10 % en el límite, `FM6_PATH` 428 ≤ 400 con +7 %; layout y stack scan ok |
| `host tests` / ASan / UBSan / emulador / WASM / release package | CI | se verifican en el push de `main` de v3.7.6 (mismo commit de la release) |
| FM-1 física | — | **[NO MEDIDO]**: no se conectó, no se flasheó, bootloader/particiones intactos |

## 7. Riesgos y pendientes

- **XIP**: 6 734 B libres (5 pistas) y 6 522 B (6 pistas), ambas por encima del ideal 4 096.
  Los módulos más ajustados son `ui (the rest)` +206 B en 5 pistas y `storage + ota` +10 B en
  6 pistas: cualquier cambio futuro de UI o de storage/OTA debe recuperar bytes antes. No se
  movieron caps, pisos ni reservas.
- **Seis pistas**: enlaza y pasa todos los gates de recursos en CI; sigue experimental hasta
  Fase 4 y la medición en FM-1 física. El firmware distribuido sigue con `NPART=5`.
- **Físico**: **[NO MEDIDO]**; no hay evidencia de hardware en esta fase.
- **Audio**: sin cambios de DSP; los goldens de 25 WAV DRUM-X, multipista y P0 son la red de
  seguridad. Las cifras de tiempo HOST tienen ruido y no sustituyen una medición AC791N.
