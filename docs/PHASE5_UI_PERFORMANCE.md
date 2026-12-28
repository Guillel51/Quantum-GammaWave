# Fase 5/8 — UI y controles sin pérdida visual

## 1. Lo primero que la auditoría encontró: el número que se citaba no era estable

El antecedente de la fase dice "repintado forzado de PERFORMANCE 8.7 ms contra 91 µs quieto". Se volvió a medir
con el mismo banco (`tests/frame_bench`, host x86-64) y el mismo binario, la misma escena y el mismo número de
llamadas dieron, en dos corridas separadas por minutos:

| PERFORMANCE, `ui.force` cada frame | corrida A | corrida B |
|---|---:|---:|
| `frame_bench` forzado | 6 004 µs | 2 852 µs |
| `frame_bench` quieto | 158 µs | 50 µs |

**2,1× de diferencia sin cambiar una línea de código.** Es el reloj del host (frecuencia, planificación,
paginación), no el firmware. Consecuencia, y esto es lo que cambia la fase: el costo de la UI no se puede
comparar antes/después con ese cronómetro, y ninguno de los dos números sirve para declarar una mejora. El
8,7 ms del antecedente tiene el mismo problema.

Lo que sí es estable es **el trabajo que la pantalla pide**: el arnés de `ui_render` ya cuenta `cv_rect` llamadas
(`n_fill`) y los píxeles que pintan después del recorte (`px_fill`). Ese contador no depende del reloj, así que
el antes/después se mide con él. Queda en `tests/ui_work.c`, compilado por la suite y no corrido por ella, para
que cualquiera repita la cifra.

## 2. Dónde se iba el trabajo

El cuerpo de HOME (OVERVIEW, MIXER, PERFORMANCE) mide 184 filas y el lienzo del compositor 124 (`CV_MAX`), así
que se pinta en **dos pasadas**: 0 es filas 20..143, 1 es 144..203. Cada pasada llamaba a la vista **entera** y el
compositor recortaba lo que caía fuera. Eso da los píxeles correctos, pero la pasada 1 igual armaba el título,
las etiquetas, los valores y los medidores de arriba (con `str_cpy`, `fmt_int`, la ruta AA de cada texto), y la
pasada 0 igual recorría las filas de perillas que caen en 175..192 y las 14 filas de la placa que caen bajo 144.

Un dibujo que no toca ni una fila de la ventana no pinta un píxel, así que saltarlo no cambia la pantalla. Es
trabajo que se hacía para nada, dos veces por repintado forzado.

## 3. Qué se cambió

`firmware/src/ui_homeviews.c`: un predicado `hv_vis(y, h)` (¿esta banda cae en la pasada que se está pintando?) y
las puertas donde el cuerpo lo sabe de antemano:

- PERFORMANCE: el bloque de filas 26..87, las cuatro filas de la placa (144..157) y las cuatro filas de perillas
  (175..192).
- OVERVIEW: el bloque de filas 26..93 y cada fila de pista (13 filas por pista).
- MIXER: la fila del título, cada fila del escritorio y la banda de master (148..187).
- `hv_plate` salta las filas de su degradado que la ventana no alcanza; `hv_edges` sale entero si no toca ninguna.

No se quitó nada visual: gradientes, placa, embers, animación y textos siguen dibujándose en la fila donde se ven.

## 4. Antes y después, contado (no cronometrado)

`tests/ui_work`, una pasada forzada del cuerpo, fase de animación fija:

| pantalla | `cv_rect` llamadas antes | después | píxeles antes | después | `ui_draw` px antes | después |
|---|---:|---:|---:|---:|---:|---:|
| OVERVIEW | 766 | **482** (−37 %) | 91 586 | 91 586 | 94 589 | 94 589 |
| MIXER | 418 | **260** (−38 %) | 94 382 | 94 382 | 97 385 | 97 385 |
| PERFORMANCE | 342 | **221** (−35 %) | 103 730 | 103 730 | 106 733 | 106 733 |

Los píxeles son idénticos, que es la prueba de que el recorte era lo único que se estaba pidiendo de más; las
llamadas bajan un 35–38 %. Lo que este contador **no** cubre es el texto (su `cv_text` no pasa por `cv_rect`): los
bloques saltados también ahorran `str_cpy`, `fmt_int` y el recorrido AA de cada glifo, y eso no se cuenta acá.

No se declara una reducción de tiempo de repintado: el cronómetro de este host varía 2,1× entre corridas y no
sostiene esa afirmación.

## 5. Los gates que prueban que no se perdió nada

| gate | resultado |
|---|---|
| `ui_pixels.py` (píxeles byte a byte, 27 paletas, barrido de páginas y valores) | **7 601 frames idénticos al baseline** |
| lint de layout (`ui_render`) | **0 findings**, 4 501 633 mediciones de alineación, 0 fuera por 1 px |
| GREY / MONO (gris y neutrales) | **0 píxeles** fuera |
| `tests/ui_flicker_test.c` (escrituras dobles) | sin cambios: no se agregó ninguna escritura |
| `budget.py --gate`, `margin_gate` | se miden en `target build`; el código nuevo es un predicado y ramas |

El baseline de píxeles no se re-basó: la lista es la misma porque el dibujo es el mismo.

## 6. Pantallas que esta fase NO tocó, y por qué

El cambio se hizo donde el trabajo se tiraba dos veces por repintado: las tres pantallas de cuerpo entero de
HOME. SEQ, EDIT, FX y GLOB **no se modificaron** y su costo **no se volvió a medir en este turno**: sus páginas se
dibujan en una sola banda y su repintado ya está filtrado por la firma de la banda (`ui.graph_sig`, `ui.head_sig`,
`ui.foot_sig`), que es el mecanismo que esta fase revisó y dejó como estaba. Quedan como pendiente nombrado, con
su medición pendiente, no como "revisadas".

## 7. Controles bajo carga

No se cambió ningún camino de entrada: `ui_input` y `ui_leds` no se tocaron. Lo que sí cambia es que un repintado
forzado pide menos llamadas, y el repintado es lo único de la UI que bloquea el bucle; menos llamadas es menos
tiempo de bucle ocupado antes de volver a leer encoders y teclas. La respuesta de los controles bajo carga no se
midió en unidad (no hay unidad conectada) y no se declara.
