# FASE 9/10 — el túnel del delay camina, y los emblemas tienen profundidad (2026-11-29)

Novena de las diez fases. No repite FX Latch, Punch In FX, FX BUSES ni las capas 3D de ENV/LFO/MOD. Ata el
movimiento del Delay a su estado real, y rehace los tres emblemas del delay que se veían planos.

## 1. El túnel del Delay: qué se movía antes

`dly_tunnel()` (ui_tech.c) dibujaba los marcos del eco con un anillo "vivo" (`fx_dly_gen`) y el resto con un
brillo fijo por anillo (`90 + (nf - i) * 60 / nf`). Entre repetición y repetición **no pasaba nada**: el marco
saltaba de un anillo al siguiente y el brillo no dependía de la señal, sólo de cuántas repeticiones se habían
contado. El emblema se encendía con `90 + gen * 18`, es decir con el **número** de repetición, no con su nivel.

## 2. Lo que se hizo, y de dónde sale cada valor

| Lo que se pidió | Cómo quedó | De dónde sale el dato |
|---|---|---|
| repeticiones que avanzan por el túnel | el marco vivo **recorre un anillo entero** mientras dura su periodo: `ix −= frac * gap / 256` | `fx_dly_frac` (0..256), publicado por `fx_dly_train` desde el mismo `drp_left` que arranca la siguiente repetición |
| pequeño pulso en cada repetición | los primeros 48/256 del periodo el marco **abomba 2 px** (y 1 px en vertical) y se dibuja en ACCENT; después vuelve a TEXT | el mismo `fx_dly_frac`: el pulso es el ataque de la repetición, no un temporizador |
| eco activo distinto de los anteriores | vivo: ACCENT/TEXT con sus bordes; anteriores: su brillo real; futuros: RAISE | `fx_dly_gen` |
| intensidad coherente con FEEDBACK | cada anillo se mezcla según **el pico que esa repetición alcanzó** (`50 + lv·160/255`), así que bajar FEEDBACK apaga el tren solo | `fx_dly_rep[0..5]` (0..32767), medido por bloque en `fx.c` |
| movimiento con TIME | el recorrido es un periodo por anillo: TIME manda el periodo, el túnel obedece | `fx_dly_frac` |
| PING-PONG, WIDTH, PITCH | sin cambios en su geometría (ya respondían); el lado del eco vivo alterna y el desplazamiento usa el mismo `ix` | `G_DPING`, `G_DSPRY`, `G_DPIT` |
| quieto sin señal | con `G_DMIX = 0` o sin tren (`gen = 0`) el túnel no se mueve: no se lee `frac` en absoluto | `fx_dly_gen` |

**Nada nuevo se guarda y nada se calcula por píxel**: son divisiones enteras una vez por anillo y por fotograma,
sin memoria dinámica, sin trigonometría. El DSP no se toca (`mix_block` 116 y `BLOCK_PATH` 34 171, idénticos).

## 3. Los tres emblemas, con degradado real

Los badges de 26 px (`fx_emblem`, kinds 10/11/12) tenían **cuatro tonos saltando de 30 en 30** (`i * 30`) y un
movimiento de `ui.frame & 3` — un píxel de temblor. Eso es exactamente el "degradado artificial" de la fase.

- **DIGITAL (10)**: los marcos se interpolan con `ux_mix` entre el tono lejano y el cercano (transición continua,
  sin escalones), el extremo cercano es un **núcleo encendido** cuya intensidad es la vuelta real del bus (`hot`)
  y la profundidad avanza con `fx_dly_frac`.
- **ANALOG (11)**: el mismo criterio, redondeado, con el degradado pasando por el tono cálido de la paleta y un
  núcleo de 4 px que da contraste en GREY, MONO y PAPER.
- **PING-PONG (12)**: dos carriles y el eco **cruzando con la posición real** (`gen & 1` elige carril, `frac` la
  posición) más una estela de un paso detrás; antes lo movía un contador libre.

El emblema del túnel se enciende ahora con el pico de la repetición que suena (`fx_dly_rep[gen-1]`), no con el
número de repeticiones.

## 4. Pruebas (host x86, el mismo C que corre el AC791N)

`ui_render --fxanim` ganó cuatro comprobaciones nuevas, y las cuatro distinguen lo real de lo dibujado:

| Comprobación | Resultado |
|---|---|
| la repetición que suena **recorre** su periodo por el túnel | 818 px cambian entre `frac` 0 y 200 |
| **sin tren el túnel no se mueve** (un temporizador fallaría aquí) | 70 px, exactamente el fondo de la tarjeta |
| un tren más fuerte es un túnel más brillante (FEEDBACK por los picos medidos) | 1 064 px |
| PING-PONG cambia el dibujo, no sólo el sonido | 1 477 px |

Además, el barrido completo sigue limpio: **0 hallazgos de lint** en 210 pantallas × 22 paletas, **0** desviaciones
de alineación en 4 246 848 medidas, **0** píxeles fuera de gris/neutro en GREY y MONO. El baseline de píxeles se
re-grabó a propósito (26 frames de `dly`/`dly2` cambian por el degradado y el movimiento).

Imagen AC791N: 576 264 → **576 824 B** (+560 B, 6 788 libres). RAM sin cambios. DSP sin cambios.

## 5. Lo que no se hizo, y por qué

- **Microanimaciones de interfaz** (cambios de parámetro, selección de tarjeta, límites): las que ya existen
  (acento del mando recién girado, cabecera que rueda, capas de capa rápida) se conservan y no se añadieron otras:
  esta fase pedía movimiento que **represente el efecto**, y una animación nueva por tarjeta habría costado
  redibujados sin decir nada del sonido. Queda anotado como candidato, no como hecho.
- **Efectos restantes** (Reverb, Chorus, Distortion, Phaser, Master, Slicer, Punch): revisados y **sin cambios**;
  sus animaciones ya dependen de `fx_vu`/`rev_act` y no son planas ni genéricas (REVERB RESO y CLOUD tienen
  geometrías distintas, CHORUS responde a RATE/DEPTH/STEREO/TYPE — comprobado en `--fxanim`).
- **`.fwsc`, WASM, emulador, Web Studio, instalador, manifiestos, checksums, sitio y Firmware Hub**: sin `emcc`
  ni `build/emu/` en este entorno, `make_release.py --sync` se niega a inventarlos. **No se publica.**
- **Clase de la evidencia**: renders del propio código de dibujo en host x86; ninguna cifra es de una FM-1 física.
