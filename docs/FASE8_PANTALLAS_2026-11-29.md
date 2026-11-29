# FASE 8/10 — pantallas con poco contenido y lo que dicen sus gráficos (2026-11-29)

Octava de las diez fases. Pide barrer todas las páginas y paletas con `ui_render`, clasificar cada pantalla y
arreglar las que **desaprovechan espacio** o **no explican** lo que el instrumento está haciendo, leyendo siempre
los valores que usa el DSP. No se repiten AUTO LIST ni AUTOMATION (fases 5 y 6).

## 1. El barrido, y lo que ya está medido

`tests/ui_render.c` dibuja el firmware real sobre sus stubs: **210 pantallas × 22 paletas** (GREY, MONO, GREEN,
PAPER, NIGHT, GAMMA, QUANTUM, LARGE…, más LINE y LARGE-LINE), el barrido de páginas y valores de cada columna, las
tiras de dígitos rodantes, los 32 algoritmos de FM6 y las pasadas de `--regions`, `--idle`, `--bands`, `--headers`,
`--announce` y `--fxanim`. De ahí salen tres veredictos por pasada, no opiniones:

- **lint de disposición**: 210 pantallas × 22 paletas, cajas de texto fuera de pantalla, tapadas, solapadas o
  cortadas por su celda — **0 hallazgos**.
- **GREY / MONO**: cada píxel gris y cada píxel neutro — **0 fuera**.
- **alineación**: 4 246 848 medidas en 75 lugares — **0 desviadas 1 px o más**.

O sea: la fase no podía ser "arreglar lo roto" —el barrido no tiene nada roto— sino **qué falta en lo que se ve**.

## 2. Clasificación del inventario

| Clase | Ejemplos revisados | Veredicto |
|---|---|---|
| Completa y funcional | HOME, MASTER, MASTER EQ, EDIT > FILTER (+ SHELF/NOTCH/VOWEL/SCREAM), OP ENV, TILT, EDIT > ANALOG/PHASE/LOFI/NOISE/WHEEL/ADDITIVE, MIXER, MENU, SPLASH, ABOUT | el espacio libre es **marco** (retícula, guías, suelo): se deja |
| Correcta pero visualmente pobre | **FM6 EDIT 1/2, ALG 01/05/22/32, OP LEVEL** | el gráfico decía *si* un operador suena, no *cuánto*: **cambiado** |
| Con espacio desaprovechado | **PATTERN, SHIFT** (y STEP con patrones cortos) | 16 pasos en una tarjeta de cuatro filas: 75 % negro y dos muñones: **cambiado** |
| Con información insuficiente | listas vacías | ya resueltas antes de esta fase: `presets_nofav` dice "NO FAVORITES / LIST ALL TO ADD SOUNDS", `song_empty`, `roll_empty`, `scenes_empty` y `motion` explican qué hacer |
| Con estados de error/inactividad mal explicados | `batt_*`, `message_nofile`, `monitor` | correctos: dicen el estado y la acción |
| Gráficos que no representan el comportamiento real | FM6 (niveles), PATTERN (dinámica) | los dos de esta fase |

## 3. FM6 — el nivel de cada operador, en su caja

El gráfico ya dibujaba el algoritmo (32 chárters, rutas, portadoras, lazo de feedback, bus) y distinguía *encendido*
de *apagado*: un operador a nivel 0 iba en DIM. Pero **un carrier al 12 % y otro al 99 % dibujaban la misma caja**, y
el balance entre portadoras y entre moduladores —lo que decide el timbre— quedaba sólo en las cuatro columnas.

Ahora, dentro de cada caja y bajo su numeral, va **una barra del nivel de salida del operador** (`FP_OL`, 0..99, el
valor que `FM6_ALG` multiplica su seno): se llena de izquierda a derecha, 17 px = 99. Girar MLVL la hace crecer en
el sitio, y las seis barras a la vez leen el balance de la voz.

