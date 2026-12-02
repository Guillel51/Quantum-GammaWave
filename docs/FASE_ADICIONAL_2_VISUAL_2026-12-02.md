# FASE ADICIONAL 2 — renovación visual de FX, mini iconos y gráficos

`v2.42.2` sobre `v2.42.1`. Un bump incremental: no se abre la 3.0 y no se toca ningún dato, preset, proyecto ni
parámetro. Todo lo que sigue se midió con el render real del firmware (`tests/ui_render.c`, el mismo código de
dibujo que corre en el aparato), no con maquetas.

## Lo que cambió, pantalla por pantalla

### 1. FX-Master: las letras y los VU

`graph_master()` (`firmware/src/ui_graph.c`) dibujaba `L` y `R` con `AF_S` — 9 px de mayúscula — a `y + 1` al lado de
una barra de 8 px. Las letras eran dos filas más altas que el medidor que nombran y estaban fuera de su centro.

- Las letras son ahora un par dibujado a mano de **4 × 7 px** (`vu_letter()`), en las filas propias de la barra y
  centradas en ella: más pequeñas, sin meter una segunda fuente en Flash.
- Los VU bajan: `VU_Y0` 70 → **74**, y la barra pasa de 8 a **7 px** (`VU_H`). El par queda en las filas 74..88 y
  deja aire bajo las tarjetas.
- La separación letra/barra es de 3 px (`VU_X0 + VU_W + 3`), y la letra arranca en la fila de la barra, no una más
  abajo.

Medido: el pase de alineación del sweep mide **4 259 224** posiciones en 73 sitios y da **0 desviaciones ≥ 1 px**
(incluye las nuevas letras).

### 2. DELAY / DELAY RESONANCE: el emblema ya no choca

El emblema del tipo era una placa de **26 px** en la esquina inferior derecha del panel (`TK_X1 - 31, TK_Y1 - 30`), y
el túnel del delay se dibujaba hasta `TK_Y1 - 2`: el anillo exterior pasaba por debajo de la placa. Es el choque que
se reportó.

- La placa es de **22 px** (`TK_EMB`), con **3 px de margen** en las dos direcciones: `(TK_X1 - 25, TK_Y1 - 25)`.
- El túnel reserva esa esquina: `base = TK_Y1 - TK_EMB - 4` y `top = TK_Y0 + 10`. Los anillos conservan su centro y
  su número; son 4 filas más cortos y no tocan la placa.
- La geometría interna del emblema se reescalfó para 22 px. Con el espaciado viejo (`q = s - 8 - i*4`) los dos
  cuadros interiores quedaban en 3 × 3 y 2 × 2 y el "tren" del eco vivo no se veía; ahora son **16, 13, 10 y 7 px**
  y el repetidor encendido lleva además su pie en acento.
- REVERB (misma placa) la movió a la esquina **superior** derecha: la respuesta al impulso es más alta a la
  izquierda y decae hacia la derecha, así que la placa tapaba las últimas barras. Arriba a la derecha no hay tinta.

Medido (`ui_render --fxicons`): con el bus en silencio la placa es **0 px distintos** a lo largo de cinco frames en
las 22 paletas; con el bus sonando nada se mueve fuera de su caja; y al cambiar el repetidor vivo (`fx_dly_gen`)
la placa responde.

### 3. CHORUS: suelo, luz y cuentas

`graph_chorus()` era la única gráfica de FX dibujada sobre un fondo plano mientras las tarjetas de FX, FX > BUSES y
la pila de ENV se apoyan en el degradado de la consola.

- El panel estrena el mismo suelo por filas (`ux_ground_rows`), tenue: el teal no compite con las trazas.
- La traza delantera se apoya en un **suelo de tres filas** (30 / 14 / 6 % de su color mezclado en el fondo), el
  mismo recurso que la curva delantera de ENV: la onda se despega del suelo y las dos copias de atrás quedan en la
  distancia.
- Las cabezas de los taps dejan de ser cuadrados planos: **halo** de 9 px al 28 %, cuenta sólida de 5 px y una fila
  encendida arriba — luz, no cursor.
- Los tres taps, el desplazamiento por STEREO, la forma por TYPE y la velocidad por RATE siguen leyendo los mismos
  valores del DSP. `--fxanim` lo sigue midiendo: STEREO mueve **695 px**, TYPE **7 471 px**.

Se probó y se descartó una cinta rellena entre los tres taps: a DEPTH 71 % la cinta cubría casi toda la amplitud y
tapaba las trazas (lectura peor). Se quitó; el volumen se cuenta con el suelo y la luz, no con un bloque de color.

