# Motores y páginas EDIT: auditoría visual (2026-12-21, fase 7/9)

Clase de evidencia de todo lo de este documento: **render del barrido en host x86**
(`tests/ui_render.c` → `build/ui_new6/ppm`, paleta QUANTUM), mirado a 1:1 y en hojas de contacto.
No hay unidad física. Ninguna afirmación de aquí dice que algo "se ve bien en el FM-1".

## Lo que se cambió

**VOICE > VOWEL / TONE / CHAR** (`graph_voice`, `firmware/src/ui.c`), las tres páginas que lo comparten:

- El espectro de formantes era un relleno plano: ahora lleva una copia tenue de la misma curva tres filas
  arriba y dos columnas a la derecha, así que los picos leen como una superficie con espesor. La copia sale
  del mismo `voice_env()` que alimenta el DSP (`formant_show()`), así que se mueve con SHIFT, Q, NASAL y F3+.
- El plano de vocales eran dos líneas `T_GRID` y puntos de 2 px: en el panel era invisible y la mitad derecha
  de la página parecía vacía. Ahora es un marco en el color del texto (55 % en los ejes que se leen, F2 y F1,
  30 % en los otros dos) con los cinco puntos de vocal más claros.

Verificado con el barrido de este host: los tres fotogramas cambian donde se espera y nada fuera de ellos.

## Matriz de los diez motores (páginas EDIT revisadas)

Leyenda de estado: **profundo** = gráfico con volumen, capas o perspectiva ligado a parámetros del DSP;
**plano** = un trazo o barras correctas sin profundidad; **débil** = el gráfico ocupa poco del panel o
repite el de otra página; **compartido** = la página es la misma en varios motores (TILT, FILTER).

| Motor | Página | Parámetros | Gráfico | Estado |
|---|---|---|---|---|
| ANALOG (0) | OSC 1/10 | WAVE, DETUNE, MIX, NOISE | par de osciladores dibujado | profundo |
| ANALOG | FILTER 2/10 | CUT, RES, DRIVE, INT | muro de respuesta con 4 pasadas | profundo |
| ANALOG | CHARACTER 3/10 | KTR+, TONE | curva del carácter | plano |
| ANALOG | MORPH 4/10 | MORPH, WAVE, TILT, DETUNE | curvas superpuestas | profundo |
| ANALOG | FILTER 5/10 | TYPE, CUT, RES, DRIVE | mismo muro, otro tipo | profundo |
| FM6 (12) | OPS 1/10 | ALG, PAT, FB, MOD, RATIO | retícula con operadores y rutas | profundo |
| FM6 | PATCH 2/10 | MOR, V/MOD, DETUNE, SLOT | mini retícula del algoritmo | plano |
| FM6 | CHARACTER 3/10 | TONE, FOLD | onda | plano |
| FM6 | OPERATOR 4/10 | OP, RATIO, FINE, LEVEL | retícula + nivel | profundo |
| FM6 | OP ENV 5/10 | ATK, RATE, ... | envolvente del operador | plano |
| PHASE (2) | PHASE 1/8 | WAVE, WAVE2, DCW, ENV | onda | plano |
| PHASE | LINE 2/8 | DETUNE, MIX, SUB, FB | tres ondas | plano |
| PHASE | CHARACTER 3/8 | HARM, NOISE | onda | plano |
| PHASE | MORPH 4/8 | MORPH, WAVE, TILT, DETUNE | curvas | profundo |
| LOFI (3) | CHIP 1/8 | WAVE, BYTE, VAR | traza con bit depth | profundo |
| LOFI | TONE 2/8 | MOTION, GRIT, BEND, LOOP | curva + máscara | plano |
| LOFI | CHAR 3/8 | BITS+, RATE+ | escalera de bits | plano |
| LOFI | RETRIG 4/8 | T.CLK, NOT | dientes anclados a cada nota | profundo |
| VOICE (5) | VOWEL 1/7 | VOWEL, VOWEL2, TALK | **espectro con relieve + plano de vocales** | profundo (esta fase) |
| VOICE | TONE 2/7 | BUZZ, BREATH, Q | el mismo espectro | profundo (esta fase) |
| VOICE | CHAR 3/7 | RAND, ARTIC, NASAL | el mismo espectro | profundo (esta fase) |
| VOICE | GLIDE 6/7 | GLIDE, M.STRT, VEL, ALLOC | túnel con raíles y rungs | profundo |
| VOICE | VOICE 2 7/7 | N.RATE, VEL, ALLOC | cuatro lecturas sin placas | **débil** (ver pendientes) |
| WHEEL (7) | DRAWBARS 1/7 | REG, SUB, BODY, TOP | nueve tiros | plano |
| WHEEL | TONE 2/7 | PERC, CLICK, DIST, ROTOR | rotor Slow/Fast | profundo |
| WHEEL | CHAR 3/7 | LEAK, ROTOR, P.DCY | drawbars + fugas | profundo |
| NOISE (11) | SRC 1/7 | MODE, COLOR, FREQ, PEAK | fuente + color + SVF, tres alturas | profundo |
| NOISE | MOVE 2/7 | TRK, DRIFT, CRUSH, DENSE | bloques con lip y borde | profundo |
| NOISE | CHAR 3/7 | BAND, EVOL, HPF | barras con tres caras | profundo |
| WTABLE (14) | TABLE 1/6 | MORPH, DETUNE, UNI, SUB | tabla + unísono | profundo |
| WTABLE | TONE 2/6 | TYPE, KNEE, POSMOD, FOLD | well + ley de cada tipo | profundo |
| WTABLE | CHAR 3/6 | WARP, POSMOD, FOLD | onda | plano |
| ADDTV (15) | TABLE 1/6 | MORPH, P1, P2, P3, DECAY | torres armónicas 3D | profundo (referencia) |
| ADDTV | SPECTRUM 2/6 | CUT, RES, DRIVE, SUB | espectro × filtro con pocos trazos | **débil** |
| ADDTV | EVOLVE 3/6 | EVOLVE, RULE | camino de reglas con bloques | profundo |
| DRUM-X (10) | KIT 1/15 | KIT, MORPH | ocho pads con transitorios reales | profundo |
| DRUM-X | KIT 2/15 | NOISE, FM ENV, FOLD, DRIVE | pads; los cuatro macros no tienen lectura propia | **débil** |
| DRUM-X | KIT 3/15 | BP, FEEDBK | nibbles BP/FB en la tira superior | plano |
| DRUM-X | X-MOD 4/15 | RATE, DEPTH, SHAPE, RAND | forma de LFO con banda de RAND y cursor | profundo |

