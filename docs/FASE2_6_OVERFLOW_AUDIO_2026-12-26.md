# Fase 2/6 (2026-12-26) — Overflow entero en la cadena de audio: la familia, y lo corregido

Clase de evidencia: **HOST x86-64** (UBSan `-fsanitize=undefined,bounds -fno-sanitize-recover=all`, -O1) y
**lectura del código**. Nada físico: la unidad no enumera en esta PC.

## 1. La familia

La suite ya tenía una corrida estricta de UBSan (`tests/ui_test.c`, «no signed overflow, no shift of a negative,
no OOB»). No cubre `tests/stress_live_test.c`, que es el test que mueve todos los motores, el pool de voces, el FX y
el sequencer bajo notas sostenidas. Al correrlo en la misma configuración estricta aparecieron **overflow con signo
en la ruta de audio**, uno detrás de otro: cada clamp dejaba ver el siguiente.

El patrón es único: **una señal interna se sale del rango que el propio módulo declara y se multiplica por un
coeficiente Q12/Q13 que no admite ese valor.** Cuatro sitios corregidos:

| sitio | operación | valor medido | por qué |
|---|---|---|---|
| `voice.c:1150` | `hp * k` (tilt) | `-529058041 * 74` | el tilt corre antes del techo del mix |
| `voice.c:434` | `a2 * (x - ic2)` (SVF de la voz) | `653 * -19073830` | la entrada no estaba acotada a ±150 000 (rango que `dsp.c` declara) |
| `eng_analog.c:41` | `a2 * ic1` (SVF del motor analógico) | `7819 * -608363` | **el estado venía de otro motor**: `v->s[]` es del slot y el slot cambia de motor |
| `fx.c:276` | `(y - b[i]) >> 2` × peso Q12 | `-3327651 * 4080` | `b[i]` es una muestra de 24 bits y `y` otra: la diferencia no cabía tras `>> 2` |

Los cuatro son *undefined behaviour* real: el compilador puede asumir que no ocurren (y ahí borrar la cuenta), y en
pi32v2 el wrap convierte una nota fuerte en una muestra de signo contrario. Es exactamente la clase «audio suena
mal, o el núcleo salta a un valor imposible, sin pantalla roja».

## 2. Lo que se cambió

Ninguno de los clamps cambia un bit dentro del rango de diseño (±150 000 para los filtros, 24 bits para el mix, el
mismo `TILT_LIM = 2^24 - 1`): sólo sujetan lo que el módulo ya iba a recortar en la muestra siguiente.

- `voice.c` `tilt_voice`: `x`, `hp` y el estado `tilt_lp` acotados a `±(2^24-1)` antes del producto.
- `voice.c` SVF de la voz: la entrada se acota a `±150000`, el rango que `dsp.c` declara sobre `tsvf_t`.
- `eng_analog.c` `svf_mode`: los **estados** `ic1`/`ic2` (que llegan de `v->s[]`, un slot que cambia de motor) se
  acotan a `±150000` al entrar, y la diferencia `v3` igual.
- `fx.c` distorsión: la diferencia del crossfade acotada a `±2 000 000`, que es lo que un peso Q12 puede llevar.

Evidencia de que el audio no cambió en rango: `tests/audio_quality.c` **pasa con su hash**, `tests/churn_test.c`
(400 iteraciones de motor + preset + FX + MIDI bajo notas) pasa, y `tests/multitrack_out_test.c` (`-DNPART=6`)
`mix: all passed`.

## 3. Reproducción (para el próximo que busque esta familia)

`/c/tmp/ubsan_sweep.sh` (fuera del repo) compila una lista de tests con UBSan+bounds y reporta el primer
`runtime error` de cada uno. El que dispara esta familia:

```
clang -O1 -g -fsanitize=undefined,bounds -fno-sanitize-recover=all -w \
      -Ibuild/gen -Ifirmware/src -Itests -o stress tests/stress_live_test.c -lm
./stress
```

## 4. Estado: queda trabajo en esta familia

Con los cuatro sitios corregidos, la misma corrida nombra el quinto (`fx.c:2619`, `2836096 * 1223`), y habrá más:
la cadena de FX tiene decenas de productos Q12/Q15 sobre señales que el mix deja llegar a 24 bits. Lo que hace
falta no es otro clamp suelto sino **la corrida estricta en CI cubriendo esta ruta**, para que la lista se vacíe
una vez y no vuelva a llenarse. Propuesta concreta para la próxima sesión:

1. añadir `stress_live_test` al grupo `UBSCC` de `tests/run_tests.sh` (ya tiene el compilador y la opción);
2. corregir los sitios que nombre hasta que la lista quede vacía (cada uno es 2 líneas, el patrón está arriba);
3. dejar el script de barrido como herramienta de `tests/` para cubrir los demás tests de audio.

