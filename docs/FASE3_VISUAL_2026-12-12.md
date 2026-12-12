# Fase 3 — identidad visual: primer corte (2026-12-12)

## Referencias estudiadas (principios, no recursos)

- **JIANT FM / JIANT BYTE** (Juan Jiant, sobre Felucca): esqueleto estable por pagina (cabecera, pestanas, tarjetas
  de parametros, un dibujo central, pie con seccion/pagina), nombre grande en las paginas sin grafico propio,
  el pie se expande con el nombre completo y el valor mientras se gira un knob, identidad por motor y por pista
  (color persistente + motivo), y graficos de efecto que dibujan el comportamiento real (tren de ecos, cola de
  reverb, traza de chorus, celdas de calor para el nivel). Profundidad en el **dato**, no en el cromo.
  Fuentes: <https://juanjiant-bit.github.io/JIANT/docs/guide/manual.html>,
  <https://juanjiant-bit.github.io/JIANT/docs/guide/manual-byte.html>, <https://juanjiant-bit.github.io/JIANT-BYTE/>
- **Guru-600** (Marc Massé, sobre Felucca): valor grande y legible "desde el otro lado de la sala", un grafico
  animado por pagina ligado a lo que se edita, editor de escritorio con pestanas. El "anillo de barras" no se
  pudo verificar en fuente primaria, asi que no se toma como hecho.
  Fuente: <https://github.com/MarcGoudy/guru-600>
- Nada de assets, codigo ni graficos de esos proyectos: solo los principios, aplicados al lenguaje Quantum.

## Lo que ya existia (y se conserva)

El firmware ya traia la mayor parte de ese lenguaje desde fases anteriores: `gw_bevel`, `cv_shadow`,
`ux_ground_rows`, `ux_ground_ramp`, `cv_bevel`, medidores segmentados con punta y ranura (`hv_seg`, `fxb_col`),
tren de ecos que sigue el repeat que suena (`fx_dly_gen`), cola de reverb alimentada por el retorno medido,
latch con histeresis para que un bus no parpadee (`fxb_on_hys`), y el barrido de 7 505 frames con lint de
alineacion. Esta fase no los rehace: los usa.

## Este corte

**HOME > MIXER (4/5): la fila seleccionada es una placa elevada.** Antes la seleccion era un "T1" en color y una
barra de 2 px. Ahora la fila lleva una cara superior iluminada, un pie en sombra y un raíl de 3 px con su filo
claro, y el nombre del motor pasa a color de texto. Todo con rectangulos planos (`cv_rect`): el lint de alineacion
trata un rectangulo redondeado como celda y marcaría el texto que se apoya en el como desbordamiento, que es por
lo que el primer intento de placa se habia quitado. La placa se dibuja antes que el texto de la fila y vive en el
hueco de 17 filas (y-2 .. y+10), asi que no mueve ni tapa nada.

Medido en host: la fila de T1 en AMBER; las otras cuatro quedan igual. El cambio no toca el DSP ni el dibujo de
ningun otro estado.

## El control comun de las paginas FX (v3.4.9)

DELAY, CHORUS, M-WIDE y MASTER compartian la tarjeta de `draw_column` (placa, etiqueta, valor grande) y una barra
de 3 px para el valor: la barra no decia donde estaba el knob ni cuanto recorrido le quedaba, y las cuatro paginas
se leian como cuatro listas de numeros. Ahora las cuatro visten el mismo control: el degradado (tres bandas que se
calientan hacia la lectura, frias arriba) y el indicador de posicion (nueve celdas encendidas hasta el valor y la
tapa blanca justo donde esta el knob). La placa, la etiqueta y el valor son los de siempre; lo que agrega la
pagina es el indicador.

No mide nada nuevo. El control usa el mismo `ratio` que ya calculaba la barra, `(valor - min) * 1000 / (max -
min)`: una pagina en silencio dibuja un cuadro quieto, y ninguna de las cuatro cambia lo que el motor lee o
escribe. La pregunta de que paginas lo visten y su cuerpo viven en `firmware/src/ui_graph.c`, asi que el coste
cae en `graph (the pages)`, el modulo de esas cuatro paginas; `draw_column` solo paga la llamada.

El primer corte copiaba ademas la tarjeta entera en `ui_graph.c` y costo 666 B: `graph (the pages)` acabo en
117 212 B, 212 por encima de su cap de 117 000. Ese corte no se publico. El segundo se quedo con lo que falta
sobre la tarjeta que ya existe.

Medido en el ELF de CI (clase AC791N, `target build` del run 48949151820 y su predecesor):

| | antes (v3.4.8) | despues (v3.4.9) |
|---|---|---|
| `graph (the pages)` | 116 546 B | **116 764 B** (+218, 236 bajo el cap de 117 000) |
| `ui (the rest)` | 132 590 B | 132 624 B (+34, bajo el cap de 132 800) |
| XIP imagen | 577 520 B | **577 776 B** (6 530 libres) |
| RAM `.data + .bss` | 852 + 92 680 B | igual |

Nada de esto es una lectura de una FM-1: es el enlazador de CI sobre el codigo de este commit.

## Etapa 2 de FX: REVERB, CHORUS, M-WIDE y el repaso del resto (v3.4.10)

