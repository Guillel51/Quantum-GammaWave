# FASE 3/6 — watchdog espontáneo, IRQ, multicore, DMA y corrupción

Clase de cada afirmación, separada a propósito:

| nivel | qué es | qué hay hoy |
|---|---|---|
| causa demostrada | un mecanismo que explica la captura y que se puede reproducir | **ninguna** |
| corregido en host | un invariante del fuente o del modelo que un test verde sostiene | IRQ, multicore, supervisor de audio (abajo) |
| compilado en target | el ELF AC791N de v3.6.9 con sus gates | sí, imagen 580 964 B, 0 fallos |
| validado físicamente | soak en la unidad | **no**: no hay unidad conectada y no se declara |

## 1. Las dos familias de capturas, y por qué no se asume una sola causa

### 1.1 Watchdog v3.6.3 (reinicio por WDT, sin excepción)

`LOOP 227028 ms`, `TR0 000376D5`, `TR1/TR2 00012FBE`, `TR3 0`, `EMU 0000000F` (15 ticks = 1,5 ms),
`DBG 0`, `PAGE 31`, `VEC FFFFFFFF`, `AUD+0 TOGETHER`.

Lo que esto dice, con reglas ya escritas y probadas en `tests/hang_capture_test.c`: no tomó ningún vector
(`VEC FFFFFFFF`), el último latido del bucle es de hace ~3,8 min y **el contador de TIMER5 se congeló a
1,5 ms de ese latido**. Es decir: bucle, tick de 10 kHz y audio se detuvieron juntos, y `DBG 0` dice que el
unit de debug no vio un acceso inválido. La lectura "el reloj sobrevivió y el bucle se colgó" fue retirada
en v3.6.5 justamente porque 15 ticks no son un reloj vivo. Clase: CPU detenida o todos los relojes de
software congelados; no distingue "máscara puesta" de "chip detenido", y por eso v3.6.6+ lleva `/IRQ` y la
profundidad de la sección crítica en `.noinit`.

### 1.2 Excepción de CPU v3.6.0 (`PC 020591C0`, `RETS 0204139A`, `SP 01C799F8`, `VEC 1`)

Tomó un vector, o sea que **no es un cuelgue**: es una excepción. Resuelto contra el ELF de v3.6.9, como
indicio y nada más (no es el build que la produjo):

- `0x020591C0` cae dentro de `.GJTIL1427_0_0_ +10`, una etiqueta de **tabla de saltos**;
- `0x0204139A` cae en `ramp_at +86`.

Un `pc` dentro de una tabla de saltos es un salto calculado que tomó un dato como dirección. Es coherente
con la forma de la captura (`rets` válido en XIP, `pc` en una zona que no es el cuerpo de una función),
pero repetir la lección de v3.6.0: **la dirección de pc solo vale contra el ELF del mismo build**, y estas
dos capturas no traen su sha. No se reutiliza la lectura "estaba dentro de draw_graph": se midió que en
v3.6.9 esa dirección está en `graph_pop_sig` (docs/FASE2_WATCHDOG_113_2026-12-28.md).

Las dos familias no se unifican: una no tomó vector y la otra sí.

## 2. IRQ

Forma verificada hoy en el fuente y con tests verdes en host:

- **una sola definición** de `fm1_irq_depth`: `firmware/src/audio.c:57`, `volatile uint8_t`, en `.noinit`
  (sobrevive al reset para que el arranque lea si el run murió con la máscara puesta); en el header es
  `extern` (línea 105).
- **restauración por niveles**: `fm1_irq_restore` es el alias de `fm1_irq_on()` (un solo cuerpo: dos copias
  de 28 B que el ELF llevaba se dedujeron en v3.6.9). Libera exactamente un nivel, nunca reasigna el handle:
  un handle viejo no puede reabrir las IRQ dentro de una sección abierta.
- **saturación**: `fm1_irq_depth < 255u` en off/save, y el handler de fault la fija en 255.
- **secciones abiertas por retorno anticipado**: `tests/irq_pairs_test.py` revisa los 23 pares
  `fm1_irq_off/save` del árbol; verde hoy.
- **cross-TU**: `tests/irq_cross_tu_test.py` (un header `static` da una copia por objeto; la forma `extern`
  da una para la imagen); verde en CI.
- **modelo de la regla**: `tests/irq_restore_test.c` corre los tres casos (anidado, handle viejo, handle
  por encima del tope) bajo las dos reglas y falla si la vieja es la que está en el firmware.
  *Corrección de un dicho de v3.6.9*: el archivo que se citaba (`tests/irq_restore_test.py`) no existe; el
  que existe es el `.c` y está enganchado en `tests/run_tests.sh:840`. El comentario de `fm1_irq.h` que se
  reescribió apunta ahora a `tests/irq_priority_test.py`, que lo verifica en el fuente.

Corridos hoy en host, los siete verdes: `irq_guard_test`, `irq_pairs_test`, `irq_priority_test`,
`mc_busy_test`, `mc_wait_bound_test`, `audio_supervisor_test`, `ui_baseline_test`.

## 3. Multicore

- `fm1_mc_job_busy()` empieza por `fm1_mc_on`: con el segundo núcleo apagado no hay trabajo "en vuelo", que
  era el guardián doble que cerraba la ventana de flash para siempre (v3.5.102).
