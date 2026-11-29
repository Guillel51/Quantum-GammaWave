# FASE 6/10 — profundidad sonora de los motores (2026-11-29)

Sexta de las diez fases. No repite PHASE RECT, NOISE RING, ANALOG SYNC/SUB ni ADDITIVE DRAW: estudia los diez
motores que quedan, elige los que tienen menos profundidad sonora real y añade **tres** cosas: los dos candidatos
que pedía la fase (rotor de WHEEL, articulación de VOICE) y una sola mejora complementaria (WTABLE FOLD).

## 1. Los diez motores, por lo que de verdad controlan

Leído de los descriptores de cada motor (`eng_*.c`, el bloque `edit[]`) y de su DSP. La columna «efectivo» cuenta
sólo lo que cambia el sonido; los tres últimos de cada motor son sus CHARACTER.

| Motor | Los ocho P_E | CHARACTER | Lo que le faltaba |
|---|---|---|---|
| ANALOG | WAVE DETUNE MIX NOISE CUT RES DRIVE INT | SYNC, SUB, MORPH | nada de esta fase (SYNC/SUB ya hechos) |
| PHASE | WAVE WAVE2 DCW ENV DETUNE LINE SUB FB | RECT, …, MORPH | nada de esta fase (RECT ya hecho) |
| FM6 | ALG FB MOD RATIO MEG VMOD DETUNE SLOT | 2 propios | ya es el motor más ancho: 6 operadores, 33 algoritmos |
| LOFI | CHIP WAVE DUTY CRUSH CUT VIB BEND MASK | 2 propios | cubierto |
| VOICE | VOWEL VOWEL2 TALK SHIFT BUZZ BREATH Q RAND | F3+, ARTIC, NASAL | **la transición tenía una sola curva** |
| WHEEL | REG SUB BODY TOP PERC CLICK DRIVE ROTOR | LEAK, ROTOR+, P.DCY | **el rotor tenía tres estados rígidos** |
| NOISE | MODE COLOR FREQ PEAK TRK DENSE DRIFT CRUSH | 2 propios + MORPH | cubierto (RING nuevo) |
| DRUM-X | MORPH TUNE TONE DECAY NOISE FM ENV FOLD DRIVE | IMAGE, … | cubierto (OCHT/BEND/FOLD recientes) |
| WTABLE | MORPH DETUNE UNI SUB CUT RES DRIVE HARM | WARP, POSMOD, MORPH | **tres modos de lectura, ninguno de plegado** |
| ADDITIVE | SPECTR TILT DECAY STRETCH CUT RES DRIVE SUB | 2 propios | cubierto (DRAW reciente) |

Parámetros que **no** cuentan como profundidad, aunque ocupen un mando: en WHEEL, `SUB`/`BODY`/`TOP` son
`clamp(registro + valor, 0, 8)`, así que sus valores 8..127 dan todos el mismo barrido, y `PERC` se indexa con
`% 7` (7..127 idénticos). Son rangos muertos que **no** se pueden reasignar: un preset antiguo con SUB=127 suena
hoy como SUB=8 y tiene que seguir sonando igual. Quedan documentados, no tocados.

## 2. El límite de almacenamiento, medido antes de diseñar

`P_COUNT` está en **127 de los 127** ids que el motion de 7 bits y los stores pueden nombrar (`core.h`), y el
banco CHARACTER no tiene hueco libre: cada motor dispone de dos cantidades (`P_X0`, `P_X1`) más `P_XCH`, porque
`P_X2`/`P_X3` son del LFO de la pista (`LFO SLEW` / `LFO INVERT`) y los lee `track_lfo_tick` para todos los
motores. Comprobado motor por motor: ninguno tiene un cuarto slot al que mudarse.

Consecuencia: **ni un noveno parámetro ni un CHARACTER nuevo**. Las tres mejoras amplían el significado de un
valor existente y dejan intacto el de todos los antiguos.

## 3. WHEEL — el rotor como velocidad, con volante

Antes: `ROTOR` era un enum de tres estados (`OFF`, `SLOW`, `FAST`) y el DSP hacía `p[P_E7] % 3` para elegirlo.
Ahora: `ROTOR` es **0..127** — `0` OFF, `1` SLOW, `2` FAST con **la misma velocidad y el mismo easing**, y de `3`
en adelante los mismos dos rotores siguen subiendo, en continuo, hasta **2.25x FAST** (el agudo 15.07 Hz, el grave
13.05 Hz). Por encima de `2` el volante pesa más: el desplazamiento del suavizado crece con la velocidad pedida,
así que un cambio llega como un swell y no como un escalón.

Medido (`tests/fase6_engines_test.c`, host x86, el mismo C del firmware):

| | antes | después |
|---|---|---|
| `ROTOR` 1 (SLOW), primer bloque desde parado | `DRW_ROT_SPD[0][1] >> 9` | **idéntico** (9728 vs 9728) |
| `ROTOR` 2 (FAST), primer bloque desde parado | `DRW_ROT_SPD[0][2] >> 9` | **idéntico** (81483 vs 81483) |
| velocidad a 127 | no existía | 15.07 Hz (FAST 6.70 Hz), monótona en todo el recorrido |
| primer bloque a 127 contra FAST | — | menos de 2x el paso de FAST (llega por el volante) |
| profundidad de AM a 1, 2, 8, 32, 64 y 127 | — | 49, 50, 52, 50, 52, 52 % — modula en todos |

`ROTOR+` (CHARACTER 2) sigue multiplicando la velocidad como antes, y `ROTOR` 0 sigue apagando el rotor y
poniendo el efecto a cero.

## 4. VOICE — el signo de TALK elige la curva

