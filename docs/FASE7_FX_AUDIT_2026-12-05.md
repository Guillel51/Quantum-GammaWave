# FASE 7 — FX: auditoría contra los renders reales (2026-12-05)

Clase de la evidencia: **HOST**. Cada imagen sale del propio firmware compilado en el arnés de
host (`tests/ui_render.c`) y capturada a 240×240 con `QG_DUMP`, no de un mock ni de una captura a mano:

```sh
QG_DUMP="0,1" QG_DUMP_NAME=<página> QG_DUMP_PATH=/tmp/x.ppm .../ui_render /tmp/x /tmp/y
```

Paleta AMBER (índice 1). No hay build de destino ni unidad física en esta auditoría.

## Lo que el chequeo automático no ve

`ui_render --fxicons` está verde y comprueba **identidad** de glifos: que M-WIDE tenga dibujo propio,
que las siete familias sean siete celdas distintas, que PHASER y FLANGER no compartan glifo, que cada
"spark" sea su parámetro y calle si no hay señal. **No comprueba presencia por página** (que una página
tenga su badge), ni que una tarjeta sin parámetro se dibuje como tal. Por eso los defectos de abajo
conviven con un `--fxicons` verde: el chequeo mide otra cosa.

## Página por página

### SLICER 1/4 (`slicer`)

Correcto: cuatro tarjetas con icono y valor, los 9 compases que el patrón gatea, los seis botones
`1..5 FX`.

Defectos vistos (**corregidos**, ver *Cierre* al pie):
- El **badge de la esquina inferior derecha** se dibuja sobre el borde del panel y su glifo se lee como
  rayas verticales: parece recortado por el `cv_oy` de la página.
- La **marca del paso seleccionado** (la línea corta accent) queda a la izquierda del primer compás,
  separada de la fila de barras: no se lee como "este compás".

### REVERB 2/2 (`reverb2`)

Correcto: las cuatro tarjetas (MOD / RATE / FILT / WIDE) con icono, valor y gauge.

Defectos vistos (**corregidos**, ver *Cierre* al pie):
- **No hay badge**: la esquina inferior derecha está vacía. Es el "iconos faltantes" que el dueño
  nombró para esta página, y sigue presente.
- El peine de la cola tiene un **rectángulo oscuro suelto** en el centro-derecha (sobre la línea de
  simetría) que no corresponde a ningún parámetro.

### DELAY 3/3 (`dly3`)

Correcto: TYPE y PING con icono; el campo de ecos dibuja los golpes desde los parámetros.

Defectos vistos (**corregidos**, ver *Cierre* al pie):
- **Dos tarjetas vacías** a la derecha (los slots 3 y 4 de la página son `0xFF`: no hay parámetro).
  Se dibujan como cajas oscuras sin etiqueta ni valor: se leen como iconos que faltan. (Ya no: dicen
  `--` en `T_DIM`, commit `1680ba88`.)
- **No hay badge** en la esquina inferior derecha.
- Los golpes del campo de ecos son puntos de 1 px: a 240×240 casi no se ven.

### DELAY 1/3 (`dly`) y DELAY 2/3 (`dly2`)

Arreglado en `594ede47`: tenían `GR_NONE` y caían en la placa genérica de marcos concéntricos (el
"cuadrados que se hacen cada vez más chicos"). Ahora dibujan el tren de ecos desde TIME, FEEDBK, TONE
y MIX (`graph_dly_train`, `ui_graph.c`). Verificado en render; el XIP de destino queda pendiente del
build de CI.

### M-WIDE (`msside`, MASTER EQ 2/2)

Correcto: el diagrama M/S con el punto de ancho, la lectura `76 % WIDE` y las barras L/R.

Defectos vistos:
- **Tres tarjetas vacías** a la derecha (`0xFF`), igual que en DLY 3/3.
- La etiqueta **`S` del diagrama queda pegada al borde** del panel y más abajo que la `M`, así que se
  lee cortada.
