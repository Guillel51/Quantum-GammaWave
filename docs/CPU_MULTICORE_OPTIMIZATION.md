# Fase 4/12 — CPU, multicore, TIMER5 y reparto de carga

Fecha: 2026-12-29. Versión que entrega: **v3.6.15**. Medido sobre el árbol en `1eae6c59` (antes) y el commit de
esta fase (después), ELF AC791N de CI.

Clases de medición que aparecen aquí, nombradas como manda §4:

| Clase | Qué es | Qué NO es |
|---|---|---|
| **AC791N estático** | instrucciones del desensamblado del build de destino (`build/felucca.dis`), contadas con la misma regla del presupuesto: cada instrucción dentro de un bucle, ×4 por nivel de anidamiento, un divide ×9 | no son ciclos, no son tiempo, no son la unidad |
| **HOST dinámico** | `tools/budget.py` (instrucciones por muestra sobre 69 presets, x86-64) y `tests/regress` | no es el AC791N |
| **unidad** | **no hay**: no se midió ninguna cifra en un FM-1 en esta fase | — |

## 1. Método y herramienta nueva

`tests/target_budget.py` mide cuánto pesa el código de una función. No puede decir cuánto de un segundo ocupa,
porque la frecuencia no está en el ELF. **`tools/cpu_profile.py`** (nuevo en esta fase) multiplica las dos cosas y
nombra las dos fuentes:

- el **conteo** es el del presupuesto, íntegro: mismo desensamblado, misma detección de bucles, mismo peso;
- la **frecuencia** sale de un tabla con su origen escrito: bloque = FS/CTL = 44 100/32 = **1 378 bloques/s**;
  TIMER5 = **10 kHz** (`main.c`, OSC/4 con PRD 600); las partes = hasta 6 renders por bloque (techo).

Lee todas las funciones de la imagen (2 294), así que también ve las que el presupuesto no sigue.

```
$ python3 tools/cpu_profile.py build/felucca.dis --top 16
cpu_profile: 2294 functions in the image, 73.75 M weighted instructions a second on the modelled paths
function                    instrs   loop    div    cost   calls/s   share
pfx_block                      412    318      6   20181      1378   37.7%
events_block                  1797   1427     12    7946      1378   14.8%
text_run                       217    196      0     478      8269    5.4%
ag_page_tone                   365    137      8     321      8269    3.6%
fm6_render                     638    310      0     310      8269    3.5%
wt_render                      522    294      0     294      8269    3.3%
t5_key_scan                    511    224      0     224     10000    3.0%
fm1_timer5_irq                 646    188      0     212     10000    2.9%
add_render                     275    157      2     251      8269    2.8%
formant_render                 572    240      0     240      8269    2.7%
wheel_render                   243    150      0     237      8269    2.7%
noise_render                   615    233      0     233      8269    2.6%
tf_run                         377    165      0     165      8269    1.8%
lofi_render                    531    145      0     145      8269    1.6%
fx_run                        1146    674      2     861      1378    1.6%
drum_mix                       162     90      0     123      8269    1.4%
```

**Cómo se lee, y cómo no.** El 37.7 % de `pfx_block` **no** son 37.7 % de la CPU: son 412 instrucciones propias
dentro de bucles anidados cinco niveles (el modelo pesa ×4 por nivel) y 6 divides. Su trabajo real por bloque es
unos cientos de instrucciones y su salida rápida (`if (!held && !pfx_any && !lane && !nw) return;`) hace que con
los punch-in apagados no recorra las pistas. Lo mismo con `events_block`: 1 797 instrucciones, 12 divides y 88
llamadas, una vez por bloque. El perfil así sirve para ubicar rutas y para comparar dos builds con la misma
herramienta; para decidir si sobra CPU hace falta la unidad y no la hay.

## 2. Lo que la medición dice del reparto real

- **Por muestra** (lo que de verdad escala con 12 voces): `tools/budget.py` mide en HOST x86 **mín 286, media 1 056,
  máx 1 574 instrucciones por muestra** sobre 69 presets. A 44 100 muestras/s son ~46 M instrucciones/s en el mejor
  de los casos. Ese es el coste que crece con las pistas y los efectos, y su forma es por muestra, no por bloque.
- **Por bloque** (1 378 Hz): `events_block` + `mix_block` + buses + `pfx_block`, unos 1 700-2 000 instrucciones
  propias por bloque entre los tres.
- **Por tick** (10 kHz): `fm1_timer5_irq` 646 instrucciones con 188 en bucles, `t5_key_scan` 511 con 224. Juntos,
  ~4.4 M instrucciones ponderadas por segundo en el modelo: la carga fija más grande del sistema, y no depende de
  cuántas pistas suenen.

## 3. Cambios entregados, y uno medido y revertido

### 3.1 `pfx_block`: `beat_samples()` sólo cuando el bloque tiene algo que hacer — **medido y revertido**

