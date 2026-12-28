# FASE 9/10 — INTEGRACIÓN TOTAL, RECURSOS Y REGRESIONES (2026-12-28)

Commit medido: **`c2507548`**. Clases de cada afirmación: **HOST** (x86-64 Windows), **CI** (Linux del repo),
**AC791N** (enlace del firmware, no lectura de la unidad), **física** (ninguna: no se abrió el puerto ni se tocó la
unidad).

## 1. Qué encontró la integración

Dos defectos, los dos míos, los dos corregidos en este commit.

### R1 — `ui (the rest)` quedó 8 B por encima de su tope

La fase 5 marcó `comp_knob`/`shape_knob` como `noinline` para bajar el marco de `edit_param`. En HOST eso salió bien.
En el ELF del AC791N costó **46 B de XIP** y el módulo de UI pasó de `132 852 / 132 890` a `132 898 / 132 890`:
**+8 B sobre el tope**. Nadie lo vio porque `host tests` se canceló en la CI de cada commit de esa campaña y el build
de target solo mostró el primer paso rojo.

Medido antes y después en el ELF:

| | ui (the rest) | libre |
|---|---|---|
| antes de la fase 5 (`2379f109`) | 132 852 / 132 890 | 38 |
| con el `noinline` (`60a2d9b0`) | 132 898 / 132 890 | **−8** |
| este commit (`c2507548`, revertido) | 132 852 / 132 890 | 38 |

Decisión: **revertido** (`4c4bef91`). El marco de `edit_param` vuelve a 3 608 B y se queda ahí a propósito: el módulo
no tiene bytes para la mejora y el tope no se toca. La medición está arriba para no repetir el intento.

### R2 — `xip_off_test.py` rojo desde la fase 1

La puerta "XIP off: every SFC entry point runs with interrupts masked" exigía el contador en el **encabezado**
(`static volatile uint8_t fm1_irq_depth;`). La fase 1 movió la única definición a `src/audio.c` y dejó
`extern volatile uint8_t fm1_irq_depth;` en `hal/fm1_irq.h`, que es lo correcto y lo que prueba
`tests/irq_cross_tu_test.py` con `nm`. La puerta llevaba **roja desde el 2026-12-23** sin que se viera: `host tests`
cancelado en la CI de esos commits.

Corregida la comprobación, no el código: ahora exige el `extern` en el encabezado, **exactamente una** definición en
`src/*.c` (`audio.c`) y **ningún** `static` del contador. Es más estricta que antes, no menos. Verde en HOST:
`xip_off: ok (… the mask counts its nesting)`.

### R3 — la CI por fin corrió `host tests`, y trajo tres grupos rojos

El job se cancelaba en cada commit por `concurrency: cancel-in-progress` del propio workflow: cualquier push
nuevo mataba el anterior. Al dejar de empujar, la corrida de `aa003ecb` **terminó**: 7 412 comprobaciones `ok` y
tres grupos en rojo, los tres por defecto mío o por una prueba que nunca se ejecutó.

1. **UI pixels: 32 frames `*_crash_hang` cambiados.** Es la página de cuelgue, y el cambio viene de la fase 7
   (`cr_stop_class()` pide el magic y rechaza `emu = 0xFFFFFFFF`). Las 32 paletas de esa pantalla dicen ahora
   `CAUSE WATCHDOG` en vez de nombrar una clase desde un registro sin comprobar. **Revisado a ojo**: rendericé
   `GREY_crash_hang` y `ABYSSAL_crash_hang` (240×240) y la página se lee: `CAUSE WATCHDOG`, `VEC FFFFFFFF NO
   VECTOR`, `ID 0C009F94 WATCHDOG`, `STK 2860 ENG 3 AUD 0`. Referencia re-generada con `ui_pixels.py --update`
   **solo** para esos 32 nombres: 7 601 frames, diff de 64 líneas (32 fuera, 32 dentro), ningún otro frame se
   movió. Razón en el commit, como pide la propia herramienta. La lista lleva papeles (`tests/ui_pixels.meta.json`:
   commit, run, runner, sweep) y `tools/ui_baseline.py verify` los exige: por eso el re-base se cierra con
   `ui_baseline.py fetch`, que despacha `host tests`, toma **la lista del runner** y la firma. Una lista escrita a
   mano en este host es una lista sin papeles, y la CI la rechaza aunque los frames coincidan.
2. **IRQ CROSS TU rojo por una prueba, no por el árbol.** `tests/irq_cross_tu_test.py` leía `CC` del entorno y lo
   pasaba como `argv[0]`. `run_tests.sh` exporta `CC` como **comando completo con flags**
   (`cc -O1 -Wall -Wno-unused-function -include tests/host_clock.h`), así que cada `subprocess` moría con
   `FileNotFoundError` y el grupo se ponía rojo nombrando la forma del árbol. Ahora hace `shlex.split`. Verde en
   HOST con `CC` con flags.
