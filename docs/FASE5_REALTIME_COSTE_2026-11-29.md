# FASE 5/10 — tiempo real, TIMER5 y el coste de las rutas (2026-11-29)

Quinta de las diez fases. Esta no repite lo de `fx_buses`, `mix_part`, `track_render`, `clamp_sym`, el reparto
multicore ni las optimizaciones anteriores de DRUM-X: mide el estado del HEAD actual, pone la instrumentación que
faltaba en la suite y en CI, y actúa sólo donde la medición demuestra un ahorro **en el destino**. Los candidatos
que no lo demuestran quedan aquí con su cifra, no en el código.

## 1. Qué clase de número es cada uno

Los cuatro tipos de medición que pide la fase, y cuáles existen hoy:

| Clase | Herramienta | Estado | Se usa para juzgar |
|---|---|---|---|
| Host x86 | `tools/bench_report.py` (ejecuta `tests/isr_bench.c` y hermanos) | disponible | sólo A/B en la misma máquina |
| AC791N estático | `tests/target_budget.py`, `tools/cost_report.py` | disponible, es la autoridad | sí: es lo que gatea |
| WASM | `emcc` | **ausente en este entorno**, `build/emu/` no existe | no |
| Unidad física | — | no hay FM-1 aquí: **ninguna cifra de este documento es de unidad** | no |

No se ha usado ni un milisegundo del host como si fuera un ciclo del AC791N. El `isr_bench` sigue dando `0.0 ns
CPU` por tick en la escena de inactividad: es la resolución del reloj del host (tick de ~40 ns de pared), no un
coste nulo.

## 2. Instrumentación que faltaba, añadida y automatizada

- **`tools/cost_report.py`** (nuevo). `target_budget.py` dice *si* una ruta se encareció; esto dice *qué bucle*.
  Para cada función del desensamblado pi32v2 encuentra las cabeceras de bucle (incluidas las que emite `clang`
  al bajar un `switch`), y atribuye **cada instrucción una sola vez**, al bucle más interno que la contiene, con
  el modelo de `target_budget.py` (`NEST ** (d - 1)`, divide ×9, tope de profundidad 4). La suma por bucle es por
  tanto igual al coste de la ruta: comprobado, `fm1_timer5_irq` 17 342, `events_block` 33 903, `dx_run` 427,
  `mix_block` 116 — las cuatro cifras que imprime `target_budget.py`.
- **`tools/bench_report.py`** (nuevo). La suite compilaba `isr_bench`, `fx_bench`, `eng_bench`, `frame_bench` y
  `alloc_bench` y no los ejecutaba nunca, así que ninguna cifra de host llegaba a CI. Los construye, los ejecuta y
  los imprime encabezados por su clase, avisando en cada salida de que son nanosegundos de una máquina y no ciclos.
- **`tests/dx_div127.c`** (nuevo). Prueba exhaustiva del apartado 4.2: 2 097 152 casos, no una muestra.
- **CI**: paso informativo en `.github/workflows/target.yml` (`continue-on-error`) tras el build, y ejecución
  del informe de bucles en `tests/run_tests.sh` junto al presupuesto de destino. Ninguno de los dos gatea: lo que
  gatea sigue siendo `tests/target_budget.txt`, ahora con la tabla por bucle al lado para leerlo.

## 3. Medición del HEAD (estático, AC791N)

Coste por ruta y el bucle que más pesa en cada una (`tools/cost_report.py`):

| Ruta | Coste | Presupuesto | Bucles | Peor bucle (cuota) |
|---|---:|---:|---:|---|
| `events_block` (secuenciador) | 33 903 | 33 321 | 46 | 15.9 % — 347 insns, prof. 3, **5 divides** |
| `fm1_timer5_irq` (tick 10 kHz) | 17 342 | 17 664 (**98 %**) | 18 | 28.0 % — 76 insns, prof. 4 |
| `slicer_bus` | 806 | 806 | 2 | 91.8 % |
| `uac_tap48` | 465 | 504 | 4 | 31.0 % |
| `dx_run` | **419** | 426 | 16 | 12.6 % |
| `fm6_render` | 305 | 305 | 9 | 33.8 % |
| `dx_run_sn` | **262** | 276 | 3 | 95.4 % |
| `wheel_render` | 252 | 257 | 8 | 28.6 % |
| `formant_render` | 247 | 238 (+4 %) | 2 | 74.1 % |
| `noise_render` | 237 | 218 (+9 %, al techo) | 1 | 100 % — 243 insns, 24 ramas |
| `phase_render` | 100 | 94 (+6 %) | 1 | 100 % |
| `mix_block` | 116 | 115 (+1 %) | 9 | 20.7 % |
| `fm1_alnk0_irq` (ISR de audio) | 100 | 94 (+6 %) | 3 | 48.0 % — 61 insns, prof. 1 |
| `mc_split` | 106 | 97 | 5 | 34.0 % |

