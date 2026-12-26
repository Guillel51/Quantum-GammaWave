# FASE 1/10 — El vigilante de v3.5.94: qué dice la unidad y qué no dice su registro

Fecha: 2026-12-26. Unidad: M-VAVE FM-1 conectada (`USB\VID_1209&PID_0001&MI_00`, puerto MIDI `Felucca`).
Sólo lectura: no se escribió flash, no se flasheó, no se tocó el bootloader.

## 1. Lo que se leyó de la unidad (medido, tres veces)

`tools/fm1_crash.py` (comando `0x14`) el 2026-12-26 a las 20:24Z, 20:47Z y 20:53Z. Los tres JSON están en
`tests/data/fm1_crash_unit_2026-12-26*.json`.

| palabra | valor (las tres lecturas) |
|---|---|
| magic | `0x43525348` "CRSH" |
| count | 1 |
| vec | 1 |
| pc | `0x000005DA` |
| rets | `0x02000CEC` |
| emu / dbg | 8 / `0x00080000` |
| sp / usp | `0x01C7C068` / `0x01C799E4` |
| etm | 0, 4, `0x01C799E4`, **`0x44424731`** |
| core | `0x000005DA`, luego `0x000005DE` |
| nested | **`0x00000010`** |
| stage / page / reset | `0x01C75476` / 0 / 4 |
| gx | `0x01C799E4` |

Y `0x12` **sí responde** (24 B): `01 00 856014 00001000 00000100 10000001` → JEDEC `0x856014`, el part de 1 MiB
documentado. `0x11` no responde. La consola CDC sigue sin enumerar.

## 2. Los tres hechos que invalidan leer ese bloque campo por campo

1. **`nested` no lleva `FM1_CR_FULL` (bit 1).** El escritor del cuelgue en `firmware/src/main.c` termina con
   `h->nested = FM1_CR_FULL | cr_marks`, y lo escribe como **último store** a propósito. Un registro de este
   firmware no puede salir sin ese bit. Además `0x10` es `FM1_CR_INFLASH`, que sólo aparece en `cr_marks`.
2. **`0x44424731` en `etm[3]` es `DBG1`**, la magia de `felucca_dbg` (`firmware/src/audio.c:16`). El bloque de 96 B
   se mete en la estructura de depuración que vive al lado en `.noinit`: el ancho/orden de `fm1_crash_t` que corre
   en la unidad **no es** el de HEAD.
3. **`core` cambió entre dos lecturas** (`0x5DA` → `0x5DE`) sin reinicio: son bytes vivos de la estructura vecina,
   no un campo escrito por un incidente.

Consecuencia: `reset = 4` y `reset_name = WATCHDOG` de esas lecturas **no son evidencia** de la causa del último
reinicio. Antes de esta fase, `tools/fm1_crash.py` los imprimía como hecho.

## 3. De dónde sale `/XIP` en la pantalla, y por qué no se puede atar todavía a este incidente

`firmware/src/ui_dxb_crash.c:192`: `if (c->nested & FM1_CR_INFLASH) ap(d, " /XIP");`. El bit lo pone
`fl_enter()` (`firmware/hal/fm1_flash.h`) **después** de `SFC_CON = 0`, y lo baja el llamador de XIP restaurando
`fm1_cr_marks = m0`. Es decir: `/XIP` significa "en el instante en que el arranque copió `fm1_cr_marks` al registro,
el byte decía que había una ventana de flash abierta". Eso es todo lo que prueba.

Un registro que además **no lleva FULL** no es atribuible: el arranque escribe FULL al final de su bloque, así que
un `nested` sin FULL dice que la copia de marcas que se lee no vino de ese bloque. Por eso el `/XIP` de la captura
del dueño y el `/XIP` de estas lecturas **no** son todavía el mismo hecho.

## 4. Auditoría del camino de flash/XIP (`firmware/hal/fm1_flash.h`)

Lo que está acotado y no puede dejar XIP apagado para siempre:

- `fl_enter` marca INFLASH **después** de apagar XIP, y sus salidas tempranas (`-6` trabajo de core 1 en vuelo,
  `-3` caché, `-4` SFC, `-1` modo continuo) ocurren **antes** de `SFC_CON = 0`. No hay marca obsoleta por esas vías.
- `fl_exit` restaura `SFC_CON` **siempre**, también con `fl_io_err` puesto: todo camino que retorna enciende XIP.
- Las esperas tienen tope contado además del reloj: `fl_spi_wait` 50 000 giros, `fl_cache_idle_to` y
  `fl_sfc_idle_to` 1 000 000, `fl_wait_ready` `--n`. Un `T4_CNT` congelado ya no cuelga el bucle (v3.5.x FASE
  CRASH 1/2).
