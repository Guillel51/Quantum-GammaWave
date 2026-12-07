# FASE 2 — WHEEL quieto, NOISE y VOICE con cuerpo (v3.3.34)

Segunda liberación de la fase. Todo lo de aquí está en `firmware/src/ui_graph.c` salvo donde se dice; no se tocó
ningún motor de audio, ningún parámetro, ni ningún límite (`dly_buf`, NOINIT, 6 partes, 12 voces, 10 motores).

## 1. Los tres defectos que el dueño señaló en WHEEL

Los tres eran reales y todos venían de lo mismo: la página pedía estado **vivo** del rotor para dibujar algo que
no es el rotor.

| Página | Defecto | Causa | Arreglo |
|---|---|---|---|
| BARS (1/7) | las barras se mueven constantemente | `drw_motion(t, tune_inc(60*16), g)` → `drw_t[].am[]`, la amplitud que barre mientras giran los altavoces | `g[k] = drw_level(t->p,k) * 4096`: la ganancia del registro (dígito 0..8), estática |
| BARS (1/7) | la onda del registro caminaba | `wh_wave(..., fm1_ms*4000, ...)`, fase de reloj | fase 0 |
| BARS (1/7) | redibujo por frame (parpadeo) | `graph_signature()` metía `T->rph[0]`, `T->rph[1]` en el hash | fuera del hash; las perillas ya están en `t->p[]` |
| TONE (2/7) | `HI`/`LO` pisaban el disco | disco r 13 en x 207 (194..220), etiqueta en x 186 | disco r 11 en x 206, etiquetas en x 170 |
| TONE (2/7) | los dos rotores giraban solos y parecían iguales | fase viva `drw_t[].rph[]`, mismo dibujo para ambos | fase fija por rotor; HI 8 radios / LO 3 radios sobre el mismo aro de 12 |
| CHAR (3/7) | `ROTOR+ 3x` escrito sobre los pies de las barras | etiqueta en y 80 = la fila de los pies; aro en (40,88) r 15 | cuatro pips bajo P.DCY (y 108), aro eliminado |
| CHAR (3/7) | el aro se salía del panel de 100 px | centro y 102, r 15 → 117 | eliminado con el rediseño |

## 2. NOISE (MOVE 2/7) y VOICE (VOWL 1/7)

- NOISE: suelo en rampa (`ux_ground_ramp`), bloques de tres caras en DENSE y COLR, faldón de la respuesta del SVF
  hasta el piso, corona en la esquina cuando PEAK > 6. Números de `eng_noise.c`.
- VOICE: suelo, tres torres con halo, cara iluminada y lado en sombra, la envolvente de los tres picos y el
  cuerpo bajo esa envolvente. Números de `formant_show()` y BUZZ.

## 3. Matriz de verificación

Lo comprobado con el barrido HOST (223 pantallas × 22 paletas + el barrido de páginas y valores; `report.txt`:
0 hallazgos de lint, 0 desalineaciones en 4 200 193 mediciones, 0 tintas sobre su propio color):

| Motor | Página | Estado |
|---|---|---|
| WHEEL | BARS 1/7 | hecho: barras estáticas, onda estática, sin hash vivo |
| WHEEL | TONE 2/7 | hecho: sin solape, rotores distinguibles y quietos |
| WHEEL | CHAR 3/7 | hecho: ROTOR+ como pips, sin solape, aro fuera |
| NOISE | MOVE 2/7 | hecho: profundidad, tres caras, faldón, corona |
| VOICE | VOWL 1/7 | hecho: torres, halo, envolvente, piso |
| WTABLE | EDIT | **no hecho**: el rediseño se descartó por XIP (ver §4) |
| ADDTV | EDIT | **no hecho** en esta versión |
| todos | VOICES | **no hecho** en esta versión |

Lo que **no** se comprobó: no hay audio en esta máquina (los motores de sonido no se ejecutaron), la medición de
XIP y RAM es la del ELF AC791N del CI, y el dispositivo físico no se tocó.

## 4. XIP

El primer build de 3.3.34 no pasaba el piso: imagen **582 452 B**, XIP libres **1 854** frente al piso de 2 048
(18 B de más la segunda vez, 582 276). Los rediseños costaban 576 B respecto de 3.3.33 (581 876 / 2 430).

Para volver al piso, sin tocar ningún motor ni ninguna página ya entregada:

1. El rediseño de WTABLE se descartó entero: volvió a 3.3.33. Era el que menos aportaba y no se había visto en un
   frame (no hay estado de esa pantalla en el barrido), así que no tenía por qué costar XIP.
2. NOISE perdió las caras laterales de sus barras (quedan la cara y la superior iluminada).
3. VOICE perdió el relleno por columna bajo la envolvente (quedan las torres y la línea de la envolvente).

Medición AC791N de cada intento en el log del job "AC791N build + memory budgets + manifest".
