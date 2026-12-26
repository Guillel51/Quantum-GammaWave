# FASE 4/6 — esperas, supervisor y resets: la regla que faltaba

Fecha: 2026-12-26. Versión de trabajo: v3.5.80.
Clases de evidencia: `[HOST]` tests ejecutados en este equipo; `[CI]` los workflows de GitHub; `[UNIT]` la unidad
FM-1, conectada y sin canal de lectura (ver §6). **No hubo prueba física en esta fase.**

## 1. Lo que ya estaba, y no se repite

| espera | salida independiente | desde |
|---|---|---|
| `fl_wait_ready`, `fl_cache_idle_to`, `fl_sfc_idle_to`, `fl_spi_wait` | fecha de TIMER4 **y** contador | v3.5.6 / FASE 2-2 |
| `fm1_delay_us` / `fm1_delay_ms` / `fm1__wait` | `FM1_WAIT_SPINS` (contador) | v3.5.43 |
| `fm1_mc_wait` | ticks de TIMER4 **y** `FM1_MC_WAIT_SPINS` | v3.5.14 |
| `sie_wr` / `sie_rd` (SIE de USB) | `n` = 20 000, y `usb.up = 0` tras 50 fallos | FASE 2/3 |
| `panel_setup` | contador | FASE 2/3 |
| giro de espera del lazo principal | `spins < 1 000 000` + `stage = 10` | v3.5.18 |
| `con_inp` (consola) | `n >= 400 000` además de los 20 ms | FASE 3 2026-12-23 |

El supervisor de audio (v3.5.78) decide en el tick de 10 kHz con el bit de ALNK0 y `felucca_dbg.halves`, y su
disparo pide reset con `FM1_CR_STALL` antes de `fm1_reset_now()`. La muerte de TIMER5 tiene su propio camino: el
giro de espera del lazo no encuentra el reloj, escribe `stage = 10`, y el lazo **deja de alimentar el watchdog**
mientras el stage valga 10 (`crash_stability_test.py` fija las tres piezas). El watchdog se arma a 8 s
(`fm1_wdt_arm(0x0D)`) en la primera línea útil del arranque y no se detiene nunca.

## 2. Lo que faltaba: la regla, no una espera más

Cada corrección anterior fue una espera arreglada a mano. `tests/wait_audit_test.py` lee **todo** `firmware/`
(una sola unidad de traducción), encuentra los bucles que esperan hardware o estado (condición que nombra un
registro, `_done()`, `fm1_ms`, `usb.`, `mc_box`, `chain_busy`, `flash_ok`, `cdc.`, …, o un `for (;;)` cuyo cuerpo los
nombra) y exige que cada uno tenga una segunda salida: un contador que compara, una fecha leída de **otra** fuente,
o una macros con dueño (`FM1_WAIT_TICKS`, `FM1_WAIT_UNTIL`).

- Un `for (i = 0; i < N; i++)` es un bucle contado y no una espera: no se reporta.
- Los bucles infinitos a propósito están declarados con su razón y el test falla si desaparecen: los cuatro pedidos
  de reset de `hal/fm1_sys.h`, el bucle retenido del núcleo 1, la guarda de fallo anidado de `fm1_fault_c`, el lazo
  del firmware y el del loader. La exención vale sólo para el bucle **sin** `break`/`return`: una espera dentro de
  una función declarada sigue necesitando su tope.
- Autocomprobación: una muestra `while (!fm1_usb_sie_done());` debe fallar, una con `--n` y la muestra de
  `fm1_reset_now()` no.

Inventario medido hoy `[HOST]`: **14 esperas, 9 retenciones declaradas**, ninguna sin segunda salida.

## 3. Los dos defectos que encontró

### 3.1 `ed_flash_stop()` — el tope era el reloj que puede morir, y alimentaba al perro

`firmware/src/editor.c`, llamado por cada escritura que el editor hace a la flash (proyecto, backup, FM6, presets
de usuario). Su único tope era `fm1_ms - t0 < 100u`, y `fm1_ms` es el contador de TIMER5: con el audio ISR muerto y
el reloj de milisegundos parado — los dos fallos que llegan juntos — `song.playing` no baja nunca, la fecha no llega
nunca, y el bucle **alimentaba el watchdog en cada vuelta**. Resultado: la unidad congelada dentro de una escritura
del editor, sin reset y sin registro, exactamente la clase que el informe del propietario deja sin evidencia.

Corrección: `n = 400000u` y `&& --n` en la condición. Al agotarse, la función contesta «no se detuvo» y **todos** los
llamadores ya tratan eso como «no escribas»: `editor_fm6.c` devuelve 3, `editor_backup.c` devuelve 3, `ED_PROJECT`
no confirma, `ED_UP_PUT` contesta 2. La salida es segura porque estaba escrita antes; lo que faltaba era el camino
para llegar a ella.

