# FASE 2/10 — Supervisión: la marca `/XIP` estaba envenenada en cada arranque

Fecha: 2026-12-26. Unidad conectada, sólo lectura. Nada se flasheó.

## 1. Causa confirmada: tres llamadores directos dejaban `FM1_CR_INFLASH` puesta

`firmware/hal/fm1_flash.h` levanta `FM1_CR_INFLASH` **dentro** de `fl_enter()` (después de `SFC_CON = 0`) y
`fl_exit()` no la baja: el restaurar el byte es tarea del **llamador de XIP** (`fm1_cr_marks = m0`), porque `fl_exit`
es código de RAM y esa ventana no tiene bytes libres. Tres llamadores entraban directo a las funciones `fl_*_ram()`
y no restauraban nada:

| archivo | llamada | cuándo corre | efecto |
|---|---|---|---|
| `firmware/src/project.c` `flash_identify()` | `fl_jedec_ram()` ×2, `fl_status_ram()` | **en `persist_boot`, en cada arranque** | deja la marca puesta desde el arranque |
| `firmware/src/storage_hw.c` `st_erase()` | `fl_erase4k_ram()` | en cada guardado (settings, autosave, reel) | la marca queda puesta el resto de la corrida |
| `firmware/src/ota_hw.c` `ota_jedec()` | `fl_jedec_ram()` | en cada `0x12` del canal de actualización | idem |

El arranque lee el byte (`main.c`, `cr_marks = fm1_cr_marks & FM1_CR_MARKS`) y lo OR en el registro
(`h->nested = FM1_CR_FULL | cr_marks`); la pantalla imprime `/XIP` desde `nested & FM1_CR_INFLASH`
(`ui_dxb_crash.c:192`). Consecuencia: **desde el primer arranque, todo registro de cuelgue o falla decía `/XIP`**,
abriera o no una ventana de flash el instante del paro. La fila `/XIP` de la captura de v3.5.94 no se puede leer
como evidencia de flash.

Es exactamente la pregunta del propietario: la marca podía quedar obsoleta y mal restaurada.

## 2. Corrección

Los tres sitios guardan y restauran el byte, como ya hacían `fl_erase4k`, `fl_read` y `fl_write`:

- `project.c`: un `m0` para las tres llamadas del sondeo (tres ventanas de una sola sonda).
- `storage_hw.c`: `m0` alrededor de `fl_erase4k_ram`.
- `ota_hw.c`: `m0` alrededor de `fl_jedec_ram`.

Con esto, `nested & FM1_CR_INFLASH` vuelve a significar "la corrida terminó dentro de una ventana de flash".

## 3. Lo que medí, y la corrección de mi propia aritmética de la fase 1

La fase 1 dijo que el respaldo contado de `fl_wait_ready(500000)` podía llegar a 1,5–10 s. **Es falso, y el número
sale del arnés que ya existe**: `tests/flash_window_test.c` compila el `fm1_flash.h` real contra registros en RAM y
un chip que nunca contesta, con TIMER4 congelado.

```
window: erase on a frozen clock -> 3050026 SPI0_CON accesses
window: the window is marked, bounded and restored (0 failed)
```

3 050 026 accesos a SPI0_CON para un erase con el reloj congelado. Un acceso es una lectura de SFR: del orden de
decenas de milisegundos, no segundos. Clase de la medición: **host x86-64 sobre el código real**; el reloj y el
divisor de SPI de la unidad no son estos, así que el número es orden de magnitud, no tiempo en el FM-1.

Conclusión corregida: con `n = max_us` la ventana de flash **no** llega a los 8 s a los ~5 µs por byte que el propio
driver documenta (~7,5 s), pero ese margen era de medio segundo y nadie lo había medido. El respaldo contado está
ahora en `FL_WAIT_MAX_READS` = 250 000 lecturas de estado (~3,8 s bajo la misma cifra), la mitad de la ventana:

```
antes:  erase con reloj congelado -> 3 050 026 accesos SPI0_CON  (n = 500 000)
ahora:  erase con reloj congelado -> 1 550 026 accesos SPI0_CON  (n = 250 000)
```

El arnés ahora también **exige** que ese erase termine dentro del tope y que el tope quede bajo el vigilante; si
alguien lo sube, el test se pone rojo. Con el reloj sano el plazo de 500 ms sigue siendo el que termina la espera; el
tope sólo gobierna el caso del reloj congelado, donde un fallo es la respuesta correcta y no una espera más larga.

La hipótesis de la fase 1 (la ventana como causa única del cuelgue) queda descartada, y el `/XIP` de la captura se
explica por la marca envenenada del punto 1.

