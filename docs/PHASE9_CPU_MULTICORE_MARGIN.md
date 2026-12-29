# FASE 9/13 — CPU, reparto multicore y picos: qué se midió y qué se cambió (2026-12-29)

Árbol al empezar: `main` en `1aaefaea` (v3.6.16, fase 7/13). Versión que entrega: **ninguna; esta fase no cambia el
firmware** — el único cambio de código que se probó se midió y se revirtió (§2), y por §10 (corrección del
2026-12-04) un cambio que no toca el firmware no sube versión ni publica release.

Clases de medición, como manda §4, y no se mezclan en ninguna tabla:

| Clase | Qué es | Qué NO es |
|---|---|---|
| **AC791N estático** | instrucciones del desensamblado del build de destino (`build/felucca.dis`), contadas con la regla del presupuesto: cada instrucción dentro de un bucle, ×4 por nivel de anidamiento, un divide ×9 | no son ciclos, no son tiempo, no son la unidad |
| **HOST dinámico** | `tests/regress` y `tools/budget.py` en x86-64 (instrucciones por muestra, ns del host) | no es el AC791N |
| **unidad** | **no hay** en esta fase: no se midió ninguna duración de bloque, ni P99, ni underruns | — |

## 1. Herramienta nueva: el coste de un escenario en sus tres partes

`tools/cpu_scenarios.py` suma el modelo por clase y responde lo que `target_budget.py` (una función) y
`cpu_profile.py` (una función × una tasa) no responden: cuánto de un segundo es **fijo por tick**, cuánto **fijo por
bloque** y cuánto **por voz**. Usa el mismo conteo y las mismas tasas (TIMER5 = 10 kHz, bloque = 44 100/32 = 1 378 Hz)
y nombra la clase en cada salida.

```
$ python3 tools/cpu_scenarios.py build/felucca.dis
cpu_scenarios: fixed per tick 4.42 M/s, fixed per block 40.42 M/s, worst render per voice 0.66 M/s
  idle (no note, no sequence)               44.84 M weighted/s
  one track, one note                       45.50 M weighted/s
  five tracks sounding                      48.13 M weighted/s
  twelve voices (the pool)                  52.74 M weighted/s
```

**Cómo se lee y cómo no.** El fijo por bloque (40.42 M/s) está dominado por `pfx_block` (20 181) y `events_block`
(7 946), y ese número es del **modelo de anidamiento**: `pfx_block` tiene 412 instrucciones propias dentro de bucles
de cinco niveles y la regla las pesa ×4 cada nivel. No son 40 M instrucciones por segundo de reloj. El modelo sirve
para comparar dos builds con la misma herramienta y para ver la forma (tick / bloque / voz); no para decir "tanto por
ciento de CPU".

Separación por clase (AC791N estático, listing de `eaff6b97`):

| Clase | Funciones | Coste ponderado | Tasa |
|---|---|---|---|
| Fijo por tick | `t5_key_scan` 224, `fm1_timer5_irq` 212, `t5_ms_account`… | 4.42 M/s | 10 kHz |
| Fijo por bloque | `pfx_block` 20 181, `events_block` 7 946, `fx_run` 861, `mix_block` 113, `mc_split` 98 | 40.42 M/s | 1 378 Hz |
| Por voz | `text_run` 478, `fm6_render` 310, `wt_render` 294, `add_render` 251, `formant_render` 240, `wheel_render` 237, `noise_render` 233, `lofi_render` 145, `drum_mix` 123 | 0.66 M/s por voz | hasta 6 partes × bloque |

## 2. El cambio que se probó, se midió y se revirtió: un test por bloque en el lazo de salida de FM6

`fm6_render` (eng_fm6.c) cerraba cada bloque con:

```c
for (i = 0; i < FM6_N; i++) {
    ...
    out[i] += fg == 65536 ? (int32_t)(((int64_t)x * a) >> 26) : (int32_t)(((int64_t)x * a * fg) >> 42);
}
```

`fg` es la ganancia de liberación **del bloque**: la misma para las 32 muestras. El condicional se evaluaba en cada
muestra, para cada voz FM6 que suena (hasta seis partes por bloque). Ahora el test se hace una vez y los dos cuerpos
son la misma aritmética que antes: el caso común (`fg == 65536`, nota sostenida) sin el segundo producto, y la cola
de liberación con él. No cambia ni un redondeo, así que los renders dorados tienen que salir idénticos.

| Medición | Antes | Después | Δ |
|---|---|---|---|
| `fm6_render` instrucciones (AC791N estático) | 638 | 660 | **+22** |
| `fm6_render` coste ponderado (AC791N estático) | 310 | 329 | **+19** |
| `fm6_render` tamaño (HOST, `mem_delta.py`) | 2 595 B | 2 673 B | +78 B |
| `fm6bank_test` (HOST) | verde | verde | igual |

