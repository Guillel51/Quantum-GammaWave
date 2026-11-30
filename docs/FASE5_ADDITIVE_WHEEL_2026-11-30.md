# FASE 5/9 — ADDITIVE y WHEEL: las tres páginas de cada motor

Fecha: 2026-11-30 · Rama: `main` · Base: FASE 4/9 (`6f22aaa0`)

Esta fase rediseña las páginas 1, 2 y CHARACTER de los dos motores aditivos y de ruedas fónicas. El criterio con
el que se juzgó cada dibujo fue uno: **¿el gráfico muestra un número que el DSP usa, y se mueve cuando ese número
se mueve?** Todo lo que no cumplía eso se fue. Ninguna página se quedó con un control que no llegue al motor.

Capturas: `docs/captures/fase5/` (paleta QUANTUM, 240 × 240, del barrido real de `tests/ui_render`).

## 1. Lo que estaba mal

- **Las dos páginas de motor compartían un solo dibujo.** `graph_additive` y `graph_wheel` pintaban lo mismo en
  EDIT 1, EDIT 2 y CHARACTER; el `id[0]` de la página no cambiaba nada.
- **El panel estaba desplazado 14 px** (`cv_oy` no nulo en estos dos dispatchers): la fila inferior de cualquier
  gráfico caía fuera del panel. Eso es lo que cortaba los textos de abajo en las capturas anteriores.
- **Los gráficos leían estado que todavía no existe.** Las torres de WHEEL se dibujaban desde `drw_t[].g`, que el
  bloque rellena; con la página abierta y el motor parado, `g` es todo ceros y las nueve torres salían de 3 px con
  el registro en FULL. Lo mismo el espectro de ADDITIVE (`ad_partial()` sobre `ad_t[].g`) y la envolvente de PERC
  (`T->plev`/`T->pdec`).
- **Los importes de los tres grupos de WHEEL** (`SUB`, `BODY`, `TOP`) se alineaban a la derecha del corchete del
  grupo y se montaban sobre la etiqueta del grupo siguiente.
- **Solapes con la línea del grupo**: el renglón de los pies de registro caía bajo el corchete y se leía tachado.

## 2. La regla: una sola ley para el sonido y para el dibujo

El arreglo de fondo no es dibujar más, es **no tener dos implementaciones**. Tres funciones del motor se
extrajeron para que el bloque y la página llamen a la misma:

| función | dónde | qué comparte |
| --- | --- | --- |
| `ad_shape(p, part, pr, g)` | `eng_additive.c` (`ad_block` + `ad_gains`) | perfiles, TILT, RULE, DRAW y la normalización a 32767 |
| `drw_bars(p, g)` | `eng_wheel.c` (`wheel_block`) | registro, los tres offsets, PERC −3 dB, LEAK y la normalización |
| `drw_perc(p, …)` | `eng_wheel.c` (`wheel_block`) | el barrido de PERC, su nivel, su caída y CLICK |

`ad_block` conserva lo único que es del bloque (el paseo de EVOLVE sobre el espectro) y llama a `ad_shape` con la
posición ya desplazada; `ad_gains` la llama con la posición del parámetro. `wheel_block` llama a `drw_bars` y a
`drw_perc` y guarda el resultado en `drw_t[]`, como antes. La página usa las mismas funciones: **no puede dibujar
un nivel que el motor no toque**, y se ve bien antes del primer bloque porque no depende de estado de voz.

**Los 320 renders dorados siguen idénticos** (`tests/golden.txt`, 0 cambiados): la extracción es aritmética, no un
cambio de sonido.

## 3. ADDITIVE

### 3.1 PARTIAL — el espectro en frecuencia, no en octavas

El eje horizontal es **logarítmico en frecuencia** y cada parcial se coloca en el sitio que le toca según su ratio
real (`rq[k] = (k+1)·1024 + ((k+1)²−1)·STRETCH·48/127`), no en una rejilla de ocho columnas iguales. Con STRETCH
en 0 el 8.º parcial cae en `8x`; subiéndolo se ve salir de la octava, que es exactamente lo que hace el motor. Las
marcas `2x 4x 8x` son la regla armónica de referencia.

Cada parcial es una columna con su cara y su sombra (`ag_col`), y **detrás** va el mismo espectro después de
0,8 s de DECAY (`AG_DEC[]`, la tabla que el motor aplica por parcial con su propio peso `k+1`): se lee de un
vistazo qué parciales sobreviven al ataque. La línea que une las crestas es la forma armónica actual. TILT dibuja
la recta de su ley (`1 + TILT·k/32`) sobre las ocho. La columna del parcial que se está editando va en acento.

### 3.2 TONE — el espectro contra el filtro

Los ocho parciales se colocan sobre el eje del **filtro** (C4 en 345 de 1000, una octava en 110), y encima va la
respuesta del paso bajo de 2 polos que el motor corre (`tsvf_coef`, RES incluido): se ve qué parciales pasan y
cuáles quedan bajo la curva. El relleno del espectro se recorta contra la curva, así que CUT y RES se ven mover el
timbre y no solo un número. A la derecha, la **curva de transferencia de DRIVE** (la misma `softclip` que aplica el
motor) y la barra de SUB; abajo, CUT y RES en valor, y la nota a la que se lee el filtro.

### 3.3 CHAR — la ruta de EVOLVE y las dos capas de la regla

EVOLVE es un paseo lento por los perfiles; la página lo dibuja como **una ruta de ocho celdas**, cada una con su
perfil en miniatura y la celda donde está el paseo ahora marcada (la posición sale de `ad_t[].eph`, el mismo
contador que mueve el motor). Debajo, **RULE** en barras (el perfil generado que se mezcla, al nivel que el motor le
da) y **DRAW** en barras (los ocho niveles por parcial). Las tres cosas son los tres sumandos que hacen el espectro
final: perfil + regla + dibujo.

