# Fase 5/12 — DSP, mezcla, DRUM, FX y underruns

Fecha: 2026-12-29. Versión que entrega: **ninguna; el firmware queda en v3.6.14** (todo cambio de firmware
probado en la fase fue rechazado por un gate medido; lo que entrega la fase son medidas, la puerta de los 25 WAV y este
documento).

Clases de medición (AGENTS §4):

| Clase | Qué es |
|---|---|
| **AC791N estático** | instrucciones del desensamblado del build de destino (`build/felucca.dis`), con la regla del presupuesto (bucles, ×4 por nivel, divide ×9) y la frecuencia de cada ruta (bloque = 44 100/32 = 1 378 Hz; tick = 10 kHz). Lo da `tools/cpu_profile.py` (fase 4/12) y `tests/target_budget.py`. |
| **HOST dinámico** | `tools/budget.py` (instrucciones por muestra, x86-64, 69 presets) y los tests de host (`drumx_test`, `audio_test`). |
| **WAV de host** | los 25 WAV que `drumx_test` escribe, comparados por SHA-256: igualdad de muestras en este host, no en la unidad. |
| **unidad** | **no hay**. Nada de este documento es una medida del FM-1. |

## 1. Dónde está el coste, medido

Perfil AC791N estático × frecuencia (`tools/cpu_profile.py`, ELF de v3.6.14, el mismo código que v3.6.15 salvo §2):

| Ruta | instrucciones | en bucles | divides | coste | llamadas/s | reparto del modelo |
|---|---|---|---|---|---|---|
| `pfx_block` | 412 | 318 | 6 | 20 181 | 1 378 | 37.7 % |
| `events_block` | 1 797 | 1 427 | 12 | 7 946 | 1 378 | 14.8 % |
| `fx_run` | 1 146 | 674 | 2 | 861 | 1 378 | 1.6 % |
| `dx_run` | 1 080 | 396 | 2 | 428 | 1 378 | 0.8 % |
| `dx_run_sn` | 777 | 322 | 2 | 371 | 1 378 | 0.7 % |
| `fm6_render` | 638 | 310 | 0 | 310 | 8 268 (techo 6 partes) | 3.5 % |
| `drum_mix` | 162 | 90 | 0 | 123 | 1 378 | 0.8 % |
| `mix_block` | 269 | 113 | 0 | 113 | 1 378 | 0.2 % |

Leído como lo que es: el modelo pondera el anidamiento ×4, así que `pfx_block` con 412 instrucciones propias no
ocupa el 37.7 % del reloj. Lo que **sí** escala con las pistas y los golpes es el coste por muestra, y ese lo mide
`tools/budget.py`: **min 286, media 1 056, máx 1 574 instrucciones por muestra** (host x86, 69 presets). A 44 100
muestras/s son ~46 M instrucciones/s en el mejor caso, y es el número que crece con DRUM sonando.

`dx_run` y `dx_run_sn` llevan **2 divides cada uno** (ya no 12: la fase 5/10 de DRUM tabuló los `dv_kb` constantes
en `DV_K1500 … DV_K10000`). Las que quedan son de bloque, no de muestra.

## 2. El candidato: MORPH en sus extremos no divide (escrito, medido en el destino, **rechazado por el gate de coste**)

`dx_run_sn` (SNARE / CLAP) recorre **todos los parámetros del kit** cada bloque, por cada carril que suena, y divide
por 127 en cada uno (`q[i] = L->a[i] + ((L->b[i] - L->a[i]) * morph) / 127`). En `pi32v2` no hay unidad de división:
cada una es una llamada a rutina. En MORPH 0 y MORPH 127 el resultado es exacto **sin dividir** (`0 * x / 127` es 0;
`(b - a) * 127 / 127` es `b - a`, producto múltiplo exacto, nada que redondear), así que los dos extremos pueden tomar
un camino sin división y el centro conserva la suya.

**No se movió ni un byte de sonido**: los 25 WAV de `drumx_test` (cada carril en MORPH 0, 64 y 127, más el barrido)
dieron el **mismo SHA-256 antes y después, 25 de 25**, con `drumx_test` y `audio_test` verdes en host. Y el coste de
código también cabía: medido en el build de destino (run `8db834e5`), `voice + mod` **17 566** con **+104 B** y 98 B
libres de su tope, **XIP total igual en 581 072 B**.

Aun así **se revirtió**, porque el gate de coste del propio proyecto lo mide como una pérdida:

```
target: DRUM_PATH  (hit, out, IMAGE / SEND, bus): cost 1104 (budget 1001) OVER BUDGET (+10 %, limit +10 %)
```

`tests/target_budget.txt` modela la ruta del golpe sobre el desensamblado `pi32v2` (instrucciones en bucles, divides
×9). La selección (`flat ? (morph ? d : 0) : (d * morph) / 127`) pone una comparación y una rama por parámetro
**dentro del bucle** que recorre el kit, y eso cuesta más en el modelo que las divisiones que ahorra en los dos
extremos del mando. El límite del gate es +10 % y esta forma lo toca exactamente: no es un cambio que se pueda
firmar. Tres formas medidas, tres rechazos:

| Forma | Medida | Veredicto |
|---|---|---|
| Tres bucles en `dx_run_sn` y `dx_run` | `voice + mod` 17 674 con tope 17 664 | 10 B sobre el tope del módulo |
| Dos bucles en `dx_run_sn` | `voice + mod` +176 B | cabe, pero se come 176 B de un módulo con 90 libres |
| Un bucle con selección | `voice + mod` +104 B, XIP 581 072 igual | **DRUM_PATH 1 104 con presupuesto 1 001**: +10 %, sobre el límite |