### 3.2 `fm1_mc_start()` — 20 ms de TIMER4 y nada más

Su comentario decía que un reloj parado «resetea en vez de colgarse» (cierto: nadie alimenta al perro ahí), pero eso
es un arranque de 8 s sin pantalla por un saludo de 20 ms. Ahora comparte lo que `fm1_mc_wait` ya tenía:
`n = FM1_MC_WAIT_SPINS` y `!!--n`. El llamador ya trata `!alive` como «núcleo 1 retenido, sigo con un núcleo».

## 4. Medido, con su clase

- `[HOST]` `tests/wait_audit_test.py`: 14 esperas, 0 abiertas, 9 retenciones declaradas presentes; autocomprobación
  en las dos direcciones.
- `[HOST]` `tests/flash_wait_bound_test.py`, `tests/xip_off_test.py`, `tests/audio_supervisor_test.py`,
  `tests/crash_stability_test.py`, `tests/ram_fault_test.py`: verdes (sin cambios en lo que fijan).
- `[HOST]` `ui_test` compila y corre completo con los dos cambios (el `editor.c` y el `hal/` nuevo).
- `[CI]` `target build` del commit `af098f0e`: **rojo** en `margin_gate` por `ui (the rest)` 132 884 contra un
  allowance de 284 (el baseline es 132 590): mi contador cuesta 10 B. El cap no se mueve (132 890, quedan 6 B) y el
  crecimiento se declara en `target.yml` con esa medida; el gate vuelve a correr en el commit que lo declara.

**No medido aquí, y una corrección:** el primer `target build` de esta fase falló en `margin_gate` (no en el cap):
`ui (the rest)` 132 884 sobre un allowance de 284. Los 10 B son el contador de `ed_flash_stop`; se declaran con la
medida y el cap queda intacto.

**No medido aquí:** cuántos nanómetros de la unidad tarda un paso del contador nuevo (el coste en XIP lo mide el
linker, no el cronómetro); el tiempo real de recuperación tras un cuelgue inyectado; los bloques de audio perdidos
durante una ventana de flash.

## 5. Lo que el supervisor sigue sin cubrir, dicho sin adornos

1. **TIMER5 muerto** → lo cubre el lazo (stage 10 → deja de alimentar → reset del watchdog). No lo cubre el
   supervisor, porque vive en el mismo tick.
2. **TIMER5 vivo, DMA parado o ISR sin avanzar** → el supervisor de v3.5.78 (0,5 s con ALNK0 habilitado y `halves`
   quieto) pide reset con marca.
3. **TIMER5 vivo, audio andando, núcleo 1 detenido** → no hay supervisor de núcleo 1 más allá de `fm1_mc_wait`
   (que retiene y sigue con un núcleo) y del `alive` del arranque. La música no se detiene por eso; no hay registro
   de que ocurrió más allá de `fm1_mc_lost` en el diagnóstico empaquetado.
4. **Pérdida de alimentación** → no se conserva nada en `.noinit` más allá de lo que el arranque encuentre: el
   registro se pierde, y esta fase **no** afirma lo contrario.
5. **Reset externo / VDDIO / VCM / 1V2** → se leen y se nombran en la página (`cr_reset_name`); no se inyectan aquí.

## 6. Prueba física: bloqueada, y por qué

La unidad está conectada. `MI_00` sigue ligada a `usbaudio.sys`: el bind a WinUSB pide administrador y la
aprobación no llegó; por MIDI los puertos abren y no cruza un byte (FASE 2). Sin canal de lectura no hay forma de
recuperar un registro tras un fallo inducido, y **no se escribe la flash del propietario** (AGENTS §3). Así que las
pruebas de §6 del pedido —reproducción prolongada, paradas y reinicios de audio, inyección controlada, reconexión
USB, arranques repetidos— **no se hicieron**. Se reportan como bloqueadas, no como hechas.

## 7. Pendiente que pasa a la fase siguiente

1. Confirmar en CI el `host tests` completo de esta entrega (el de `cc4aefdf` seguía en curso al cerrar la fase).
2. Con el bind a WinUSB aprobado: inyectar una parada del audio y otra del reloj, y recuperar por `0x14` la marca
   (`FM1_CR_STALL` y `stage = 10`) junto con el tiempo de recuperación.
3. Un supervisor del núcleo 1 que deje marca cuando el núcleo está retenido y la música sigue — hoy sólo hay
   `fm1_mc_lost` en el diagnóstico empaquetado.
