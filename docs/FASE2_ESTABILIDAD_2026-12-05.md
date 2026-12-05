# FASE 2 — estabilidad, DSP y el peor bloque (2026-12-05)

Base: `e27fe95c` (`main`). El reporte que abre la fase es de una unidad: **crashes y síntomas de underrun con varios
instrumentos a la vez**. Esta página separa tres cosas que no son la misma: lo que se reprodujo en HOST, lo que se
corrigió, y lo que **no** se pudo probar (unidad física y build AC791N: §4).

## 1. Qué se reprodujo, y con qué

| escenario | instrumento | resultado |
|---|---|---|
| transiciones bajo carga (motor, preset y FX cambiados con notas sonando, 4 000 bloques, 5 partes, 12 voces, MIDI) | HOST + ASan + UBSan (`tests/stress_live_test.c`) | **1 UB real**, corregido (§2); después, limpio |
| 20 s de audio, 5 partes, todos los buses alimentados, cambio de motor cada 64 bloques | HOST (`tests/audio_stress.c`) | pico 0.302 FS, 0 muestras fuera de rango, 0 no finitas, 0 saltos > 0.5 |
| peor bloque de la matriz de aceptación | HOST, reloj monotónico (`tests/load_max_test.c`, nuevo) | tabla de §3 |
| cinco partes con el mismo motor, 12 voces, FX on/off | HOST (`tests/load_bench.c`) | WAVETABLE 93.5 µs/bloque, FM6 64.0, LOFI 63.9; el resto ≤ 35 |
| crashes en la unidad | **no reproducido**: no hay unidad ni forma de provocarlo aquí | pendiente de hardware |

**Lo que el reporte de `audio_stress` NO era.** Ese test imprime p50/p99/max leyendo `CLOCK_PROCESS_CPUTIME_ID`, que
en este host de Windows tiene ~15 ms de granularidad: leía `p50 0.1 µs` (imposible) y sus “max 350 286 µs” eran
ruido de cuantización, no un bloque caro. No se usó como evidencia para nada, y `load_max_test` existe porque un
promedio (y un máximo mal medido) no puede responder a un underrun.

## 2. El defecto corregido: overflow de entero con signo en la ruta de audio

`firmware/src/dsp.c`, `voice_amp()`:

```
tests/../firmware/src/dsp.c:13:97: runtime error: signed integer overflow:
    -876598195 * 15429 cannot be represented in type 'int32_t'
SUMMARY: UndefinedBehaviorSanitizer: undefined-behavior dsp.c:13:97
```

`voice_amp` hacía `mulq15(mulq15(s, amp), VOICE_FS)`. El factor `amp` es Q15 y está acotado, pero **`s` no siempre es
una muestra**: un bloque después de un cambio de motor llega aquí el estado de otro motor (el polo leaky de NOISE, el
split del tilt de WAVETABLE), y ahí `s * amp` sale de `int32`, que en C es comportamiento indefinido. El propio archivo
ya tenía el primitivo para este caso (`mulq15_wide`, que parte el factor no acotado y es exacto mientras el producto
entre en el tipo) y lo usaban otros dos caminos; `voice_amp` era el que faltaba.

Corrección: `mulq15_wide` en las dos etapas. Es **bit-idéntica** siempre que el producto entre en `int32`, o sea en
toda muestra dentro de rango, y acota el caso patológico en vez de desbordar.

**Prueba de que el sonido no se movió (HOST):** se renderizaron 14 motores con `tests/hostsim.c` antes y después del
cambio y se compararon los WAV byte a byte: **los 14 idénticos** (`cmp` limpio en cada uno). Los golden renders del
repo no se pudieron usar como prueba aquí porque `tests/regress.c` incluye `<sys/resource.h>` y no compila en este
host; la comparación por WAV cubre lo mismo para este cambio.

## 3. El peor bloque, medido (HOST x86‑64; **no** es la AC791N)

`tests/load_max_test.c` (nuevo) mide **cada** semicarga con reloj monotónico y la divide por los cuatro bloques de 32
muestras que contiene. `avg/p50/p99/max` en µs por bloque de 32 muestras; el presupuesto del destino es 725 µs,
mostrado sólo como escala:

