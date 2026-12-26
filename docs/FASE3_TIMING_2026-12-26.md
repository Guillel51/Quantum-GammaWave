# FASE 3/6 — Timing musical: la nota medida en la salida (2026-12-26)

Punto de partida: HEAD de la fase 2 (`78edad9c`). Clases de evidencia: **HOST x86-64** para todo lo que sigue,
**build AC791N** para el tamaño de la imagen. **La unidad no está en el bus USB**, así que no hay ninguna medida
del FM-1 en este documento y las casillas que la piden quedan abiertas.

## 1. El defecto encontrado y corregido

`st_add_note()` (firmware/src/seq.c) guardaba una nota en el step así:

```c
if (s->n < 4u) s->n++;
s->note[s->n - 1u] = (uint8_t)note;
```

`step_t.note[4]` guarda cuatro notas. Con el step lleno, `s->n` no sube y la escritura cae en `note[3]`: **la
quinta tecla de un acorde grabado SUSTITUÍA a la cuarta**. El patrón tocaba después una nota que el intérprete no
puso y perdía una que sí puso. No es corrupción de memoria (sigue dentro del array), es material perdido.

Arreglo: un step lleno devuelve 0 y no toca nada; las cuatro que entran son las cuatro primeras.

Medido [HOST] en `tests/timing_out_test.c`, caso E, cinco teclas (60 62 64 65 67):

| | notas del step |
|---|---|
| antes | `n=4  notes 60 62 64 67` (la cuarta era la quinta) |
| después | `n=4  notes 60 62 64 65` (las cuatro primeras) |

Imagen AC791N: **581 028 B de 584 306 (3 278 libres)** antes y después; el cambio no mueve un byte de XIP
(`target build` verde del commit `1d4e8222`, run `51908738787`).

## 2. La medida que faltaba: la nota en la señal

Los tests que existían (`seq_dur_test`, `seq_hold_test`, `timing_fidelity_test`) comprueban lo que el secuenciador
**guarda** y en qué step lo toca. Ninguno renderizaba un bloque, así que una nota que el modelo dice de 400 muestras
podía sonar 300 y todos pasaban. `tests/timing_out_test.c` llama a `mix_block()` —lo mismo que la ISR— y lee del
sonido y de las voces cuándo empieza y cuándo acaba cada nota.

Números [HOST x86-64], bloque de control `CTL = 32` muestras (725 µs a 44,1 kHz):

| caso | medida |
|---|---|
| A. tecla mantenida 4 bloques (128 muestras) | suena desde el primer bloque; el gate cierra en el bloque de la soltada; 3 008 muestras de release (del preset) |
| B. acorde de 3, 4, 6 y 8 teclas pulsadas en un escaneo | todas suenan; inicio en el **mismo** bloque (0 muestras de desfase); release en el mismo bloque |
| C. acorde del secuenciador, STRUM 0 | las 4 notas en el mismo bloque: **sin arpegio propio** |
| C. el mismo con STRUM 2 | escalonado a propósito: notas en bloques 12..15 |
| D. la misma altura dos veces seguidas | 4 flancos de gate: dos notas, no una larga |
| D. dos partes de seis notas | 6 + 6 de 12 voces, ninguna roba a la otra |

Con esto, el "arpegio involuntario" que el dueño describe **no se reproduce en estas rutas en host**: los acordes
entran juntos. Lo que sí queda medido es el techo de resolución y los límites del modelo (§3).

## 3. Límites que la medida deja nombrados (no son el defecto corregido)

- **Resolución de un bloque.** Un evento solo puede empezar en un límite de bloque: 32 muestras = 725 µs. Es la
  cuantización máxima de cualquier nota, grabada o reproducida. No se toca sin subir el coste de la ISR.
- **STRUM con gap menor que un bloque.** `seq_tick` entrega como mucho una nota por bloque al escalonar, así que un
  STRUM cuyo hueco sea menor que 725 µs suena a un bloque por nota, no al hueco pedido.
- **Cuatro notas por step.** Un step guarda cuatro notas (`step_t.note[4]`, `KB_CH`). Un acorde de más teclas
  suena entero en vivo (hasta 12 voces, caso B y D), pero grabado conserva las cuatro primeras. Subir el límite
  cambia `step_t`, el formato de proyecto y ~1,5 KiB de RAM: va en un cambio propio, con su versión de proyecto.
- **Unidad.** Latencia de DMA, jitter del cristal y deriva del reloj externo de MIDI no se pueden medir sin el
  aparato: quedan abiertos.

## 4. Pruebas

`tests/timing_out_test.c` (nuevo, 5 casos + 12 comprobaciones) está en `tests/run_tests.sh`. Corridos en este host:
`timing_out_test`, `seq_dur_test`, `seq_hold_test`, `timing_fidelity_test`, `poly_voices_test`: **todos verdes**
después del cambio. `target build` del commit verde; `coherence` verde.

## 5. Pendientes que pasan a la fase siguiente

1. Acordes grabados de más de cuatro notas (formato y RAM, con versión de proyecto).
2. Escalonar STRUM por debajo de un bloque, si el dueño lo pide como musical.
3. Medir latencia de salida, jitter y deriva en el FM-1 cuando arranque.
4. Casilla «verificación física» de la fase: **abierta**.