- `fl_io_err` corta las lecturas siguientes, así que un bus muerto no cuesta una espera por byte.

Lo que **sí** puede dejar la unidad sin XIP y sin vector, y es la hipótesis principal:

- `fl_wait_ready(max_us)` usa `n = max_us` **lecturas de estado** como respaldo del reloj. Un erase pasa
  `max_us = 500000` → 500 000 lecturas completas de RDSR (CS bajo, `0x05`, leer, CS alto). Con el reloj congelado,
  ese respaldo es el **único** tope, y a 3–20 µs por lectura son **1,5 s a 10 s** dentro de la ventana, con las
  interrupciones enmascaradas y XIP apagado: ni el loop ni el ISR de audio pueden buscar su próxima instrucción, y
  nadie alimenta el vigilante. 8 s de contrato: el respaldo **puede pasarse**. El comentario del propio código dice
  `max_us / 2`; el código dice `max_us`. Esa es una discrepancia real, medida en el código, no supuesta.
- No hace falta un part defectuoso: basta que la espera de un erase se alargue de verdad (part gastado, CS que se
  queda bajo). El registro resultante sería exactamente el de la captura: sin vector, sin PC, loop y audio parados
  juntos (`AUD+12` son 12 mitades, muy por debajo del umbral 64 de `cr_hang_audio_kept`), y `/XIP` puesto.

No se cambió todavía porque `fl_wait_ready` vive en `.ram_text` (ventana con 1 024 B de piso) y el árbol de `main`
es el publicado v3.5.94: un cambio ahí exige medición de `RAMTEXT` en el build de destino, no una suposición.

## 5. Auditoría del vigilante

- Se arma dos veces: `0x0F` (32 s) durante el arranque (`main.c:779`) y `0x0D` (8 s) al entrar al loop
  (`main.c:609`).
- Alimentan: el loop (`main.c:627`, y **se salta el feed** cuando `stage == 10`, la regla de v3.5.10 para que un
  reloj congelado no quede alimentado), splash (`main.c:565`), consola, editor, `storage.c` (`st_load` al entrar,
  `st_save_to` antes del erase y **una por página**), OTA, página de crash y `ui_input`.
- El bloque de cuelgue de `main.c` exige `CR_RST_AMBIENT` **o** `FM1_CR_STALL` y `boots > 1`, y escribe
  `vec = 0xFFFFFFFF`, `nested = FULL | marcas`. Por eso un registro sin FULL no puede venir de ahí.

## 6. Cambios de esta fase

- `tools/fm1_crash.py`: nuevo `layout_warning()`. Un `0x14` cuyo `nested` no lleva FULL, que trae bits que ningún
  escritor pone, o que contiene `DBG1` en cualquier palabra de datos, se **guarda y se imprime** pero se marca
  `LAYOUT:` y ya no se lee como campos de este firmware. El JSON lleva `layout_warning`.
- `tests/crash_tool_layout_test.py` (nuevo, registrado en `tests/run_tests.sh`): las dos respuestas reales de la
  unidad se marcan; un registro de cuelgue como el que escribe `main.c` (`vec 0xFFFFFFFF`, `nested = FULL|INFLASH`)
  no se marca; sin FULL se marca; con `DBG1` se marca. 11 comprobaciones, todas verdes.
- `tests/data/fm1_crash_unit_2026-12-26.json` y `_b.json`: las lecturas, con nonce, CRC y CRC del cuerpo.

Recursos: sólo herramientas y tests de host. La imagen de destino no cambia (0 B).

## 7. Lo que queda abierto

1. **Identificar el build de la unidad.** `0x12` responde y `0x11` no; el `0x14` no coincide con HEAD. Sin saber
   qué firmware corre, ningún campo del registro es atribuible. Falta un comando que devuelva la versión (o leer el
   `.noinit` por la consola, que sigue sin enumerar).
2. **Cerrar el hueco de `fl_wait_ready`**: el respaldo contado debe quedar por debajo del periodo del vigilante
   aunque el reloj esté congelado (probarlo con `tests/flash_window_test.c`, que ya simula los registros), y medir
   `RAMTEXT` antes y después en el build de destino.
3. **Reproducir la ventana en la unidad** sólo con un procedimiento de recuperación verificado: hoy está prohibido
   escribir flash.

No cierro el cuelgue de v3.5.94 con una función culpable: la captura no tiene PC, y el registro que la unidad
entrega hoy no es uno de este firmware. La hipótesis con evidencia de código es la ventana de flash con el reloj
detenido, y el paso que la confirma o la descarta está en el punto 2.
