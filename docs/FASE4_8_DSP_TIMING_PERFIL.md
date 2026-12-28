# FASE 4/8 — PERFILADO DSP, LATENCIA Y TIMING (2026-12-28)

Clases: **HOST** (los bancos de `tests/` compilados aquí con clang 23, x86-64) y **STATIC** (lectura de fuente).
**No hay AC791N ni unidad física**: este host no tiene pi32v2 y el FM-1 no está conectado. Ningún número de esta
página es una medida del instrumento, y ninguno se presenta como tal.

## 1. Perfil medido (HOST)

`tests/eng_bench.c`, un motor por corrida, 8 teclas sostenidas en T1, bloques de 32 muestras, mejor de 3 corridas de
2 000 bloques. La columna es el coste del bloque **menos el bloque silencioso**, así que dice lo que cuesta el motor:

| motor | µs por bloque (32 muestras) | µs por voz y bloque (8 voces) |
|---|---:|---:|
| WTABLE | **64.67** | 8.08 |
| ADDTV | **50.72** | 6.34 |
| NOISE | 16.07 | 2.01 |
| FM6 | 14.01 | 1.75 |
| WHEEL | 13.39 | 1.67 |
| PHASE | 11.52 | 1.44 |
| VOICE | 10.44 | 1.30 |
| DRUM | 8.22 | 1.03 |
| LOFI | 5.35 | 0.67 |
| ANALOG | 3.71 | 0.46 |
| *(bloque silencioso)* | 10.01 | — |

`tests/isr_bench.c`: el tick de TIMER5 cuesta **143–151 ns** (0.14 % del tick de 100 µs); `fm1__sr_bits` con 16 bits
es 106 ns y `fm1__sr_latch` 4 ns.

Lectura: **WTABLE y ADDTV son dos tercios del coste de un bloque con ocho voces**. Los dos son los motores caros y son
los que no tienen presupuesto propio en el gate del target (§5).

## 2. El recorrido del evento, tal como está

| etapa | dónde | qué hace |
|---|---|---|
| entrada física | `t5_key_scan` (2 µs) / `fm1_in` | la columna de 11 teclas se escanea en el tick; guarda `note_t0` |
| entrada MIDI | cola `midi_in_q` con `ms` y `frac` (1/64 ms) | el paquete entra por USB/TRS al anillo, con su instante |
| edad de la entrada | `key_age()` / `midi_age()` (seq.c) | 1/64 ms → muestras a 44.1 kHz: `(d * 1411) >> 11` (error < 0.02 %) |
| aplicación | `events_block(n)` | una vez por bloque: MIDI, teclas, latch, arp, motor, después `seq_tick` |
| microtiempo al grabar | `rec_note` | `gp = seq_pos - ext - IN_AGE`; el paso se parte por mitades y, con REC Q < 100, la posición se guarda en 1/32 de paso (`mic`) |
| note-off y duración | `rec_release` | `rdq[].on` cuenta las pulsaciones vivas; la última cierra el grupo y escribe la duración real en dieciseisavos del paso |
| note-off que se pierde | `midi_in_overflow` | un desbordamiento de la cola suelta todas las notas y los ties de las seis pistas |
| render | `mix_part` / `voice_amp` / `mix_block` | 32 muestras por bloque (≈725 µs a 44.1 kHz) |

Lo que eso significa para la latencia, dicho sin adornos:

- **La entrada se aplica al comienzo del bloque**, no en la muestra exacta: hasta 725 µs de espera, más el tick del
  escaneo (100 µs). El microtiempo del instante real no se pierde en la grabación porque viaja en `IN_AGE`.
- **No hay cuantización involuntaria a paso**: `rec_note` coloca la nota con la edad restada y `mic` guarda su lugar.
- **Un acorde no se reparte en el tiempo**: `events_block` recorre la cola entera en el mismo bloque, y el reparto de
  voces (`vshare`) se hace por bloque, así que las notas del mismo bloque arrancan en la misma muestra.
- **Las notas cortas no se alargan a un paso**: desde 3.3.40 la duración se escribe en dieciseisavos
  (`step_set_dur`), y `rec_release` la toma del último teclado levantado del grupo.
- **Notas aplazadas por el segundo core**: `voice_defer_flush` las toca al empezar el siguiente `events_block`; es
  una diferencia de hasta un bloque y sólo con el core 1 trabajando en ese instante.

## 3. Lo que ya está optimizado, para no repetirlo

- `voice_amp`: camino de amplitud constante sin `amp_at` por muestra (FASE 4, bit-idéntico).
- `tsvf_coef`: los coeficientes del filtro se calculan una vez por bloque, no por muestra; el lazo no divide.
- `soft_knee` fuera de línea (una copia en vez de diez).
- Las 14 copias de 24 B que halló `tools/dup_blocks.py` están en los lazos por muestra: no se extraen (fase 2/8, con
  el desensamblado).
- `mc_split`: una pasada por los 18 slots del pool, sin la indirección por parte.

## 4. Lo que NO se cambió, y por qué

Lo que la fase pide (filtros, envolventes, mezcla, voz inactiva, transición de presets) toca el sonido. La regla del
repositorio es que una optimización del DSP no se hace por corazonada: hay que demostrar que el sonido no se movió,
y la prueba son las **renderizaciones doradas** (`tests/golden.txt`, 311 renders, vía `tests/regress.c`).

**En este host esa prueba no corre**: `tests/regress.c` incluye `<sys/resource.h>` y `<sys/utsname.h>` y usa
`getrusage`, que llvm-mingw no trae. Sin ella, cualquier cambio en un lazo por muestra se entregaría sin la única
comprobación que lo autoriza, así que no se hizo.

Pendiente concreto, y primero de la próxima pasada: hacer portable el banco (`GetProcessTimes` en Windows, como
`tests/host_clock.h` ya hace con el reloj) para que la puerta dorada corra en este host. Después, atacar WTABLE y
ADDTV con A/B y bytes idénticos.

## 5. Pendientes nombrados

1. `tests/regress.c` portable (Windows): habilita la puerta dorada y el A/B de CPU en este host. **Bloqueado aquí,
   no simulado.**
2. Presupuestos de instrucciones en el target para los dos motores caros: `tests/target_budget.txt` sigue DRUM_PATH,
   BLOCK_PATH y FM6_PATH; WTABLE y ADDTV —dos tercios del coste de un bloque— no tienen tope propio.
3. Medida física: latencia de entrada, jitter de note-on y de note-off, y desfase de MIDI clock. Se leen en la unidad
   (no hay cifra de esas cuatro cosas en este informe).
4. Seis pistas en producción: siguen fuera por XIP (`docs/FASE3_8_MULTICORE_SEIS_PISTAS.md`).
