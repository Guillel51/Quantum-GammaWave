# FASE 4/10 — CAUSA RAÍZ DE BLOQUEOS, IRQ, MULTICORE Y DMA (2026-12-28)

Estado al abrir: `main` = `a4351a2d`. Nada de este documento se midió en la unidad física: **no se escribió ningún
firmware en el FM-1**. Toda afirmación dice su clase: HOST, firmware AC791N (ELF de CI) o física.

## 1. Resumen honesto

| Pregunta de la fase | Respuesta |
|---|---|
| ¿Se encontró una nueva causa raíz demostrable por software? | **No.** Los cuatro caminos que pedía la fase (mailbox, IRQ, ventana de flash, DMA/audio) se recorrieron con código en la mano y su comportamiento coincide con lo documentado. |
| ¿Se corrigió algo en esta fase? | **No hay cambio de firmware en este commit.** Un intento previo (`section_store` a `song_play.c`) se revirtió porque no compila en ese punto del unity (`a4351a2d`). |
| ¿El watchdog está resuelto? | **No.** Sigue abierto. Este documento explica qué clase de fallo ya se distingue y qué falta para decidir el resto. |
| ¿Hay tests nuevos? | No en este commit; sí se volvieron a ejecutar los 10 que cubren estas áreas (§5). |

No declaro resuelto el cuelgue. Una carrera teórica no es una causa.

## 2. Multicore: el protocolo, regla por regla

`firmware/hal/fm1_multicore.h`. El mailbox tiene dos líneas de caché: la de core 0 (`job`, `arg`, `fn`, `check`) y la
de core 1 (`alive`, `done`, `bad`, `job_us`). Las reglas, comprobadas en el código:

1. **Un trabajo por vez.** Core 1 acepta exactamente `done + 1`. `fm1_mc_run()` se niega si `job != done` (trabajo en
   vuelo) y devuelve 0; el llamador renderiza la parte en core 0. Probado: `tests/mc_busy_test.py`, `mc_box_test.c`.
2. **Un trabajo mal leído no se ejecuta.** La palabra `check` liga función, argumento y número de trabajo.
   `FM1_C1_CHECK` cambia con cada uno de los tres. Probado: `mc_box_test.c`.
3. **La espera tiene dos cotas.** `FM1_MC_WAIT_TICKS` (8 ms, TIMER4) y `FM1_MC_WAIT_SPINS` (200 000 pasadas). Una
   TIMER4 detenida no cuelga la ISR de audio. Probado: `mc_wait_bound_test.py`, `irq_priority_test.py`.
4. **El fallo se registra.** La rama de fallo anota `fm1_mc_max_ticks` antes de soltar el core (corregido en la
   Fase 2, `b5a894a0`). Probado: `mc_wait_bound_test.py`.
5. **Un core soltado no bloquea la flash.** `fm1_mc_job_busy()` empieza por `fm1_mc_on`, así que tras un fallo
   `fl_enter()` no devuelve −6 para siempre. Probado: `mc_box_test.c` (estado 3), `mc_busy_test.py`.
6. **El core 1 se pinta su propio stack** desde la Fase 3/4, con el guardián de 256 B fuera del área pintada.
   Probado en host: `tests/c1_stack_test.c`; la medición real necesita la unidad.