Lecturas que importan:

- **TIMER5 al 98 % de su presupuesto** es la ruta más apretada del mapa, y su 28 % está en un bucle de 76
  instrucciones a profundidad 4 más otro 27 % en un tramo de 481 instrucciones a profundidad 2: es la bajada del
  `switch` del tick, no trabajo por muestra. No se toca: bajar la frecuencia del escaneo para "mejorar" está
  fuera de lo permitido.
- **El tick, por etapas (host, `isr_bench`, 200 000 ticks):** la única etapa medible es `fm1__sr_bits` ×16 bits
  (~50 ns de pared por llamada), el registro de desplazamiento de los LEDs; `fm1__sr_latch`, `fm1__led_lines`,
  `fm1__rows`, `fm1__keys` (una columna) y `fm1__frame` (11 ticks) quedan por debajo de la resolución del reloj.
  Es un lazo de E/S con su propia temporización: no se acorta.
- **`noise_render`**: 243 instrucciones en el bucle con 24 ramas, todas con condición **invariante por bloque**
  (`colr`, `colr <= 64<<8`, `banda`, `mode == META || RING`, `crsh`, `hpa`). Las cuentas que no cambian ya están
  fuera del bucle (no aparece ni el `* 258`, ni el `clamp` de `co2`, ni `bpg * 3`), así que lo que queda es
  trabajo por muestra real más una rama predecible por condición.
- **`fm1_alnk0_irq`**: los `clamp` que quedan en `dx_run`/`dx_run_sn` están **fuera de todo bucle** (profundidad
  0); los de dentro del bucle por muestra ya los inlinea el compilador. El bucle caliente del ISR de audio es el
  `for (b...)` que llama a `audio_block`, 61 instrucciones, sin nada redundante.

## 4. Candidatos

### 4.1 Aceptado — el cálculo por pista repetido en `seq_step` (`firmware/src/seq.c`)

`seq_step` pedía `step_samples(t, period, t->seq_idx)` **seis veces en el fuente, ocho puntos de llamada en el
ensamblador**, siempre con los mismos argumentos, y `step_samples` no es `inline`: 19 instrucciones más la
llamada y las recargas, por evento de paso. Ni `period` ni `t->seq_idx` cambian dentro de la función (los únicos
escritores de `seq_idx` son el avance de paso y los saltos, fuera de ella), y `swing_step_len` sólo lee
parámetros. Se calcula una vez en `sl`.

Medición: puntos de llamada a `step_samples` en `seq_step` **8 → 3** (el compilador vuelve a llamarla donde le
sale más barato que recargar), ~5 llamadas fuera de línea menos por paso. `seq_step` pasa de 1 572 a 1 576
instrucciones (no es una ruta del presupuesto, sus divisiones son por constantes). Coste de destino sin cambios;
la imagen **+32 B** de XIP. Renders: 316 idénticos.

### 4.2 Aceptado — la mezcla MORPH de DRUM-X sin división (`firmware/src/drumx_voice.c`)

El bucle de morph pedía, por cada parámetro del parche una vez por bloque y voz:

```c
q[i] = L->a[i] + ((L->b[i] - L->a[i]) * morph) / 127;
```

En el listado del AC791N eso es **una división hardware dentro del bucle** (`r7 = r7 / r6` con 127 cargado en un
registro), y lo mismo en `dx_run` y en `dx_run_sn`: 16 divisiones por bloque y voz. El dividendo está acotado,
`|x| <= 127*127 = 16129`, así que cabe un multiplicador mágico **en 32 bits**: `ceil(2^23 / 127) = 66053`,
`(u * 66053) >> 23`, exacto para `|x| <= 65000` (el producto también cabe en 32 bits hasta 65000, sin multiplicar
en 64 bits ni llamar a la librería). El signo se quita antes porque la división de C **trunca hacia cero** y un
desplazamiento aritmético de un negativo **redondea hacia abajo**: difieren en uno justo donde la mezcla negativa
no es exacta, y el render tiene que seguir siendo idéntico bit a bit.

Medición (`target_budget.py` + `cost_report.py`, mismo build):