No se puede cerrar #113 por esto: estos overflow son una familia de corrupción de audio, no la explicación del PC
0x02858E04 del incidente, que sigue sin ELF del momento (ver `docs/FASE1_BUG113_V34_64_2026-12-26.md`).

## 4 bis. Los cuatro clamps no entraron: el gate de márgenes los midió y no caben (2026-12-26)

El build AC791N de v3.5.89 los midió y los rechazó, con nombre y número:

| módulo | medido | tope |
|---|---|---|
| `engines` | 28 390 | 28 300 |
| `voice + mod` | 15 450 | 15 400 |
| `fx + slicer` | 26 412 | baseline 26 368 (+44, sin declarar) |

Los tres módulos están en su tope: los clamps cuestan código (el de `eng_analog` se multiplica por cada sitio que
llama a `svf_mode`, que es inline). Por la regla del repositorio, un tope no se mueve: se liberan bytes. Eso es trabajo
propio y no cabe en el turno, así que **los tres archivos volvieron al estado de v3.5.86** (commit de retiro) y el
documento queda como el plan medido con su reproducción. La Fase 2 de audio sigue pendiente con esta lista:

1. recuperar ~90 B en `engines`, ~50 B en `voice + mod` y declarar o recuperar 44 B en `fx + slicer`;
2. volver a aplicar los cuatro clamps con ese espacio libre;
3. sumar `stress_live_test` a la corrida estricta de UBSan y vaciar la lista (el 5º sitio sigue siendo `fx.c:2619`).

## 5. Pruebas ejecutadas (HOST, esta PC)

| prueba | resultado |
|---|---|
| `stress_live_test` con UBSan estricto | overflow en `voice.c:1150` → corregido; `voice.c:434` → corregido; `eng_analog.c:41` → corregido; `fx.c:276` → corregido; siguiente: `fx.c:2619` (abierto) |
| `audio_quality` | pasa, con su hash |
| `churn_test` | `churn: ok, 400 iterations` |
| `multitrack_out_test` (`-DNPART=6`) | `mix: all passed` |
| `seq_overdub_test`, `project_test`, `backup_test`, `timing_out_test` con UBSan | 0 errores |
| `crash_stability_test.py` | verde |

No corridas: `host tests` completo (necesita el runner), build AC791N con estos clamps, y cualquier prueba física.

## 9. Estado real en `main` el 2026-12-26 18:40 (lo que este árbol tiene, y lo que no)

La rama `wip/clamps` tenía los seis archivos de clamps y se retiró de `main` (v3.5.93) porque el build AC791N la
rechazó: `engines` 28 458 / 28 300 y `voice + mod` 15 408 / 15 400, dos módulos sobre su tope, y el emulador mostró
una tecla apagada (peak 0.006). Esa rama queda como diagnóstico, no como estado.

Lo que sí está en `main` y se midió hoy con la misma configuración estricta (`tests/stress_live_test.c`, UBSan
`-O1 -fsanitize=undefined,bounds -fno-sanitize-recover=all`, host x86-64):

| sitio | cambio | coste en la ventana |
|---|---|---|
| `fx.c` (mix_part, envíos a los buses) | `mulq15` → `mulq15_wide` en los tres envíos: `65571 * 32767` pasaba de int32 por 918 110 | `fx + slicer`, 12 B de margen que había |
| `voice.c:1150` (tilt) | la muestra entra acotada a ±1 048 575; `-529 058 041 * 74` ya no ocurre | `voice + mod`, 34 B de margen que había |

Corrida después de los dos: el siguiente sitio que UBSan señala es `eng_analog.c:32`, `c->a1 * *ic1` con
`7819 * -608363`. No es un defecto del motor: es **el estado de otro motor** en `v->s[]`, porque el slot de voz cambia
de motor y cada motor guarda su estado a su escala. Se cierra acotando `*ic1`/`*ic2` al entrar al SVF, que es
justamente uno de los clamps retirados: `svf_mode` es `static inline` con tres llamadas, así que esos dos clamps
cuestan ~72 B en `engines` y esa ventana tiene 32 B libres. **Falta liberar ~40 B en `engines`** para que entre; sin
eso no se aplica, porque pasar el tope no es una opción y el margen no se mueve.

Lo mismo para `voice.c:434` (la entrada del SVF de la voz a escala de muestra): su cota correcta es 262 143 (la del
producto), ya probada en la rama; cuesta ~24 B en `voice + mod`, que hoy tiene 34 B libres — entra, y va con el
mismo cambio que el de `engines`.

## 10. Cierre de la familia el 2026-12-26 20:05: de nueve sitios a cero, con el render identico

