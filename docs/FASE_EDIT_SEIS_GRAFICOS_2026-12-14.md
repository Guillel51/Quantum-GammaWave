# Las seis páginas de EDIT sin gráfico (2026-12-14)

Clase de evidencia: coste y ventanas, ELF de CI (`target build`, run 49301086658, artefacto `resources-<sha>`);
píxeles, HOST x86 (`ui_render --editpages`, 149 frames). Nada se probó en la FM-1 física.

## 1. El plan: una familia para las seis

Las seis eran `GR_NONE`: el panel se dibujaba y quedaba vacío. Ninguna necesitaba un dibujante propio, porque
todas son la misma pregunta: *cuatro ranuras de la página, cada una con su descriptor*. La familia nueva es
`graph_card_bars` (`GR_BARS`), registrada en `GR_TAB` como las otras treinta y cinco.

| Página | Ranuras (`id[]`) | Primitivas que reutiliza | Coste |
|---|---|---|---|
| EDIT 1 | `P_E0..P_E3` (los cuatro del motor) | piso de `graph_levels` + `lv_block` + `track_desc` + `heat_col` | — |
| EDIT 2 | `P_E4..P_E7` | ídem | — |
| CHARACTER | `P_X0`, `P_X1`, `P_XCH`, vacío | ídem (el `0xFF` no dibuja) | — |
| RETRIG | `P_LRTRG`, vacío ×3 | ídem (un bloque) | — |
| SYNC | `P_LN0`, `P_LN1`, vacío ×2 | ídem (dos bloques) | — |
| OP LEVEL | `P_FM1_LEVEL..P_FM4_LEVEL` | ídem (cuatro bloques) | — |

La altura de cada bloque es la razón del descriptor (0..1000), no el valor crudo: así un `DETUNE` con signo, un
`WAVE` de enum y un `LEVEL` 0..127 se leen en la misma escala, sin una tabla por motor y sin que la página sepa
de las otras cinco. El nombre bajo el bloque sale de `track_desc()` y el título del grafo de `page->title`.

## 2. Lo medido

| | antes (`d2836982`) | después (`9c512e9e`) | Δ |
|---|---:|---:|---:|
| `graph (the pages)` | 116 240 | **116 624** | **+384** |
| imagen (XIP) | 576 564 | 576 956 | +392 |
| `ui (the rest)` | 130 094 | 130 094 | 0 |
| RAM `.data+.bss` | 93 576 | 93 576 | 0 |
| POOL / LOWBUF / NOINIT / RAMTEXT | 318 368 / 29 144 / 15 696 / 3 940 | ídem | 0 |

**384 B por las seis páginas**, 64 B cada una, contra 150–400 B por página si cada una fuera su propia
familia (900–2 400 B). Margen del módulo: tope 117 000, quedan **376 B**. El valor de cada ranura sale de `page_desc()`, la
misma ranura que dibuja su tarjeta (en las páginas de motor el dato no vive en `t->p[id]`).

Los seis gráficos se dibujan: 54 frames de esas páginas cambiaron (una por página y motor que la tiene) y **ningún
otro frame del barrido cambió**: el diff de los logs del render sólo muestra el número de grafo de esas seis
páginas pasando de `0` (`GR_NONE`) a `49` (`GR_BARS`).

## 3. Pendiente de la cadena de entrega

`tests/ui_pixels.txt` es la lista del runner (`ubuntu-24.04`). Cambiar 54 frames la deja vieja en esos frames, así
que `host tests` sale rojo en `UI pixels` hasta que `tools/ui_baseline.py fetch` traiga la lista del run y la
commitee. Ese paso está lanzado; si no termina en esta sesión, queda nombrado aquí como lo único que falta.

## 4. Las tres correcciones que la propia imagen pidió

- **La ranura vacía dibuja su huella y su `--`** (CHARACTER, RETRIG, SYNC): antes dejaba un hueco mudo y la fila
  se leía como un dibujo a medio hacer. Es el mismo `--` que su tarjeta muestra.
- **Los parámetros con signo se miden por su magnitud.** FM6's FB es -7..7, MOD -64..63, RATIO -16..16: con la
  razón `(v-min)/(max-min)` un 0 caía a media barra y la página decía "FB 0" con una torre de 40 px. Ahora 0 es 0.
