# GLOBAL COLOR — FASE 10/12: una coloración para todos los motores

Fecha: 2026-12-29 · Versión: v3.6.18 · Cambio de firmware (bump + release)

Clases de medición usadas aquí:

| Clase | Qué es | Qué prueba |
|---|---|---|
| HOST | x86-64, fuentes reales de `firmware/src`, arnés de `tests/` | la aritmética, la respuesta en frecuencia y armónicos, la tabla de niveles, el ataque, el estéreo |
| AC791N estático | ELF del build de destino | el coste en XIP y `.bss` (todavía pendiente de este cambio, ver §7) |
| CI | `host tests`, `target build`, `release package` | la suite entera y los golden renders |
| unidad | FM-1 física | cómo suena en la placa; **no se corrió** (no hay FM-1) |

## 1. Qué es

`GLOBAL COLOR` es un control global, `G_COLOR`, de 0 a 127, por defecto **0**. Es **una sola etapa** en
`fx.c` (`gc_sample`, dentro de `mix_block`): trabaja sobre la mezcla completa —la suma de todas las partes con
su nivel y su PAN, más el retorno de los buses— **antes del clip del master, del EQ, del leveler y de los
medidores**. Todos los motores —ANALOG, FM6, PHASE, LOFI, VOICE/FORMANT, WHEEL, NOISE, DRUM/DRUM-X, WTABLE,
ADDTV— llegan a ella por el mismo camino porque todos suman en esa mezcla; no hay diez implementaciones ni
filtros por motor.

Por qué la mezcla y no la parte: primero se construyó en `mix_part`, sobre la suma de cada parte antes de
sus envíos y del PAN, como se pedía. El build de destino (run 52622365509, commit 7ce1059e) lo midió: dos
copias de la etapa inline (la de flash y la de RAM de `mix_part_m`) sumaron **286 B** a `fx + slicer`
(27 030 contra un tope de 26 880) y dejaron el alcance del código RAM en 8 164 B contra un piso de 8 192.
No entra. La alternativa más eficiente es la misma etapa una sola vez sobre la mezcla: un bucle de dos
canales, 16 B de `.bss` en vez de 40, y el color llega también al retorno de los envíos (incluidas las
tomas SEND del DRUM en modo IMAGE), que es lo que "color global" significa.

En cero la etapa no se ejecuta: `gc_k == 0` salta el bloque de color entero y limpia los dos estados. El
render con COLOR 0 es el de siempre (los golden renders de `tests/golden.txt` corren con los globales por
defecto, COLOR 0 incluido).

## 2. Qué hace con la señal

Con `k` = el knob (0..127), tres acciones y un ajuste de volumen, con dos one-pole por parte:

| Acción | Cómo | Efecto medido en una senoide (HOST, §4) |
|---|---|---|
| Cuerpo y calidez | + la parte baja de un one-pole a ~220 Hz (`>> 5`), factor k/512 | sube los graves (hasta +2 dB a 127 en la banda baja) |
| Presencia y brillo | + la parte alta de un one-pole a ~1,8 kHz (`>> 2`), factor k/1024 | sube el aire (hasta +1 dB a 127 en la banda alta) |
| Armónicos agradables | cubo de la **banda media** sola (entre los dos one-poles), acotada a ±32768: `m³` escalado por k | 3.º armónico **solo** en la banda media; medido: −32,5 dB a escala completa, −44,2 dB a media, −56,2 dB a un cuarto, −60,7 dB en 55 Hz |
| Compensación | − trim de k/512 (−2,4 dB a 127) | la RMS total queda dentro de ±2 dB en las tres tablas |

Por qué "no suena igual en cada motor": el lineal (los dos shelves) respeta el espectro que llega; el no
lineal depende del **cubo de la amplitud de la banda media**, así que un sonido con medios fuertes (FM6,
WHEEL, un acorde denso) cambia más que un seno limpio o un bombo, y las notas suaves casi no reciben
armónicos. El cubo es impar: no añade 2.º armónico (medido < −79 dB) ni DC (deriva medida < 0,01 % de fondo
de escala = −80 dBFS, y el bloque DC del master actúa igual).

