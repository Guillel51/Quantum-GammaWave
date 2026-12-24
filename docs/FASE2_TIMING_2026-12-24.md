# FASE 2/2 — timing al tocar, duración de notas y la tira de pasos

Ventana: inicio `2026-12-24 05:22:48`, cierre `2026-12-24 06:35` (marcas de `date`, hora local): **72 minutos
reales** de trabajo, que incluyen las esperas de compilación y los dos barridos de render (3 min de `clang` y 8-10
min de barrido cada uno). No se declaran 120: no se trabajaron 120. Clases de evidencia: **[HOST]** (x86-64, las fuentes reales), **[TARGET]** (AC791N),
**[FÍSICO]** (la FM-1). Nada de lo que sigue es [FÍSICO].

## 1. Lo que ya estaba y se midió, no se supuso

La cadena que la fase pide revisar existe en el árbol y se comprobó línea por línea:

| pieza | dónde | qué hace |
|---|---|---|
| edad del flanco de tecla | `hal/fm1_input.h` `input_age`, `seq.c` `key_age()` | la tecla se marca con TIMER4 al pulsarse; `rec_note`/`rec_release` restan esa edad de `seq_pos` |
| edad del byte MIDI | `usb.c:217` (`subms6`), `seq.c` `midi_age()` | la fracción de milisegundo del byte se guarda en 6 bits y se resta igual |
| posición sub-paso | `step_t` `ST_MICRO` (4+1 bits en `cwhen`/`ctime`) | el sitio tocado dentro del paso, en 1/32 de paso, escalado por REC Q |
| duración real | `step_t` `SF_DUR` (4 bits en `flags`) | lo que el músico mantuvo la tecla, en 1/16 de paso; 0 = el GATE de siempre |
| nota que cruza pasos | `rec_hold()` / `rec_release()` + TIE | la cola real se escribe en el último paso TIE |
| nota repetida | `rdq[].on` | cuenta pulsaciones vivas: un Note Off no cierra el grupo de otra nota igual |
| arranque anticipado en playback | `seq_early()` | un paso con micro negativo empieza antes, en muestras |

No hubo que inventar el modelo: hubo que **demostrar que conserva lo que se toca** y medirlo. Eso es la prueba nueva.

## 2. Prueba nueva: `tests/seq_timing_test.c` [HOST]

Compara el instante recibido, el grabado y el reproducido, y la duración original contra la almacenada. Salida real
(120 BPM, DIV 2; un paso = 5512 muestras; un bloque de 128 muestras = 2,32 % de un paso):

| caso | medida | resultado |
|---|---|---|
| A: tocado al 10 % del paso, encontrado al 20 % | `ST_MICRO` = **3/32** (sin la edad habría sido 6/32) | ok |
| B: tocado al 35 %, encontrado al 55 % (pasada la mitad) | sin edad: se graba en el **paso siguiente**; con edad: se queda en el suyo, micro **11/32** | ok |
| C: tocado justo en el borde | micro **0** | ok |
| C2: REC Q 127 | micro **0** (cuantiza como dice el mando; nada oculto) | ok |
| D: paso siguiente con micro −4 | `seq_early` = **689 muestras** = 4/32 de 5512 | ok |
| E: misma interpretación en las seis pistas | micro y duración **idénticos** en las seis | ok |
| F: nota repetida en el paso siguiente | paso 0 dur **2/16**, paso 1 dur **8/16**; el segundo Note Off no toca el primer grupo | ok |
| G: tecla mantenida 4409 muestras (10 %→90 % del paso) | grabado **13/16 = 4478 muestras**; error **+69 muestras = 1,56 ms**, dentro de 1/16 de paso (344 muestras) | ok |
| H: el tempo a 137 BPM, 1024 pasos de 1/16 | el paso es **4828** muestras (exacto 4828,467): se pierden **478 muestras = 10,84 ms** en 1024 pasos | medido, **no corregido** (§5) |

**Error medido antes/después, caso A:** la colocación por bloque metía hasta 3/32 de paso de error donde el
intérprete no lo puso: **517 muestras ≈ 11,7 ms**. Con la edad del flanco el error de colocación es 0 en el modelo
(el valor grabado es el tocado, redondeado a 1/32 de paso = 172 muestras = 3,9 ms como máximo).
**Caso B:** un evento del segundo tercio del paso podía caer en el paso siguiente si el bloque lo procesaba tarde:
**un paso entero, 125 ms**. Ya no ocurre.

Límite conocido y declarado: la rejilla de grabación es de **1/32 de paso** para el sitio y **1/16 de paso** para la
duración; no es continua. Es la resolución del modelo de datos (4+1 bits y 4 bits en el propio `step_t`, sin RAM
nueva), y es la que la fase prohíbe empeorar: no se movió.

