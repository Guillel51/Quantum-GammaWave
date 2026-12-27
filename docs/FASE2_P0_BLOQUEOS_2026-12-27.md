# FASE 2/4 — BLOQUEOS LATENTES, CORRUPCIÓN Y MEMORIA (2026-12-27)

Continúa la Fase 1 (`docs/FORENSICS_WATCHDOG_V3.5.100.md`). Todo lo de aquí es **medición**, y cada cifra dice
de qué clase es: `AC791N` = build/enlazado del firmware; `HOST` = prueba en x86-64; `CÓDIGO` = lectura del
fuente. No se cambió firmware en esta fase: la causa del cuelgue sigue sin estar demostrada y un parche sin
prueba física chocaría con §10 y con la prohibición de escribir en la unidad.

## 1. Concurrencia: qué se comparte y qué lo protege (CÓDIGO)

| Estado compartido | Escritor / lector | Protección |
|---|---|---|
| `fm1_mc_box` (job, arg, fn, check) | core 0 escribe, core 1 lee | `FM1_C1_SYNC()` (csync) antes y después de publicar `job` |
| `fm1_mc_box` (alive, done, bad, job_us) | core 1 escribe, core 0 lee | csync en la publicación de `done`; el `job_us` se publica antes |
| `felucca_dbg.halves`, `loop_ms`, `loop_halves` | ISR de audio / loop | palabra de 32 bits alineada: lectura parcial imposible en pi32v2 |
| `felucca_dbg.stage`, `page` | loop, ISR de fallo | palabras sueltas; el registro de cuelgue las lee en el arranque |
| pool de voces, ventanas por parte | core 0 (y core 1 en su trabajo) | `fm1_mc_job_busy()`: si hay un trabajo en vuelo, el teclado difiere el flush |
| `fm1_cr_marks`, `fm1_crash` | arranque, tail del fallo | `.noinit`, escritos antes de que el otro lado los lea |

**Regiones con interrupciones apagadas: tres, y las tres con su par.** `firmware/src/morph.c` (`msc_guard` /
`msc_unguard`), `firmware/src/motion.c` (`motion_guard` / `motion_unguard`) y `hal/fm1_flash.h` (`fl_enter`,
que además pone las marcas `FM1_CR_INFLASH` / `FM1_CR_IROFF`). `grep` sobre `firmware/src` y `firmware/hal`
no encuentra otra pareja suelta: no hay una `fm1_irq_save()` sin su `restore` en el árbol.

**Hand-off del mailbox.** `fm1_mc_run()` rechaza un segundo trabajo mientras haya uno en vuelo
(`job != done`), y `fm1_mc_wait()` decide por tres condiciones: `done == job`, `bad`, o el tope de tiempo y de
vueltas. Un trabajo perdido no deja el audio colgado: `fm1_mc_hold()` suelta core 1 y core 0 hace el trabajo.

## 2. Esperas: ninguna de hardware quedó sin tope (CÓDIGO)

| Espera | Tope | Dónde |
|---|---|---|
| byte SPI de flash | 50 000 pasadas (~6 ms) + `fl_io_err` que corta el resto | `hal/fm1_flash.h` `fl_spi_wait` |
| reloj de flash | `fl_wait_ready` con cuenta | `hal/fm1_flash.h` |
| SIE de USB | 20 000 pasadas; 50 timeouts seguidos apagan USB | `src/usb.c` `sie_rd` |
| trabajo de core 1 | 8 ms (TIMER4) **y** 200 000 vueltas | `hal/fm1_multicore.h` `fm1_mc_wait` |
| arranque de core 1 | 20 ms **y** 200 000 vueltas | `hal/fm1_multicore.h` `fm1_mc_start` |
| espera de `SETUP` del panel | `SETUP_IDLE_MS` 30 s + vueltas | `src/ui_input.c` |

Los dos `for (;;)` de `firmware/src` que quedaban (`gfx.c` elipsis, `gfx.c` fila de teclas) y el de
`ui_draw.c` (paso retenido) **terminan**: los tres tienen condición de corte que se alcanza. Ninguno depende de
un registro de hardware.

**Lo que esto descarta para el cuelgue de la Fase 1:** no es una espera de hardware sin fin ni la ventana de
flash. Encaja con lo que el registro ya decía (sin `/XIP` ni `/IRQ`) y con el dato duro: entre el último latido
del loop y el reset hubo **una sola mitad de audio** (~2 ms) — la ISR dejó de correr enseguida, y el loop dejó
de alimentar el watchdog. Eso es el CPU parado, no una espera que sigue viva.