**El firmware queda en v3.6.14 y esta fase no publica release**: no hay cambio de firmware que haya pasado sus
gates, y un release con una regresión medida es peor que ningún release (AGENTS §4 y §8).

Lo que haría falta para que vuelva: un camino sin rama por parámetro (una tabla, o el valor resuelto al cargar el
kit y no por bloque) y el presupuesto del `DRUM_PATH` como testigo. Eso es trabajo de la fase siguiente, no una
línea.

## 2b. Lo que sí queda de esta fase: la puerta de los 25 WAV

`tests/drum_wav_test.py` compara los 25 WAV del motor DRUM contra `tests/data/drumx_wav.sha256`, la lista tomada del
build de v3.6.14, y corre en la suite justo después de `drumx_test`. Antes de esta fase esa comprobación era manual:
el intento de §3 cambió **6 de 25** WAV con valores idénticos y hubo que revertirlo sin explicación. Ahora cualquier
cambio que mueva un byte de audio del DRUM falla, nombra el archivo y dice los dos hashes.

## 2b. Lo que sí queda de esta fase: la puerta de los 25 WAV

`tests/drum_wav_test.py` compara los 25 WAV del motor DRUM contra `tests/data/drumx_wav.sha256`, la lista tomada del
build de v3.6.14, y corre en la suite justo después de `drumx_test`. Antes de esta fase esa comprobación era manual:
el intento de §3 cambió **6 de 25** WAV con valores idénticos y hubo que revertirlo sin explicación. Ahora cualquier
cambio que mueva un byte de audio del DRUM falla, nombra el archivo y dice los dos hashes.

## 3. Por qué el intento anterior cambió 6 WAV, y qué queda de eso

Está documentado en `docs/RESOURCE_MARGIN_OPTIMIZATION.md §4`: se reescribió el select de `kb`/`kn` dentro del
argumento de `dv_kb`, con **los mismos valores enteros**, y 6 de los 25 WAV cambiaron (kick MORPH 0, snare 0/64/127,
clap 0 y el barrido). El árbol se revirtió a v3.6.12 y el caso quedó como pista: no es DSP, es lo que el compilador
hace con `snap` y `v->age` en esa expresión.

**Esta fase no lo repite.** Lo que sí hace es cerrar la puerta: con `tests/drum_wav_test.py` en la suite, cualquier
cambio que mueva un byte de audio del motor DRUM falla y nombra el archivo. Recuperar los 152 B de aquel intento
sigue pendiente y ahora tiene red.

## 4. Lo que se miró y **no** se tocó

- **Los `clamp()` de los filtros por muestra** (`dx_run_sn`: cuatro estados de `tsvf`, más dos del filtro superior).
  Son lo que impide que un filtro inestable sature el bus. Quitarlos cambia el comportamiento exactamente en el caso
  para el que están; no entra sin una prueba de estabilidad que este host no puede dar. Pendiente con su medida.
- **`dv_kb()` con argumento variable** (SNARE/CLAP y el release del DUCK en `fx.c`): el argumento viene de la canción
  y del patch; tabularlo son 128 entradas en XIP y `graph (the pages)` está en su tope, 0 B libres desde v3.6.14.
- **Bajar la tasa de `dx_run`** (hoy media tasa, 22 kHz desde 0.6.17): es identidad sonora.
- **Pasar `dx_run` a `.ram_text` o forzar inline/noinline**: mover código a RAM sin medirlo está prohibido por la
  fase, y una función nueva en `.ram_text` mueve el blob de arranque empaquetado.
- **`-Os`**: no se toca; el baseline de `pi32v2` dice que genera divisiones.
- **Mezclas que recorren el bloque varias veces**: `mix_block` limpia 7 buffers y luego los suma por etapas (buses
  de un bloque atrás, partes, vueltas, master). Fusionarlas cambia el orden de las sumas y con enteros eso cambia el
  redondeo: no entra sin igualdad de bytes, y no la hay.

## 5. Escenarios: lo medido y lo que no se puede medir acá

| Escenario | Estado |
|---|---|
| Cinco partes, doce voces | `tools/budget.py` (host): media 1 056 instrucciones/muestra sobre 69 presets; AC791N estático: `mix_block` 113 ponderadas/bloque, `events_block` 7 946 |
| DRUM con ocho carriles | `dx_run` 428 y `dx_run_sn` 371 ponderadas/bloque por golpe; `drum_mix` 123; `tests/drum_bench` mide por bloque en host |
| FX completos | `fx_run` 861 ponderadas/bloque; `pfx_block` 20 181 por el peso del anidamiento (ver §1) |
| MIDI, secuenciador | dentro de `events_block`; el USB/UART corre a 2 kHz desde el tick, no por bloque |
| Acordes densos, automatización, cambios de preset | no hay escenario dedicado: `trk_preset_changed` 59 ponderadas por cambio |
| Underruns, bloques tardíos, P99 | **no se puede medir acá**: hace falta la unidad (el emulador tiene su propio reloj). Queda nombrado, no simulada |

## 6. Pendientes que pasan a la fase 6

1. Recuperar los 152 B de `dx_run_sn` con la puerta nueva delante, explicando primero el porqué de los 6 WAV.
2. El candidato de §2 (MORPH sin división en los extremos) espera margen de XIP en `voice + mod`: hoy son 26 B y pide
   176.
3. Los `clamp()` de los filtros: prueba de estabilidad, después decisión.
4. Underruns y P99 en la unidad: sin equipo no hay forma de declararlos.
5. `graph (the pages)` en su tope (0 B): cualquier cosa que agregue un símbolo ahí sigue bloqueada.