3. **Dos pruebas que nunca se ejecutaron.** `tests/run_tests.sh` tenía dos registros de la fase 3 con un `\n`
   literal en vez de una continuación de línea: la suite ejecutaba `n python3 ...` y reportaba
   `Error: xinvalid version 'python3'` (IRQ DEPTH WITNESS y C1 STACK PAINT). Es exactamente el defecto que el
   comentario de la línea 917 del mismo archivo ya avisaba. Los dos quedan en una línea y corren: los dos pasan.

## 2. Recursos: antes / después / ahora

Valores de referencia que dio el propietario, el ELF de `60a2d9b0` y el ELF de este commit. Todo en bytes.

| Región | referencia histórica | `60a2d9b0` (con el `noinline`) | `c2507548` (este) | libre ahora |
|---|---|---|---|---|
| XIP total | 580 808 / 584 306 | 581 028 | **580 980** | **3 326** (ref: 3 498) |
| `.data` + `.bss` | 88 652 / 98 304 | 88 648 | **88 628** (data 876, bss 87 752) | **9 676** |
| NOINIT | 15 644 / 15 696 | 15 652 | **15 652** | **44** |
| POOL | 311 648 / 327 680 | 311 648 | **311 648** (pilas 7 188) | **16 032**, suelo 8 192 |
| LOWBUF | libre 5 928 | 26 840 / 32 768 | **26 840 / 32 768** | **5 928** |
| RAMTEXT | libre 1 276 | 3 848 / 5 008 | **3 848 / 5 008** | **1 160** |

XIP por módulo, `c2507548`:

| módulo | XIP | tope | libre |
|---|---|---|---|
| core + unattributed | **60 778** | 60 700 | **−78** |
| engines | 28 026 | 28 300 | 274 |
| fx + slicer | 26 390 | 26 500 | 110 |
| graph (the pages) | 117 020 | 117 020 | **0** |
| graph + sequencer | 66 784 | 67 200 | 416 |
| libc | 330 | 334 | 4 |
| storage + ota | 19 552 | 19 600 | 48 |
| ui (the rest) | 132 852 | 132 890 | 38 |
| usb + midi | 4 142 | 4 204 | 62 |
| voice + mod | 15 336 | 15 400 | 64 |

Pilas, DMA y presupuesto de frame:

| medida | valor | método |
|---|---|---|
| Cadena de pila más profunda | **4 288 B** | `tools/stack_worst.py felucca.elf --dis` |
| Marco más grande | `edit_param` 3 608 B; `ed_handle` 2 616; `fm1_main` 1 368 | ídem |
| Pilas del núcleo 1 | 7 188 B reservados | `resources.json` |
| Buffers DMA | `cv_buf` 59 520, `rv_buf` 32 768, `sl_buf` 32 768 (`.pool`) | `resources.json` |
| XIP de texto | 578 140 | `resources.json` |

Hashes del ELF medido (`c2507548`):

```
9f3089a69e1fb382f45c48c281aa9bd715ff0f7f2e94b53842890377988f70e4  felucca.elf
41bc227e4ec4f24ba27102ef377f43a0d791cf524704492bb9f973fa77bae280  felucca.bin
a7e868bc6cdc3d55fcc68443904cce0f2e1a1a87b68d4aeb83f092a7827ef4a8  felucca.fwsc
```

## 3. Márgenes: lo que no se toca y lo que sigue rojo

Sin cambios de topes, techos, suelos, flags ni reservas. **`core + unattributed` sigue en +78 B (60 778 / 60 700)**.
Los cinco intentos medidos de liberarlo dieron 0 B, +2 B o no compilaron (uniones, `section_store`, `edit_param`).
Mover funciones a otro módulo sí cabe en bytes (por ejemplo `crash_hold` 42 B a `storage + ota` y `splash_step` 50 B a
`usb + midi`), pero deja esos módulos con 6 y 12 B libres: eso **empeora** el margen preventivo en vez de
mejorarlo, y es exactamente lo que la fase prohíbe. **Es una decisión de producto**: o se borra un campo del registro
de cuelgue, o se da módulo y tope a los archivos huérfanos (`song_main.c` 1 762, `deco.c` 930, `qg_graph_extra.c`
846).

Márgenes preventivos hoy, sin contar ese rojo:

- `graph (the pages)`, `libc` y `storage + ota`: **0, 4 y 48 B**. No son márgenes, son empates. Un cambio en esos
  módulos necesita una compensación en el mismo archivo.
- RAMTEXT bajó de 1 276 a **1 160 B** libres desde la referencia: las rutas nuevas de IRQ y multicore se copian a
  RAM, y eso cuesta margen. Es el costo real de las fases 1–4.
- NOINIT: **44 B**, el más ajustado del firmware después de `graph`.

## 4. Matriz de la fase

Estado por prueba. "HOST" = corrida local de `tests/run_tests.sh` en este Windows. "CI" = GitHub Actions.

