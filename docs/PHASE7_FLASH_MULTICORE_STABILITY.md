# P1 FASE 7/13 — flash, XIP, core 1 y watchdog: qué está cerrado y qué no (2026-12-29)

Árbol al empezar: `main` en `2c2372e3` (v3.6.15, fase 6/12). Este documento es la auditoría que la fase pide y
registra el único cambio de firmware que sale de ella (`fm1_mc_revs`, el contador de recuperaciones de core 1 que
MENU > ABOUT muestra como `R n`), más la mejora del registrador de soak.

Clases de medición, como manda §4: **estático** = lectura del código y del desensamblado del build de destino;
**HOST** = prueba que corre en x86-64 con `tests/run_tests.sh`; **AC791N** = números del ELF de CI; **unidad** = no
hay, no se flasheó nada y no se midió nada en un FM-1.

## 1. Las dos capturas no son la misma causa, y siguen separadas

| Captura | Qué dice | Clase |
|---|---|---|
| 2026-12-26 | cuelgue con `gap` 0 y XIP apagado: la CPU murió **dentro** de una llamada de flash | estático + registro |
| 2026-12-27 | excepción de CPU con `pc` bajo, fuera de la imagen | estático + registro |

Este documento no une las dos. La primera es la ventana de flash (§2); la segunda es una excepción (§4).

## 2. Rutas de flash: cada una, con su espera, su salida y su diagnóstico

Todo lo que corre con XIP apagado vive en `.ram_text` (`RAMFN`/`RAMINL` en `firmware/hal/fm1_flash.h`), y el build
tiene una regla que rechaza una llamada desde ahí a código de la imagen. Esa regla es la que impide "ejecutar código
XIP sin XIP"; no es una convención.

| Ruta | Espera | Techo | Salida | Diagnóstico | Recuperación |
|---|---|---|---|---|---|
| `fl_enter` | `fl_cache_idle_to(1 000 000)` y `fl_sfc_idle_to(1 000 000)` | cuenta de lecturas | -3 / -4, XIP intacto | `rc` al que llama | no se toca el SFC |
| `fl_enter` | job de core 1 en vuelo | — | **-6**, XIP intacto | `rc = -6` | el llamador reintenta luego |
| `fl_tx`/`fl_rx` | `fl_spi_wait` | 50 000 giros (~6 ms) | `fl_io_err = 1` | el error viaja en cada `fl_*` (`-5`) | la operación falla, no cuelga |
| `fl_wait_ready` | listo del NOR | reloj (500 ms erase / 10 ms page **y** 250 000 lecturas) | -4 | `rc = -4` | XIP se restaura igual en `fl_exit` |
| `fl_inval` | cache idle por línea | 1 000 000 por línea | `fl_io_err = 1` | igual que arriba | — |
| `fl_exit` | SFC idle | 1 000 000 | `fl_io_err = 1` pero **restaura XIP igual** | marca | la CPU queda ejecutable |
| `st_read`/`st_erase`/`st_prog` | las de arriba | — | `rc` | `-8` fuera de rango, `-6` core 1 ocupado | el que llama decide |

Reglas que se cumplen y que el árbol hace cumplir con tests:

- **Ninguna espera depende solo del reloj.** `fl_wait_ready` lleva su cuenta además del `T4_CNT`
  (`tests/flash_wait_bound_test.py`), y la de core 1 también (`tests/mc_wait_bound_test.py`).
- **La ventana no abre con core 1 en vuelo.** `fl_enter` pregunta `fm1_mc_job_busy()` — que empieza por
  `fm1_mc_on`, para no confundir un core dado de baja con un trabajo en vuelo (`tests/mc_busy_test.py`,
  `tests/flash_window_test.c`).
- **Las marcas las baja quien las sube.** `FM1_CR_INFLASH` se sube en `fl_enter` y la baja el llamador con el byte que
  encontró; `FM1_CR_IROFF` igual (`tests/flash_marks_test.py`).
- **Un flash desde un ISR anidado está prohibido por test.** `tests/isr_flash_test.py` y `tests/render_flash_test.py`
  recorren las rutas de dibujo y de sonido.
- **El periférico se restaura siempre.** `fl_exit` reescribe `SPI0_CON`, `IOMAP_CON0` y `SFC_CON` en ese orden, y
  `st_erase` vuelve a dejar `fm1_cr_marks` como estaba.

### 2.1 Hallazgo abierto, y por qué no se "arregla" a ciegas

`fl_enter` devuelve **-6** cuando core 1 tiene un trabajo en vuelo, y el contrato dice "el llamador reintenta
después". **Ningún llamador reintenta**: `storage.c` propaga el `rc` (`st_read` → `proj_import` falla, `st_prog` →
el guardado falla). Con el reparto actual, un flash sólo coincide con un trabajo de core 1 si una interrupción se
anida dentro del bloque de audio, y el árbol tiene tests que prohíben abrir la ventana desde el ISR. Por eso hoy no
hay ruta alcanzable; queda escrito y con nombre porque el comentario de `fl_enter` promete un reintento que no
existe. Cambiarlo (un reintento acotado en `storage_hw.c`) cuesta bytes en `storage + ota` y no hay ruta que lo
ejercite: no se hace en esta fase, se deja como pendiente medido (§6).

