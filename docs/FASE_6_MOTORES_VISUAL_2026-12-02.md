# FASE 6 (2026-12-02) — volumen en las páginas de ADDITIVE y WHEEL

Versión `v2.42.16`. Clase de la evidencia: **render del host** (`tests/ui_render`, 217 pantallas × 22 paletas) y
**build AC791N**; ninguna captura es de una unidad FM-1. Las dos imágenes de este documento son los PPM que
escribe esa barrida, ampliados ×3 con vecino más cercano.

## Lo que se hizo

El sistema de profundidad que ya usan ENV, ADSR y las páginas FX (`qz_set`/`qz_curve`, relieve con luz arriba y
sombra abajo) se aplicó donde hoy había un trazo plano y la lectura ganaba con volumen — sin repetirlo mecánicamente:

| página | antes | ahora |
| --- | --- | --- |
| ADDITIVE > TONE | la respuesta del filtro, un trazo de 2 px | cresta iluminada + cinta de cinco filas con dos mezclas bajo ella |
| WHEEL > TONE | el decaimiento de PERC, una columna por píxel en una sola mezcla | cresta iluminada que se apaga, cuerpo en dos bandas y pie en el eje |

![ADDITIVE > TONE](img/fase6_add_tone.png)
![WHEEL > TONE](img/fase6_wheel_tone.png)

**Lo que se probó y se corrigió en el mismo turno.** El primer corte rellenaba *todo* el área bajo la respuesta del
filtro: en el render se vio una losa oliva que se comía los ocho parciales dibujados dentro. Se cambió a una cinta
de cinco filas bajo la cresta (dos mezclas hacia el panel): el volumen se lee en el borde, el interior queda
transparente y el espectro conserva su contraste. Es la razón de que el resultado final no sea el primero.

## Lo que NO se tocó, y por qué

- **ADDITIVE > PARTIAL** y **WHEEL > BARS** ya tienen relieve por columna (`ag_col`), tope iluminado y sombra: no se
  les añadió una segunda capa de profundidad que solo habría duplicado el efecto.
- **WHEEL > CHAR** dibuja los lóbulos de LEAK, la rueda de ROTOR+ y la barra de P.DCY: la jerarquía ya es la del
  resto, y su problema no era plano sino densidad.
- **Voice Monitor / Modulation Flow / Spectral Motion / Track Activity / Parameter Motion** (punto 4 del pedido):
  evaluados, no entran en esta entrega. Un monitor de doce voces necesita leer `V(t,i).stage` en el render de forma
  estable y un sitio en HOME donde no compita con los medidores de pista; y con XIP **por debajo de su suelo** cada
  gráfico nuevo se paga de margen que hoy no existe. Quedan como candidatos de la fase siguiente, empezando por
  reutilizar `cv_trk`/`ag_col` en vez de geometría nueva.
- **HOME y Visualizer**: sin cambios en esta fase.

## Medido

`ui_render`: 0 hallazgos de lint, 0 alineaciones fuera en 4 261 327 medidas, 21 fotogramas cambiados (las dos
páginas por paleta y el splash por la versión); base regrabada (3 465). `ui_pixels` idéntico tras la regrabación.
Imagen **582 620 B de 584 306** (XIP **1 686 B libres**: 362 por debajo del suelo de 2 048; v2.42.15 dejaba 1 846,
así que estas dos páginas costan 160 B), RAM 93 020 de 98 304 (5 284 libres), pool 10 016, lowbuf 2 572.

El código nuevo movió el final de XIP y `tools/build.py` volvió a medir el alcance del código en RAM por debajo de
8 KiB; `RAMTEXT` sube otros 256 B (`0x01C73AA0` → `0x01C73BA0`, longitud `0x2D60` → `0x2C60`) y la banda de guarda
sigue en `0x01C76800`. El suelo de XIP sigue sin cumplirse: se dice, no se mueve.