### 4. ENV: el trazo

El frente de la pila de ENV se une ahora columna a columna con el peso completo (100 %) en la fila de la curva, el
58 % en la fila de abajo para conservar los 2 px de grosor y un **42 % en la fila que se deja** cuando la curva
cambia de fila: el escalón de 1 px se ve como un degradado en la esquina, no como un diente. Es una fila más de
tinta en los cambios de fila y nada más; no se guarda estado ni se añade tabla.

Se intentó antes un trazo fraccionado (16/16 entre las dos filas): se midió y se descartó porque el píxel al 6 %
se pierde en el redondeo a RGB565 y la curva dejaba huecos — el propio banco de ENV lo habría tapado si se hubiera
dejado.

Medido (`ui_render --env`, sonda manual, no está en la suite): el punto de la envolvente sigue sobre la curva con el
mismo peor desvío que en `v2.42.1` (**9 px** en los release de la configuración "normal"), es decir, este cambio no
lo empeora; el desvío ya estaba y se declara abajo como pendiente.

### 5. Mini iconos de FX

- Los cuatro glifos de la página **FX** (DIST, CHORUS, DELAY, REVERB) eran los últimos que se dibujaban planos
  (`cv_icon_on`). Ahora usan `cv_icon_card`, el mismo primitivo con relieve, banda iluminada y chispa sobre el pie
  del glifo que ya tenían las tarjetas de todas las páginas de efecto. La chispa la mueve **el retorno de ese bus**
  (`icon_spark(lvl)`): un bus en silencio mantiene el frame que la caché ya tiene, y los cuatro se mueven solo
  cuando su efecto suena.
- La chispa respeta la paleta: donde no hay acento hacia el que calentar (MONO, `T_ACCENT == T_MID`) usa la propia
  tinta del glifo. Sin eso, el sweep encontró **6 píxeles verdes fuera de neutral** en `MONO/fx` — corregido, y el
  pase quedó en **0**.
- El resto de las páginas ya tenían la chispa por tarjeta (`param_icon_spark()`); no se tocaron.

## Lo que se midió (AC791N build, `build.sh --release 2.42.2`)

PENDIENTE: tabla de imagen / RAM / XIP de esta build.

## Verificación

| qué | resultado |
|---|---|
| `ui_render build/ui_new build/ui_slot` (216 pantallas × 22 paletas + barrido de páginas y valores) | **0 hallazgos de lint**, 0 tintas sobre su propio color, **0 píxeles GREY/MONO fuera de neutral**, 4 259 224 medidas de alineación con **0 desviaciones ≥ 1 px** |
| `ui_render --fxicons` | pasa: la placa del emblema responde al repetidor vivo, las tarjetas no se mueven de frame a frame en 22 paletas |
| `ui_render --fxanim` | pasa: STEREO/TYPE mueven el chorus, los medidores crecen con la señal, las chispas se mueven solo dentro de sus celdas |
| `ui_render --idle` | pasa: un frame sin cambios no reenvía nada al panel |
| `ui_render --bands` | pasa: el paso del ambiente escribe solo las filas que cambian |
| `tests/ui_pixels.py` | 3 449 frames; **220 cambiaron** con este trabajo (versión, emblema, VU, chorus, ENV, glifos de FX) y la base se rebasó en el mismo commit; después: **3 449 idénticos** |
| `ui_render --env` | **FAIL preexistente** (peor desvío 9 px, tag `v2.42.1` da el mismo número): sonda manual, fuera de la suite |

## Lo que queda pendiente (declarado, no hecho)

Este encargo pedía extender el 3D a morph/filtros, osciladores, modulación/LFO, espectros, secuenciador, escalas y
teclado, y un juego completo de mini iconos por efecto (phaser, flanger, shimmer, auto pan, slicer, M-wide, FX BUS,
FX LATCH). En este bump se ha hecho lo que se podía medir y verificar: FX-Master, el emblema de DELAY (el defecto
reportado), chorus, el trazo de ENV y los glifos de la página FX. **El resto no está hecho** y no se declara hecho:

- PHASER, FLANGER, SHIMMER, AUTO PAN, SLICER, M-WIDE y FX LATCH siguen con el glifo de tarjeta que ya tenían
  (relieve + chispa), sin un dibujo propio por efecto.
- El 3D de morph/filtros, osciladores, LFO, espectros, secuenciador y teclado no se ha tocado en esta fase.
- `--env` sigue con su desvío de 9 px en las etapas de release.