## 4. Quién se detuvo: la escalera de diagnóstico, en la herramienta

`tools/fm1_crash.py` clasifica ahora el registro con las palabras que ya trae, en un orden que no adivina:

1. `vec != 0xFFFFFFFF` → **FALLA (excepción de CPU)**.
2. `nested & 0x10` → **VENTANA DE FLASH (XIP apagado)**.
3. `nested & 0x20` → **INTERRUPCIONES ENMASCARADAS**.
4. `stage == 10` → **RELOJ DE MILISEGUNDOS DETENIDO**.
5. `etm[3] != 0` → **CUELGUE DENTRO DEL ISR DE AUDIO**.
6. `etm[0] == 0` → **NO DETERMINADO** (no hay latido del loop que comparar).
7. `etm[2] - etm[1] >= 64` mitades → **SÓLO EL LOOP** (el audio siguió).
8. si no → **LOOP Y AUDIO JUNTOS**.

Un registro con `layout_warning` (fase 1) no se clasifica: sus bytes no son los de este firmware.

## 5. Supervisores: qué ya estaba y qué no hacía falta

- Audio: `fm1_audio_sup_step()` corre en el tick de 10 kHz de TIMER5, mira el bit de ALNK0 y el contador de mitades
  (escrito por el ISR de audio), con 0,5 s encendido y 4 s apagado. Se arma sólo cuando el loop ya dibujó un frame.
- Reloj: el loop escribe `stage = 10` si la espera agota su techo y `fm1_ms` no se movió, y **se salta el feed**
  del vigilante en ese caso: un reloj congelado no queda alimentado.
- Core 1: ya tiene tope propio (`FM1_MC_WAIT_TICKS` y `FM1_MC_WAIT_SPINS`), y al no volver un trabajo lo marca
  (`fm1_mc_lost = 2`), lo da por perdido y el audio sigue en un core. **No** produce cuelgue, así que no necesita
  reset propio: sumar un supervisor ahí habría agregado bytes para un fallo que no detiene la unidad.
- Almacenamiento y OTA alimentan el vigilante por página y por paso, no en un bucle vacío.

No agregué contadores persistentes nuevos ni moví umbrales.

## 6. Pruebas (host, x86-64)

- `tests/crash_tool_layout_test.py`: 20 comprobaciones, todas verdes; incluye las dos respuestas reales de la unidad,
  las ocho clases y los dos rechazos (sin FULL, con `DBG1`).
- `tests/flash_marks_test.py` (nuevo, registrado): exige el par de marcas en cada llamada directa a `fl_*_ram()` en
  `ota_hw.c`, `storage_hw.c` y `project.c`, y rechaza dos muestras defectuosas (sin guardar, y guardando sin
  restaurar). Verde.
- `tests/flash_window_test.c` compilado y corrido aquí: 18 comprobaciones verdes, con la medición de accesos y las dos
  nuevas (el erase con reloj congelado cae dentro de `FL_WAIT_MAX_READS`; el tope queda bajo los 8 s).
- `target build` del commit `54c4292f` (rama `fix/flash-marks`): **verde**, `margin gate: 0 fallo(s)`, RAMTEXT
  **3 724 / 5 008** (1 284 libres, igual que antes del cambio), `storage + ota` 19 590 / 19 600,
  `core + unattributed` 60 686 / 60 700, imagen 581 044 B. El nuevo tope no costó bytes de RAM.

## 7. Pendientes

1. **Bytes, medidos.** `target.yml` del commit `ebbd1414` (rama `fix/flash-marks`): `storage + ota` **19 602 / 19 600**,
   2 B sobre su tope. El par exterior de `ota_rawread` repetía la máscara que `fl_read` ya toma dentro; se quitó y el
   commit `e6febe7b` quedó **verde**: `storage + ota` 19 590 (10 B libres), `core + unattributed` 60 686 (14 libres),
   XIP 581 044 de 584 306 (3 262 libres; v3.5.94 era 581 028), RAMTEXT 3 724 de 5 008. `margin gate: 0 fallo(s)`.
2. **Publicación**: falta la entrega de §10 desde `main` (`tools/ship.py --note ...`), que sube un parche por encima de
   v3.5.94 y publica. La rama está medida y verde; no se integró porque el turno llegó al límite de la sesión.
3. **Versión de la unidad**: `0x12` responde JEDEC `0x856014`; `0x11` no responde. Sin la versión, el registro que
   entrega `0x14` sigue sin ser atribuible (fase 1).
4. Captura física nueva: con la marca ya honesta, un `/XIP` en el próximo registro sí dice algo.
