# FASE 1 — rendimiento y recursos (2026-12-23)

**Base:** `main` = `393a2400` (v3.5.54 en la línea de versión, paquete de v3.5.53 aún sin etiquetar).
**Rama del trabajo:** `measure/fase1-div`.
**Clases de evidencia:** `[HOST]` x86-64 (no disponible en este host para regress: pide `sys/resource.h`),
`[TARGET]` ELF y desensamblado del run `target build` **51451451020** (`measure/fase1-div`), **success**.
No hay FM-1 física ni WASM medidos en esta fase: no se flasheó ni se declaró ninguna medición en la unidad.

## 1. Lo primero: no había un perfil por motor

`tests/target_budget.py` mide el bloque completo (`BLOCK_PATH`), el camino de batería (`DRUM_PATH`) y el
de FM6 (`FM6_PATH`), pero **no** decía qué cuesta cada uno de los diez motores. Sin esa línea, cualquier
"optimización de motores" se aprueba a ciegas.

**Nuevo instrumento:** `tests/engine_cpu.py`. Lee `build/felucca.dis`, arranca en el `render` que declara
`firmware/src/engines.c`, sigue las llamadas por dirección hasta cuatro niveles y suma el coste con **el
modelo de `tests/target_budget.py` importado como módulo** (una instrucción dentro de un bucle pesa 4 por
nivel, un divide pesa 1 + 8). No hay una segunda copia del modelo que pueda separarse del original.

Cifras `[TARGET]`, estáticas, de la imagen v3.5.54 (idénticas antes y después de los cortes de esta fase:
ningún motor cambió):

| motor | entrada | funciones | instrucciones en bucles | divides | coste |
|---|---|---:|---:|---:|---:|
| DRUM | `drum_render` | 18 | 841 | 2 | **881** |
| ANALOG | `analog_dispatch` | 29 | 492 | 0 | **492** |
| FM6 | `fm6_render` | 14 | 372 | 0 | **372** |
| LOFI | `lofi_render` | 20 | 329 | 1 | **337** |
| WAVETABLE | `wt_render` | 14 | 285 | 0 | **285** |
| VOICE | `formant_render` | 9 | 259 | 0 | **259** |
| ADDITIVE | `add_render` | 11 | 157 | 2 | **251** |
| WHEEL | `wheel_render` | 6 | 150 | 0 | **237** |
| NOISE | `noise_render` | 11 | 233 | 0 | **233** |
| PHASE | `phase_render` | 15 | 152 | 0 | **152** |

Lectura: la batería es el motor más caro y el único camino con presupuesto pegado al tope (`DRUM_PATH`
1 000/1 001). Los motores de voz pura (PHASE, NOISE, WHEEL) están por debajo de 250. **Ninguno de los
diez tiene un divide dentro de un bucle**: los bucles de audio ya estaban limpios.

## 2. Lo que sí se encontró: divides donde cabe un desplazamiento

El desensamblado dice que este compilador **no convierte `x / 2u` en un desplazamiento**: emite
`r0 = r0 / r1` y eso es una llamada a una rutina de división. Un detector sobre la imagen encontró **82
sitios** en toda la imagen con el divisor cargado con una potencia de dos.

Se cambiaron a mano, uno por uno, sólo los que son **exactamente el mismo número** porque el operando es
sin signo o no puede ser negativo:

| archivo | qué | por qué es exacto | veces |
|---|---|---|---|
| `ui_being.c` | `(x * 118) / 236` → `x >> 1` (banda, polvo, nebulosas) | 118/236 es un medio; x ≥ 5 | una por columna y por cuadro (115) |
| `seq.c` | `(n + 1u) / 2u`, `len / 2u`, `k / 2u` (medio paso, arp, reverso) | `uint32_t` | 6 sitios |
| `gfx.c` | `a * 100u / 16u` → `>> 4` (cobertura de la esquina redondeada) | producto sin signo | 1 |
| `ui_graph.c` | `(i % 16u) / 4u` → `>> 2`; `cpu_q8 * 100u / 256u` → `>> 8` | sin signo | 3 |
| `ui_draw.c` | `prog * 15u / 256u`, `* 9u`, `* 196u`, `cpu_q8 * 100u / 256u` | sin signo | 4 |
| `ui_dx.c` | `(ix % 6u) / 2u` → `>> 1` | sin signo | 1 |

