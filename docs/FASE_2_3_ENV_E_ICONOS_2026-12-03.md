# Fase 2/3 — la subida de ENV y los mini iconos de FX

## 1. El defecto de ENV, encontrado en el código

`firmware/src/ui_graph.c`, `qz_curve()`: el tramo casi vertical de la capa frontal usaba

    cv_line_a((px + sx) / 2, py < y ? py : y, (px + sx) / 2, y, ...);

En una subida `y < py`, así que el extremo superior era `y` y el inferior también `y`: **longitud cero**. La
subida del ataque no se pintaba; sólo el suelo iluminado (`gl0..gl2`), tres filas por muestra, quedaba en pantalla.
De ahí el informe del dueño ("con ATTACK bajo el lado izquierdo es prácticamente invisible") y el desvío de
`--env` (7..9 px: el punto del ataque no tenía curva cerca).

Se sustituye por el mismo trazo de 2 px que el resto de segmentos (`cv_line_t(px, py, sx, y, ink, 2)`):
continuo a cualquier pendiente y válido subiendo o bajando. Afecta a todo lo que use `qz_curve` con un tramo
empinado (ENV, LFO, MORPH, espectros), que es exactamente lo que pedía el punto 4 del encargo.

Medido: `--env` 19/19, peor desvío 2 px (antes 7..9 y FAILED). Volcados `QG_DUMP_ENV` en GREY, MONO, PAPER,
NIGHT, QUANTUM, ORGANIC, MINIMAL, NORDIC, CYBERPUNK con ATK 0.

## 2. Mini iconos

Ocho etiquetas de tarjeta de FX caían en la ficha genérica. Ahora:

| etiqueta | páginas | icono |
|---|---|---|
| WIDE | DLY 2, REVERB 2 | `ICON_X_MWIDE` (campo estéreo) |
| STEREO | CHORUS | `ICON_X_MWIDE` |
| FILT | REVERB 2 | `ICON_CUTOFF` |
| PRE | REVERB | `ICON_TIME` |
| PING | DLY 3 | `ICON_PAN` |
| SPRAY | DLY 2 | `ICON_GRAIN` |
| CLIP / PUNCH / DUCK | MASTER | `ICON_DIST` / `ICON_ATTACK` / `ICON_LEVEL` |

Las tarjetas de M-WIDE ya movían su chispa con el valor real (`fx_own_icon`); las nuevas no añaden animación
propia: se mueven con su parámetro y quedan quietas cuando el parámetro no se mueve, que es la regla de la fase.

## 3. Pruebas

- `ui_render --env` (19 medidas: 2 pistas x 3 ADSR x 3 etapas + HOME y vuelta): verde, peor 2 px.
- `ui_render --fxicons`, `--fxanim`: verdes.
- `ui_pixels.py`: 3 481 fotogramas idénticos.
- Suite de `ui_render`: 0 hallazgos de lint, 0 tintas sobre su propio color, alineación 0 px.
- Presupuesto: imagen 580 064 B (4 242 libres), código 466 156 B, constantes 109 116 B, RAM 94 048 B.

## 4. Lo que no quedó automatizado, y por qué

La puerta por paleta de la subida (¿tiene tinta cada fila del primer tramo?) se intentó con ancla en el pico, con
la línea de caída del punto y con el modo de cada fila. Las pieles que traman la traza y el suelo con los mismos
dos tonos (NEBULA, PLASMA, RETRO, ORGANIC, MINIMAL) no se pueden separar por color, y las que cambian la altura
del panel (MINIMAL, RETRO) rompen un ancla fija. Se dejó como **volcado reproducible** (`QG_DUMP_ENV`,
`QG_DUMP_VOICE`, `QG_DUMP_STYLE`) y la regresión la cubre `--env`, que sí falla si la subida desaparece.
