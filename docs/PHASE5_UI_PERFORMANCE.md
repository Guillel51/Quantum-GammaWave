# Fase 5/8 — UI y controles sin pérdida visual: auditoría, cambio medido y por qué no entra todavía

**Resumen sin adornos:** el cambio de esta fase se escribió, se midió y **el build de destino lo rechazó dos
veces por el cap de `graph`**. No se publicó ninguna versión nueva: el firmware del árbol sigue siendo v3.6.9, y
no hay tag ni release v3.6.10. Lo que queda en el árbol es la medición, el contador que la hace repetible y este
documento.

## 1. Lo primero que la auditoría encontró: el número que se citaba no era estable

El antecedente de la fase dice "repintado forzado de PERFORMANCE 8,7 ms contra 91 µs quieto". Se volvió a medir
con el mismo banco (`tests/frame_bench`, host x86-64), el mismo binario, la misma escena y el mismo número de
llamadas, en dos corridas separadas por minutos:

| PERFORMANCE, `ui.force` cada frame | corrida A | corrida B |
|---|---:|---:|
| `frame_bench` forzado | 6 004 µs | 2 852 µs |
| `frame_bench` quieto | 158 µs | 50 µs |

**2,1× de diferencia sin cambiar una línea de código.** Es el reloj del host, no el firmware. Por eso el
8,7 ms del antecedente no sirve como base de comparación y esta fase **no declara ninguna reducción de tiempo**:
el antes/después se cuenta.

Contador estable, del propio arnés de `ui_render` (`n_fill` = llamadas a `cv_rect`, `px_fill` = píxeles que
pintan después del recorte). Queda en `tests/ui_work.c`, compilado por la suite y no corrido por ella.

## 2. Dónde se iba el trabajo

El cuerpo de HOME (OVERVIEW, MIXER, PERFORMANCE) mide 184 filas y el lienzo del compositor 124 (`CV_MAX`), así
que se pinta en **dos pasadas** (0: filas 20..143; 1: 144..203). Cada pasada llamaba a la vista **entera** y el
compositor recortaba lo que caía fuera. Los píxeles salían bien, pero la pasada 1 igual armaba título,
etiquetas, valores y medidores de arriba (`str_cpy`, `fmt_int`, el recorrido AA de cada glifo), y la pasada 0
igual recorría las filas de perillas (175..192) y las 14 filas de la placa que caen bajo 144.

Un dibujo que no toca una fila de la ventana no pinta un píxel: saltarlo no cambia la pantalla.

## 3. El cambio, medido en host

`hv_vis(y, h)` y puertas en PERFORMANCE (bloque 26..87, filas de placa, filas de perillas), OVERVIEW (bloque
26..93, cada fila de pista), MIXER (título, cada fila del escritorio, banda de master), `hv_plate` (filas de su
degradado) y `hv_edges`.

`tests/ui_work`, una pasada forzada del cuerpo, fase de animación fija:

| pantalla | `cv_rect` llamadas antes | después | píxeles antes | después | `ui_draw` px antes | después |
|---|---:|---:|---:|---:|---:|---:|
| OVERVIEW | 766 | **482** (−37 %) | 91 586 | 91 586 | 94 589 | 94 589 |
| MIXER | 418 | **260** (−38 %) | 94 382 | 94 382 | 97 385 | 97 385 |
| PERFORMANCE | 342 | **221** (−35 %) | 103 730 | 103 730 | 106 733 | 106 733 |

Y los gates visuales, con el cambio puesto: `ui_pixels` **7 601 frames idénticos al baseline**, lint **0
findings** (4 501 633 mediciones de alineación, 0 fuera por 1 px), **0** píxeles fuera en GREY y MONO. Es decir:
el cambio es invisible y pide 35–38 % menos llamadas al compositor.

## 4. Por qué no entra: el cap de `graph` tiene 6 B libres

Medido en el `target build` de CI (el ELF AC791N, no una estimación):

| versión del cambio | `graph` medido | cap | resultado |
|---|---:|---:|---|
| árbol v3.6.9, sin el cambio | 120 058 | 120 064 | deja 6 B |
| predicado como función (commit `e5c87e95`) | 120 220 | 120 064 | **+156**, rechazado |
| predicado como macro y un byte de estado (commit `4b9c638d`) | 120 284 | 120 064 | **+220**, rechazado |

`graph` está a 6 B de su tope desde el re-basado de v3.6.9. El cambio es invisible y ahorra trabajo, pero **cada
rama cuesta bytes** y no hay 156 para pagarlo. El tope no se mueve: mover un cap para que entre un cambio es
exactamente lo que el presupuesto prohíbe.

Consecuencias, ejecutadas:

- `firmware/src/ui_homeviews.c` volvió a como estaba (`e5c87e95~1`).
- La versión volvió a **v3.6.9** y el CHANGELOG no tiene entrada v3.6.10: un número nuevo sin cambio de firmware
  sería un número que miente. No hay tag ni release v3.6.10 (verificado en la API: los tags siguen siendo
  v3.6.9 y anteriores, y la release v3.6.9 no se tocó).
- Los dos commits del intento (`e5c87e95`, `4b9c638d`) quedan en el historial: son la evidencia de la medición.

## 5. Qué desbloquea esta fase

La palanca medida que llega y que abre esto es `param_desc_t`: 12 B por descriptor a 8 B, 352 descriptores,
**~1 408 B de XIP** repartidos entre `graph`, `core` y `ui`. Con eso el margen de `graph` deja de ser 6 B y las
puertas de esta fase (156 B) entran de sobra. Es trabajo de otro turno con su propia release (generador +
reescritura de ~350 inicializadores), no una excepción al cap.

Alternativa menor, sin tocar `param_desc_t`: liberar ~200 B dentro de `graph` con la misma clase de recorte que
v3.6.9 hizo con el presupuesto; el candidato medido hoy es `hv_plate` (dibuja su degradado fila por fila) y las
cuatro filas de la placa de PERFORMANCE, que se pueden unir en un solo rect por tramo si el degradado lo permite.

## 6. Pantallas que esta fase no tocó

El cambio apuntaba donde el trabajo se tiraba dos veces por repintado. **SEQ, EDIT, FX y GLOB no se modificaron
ni se volvieron a medir**: se dibujan en una sola banda y su repintado ya está filtrado por `ui.graph_sig`,
`ui.head_sig` y `ui.foot_sig`, que esta fase revisó y dejó como estaban. Quedan pendientes con su medición.

## 7. Controles bajo carga

`ui_input` y `ui_leds` no se tocaron. La respuesta de encoders y teclas bajo seis pistas y doce voces no se midió
en unidad: no hay unidad conectada. No se declara.

## 8. Gates corridos en este turno (clase host)

| gate | resultado |
|---|---|
| `ui_pixels.py` con el cambio puesto | 7 601 frames idénticos |
| lint de layout y alineación | 0 findings |
| GREY / MONO | 0 píxeles fuera |
| `tests/ui_work.c` | compila y cuenta (766→482, 418→260, 342→221) |
| `target build` (AC791N, CI) | **rojo con el cambio** (cap de `graph`), verde en `e5c87e95~1` |
| `coherence` (CI) | verde en los tres commits |

Después de la reversión, el árbol queda igual al del firmware publicado (v3.6.9) más este documento, el contador
y su línea de compilación en `tests/run_tests.sh`: un cambio que no toca firmware y por lo tanto no sube versión.
