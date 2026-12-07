# MINI FASE — FX: las tres páginas DELAY y la sección FX (v3.3.38)

Sesión del 2026-12-07 sobre `main` en `e9077093` (release v3.3.37), árbol limpio. Toolchain de target sólo en CI
(`AC79: MISSING`, `jieli: MISSING`): toda medición de firmware de este documento es del ELF AC791N que construye
`target.yml`, no una estimación HOST. Lo que se miró de las pantallas se renderizó con el propio `tests/ui_render.c`
en HOST (PPM 240×240) y se comparó antes/después.

## 1. Lo que estaba mal, visto en las pantallas reales

Renderizadas `dly`, `dly2`, `dly3`, `fx`, `fx_buses`, `chorus`, `reverb2`, `master` y `msside` antes de tocar nada:

1. **DLY 1/3** — el suelo de la sala era una línea de 1 px que **terminaba en el aire** a la altura del tren:
   se leía como un rayón suelto bajo las bolas. Los repetidores tenían un "poste" de 3 px siempre en el centro,
   que parecía una farola y no la profundidad del eco.
2. **DLY 2/3** — el mismo poste, con las bolas de los dos carriles colgando de un punto que no era el suyo.
3. **DLY 3/3** — dos de las cuatro tarjetas decían **"--"**: la página se veía sin terminar. El gráfico tenía dos
   carriles y bolas, y con PING-PONG encendido la mitad de los ecos cambiaba de carril sin que nada lo dijera.
4. **MASTER EQ 2/2 (STEREO M/S)** — tres tarjetas **"--"** de cuatro.
5. **MASTER** — la tarjeta PUNCH quedaba casi vacía con PUNCH bajo (su envolvente es plana en la unidad), y se leía
   como un recuadro en blanco.
6. **Animación ociosa (heredado, y grave)** — `tests/ui_render.c --dlyanim` fallaba en `main` desde antes de esta
   sesión: *"DLY 1/3: silence is a still picture (four frames) — 4 px FAIL"*. La causa medida: el emblema de la
   esquina recibía como calor el valor de MIX, así que con el delay en silencio seguía por encima del umbral y su
   túnel respiraba con el contador de frames **para siempre**. Es exactamente el "movimiento artificial constante"
   que el pedido prohíbe.

## 2. Lo que se cambió

- **Suelo de la sala (DLY 1/3 y 2/3):** una sola línea que cierra en el punto de fuga, en vez de un segmento que
  termina a mitad de camino. Cuesta una llamada, la misma que la línea que reemplaza.
- **Bolas con peso:** dos filas de sombra bajo el cuerpo y una esquina especular. Es el mismo `dly_bead()` para las
  tres páginas, así que la identidad es una sola.
- **Línea de caída:** en 1/3 la bola cuelga de la línea central por su propio pie (antes: un tick fijo en el centro);
  en 2/3 se deja sin caída, porque allí PITCH/MOD/SPRAY mueven la bola y una caída rígida se separa de ella.
- **DLY 3/3 dice qué es:** carriles rotulados **L** y **R**, y una hairline que une cada repetidor con el anterior:
  con PING-PONG el dibujo es el zig-zag que el bus hace; sin él, dos filas rectas.
- **Sin tarjetas vacías:** DLY 3/3 pasa a `{TYPE, PING, TIME, FEEDBK}` y STEREO M/S a `{M-WIDE, FREQ, GAIN, Q}`
  (los tres valores del EQ maestro que ya viven en la página 1/2). Mismos ids, una sola fuente de verdad.
- **PUNCH legible:** línea de unidad punteada, como la de CLIP, para que la tarjeta nunca sea un recuadro vacío.
- **El emblema no respira en silencio:** el calor es el repetidor en vuelo (`fx_dly_armed`) o el retorno real del
  bus (`fx_vu[4]`), nunca el valor de una perilla. Con el bus en silencio la página es **0 px de movimiento**
  (medido con `--dlyanim`), y con el bus sonando el emblema sigue respondiendo a `fx_dly_gen`.

## 3. Pruebas

- `tests/ui_render.c --dlyanim`: **todo ok**, incluido el caso que fallaba en `main` (0 px en silencio) y la
  continuidad de fase de 2/3 (MOD no salta en el borde de ventana).
- `--fxanim` y `--fxicons`: ok (los glifos de 12 px no se mueven y las páginas FX responden).
- Barrido completo de pantalla: 6 389 frames; la línea base se regenera con los cambios de esta versión.
- `panel_table_test`, `preset_categories_test`, `gate_test`, `manifest_test`, `install_test`, `resources_test`,
  `release_gate_test`, `fmhub_card_test`: ok.

## 4. Medición de recursos

Se completa con el número del job AC791N de este commit (imagen, XIP libre, RAM/POOL/LOWBUF/NOINIT y el gate).