- **Una rama propia para FM6 (`fop_card`) se midió y se descartó**: 740 B, y dejaba `graph (the pages)` 280 B
  sobre su tope (run 49311156525, el único rojo de la serie). La regla del signo ya deja el FM6 correcto.

La imagen de EDIT 1 está mirada a mano en ANALOG, PHASE y FM6; las otras cinco páginas se verificaron por el
barrido (sus frames cambian y ningún otro frame del barrido cambia).

## 5. Recortes en `graph (the pages)` para la fase 2 (2026-12-14)

Cada intento se midió en el ELF de CI y sólo se quedó el que dio ahorro neto.

| Intento | Commit | `graph (the pages)` | Δ |
|---|---|---:|---:|
| entrada | `1f6f5156` | 116 624 | — |
| `panel_rule()` para las 8 líneas de piso de 220 px + `graph_diag`/`graph_browse` con la pista que ya recibían en `gt` + `graph_signature` con `TSEL` leído una vez | `b8679574` | **116 528** | **−96** |
| dos reglas más, `engine_sound_row` y `graph_home_view` con la pista leída una vez | `d9e8f729` | 116 550 | +22 |
| (revertido) | `6c444ec0` | **116 528** | 0 |

Margen del módulo con lo que quedó: **472 B** de 117 000. Imagen: 576 860 B.

`panel_rule()` es la misma clase de arreglo que el archivo ya tenía: `pct127()` y `cv_gauge()` existen porque el
mismo cálculo estaba escrito en cada página. Ocho sitios pedían `cv_rect(PANEL_X0, y, PANEL_W, 1, T_RAISE)` con
cinco argumentos para una línea de 220 px.

El segundo intento se descartó con su número: los tres cambios juntos suman +22 B, no un ahorro. Un recorte que
empeora el balance no se queda aunque el código se lea mejor.

## 6. Tercer intento (2026-12-14): `hv_cat` out-of-line, 0 B