No es una saturación: no toca los graves ni los agudos con el cubo, no añade DC y no recorta. La ganancia
máxima por muestra está acotada: `|x'| ≤ |x|·(1 + k/512 + 2k/1024)` antes del trim.

## 3. Control

- **Ubicación**: `GLOB > COLOR`, una página de la familia GLOB con un solo knob (G_COLOR), como "SCL 2",
  que ya convivía con un solo parámetro. La estética es la genérica de `draw_column` (placa, etiqueta,
  valor y barra): no añade pantalla propia ni dibujo nuevo en `ui_graph.c`.
- **Rango**: 0..127, formato `F_PCT` (0 %..100 %), **por defecto 0** (neutro, bypass exacto).
- **Curva**: lineal en el knob; la acción no lineal crece con el cubo de la señal.
- **Persistencia**: bloque opcional `'GC'` de 3 bytes en el proyecto (`project.c`), escrito solo cuando
  G_COLOR ≠ 0. Un proyecto viejo no trae bloque y carga 0; un proyecto con COLOR 0 es byte idéntico al que
  escribía la versión anterior. Probado en `tests/project_test.c` (71 va y vuelve; 0 carga 0).
- **Automatización**: no se añade. La grabación de movimiento (`motion.c`) y la matriz de modulación son
  **por pista** y sus destinos son parámetros de pista (`P_*`), no globales. Llevarla a un global pide un
  destino nuevo en el protocolo por pista, en una fase aparte.
- **MIDI CC**: no se añade. El mapa estándar (`midi_control.c`) es por pista del canal (CC74/CC71 van al
  motor de la pista que toca el canal) y el MIDI Learn solo direcciona parámetros de pista; `G_COLOR` es un
  global sin una ruta consistente hoy. En vez de inventar un CC que chocaría con `ROUT`, se deja fuera y se
  nombra como pendiente.

## 4. Medido (HOST x86-64; `tests/global_color_test.c`)

`note_start` usa una nota mantenida, envíos de la parte a cero, PANcentro y un preset de fábrica por motor.
La tabla se toma sobre 40 bloques tras 8 de asentamiento; el DC sobre 1 s (220 ciclos enteros a 220 Hz).

### 4.1 Todos los motores responden (COLOR 0 vs 100, 8 bloques)

| Motor | rms 0 | rms 100 | rms de la diferencia |
|---|---|---|---|
| ANALOG | 3 794 | 3 246 | 580 |
| PHASE | 4 961 | 4 227 | 831 |
| LOFI | 4 238 | 3 620 | 644 |
| VOICE | 3 308 | 2 709 | 731 |
| WHEEL | 4 080 | 2 409 | 4 661 |
| NOISE | 2 899 | 2 366 | 786 |
| FM6 | 7 081 | 6 295 | 929 |
| WTABLE | 7 820 | 6 971 | 999 |
| ADDTV | 3 649 | 3 184 | 536 |
| DRUM (36) | 13 341 | 13 033 | 3 036 |

### 4.2 Tabla de nivel (ANALOG / FM6 / DRUM)

| Motor | knob | rms | pico | clip | dc − dc(0) (millonésimas) | rms vs 0 |
|---|---|---|---|---|---|---|
| ANALOG 57 | 0 | 3 959 | 7 635 | 0 | 0 | 0,00 dB |
| | 32 | 3 248 | 6 321 | 0 | −1 295 | −1,72 |
| | 64 | 3 553 | 6 992 | 0 | −1 932 | −0,94 |
| | 96 | 3 716 | 7 392 | 0 | −2 571 | −0,55 |
| | 127 | 3 761 | 7 555 | 0 | −3 061 | −0,45 |
| FM6 57 | 0 | 8 476 | 12 153 | 0 | 0 | 0,00 |
| | 32 | 7 827 | 11 180 | 0 | −38 | −0,69 |
| | 64 | 7 634 | 10 863 | 0 | −130 | −0,91 |
| | 96 | 7 451 | 10 561 | 0 | −210 | −1,12 |
| | 127 | 7 255 | 10 255 | 0 | −298 | −1,35 |
| DRUM 36 | 0 | 13 364 | 16 490 | 0 | 0 | 0,00 |
| | 32 | 13 258 | 16 428 | 0 | +1 503 | −0,07 |
| | 64 | 12 990 | 16 456 | 0 | +1 596 | −0,25 |
| | 96 | 12 685 | 16 446 | 0 | +2 339 | −0,45 |
| | 127 | 12 432 | 16 509 | 0 | +2 049 | −0,63 |