Antes: `VOWEL -> VOWEL2` sobre `TALK`, con una única curva (arranca rápido y se asienta). Ahora: `|TALK|` es la
tasa de siempre y **el signo elige la curva** — positiva, la de antes; negativa, la contraria: la voz sostiene la
primera vocal y forma la segunda tarde (un suspiro, un portamento con caída). `TALK` 0 sigue siendo OFF.

Medido: con `TALK = +8` y `-8`, misma nota, misma tasa, primera a segunda vocal, la diferencia entre las dos
formas de onda durante la transición es el **8,5 % del nivel de la propia señal** (medido sobre 0,2..2,5 s, Goertzel
y diferencia muestra a muestra), y las dos **llegan** al segundo vowel (progreso 16 777 216 de 16 777 216 a los
3 s con `-40`). `BREATH` y `ARTIC` no se tocan: la respiración consonántica ya tenía su ruta (FASE 2) y no se
duplica.

Coste de interfaz, dicho: `TALK` pasa de `F_TIME` (mostraba ms) a `F_INT` (−127..127), porque el campo `fmt` del
descriptor está lleno (0..15) y un flag nuevo no cabe sin ensanchar la fila que la FASE 3 dejó en 12 B. El valor
se lee como número; la tabla de tasas no cambió.

## 5. WTABLE — un cuarto modo de lectura: FOLD

La mejora complementaria, tomada de la idea de plegado de Braids y aplicada a un motor que QG ya tiene: `MODE`
gana **FOLD** (valor 4, añadido al final, así que todo modo guardado 0..3 conserva el suyo). La onda leída pasa por
un plegador triangular **sin rama y sin bucle**, exacto para cualquier amplitud que produzca la ganancia
(`wt_fold`: módulo de dos escalas completas y la segunda mitad espejada), con la profundidad en el mando. No mueve
el punto de lectura de la tabla, así que **no cambia la afinación**.

Medido, a la misma profundidad: brillo (RMS de la primera diferencia sobre el RMS de la señal) **0.071 con FOLD
frente a 0.029 con SINE**; la fundamental sigue (2 179 frente a 1 665 en el Goertzel a 130.81 Hz, nota 48); pico
16 473, DC −10, nada en fondo de escala. En UNI los dos osciladores se pliegan por separado, para no perder el
batido.

## 6. Compatibilidad, probada

- **316 renders golden: 0 cambiados** (`tests/regress`), que es la prueba de que ningún preset ni proyecto
  existente suena distinto.
- `ROTOR` 1 y 2 no sólo dan la misma velocidad: dan **el mismo primer paso del suavizado**, comprobado contra la
  recurrencia antigua.
- `TALK` 0..127: misma tabla de tasas, misma curva (positiva), mismo destino.
- `MODE` de WTABLE 0..3: mismos tres modos, mismos nombres, mismo DSP.
- `tests/control_map_test.c`: 24 855 comprobaciones de los 10 motores × 91 páginas, 0 fallos tras cambiar los
  descriptores.
- Sin parámetro nuevo: `P_COUNT` sigue en 127, y los `.fwsc`, proyectos y presets de usuario siguen siendo válidos.

## 7. Coste de destino y memoria

| | antes de la fase | después |
|---|---:|---:|
| `formant_render` (bucle) | 247 (+4 %) | **238 (0 %)** |
| `wheel_render` (bucle) | 252 | 252 |
| `wheel_block` | 32 | 32 |
| `wt_render` (bucle) | no se medía | **298, ahora con línea propia en `tests/target_budget.txt`** |
| imagen XIP | 575 616 B | 575 684 B (**+68 B**, 7 928 libres) |
| `.data+.bss` | 86 092 B | 86 092 B (sin cambios: nada nuevo por voz) |

`tests/target_budget.txt` se re-basa en lo revisado: `dx_run` 426 → 419, `dx_run_sn` 276 → 262 y `DRUM_PATH`
1 153 → 995 (los números de la FASE 5, que estaban aprobados y sin fijar), y `wt_render` entra con 298.

## 8. Candidatos rechazados o pospuestos

- **Un mando de inercia propio para el rotor**: no hay slot. El banco CHARACTER tiene dos cantidades por motor más
  `P_XCH`, y WHEEL ya usa las tres (LEAK, ROTOR+, P.DCY). La inercia se deriva de la velocidad pedida, que es lo
  único que cabe sin romper nada.
- **Un segundo modo más en WTABLE** (por ejemplo un resonador de Plaits): habría que añadirlo al enum y al DSP,
  pero el presupuesto de XIP libre es de 7 928 B y este modo ya gasta 68; queda para una fase con margen medido.
- **Reutilizar los rangos muertos** de `SUB`/`BODY`/`TOP`/`PERC`: los valores altos de hoy deben seguir sonando
  como el máximo, y cualquier reasignación cambiaría presets viejos. Documentado, no tocado.
- **Un noveno parámetro de motor**: `P_COUNT` en 127/127; necesitaría un store nuevo y una migración probada, que
  esta fase no autoriza.

## 9. Lo que no se pudo entregar aquí

`emcc` **no está instalado** en este entorno y `build/emu/` no existe, así que el ciclo sincronizado de entrega
(WASM, emulador, Web Studio empaquetado, instalador, sitio, Firmware Hub) no se puede construir ni verificar:
`tools/make_release.py --sync` se niega a inventar un artefacto que no puede producir, y así debe seguir. El
emulador (`web/emu/felucca_web.c`) incluye este mismo C, así que la paridad es de fuente y se materializará en el
primer build con Emscripten; no hay artefacto que enseñar hoy. **No se publica**: sin ese artefacto el ciclo no
está completo y el gate de sincronización no pasa.

Medido aquí, con su clase: goldens y `fase6_engines_test` en **host x86**; costes en **AC791N estático** (listado
pi32v2); nada de unidad física.
