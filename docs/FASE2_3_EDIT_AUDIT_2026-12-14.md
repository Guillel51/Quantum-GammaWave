# Fase 2/3 (2026-12-14): qué hay ya en las doce pantallas que la fase pide

Este documento existe porque la fase pidió renovar doce pantallas y la lectura del código dice que **las doce
tienen ya su dibujo propio, con profundidad y ligado a sus parámetros**. Volver a diseñarlas desde cero
habría costado cientos de bytes por pantalla con `ui (the rest)` en +194 y `graph (the pages)` en +716, y
habría borrado trabajo medido. Antes de tocar nada se comprobó, pantalla por pantalla, qué dibuja hoy cada
una y con qué números.

Toda la evidencia es lectura de `firmware/src/ui_graph.c` (el despachador de páginas, al final del archivo)
y de las funciones que nombra. No hay capturas nuevas en esta fase: el barrido de píxeles no se corrió.

## 1. ANALOG — páginas 1/10, 2/10 y 3/10

| Página | Función | Qué dibuja hoy | Parámetros que lee |
|---|---|---|---|
| EDIT 1 (1/10) | `graph_analog` | el par de osciladores: una ciclo de la forma de WAVE, osc 2 detrás y arriba por DETUNE, rampa de suelo (`ux_ground_ramp`), cuerpo bajo cada trazo y granos de NOISE sobre la superficie | E0 WAVE, E1 DETUNE, E2 MIX, E3 NOISE |
| EDIT 2 (2/10) | `graph_analog_flt` | el filtro: la respuesta con la rodilla en CUT, la campana de RES, DRIVE y INT | E4..E7 |
| CHARACTER (3/10) | `graph_analog_chr` | el estante de TONE y diez torres de seguimiento por KTR+, sobre el suelo del panel | X0, X1 |

**El teclado ya no está.** `graph_analog_chr` lo quitó en la etapa del 2026-12-09: eran 38 rellenos por
cuadro para decir una cosa, y su espacio es hoy la torre del seguimiento (el comentario está en el código).

## 2. LOFI TONE — páginas 1/8, 2/8 y 3/8

| Página | Función | Qué dibuja hoy |
|---|---|---|
| 1/8 CHIP | `graph_lofi` | el panel del chip: trazo en vivo, ancho de pulso, escalera de cinco peldaños del convertidor con su piso, y la línea de T.CLK con sus cinco notas y la rampa NOTE/FREE |
| 2/8 TONE | `graph_lofi_tone` | el lazo de MOTN, VIB, BEND y MASK sobre la onda doblada y el tramo de fase |
| 3/8 CHAR | `graph_lofi_chr` | BITS+ y RATE+: la palabra cuantizada y la escalera retenida |

El solapamiento de TONE (la barra de pulso cruzando la escalera) está corregido y comentado en
`graph_lofi`: cada lectura tiene su banda (pulso 50..55, escalera 56..66).

## 3. ADDTV — primeras tres pantallas

`graph_page3` despacha CHARACTER (`ag_page_char`), TONE (`ag_page_tone`) y la tercera
(`ag_page_partial`, los ocho parciales con su amplitud). Es el mismo cuerpo de despacho que WHEEL, unificado
en v3.4.17 justamente para no tener dos copias de 62 B.

## 4. NOISE — primeras tres pantallas

`graph_noise` dibuja las tres bandas de la página en su sola función: la fuente con los impulsos de DENSE
sobre una rampa de suelo, COLR con seis barras de calor y su cara superior iluminada, y el SVF con la rodilla
en FREQ, la campana de PEAK y el faldón bajo la respuesta. Lee E0..E5 reales.

## 5. Lo que sí se corrigió en esta fase

- `graph_sync` decía en su comentario que SUB **no** se dibuja. Se dibuja: la banda sinusoidal bajo los
  trazos, con su nivel como altura del cuerpo. El comentario afirmaba lo contrario y era la única
  contradicción entre código y documento de las doce pantallas. Corregido en el mismo commit.

## 6. Lo que queda (y su coste)

| Pendiente | Coste estimado | Por qué no entra hoy |
|---|---:|---|
| identidad visual por motor en la cabecera de EDIT (glifo y color por motor) | 60–120 B en `ui` | `ui` tiene 194 B; entra uno, no diez |
| cabecera propia para EDIT 1/2 de los motores sin página (DIGITAL, PHASE, WTABLE ya la tienen por su dibujo) | 0 B | ya está |
| animación en vivo (trazo por cuadro) en las páginas de motor | CPU del bloque de audio | el dibujo se hace en el cuadro de UI, no en el ISR; medirlo pide una sonda de host que no existe para estas páginas |
| capturas antes/después de las doce pantallas | — | el barrido de píxeles de host no se corrió en esta fase |

## 7. Cifras de recursos de esta fase

Sin cambio de firmware más allá del comentario: `ui (the rest)` 132 606 / 132 800 (+194),
`graph (the pages)` 116 284 / 117 000 (+716), `usb + midi` 4 180 / 4 204 (+24), XIP libre 5 316 B.
Los números salen del ELF del run 49230037559 (fase 1/3) y no se movieron.