## 3. La tira de pasos del pie: `firmware/src/ui_draw.c`

Antes: la tira mostraba **solo 16 pasos** (la página del cursor o la que suena) y los pasos 17..64 vivían detrás de
los pips de página. Ahora:

- **1..16 pasos**: idéntico a antes, misma geometría (barras de 9 px, 13 px de paso, marcas en la fila 14). El dibujo
  con 16 pasos no cambia ni un píxel.
- **17..64 pasos**: la tira reparte el patrón en **dos filas de igual ancho** (`cols = ceil(len/2)`), con las barras
  más estrechas (9 px hasta 4 px) dentro del **mismo alto de 16 px**. Todos los pasos del patrón están a la vista y
  todos se pueden editar con las teclas de paso; los pips siguen diciendo en qué página está el cursor, y la marca
  del paso que suena y la del paso editado siguen ahí.
- Sin RAM nueva, sin asignaciones, sin estructuras: se calcula la rejilla al dibujar. `step_t` sigue en 17 B.
- El tope técnico es **NSTEP = 64** (`core.h:218`), verificado en el código, y la tira lo representa entero.

Capturas: `C:/tmp/steps/cmp4.png` (16 / 32 / 64 pasos, recorte de la zona del pie, ×4). Es el render de host de
las fuentes reales, **no** la unidad: miré las tres y en las tres se distinguen las barras de nota de los escalones
vacíos, y los 64 pasos caben enteros.

## 3b. Defecto encontrado y no corregido: el tempo trunca y lo acumula

`beat_samples()` (`fx.c:1087`) calcula el pulso como `FS * 60 / bpm`, una división entera, y `div_samples()` lo
vuelve a truncar al dividir por la rejilla. El resultado es estable (no tiembla), pero es más corto que el real:
a 137 BPM un 1/16 dura 4828 muestras donde el exacto es 4828,467. Ese tercio de muestra **se acumula**: 1024 pasos
pierden 478 muestras, **10,84 ms**, y en una sesión de cuatro minutos a 137 BPM (2192 pasos de 1/16) son unos
23 ms. A 120 BPM no pasa
(22050 cabe exacto), que es por qué no se había visto.

No se corrigió en esta ventana por una razón concreta: el arreglo correcto es un acumulador de resto en el
transporte (longitud en 1/1024 de muestra por pista, que alterna 4828 y 4829 sin perder la media), y eso toca
`seq_tick`, el reloj del clic y el arranque de las seis pistas -- el corazón del audio. Y tiene un filo que no se
puede ignorar: hoy el clic usa `div_samples()` igual que las pistas, así que ambos se quedan cortos **juntos**;
arreglar solo las pistas las separaría del clic 10,8 ms cada 1024 pasos, que es peor que el defecto. El arreglo
bueno es del transporte entero, no de una pista. La fase prohíbe introducir
bloqueos o interrupciones en esa ruta y no quedaba tiempo para cambiarla con la cobertura que necesita. Queda
medido, con su prueba (`seq_timing_test` caso H) para que el arreglo se pueda verificar: la prueba exige hoy el
límite real y pasará a exigir cero deriva cuando se haga.

## 4. Pruebas ejecutadas [HOST]

| prueba | resultado |
|---|---|
| `seq_timing_test` (nueva) | **0 problemas**, 10 comprobaciones |
| `seq_dur_test` | all passed |
| `seq_hold_test` | all passed |
| `seq_overdub_test` | all passed |
| `seq_tools_test` | all passed |
| `render` con 16 / 32 / 64 pasos | la tira dibuja lo que se describe en §3 |
| barrido completo (`ui_render build/sweep`) | **232 pantallas × 27 paletas, 0 hallazgos de lint**, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris |
| alineación del barrido | **4 503 748 medidas, 0 fuera por 1 px** |
| `tests/ui_pixels.py build/sweep` | no se pudo comparar contra las referencias: no hay juego de frames de referencia para ese directorio (no se declara nada sobre él) |

## 5. Lo que no se pudo verificar

- **[TARGET]** el enlace del AC791N sigue en rojo: `region 'XIP' overflowed by 1410 bytes`. Esta fase **suma** código
  (la rejilla nueva) y no lo resta, así que el desborde no mejora; no hay `budget.json` ni mapa por módulo.
- **[FÍSICO]** nada: sin unidad no hay latencia percibida, ni pop, ni respuesta táctil real que declarar.
- La resolución de 1/32 y 1/16 es del modelo; no se probó con un teclado MIDI real conectado.
- **Release: no.** Gate obligatorio (target) en rojo.