Lo que **no** está probado y sigue abierto: si core 1 pierde una lectura en uso real (defecto conocido de estas
unidades: Melodee #17/#21, fm1-x0x #10). El autotest de arranque lo detecta con ocho trabajos; si falla, el core se
suelta y el equipo sigue con un core. Eso es degradación, no cuelgue, y **nadie lo ha visto en la unidad del dueño**.

## 3. IRQ y secciones críticas: barrido completo, no "tres regiones"

Barrido de **16 sitios** de `fm1_irq_off()` / `fm1_irq_save()` en `firmware/` (sin contar comentarios), buscando un
`fm1_irq_on()` / `fm1_irq_restore()` que no llegue por una salida temprana:

| Resultado | Sitios |
|---|---|
| Pares balanceados, sin retorno entre medio | 9 |
| No son secciones, y se nombran con su razón (`msc_guard`, `motion_guard`, `fm1_irq_save`, el vector, la política de crash) | 6 |
| Sección larga, con su `on` más allá de la ventana (`project.c:1691` → 1740) | 1 |

El barrido es ahora un test permanente: `tests/irq_pairs_test.py`, registrado en `tests/run_tests.sh`. Falla si una
sección queda abierta por un `return`, también dentro de un `if (x) return 0;`. `--probe` demuestra que el guardia
muerde: agrega una sección con retorno temprano a una copia del árbol, en un directorio temporal, y exige que la
comprobación falle (y falla).

Ningún par quedó abierto. Además, la Fase 2 corrigió el defecto real que sí existía: `fm1_irq_restore()` **asignaba**
el handle en vez de liberar un nivel, y un handle viejo hacía `sti` dentro de una sección abierta (`b5a894a0`,
`tests/irq_restore_test.c`, el caso falla con la regla vieja).

## 4. DMA, audio y flash: por qué el programa no puede pillar XIP apagado

La ventana de flash apaga XIP (`SFC_CON = 0`). Si una instrucción se busca en flash mientras eso dura, el chip se
detiene entero: eso es `VEC FFFFFFFF` con audio y loop juntos.

| Entrada | Enmascara IRQ | Dónde |
|---|---|---|
| `fl_erase4k` | sí, un par por operación | `fm1_flash.h` |
| `fl_read` | sí, un par por llamada | `fm1_flash.h` |
| `fl_write` | sí, **un par por página de 256 B** | `fm1_flash.h` |
| `fl_jedec_ram` (vía `ota_jedec`) | sí | `ota_hw.c` |
| `st_erase`, `st_read` | sí (pares propios) | `storage_hw.c` |
| `st_prog` | **no enmascara**, pero llama a `fl_write`, que sí | `storage_hw.c` |

Conclusión demostrada por lectura del código: **no hay hoy una ruta que programe o borre flash con interrupciones
abiertas**, ni una que pase a `fl_prog_ram` un puntero fuera de RAM (los llamadores pasan `st_buf`, `&h`, `proj_wire`).
Si esa ruta existiera, el cuelgue sería inmediato al primer autoguardado, no a los 40 minutos.

El supervisor de audio (`fm1_audio_sup.h`) distingue hoy:

| Clase pedida | Qué la identifica | Qué la separa |
|---|---|---|
| A DMA activo y avanzando | `running` 1 y `halves` sube | nada que detectar |
| B DMA activo sin avanzar | `running` 1 y `halves` congelada 500 ms | respuesta `1` |
| C DMA deshabilitado | `running` 0 | ventana de 4 s |
| D ISR de audio detenida | `halves` congelada con el periférico en marcha | respuesta `1` |
| E TIMER5 detenido | `emu` = 0 en el registro | `cr_family()` / clase de parada |
| F Audio detenido, loop vivo | `emu` > 0 y `halves` avanzaron ≥ 64 | `cr_hang_audio_kept()` |
| G Loop y audio juntos | `emu` > 0 y `halves` ≤ 3 después del loop | `cr_hang_audio_kept()` = 0 |

B y D comparten respuesta porque comparten evidencia: con la mitad congelada, el firmware no puede saber si el que
se detuvo fue el DMA o la ISR. Separarlas pide leer un registro del periférico que este árbol no documenta; no lo
inventé. `tests/audio_sup_test.c`: **55 628 comprobaciones, 0 fallos** (host).

## 5. Pruebas ejecutadas en esta fase (todas host)

| Test | Resultado |
|---|---|
| `mc_box_test.c` | mailbox predicate passed |
| `mc_selftest_test.c` | second-core self-test passed |
| `mc_join_test.c` | mc join one core: hash CB6DABB6, peak 18635, parts-on-core1 0x00 |
| `audio_sup_test.c` | 55 628 checks, 0 FAILED |
| `mc_wait_bound_test.py` | both bounds in place |
| `mc_busy_test.py` | a job in flight is refused, core 1 stays alive |
| `irq_guard_test.py` | one counted mask, no early exit, the window refuses a busy core 1, the counter race-safe |
| `irq_priority_test.py` | TIMER5 above ALNK0, one nibble per source, two bounds on the wait |
| `irq_restore_test.c` | matched pairs unchanged; a stale handle cannot enable early; the counter saturates |
| `crash_stability_test.py` | nested fault, diag pack, wdt record, report bounds, supervisor armed by the loop |
| `irq_pairs_test.py` (nuevo) | 16 sites, every one closes the mask before it returns; `--probe` proves the guard bites |

No ejecutados aquí, y por qué: build AC791N y emulador (necesitan CI; el `target build` está rojo por el tope de
`core + unattributed`, +78 B), y cualquier soak (necesita la unidad).

## 6. La pista de los 40 minutos: qué la explicaría y qué no

Los 40 minutos (~2 400 000 ms) no coinciden con ningún contador del firmware: `fm1_ms` es de 32 bits (49 días),
`felucca_dbg.halves` de 32 bits, el supervisor cuenta 500 ms y 40 000 ms, y el único enmascarado de tiempo a 24 bits
(`ui.c:1830`) envuelve en **4,66 horas**. Un desbordamiento de contador, por tanto, **no** explica 40 minutos.

Lo que sí encaja con "40 minutos y peor tras apagar y encender":

1. **Estado que sobrevive al reset suave**: `.noinit` (`fm1_mc_bar`, `felucca_dbg`, el registro de cuelgue). Un
   apagado lo borra, así que debería mejorar, no empeorar. La observación del dueño va en contra de esta hipótesis.
2. **Un trabajo de core 1 que se alarga con el uso** (fragmentación del pool, una voz que no se libera): el core 1
   pasa de milisegundos a más de 8 ms, `fm1_mc_wait()` lo suelta, el equipo sigue con un core y a partir de ahí el
   render de core 0 se satura → mitad perdida → supervisor → reset. Esto **sí** empeora si el arranque deja el pool
   en un estado distinto, y es medible con lo que ya existe (`fm1_mc_max_ticks`, `cpu2_job_us`, `audio_lost`).
3. **Térmico o analógico** (DAC, ALNK0, oscilador): fuera del alcance de cualquier test de este host.

La prueba que decide entre 2 y las demás es una captura con `/IRQ` y la familia, más `cpu2_job_us` y
`fm1_mc_max_ticks` de la unidad. Ese código existe en el árbol y **no está instalado en el FM-1**: la unidad corre una
versión anterior. Sin autorización y backup no se instala nada.

## 7. Riesgo residual

1. El cuelgue en reposo sigue **sin causa demostrada**.
2. `core + unattributed` está +78 B sobre su tope: no se puede añadir instrumentación nueva sin liberar bytes.
3. B y D (DMA parado vs ISR parada) no se separan con la evidencia actual.
4. La validación física y el soak están pendientes y no se declaran hechos.

## 8. Commits

`a4351a2d` (revert del movimiento de `section_store`, verificado con el build host), y este documento.