## 4. WHEEL

### 4.1 BARS — las nueve torres con escala de medidor

Las nueve barras son `drw_bars()`, el registro en FULL, SUB/BODY/TOP a cero y el dígito 8 en cada una. La altura va
por la **raíz de la amplitud** (`wh_hgt`), como un vúmetro: el motor reparte la suma entre las barras (en FULL cada
una toca 0,23 de la escala), así que una escala lineal dejaría las nueve torres casi planas y FULL no se
distinguiría de un registro vacío. La ley del motor no cambia; la escala del dibujo se dice en el comentario.

Debajo de cada torre va su pie (`16 5.3 8 4 2.7 2 1.6 1.3 1`), después el **corchete del grupo** con su importe en
una sola etiqueta centrada (`SUB +2`, `BODY −1`, `TOP`), y al pie la **forma de onda del registro** (la suma de las
nueve ruedas a sus ratios), que se mueve con los pies. La barra que PERC golpea (2ND → 4', 3RD → 2 2/3') lleva su
marca y su cola.

### 4.2 TONE — PERC en su eje de tiempo, CLICK, DRIVE y las dos ruedas

La envolvente de PERC se dibuja sobre **0,6 s** (el máximo de P.DCY) con `e^(−t/τ)`, `τ` el de `drw_perc`
(206 bloques = 0,15 s, o 0,6 s en 5TH/6TH): a 0,6 s de eje un τ corto ocupa un cuarto del ancho y la curva se ve
caer. El texto da los ms exactos. CLICK son nueve barras de su nivel (`p[P_E5]·180`, el del bloque). DRIVE repite
la ley `6/(2+g)·tanh(g·x/2)` que aplica la voz. Las **dos ruedas** giran con su fase real (`drw_t[].rph[]`), a la
velocidad que dice ROTOR, y la palabra de velocidad (SLOW/MED/FAST) se lee debajo.

### 4.3 CHAR — LEAK como lóbulos, ROTOR+ como anillo, P.DCY como cinta

Las torres son las mismas `drw_bars()` con LEAK aplicado, y el crosstalk que LEAK mete en cada barra se dibuja como
**dos lóbulos laterales** del tamaño que le toca a esa barra (lo que el vecino le aporta). ROTOR+ es un **anillo de
16 segmentos** que se llena con el multiplicador (1× … 4×, el término `ra` de `drw_rotor`). P.DCY es una barra con
sus marcas de 0,25 s y 0,6 s y los ms a la derecha.

## 5. Diseño compartido

- **Profundidad**: las columnas y las torres llevan cara y sombra propias (`ag_col`); las celdas del fondo son
  rectángulos, no `cv_rrect` — el lint marca cada etiqueta vecina como derrame cuando toca una esquina redondeada.
- **Animación solo cuando hay algo que animar**: la firma del gráfico (`graph_signature`) hashea `ad_t[].eph` en
  ADDITIVE y `drw_t[].rph[0..1]` + `g[0..8]` en WHEEL. Parado y sin EVOLVE, la página no se repinta; girando las
  ruedas, se repinta con la fase real y no con un reloj de UI.
- **Sin decoración**: cada color, cada barra y cada marca salen de un parámetro o de estado del DSP. Las capturas
  se sacaron con el motor parado a propósito: si el dibujo necesitara una nota sonando para parecer correcto, no
  sería un instrumento.

## 6. Pruebas

- `tests/ui_render.c`: **5 pantallas nuevas** — `add_partial`, `add_tone`, `add_char`, `wheel_tone`, `wheel_char` —
  sobre las 211 que ya había (216 en total), con `ADDITIVE`/`WHEEL` cargados por `set_engine_of` y los parámetros
  puestos a los valores de la captura. `edit_wheel` ya existía y ahora dibuja las torres de verdad.
  `S_MOCK_HOME` marca dónde empieza la rama de mocks: las pantallas nuevas van **antes**, si no `setup()` las manda
  a `mock_state()` y no llegan a dibujar su página (fue el primer defecto de esta fase: las cinco capturas salieron
  idénticas al último `env_curve`).
- Barrido: **216 pantallas × 22 paletas**, **0 hallazgos de lint**, 0 tintas sobre su propio color, 0 píxeles
  GREY/MONO fuera de gris, **4 261 800 mediciones de alineación en 73 lugares, 0 desvíos**.
- `tests/ui_pixels.txt` regenerado (`--update`): 3449 frames, y la puerta vuelve a dar *3449 frames identical*.
- Coste: `ui_render --idle` → **22 080 px escritos y 0 cambiados** en las escenas quietas (tope 33 000);
  `--regions` → el frame forzado 53 064 px, el cambio de pista 28 208, y el frame que deja contra un redibujo
  entero **0 px distintos**.
- `regress`: **320 renders, 0 cambiados**, 0 fallos de salud, 0 de voz/ruteo; el fallo de presupuesto de CPU del
  host es el mismo que ya existía en `6f22aaa0`.

## 7. Lo que no se pudo verificar

- **Nada de esto se vio en la FM-1 física.** Las capturas son del renderizador del emulador con las mismas
  primitivas (`gfx.c`) y las mismas paletas; el contraste real del panel, el ángulo de visión y el táctil siguen sin
  medirse.
- **Sin release**: `emcc`, `JIELI_TOOLCHAIN` y `AC79_SDK` siguen ausentes en este entorno, así que no hay `.fwsc`,
  WASM, mapa ni paquete que firmar. El tag más nuevo sigue siendo `v4.1.0`.
