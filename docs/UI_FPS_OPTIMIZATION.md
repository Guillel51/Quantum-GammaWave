# Fase 7/12 — FPS, renderizado, compositor y fluidez

Fecha: 2026-12-29. Versión que entrega: **ninguna; el firmware queda en v3.6.17**. La fase no conservó ningún cambio de
firmware: lo que entrega es la auditoría por pantalla con números, el instrumento que la mide (el test de flicker pasa de
4 pantallas a 10 y ahora nombra sus hallazgos con techo), tres hallazgos nuevos de parpadeo con su caja exacta, y el
diseño de lo que sigue frenado por el tope de XIP.

Clases de medición (AGENTS §4). **FPS físicos no hay**: sin unidad no se mide un FPS, y ninguna cifra de acá es uno.

| Clase | Qué es |
|---|---|
| **HOST x86-64 (tiempo)** | `tests/frame_bench.c`, ns de reloj por frame en esta máquina. Relación entre pantallas, no velocidades del FM-1. |
| **HOST (píxeles)** | `tests/ui_flicker_test.c`: los píxeles que el panel escribe, contados por el arnés (dentro del frame y entre frames). Determinista. |
| **HOST (línea base)** | `tests/ui_baseline_test.py` y `tools/ui_baseline.py verify`: 7 601 frames del runner `ubuntu-24.04`. |
| **unidad** | **no hay**. |

## 1. Auditoría por pantalla

### 1.1 Parpadeo y escrituras repetidas (HOST, 10 pantallas, un detente por frame)

Cada caso asienta la pantalla, gira un mando un detente por frame y mide: píxeles borrados-y-devuelvos **en un frame**
(lo que el ojo ve como flash), pérdida de tinta de una banda entera, y píxeles **escritos dos veces en el mismo frame**.

| Pantalla | px borrados 1 frame | banda perdida | px escritos 2× |
|---|---|---|---|
| home_viz (visualizador a pantalla completa) | 0 | 0 | 0 |
| home_eco (HOME, primer card) | 0 | 0 | 0 |
| browse (PRESETS) | 0 | 0 | 0 |
| browse_pop (PRESETS con la tarjeta del preset arriba) | 0 | 0 | 0 |
| mixer | 0 | 0 | 0 |
| **fx** | **693** | 0 | 0 |
| drum | 0 | 0 | 0 |
| step (SEQ) | 0 | 0 | 0 |
| pattern | 0 | 0 | 0 |
| **env** | **1** | 0 | 0 |
| lfo | 0 | 0 | 0 |
| **global** | **18** | 0 | 0 |
| monitor | 0 | 0 | 0 |

Antes de esta fase el test corría cuatro casos (los dos que el dueño reportó, más HOME y el navegador). Los nueve
nuevos son los que el enunciado pide: "no cerrar la fase con una mejora exclusiva de HOME".

### 1.2 Coste por frame (HOST x86-64, `frame_bench`)

| Pantalla | repintado completo | asentada | razón |
|---|---|---|---|
| main (HOME) | 1 796 539 ns | 352 367 ns | ×5.1 |
| visualizer | 2 048 136 ns | 2 201 447 ns | ×0.9 (anima por diseño) |
| overview | 2 404 894 ns | 70 776 ns | ×34.0 |
| mixer | 7 558 798 ns | 102 620 ns | ×73.7 |
| performance | 11 626 807 ns | 116 994 ns | ×99.4 |
| bucle ocioso (input + leds + draw) | — | 98 142 ns | — |

## 2. Los tres hallazgos

**FX, 693 px en (4,40)-(57,56), en los detentes 2 y 3 de KNOB 1.** Una tarjeta entera de la página FX aparece con el
fondo y vuelve con su contenido exactamente un frame después: es el flash que el ojo ve al girar el mando, en una
pantalla que ningún test de flicker cubría. Caja: el primer card de la página (44 px de ancho, 17 de alto) — la zona
del valor que el mando está moviendo.

**GLOBAL, 18 px en (124,2)-(133,15).** En el detente 1: ocho filas del header, en la zona del reloj/estado de la
derecha, borradas un frame y devueltas al siguiente.

**ENV, 1 px en (26,53).** Un píxel del trazo de la envolvente, en el detente 4.

Los tres están **nombrados, no arreglados**: se midieron hoy y su causa no está demostrada. El test los lleva con su
número como **techo** (`out_ok`), así que un empeoramiento falla y la fase siguiente los ve. Los frames de cada caso
quedan en `build/flicker/<caso>_<detente>_<i>.ppm` en la máquina que lo corra.

## 3. Lo que ya está y no se tocó

El cacheo por bandas existe desde hace versiones y es lo que da las razones de ×34 a ×99 de la tabla: `ui.head_sig`,
`ui.foot_sig`, `ui.graph_sig`, `ui.menu_sig`, la firma de página (`ui.page`, `ui.home`, `ui.home_view`, menú, capa) y la
de piel (paleta × estilo, con el relleno previo del cuerpo en `T_BG` que arregló la banda celeste). `graph_signature()`
hashea los parámetros y las fases de las animaciones, así que una página quieta no se redibuja y una que se mueve sí.
El compositor no repinta la pantalla entera cuando cambia un parámetro: redibuja la banda y la columna.

Añadir caché de texto, de gradientes o de geometría **no cabe hoy**: `graph (the pages)` está exactamente en su cap de
120 064 B (0 libres) desde v3.6.14 y `ui (the rest)` tiene 140 B. Un caché nuevo en esas rutas exige liberar bytes
primero, y mover caps está prohibido por la fase.

## 4. UI y audio

La UI corre en el lazo principal, fuera del ISR de ALNK0; el único punto compartido es `ui.frame` y los contadores que
el ISR escribe. No hay esperas de la UI sobre el audio ni secciones críticas nuevas en esta fase. Que la UI **no** quite
tiempo al audio en la unidad es exactamente lo que este host no puede medir: no hay medición de underruns con la UI
activa, y así queda.

## 5. Pruebas corridas

| Prueba | Resultado |
|---|---|
| `tests/ui_flicker_test.c` (10 pantallas, 8 detentes cada una) | **verde**; 3 hallazgos nombrados con su techo |
| `tests/ui_baseline_test.py` | verde (las guardas de la línea base) |
| `tools/ui_baseline.py verify` | verde: 7 601 frames, `ubuntu-24.04` |
| Barrido completo `ui_render` y goldens | **sólo CI**: acá 518 de 7 505 frames salen un paso de tono distintos |
| FPS físicos, underruns con UI activa | **no medibles sin unidad** |

## 6. Pendientes que pasan a la fase siguiente

1. **Causa del flash de 693 px en FX**: el primer card de la página se borra y se redibuja. Empieza por la firma que
   decide repintar ese card y por `ui.force` en el frame del detente.
2. **Los 18 px del header en GLOBAL y el píxel de ENV**: mismo tipo de hallazgo, misma clase de causa por buscar.
3. **Liberar bytes de `graph (the pages)`**: sin eso no entra ningún caché nuevo, ni el feedback de parámetro, ni la
   duración real de nota de la fase 12 anterior.
4. **Medir en la unidad**: FPS reales, latencia de controles con el visualizador arriba, underruns con la UI activa.