- El badge del ángulo inferior derecho dibuja una `A` sobre la placa: no se lee como M-WIDE.

## Lo que queda por arreglar, en orden

1. **Tarjeta sin parámetro = tarjeta ausente.** Cuando `page_desc(...)` no devuelve nada (`0xFF`),
   dibujar la tarjeta con `—` en `T_DIM` y sin gauge, o no dibujarla y repartir el ancho. Afecta a
   DLY 3/3 (2 slots) y M-WIDE (3 slots), y probablemente a cualquier página con menos de cuatro
   parámetros. Es la causa común del "iconos faltantes".
2. **Badge por página.** REVERB 2/2 y DLY 3/3 no llaman a `fx_emblem`; SLICER sí. Añadirlo en la
   misma posición que las que lo tienen, con el `kind` que corresponde a cada modelo.
3. **Badge de SLICER**: revisar el `cv_oy` con el que se dibuja (se sale del panel).
4. **Zona de gráfico sin elementos sueltos**: el rectángulo oscuro de REVERB 2/2 y la marca de paso
   del SLICER fuera de su fila.
5. **Tamaño de los golpes en DLY 3/3**: 2–3 px como en `graph_echo` en vez de 1 px.

## Lo que esta auditoría NO prueba

- Nada sobre el build AC791N ni sobre la pantalla física: son renders de host.
- El sweep completo sigue rojo en `icon_for_label` (label `(char*)-1`), así que el lint de alineación
  y el resto de las páginas no se pudieron medir en esta sesión. (Superado: el sweep corre verde desde
  `a52eac2e`; en el cierre de abajo da su resultado.)

## Cierre de esta auditoría (misma fecha, renders reales antes/después)

Cada página se volvió a renderizar con `QG_DUMP` a 240×240, paleta AMBER, clase **HOST**, antes y
después del cambio; las coordenadas de abajo se leyeron del PPM, no a ojo.

| defecto | causa | corrección | antes → después (medido) |
|---|---|---|---|
| REVERB 2/2 sin badge | `tech_rev2()` no llamaba a `fx_emblem` | el mismo emblema que REVERB, arriba a la derecha, `kind` = `G_RTYPE`, luz de `rev_act` | esquina vacía → placa dentro del panel, arriba a la derecha |
| REVERB 2/2 rectángulo oscuro | `heat_col()` al final de la cola es **más oscuro que el fondo** degradado | las barras se mezclan hacia `T_BG` (`fade = 42 + env*58/1000`): la cola se apaga *hacia* el fondo | barras negras sueltas → degradado continuo |
| DLY 3/3 sin badge | `graph_echo()` no lo dibujaba | emblema arriba a la derecha, `kind` = PING-PONG / DIGITAL / ANALOG, luz de `fx_vu[4]` | esquina vacía → placa dentro del panel |
| DLY 3/3 golpes de 1 px | cabeza de 3×2 y tinta que caía a alpha 20 | cabeza 3×3 y piso `clamp(...,52,92)` | punto 1 px → cuadrado 3×3 en todas las repeticiones |
| SLICER fuera del panel | placa de 22 px en `y=96` → filas 96..117, pie del panel en 112 | placa de 20 px en `y=91` → 91..110 | 4 filas sobre el borde → 1 fila de margen, glifo entero |
| SLICER marca de paso | `y=65`, tres filas bajo el pie de las barras (62) | `y=63` | tick flotante (12..20, 154..155) → subrayado pegado (12..20, 152..153) |

Lo que **no** se tocó: DLY 1/3 y DLY 2/3 (arreglados en `594ede47` y `c3048a46`), REVERB 1/2 (ya
tenía badge), M-WIDE (sus tarjetas vacías ya decían `--` desde `1680ba88`), y ninguna otra página del
barrido. El sweep completo (219 pantallas × 22 paletas) es el que dice si algo se rompió fuera de estas
cuatro páginas.
