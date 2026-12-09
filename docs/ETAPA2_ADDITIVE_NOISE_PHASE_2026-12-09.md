# ETAPA 2: ADDITIVE, NOISE y PHASE (2026-12-09)

Rama `fx-339`. Este informe cierra la etapa **sin publicar**: el rediseño de las nueve páginas está terminado y
renderizado, pero **no entra en el presupuesto** del firmware, y la rama queda en el estado verde de la Etapa 1.

## Lo que se hizo

### Estado de partida (medido, no supuesto)
Los renders HOST de las nueve pantallas mostraron tres fallas de raíz:

- **ADDITIVE** 1/3 y 2/3 no tenían cabecera; la regla de octavas (`2x 4x 8x`) se apoyaba en la fila de importes
  (`TILT / DEC / STR`) y el dibujo era una línea sobre un lavado. 3/3 ponía su suelo (un `pg_ground`) **encima** de
  la carretera de EVOLVE: la tapaba.
- **NOISE** 1/3, 2/3 y 3/3 dibujaban **el mismo cuadro**: impulsos, seis barras de color y las barras del SVF. TRK,
  DENSE, DRIFT, CRUSH, BAND, EVOL y HPF movían el sonido y ningún píxel. CHAR estaba además casi vacía.
- **PHASE** 1/3 y 2/3 compartían una rampa fina con cuatro gauges apilados; DETUNE, LINE, SUB y FB no estaban en el
  vidrio, y el título largo de la cabecera se cortaba en los dos bordes de la plate. No había profundidad.

### Trabajo hecho (rama `e2-ui-wip`, commit `1fa44daa`)
- **ADDITIVE**: `pg_head` propio con la regla separada del texto en las tres; PARTIAL sobre plate con suelo y la
  regla de octavas fuera de la fila de importes; TONE con suelo bajo la respuesta y la caja de DRIVE bajada, fuera
  de la cabecera; CHAR con el suelo de la carretera **debajo** de las celdas, la fila RULE con su pie y DRAW con su
  placa. Sin cabecera en CHAR a propósito: EVOLVE y RULE son las dos tarjetas de arriba y repetirlas era duplicar.
- **NOISE**: tres dibujos, uno por página. SRC = la forma de la fuente por MODE (diente de LFSR, dos niveles de
  META, seno de RING, impulsos de ANLG/DUST), el tilt de COLR y la rodilla del SVF en FREQ con el bulto de PEAK.
  MOVE = la caminata del cutoff por TRK y DRIFT sobre 2 s, la escalera de CRUSH encima y el pulso de DENSE debajo.
  CHAR = el espectro de 16 torres que BAND estrecha, el corte que HPF deja y la banda que EVOL abre.
- **PHASE**: `pd_ramp()` -- la rampa extruida con cuerpo, cresta, sombra y la rodilla como poste encendido -- y una
  página cada una: PHS con ENV y los valores de W2/DCW en dos filas limpias; LINE con la segunda rampa al desfase
  de DETUNE y el nombre de LINE (MIX/RING/PM) sobre gauges de SUB y FB; CHAR con el pliegue de HARM y los granos
  de NOISE. Todos los números leídos son los de la pista; ningún movimiento es inventado.
- **Banco de pruebas**: cuatro escenas nuevas en `tests/ui_render.c` (`noise_move`, `noise_char`, `phase_line`,
  `phase_char`): esas cuatro páginas no tenían **ningún** cuadro en el barrido, ni baseline ni lint de alineación.
  Se quedan en la rama: dibujan las páginas como están hoy.

## Por qué no se entrega

El build AC791N de CI (`target.yml` 48294248812, commit `1fa44daa`) mide:

| | antes (`0d6ab9a0`) | con el rediseño (`1fa44daa`) |
|---|---|---|
| código | 470 396 B | 472 628 B (**+2 232**) |
| módulo `graph (the pages)` | 119 482 / 119 808 (+326) | **121 716 / 119 808 (−1 908)** |
| `RAMTEXT (+reach)` | reach 8 208 ok | **reach 6 472, floor 8 192 → FAIL** |
| ventanas XIP/RAM/POOL/LOWBUF/NOINIT | ok | reserva de expansión rota |

Dos presupuestos a la vez: el tope por módulo de las páginas y la ventana del código que vive en RAM con su
alcance. No se subió ningún tope. El commit se conserva en `e2-ui-wip` y `fx-339` vuelve a `0d6ab9a0` para las
páginas (`0e0990e1`), porque un árbol rojo no publica nada.

## Lo que hay que hacer en la próxima sesión (en este orden)

1. **Liberar ~2 KB en `graph (the pages)`** antes de volver a aplicar el dibujo. Candidatos medidos, en orden de
   tamaño y riesgo bajo: el `graph_being` de las páginas sin dibujo propio (si queda alguna rama viva), las tablas
   `AG_DEC`/`AG_LG2R` (16 B cada una y ya en rodata), y las uniones de `qz_curve` en PHASE y en TONE.
2. **Mover el dibujo nuevo fuera del alcance de RAMTEXT** o devolver el código a la sección caliente con las demás
   páginas: el alcance cayó 1 736 B al añadir funciones noinline nuevas lejos del bloque residente.
3. Volver a aplicar `e2-ui-wip` en orden —NOISE primero (es la de más ganancia visual por byte: tres páginas que
   hoy son la misma), luego PHASE, luego ADDITIVE— midiendo el módulo después de **cada** página.
4. Regenerar `tests/golden.txt` para las seis pantallas nuevas de la etapa 1 y las cuatro escenas nuevas de esta.
5. Barrido completo de `ui_render` (lint + 8 paletas) y extremos de cada knob; aquí se miraron los renders de
   fábrica y un preset por motor, a 2x, no los 128 valores.

## Pendientes heredados (sin resolver en esta sesión)

- Goldens de la Etapa 1 sin regenerar (`tests/golden.txt`), igual que sus seis pantallas.
- Barrido `ui_render` completo, interrumpido dos veces por tiempo.
- Release: no se subió versión ni se etiquetó nada en las dos etapas. Sin toolchain pi32v2 local el paquete no se
  construye aquí; la línea publicada sigue en 3.3.x y `tests/release_due.py --strict` marcará el firmware sin
  publicar.