La corrida estricta sobre `tests/stress_live_test.c` (host x86-64, `-O1 -g -fsanitize=undefined,bounds
-fno-sanitize-recover=all`) listo **nueve sitios únicos** con la primera muestra. Después de los cambios de abajo la
misma corrida lista **cero** y termina en `live: all passed`.

| sitio | lo que pasaba | corrección | ventana |
|---|---|---|---|
| `eng_analog.c:32` | `c->a1 * *ic1` = 7819 * -608363: el estado de `v->s[]` es del slot y el slot cambia de motor | `svf_mode` con **una** copia (`noinline`), estado acotado a ±150 000 y `v3` a ±262 143 | engines |
| `eng_analog.c:177`, `eng_wavetable.c:190` | `p[P_E4] << 8` y `p[P_E0] << 8` sobre un knob con signo | multiplicación por 256 (mismo valor, mismo código) | engines |
| `eng_wavetable.c` (HOLD) | `(q - ph0) * fxamt` pedía 35 bits | partido en 2^7, exacto para todo signo | engines |
| `eng_wavetable.c:273` | `s - lp` con un estado heredado de 2^31 | resta en 64 bits | engines |
| `eng_lofi.c:339` | `(s >> qs) << qs` con `s` negativo | la misma cuenta como multiplicación | engines |
| `fx.c` (DIST, dos polos y `mk`) | `65 571 * 32 767` | `mulq15_wide` | fx + slicer |
| `fx.c` (envíos y rampa de salida) | `65 571 * 32 767` y `788 753 * 4 096` | `mulq15_wide` y `mulq12_wide` | fx + slicer |
| `voice.c:445` | `-568 811 * 3 776` en el crossfade de TYPE | `mulq12_wide` | voice + mod |
| `fm6_core.c:591` | `247 429 888 - -2 030 577 462` en la envolvente de pitch | resta en 64 bits | core + unattributed |

Dos helpers nuevos en `dsp.c`, al lado de `mulq15_wide`: `mulq12_wide` es el mismo producto partido en 2^12.

**El render no cambia un bit.** `tests/audio_quality.c` da los mismos dos hashes que v3.5.91 en cada paso:
`76f11ba8edf44db5` (carga máxima, doce voces) y `ded417c688da4b4a` (cola de release).

**El coste, medido.** El build AC791N de la rama `wip/engbytes` (run del 2026-12-26) midió `engines` 28 296 de 28 300
con la primera tanda, y `voice + mod` 15 382 de 15 400; CPU del host sin cambio (min 286, media 1 056, máx 1 574
instrucciones por muestra sobre 69 presets), o sea el `noinline` no costó instrucciones por muestra en esa métrica.
El crecimiento de `engines` se declara en `target.yml` (`--allow-growth engines=920`); el tope de 28 300 no se toca.

`tests/run_tests.sh` corre ahora esa misma corrida estricta (`$UBSCC` + `halt_on_error=1`), que antes no estaba: los
sitios aparecieron justamente por eso.

## 11. Cierre de las dos cotas que faltaban (2026-12-27, v3.5.103)

Estado real medido antes de tocar nada, porque el plan de §4bis quedó viejo:

| módulo | medido en el ELF AC791N de `881e9bf0` | tope | libre |
|---|---|---|---|
| `engines` | 28 030 | 28 300 | 270 |
| `voice + mod` | 15 390 | 15 400 | 10 |
| `fx + slicer` | 26 378 | 26 500 | 122 |

O sea: el clamp de `eng_analog.c` ya está aplicado y `engines` tiene 270 B libres, así que los ~90 B de
§4bis ya no hacen falta; los 44 B de `fx + slicer` tampoco, porque `mulq15_wide`/`mulq12_wide` ya pagaron
esa parte. Lo que quedaba de cierto son las dos cotas defensivas:

- `voice.c`, los dos SVF (el de la parte y el de los envíos): `x` y `v3` acotados a ±262 143, la cota de los
  coeficientes, igual que `eng_analog.c` `svf_mode`. Los cuatro `clamp()` de estado pasan a `clamp_sym()`
  (una comparación sin signo) para pagar el par nuevo.
- `fx.c`, crossfade de DIST: la diferencia acotada a ±2 000 000 antes del `>> 2` y el peso Q12.

La corrida estricta de UBSan ya no tiene nada que señalar en esta ruta, y esta vez se midió el barrido
completo en el host, no sólo `stress_live`: `stress_live_test`, `multitrack_out_test` (`-DNPART=6`),
`mix_sum_test` y `audio_quality` corren con `-fsanitize=undefined,bounds -fno-sanitize-recover=all` y
salen con 0 `runtime error`. `churn_test` no compila fuera de su grupo de `run_tests.sh` (necesita sus
banderas), así que esa parte la cubre el runner. No corridas: nada físico.