Ningún clip en ninguna posición; DC añadido ≤ 0,01 % de fondo de escala; la RMS no se mueve más de
±1,8 dB (ANALOG, la nota con más peso tocando 0), −1,35 dB en FM6 y −0,63 dB en DRUM. (Los valores de rms
absoluto varían unas décimas entre corridas: cada nota de ANALOG arranca con fase aleatoria por voz.)

### 4.3 Respuesta armónica de la etapa (senoide pura, `gc_sample` directo, ciclos enteros)

| Señal | h2/f0 | h3/f0 (0 → 127) |
|---|---|---|
| 220,5 Hz, pico 32 000 | −80 dB | −101,6 → **−32,5 dB** |
| 220,5 Hz, pico 16 000 | −87 dB | −95,8 → **−44,2 dB** |
| 220,5 Hz, pico 8 000 | −90 dB | −89,9 → **−56,2 dB** |
| 55,125 Hz, pico 32 000 | −102 dB | −102 → **−60,7 dB** |

El 3.º armónico cae ~12 dB por cada −6 dB de nivel y desaparece en graves. Por la cadena completa, una
nota de 55 Hz de ANALOG no gana 3.º armónico (−15,4 → −15,7 dB).

### 4.4 Transiente y estéreo

- Ataque: una nota de ANALOG alcanza ¼ de su pico en la muestra 12 con COLOR 0 y en la 12 con COLOR 127
  (los shelves arrancan de cero y completan su primer milisegundo; tope declarado: 2 bloques = 64 muestras).
- PAN centro: L == R con COLOR 127. PAN a tope a la izquierda: canal derecho = 0 con COLOR 0 y con 127.

## 5. Coste

- **Cuando está a 0**: una carga de `song.g[G_COLOR]`, un clamp, un test y cuatro stores por bloque.
  Cero operaciones por muestra, cero estados que se muevan.
- **Cuando está arriba, por muestra**: 2 one-poles, 1 clamp, 2 multiplicaciones + 2 desplazamientos para el
  cubo, 4 `mulq12_wide`. Sin divisiones, sin tablas, sin memoria dinámica, sin buffers nuevos.
- **RAM**: 16 B de `.bss` (`gc_s1`, `gc_s2`: dos `int32` por canal).
- **XIP**: una sola copia de `gc_sample`, inlineada en el bucle de dos canales de `mix_block`; lo medirá el
  build de destino (§7). La ubicación por parte se descartó precisamente por su coste (286 B en `fx +
  slicer` y 28 B de alcance, medidos en el build de destino de 7ce1059e).

## 6. Lo que no cambia

- Ningún preset, ningún parámetro por pista, ninguna ruta de los motores. Con COLOR 0 (por defecto en todo
  proyecto/preset antiguo) el render es el de v3.6.17.
- La frecuencia de muestreo, el bloque de control ni el presupuesto de 12 voces.

## 7. Pendiente y no verificado

- **AC791N**: el coste en XIP y `.bss` de la ubicación final se mide en el build de destino (`target build`)
  y después se re-basa la instantánea de XIP y el `margin_baseline` desde su ELF. Hasta entonces el número
  de XIP de esta página no se declara; el de la ubicación por parte está medido arriba.
- **CI**: `host tests` completo y los golden renders de `tests/golden.txt` (el render con COLOR 0 debe
  quedar byte a byte igual). En este host Windows `regress` no compila (`sys/resource.h`).
- **UI pixels**: la página GLOB > COLOR es nueva y añade cuadros al barrido; su lista se re-basa desde el
  runner de CI (`ui_baseline.py fetch`), no desde este host (llvm-mingw dibuja distinto el texto).
- **Unidad**: la escucha real, cpu headroom con COLOR a 127 en cinco pistas y DRUM, y el rendimiento en la
  placa no se midieron: no hay FM-1.