## 3. Core 1: qué pasa cuando se pierde, y qué pasa al volver

`fm1_mc_wait()` da core 1 por perdido a los 8 ms, con `bad` o con un fault, y deja `fm1_mc_on = 0`. Desde la fase
2/12 hay una vuelta: `fm1_mc_revive()`, llamada por `fx_rev_service()` en el lazo principal, un intento cada 240
pasadas (~4 s), sólo si `fm1_mc_on == 0 && fm1_mc_lost != 0`, y limpia la marca únicamente si el arranque contesta 1.

Preguntas de la fase, con la respuesta que el código permite sostener:

| Pregunta | Respuesta | Base |
|---|---|---|
| ¿Y si se pierde repetidamente? | Cada vuelta es **un** intento paced y el contador de intentos se reinicia al perder otra vez. No hay lazo: un core que no arranca se intenta una vez cada ~4 s | `mc_revive_test.c` (HOST) |
| ¿Un trabajo viejo puede terminar después del timeout? | **Sí, y el protocolo lo absorbe**: `fm1_mc_start()` pone `box.done = box.job` y `fn = 0`, así que la escritura tardía de `done = job_viejo` escribe el mismo valor que ya está, y el siguiente trabajo es `job + 1` con su palabra de control | estático |
| ¿Queda un mailbox obsoleto? | No como puntero: `check` se reescribe con cada entrega y core 1 rechaza cualquier cosa que no sea `done + 1` con la palabra correcta; lo que rechaza lo cuenta en `bad` y core 0 lo da de baja al primer `bad` | `fm1_c1_main`, `mc_box_test.c` |
| ¿Se puede reiniciar con trabajo pendiente? | `fm1_mc_start()` empieza por `fm1_mc_hold()` (C1_CON: bit 1 puesto, bit 3 limpio) y recién después publica la entrada. Si el silicio obedece el hold, el core viejo no sigue | estático — **la única parte que no se puede probar sin unidad** |
| ¿El reinicio puede duplicar operaciones? | Si el hold **no** parara al core viejo, sí: dos cores podrían aceptar `job + 1`, y el trabajo de fx es aditivo sobre los buses. Es el riesgo residual de la fase, y se anota abajo | razonamiento, sin unidad |
| ¿FX y buses quedan consistentes? | `fx_bad`/`fx_trips` y `rev_clear` corren en el camino de reanudación; `mc_jobs` y `mc_mask_last` se recalculan por bloque, no se acumulan | estático |
| ¿Se reparte el trabajo otra vez? | `mc_mask_last` se escribe por bloque según lo que core 1 tomó; con `fm1_mc_on == 1` el siguiente bloque vuelve a repartir | estático |

**Riesgo residual, escrito y no disimulado:** no hay evidencia de que `fm1_core1_stop()` detenga al core 1 a media
instrucción. Si no lo hace, una vuelta puede dejar dos cores aceptando trabajo. Antes de subir la frecuencia de
reintento o de revivir tras un fault (no tras un timeout) hay que medirlo **en la unidad**. Por eso la vuelta sigue
paced a ~4 s y sólo ocurre tras una pérdida registrada.

### 3.1 Lo que entrega esta fase en core 1

`fm1_mc_revs`: un byte que cuenta **recuperaciones** (arranques contestados 1), nunca intentos. Se escribe sólo
donde la vuelta acaba de tener éxito, jamás en el ISR ni por pasada. Se lee en la consola como **`cpu2_revives`**,
al lado de `cpu2_wait_max_us` y `cpu2_job_us`, que ya estaban; 0 es una sesión que nunca perdió el core. Prueba:
`tests/mc_revive_test.c` comprueba que un intento fallido no suma y que dos pérdidas con dos vueltas dan 2.

**Por qué no está en ABOUT, medido y no supuesto:** el indicador de cores de ABOUT ya existe (`mc_status()`:
`CORES 2` / `CORES 1 (FAULT)` / `CORES 1 (NO ANSWER)`…, con `J n` y `TRIP n`). Añadirle `R n` costó **+28 B** en
`ui_graph.c` y el `target build` lo midió: `graph (the pages)` 120 092 B contra un cap de 120 064 B. Ese módulo está
**exactamente en su tope, con 0 B libres**, así que la fila no entra sin recortar código de dibujo; el cap no se sube
para que un rojo desaparezca. El dato vive en la consola, que no pide bytes en ese módulo.

## 4. Watchdog y diagnóstico: siete clases, cada una con su evidencia

