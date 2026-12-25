# FASE 5/10 — audio, rendimiento real y estabilidad

Fecha: 2026-12-25. Versión del firmware: v3.5.68 (`cbc9daa`); el arreglo del test de pops va en `6ad7d09`.

## 1. Qué se midió y con qué

La fase pide medir los caminos críticos del audio antes de tocar el DSP. Había dos formas y sólo una sirve en esta
máquina:

- **Tiempo de bloque.** Es lo correcto y ya existe: `tests/load_max_test.c` cronometra cada bloque con el reloj
  monótono y juzga el peor bloque contra los 725 µs del dispositivo. **No se pudo enlazar aquí**:
  `ld.lld: undefined symbol: clock_gettime64` con este llvm-mingw. Es una limitación de la máquina, no del proyecto
  (`tests/run_tests.sh` lo corre en CI, donde sí enlaza). Así que no hay número de µs nuevo de esta ronda en HOST.
- **Conteo de llamadas por bloque.** No depende del planificador, y eso es lo que hacía falta: dice *dónde* está el
  trabajo aunque no diga cuánto cuesta. Es lo que se agregó esta ronda:
  `tests/prof_calls.c` (compilado con `-finstrument-functions -fno-inline`) sobre la escena de la fase: cinco pistas
  con preset, todas las pistas al 100 %, transporte corriendo, doce voces tomadas y un bloque de calentamiento fuera
  de la cuenta.

```
clang -O1 -w -fno-inline -finstrument-functions -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests \
      -o build/host/prof_calls tests/prof_calls.c -lm
build/host/prof_calls > /c/tmp/calls.txt
llvm-nm -n --defined-only build/host/prof_calls > /c/tmp/nm.txt
python3 tools/prof_calls_report.py /c/tmp/calls.txt /c/tmp/nm.txt
```

Clase de evidencia: **HOST, x86-64, sobre las fuentes reales**. No es tiempo de dispositivo y no se usa como si lo
fuera. `-fno-inline` es la distorsión propia de la herramienta: convierte en llamada lo que el build real inlinea, así
que la tabla **ordena el volumen de trabajo, no el costo**.

## 2. Medición (después de esta ronda; antes no había ninguna)

64 bloques, 367 136 llamadas instrumentadas, 159 funciones distintas. Las primeras, por bloque:

| llamadas/bloque | función | dónde |
|---|---|---|
| 892 | `mulq15_i` | `dsp.c`, el producto Q15 del mezclador y de los motores |
| 820 | `mulq15` | `dsp.c`, la misma cuenta por la interfaz no inline |
| 420 | `clamp_i` | saturación por muestra |
| 384 | `fm6_sin` | `fm6_core.c`, **12 por muestra** |
| 335 | `clamp` | saturación por muestra |
| 256 | `mulq15_wide` | `dsp.c`, el producto que no cabe en Q15 |
| 256 | `clamp_sym` | saturación simétrica |
| 238 | `mslot` | `mod.c`, la celda de la matriz de modulación |
| 165 | `sine_i` | tabla seno de los motores oscilatorios |
| 160 | `softclip` | etapa de saturación |
| 128 | `voice_amp`, `amp_at` | envolvente por voz |
| 101 | `osc_sine` | oscilador seno |
| 96, 64 | `cho_tap`, `dc_pole`, `osc_saw`, `blep`, `pd_cos`, `dc_block`, `pd_wave` | coro, DC, dientes de sierra, PD |

## 3. Qué dice y qué descarta

- **`fm6_sin` no es el problema que parecía.** 12 llamadas por muestra es el algoritmo: seis operadores, dos usos
  cada uno. Y no es una función trascendente: ya es **tabla de 1 024 puntos con interpolación lineal** (línea 100 de
  `fm6_core.c`). No hay ganancia obvia ahí sin tocar la calidad.
- **El volumen está en los productos Q15 y en la saturación.** `mulq15` + `mulq15_i` son 1 712 por bloque (~53 por
  muestra) y `clamp` + `clamp_i` + `clamp_sym` 1 011 (~32 por muestra). Eso es el mezclador y las voces haciendo su
  trabajo, no una redundancia.
- **El candidato más grande se midió y NO se puede hacer.** `FM6_OP_LOOP` hace el producto contra el seno en
  **64 bits** (`(int64_t)fm6_sin(PH) * g >> 15`), y era el primer sospechoso: en un DSP de 32 bits eso son varias
  instrucciones por muestra por operador. La pregunta era si el producto cabía en 32 bits, y la respuesta es que no:
  `fm6_exp2` (`fm6_core.c:84`) devuelve `m >> (i > 5 ? 1 : 6 - i)` con `m` una mantisa Q24, así que en la parte alta
  de su rango la ganancia llega a **≈ 2^23**, y un seno de 2^15 por una ganancia de 2^23 es 2^38. El producto de 64
  bits se queda: es necesario, no un descuido. Queda cerrado, con la medición en la mano.
- **Un candidato menor sigue abierto**: `mslot` (238 por bloque, ocho celdas por pista y por bloque) indexa con una
  comparación cada vez, y `mod.c` ya tiene `mslot_at` para la misma cuenta. No se tocó: no hay número de tiempo que
  diga que pesa, y en el build real es un `static` que el compilador ve entero.

## 4. Lo que sí cambió esta ronda

- **`tests/prof_calls.c`** y **`tools/prof_calls_report.py`**: la medición de arriba es reproducible en una máquina.
  No se registran en `tests/run_tests.sh` porque necesitan banderas de compilación distintas a las del resto y no
  juzgan nada: son una herramienta, y como tal se describen aquí con el comando exacto.
- Nada del DSP cambió. Un cambio en el camino de audio sin la prueba de rango sería una apuesta con la calidad, y la
  fase pide lo contrario.

## 5. Límites de hardware y pendientes

- **No hay FM-1 en esta sesión.** Todo lo de arriba es HOST salvo lo que dice CI. Nada se flasheó ni se tocó.
- **Tiempo en dispositivo**: sigue siendo `tests/target_budget.py` en el build dirigido (~7 min en CI). Es la única
  clase que puede decir si el AC791N cumple los 725 µs.
- **`load_max` en esta máquina**: no enlaza (`clock_gettime64`). Su número de µs sigue llegando sólo por CI.
- Pendiente medido, en orden de valor: (a) probar el rango de la ganancia de FM6 y, si está acotado, el producto de
  32 bits; (b) hoistar `mslot`; (c) volver a correr `prof_calls` después de cada uno para ver el conteo bajar.