Y una ruta de un modulador **a nivel 0** —que en el DSP no modula nada— se dibuja **DIM**, no con el color de las
que sí suenan: el gráfico dice la verdad del algoritmo, no su topología sola.

## 4. PATTERN y SHIFT — la tarjeta que era un campo negro

`graph_steps` dibujaba **cuatro filas fijas de barras de 14 px**, y sólo las del largo del patrón. Un patrón de 16
pasos —el de por defecto, y el de casi todo el mundo— dejaba tres filas vacías: la tarjeta parecía una página a
medio hacer. Dos cambios, los dos leyendo el secuenciador:

1. **Las filas que el patrón necesita ocupan la tarjeta**: una fila de barras altas para 16 pasos, dos para 32,
   cuatro para 64, con la misma x por barra (la retícula y la alineación no se mueven).
2. **La altura de la barra es la velocidad del paso** (`step_t.vel`): antes todas medían lo mismo y la dinámica
   sólo se veía en el color; ahora 30 y 127 se distinguen por tamaño, ancladas al suelo de su fila.
3. **Una retícula detrás**: suelo por fila, separador en cada tiempo (cuatro pasos, el primero más marcado) y una
   marca por paso — el mismo lenguaje que ya usa CHANCE, y lo que hace que la tarjeta se lea como un compás y no
   como un campo negro. No es adorno: es la geometría del propio patrón.

Las tres son geometría y valores reales; ninguna animación, ningún número inventado.

## 5. Medidas

| Medida | Antes | Después |
|---|---|---|
| lint de disposición (210 × 22) | 0 hallazgos | **0 hallazgos** |
| alineación (75 lugares) | 0 desviadas | **0 desviadas** (4 246 848 medidas) |
| GREY / MONO | 0 píxeles fuera | **0 píxeles fuera** |
| frames del baseline de píxeles | 3 353 | **3 353**, re-grabados a propósito (ver abajo) |
| imagen AC791N | 575 928 B | **576 264 B** (+336 B; 7 348 libres) |
| `.data+.bss` | 86 108 B | **86 108 B** (sin RAM nueva) |
| `mix_block` / `BLOCK_PATH` | 116 / 34 171 | **116 / 34 171** (el DSP no se toca) |

El baseline `tests/ui_pixels.txt` se regeneró con `--update` **a propósito**, por dos razones que conviene dejar
escritas: los gráficos de FM6 y la retícula de PATTERN/STEP cambian píxeles (113 frames), y el baseline arrastraba
además 64 frames desfasados por la cadena de versión del splash y ABOUT (se renderizó con `FELUCCA_VERSION` tomada
de `firmware/src/felucca.c`, como hace `build.sh`). Los dos motivos son visibles en el commit.

## 6. Lo que no se repitió, y lo que no se pudo hacer

- **AUTO LIST y AUTOMATION** no se tocaron: recibieron su contenido en las fases 5 y 6.
- **MASTER, FILTER, SHIFT, PATTERN, TILT**: se revisaron primero, como pedía la fase. MASTER (curva de clip, PUNCH,
  DUCK, medidores L/R), FILTER (respuesta con guías) y TILT (curva de detune) ya estaban completos; SHIFT y PATTERN
  compartían el defecto de `graph_steps` y es lo que se arregló.
- **`.fwsc`, WASM, emulador, Web Studio, instalador, manifiestos, checksums, sitio y Firmware Hub**: en este entorno
  no hay `emcc` ni `build/emu/`, y `tools/make_release.py --sync` se niega a inventarlos. El firmware, el barrido, el
  baseline de píxeles y esta documentación están listos; el resto del ciclo sincronizado queda pendiente, y **no se
  publica**.
- **Clase de la evidencia**: son renders del propio código de dibujo del firmware corriendo en host x86 (los mismos
  `.c` que el AC791N compila), no capturas de una FM-1 física. Ninguna cifra es de unidad.
