# Fase 1/6 (2026-12-26) — 0x14: el registro de crash, legible por SysEx de verdad

## El defecto, medido en la imagen

El pedido era «encendé `FELUCCA_OTA_CRASH` y publicá el registro legible por SysEx». El flag ya estaba en 1
(`firmware/src/ota.c`, desde v3.5.72), y **aun así el 0x14 nunca mandó el registro**. La prueba está en el ELF
AC791N del commit `61debdad` (artefacto `ac791n-61debdad…`, clase CI):

```
0x0205f25e:  r0 = 20                      ; el comando 0x14
0x0205f260:  r2 = 8                       ; 8 bytes de respuesta
0x0205f26e:  call ota_send_big            ; nunca toca fm1_crash
```

Ocho bytes, `status = 1` («no-record»), con el registro entero en `.noinit`. La causa es de preprocesador:

- `ota.c` tiene su default `#ifndef FELUCCA_OTA_CRASH / #define … 1`, así que **su** bloque `#if` compiló el handler.
- La copia del registro vive en `felucca.c`, detrás de otro `#if FELUCCA_OTA_CRASH`, y `felucca.c` incluye `ota.c`
  **más abajo**. En ese punto la macro no existe: `#if MACRO_INEXISTENTE` es 0, en silencio. La copia quedó fuera y
  `ota.c` usó su stub (`return 0`), que es exactamente «no-record».

Un flag «encendido» que no enciende nada, y ninguna prueba lo veía: `tests/ota_crash_test.c` define su propia copia.

## El arreglo

1. `firmware/src/felucca.c`: el default de `FELUCCA_OTA_CRASH` pasa al bloque de opciones del principio, **antes** de
   cualquier `#if` que lo lea. Un macro, un valor, sin flags en la línea de comandos.
2. La copia se muda a `hal/fm1_crash.h` como `fm1_crash_copy_out()`: 96 bytes de cuatro en cuatro, y 0 cuando el
   magic no está. `felucca.c` la llama (`ota_crash_copy`), así que el firmware linkea esa función y el host la prueba.
3. `ota.c`: `ota_rbuf` se declara `aligned(4)`. La copia escribe words, y `static uint8_t[]` sólo promete alineación de
   byte: en el ELF de `61debdad` el array caía alineado por suerte del linker, no por declaración.

## Pruebas

| prueba | clase | resultado |
|---|---|---|
| `tests/crash_copy_test.c` | HOST | **35 comprobaciones, 0 fallidas**: 96 bytes byte a byte, magic ausente → 0 y destino intacto, `pc`/`etm[2]`/`nested` sobreviven, una captura parcial se copia tal cual |
| `tests/ota_crash_config_test.py` | HOST | el default se lee antes del bloque que lo necesita, valor 1, delegación presente, `ota_rbuf` alineado — **6 defectos escritos a mano, los 6 rechazados** |
| `tests/ota_crash_test.c` + `tests/fm1_crash_frame_test.py` | HOST | la trama de 104 bytes, 24 palabras, CRC y nonce, y un byte cambiado rechazado |

Las dos primeras quedaron en `tests/run_tests.sh`.

## Costo medido (CI, AC791N)

Pendiente en este documento hasta el build del commit de la release; la tabla se completa con el número del job
`AC791N build + memory budgets + manifest` de esa corrida. Antes del cambio: imagen **581 028 B** de 584 306,
`core + unattributed` 60 688 de 60 700, `storage + ota` con su margen, NOINIT 15 644 de 15 696.

## Lo que falta para cerrar la fase

La unidad no está en el bus USB de esta PC (`tools/fm1_winusb.py --list` no encuentra `1209:0001`), así que no hay
lectura física de 0x14: lo que se publica es el firmware con el camino del registro compilado y probado en el host,
no un registro leído de la unidad. Cuando vuelva a enumerar: `python3 tools/fm1_crash.py --save fm1_crash.json`.
