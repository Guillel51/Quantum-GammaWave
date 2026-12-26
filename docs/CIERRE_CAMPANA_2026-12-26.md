# Cierre de la campaña P0 + fases 2–6 (2026-12-26)

Este documento es el informe final que la fase 6 pide. Se separa, en cada línea, lo que se midió y lo que no:
**HOST x86-64** (pruebas), **build AC791N** (bytes del ELF y del mapa), **UNIDAD** (nada: el FM-1 no está en el bus).

## 1. HEAD final

`f8805539` — *fase 5/6: el soak gana el escenario obligatorio y 130 minutos de audio, y la fase dice lo que no pudo
medir*. Rama `main`. Versión que el firmware declara: **v3.5.83** (sin subir: ver §2 y §15).

Commits de la campaña, sobre la release publicada `e45c884b` (v3.5.83):

```
e2eb4e8a  p0: fondo de pila de los dos núcleos medido desde el ELF, y un gate que lo vigila
ea10f59a  p0: stack_scan lee la lista de símbolos que el build ya escribe
7d489232  p0: el fondo de pila se lee del desensamblado, no solo de los símbolos
78edad9c  p0: la medida de pila queda en docs, con lo que no ve
03f1f419  fase 3: el timing medido en la salida, documentado
1d4e8222  fase 3: un acorde mayor que un step ya no pisa la cuarta nota
b0e2aec1  fase 4: la salida por pista medida en la mezcla, y los márgenes del ELF
d7bf962d  fase 4: un espacio en el documento
f8805539  fase 5: soak con cinco pistas y batería, 130 minutos de audio
```

## 2. Release publicada

**Ninguna nueva.** Es deliberado y es la condición que el dueño puso: sin arranque físico verificado no se publica
firmware estable, y el arranque físico no ocurrió (§4).

Estado real de las puertas de release en este árbol, corridas ahora:

```
$ python3 tools/make_release.py --check
make_release: FAILED (1 problem) — release/felucca-v3.5.83.fwsc is missing: there is no release for the
              version the firmware carries

$ python3 tests/release_due.py --strict
release_due: 48 commit(s) after v3.5.72, and HEAD is v3.5.83 (untagged)
release_due: FAILED -- unreleased work on the version line

$ python3 tools/coherence_check.py
coherence: ok — v3.5.83, package and manifest agree, the site serves that package and names it in the emulator
           and the installer, the emulator record matches the build, SHA256SUMS verifies, 2487 files carry no
           merge marker   (the release-set checks run in CI's `release package`, which needs the package)
```

Es decir: **la release pública v3.5.83 existe y verifica** (suite de coherencia sobre el sitio y `SHA256SUMS`), y
este HEAD lleva encima trabajo **sin publicar**. Eso es lo que `release_due --strict` marca. No se subió la versión
porque subirla sin paquete y sin arranque verificado dejaría el árbol en un estado peor: versión nueva, paquete
inexistente, hardware sin probar.

## 3. Hash de la imagen

El ELF del commit no se puede construir en este host (pi32v2 es un ELF de Linux; no hay toolchain local). El último
build AC791N verificado es el del commit `03f1f419` (run `51909312979`), y mi único cambio de firmware posterior
(`1d4e8222`, `st_add_note`) **no movió un byte**: imagen 581 028 B con y sin él, según los dos `target build` verdes.
El hash exacto de cada imagen está en su artefacto `ac791n-<sha>` (`build/manifest.json`), no en este documento.

## 4. Identidad y compatibilidad del FM-1

**No verificadas.** El aparato no se presenta:

```
$ python3 tools/fm1_winusb.py --list
no USB device interface for VID 1209 / PID 0001 is present
```

Ni `WL82 UBOOT1.00`, ni `1209:0001`, ni puerto serie nuevo; el PC solo ve cámara USB, hub raíz y Bluetooth. Sin
unidad no hay JEDEC leído, ni geometría, ni identidad de la unidad: todo eso sigue pendiente y no se declara.

## 5. Causa del no-arranque de v3.5.79

Demostrada por lectura de código y medidas, en `docs/P0_BOOT_CAUSA_2026-12-26.md`: tres defectos en `main.c`.

1. El guardián de arranque llevaba fallos repetidos a UBOOT **sin restaurar la pantalla**: el bucle quedaba sin LCD.
2. Al primer fallo, el arranque reintentaba **la sesión guardada**, es decir el mismo estado que acababa de fallar.
3. El supervisor de audio juzgaba el **bring-up**, cuando todavía no hay audio que juzgar, y pedía un reset.

