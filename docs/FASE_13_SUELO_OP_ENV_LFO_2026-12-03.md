# FASE 1/3 (2026-12-03) — El suelo legible, aplicado a OP ENV y a LFO CURVE

Versión `v2.42.24`. Evidencia: **build AC791N** (mapa e imagen) y **render de host** (`tests/ui_render`, 218
pantallas × 22 paletas). Ninguna medida es de una unidad FM-1.

## El mismo defecto, en dos gráficas más

ENV 1/3 arregló el ataque con un suelo de 12 px: el eje de estas páginas es un boceto en píxeles, no una escala, y
con un knob en su extremo la forma se comprimía hasta desaparecer. El mismo patrón estaba en otras dos.

**OP ENV** dibujaba cada etapa con `FEGW(r) = 4 + (99−r)²·44/9801`: a RATE 99 la etapa medía **4 px**, así que su
cambio de nivel, su propia sombra y la columna del siguiente tramo caían en las mismas cuatro columnas y la gráfica
se leía como una arista vertical. Ahora el ancho mínimo es **12 px** (`12 + (99−r)²·36/9801`, 12..48): los cuatro
tramos siguen entrando en 216 px y la curva alcanza los mismos niveles con los mismos RATE.

![OP ENV con RATE 99 en todas las etapas](img/fase13_openv_floor.png)

**LFO CURVE** dibujaba la onda con el mismísimo coeficiente del DSP (`32767 / (1 + sl²/8)`). Con SLEW al máximo el
coeficiente cae a **16**: la onda se aplastaba sobre la línea central y la página quedaba en un trazo plano con un
punto encima. El dibujo deja de suavizar en **1/8** (coeficiente 4 096), que es el punto donde la forma todavía se
lee; el valor de CURVE que muestra la página sigue siendo el que corre el motor y el sonido no cambia — sólo el
suelo del boceto.

![LFO CURVE con SLEW al máximo](img/fase13_lfo_floor.png)

## Medido

| | antes (v2.42.23) | después (v2.42.24) | delta |
|---|---|---|---|
| Imagen en el slot | 581 972 | **581 988** | +16 |
| Libre | 2 334 | **2 318** | −16 |
| XIP código | 466 328 | 466 340 | **+12** |
| XIP constantes | 110 852 | 110 856 | +4 |
| Alcance de llamadas | 8 200 | **8 204** | +4 |
| RAMTEXT | 0x01C73EC0 / 0x2940 | 0x01C73ED0 / 0x2930 | 16 B arriba |
| RAM `.data+.bss` | 94 048 | 94 048 | 0 |

El código que añade el suelo es **12 B**, no una página: son dos expresiones, no geometría nueva. El alcance quedó
en 8 188 tras el cambio —cuatro bytes por debajo del suelo— y por eso `RAMTEXT` subió **16 B** con la longitud
bajando lo mismo; la banda de guarda en `0x01C76800` no se movió.

## Pruebas

- `ui_render`: **218 × 22**, 0 hallazgos de lint, 0 tintas sobre su propio color, 8 GREY/MONO (los de siempre);
  alineación **4 262 471 medidas, 0 fuera**.
- El arnés ahora fija los dos extremos que el defecto necesitaba: OP ENV con RATE 99 en las cuatro etapas y LFO con
  SLEW al máximo sobre una triangular, para que la base de píxeles pruebe el suelo en cada pasada.
- Base de píxeles regrabada; los fotogramas de ABOUT cambian por la versión.
