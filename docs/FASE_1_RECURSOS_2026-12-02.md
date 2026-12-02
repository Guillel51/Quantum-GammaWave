# FASE 1 (2026-12-02) — auditoría de recursos críticos sobre el estado real

Estado medido **hoy** con las herramientas del árbol (`tools/resource_map.py`, link AC791N, `build/felucca.map`),
sobre `main` @ `4eb6f0de` (v2.42.14). Clase de la medida: **build AC791N en host x86-64**, no una lectura de una
FM-1. La cifra de partida del pedido (582 240 B / 2 066 B libres) **no coincide** con el árbol: lo que hay es
582 460 B de imagen y **1 846 B** libres en la ventana de la app (1 052 B en el slot de 583 612 B).

## 1. Regiones, antes

| región | usado | ventana | libre | suelo |
| --- | --- | --- | --- | --- |
| XIP (imagen) | 582 460 | 584 306 | **1 846** | 2 048 (sigue corto por 202 B) |
| RAM `.data+.bss` | 93 020 | 98 304 | 5 284 | 4 096 |
| POOL | 310 496 | 317 664 | 10 016 | 8 192 |
| LOWBUF | 30 196 | 32 768 | 2 572 | 1 024 |
| NOINIT | 15 696 | 15 696 | **0** | — |
| RAMTEXT | 11 116 | 11 616 | 500 | — |
| `.c1_stacks` | 7 168 | — | — | — |

XIP = código 465 240 + constantes 112 428. RAM de código 3 940 B de 11 616; las llamadas alcanzan 8 232 B más
allá del final del código (suelo 8 192: **+40 B**, con el `RAMTEXT` subido 256 B en v2.42.14).

## 2. Los diez mayores objetos

| B | dónde | qué |
| --- | --- | --- |
| 30 442 | .text | `ui_input_frame` — el manejador de entrada completo, con sus ayudantes dentro |
| 18 776 | .text | `LZ4_TAB_BLOB` — las tablas frías ya comprimidas (datos, no código) |
| 18 274 | .text | `fm1_main` — el bucle principal con las llamadas de UI dentro |
| 13 352 | .text | `draw_columns` |
| 9 702 | .text | `gen_make` |
| 9 488 | .text | `ed_handle` |
| 9 136 | .text | `graph_tech` |
| 8 920 | .text | `AF_S_DATA` — la cara de 12 px, cero copia |
| 59 520 | .pool | `cv_buf` |
| 32 768 ×2 | .pool | `rv_buf`, `sl_buf` |

Por subsistema (símbolo que aguanta los bytes): `other` 346 160 XIP / 126 459 RAM; `ui/gfx` 95 142 / 10 630;
`generator` 35 609 / 4 520; `project` 21 697 / 45 524; `fx` 19 187 / 103 290; `sdk` 12 603 / 11 264;
`fm6` 11 559 / 10 952; `dsp/voice` 8 154 / 13 968; `wavetable` 3 106 / 9 128.

## 3. Lo que ya está aplicado (y por qué no se repite)

`-Oz` + `-inline-threshold=1` + `-ffunction-sections -fdata-sections` + `--gc-sections` (no queda código muerto:
una función que el linker descarta ya no está en la imagen); `-flto` medido **peor** (+7 144 B); `AI12/AI16/KC`
LZ4 en `.bss` (+456 B, v2.42.13); `AF_S_DATA` LZ4 devolvería **412 B** por **8 920 B de RAM** — no hay ventana;
`str1.1` zlib 11 485 B por 25 600 B de RAM — no hay ventana; `GENRE`/`DSTYLE`/`RECIPE`/`GP` ~1,8 KB piden cambiar
`const char *` por índices, es la siguiente palanca real y es estructural.

## 4. Experimento de esta fase: medido y **descartado**

`fm1__breath_frame()` (dentro de `fm1_timer5_irq`) recorría cada frame (~910 Hz) los 11 bytes de
`fm1_led_breath[]` para saber si algún LED respira. El único productor de ese arreglo es `ui_leds`
(`ui_input.c`), así que el byte `fm1__br_any` se mantiene allí y el barrido sale del ISR:

- trabajo real que quita: 11 iteraciones × ~910 Hz ≈ **10 000 OR/s** dentro de la interrupción;
- coste medido: XIP **+128 B** respecto de v2.42.14, y la distancia del código en RAM al final de XIP caía a
  8 104 B, rompiendo el suelo de 8 192;
- decisión: **revertido**. 128 B de flash y un check roto por 10 000 OR/s que no se pueden medir en el
  presupuesto de ciclos (`tests/target_budget.py` cuenta instrucciones en bucles del listado, no ciclos de una
  unidad real). Queda escrito aquí y no en el árbol.

La cifra `fm1_timer5_irq` **1 318 / 500 sigue en rojo** y así queda: no se mueve el umbral. Su cuerpo son los
bucles del escaneo (6 filas por columna, 11 columnas, el frame de respiración y los 7 encoders), y bajarlos pide
sacar del tick el frame de LEDs (respiración + mid + animación) a un segundo temporizador o al bucle principal,
con la latencia de los LEDs demostrada antes de tocar nada: es una fase propia, no un ajuste.

## 4b. Lo aplicado: el codificador LZ4 busca mejor (**+100 B** de XIP)

Las tablas frías del firmware se comprimen en `tools/lz4blk.py`, un codificador propio que guardaba **un solo
candidato** por clave de 4 bytes (la última aparición) y no volvía a mirar. La misma secuencia aparece varias veces
en estas tablas (la cola de ceros de dos bancos, la misma fila de una cara en dos posiciones), así que:

- una cadena acotada de las últimas posiciones por clave (`CHAIN`), y gana la coincidencia más larga;
- un paso perezoso: si la coincidencia en `i` es corta se prueba `i + 1` y se prefiere si es más larga.

El **decoder no cambia** (es el mismo formato de bloque LZ4, el del estándar) y el generador sigue verificando su
propia salida byte a byte contra los bytes del compilador y el round-trip. Medido en el link AC791N:

| tabla | antes | ahora |
| --- | --- | --- |
| `AF_M_DATA` | 5 649 | 5 649 |
| `FM6_FACTORY` | 627 | 627 |
| `AI12_DATA` | 3 744 | 3 744 |
| `AI16_DATA` | 1 897 | 1 897 |
| `KC_DATA` | 1 813 | **1 807** |
| `PRESET_NAMES` (6 bits/carácter) | 2 461 | 2 461 |
| **imagen** | 582 560 | **582 460** (−100 B) |

Con `CHAIN = 96` la salida es idéntica byte a byte: el codificador ya está en la entropía de estas tablas (vienen
del Huffman de `cv_alpha_hc`), que es exactamente por qué la ganancia es de 100 B y no de kilobytes. El suelo de
XIP queda **202 B corto**; el resto tiene que salir de código (los cinco bloques de la sección 2), no de las tablas.

## 5. Pendientes que pasan a la siguiente fase

1. `ui_input_frame` (30 KB): tabla de despacho por página y primitivas compartidas con `ed_handle` y
   `draw_columns` — el mayor bloque de código con diferencia.
2. `GENRE`/`DSTYLE`/`RECIPE`/`GP` a blob indexado (~1,5-1,8 KB de XIP).
3. Sacar el frame de LEDs del TIMER5 (objetivo del presupuesto 500).
4. Reponer el suelo de XIP de 2 048 B, hoy 202 B por debajo (eran 302).
5. NOINIT está a 0: cualquier dato persistente nuevo necesita su recuperación equivalente, medida.

## 6. Qué se probó en esta entrega

`git reset --hard` del experimento, árbol limpio, `./build.sh --release 2.42.15` con todos sus checks verdes,
`resources_test`, `ui_render` + `ui_pixels` (idénticos salvo la cadena de versión), `make_release --sync/--check`
y `coherence_check`. No hubo cambio de comportamiento: no hay píxeles, sonido ni mapa de flash distintos de
v2.42.14.