Corregido en v3.5.82/83: `bootguard.h` con `bg_step()` y arranque seguro tras un fallo (sin sesión, sin segundo
núcleo, contador limpio al entrar en UBOOT); `fm1_audio_sup_step(..., armed)` con el supervisor armado por el
contador de frames de la UI. Pruebas: `tests/bootguard_test.c` (112 comprobaciones), `tests/audio_sup_test.c`
(20 318), `tests/audio_supervisor_test.py` con cinco muestras defectuosas rechazadas.

Lo que **no** está demostrado es que la unidad arranque: no está en el bus desde el inicio de la campaña.

## 6. Correcciones de crash de la campaña

| corrección | prueba |
|---|---|
| arranque seguro tras un fallo (`bg_step`, sin restaurar sesión, sin segundo núcleo) | `bootguard_test.c` |
| supervisor de audio fuera del bring-up (`armed`) | `audio_sup_test.c` 20 318 |
| `ENG_LIVE(e)` en lugar de `% NENGINES` (sin división en la ruta de audio) | build AC791N: `voice + mod` 15 408 → 15 366 B |
| gate de pila: `tools/stack_scan.py` en `target.yml`, falla por encima del 70 % de la pila de usuario o del 60 % de la del supervisor | run `51906011695` |
| cinco teclas grabadas ya no pisan la cuarta del step (`st_add_note`) | `timing_out_test.c` caso E |

## 7. Issue #113

**Abierta.** Lo que sí se estableció, con los ELF exactos: `PC 0x02058E04` = `draw_graph+0x200`; `RETS 0x0204108E` =
`graph_h+0x6`, que es una línea (`large_kind() == LK_TALL ? LG_H_GRAPH : H_GRAPH`), así que es un retorno residual;
`SP 0x01C7BFFC` = `_sstack_top - 4`, el marco del handler. Las cadenas estáticas de pila **no lo explican**: la de
usuario usa 7 696 B de 14 080 (55 %) y la anidada del supervisor 1 228 B de 7 936 (15 %), medido en el ELF de
v3.5.81 y otra vez en el de v3.5.83 (run `51906011695`). Sin unidad no hay lectura del registro ni forma de
reproducirlo, así que no se cierra.

## 8. Soak físico

**No hubo.** El único soak es host: 130 minutos de audio simulados (§13) con la unidad apagada del bus.

## 9. Ciclos de arranque

**Ninguno en la unidad.** No se hizo ni un encendido en frío, ni un reinicio, ni un arranque con proyectos guardados
o con Auto-restore. Es exactamente la prueba que la fase 6 exige como condición de publicación, y es la que falta.

## 10. Audio multipista

[Host] `tests/multitrack_out_test.c`: seis pistas con seis engines y una altura distinta por pista, medida en la
mezcla con un bin de Goertzel. Resultado: **6 de 6 presentes**; 18 notas pedidas llenan el presupuesto entero (12
slots con gate) y ninguna pista se queda sin voz; un cambio de preset en una pista no corta a las otras cinco; 2 112
bloques con paradas, arranques y carga de sonido en las seis no dan NaN, ni pico sobre el techo, ni salto de clic, ni
voz con gate después del release. [Unidad] sin medir.

## 11. Timing y duración de notas, antes/después

| caso | antes | después |
|---|---|---|
| cinco teclas grabadas en un step | la quinta **sustituía** a la cuarta | las cuatro primeras, la quinta no entra |
| acordes de 3, 4, 6 y 8 teclas (salida) | no medido | inicio y fin en el mismo bloque, 0 muestras de desfase |
| tecla mantenida 128 muestras | no medido | gate abierto los 4 bloques de la pulsación, release 3 008 muestras del preset |
| acorde del secuenciador con STRUM 0 | no medido | las 4 notas en un bloque |

Techo medido y documentado: un evento solo puede empezar en un límite de bloque, 32 muestras = **725 µs**.

## 12. Notas perdidas y voces robadas

[Host] soak de 130 minutos: 10 749 575 bloques, peor caso **12 voces de 12 slots**, 3 055 389 robos de voz
(`voice_kills`) — todos con el pool lleno, ninguno con un slot libre, y ninguna pista se quedó sin voz en la prueba
de mezcla. Después del último note-off: **0 voces con gate**. No hay medida de robos en la unidad.

## 13. Márgenes, antes y después

Antes de esta campaña y después del último cambio que mueve bytes (`ENG_LIVE`, v3.5.82), con el ELF AC791N:

| ventana | usada | presupuesto | libres | % uso |
|---|---|---|---|---|
| XIP (app area) | 581 028 | 584 306 | 3 278 | 99,44 % |
| RAMTEXT (+ reach) | 3 724 | 10 416 | 6 692 | 35,75 % |
| `.data+.bss` | 88 664 | 98 304 | 9 640 | 90,19 % |
| LOWBUF | 26 840 | 32 768 | 5 928 | 81,91 % |
| POOL | 304 460 | 320 512 | 16 052 | 95,00 % |
| NOINIT | 15 644 | 15 696 | 52 | 99,67 % |
| pila de usuario (core 0) | 7 696 peor cadena | 14 080 | 6 384 | 54,66 % |
| pila de excepción / supervisor | 1 228 anidada | 7 936 | 6 708 | 15,47 % |

Por módulo: `ui (the rest)` 132 864/132 890 (**+26 B**), `graph (the pages)` +34, `graph + sequencer` +378,
`core + unattributed` +10, `engines` +32, `fx + slicer` +158, `storage + ota` +8, `voice + mod` +34,
`usb + midi` +62, `libc` +4.

**Bytes recuperados en la campaña: 42 B de XIP** (los 42 de `% NENGINES` → `ENG_LIVE` en `voice + mod`), y el resto
del trabajo no movió un byte: `st_add_note` es neutro en tamaño. La búsqueda de duplicados byte a byte en la imagen
dio **0 B en 0 grupos**: no quedaba código idéntico que fusionar. **Ningún tope, reserva ni piso se movió.**

## 14. Tests y workflows

Corridos en este host durante la campaña (host x86-64, sin paquete):

`bootguard_test`, `audio_sup_test` (20 318), `audio_supervisor_test.py`, `crash_stability_test.py`,
`crash_record_test`, `crash_hold_test`, `wait_audit_test.py`, `blocking_waits_test.py`, `seq_dur_test`,
`seq_hold_test`, `timing_fidelity_test`, `poly_voices_test`, `timing_out_test`, `multitrack_out_test`, `soak_test`
(130 min de audio), `coherence_check.py`.

En CI, verdes para sus commits: `AC791N build + budgets`, `coherence`, `WASM`, `FELUCCA_FLASH=0`. El paso nuevo
`stack depth of both cores` corre dentro de `AC791N build` y publica su número en el log.

No corridos aquí y por qué: `crash_reset_test` (necesita `build/capture/`), `./build.sh --release` y
`release package` (toolchain pi32v2 de Linux), `web/emu/build.sh` local (emsdk), los tests que necesitan
`AC79_SDK`'s `uboot.boot`.

## 15. Pendientes y evidencia que falta

1. **Arranque físico, soak físico y ciclos de arranque** (§9). Es el bloqueo que impide publicar.
2. **Release del trabajo de esta campaña**: `release_due --strict` falla con 9 commits sin publicar. Se resuelve
   con `firmware/src/felucca.c` → v3.5.84, `./build.sh --release 3.5.84`, `make_release.py --sync --check`,
   `coherence_check.py`, tag, y **después** el arranque verificado en la unidad.
3. **#113**: sigue abierta; falta el registro del aparato.
4. Márgenes peligrosos que quedan: `NOINIT` 52 B, `XIP` 3 278 B, `ui (the rest)` 26 B, `core + unattributed` 10 B.
   Cualquier arreglo de estabilidad en esas zonas necesita liberar antes.
5. Cuatro notas por step grabado (formato de proyecto y RAM), y STRUM menor que un bloque: documentados en
   `docs/FASE3_TIMING_2026-12-26.md`.
6. Tiempo real de bloque en AC791N (P50/P95/P99): necesita la unidad o un soak instrumentado en ella.

## 16. Recuperación y versión anterior verificable

- Procedimiento: `docs/BACKUP_RESTORE.md` y `docs/BACKUP.md`; el backup del dueño no se toca (AGENTS §3: nunca se
  escribe en la unidad).
- Versión anterior verificable: **v3.5.83**, publicada y verificada por `coherence_check.py` contra el sitio y
  `release/SHA256SUMS`. Su paquete es el que el instalador y el emulador sirven hoy.
- Herramientas: `tools/fm1_winusb.py` (identidad y lectura), `tools/fm1_crash.py --save` (registro de crash: 96 B,
  nonce y CRC16, simbolización contra el ELF exacto).

## Condición final

No se declara terminada la campaña. El firmware no arranca en el FM-1 porque **el FM-1 no está conectado al bus**,
no porque se haya medido un fallo de arranque: la prueba no se pudo hacer. Lo corregido y lo medido están arriba,
con su clase de evidencia; lo que depende del aparato está nombrado y no se dio por hecho.