| prueba | dónde | resultado |
|---|---|---|
| HOST tests (todo `run_tests.sh`) | HOST + CI | CI `aa003ecb`: **7 412 `ok`, 3 grupos rojos** (R3, corregidos). Local, Windows: 1 256 `ok`, 1 fallo (R2), y las sesiones POSIX se saltan |
| ASan | CI Linux | el host Windows no tiene `<sys/wait.h>`; esas sesiones se saltan aquí y las corre la CI |
| UBSan | HOST + CI | verde en el tramo local (incluye `fuzz_proj`, `fm4/fm6`) |
| memoria (`.data`/`.bss`/POOL/LOWBUF/NOINIT) | CI | medidas en §2; el paso "memory reserves" pasa |
| stack (cadena y marcos) | HOST | 4 288 B, medido |
| crash (estados de arranque, familias, captura) | HOST | `crash boot states: passed`, `crash_stability`, `hang_*` |
| SysEx 0x14 | HOST | `diag`/`crash_report` verdes |
| backup | HOST | `chip_test`: 0 fallos; dos pasadas, lectura sin escritura |
| golden UI (píxeles) | CI + HOST | R3: 7 601 frames, referencia re-generada; dos frames mirados a ojo |
| recuperación con fixtures | HOST | `storage_cut` 40 objetos / 160 cortes |
| multicore / pool / IRQ / DMA | HOST + CI | `mc_box`, `mc_selftest`, `mc_join`, `irq_guard`, `irq_pairs`, `irq_restore`, `wait audit` |
| audio y six-track | HOST | `audio_sup` 55 628 comprobaciones, `audio_test`, `chord_voicing` |
| golden UI | CI Linux (píxeles) | aquí no se puede fijar píxeles entre plataformas; corre en la CI |
| proyectos / persistencia / editor | HOST | `persistence`, `fuzz_ed`, `proj` |
| emulator | CI | job **success** en `4c4bef91` |
| WASM / web / installer / package | CI | NO_PACKAGE=1 en local; la CI los corre |
| coherence check | CI | **success** en `c2507548` |
| target AC791N | CI | **failure**, y solo por §3 (`per-module XIP caps`, `margin gate`) |
| resource map / layout / budget | CI + HOST | `resources.json` y `budget.json` de este commit usados arriba |

## 5. Coherencia de funcionalidades

Lo que las pruebas cubren de punta a punta en este árbol: motores FM6/FM4/feluccas y sus conversiones, presets de
fábrica (319 dentro de sus seis ranuras), FX y slicer (RMS y envolventes), seis pistas y su mezcla, grabación de
audio, MIDI y SysEx, secuenciador y microtiming, proyectos y su carga con cortes a mitad, editor y `edit_param`,
temas/gradientes/animaciones (píxeles en CI), USB (descriptores y ruta de actualización), backup y recuperación.

**No verificado:** nada de eso se probó en la unidad física. El emulador de la CI es una simulación, no la FM-1.

## 6. Investigación del watchdog: sigue abierta

- **Corregido y testeado (HOST):** máscara IRQ contada y anidada, `irq_restore` que libera nivel, frontera
  multicore con acuse, captura de cuelgue con magic y `emu` imposible, `clamp` que evita el UB de `fm6_note_init`,
  conteo modular del soak.
- **Compilado y medido (AC791N):** todo lo anterior está en el ELF de `c2507548`, con las ventanas de §2.
- **Verificado en emulador:** job del emulador verde.
- **Pendiente de hardware:** power cycle real, soak de horas, backup de 1 MiB de verdad, matriz A–M, el síntoma de
  notas cortas y acordes arpegiados (no reproducido en HOST), y la causa raíz del watchdog. **No está resuelto.**

## 7. La entrega: 27 commits de firmware sin publicar

`tests/release_due.py` dice: **44 commits después de `v3.6.3`, 27 tocan el firmware, y `HEAD` es `v3.6.8` sin tag**.
La regla del propietario (§10 del AGENTS.md) pide un parche por cambio de firmware, publicado desde el mismo
commit. No se cumplió en las fases 1–9.

**Bloqueado, y se reporta como bloqueado:**

1. `./build.sh --release` necesita el toolchain `pi32v2` (ELF de Linux). Este host no lo tiene y no hay WSL.
2. Aunque lo hubiera, el build de target está rojo por `core + unattributed` (+78 B), y un cambio de versión no
   arregla un tope.
3. Publicar el emulador, el instalador y el sitio con una versión que el firmware no puede enlazar sería peor que
   no publicar: el sitio diría `v3.6.9` y el `.fwsc` no existiría.

Lo que sí queda hecho: `coherence` verde en `804f0193` (la documentación y el sitio no nombran una versión que no
existe), y ningún tag falso. **El primer paso de la próxima sesión es liberar los 78 B y publicar `v3.6.9`**, con
el ciclo `tools/ship.py` completo.

## 8. Commit

`804f0193` — la corrida de `host tests` que la CI por fin completó y los tres grupos rojos que encontró (R3), con el revert de R1 en `4c4bef91` y el soak de la fase 8 en `4b3ed0ec`.