**Y se revirtió**, porque el beneficio no está medido en ninguna clase que este host pueda medir. El ahorro es
dinámico (un compare y un select menos **por muestra ejecutada**), y el modelo del presupuesto pondera instrucciones
presentes en el código, no ejecutadas: al desdoblar el lazo la función tiene más instrucciones y el único número que
sé medir empeora. La regla de la fase es conservar sólo cambios con beneficio medido, así que el árbol queda como
estaba y el intento queda escrito con sus números. Medirlo de verdad pide la unidad (o un `cpu2_job_us` por bloque
con el cambio dentro), y no la hay.

## 3. Lo que se investigó y NO se cambió, con el motivo

| Candidato | Por qué no |
|---|---|
| Mover los buses a core 0 o partir una voz entre cores | La sincronización y la latencia del mailbox sólo se pueden medir en la unidad; el documento de la fase 4 ya lo dice y nada cambió. Moverlos por intuición está prohibido por §3 |
| `pfx_block` y su 37.7 % | Es el peso del modelo de anidamiento, no del reloj. Su salida rápida (`!held && !pfx_any && !lane && !nw`) ya evita el recorrido cuando no hay punch-in, y `beat_samples()` ya se llama sólo cuando hace falta (fase 4) |
| `mc_split` | 98 ponderadas por bloque (0.2 % del modelo); ya es una pasada sobre 18 slots sin indirección (fase 4) |
| Divides en `ag_page_tone` (8) y `wh_page_tone` (6) | 66 k divides/s en el modelo: ~0.2 % de un núcleo a 320 MHz. Cambiarlos toca la aritmética de tono y los dorados por una ganancia que el modelo no distingue de ruido |
| Caché de parámetros por preset | Las cachés que existen (`beat_samples`, `div_samples`, `fm6_eff`, `fm6_lfo_*`) ya se invalidan al cambiar tempo/reloj/preset. No se encontró una que trabaje de más con invalidación correcta sin costo de RAM en un módulo con margen |
| `events_block` con la canción detenida | Ya tiene guardas por bloque (transporte, `key_latch` una vez, cola MIDI vacía no entra al bucle); quitar el resto exige demostrar que ningún estado cambia, y eso es un rediseño, no una optimización de esta fase |

## 4. Indicador por core: lo que hay y lo que no se inventa

ABOUT y la consola ya publican, con datos reales:

- **CPU LOAD**: `song.cpu_q8` (carga del bloque, medida con TIMER4) y el peor bloque desde el encendido
  (`load_diag`), con la clase nombrada en pantalla.
- **MULTICORE**: `mc_status()` (`CORES 2` / `CORES 1 (…)`), `J n` (bloques en que core 1 tomó parte) y `TRIP n`.
- **Consola**: `cpu2_jobs`, `cpu2_tracks`, `cpu2_wait_max_us`, `cpu2_job_us` (lo que tardó el último trabajo de
  core 1, en µs, medido por core 1) y `cpu2_revives` (fase 7).

El reparto de carga **por core** se puede leer hoy mismo: `cpu2_job_us` es el tiempo real de core 1 por bloque y la
carga total está en CPU LOAD. Lo que **no** se añadió es un porcentaje por core: el modelo estático no representa
carga y el contador de TIMER4 del bloque entero no separa core 0 de core 1 sin una medida nueva en el ISR de audio,
que es exactamente lo que §5 prohíbe (llamadas o dibujo caro en el camino de audio). Un indicador que no represente
carga real no se dibuja.

## 5. Resultado del build de destino y de los tests

Se completa en el mismo commit con la salida de `target build` (AC791N estática) y `host tests`. Lo que no esté
medido queda escrito como pendiente, nunca estimado.

## 6. Pruebas de escenario: qué se puede medir aquí y qué no

| Escenario | Clase que lo responde | Estado |
|---|---|---|
| Idle / una pista / cinco pistas / doce voces (coste del código) | AC791N estático | `tools/cpu_scenarios.py`, §1 |
| Coste por preset (instrucciones/muestra) | HOST dinámico | `tools/budget.py`, `tests/cpu_baseline.txt` (+25 % es fallo) |
| Motor por motor, DRUM, FX, mezcla de 4 pistas | HOST dinámico | `tests/regress`, renders dorados |
| Peor bloque, P99, bloques tardíos, underruns, latencia de controles | **unidad** | **bloqueado**: no hay FM-1 en esta sesión. La medida existe en el firmware (`felucca_dbg.max_us`, `late`, `shed_count`, `cpu_q8`) y el soak la lee |

## 7. Pendientes que pasan a la fase siguiente

1. **Unidad**: peor bloque, P99, bloques tardíos y underruns con 12 voces, cinco motores, DRUM, FX, MIDI, secuenciador
   y UI a la vez. Sin eso no hay afirmación de margen real.
2. **Latencia del mailbox**: medir `cpu2_wait_max_us` y `cpu2_job_us` en la unidad antes de tocar el reparto.
3. **Un contador de ciclos por core** de coste mínimo (TIMER4 en el borde del bloque de core 0 y ya está el de core 1)
   si se quiere un porcentaje por core: hay que medirlo primero y ver que no entra en el camino de audio.
4. **`fm6_render`**: confirmar en el `target build` que el crecimiento cabe en `engines` sin declarar de más y que los
   renders dorados son idénticos.
