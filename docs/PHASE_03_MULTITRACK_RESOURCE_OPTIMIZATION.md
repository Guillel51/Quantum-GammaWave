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
- **[NO MEDIDO]**: todo lo físico (DMA/ISR reales, underruns, watchdog, pilas en ejecución) y
  el ELF AC791N de seis partes, que no enlaza.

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

Run `target build` **`53167013381`** sobre la rama de medición `measure/phase3_p5`
(`a8788b54`):

| magnitud | v3.7.5 (`3e2e3c13`) | Fase 3 (`a8788b54`) | delta |
|---|---:|---:|---:|
| imagen / XIP usado | 580 344 B | **580 492 B** | +148 B |
| XIP libre (ventana 584 306) | 3 962 B | **3 814 B** | −148 B |
| `.text` | 577 448 B | **577 596 B** | +148 B |
| funciones / constantes en `.text` | 1599 / 471 612 B · 715 / 87 938 B | **1599 / 471 762 B · 715 / 87 938 B** | +150 B en funciones |
| RAM `.data+.bss` | 86 752 / 98 304 B | **86 752 / 98 304 B** | 0 |
| POOL (incluye stacks) | 315 200 / 327 680 B | **315 200 / 327 680 B** | 0 |
| LOWBUF | 26 332 / 32 768 B | **26 332 / 32 768 B** | 0 |
| NOINIT | 11 840 / 15 696 B | **11 840 / 15 696 B** | 0 |
| RAMTEXT | 3 904 / 4 976 B | **3 904 / 4 976 B** | 0 |
| stacks user / exception / core 1 | 14 080 / 7 936 / 7 180 B | **14 080 / 7 936 / 7 180 B** | 0 |

Módulos XIP del ELF final:

| módulo | v3.7.5 | Fase 3 | delta | cap | libre |
|---|---:|---:|---:|---:|---:|
| `ui (the rest)` | 133 364 | 133 364 | 0 | 133 376 | **12** |
| `graph (the pages)` | 119 988 | 120 064 | **+76** | 120 064 | **0** |
| `graph + sequencer` | 71 314 | 71 350 | +36 | 71 680 | 330 |
| `core + unattributed` | 47 332 | 47 344 | +12 | 47 360 | 16 |
| `engines` | 30 602 | 30 602 | 0 | 30 720 | 118 |
| `fx + slicer` | 26 844 | 26 844 | 0 | 26 880 | 36 |
| `storage + ota` | 20 062 | 20 062 | 0 | 20 224 | 162 |
| `voice + mod` | 17 530 | 17 556 | +26 | 17 664 | 108 |
| `usb + midi` | 4 172 | 4 172 | 0 | 4 352 | 180 |
| `libc` | 330 | 330 | 0 | 512 | 182 |

El primer intento de monitor dejó `graph (the pages)` en **120 070 B** (run `53165969545`,
6 B sobre el cap). Se recortó la barra de carga (sin multiplicación/división por 7/6) y se quitó
un ternario de la fila `DX`; el run `53167013381` queda justo en el cap y el resto de módulos
sigue dentro. No se movió ningún cap.

### 1.4 Seis pistas: medición real del enlace [CI + ELF AC791N]

Run `target build` con `npart=6` **`53167015961`** sobre `measure/phase3_p6` (`a8788b54`):

```
ld: build/felucca.elf section `.c1_text' will not fit in region `XIP'
ld: region `XIP' overflowed by 950 bytes
```

| six partes | Fase 1/4 (`76fe4fb3`) | v3.7.5 | Fase 3/4 |
|---|---:|---:|---:|
| sobrepaso de enlace `XIP` | 686 B | 734 B | **950 B** |
| falta para enlazar con el piso 2 304 B | 2 990 B | 3 038 B | **3 254 B** |
| estado | cuarentena | cuarentena | **cuarentena** |

No hay ELF de seis partes, por lo que su RAM/ventanas y su coste AC791N de seis pistas son
**[NO MEDIDO]**; el coste HOST de estructuras es el de §1.2 y el enlace falla antes de producir
imagen. El build de seis sigue experimental y no se habilita en el firmware distribuido.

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

- **XIP**: 3 814 B libres, sobre el piso 2 304 (+1 510) y sobre el recomendado 3 072 (+742),
  282 B bajo el ideal 4 096. Frente a Fase 1/4 (4 042 libres) el margen baja 228 B: +148 B
  respecto a v3.7.5, concentrados en `graph_diag` (+76 B por el monitor) y ajustes LTO/ventanas
  de `voice.c` (+36 en graph+seq, +12 en core, +26 en voice). Se recortó lo necesario para no
  pasar el cap de `graph (the pages)` (120 064/120 064) y no se encontró un recorte seguro de
  ~230 B que no cambie UI/rutas de audio; **no se alcanza a mejorar el margen XIP de Fase 1** y
  se declara en vez de esconderlo. Caps, pisos y reservas no se movieron.
- **RAM / `.data` / `.bss` / POOL / LOWBUF / NOINIT / RAMTEXT / stacks**: idénticos a v3.7.5 y a
  Fase 1/4 en el ELF de cinco pistas (86 752 B usados de RAM, 12 480 B libres de POOL, 6 436 B
  libres de LOWBUF, 3 856 B de NOINIT, 1 072 B de RAMTEXT; stacks 14 080/7 936/7 180 B). Las
  tablas nuevas de telemetría caben en el relleno de alineación de `.bss`.
- **Seis pistas**: el enlace falla por 950 B de XIP; faltan 3 254 B para el piso. Se explica en
  §1.4; no se tocaron `NVOICE`, `ENG_ARENA_BYTES` ni `SLOT_ARENA_BYTES`.
- `tests/xip_snapshot.json` se rebasó desde el ELF de `a8788b54` con `--accept-below-ideal`
  (3 814 B libres) y queda como referencia del commit de cierre.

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
| `target build` 5 partes `53167013381` | CI + ELF AC791N + WASM | **verde**; imagen 580 492 B, XIP libre 3 814 B; caps/márgenes verdes |
| `target build` 6 partes `53167015961` | CI + ELF AC791N | fallo esperado de enlace: `XIP overflowed by 950 bytes` |
| `target build` 5 partes `53165969545` (intento previo) | CI + ELF AC791N | rojo solo por `graph (the pages)` 120 070/120 064; corregido y re-medido |
| `xip_audit.py --save tests/xip_snapshot.json` | HOST sobre ELF AC791N | snapshot guardado; 3 814 B libres (282 bajo ideal, declarado) |
| `host tests` / ASan / UBSan / emulador / WASM / release package | CI | se verifican en el push de `main` de v3.7.6 (mismo commit de la release) |
| FM-1 física | — | **[NO MEDIDO]**: no se conectó, no se flasheó, bootloader/particiones intactos |

## 7. Riesgos y pendientes

- **XIP**: 3 814 B libres; `graph (the pages)` queda exactamente en su cap y `ui (the rest)` a
  12 B. Cualquier cambio de UI futuro necesita recuperar bytes antes. No se mejoró el margen de
  Fase 1 (4 042 B) y se justifica arriba.
- **Seis pistas**: sigue en cuarentena con 950 B de sobrepaso y 3 254 B de falta para el piso;
  no se promete soporte hasta Fase 4 y la medición física.
- **Físico**: **[NO MEDIDO]**; no hay evidencia de hardware en esta fase.
- **Audio**: sin cambios de DSP; los goldens de 25 WAV DRUM-X, multipista y P0 son la red de
  seguridad. Las cifras de tiempo HOST tienen ruido y no sustituyen una medición AC791N.