- Un trabajo abandonado (timeout de `fm1_mc_wait`, rechazo o fault) deja a core 1 retenido y a core 0
  haciendo el render él mismo; el buzón no vuelve a habilitar la ventana de flash.
- La espera tiene dos cotas (`FM1_MC_WAIT_TICKS` y `FM1_MC_WAIT_SPINS`): un TIMER4 detenido no cuelga la ISR
  de audio en el watchdog.
- Pruebas: `mc_busy_test` (el predicado), `mc_wait_bound_test` (las dos cotas), `mc_join_test.c` (un core y
  dos cores rinden las mismas muestras), `mc_selftest_test.c`, `mc_six_test.c`, `mc_box_test.c` (los tres
  estados del buzón y la palabra de control), más `audio_sup_mutation_test.py` (mutantes del supervisor).

Nada de esto demuestra que core 1 no se detenga en la unidad: demuestra que si se detiene, core 0 sigue y
el audio no queda bloqueado. La evidencia de que core 1 realmente corre en hardware es la captura.

## 4. Audio y DMA

El supervisor (`firmware/hal/fm1_audio_sup.h`) corre en TIMER5, un reloj distinto del que vigila, y cruza
dos cosas: el bit de enable de ALNK0 (`fm1_audio_running()`, el periférico) y el contador de mitades que
escribe la ISR de audio. Ventana de 0,5 s con el periférico encendido y 4 s con el periférico apagado; la
segunda es más larga que cualquier parada legítima (la página roja vive 3,5 s; UBOOT detiene el stream
30 ms) para no reiniciar la unidad en medio de su propia página de cuelgue.

Lo que esto **sí** mide: si la ISR dejó de contar con el periférico encendido, o si el periférico se apagó
y el conteo no se mueve. Lo que **no** mide, y es el pendiente honesto de esta fase: el progreso físico del
DMA (la dirección de su descriptor o su contador de bytes). Un contador software no es prueba de que el
DMA avance; hace falta leer el registro de progreso del periférico, que hoy no se lee. Queda nombrado como
la próxima medición, no como un resultado.

## 5. Watchdog

`fm1_wdt_feed()` se llama en el bucle principal (`main.c:622` y `:686`), en la espera acotada del editor
(`editor.c`, `while (... && fm1_ms - t0 < 100u && --n)`), en la copia de respaldo del editor (lazo acotado
por `ED_BK_N`), en la consola con DTR (`< 20 ms`, `n < 400000u`) y en la pantalla de fallo de OTA
(15 pasos de 100 ms). **Ninguna de esas llamadas está en una ISR**: la de audio y la de TIMER5 no alimentan.
`tests/blocking_waits_test.py` sostiene la regla de que ninguna espera de un segundo o más queda sin
alimentar. El reset sigue en 8 s.

Un stream pausado a propósito no dispara el supervisor porque su ventana "apagado" es de 4 s y las paradas
legítimas duran menos. Eso está probado en host por `audio_sup_test.c` y sus mutantes, no en la unidad.

## 6. Excepciones, memoria y el marco de `edit_param`

- El marco de `edit_param` está medido sobre el ELF de v3.6.9: prólogo `sp += -3556` (el informe decía
  3 608 B con los registros guardados). `edit_param` **no tiene arrays locales**; el marco viene de
  callees que el compilador inlina (las funciones estáticas con una sola llamada se inlinan aunque
  `-inline-threshold=1`).
- El intento anterior de resolverlo con `noinline` **no se repite**: agregó 46 B y dejó `ui` en +8 B sobre
  su tope. Una solución que no rompa el cap tiene que sacar el array grande a un buffer compartido (el
  patrón de `qg_scratch` en `.pool`, con vida útil demostrada), no duplicar el cuerpo. No se implementó en
  esta sesión.
- Stacks: `tests/c1_stack_test.c` y `c1_stack_paint_test.py` miden el pintado y la aritmética del stack de
  core 1; `stack_worst` es la herramienta de la cadena más profunda.

## 7. Pruebas que corren y qué cubren

Host hoy: los siete de §2. En CI del mismo árbol (v3.6.9): `tests/run_tests.sh` entero con ASan/UBSan,
las pruebas de concurrencia de `mc_*`, `audio_sup_test.c` con sus mutantes, `hang_capture_test.c` (11
comprobaciones sobre la captura real de v3.6.0), `blocking_waits_test.py`. Target: `target build` verde,
`parts 5` (las seis partes siguen en cuarentena y no entran en la imagen distribuible). Emulador: `emulator`
verde.

No se corrió: soak en la unidad (no hay unidad), ni una lectura nueva de `/IRQ` (no hay firmware v3.6.6+
en la unidad con captura posterior).

## 8. Pendientes que pasan a la fase siguiente

1. Una captura con v3.6.9 (o posterior) y su sha, para resolver el `pc` contra el ELF correcto y leer
   `/IRQ` y `fm1_irq_depth`.
2. Resultado de `tools/dup_code.py` en CI (en este host no termina).
3. Progreso físico del DMA: leer el registro del periférico, no solo el contador de mitades.
4. El marco de `edit_param`: buffer compartido fuera del stack, medido contra `ui`, sin `noinline`.
5. Soak real en la unidad antes de cualquier afirmación de estabilidad física.