| Clase | Quién la detecta | Qué deja |
|---|---|---|
| Watchdog | periodo de 8 s desde el fin del arranque (`fm1_wdt_arm(0x0D)`); el lazo **no alimenta** cuando `stage == 10` (reloj congelado) | registro de hang con `stage` |
| Excepción de CPU | vector en `fm1_irq.h`, `fm1_core1_fault` para el core 1 | registro completo con `pc`, `psr`, traza |
| Hang sin vector | el lazo deja de pasar: lo cubre el watchdog | `LOOP`/`etm` del registro |
| Reset externo | `fm1_reset_reason()`: `p3_rst` bit 0/1/3/4/5 y `rst_src` bit 5 | campo `reset` |
| Pérdida de core 1 | `fm1_mc_lost` (1 bad, 2 sin respuesta, 3 fault) y `fm1_c1_beat` en el registro | `dbg`, ABOUT |
| Bloqueo de flash | `FM1_CR_INFLASH` subido y no bajado + `/XIP` en el registro | `nested` bit 0x10 |
| Audio detenido | supervisor de audio en el tick de 10 kHz: ALNK0 habilitado y ninguna mitad en 0.5 s | `FM1_CR_STALL` + reset + registro |

Lo que el lazo **no** hace: alimentar el watchdog a ciegas. Además de saltarse la alimentación con el reloj
congelado, el audio tiene su propio detector y su propio reset, así que "el lazo pasa pero no suena" no se queda
quieto: reinicia y el registro lo dice (`AUD`). Sobre core 1 perdido el lazo sigue alimentando **a propósito**: el
sonido no se detiene (core 0 hace el trabajo), y reiniciar por eso sería peor que seguir. Esa decisión está escrita
en `docs/CRASH_90MIN_ROOT_CAUSE.md` §2.

Nada de esto se ajustó en esta fase: ni un timeout, ni un periodo, ni una alimentación.

## 5. Captura sin pantalla: el registrador

`tools/fm1_soak.py` ya guardaba un JSONL por sesión con `count`, `reset`, `vec`, `dbg` (el latido de core 1),
`emu`, `stage`, `page`, `nested` con las marcas `/XIP`, `/IRQ`, `/STALL`, `loop_ms`, `loop_halves`,
`halves_at_reset`, `in_audio`, la identidad del `.fwsc` (SHA-256) al abrir y al cerrar, las lecturas fallidas y su
clase, y `last_good` con lo último que la unidad dijo antes de un hueco. **La computadora conserva el histórico**: el
archivo se abre en modo `append` y cada lectura se vuelca al disco (`flush`) antes de la siguiente.

Lo añadido en esta fase: **`since_prev_s`**, el tiempo real entre esta lectura y la anterior, para poder decir si un
hueco de datos fue una lectura lenta del host o un cuelgue de la unidad.

`mc_lost` y `mc_max_ticks` **no** están en los 96 bytes del registro 0x14: el soak los escribe como `null` con la
razón en `live_not_in_record`, y se leen en MENU > ABOUT y en la consola. Meterlos en el registro cuesta formato y
pruebas (registro, `fm1_crash_tool`, arranque): queda como pendiente nombrado, no se hace a última hora.

Procedimiento de soak físico, listo para cuando se autorice (no se ejecutó):

```bash
# 1. el binario que se va a observar, con su hash
python3 tools/fm1_soak.py --scenario A --minutes 150 --period 60 \
        --port COM7 --out soak-$(date +%Y%m%d).jsonl \
        --firmware release/Quantum-GammaWave-*.fwsc
# 2. al terminar: incidentes, sesiones y huecos
python3 tools/fm1_soak.py --summary soak-$(date +%Y%m%d).jsonl
```

Criterio de lectura: `count` que sube = incidente; `dbg` congelado entre dos lecturas = core 1 detenido; `marks`
con `XIP` = la ventana quedó abierta; `stage` 10 = reloj congelado; `since_prev_s` grande sin lectura fallida = el
host tardó; lectura fallida = el puerto o la unidad.

## 6. Pendientes, con nombre y sin disfraz

1. **El reintento de `-6`** en `storage_hw.c` (§2.1): no hay ruta que lo alcance hoy; escribirlo cuesta bytes en
   `storage + ota` (178 B libres) y necesita un test que simule core 1 ocupado en el arnés de host.
2. **`mc_lost`/`mc_max_ticks` en el registro 0x14**: el soak los quiere correlacionar con `count` y `dbg`.
3. **El hold del silicio** (§3): sólo lo responde una unidad. Hasta entonces la vuelta sigue paced y sólo tras
   pérdida registrada.
4. **El cuelgue de 90 minutos no está resuelto**: no hay firmware nuevo validado en la unidad. Lo que hay es la causa
   del lado software (core 1 perdido y vuelto, marcas y supervisores) y un procedimiento de captura que dirá cuál de
   las siete clases fue.

## 7. Lo que corre en esta fase, y su clase

- HOST: `mc_revive_test` (contador de recuperaciones incluido), `mc_box_test`, `mc_wait_bound_test`,
  `flash_window_test`, `flash_wait_bound_test`, `flash_marks_test`, `isr_flash_test`, `render_flash_test`,
  `audio_sup_test`, `audio_supervisor_test`, `soak_count_test`.
- AC791N: el `target build` de CI mide el coste de `fm1_mc_revs` y el `R n` de ABOUT en los caps de módulo.
- unidad: **nada**. No se flasheó, no se reinició, no se escribió nada en el FM-1.
