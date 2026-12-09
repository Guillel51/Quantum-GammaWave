# EDIT: ANALOG 1-3, LO-FI TONE/CHAR, WHEEL 1-3 (2026-12-09)

Rama `fx-339`. Commits `d56aa7f7`, `53247979`, `67e762d5`, `f8b85196`, más este informe. Todas las cifras son del
**ELF AC791N de CI** (`target.yml` 48283545464); los píxeles son del **render HOST** (`--shot`), no del aparato.

## Las seis pantallas

### ANALOG 1/10 — WAVE / DETUNE / MIX / NOISE (`graph_analog`)
La pareja de osciladores tenía el trazo sobre un lavado. Ahora es un cuerpo sobre una plate con suelo: la curva se
rellena hasta el pie, osc 2 va encima y detrás (DETUNE lo separa), la cumbre lleva su borde encendido y NOISE sigue
sembrando granos. MIX movía `amp = 6 + 15·mix/127` — con MIX 0 el trazo era casi plano; el mínimo es 12.

### ANALOG 2/10 — CUT / RES / DRIVE / INT (`graph_analog_flt`)
El pico de RES era una barra de 3 px. Es una **pared encendida** sobre el suelo, en la frecuencia de CUT y tan alta
como RES diga; DRIVE sigue siendo el techo que aplana la curva. INT era un tick de 1 px en el pie: es una **regla de
cinco marcas** (–24, –12, 0, +12, +24) con el marcador acentuado donde el knob lo pone.

### ANALOG 3/10 — KTR+ / TONE (`graph_analog_chr`)
**El teclado salió por completo.** Eran 18 blancas, sus negras y dos reglas —38 rellenos por cuadro— para decir una
sola cosa: la nota sube. Ahora lo dice el propio tracking: diez torres 3D cuyos remates siguen la rampa que KTR+ abre
(KTR 0 las deja planas, 127 levanta el extremo 25 px). TONE sigue siendo la repisa de un polo, con su curva y su
suelo. El alto de las torres, su sombra lateral y su tapa encendida son `pg_tower()`.

### LO-FI TONE 2/8 — MOTN / VIB / BEND / MASK (`graph_lofi_tone`)
Tres fallas medidas en el render: el título a y=3 y la cadena de importes compartían fila bajo el arco de la plate
(las tapaba), la cifra llegaba al borde y el dibujo era una línea con un punto. Ahora hay **una cabecera `pg_head()`**
(título a 6, importes a la derecha, regla a 15), la onda plegada de BEND es un trazo con su suelo, y la rodilla del
pliegue se ve. MASK no se dibuja como escala (se quitó por bytes): su efecto está en la forma.

### LO-FI CHAR 3/8 — BITS+ / RATE+ (`graph_lofi_chr`)
El título estaba cortado y el escalón vivía en un segundo panel vacío. Ahora una sola plate: la **escalera de
peldaños** que BITS+ deja como reglas encendidas a la izquierda, y la muestra retenida como cuerpo con tapa a la
derecha, en seis tramos del ancho que RATE+ retiene.

### WHEEL 1/3 — DRAW BARS (`wh_page_bars`)
El número de cada barra estaba en la fila 26..33 y una barra al máximo llega a 32: se tapaban (el reporte). La fila
subió a 18, la marca de percusión salió de esa fila, y cada barra ganó **tapa encendida**. SUB/BODY/TOP con su
importe siguen debajo.

### WHEEL 2/3 — PERC / CLICK / DRIVE / ROTOR (`wh_page_tone`)
Los rotores estaban **quietos** y su estado era solo texto. Ahora es un **dial que gira a la velocidad real** (OFF,
SLOW, FAST de `P_E7`), con el ángulo fuera de `fm1_ms` y la velocidad del knob; la página se redibuja cada cuadro
(`wh_live()` en `draw_graph`). **SLOW** y **FAST** están bajo el dial, en su lugar, sin tocar el dibujo ni otros
textos, y el extremo activo lleva su subrayado acentuado.

### WHEEL 3/3 — LEAK / ROTOR+ / P.DCY (`wh_page_char`)
Cabecera `LEAK` con su 24, las nueve barras con tapa y sus lóbulos de fuga, P.DCY como línea de tiempo y ROTOR+ con
sus cuatro pipas en su propia fila.

## Medición

| | antes de la etapa | después (`f8b85196`) |
|---|---|---|
| código XIP | 469 960 B | **470 396 B** (+436) |
| constantes | 105 240 B | 105 212 B (−28) |
| imagen | 577 884 B | **580 400 B** |
| módulo `graph (the pages)` | 119 046 / 119 808 | **119 482 / 119 808 (+326)** |
| ventanas RAM / POOL / LOWBUF / NOINIT | ok | **ok** |

`budget.py --gate` **verde** en `target.yml` 48283545464 (`success`). El rediseño costó +938 B en el módulo de las
páginas en su primera versión y **lo dejó 176 B por encima de su tope**: no se subió el tope. Se pagó con código
muerto y con pasadas que no cambiaban un píxel: el walker de cinco tipos quedó en uno (sus otros cuatro ya no
dibujaban nada), TONE dejó su segunda pasada de referencia y su rejilla, CHAR perdió una línea de brillo, y la
sombra de las torres y la cabecera construida de LEAK se fueron. Con eso el módulo queda **+326 B** libres.

## Pruebas

- `target.yml` 48283545464: **success** (build AC791N, presupuestos, manifiesto, emulador de arranque).
- `coherence.yml`, `emulator.yml`: **success** en los commits de la etapa.
- Render HOST: las ocho pantallas se miraron una por una (`edit_analog`, `edit_analog2`, `edit_char`, `lofi_tone`,
  `lofi_char`, `edit_wheel`, `wheel_tone`, `wheel_char`) a `--shot`. El compilador del host no da avisos nuevos.
- **No se ejecutó** el barrido completo `ui_render` (lint de alineación y las 8 paletas x todas las páginas x todos
  los valores): su primera corrida se interrumpió y la segunda no terminó dentro de la sesión. **No se
  regeneraron los goldens** de `tests/golden.txt`, que cambian por diseño en estas seis páginas.

## Pendiente

1. Barrido `ui_render` completo (lint + goldens) y regeneración de `tests/golden.txt`.
2. Probar los valores mínimos, medios y máximos de cada knob en el aparato o en el emulador; aquí se miró el estado
   de fábrica (MIX 0, KTR+ 37, LEAK 24 %, ROTOR FAST) y el de un preset (ACID, SAW LEAD).
3. Publicación: el árbol lleva cambios de firmware y **no se subió versión ni se etiquetó nada**. Sin toolchain
   pi32v2 local el paquete no se puede construir aquí; la cadena de v3.3.39 sigue pendiente y no se tocó.