Páginas que comparten dibujo con varios motores y por eso no se tocan aisladas:

- **TILT**: el barrido enseña la misma imagen en ANALOG 5/10, PHASE 5/8, LOFI 5/8, VOICE 4/7, WHEEL 4/7,
  NOISE 4/7, WTABLE 4/6, ADDTV 4/6 y DRUM-X 5/15: unos raíles en perspectiva y un punto. Es la página más
  repetida y la más pobre. Mejorarla mueve fotogramas en nueve motores: merece una fase propia, no un
  retoque al final de esta.
- **FILTER**: un solo muro de respuesta, compartido; ya es profundo.
- **MORPH**: curvas superpuestas, compartido; ya es profundo.

## Pendientes que esta fase identifica y no cierra

1. **VOICE 2 (7/7)**: cuatro lecturas (VEL, M.STRT, N.RATE, ALLOC) sin marco. El comentario de v3.5.2 dice que
   las placas se quitaron por 86 B de los 132 que la página tenía libres. Volver a ponerlas pide liberar
   presupuesto XIP en el módulo `ui`, no añadirlo.
2. **ADDTV SPECTRUM (2/6)**: el panel tiene sitio para una superficie 3D del espectro tras el filtro, como las
   torres de la 1/6. Es la página con más margen visual del motor de referencia.
3. **DRUM-X KIT 2 (2/15)**: NOISE, FM ENV, FOLD y DRIVE no dibujan nada propio; los pads ocupan todo el panel.
4. **TILT**, en los nueve motores que la comparten (ver arriba).

Ninguno de los cuatro se hizo por presupuesto de sesión, no por falta de diseño: cada uno necesita su barrido,
su re-toma de píxeles en el corredor y su release.