`hv_cat()` (HOME's join, cuatro líneas) se llamaba desde trece sitios. Marcarla `noinline` dio **116 528 → 116 528**:
cero (run 49327663944). El compilador ya emitía una sola copia. Revertido en `11112fa6`.

Estado del módulo tras los tres intentos: **116 528 B de 117 000, 472 B de margen**. Tres intentos, uno con ahorro
(−96), dos con cero o peor (+22 y 0). Los candidatos de esta clase están agotados: los helpers que quedan con más
llamadas (`bg_col` 145, `sys_pset` 104, `bg_sin` 69, `heat_col` 81) están en el camino por píxel de las escenas de
HOME, y sacarlos a una llamada es un cambio de velocidad de dibujo que aquí no se puede medir (no hay unidad).

## 7. Cuarto intento: una barra térmica, dos ejes (`37ed124b`)

Técnica nueva: buscar funciones casi iguales (similitud de cuerpos) en vez de repetir `panel_rule` o el `TSEL`.
La más cercana del módulo era un par al 0,94: `gw_plasma_bar` (vertical, los medidores del kit) y `gw_hbar`
(horizontal, las filas de las bahías). Mismo conteo encendido, misma rampa `bg_col(heat0 .. 244)`, misma separación
de un píxel entre segmentos; sólo el eje y el orden de argumentos del `cv_rect`.

Una copia con una bandera `vert` y cinco llamadores con 1 o 0:

| | `graph (the pages)` | imagen |
|---|---:|---:|
| antes | 116 528 | 576 860 |
| después | **116 496** | **576 828** |

Run 49331546998, verde. 149 frames de EDIT byte a byte idénticos (HOST). **Margen del módulo: 504 B.**

El siguiente par por similitud es `gw_ring` / `gw_ring_semi` (0,60): comparten el recorrido y el punto medio, pero
sus condicionales internos son distintos (punteado vs mitad delantera/trasera) y no hay barrido que cubra HOME para
probar los píxeles aquí; se deja anotado, no tomado.

## 8. RETRIG y SYNC: las dos páginas que quedaban vacías (`050fc4fa`)

El reparto de los seis gráficos dejó RETRIG con una barra y SYNC con dos, y el panel se leía vacío. Las otras cuatro
(EDIT 1, EDIT 2, CHARACTER, OP LEVEL) no se tocan.

- **SYNC**: el dibujo propio ya existía (`graph_sync`, dos sierras con el reset de osc 2, la rejilla de fase, el sub
  y el ratio `x16`), pero la página pasó a `GR_BARS` y lo deixó inalcanzable. Vuelve por `GR_SYNCW`, con una guarda:
  sólo se dibuja en ANALOG, el único motor cuyas dos slots son SYNC y SUB (el dibujo lee `P_E1`, DETUNE). En los
  demás motores la página conserva las tarjetas que tiene hoy. Geo: `graph_sync_page`.
- **RETRIG**: su única slot es un modo (`T.CLK`, `PHASE`, latch), no una forma de onda, así que un dibujo de señal
  sería inventar. `graph_retrig` pinta la tarjeta de esa slot en grande: la etiqueta del descriptor, el valor que da
  `param_format()` y una barra con su posición en el rango `min..max` del propio descriptor. Nada calculado de un
  dato que la página no tenga.

Medido en el ELF de CI (run 49340561363, verde):

| | `graph (the pages)` | imagen |
|---|---:|---:|
| antes | 116 496 | 576 828 |
| después | **116 850** | **577 196** |

Coste: **+354 B**. Margen del módulo: **150 B** de 117 000.

Píxeles (HOST): 149 frames; cambian sólo 7, todos de esas dos páginas (`EDIT_3_4` RETRIG y `EDIT_{0,4,6,8,9,13}_8`
SYNC). Las otras cuatro páginas siguen idénticas. Las dos se miraron como imagen: SYNC muestra las dos sierras, el
reset y el `x1`; RETRIG muestra `T.CLK` / `NOTE` y la barra al tope.

## 9. Fase 2: inventario de páginas `GR_NONE` (2026-12-14)

**Resultado del inventario: ninguna página de EDIT queda en `GR_NONE`.** Las trece páginas `GR_NONE` del instrumento
están en ENV, LFO, FX y GLO, y once de ellas ya tienen dibujo propio. La lista, con quién dibuja hoy:

| página | familia | quién dibuja hoy | primitiva a reutilizar | coste |
|---|---|---|---|---|
| ENV DEST | ENV | `tech_dest(t,0)` (ui_tech.c) | la misma | 0 B |
| LFO DEST | LFO | `tech_dest(t,1)` | la misma | 0 B |
| MSEQ 2 | LFO | `graph_mseq` | la misma | 0 B |
| DIST | FX | `tech_dist` | la misma | 0 B |
| AUTO PAN | FX | `tech_autopan` | la misma | 0 B |
| REVERB | FX | `tech_rev` | la misma | 0 B |
| REVERB 2 | FX | `tech_rev2` | la misma | 0 B |
| MASTER | FX | `graph_master` (el despacho por título) | la misma | 0 B |
| MASTER EQ | FX | `tech_master_eq` | la misma | 0 B |
| STEREO M/S | FX | `graph_master` | la misma | 0 B |
| GLOBAL | GLO | `tech_global` | la misma | 0 B |
| SYSTEM | GLO | la traza viva genérica (`graph_scope`) | `GR_BARS` | 0 B, **descartado** |
| SCL 2 | GLO | la traza viva genérica | la tarjeta de una ranura (`GR_RTRG`) | ~0 B, **no tomado** |

SYSTEM se probó: con las barras quedan cuatro rayas diminutas — TRACKS, LOAD y ROUTE son modos, no magnitudes — y
la traza viva lee mejor. Revertido sin commit. SCL 2 no tiene toma en el barrido de píxeles, así que no se pudo
mirar; queda anotado, no tomado.

**Lo que sí gastó bytes en esta fase** (`9dc81da3`, run 49346336604): la página RETRIG usa el dibujo que ya existía
para ese reloj, `tech_retrig()` de ui_tech.c (cuatro rampas que reinician en cada nota, la palabra RESTARTS AT EVERY
NOTE y su insignia). Estaba en el árbol e inalcanzable desde que la página pasó a las tarjetas; ahora se llama por su
nombre, y la tarjeta del intento anterior queda de respaldo para un motor cuya ranura no sea ese reloj.

| | `graph (the pages)` | imagen |
|---|---:|---:|
| antes | 116 850 | 577 196 |
| después | **116 872** | **577 196** |

Coste: **+22 B**. Margen del módulo: **128 B** de 117 000. Píxeles (HOST): de los 149 frames de EDIT cambia sólo
RETRIG (`EDIT_3_4`); las otras cinco páginas no se mueven. Se miró la imagen: `RESTARTS AT EVERY NOTE`, las cuatro
rampas y la insignia NOTE.
## 10. Quinto y sexto intento: el anillo (0 B) y la tarjeta que sobraba (-336 B)

**Anillo, cero.** `gw_ring` y `gw_ring_semi` comparten el recorrido de 24 pasos sobre `GW_RING` y el punto medio;
solo cambia que trozo sale y con que funcion de linea. Se unificaron en `gw_ring_x(..., dotted, back, line)` con
`back = -1` para la corona entera y macros para los tres nombres. Pixeles: 149 frames de EDIT y once pantallas de
HOST (home, home_idle, presets, mixer, song, edit_analog, edit_digital, drum, motion, page_flash_home, dly) byte a
byte identicos. **Medido: 116 872 -> 116 872, cero** (run 49350926816). Quitar un recorrido no paga anadir la prueba
de la mitad. Revertido en `16f270d8`.

**La tarjeta, en cambio, sobraba.** La pagina RETRIG la tiene un solo motor (LOFI, el frame `EDIT_3_4` del barrido) y
su dibujo es `tech_retrig()`. La tarjeta de una ranura era respaldo de una pagina que ese motor no tiene, asi que se
borro: la pagina queda como una llamada al dibujo real.

| | `graph (the pages)` | imagen |
|---|---:|---:|
| antes | 116 872 | 577 196 |
| despues | **116 536** | **576 860** |

Coste: **-336 B** (run 49353208067, verde, `ca10f9cd`). **Margen del modulo: 464 B** de 117 000; el primer numero de
la fase 2 (150-400 B por grafico) que vuelve a estar cubierto.

Pixeles (HOST): los 149 frames de EDIT no cambian; la tarjeta no se veia en ningun frame.
## 11. `ui (the rest)`: dos intentos, ninguno ahorró

Margen de partida: **130 068 B de 132 800, 2 732 B libres**. Técnica: buscar funciones casi iguales por similitud
de cuerpos en los archivos del módulo (`ui*`, `editor*`, `gfx.c`, `icons.c`, `lcd.c`, `announce.c`, `favorites.c`,
`menu_items.c`), y tablas de datos idénticas.

| intento | cambio | run | `ui (the rest)` | quedó |
|---|---|---:|---:|---|
| 1 | `cv_text_fit`, `cv_text_fit_bold` y `cv_free_text` en un cuerpo con la palabra de flags y el peso; tres macros | 49358079042 | 130 068 → **130 126** (+58) | no |
| 2 | `grid_leds` y `grid_beats` en `grid_mask(beats)`; dos macros | 49361817430 | 130 068 → **130 378** (+310) | no |

Los dos cuestan bytes. La causa es la misma en los dos casos: estas funciones ya son pequeñas y el compilador comparte
lo que comparten (el prólogo, la llamada a `cv_text_flags`); lo que añade el cuerpo único —dos argumentos más en cada
llamada, una bandera que hay que probar dentro del recorrido, registros vivos— pesa más que la segunda copia. En el
primer intento el gate de margen se puso rojo (un módulo no crece sin `--allow-growth`), que es lo que debe hacer.

Barridos sin resultado: tablas de inicialización idénticas en el módulo (0 grupos), y funciones exportadas sin
llamadas desde el firmware (sólo `ui_tap`, que vive para `tests/capture_home_pokes.c` y `particle_bounds_test.py`;
sacarla sería cambiar una prueba, no ahorrar).

Estado final: **`ui (the rest)` 130 068 / 132 800 → 2 732 B libres**, sin cambio; `graph (the pages)` 116 536 / 117 000
→ 464 B libres. Los dos módulos de la fase 2 tienen margen; el de `ui` nunca estuvo en riesgo y estos dos intentos
muestran que su margen no se compra con fusiones.
## 12. La mejora más valiosa de las páginas de EDIT: devolverles el dibujo del motor (`4bee5a7b`)

Al revisar las seis páginas que recibieron gráfico apareció un problema que valía más que cualquier retoque: **la
tabla `GR_TAB` se lee antes que las ramas por motor**, y EDIT 1, EDIT 2, CHARACTER y OP LEVEL estaban fijas a
`GR_BARS`. Por eso un motor que ya tenía su dibujo pintaba cuatro barras genéricas en su lugar. Comprobado en HOST,
con la imagen delante:

- ANALOG > OSC (EDIT 1): cuatro barras donde estaba el par de osciladores.
- VOICE > TONE (EDIT 2): cuatro barras donde estaban sus torres de formantes.
- FM6 > CHARACTER: cuatro barras donde está el gráfico del algoritmo.

**El cambio.** Las cuatro páginas vuelven a `GR_NONE`; la rama del motor contesta cuando puede y, si una página de
EDIT llega al final sin dibujo, pinta las tarjetas en vez de caer a la traza genérica (`pg->fam == FAM_EDIT`). La fila
de `GR_BARS` en la tabla se fue con el último uso.

Medido en el ELF de CI (run 49371947438, verde):

| | `graph (the pages)` | margen |
|---|---:|---:|
| antes | 116 536 | 464 B |
| después | **116 566** | **434 B** |

Coste: **+30 B**. `ui (the rest)` no se movió (130 068; 2 732 B libres).

Píxeles (HOST, 149 frames): cambian **50**, todos de EDIT 1 / EDIT 2 / CHARACTER / OP LEVEL. Mirados como imagen:
ANALOG OSC vuelve a la sierra con su cuerpo, VOICE TONE a las torres, FM6 CHARACTER al algoritmo. RETRIG sigue con
`tech_retrig` y SYNC con `graph_sync` en ANALOG.

**Lo que queda pendiente de esta revisión**, anotado y no hecho:

1. **Dos barras para un valor con signo.** Las tarjetas muestran la magnitud, así que DETUNE -20 y +20 dibujan lo
   mismo. Probé un bloque que cuelga bajo la regla del cero; el barrido no tiene ningún frame con valor negativo y mi
   prueba con DETUNE -20 no cambió el dibujo, así que no lo puedo afirmar: no se commitea. Hace falta una toma con un
   valor negativo en el arnés antes de tocarlo.
2. **FM6 > CHARACTER dibuja el algoritmo**, que no habla de TONE/FOLD. Es el comportamiento viejo y ahora vuelve a
   verse; arreglarlo pide una rama por página en ese motor.

## 13. La marca del motor en la cabecera de EDIT (2026-12-14)

La cabecera (240 x 16) no decía qué motor estaba en pantalla: el nombre vive en el pie, abajo, y en una página de
EDIT el dibujo tampoco dice de qué motor habla. Se añade una marca por motor: **el glifo que la UI ya tenía para
ese motor** (`icons.c engine_icon`: la sierra de ANALOG, los bits de LOFI, el círculo de PHASE, el parche de FM6) y
un **color que sale de la propia rampa térmica** (`heat_col(70 + (motor % 8) * 22)`), no de una tabla de colores
nueva: en GREY y MONO la rampa es neutra y la marca sigue leyéndose como el resto del instrumento.

Dónde: la celda **x 44..59**, medida sobre los frames, no elegida a ojo. La tinta de la cabecera es la almohadilla
de pista en 4..19, las celdas de carga en 37..39, el estado de reproducción en 76, el metrónomo en 90..101 y el BPM
en 106..133. El primer intento puso la marca en 112..127 y **tapaba el BPM** en la imagen; se vio en HOST y se
movió. Un mensaje empieza en 142 o más, así que la marca y el aviso no se tocan nunca.

Sólo en `FAM_EDIT` (`head_eng`), y el motor entra en el sello de la cabecera, no sólo en el dibujo.

Píxeles (HOST, `ui_render --editpages`, 149 frames): el recorte x 44..59, y 2..13 cambia en las cuatro pantallas
miradas (ANALOG, PHASE, LOFI, FM6) y ningún otro punto del frame cambia. Clase de evidencia: HOST x86.

Medido en el ELF de CI (`target build` del commit `8f4ffc6a`, run 49401840131, verde):

| | antes (v3.4.30) | después (`8f4ffc6a`) | Δ |
|---|---:|---:|---:|
| `ui (the rest)` | 130 276 | **130 472** | **+196** |
| `graph (the pages)` | 116 578 | 116 578 | 0 |
| imagen (XIP) | 577 092 | 577 300 | +208 |

Coste: **+196 B en `ui (the rest)`**, el módulo de la cabecera; `graph` no se mueve. Margen de `ui`: **2 328 B**
de 132 800.