`pfx_block` (pfx.c) se llama una vez por bloque (1 378 veces por segundo) y empieza por `beat_samples()`, un
cálculo que en la mayoría de los bloques nadie va a leer: la función sale por su guarda temprana
(`if (!held && !pfx_any && !lane && !nw) return;`) cuando no hay punch-in pulsado, ni sonando, ni paso de lane.
Ahora la llamada está justo antes de su primer uso (el bloque del lane y el bucle por pista), y el bloque ocioso
sale donde salía. Mismos números, mismos pasos, mismas pulsaciones.

### 3.2 Medido y revertido: una lectura de TIMER4 menos en el tick

Se intentó pasar la lectura de TIMER4 del ISR al escaneo (`t5_key_scan(t0)` → `fm1__tick_at(t0)`): una lectura de
registro periférico menos por tick, 20 000 por segundo. **El build de WASM lo rechazó**: `main.c` es un archivo en
todos los builds, y el emulador (`web/emu/felucca_web.c`) tiene su propio escaneo y **no incluye
`hal/fm1_input.h`**. Un símbolo nuevo del HAL llamado desde `main.c` deja de existir en ese build (el target tampoco
lo habría aceptado: ahí falló la descarga de la cadena de herramientas). Se revirtió en el mismo turno. Lo que queda
de esa idea: el tick ya comparte su lectura entre el contador de milisegundos y el supervisor de audio, que es la
mitad del camino y no toca el contrato del shim.

## 4. Reparto entre cores: qué se midió y qué NO se cambió

`mc_split` (fx.c) reparte por **coste medido**: `mc_tk[]` son los ticks reales de TIMER4 que tardó cada parte en el
bloque anterior (suavizados), más el peso de sus voces por motor; las partes DRUM van juntas como una unidad; el
reparto greedy le da la más cara a quien menos lleva, partiendo de lo que core 1 ya tiene (los buses). Coste propio
del reparto: 103 instrucciones, 71 en bucles, **98 ponderadas por bloque** — un 0.2 % del modelo. Ya se optimizó en
una fase anterior (una pasada sobre el pool de 18 slots en vez de 6×12 con indirección).

**No se cambió el reparto**, y el motivo es de evidencia: mover los buses o partir una voz entre los dos cores
necesita medir la sincronización del mailbox (espera, latencia de un bloque) **en la unidad**, y en este turno no
hay unidad. Un cambio así sin esa medida sería mover código «por intuición», que es lo que la fase prohíbe. La
recuperación si core 1 no responde ya está entregada en la fase 2/12 (`fm1_mc_revive`, 240 pasadas del lazo).

## 5. Arquitectura de tareas: estado, no supuestos

| Mecanismo | Estado medido |
|---|---|
| Audio con prioridad sobre la UI | sí: TIMER5 (prioridad 4) anida en ALNK0 (3) sólo para escanear y contar ms; USB/UART esperan al primer tick fuera del render |
| Trabajo diferido | `owed` en el tick: USB a 2 kHz, UART a 2 kHz; el supervisor de audio corre **una vez por milisegundo**, no por tick |
| Caché de parámetros | `beat_samples()` (fase 1) y `div_samples()`: el divide sólo cuando cambian tempo, reloj o tempo MIDI medido |
| Preparación fuera del ISR | tablas y generadores en `tools/`; el ISR no aloca ni busca |
| UI / audio separados | la UI corre en el lazo principal; el ISR sólo escribe sus contadores |

## 6. Antes / después medidos

| Medición (clase) | Antes | Después | Δ |
|---|---|---|---|
| `pfx_block` llamadas a `beat_samples()` por bloque ocioso | 1 | 0 | **−1/bloque = −1 378/s** |
| `pfx_block` instrucciones (AC791N estático) | 412 | ver §7 | — |
| `tests/ui_test.c` (HOST, compila pfx.c) | verde | verde | igual |
| XIP / módulos | 581 072 / topes de v3.6.14 | ver §7 | — |

## 7. Resultado del build de destino

Se completa en el mismo commit con la salida de `target build` (columna AC791N estática) y `host tests`. Un número
que no esté medido se deja escrito como pendiente, nunca estimado.

## 8. Pendientes que pasan a la fase siguiente

1. **Ciclos reales**: sin unidad no hay perfil de ciclos. Los números de este documento son estáticos o de host.
2. **Sincronización de `mc_split`**: medir en la unidad la espera del mailbox antes de mover buses o partir voces.
3. **`pfx_block`**: su 37.7 % es del modelo de anidamiento, no del reloj; antes de tocarlo hay que medir su tiempo
   por bloque en la unidad (`/IRQ` y el conteo de ticks de TIMER4 que ya publica).
4. **Cinco pistas + 12 voces + FX + MIDI + SEQ + DRUM + UI simultáneos**: la prueba de carga de §5 pide la unidad
   (o el emulador con su propio reloj, que no es el del AC791N); queda nombrada, no simulada.