| escenario | avg | p50 | p99 | max | bloques > 725 µs |
|---|---:|---:|---:|---:|---:|
| cinco partes, cinco motores, todos los buses | 23.0 | 22.6 | 37.4 | **86.7** | 0 |
| lo mismo, cambio de preset cada 64 bloques | 22.2 | 21.9 | 41.5 | **50.7** | 0 |
| lo mismo, MIDI entrante mientras suena | 26.4 | 24.7 | 62.3 | **229.5** | 0 |
| doce voces en una parte (robo repetido) | 12.1 | 6.9 | 44.9 | **108.6** | 0 |
| material denso del secuenciador, con batería | 19.5 | 18.7 | 46.2 | **114.7** | 0 |

El test falla si un bloque pasa el presupuesto **o** si el máximo supera 4× su propio p99 (la forma de un pico que
vacía el DMA). Hoy pasa en los cinco escenarios. El pico de 229 µs del escenario MIDI es el más alto y está **por
debajo** del umbral de 4×; queda anotado para el build de destino, que es donde se decide el deadline real.

## 4. Lo que no se pudo probar (y no se declara)

| requisito | por qué no | qué haría falta |
|---|---|---|
| crash en la unidad con varias pistas | no hay unidad; el firmware no se puede ejecutar aquí como en la AC791N | equipo físico, o reproducción por un tercero con el mismo build |
| deadline de 725 µs en destino | sin toolchain pi32v2 ni SDK AC79 en este host | `target.yml` (CI) o WSL2: `tests/target_budget.py` sobre `build/felucca.dis` |
| WASM/emulador con el cambio | sin `emcc` | `emulator.yml` (CI) |
| seis partes + batería | **la arquitectura tiene cinco** (`NPART 5`): la sexta se quitó en v2.42.1 y restaurarla cuesta 4 448 B que no hay (Fase 1). El escenario de batería corre con el motor DRUM en una de las cinco | la restauración de la Fase 1, primero |
| segundo núcleo | ya implementado con self-test, palabra de control, timeout de 8 ms, `FX_SANE` y fallback a un núcleo (docs/AC791N_SECOND_CORE.md). **No se habilitó nada nuevo**: sin unidad no hay forma de comprobar estabilidad en los dos chips, y AGENTS §4 lo prohíbe | unidad con ambos JEDEC |
| telemetría nueva por pista/bus | no se agregó: `load_diag` (pico de semicarga, late, shed, `cpu_q8`) y `felucca_dbg` (max_us, halves, late) ya se publican en `MENU > ABOUT` y en `console`; meter un cronómetro más en el ISR sin poder medirlo en destino sería costo sin prueba | build de destino para medir el costo del contador |

## 5. Lo que esta fase entrega

1. **Corrección real**: el overflow de `voice_amp`, reproducible con UBSan, bit-idéntico en audio (14 motores
   comparados byte a byte).
2. **`tests/load_max_test.c`**: la matriz de aceptación medida por el **peor** bloque, conectada a `tests/run_tests.sh`,
   con detección de picos relativa al propio escenario.
3. **Un falso positivo descartado**: los “picos” de `audio_stress` eran la granularidad del reloj de Windows, no el
   firmware; queda dicho en la tabla para que nadie los vuelva a citar como underrun.

## 6. Pendientes

1. Repetir la matriz en el **build de destino** (`tests/target_budget.py`, `tests/load_bench` con `build/felucca.dis`)
   para tener el deadline de 725 µs en instrucciones del AC791N, no en µs del host.
2. Reproducir el reporte de la unidad: con el fix del §2, ¿desaparecen los crashes? Sin hardware, la respuesta honesta
   es que no se sabe; el fix elimina un UB real de la ruta de audio, no la causa probada del reporte.
3. Publicar la entrega: el cambio toca firmware, así que necesita `FELUCCA_VERSION` nuevo y paquete; **bloqueado en
   este host** (sin toolchain). Lo produce `target.yml` en CI o WSL2; hasta entonces `tests/release_due.py` lo marca.
