# FASE 4/6 — Audio multipista: qué se midió (2026-12-26)

Punto de partida: HEAD de la fase 3 (`03f1f419`). Clase de cada número, aquí y siempre:
**HOST x86-64** (pruebas), **build AC791N** (tamaños del ELF). **La unidad no está en el bus USB**: no hay ninguna
medida del FM-1, y las casillas que la piden quedan abiertas.

## 1. Lo que faltaba: salida por pista, no solo el master

`tests/audio_stress.c` ya sostiene la caja entera y mide el MASTER (pico, DC, saltos, NaN, CPU). Lo que no puede
decir es si una pista sigue en la mezcla: cinco pistas y batería sumadas a una señal pueden perder una pista y
mantener el pico igual. `tests/multitrack_out_test.c` (nuevo) pone **una altura distinta en cada una de las seis
pistas** y busca esa altura EN LA MEZCLA con un bin de Goertzel. Es la medida donde el oyente la oye.

Números [HOST], bloque de control 32 muestras:

| caso | medida |
|---|---|
| A. 6 pistas, 6 engines, envíos de reverb y chorus arriba, 12 voces | las **6** pistas presentes en la mezcla (nivel de cada fundamental: 45=477, 52=10 200, 57=633, 64=449, 69=539, 76=487); pico 20 307; 0 muestras no finitas |
| B. 18 notas pedidas, presupuesto 12 | **12 slots con gate, el presupuesto entero**; las 6 pistas conservan al menos una voz y siguen en la mezcla en su propia altura |
| C. cambio de preset en la pista 2 mientras suena | las otras cinco pistas **no se cortan** (nivel antes/después de cada una); 0 no finitas |
| D. 2 112 bloques con paradas, arranques y carga de sonido en las seis pistas a la vez | pico 22 419 (< 1,5 × 32 768), salto máximo 12 973 (< 0,9 × 32 768), 0 pasos > 0.5, 0 no finitas, **0 voces con gate después del release** |

Cómo se cuenta el pool: `V(t, i)` es `vpool[t->vidx[i]]`, así que sumar por pista cuenta la misma voz varias veces
(la primera versión de esta prueba leyó 24 voces de un pool de 12). Se camina `vpool[0..VPOOLN)`, el array real.

## 2. Márgenes del ELF actual (build AC791N, commit `03f1f419`)

```
window                 used   budget     free  reserve   state
XIP (app area)        581028  584306    3278     2304   ok
RAMTEXT (+ reach)       3724   10416    6692     8192   ok  reach 8480
.data+.bss             88664   98304    9640     4096   ok
LOWBUF                 26840   32768    5928     1024   ok
POOL                  304460  320512   16052     8192   ok
NOINIT                 15644   15696      52        0   ok
stacks: user 14080 B, exception 7936 B (guarded, app.ld)

ui (the rest)           132864 / 132890 B     +26  ok
graph (the pages)       116986 / 117020 B     +34  ok
graph + sequencer        66822 /  67200 B    +378  ok
core + unattributed      60690 /  60700 B     +10  ok
engines                  28268 /  28300 B     +32  ok
fx + slicer              26342 /  26500 B    +158  ok
storage + ota            19592 /  19600 B      +8  ok
voice + mod              15366 /  15400 B     +34  ok
usb + midi                4142 /   4204 B     +62  ok
libc                       330 /    334 B      +4  ok
```

## 3. Recuperación de margen: lo que se buscó y lo que se encontró

Se barrieron los cuerpos de función de la imagen buscando **duplicados byte a byte** (el camino más seguro para
recuperar XIP sin cambiar comportamiento): instrucciones por dirección desde `felucca.dis`, concatenadas por
símbolo desde `felucca.syms`, comparadas exactas entre funciones de ≥ 24 B.

**Resultado: 0 B en 0 grupos.** El compilador ya fusionó todo lo idéntico; no hay una función repetida que sacar. La
búsqueda queda como método (script en el commit) para el día en que reaparezca.

Los tres módulos más apretados siguen siendo `core + unattributed` (+10 B), `storage + ota` (+8 B) y `libc` (+4 B),
y `ui (the rest)` con +26 B. Ningún tope, reserva ni piso se movió en este turno.

## 4. Instrumentación del motor de audio, revisada

`audio.c` cuenta lo que el dueño pidió y lo publica en `felucca_dbg` / `load_diag`: `halves`, `late`, `max_us`,
`cpu_q8`, y `audio_lost` (una mitad repetida por el DMA). La ruta del ISR ya hace, en este orden, `ack_half()`
antes de renderizar, cuenta la mitad repetida y marca `late` si el DMA avanzó durante el render. **No se cambiaron
contadores ni umbrales**: lo que falta es la medida del target (§5).

## 5. Bloqueado (no medido)

- **Tiempo real de bloque en AC791N, P50/P95/P99/P99.9 y bloques sobre 725 µs**: necesita la unidad o un soak
  con instrumentación en ella. El `target build` da el coste estático (instrucciones por función, gate de CPU),
  no el tiempo.
- **Mitades DMA perdidas/repetidas en el aparato, interferencia de flash y latencia de salida**: sin unidad.
- **Verificación física** de todos los criterios de cierre de la fase: abierta.

## 6. Pendientes que pasan a la fase siguiente

1. Medir el bloque en el FM-1 (contadores ya presentes: `late`, `audio_lost`, `max_us`, `cpu_q8`).
2. `ui (the rest)` con +26 B: cualquier arreglo de estabilidad en `ui_*.c` necesita liberar antes.
3. `NOINIT` con 52 B: ídem para cualquier buffer no inicializado nuevo.
