# Fase 1/6 (2026-12-26) — P0: arranque, boot loop y el guardián que no existía

Clase de toda la evidencia de este documento: **HOST x86-64** (pruebas que corren en esta PC) y **lectura del
código**. No hay unidad física en el bus USB de esta PC, así que **no hay evidencia de hardware** y nada aquí dice
que el FM-1 arranque.

## 1. El guardián de arranque estaba muerto

`bootguard.h` describe la regla: `fm1_cstart` deja `pending` arriba, el bucle principal lo baja cuando el equipo
lleva 30 s vivo, y `bg_step()` decide: 0 fallos → arranque normal; 1 fallo → **arranque seguro** (sin sesión
restaurada, sin segundo núcleo); 2 fallos → **UBOOT** (la única vía de M-Flasher), y al entrar en UBOOT el contador
vuelve a cero para no enclavar la unidad.

Medido en el árbol, `firmware/src/main.c` tenía **tres** escrituras del flag y ninguna lo subía:

| línea | escritura | efecto |
|---|---|---|
| 308 | `bootguard.pending = 0` | el reset pedido por el usuario |
| 620 | `bootguard.pending = 0` | el run llegó a 30 s |
| 779 | `bootguard.pending = 0` | el arranque inicializa el registro |

`bg_step()` empieza con `if (!*pending) return BG_GO;`. Con el flag siempre en 0, **el guardián nunca contaba un
fallo**: ni arranque seguro, ni UBOOT, ni salida del bucle. Una unidad que se reinicia cada dos segundos reintentaba
la misma sesión rota para siempre. Esto también invalida la hipótesis anterior de que «el guardián la mandó a USB
update con la pantalla oscura»: no podía mandarla a ningún lado.

**Arreglo**: `bootguard.pending = 1;` en `fm1_cstart`, después de la decisión. Una línea. A partir de ahí la regla
que el header ya describía se cumple: un run que llega a 30 s lo baja; uno que muere antes lo deja arriba y el
arranque siguiente es el seguro.

## 2. El supervisor de audio se armaba durante el bring-up en todos los arranques menos el primero

`t5_audio_sup()` toma el instrumento sólo cuando `felucca_dbg.ui_frames != 0`, y eso lo escribe únicamente el bucle
ocioso. `felucca_dbg` vive en `.noinit` y `ui_frames` **no se limpiaba al arrancar** (se limpiaban `max_us` e
`in_audio`). Consecuencia:

- primer encendido (RAM indefinida, magic distinto): `ui_frames` = 0 y la regla funcionaba;
- **cualquier arranque con RAM sobreviviente** (reset del vigilante, caída de riel que conserva RAM, reset por
  software): `ui_frames` ya traía el número del run anterior, así que el supervisor juzgaba el bring-up desde el
  primer tick de TIMER5 — exactamente la ventana de la que debía quedarse afuera. Un primer medio bloque lento
  (lectura de flash, DAC asentándose) pedía un reset de núcleo, el arranque siguiente hacía lo mismo, y con el
  guardián arreglado (punto 1) eso termina en UBOOT con pantalla oscura.

**Arreglo**: el arranque guarda el valor en `prev_frames` (campo que existía, que la consola ya imprime y que el
registro de cuelgue necesita para «frames que dibujó el run anterior») y pone `ui_frames = 0`. El registro de cuelgue
lee `prev_frames`, así que no pierde el dato, y la línea del supervisor ve 0 hasta que el bucle dibuja.

## 3. Un test escribía fuera de `trk[]` y era el aborto de CI

`tests/multitrack_out_test.c` recorre seis partes (`trk[0..5]`) porque mide «cinco partes de sintetizador y la de
batería», pero se compilaba **sin `-DNPART=6`**: la imagen tiene `NPART 5` y `track_t trk[NTRK]`, así que cada
`fresh()` escribía un `track_t` entero **pasado el array**. En el runner de Ubuntu, gcc activa
`-D_FORTIFY_SOURCE` por defecto y el daño aparecía más tarde, en la prueba D, como
`*** buffer overflow detected ***: terminated`: el job se ponía rojo sin nombrar ninguna prueba. Ese era el rojo que
bloqueaba la release.

**Arreglo**: el test se compila con el perfil que mide, `-DNPART=6` (el mismo que `mc_six_test` ya usa). Verificado
en host: `mix: all passed`, y con `-fsanitize=undefined,bounds` **0 errores de rango** (antes: `index 5 out of
bounds for type 'track_t[5]'` en `tests/multitrack_out_test.c:171`).

## 4. Un test colgado congelaba el job

Dos corridas de `host tests` pasaron más de media hora en un solo paso sin una línea y sin un fallo. `run()` en
`tests/run_tests.sh` ahora mata el test a los 20 min (`QG_TEST_TIMEOUT` lo cambia) y lo nombra: el que cuelga deja
de ser un job congelado y pasa a ser un FAIL con nombre.

## 5. Archivos modificados

| archivo | cambio |
|---|---|
| `firmware/src/main.c` | `bootguard.pending = 1` en `fm1_cstart`; `prev_frames` y `ui_frames = 0` al arrancar; el registro de cuelgue lee `prev_frames` |
| `tests/run_tests.sh` | tope por test en `run()`; `-DNPART=6` para `multitrack_out_test` |
| `tests/crash_stability_test.py` | guardas de los cuatro hechos nuevos (arma el flag, lo baja a los 30 s, lo limpia el reset pedido, limpia `ui_frames`, el registro lee `prev_frames`, el supervisor se arma por el contador del bucle) |
| `tests/seq_overdub_test.c` | el caso D sigue la regla de FASE 3/6 (estaba rojo) |
| `firmware/src/ui_dxb_crash.c` | (ya commiteado antes) la fila CAUSE nombra los cuatro paros |

## 6. Pruebas ejecutadas (HOST, esta PC)

| prueba | resultado |
|---|---|
| `tests/crash_stability_test.py` | verde, con las guardas nuevas |
| `tests/bootguard_test.c` | 112 comprobaciones, 0 fallidas |
| `tests/audio_sup_test.c` | 55 628 comprobaciones, 0 fallidas |
| `tests/seq_overdub_test.c` | todas pasan |
| `tests/multitrack_out_test.c` (`-DNPART=6`) | `mix: all passed`; con `-fsanitize=undefined,bounds`, 0 errores |
| `tests/crash_reset_test.c` | verde (fila CAUSE = palabra de la fila ID) |

No corridas: la suite host completa (necesita el compilador del runner y ~40 min), el build AC791N con estas
últimas líneas, y cualquier prueba física.

## 7. Pendientes reales

1. **Medida del AC791N con estas dos líneas de firmware**: `fm1_cstart` y el arranque suman unos pocos bytes en
   `core + unattributed` (60 586 de 60 700 antes de este cambio). Falta el número del build de CI.
2. **Validación física**: no hay unidad. La secuencia a probar cuando enumere: un cuelgue dentro de los primeros
   30 s → el arranque siguiente debe salir en defaults (sin sesión, sin segundo núcleo) → si vuelve a fallar, UBOOT
   con el cartel en pantalla → M-Flasher.
3. **Segundo fallo**: con el guardián conectado, el segundo fallo va a UBOOT. Falta confirmar en la unidad que la
   pantalla lo dice (el cartel existe en el código) y que el camino de M-Flasher está disponible.
