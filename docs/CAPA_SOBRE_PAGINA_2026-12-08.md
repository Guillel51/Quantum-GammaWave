# La capa sobre la página: composición y su coste de render (2026-12-08)

Hoy, mientras una capa está abierta, **la página desaparece**. Este documento plantea cómo componer el mapa
*encima* de la página sin perder nada de lo visual, y da el coste de render medido/countable **antes** de
adoptarlo. No se adoptó: el árbol no cambia en este commit.

## 1. Dónde se pierde la página

`firmware/src/ui_draw.c`, rama de capa en `ui_draw_page()` (≈2300):

```c
if (ui.layer || mac_latch) {
    ...
    if (ui.force) draw_frame();   /* solo bandas: la banda del gráfico se rellena con BG */
    draw_head();
    draw_layer();                 /* ui_layer.c: cv_begin(240, H_GRAPH, T_BG) + el mapa + cv_blit */
```

- `draw_frame()` (ui_draw.c ≈452) rellena los huecos entre bandas con `T_BG`; **no** dibuja el gráfico.
- El gráfico de la página (`draw_graph()`/`draw_columns()` de `ui_draw.c`/`ui_graph.c`) sólo se llama en la rama
  normal, la que la capa salta.
- `draw_layer()` (`ui_layer.c` 1551) empieza con `cv_begin(240, H_GRAPH, T_BG)` y pinta una **placa opaca**:
  `cv_rrect(3, 0, 234, H_GRAPH, 5, T_SURF, T_BG)` (línea 1605) — 28 548 px de `T_SURF` que tapan toda la banda.
  La única excepción es `LAYER_FX`, que no lleva placa (`cv_bg = T_BG`, `cv_scroll = 1`, `layer_fx()`).

Es decir: no es que el mapa sustituya al gráfico "por diseño"; es que la banda se pinta desde cero con una
placa opaca y el gráfico nunca se llama.

## 2. La composición propuesta

Tres piezas, en este orden, dentro de la banda del gráfico (`Y_GRAPH .. Y_GRAPH + H_GRAPH` = 240 × 122):

1. **La página primero.** En la rama de capa, antes de `draw_layer()`, dibujar el gráfico de la página con el
   mismo truco que ya usa `layer_cards()` para las tarjetas: guardar `ui.home`/`ui.page`, poner los de la
   página que corresponde a la familia de la capa (`page_first(LAYERS[l].fam)`), llamar al dibujo de la banda y
   restaurar. Eso deja ahí el suelo, la rejilla, la polilínea y las partículas — lo que el propietario pide ver.
2. **La placa como *scrim* tramado, no opaca.** La placa pasa de `cv_rrect(..., T_SURF, T_BG)` a un relleno por
   filas: `T_SURF` en 2 de cada 4 filas (50 % de cobertura) o en 3 de 4 (75 %). El texto del mapa se sigue
   leyendo sobre el 50–75 % y la página se ve por las filas libres. Las **tintas** del mapa (los rangos de las
   capas, el polvo, las etiquetas, el pie) se dibujan después, con su alpha de siempre: nada de eso se trama.
3. **Borde y pie intactos.** Los cuatro filos de la placa (`ui_layer.c` 1609-1612) y el `cv_blit(0, Y_GRAPH)`
   no cambian.

`LAYER_FX` queda fuera de esta composición en la primera vuelta: no tiene placa ni banda propia de página (su
mapa es un bitmap en `cv_scroll`), así que componerlo exige otra cuenta y no se mezcla con esta.

## 3. El coste, en píxeles exactos

La banda es 240 × 122 = **29 280 px**. Lo que hoy se pinta en ella, contado del código:

| pieza | px |
|---|---|
| placa opaca (234 × 122, menos esquinas) | 28 548 |
| filos (2 × 228 + 2 × 112) | 680 |
| tintas de las capas (6 capas × 81 muestras, `cv_line_t` de 2 px) | ≈ 1 000 |
| polvo y etiquetas del mapa | ≈ 600 |
| **total hoy** | **≈ 30 800** |

Lo que añade y lo que quita la composición:

| cambio | px |
|---|---|
| **+** el gráfico de la página en la banda: suelo (`ux_ground_ramp` 232 × 44) | +10 208 |
| **+** su polilínea (218 segmentos de 2 px) y sus rects | +≈ 900 |
| **−** la placa deja de ser opaca: 50 % de filas | **−14 274** |
| **−** idem al 75 % | −7 137 |
| **neto al 50 %** | **≈ −3 200 px** |
| **neto al 75 %** | **≈ +3 900 px** |

**El resultado importante: tramada al 50 %, la composición pinta *menos* píxeles que la placa opaca de hoy**
(−3 200 px, un 10 % menos), porque el relleno que se quita es más grande que el gráfico que se añade. Al 75 %
cuesta unos 3 900 px más (+13 %). Lo único que se suma en ambos casos es una pasada de polilínea
(+218 `cv_line_t` de 2 px, ≈ 436 px de tinta) y una rampa que ya está cacheada (`ramps rebuilt per frame: 0`).

Medido en el barrido de host (`build/ui_new/report.txt`), la banda del gráfico de una página se redibuja en
**156 µs** de host (fila `roll_chords: el panel redibujado 156.2 us`); un cuadro sin fuerza cuesta 2,5 µs. El
coste de la capa no está en esa tabla — hay que añadirlo al barrido para tener su fila.

## 4. Antes de adoptarla: lo que hay que medir y lo que hay que mirar

1. **Medir con el barrido**, no estimar: implementar la composición, correr
   `build/host/ui_render build/ui_new build/ui_slot` y comparar en `report.txt` las filas de las pantallas de
   capa (`px filled`, `px visited`, `us`) contra las de hoy, en 50 % y en 75 %.
2. **Contraste del texto del mapa sobre el gráfico**: el lint de alineación no mide contraste; hay que mirar
   las capturas de `GLO`, `SCL`, `SAVE`, `REC` y `MACRO` en GAMMA y en MONO (donde el scrim tiene que ser
   neutro: `ux.mono` ya desvía el polvo).
3. **La firma de la banda**: la capa tiene su propia `ui.layer_sig`; si la página se dibuja debajo, la firma
   tiene que incluir la de la página (o forzar el redibujo cuando cambie el valor que mueve su gráfico), o el
   gráfico de debajo se queda congelado mientras el mapa se anima.
4. **El coste en el AC791N** no es el del host: el reloj de la banda lo pone el blit de 240 × 122 px RGB565. La
   composición no añade blits, sólo relleno y una polilínea, y el punto 1 es lo que lo confirma o lo desmiente.

## 5. Lo que este documento no hace

- No cambia el firmware: ni `ui_draw.c` ni `ui_layer.c` se tocaron, y `tests/ui_pixels.txt` no se movió.
- No hay medición del AC791N de esta composición (no está implementada); la cuenta de píxeles es exacta y sale
  del código, la de tiempo es de host y está citada con su clase.