## 3. Stack: medido del desensamblado del AC791N (`stack_worst.py`, clase AC791N)

| Stack declarado (`firmware/app.ld`) | Bytes |
|---|---|
| usuario core 0 (`_ustack_lo.._ustack_top`) | 14 080 B (13,75 KiB) |
| supervisor / ISR (`_sstack_lo.._sstack_top`) | 7 808 B |
| core 1 | 7 168 B (6 KiB de trabajo + 1 KiB de excepción) |

Cadena más profunda medida sobre el ELF de v3.5.100: **4 288 B**
(`fm1_cstart → fm1_main → ui_input → ui_input_frame → up_load → set_engine_of → apply_preset_to → fm4_load_preset → fm4_apply → …`),
o sea **30,5 % del stack de usuario**. No hay desborde estático, y el número es una cota inferior (un `call r0`
indirecto se reporta como `?`).

Marcos más grandes (mismo ELF):

| Función | Frame |
|---|---|
| `edit_param` | **3 608 B** |
| `ed_handle` | 2 616 B |
| `fm1_main` | 1 368 B |
| `ui_input_frame` | 1 168 B |
| `up_load` | 832 B |

**Riesgo nombrado:** un solo marco de 3 608 B es el 26 % del stack de usuario. Hoy la cadena que lo alcanza
mide 3 608 B y no se suma a la de 4 288 (son raíces distintas), pero cualquier llamada nueva desde
`edit_param` (un `preset_*`, un `fmt_*` grande) se paga sobre ese marco. **Pendiente para la Fase 3**: bajar ese
buffer a `.bss` o a un bloque prestado del pool, con el golden de UI idéntico.

## 4. Recursos: estado nuevo (AC791N, `main` = `f5aa3af9`, run `52131969768`, verde)

| Ventana | Usado | Tope | Libre | Suelo/reserva |
|---|---|---|---|---|
| XIP (imagen) | 580 808 | 584 306 | **3 498** | — |
| `.data+.bss` | 88 652 | 98 304 | 9 652 | — |
| POOL | 311 648 | 327 680 | 16 032 | suelo 8 192 (2×) |
| LOWBUF | 26 840 | 32 768 | 5 928 | suelo 1 024 |
| **NOINIT** | 15 644 | 15 696 | **52** | reserva 1 024 → **aviso** |
| RAMTEXT | 3 732 | 5 008 | 1 276 | — |

Módulos (todos `ok`, ninguno sobre su tope): `core + unattributed` 60 648, `engines` 28 030, `fx + slicer`
26 390, `graph (the pages)` 116 984, `graph + sequencer` 66 822, `storage + ota` 19 590, `ui (the rest)`
132 888, `usb + midi` 4 142, `voice + mod` 15 336.

**NOINIT es la ventana crítica**: 52 B libres y el gate ya la marca como aviso. Cualquier marca nueva de
diagnóstico que la Fase 3 quiera (una palabra de latido de TIMER5, un `pc` de la excepción previa) **no entra
sin liberar NOINIT primero**. Los candidatos medidos están en §5.

## 5. Mapa de riesgos restantes

| Riesgo | Estado | Qué falta |
|---|---|---|
| Cuelgue del CPU a los ~177 s (Fase 1) | **abierto**, sin causa demostrada | un latido desde TIMER5 y un contador de "dónde estaba el loop"; NOINIT tiene 52 B y no alcanza |
| NOINIT con 52 B | **crítico por margen** | liberar ≥ 200 B antes de instrumentar |
| `edit_param` con marco de 3 608 B | riesgo de stack, no desborde | mover el buffer fuera del stack |
| Trabajo de core 1 detenido a mitad (`fm1_mc_hold` con el trabajo en vuelo) | riesgo teórico de dato a medias en el pool | el pool se re-renderiza en core 0 en el bloque siguiente; falta una prueba que lo demuestre |
| Vectores de fallo con `vec = 1` previo (Fase 1) | **abierto** | su `pc`, que hoy no se guarda |
| Falso reset del supervisor de audio | hoy acotado por `armed` y por las dos ventanas (0,5 s / 4 s) | verificación en unidad |
