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

## Costo medido (CI, AC791N, run 51940882551)

| ventana | antes (61debdad) | después |
|---|---|---|
| imagen `build/felucca.bin` | 581 028 B | **580 932 B** (−96) |
| `core + unattributed` | 60 688 / 60 700 (+12) | **60 586 / 60 700 (+114)** |
| `storage + ota` | 19 592 / 19 600 (+8) | 19 592 / 19 600 (+8) |

La imagen **baja** 96 B aunque el registro ahora viaja entero: el camino de 0x14 no creció porque el chequeo de
petición se comparte y la respuesta de 0x12 se escribe de a cuatro bytes.

Los primeros intentos no entraron, y las medidas dicen por qué:

| intento | `core + unattributed` | `storage + ota` |
|---|---|---|
| copia en un bucle de 24 words | 60 742 (**−42**, FAIL) | 19 592 ok |
| copia con `memcpy` | 60 738 (**−38**, FAIL) | 19 592 ok |
| chequeo compartido como función en `ota.c` | 60 668 ok | 19 644 (**−44**, FAIL) |
| chequeo en cabecera (`ota_qry.h`) + 0x12 de a cuatro | **60 586 ok** | 19 592 ok |

La tercera fila es la que enseñó la regla: una función **definida** en `ota.c` se cobra a `storage + ota`, y una
`static inline` de cabecera se cobra donde están sus llamadores (el dispatcher, en core). El chequeo compartido vale
52 B en un lado y ahorra 120 en el otro; vive en `firmware/src/ota_qry.h` para cobrarse donde está el aire, y la
respuesta de 0x12 pasó de doce sentencias de shift-y-store a cuatro llamadas `ota_wr32`/`ota_wr16`, que escriben los
mismos bytes (little endian, byte a byte, `ota.c:68`).

Un detalle del camino de compilación, medido también: `libc.c` se incluye ahora **antes** de los headers de HAL. Con
la copia usando `memcpy` y `libc.c` más abajo, el build AC791N falló con `libc.c:13: error: conflicting types for
'memcpy'`: la llamada creaba un `int memcpy()` implícito y la definición de libc.c chocaba con él.

## Verificado en la imagen (no sólo en el host)

Del artefacto `ac791n` del run 51940882551, en el ELF que se publica:

```
0x0205f4c0:  r2 = 0x43525348            ; "CRSH": el magic del registro
0x0205f4c6:  if (r0 != r2) goto …        ; sin magic, 0 bytes y status 1
0x0205f4cc:  r2 = 96
0x0205f4d0:  call memcpy                 ; los 96 bytes del registro
0x0205f504:  r2 = r5 | 0x8              ; 104 bytes de respuesta: ver, status, nonce, registro, crc
0x0205f50e:  call ota_send_big
```

Y `ota_qry_bad` aparece **tres** veces llamada, una por consulta (0x12, 0x13, 0x14), no tres copias.

## Lo que falta para cerrar la fase

La unidad no está en el bus USB de esta PC (`tools/fm1_winusb.py --list` no encuentra `1209:0001`), así que no hay
lectura física de 0x14: lo que se publica es el firmware con el camino del registro compilado y probado en el host,
no un registro leído de la unidad. Cuando vuelva a enumerar: `python3 tools/fm1_crash.py --save fm1_crash.json`.
