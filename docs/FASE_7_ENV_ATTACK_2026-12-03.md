# FASE 7 (2026-12-03) — El ataque del ENV, legible en su propio suelo

Versión `v2.42.21`. Evidencia: **render del host** (`tests/ui_render`, 217 pantallas × 22 paletas) y **build AC791N**.
Ninguna captura es de una unidad FM-1.

## El defecto, con su causa

ENV 1/3 con ATK 1 ms se dibujaba como una **arista vertical de una muestra**: el eje x de esta página es un boceto en
píxeles, no una escala de segundos (`a` iba de 4 a 54 px, `r` de 6 a 66 para los mismos dos knobs), y con `a = 4` la
subida, el pip de su pico y la etiqueta `ATK` caían en las mismas cuatro columnas. La etiqueta `DEC` se suprimía por
falta de sitio y el tercio izquierdo del panel se leía vacío.

## El arreglo

El ataque conserva un **suelo de 12 px** (`a = 12 + p·42/127`, de 12 a 54): el ancho que su propia etiqueta necesita
—tres glifos de `AF_S`— y el mínimo para que la subida sea una pendiente que el ojo sigue. El resto del boceto no
cambia y el knob sigue moviendo el ataque de punta a punta.

![ENV 1/3 con ATK 1 ms](img/fase7_env_attack.png)

## Medido

- `ui_render`: **0 hallazgos de lint**, **0 alineaciones** fuera en 4 261 327 medidas. 264 textos libres elididos
  (3 distintos), 0 tintas sobre su propio color, 8 píxeles GREY/MONO fuera de gris neutro (los mismos de antes).
- Base de píxeles regrabada: cambian las pantallas ENV y ENV CURVE en las 22 paletas y los dos tamaños de texto, que
  es exactamente el alcance del cambio; `0 gone, 0 new`.
- XIP e imagen: los del build de `v2.42.21` (CHANGELOG). El cambio es una constante, no código nuevo: **0 B** de
  diferencia salvo alineación.

## Lo que NO entra en esta entrega

- **Echo Field** (tercera pantalla de DELAY), el rebote elástico de los emblemas grandes, la auditoría de REVERB…
  FX LATCH y el resto de los puntos 2 a 6 de la fase: sin margen de XIP (830 B de aire, y una pantalla de motor mide
  1 026–1 084 B según los símbolos del ELF).
- **El POP de encendido**: no se instrumentó ni se corrigió aquí, y no se probó en hardware real. Sigue pendiente con
  la clase de evidencia que le corresponde.