**REVERB y REVERB 2** ya tenían dibujo: `ui_tech.c` pinta la respuesta al impulso (la cola en perspectiva, con
SIZE, DAMP, PRE y el tipo) y la cola por canal (WIDE, FILT, MOD), y se conserva. En este corte escribí una cola
propia, la comparé con esa y resultó el mismo dibujo: 58 líneas de código nuevo para la misma imagen. Se borró y
las dos páginas siguen con el dibujo que ya tenían. La captura `docs/fase3_visual/reverb_reso_before.png` es ese
dibujo.

**CHORUS** dibuja los tres taps con sus cabezas y su piso graduado; **M-WIDE** dibuja el campo M/S con el punto de
ancho y las barras L/R. Ninguno de los dos cambia en este corte. Lo que sí cambió en las cuatro páginas es el
control común de la tarjeta (degradado y medidor de nueve celdas con tapa), de la v3.4.9.

**DIST y BUSES** tenían una tarjeta `--`: DIST lleva LEVEL en la cuarta y BUSES lleva el STEREO del chorus en la
primera. **SLICER** y **AUTO PAN** ya tenían sus cuatro valores y sus dibujos.

**El pot MASTER** levanta 1,5 s un disco de 52 px con anillo de 280° y el nivel: es el único control del
instrumento que no decía nada en pantalla.

Capturas antes/después (renderer host, AMBER) en `docs/fase3_visual/`: `dist_{before,after}.png` y las seis
pantallas de FX en las dos versiones (`chorus`, `msside`, `slicer`, `fx`, `reverb_reso`, `reverb2`).

Evidencia de este corte: barrido de `tests/ui_render.c` (230 pantallas × 27 paletas), 0 avisos de lint y 0
desalineaciones. Es renderer host, no una lectura de una FM-1.

## HOME 1/5 y 2/5: quien es la pantalla (v3.4.10)

El titulo, la pista, el motor, el preset y el BPM estaban repartidos en tres lugares: el digito de la pista y el
numero del preset en la cabecera, el motor y el nombre del preset en el pie, el BPM arriba al centro. Ninguna de
las dos pantallas decia a que sonido pertenece.

Una fila lo dice, en orden de rango: el nombre del preset en `AF_M` (15 px) y en la tinta del tema, y debajo, en
`AF_S` (12 px), `TRK n`, el motor y `BPM n`. La dibuja `home_id()` en `ui_being.c`, una vez para las dos: HOME 2/5
la lleva en la cabecera del visualizador, donde antes estaba el texto fijo "QG-1 QUANTUM SCOPE"; HOME 1/5 la lleva
sobre un chip opaco de 160 x 32 en la parte alta del Upper Bay, encima de la cascada, porque la bahia se pinta
despues y taparia el texto si fuera antes.

**Que se fue para pagarla.** Con `graph (the pages)` en 116 986 de 117 000 B la fila no entraba, y el cap no se
mueve: se borro el disco del pot MASTER de v3.4.10 (anillo de 280 grados y cifra, 1,5 s), una superposicion de un
momento en el mismo modulo. El pot sigue diciendo su nivel en la tarjeta MASTER y en el pie.

Capturas: `docs/fase3_visual/home15_{before,after}.png` y `home25_{before,after}.png` (renderer host, AMBER).
Barrido: 230 pantallas x 27 paletas, 0 avisos de lint, 0 desalineaciones en 4 497 540 medidas.

### Medidas del ELF de CI (AC791N, static)

Antes: ELF del run 48972630495 (commit 67cbdd5f). Despues: ELF del run 48979447774 (commit 3383cc5f), leido con
`tools/budget.py` sobre el binario del artefacto `ac791n-`.

| modulo | antes | despues | cap |
|---|---|---|---|
| `graph (the pages)` | 116 986 | 116 996 (+10) | 117 000 (queda 4) |
| `ui (the rest)` | 132 732 | 132 698 (−34) | 132 800 (queda 102) |
| `core + unattributed` | 60 032 | 59 902 (−130) | 60 400 |
| XIP libre de la ventana de la app | 6 122 | 6 406 (+284) | suelo 2 304 |

La fila de identidad cuesta 10 B netos en su modulo: la paga el disco del MASTER (que se fue) y el `cv_num_r` que
evita armar la cadena. `target build` verde en el run 48979447774; RAMTEXT con 8 828 B de alcance sobre 8 192.

## Pendiente para los proximos cortes (en orden)

1. HOME 1/5 y 2/5: la fila de identidad esta hecha (v3.4.10); queda dar mas volumen al sistema orbital.
2. HOME 3/5 (OVERVIEW) y 5/5 (PERFORMANCE): el mismo lenguaje de placa para la fila activa y los indicadores.
3. EDIT: cabecera con el color y el glifo del motor, distinta por motor, sobre el esqueleto comun.
4. FX: la placa de la tarjeta con el filo del bloque y el valor grande; quitar las etiquetas `--`.
5. Capturas por pantalla y por paleta en `docs/`, y la galeria del sitio.

Cada corte: `ui_render --shot` antes/despues, barrido completo (241 pantallas x 27 paletas) con lint, y el ELF
de CI para XIP/RAM/POOL/LOWBUF/CPU.

## Clase de la evidencia

Imagenes: renderer host (`build/ui_render.exe --shot`), no una unidad fisica. Presupuesto: el `target build`
de CI de este mismo commit. Nada aqui es una lectura de una FM-1.