Antes / después, `[TARGET]` del mismo entorno (ELF del run `51451451020` contra el ELF de `393a2400`):

| métrica | antes | después | delta |
|---|---:|---:|---:|
| divides por potencia de dos en la imagen | 82 | **79** | **−3** |
| instrucciones totales de `.text` (suma del desensamblado) | 167 989 | **167 928** | **−61** |
| `gw_viz_milky` (bucle de la banda) | 408 | **403** | −5 (y 2 divides menos) |
| `graph_tech` (recibe `cv_rrect` en línea) | 2 201 | **2 154** | **−47** (y 1 divide menos) |
| imagen (`felucca.bin`) | 580 544 B | **580 368 B** | **−176 B** |
| `BLOCK_PATH` | 8 246 | 8 246 | — |
| `DRUM_PATH` | 1 000 | 1 000 | — |
| `FM6_PATH` | 400 | 400 | — |

Es un ahorro real pero **pequeño**: 176 B de imagen y 61 instrucciones de 167 928. Se dice tal cual. Lo
que vale de esta fase no es el tamaño del corte, es que quedó **un instrumento por motor** y una **prueba
que impide volver atrás**.

## 3. Medido y descartado

| intento | resultado | decisión |
|---|---|---|
| Un divide de 8 bits por pixel en la tabla de la pantalla | el emulador ya comprueba `565` con tablas precalculadas (`emu: the screen expands 565 through precomputed bytes`) | nada que hacer |
| Dividir por 236 en otros tres sitios del cielo | son cuentas de un solo píxel por cuadro | sólo se cambió el bucle de la banda |
| Convertir `/ 2` con signo en `>> 1` | no es el mismo número con negativos (`-3/2` es `-1`, `-3>>1` es `-2`) | descartado |
| Reemplazar divides por recíproco en los gráficos (`graph_tech`, 82 divides en bucles) | cambia redondeos: mueve píxeles | descartado: la regla es no mover un píxel sin justificarlo |
| Comprimir `GENRE`, `RECIPE`, `TP` con LZ4 | llevan punteros; el empaquetador los rechaza (`gen_lz4_tables.py:182`) | descartado, documentado en el CHANGELOG de v3.5.53 |

## 4. Pruebas

- **`tests/engine_cpu.py`** (nuevo): tabla de los diez motores; `--record` guardó
  `tests/engine_cpu_baseline.json`; `--compare` falla si el camino de un motor crece más del 10 %.
- **`tests/pow2_div.py`** (nuevo): cuenta los divides por potencia de dos y falla si aparece uno más.
  Línea base `tests/pow2_div_baseline.txt`: **79**.
- **`target build`** run `51451451020`: success (compila, presupuestos, manifiesto, reproducibilidad).
- **HOST**: `host tests` del mismo commit en la rama; el barrido de píxeles se re-estampa porque el
  cuerpo de MASTER EQ de v3.5.53 ya había movido 31 cuadros antes de esta fase.
- **No probado:** FM-1 física, WASM y ciclos reales. La tabla por motor es un conteo estático de
  instrucciones, no una medición de tiempo.

## 5. Pendientes

- Los diez motores ya no tienen divides en bucles; el siguiente paso con sentido es **contar ciclos en la
  unidad** (no disponible aquí) y no seguir recortando instrucciones a ciegas.
- `DRUM_PATH` sigue en 1 000/1 001 y `FM6_PATH` en 400/400: cualquier trabajo nuevo en la batería o en FM6
  necesita un recorte previo en el mismo camino.
- Los divides restantes con potencia de dos (79) están en rutas de un píxel o de una vez por cuadro; no se
  tocan sin una medición que lo pida.