| | antes | después |
|---|---:|---:|
| `dx_run` | 427, 1 divide en bucle | **419, 0 divides** |
| `dx_run_sn` | 275, 1 divide en bucle | **262, 0 divides** |
| `DRUM_PATH` | 1 016 | **995** (−14 % del presupuesto) |
| `.text` de las dos | 1 850 insns | 1 862 insns (+12) |

Se cambian dos divisiones por bucle por una docena de instrucciones rectas: en el destino eso son 16 divisiones
de hardware menos por bloque y voz de batería. `tests/dx_div127.c` comprueba los **2 097 152** casos
(`a`, `b`, `m` en 0..127, que es todo el dominio del parche) y el dividendo de −16 129 a 16 129 con los dos
signos: 0 diferencias. Renders: 316 idénticos.

### 4.3 Rechazado — las rampas con recíproco en el punto de llamada

Las cuatro divisiones por bloque de las rampas (`dinc`, `deb`, `den`, `des`) están en el **prólogo** de `dx_run`,
fuera de todo bucle: `cost_report.py` las sitúa a profundidad 0, así que el presupuesto de destino no puede
mejorar por ahí por construcción. Del lado del host no hay con qué demostrar la mejora: `valgrind`/callgrind no
está en este entorno y no se puede instalar (sin root), y el reloj de CPU del banco da 0.0 ns para la ruta.
Sin prueba de mejora en ninguna de las dos clases, no entra.

### 4.4 Rechazado — sacar el `switch(mode)` del bucle de `noise_render`

Sería una mejora de host clara (una rama menos por muestra, seis bucles especializados), y es exactamente lo que
la fase prohíbe: el modelo de coste cuenta las instrucciones de **todos** los bucles de la función, así que seis
copias del cuerpo de 237 instrucciones pasarían el coste de 237 a ~1 200 (**+400 %**) y romperían el presupuesto
del destino aunque el host fuera más rápido.

### 4.5 Rechazado — saltarse el bus del slicer cuando está apagado

`slicer_bus` ya tiene su guarda (`if (act)`, coste 806, 91.8 % en su bucle) y su reloj tiene que seguir corriendo
aunque el efecto esté apagado: saltarlo sería congelar la cola, que la fase prohíbe. La guarda que se podía poner
ya está.

### 4.6 Aparcado — los 5 divides del bucle de paso de `events_block`

15.9 % del coste del secuenciador está en un bucle de 347 instrucciones a profundidad 3 con cinco divisiones
(`/ div`, `/ 16u` con divisor variable, `/ 128u`). Todos los divisores son de ejecución y dependen del paso
(`step_parts`, `step_samples`), así que no hay un cociente que sacar del bucle: habría que sustituir cada
división por su multiplicador mágico calculado **por paso**, lo que no ahorra nada frente a la división. Queda
medido y sin tocar; un cambio ahí mueve la temporización del secuenciador y no hay presupuesto que lo pida
(`+2 %` del baseline, límite `+10 %`).

## 5. Estado del mapa y puertas

- Imagen: **575 616 B** de 583 612 (**7 996 B** libres en la ranura), +80 B respecto al inicio de la fase (32 de
  `seq.c`, 48 de `drumx_voice.c`).
- `.data+.bss` **86 092 / 98 304** (12 212 libres), POOL 303 836 / 327 680, LOWBUF 28 408 / 32 768, NOINIT
  15 620 / 15 696 (76 libres, suelo 64): sin cambios, la fase no toca RAM.
- `tests/target_budget.py` **rc 0**: ninguna ruta empeora, DRUM_PATH y `dx_run_sn` mejoran.
- `tests/regress`: **316 renders, 0 cambiados**, 0 fallos de salud, 0 de voz/ruteo. El único rojo sigue siendo el
  baseline de CPU del host (la máquina de este entorno va ~170-200 % más lenta), ya documentado y no tocado.
- `tests/dx_div127.c`: 0 diferencias en 2 097 152 + 32 259 casos.
- `tests/manifest_test.py` rc 0; `tools/make_release.py --check` ok (v2.27.0).

## 6. Lo que esta fase NO ha podido entregar

`emcc` no está instalado y `build/emu/` no existe en este entorno, así que el ciclo sincronizado de entrega
(WASM, emulador, Web Studio empaquetado, instalador, sitio, Firmware Hub) no se puede completar aquí:
`tools/make_release.py --sync` se niega a inventar un artefacto que no puede construir, y así debe seguir. El
`.fwsc` de este build (610 946 B, identidad `FM-1_965`) y el manifiesto v2.27.0 sí están regenerados y
verificados. **No se publica nada**: sin WASM no hay ciclo completo, y publicar a medias es peor que no publicar.
