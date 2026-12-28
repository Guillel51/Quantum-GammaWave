# Fase 2/10 — P0: watchdog, excepciones de CPU, bloqueos y estabilidad permanente

Fecha: 2026-12-28. Base: `db832dd4` (punto de recuperación de la fase 1) y su documento
`docs/RECOVERY_POINT_STABILITY_2026-12-28.md`. **No se publicó ninguna versión**: el firmware no cambió en esta
fase y la prioridad era la causa, no el número.

## 1. Qué se auditó y cómo

Se leyeron las rutas que el firmware usa para quedarse quieto o para dejar de latir: `main.c` (arranque y bucle),
`hal/fm1_irq.h` y `hal/fm1_crash.h` (vector, registro, marcas), `hal/fm1_multicore.h` (mailbox y `mc_wait`),
`hal/fm1_flash.h` (ventana XIP), `hal/fm1_audio_sup.h` (supervisor de audio), `hal/fm1_sys.h` (watchdog y reset),
`storage.c` y `ota_hw.c` (erase/programa y esperas), `editor.c` / `editor_backup.c` / `console.c` /
`ui_input.c` (esperas que alimentan), `ui_dxb_crash.c` (página roja) y `loader/loader.c`.

Método: para cada alimentación del watchdog, encontrar el bucle que la contiene y decir **cuál es su salida que no
es el reloj**. Una salida que depende de `fm1_ms`/`fm1_micros()` no cuenta: TIMER5 se detuvo en capturas reales.

## 2. Las 15 alimentaciones del watchdog y su salida

| archivo | sitio | salida que no es el reloj |
|---|---|---|
| `console.c` | `con_putc`, espera del ring USB | `n >= 400000u` |
| `editor.c` | `ed_flash_stop`, esperar que el transporte pare | `--n` (400 000 pases) |
| `editor_backup.c` | lista de respaldos | `i < ED_BK_N` |
| `main.c:622` | bucle del splash | `n < span / 4u + 400u` |
| `main.c:686` | bucle principal | **no alimenta con `stage == 10`** (reloj congelado) |
| `ota_hw.c` | `ota_idle` | palanca de un pase, fuera de un bucle de espera |
| `ota_hw.c` | pantalla FAILED | `k < 15u` (100 ms por paso) |
| `storage.c` | `st_load` | palanca única antes de la lectura, que ya tiene tope por página |
| `storage.c` | `st_save_to` (antes del erase) | palanca única; el erase tiene su propio tope |
| `storage.c` | `st_save_to` (por página) | `st_prog` acotado por la HAL |
| `ui_dxb_crash.c` | retención entre página 1 y 2 | `k < 22u` |
| `ui_input.c` ×3 | calibración del panel | `SETUP_GIVE_UP` (`!--spins` junto al plazo de 30 s) |
| `loader/loader.c` | `ldr_poll` | palanca de sondeo, fuera de un bucle de espera |

**Resultado: no queda ninguna alimentación cuyo único escape sea el reloj.** Las seis que sí lo tenían (console,
`ed_flash_stop`, `fm1_mc_wait`, `fl_wait_ready`, la calibración y los tres esperas de `ui_input.c`) se cerraron en
fases anteriores, una por una, cada una con su conteo.

Lo que esta fase agrega es la **regla**, porque una lista de nombres no impide la próxima: `tests/wdt_feed_bound_test.py`
tiene las 15 filas registradas con su salida y falla si aparece una alimentación nueva sin registrar, o si una
registrada pierde su conteo. Probado en las dos direcciones:

- árbol actual: `15 feed site(s), 15 registered, 0 failure(s)`;
- control negativo (se le quita `n >= 400000u` a `console.c` en una copia): **falla** nombrando el archivo y el
  defecto. Sin ese control, el test sería decoración.

## 2b. Secciones con las interrupciones enmascaradas: 19, y ninguna espera

El mecanismo que la familia "TIMER5 y audio detenidos juntos" necesita para ser un cuelgue de software es una espera
dentro de `fm1_irq_off()`/`fm1_irq_save()`: con la máscara puesta el tick no corre, el audio no se mezcla y el bucle
no sale. Se midió en las fuentes: **19 secciones enmascaradas** en todo el firmware, y **ninguna contiene un bucle que
dependa del reloj ni un bucle sin cuenta de vueltas**. Los `for (i = 0; i < P_COUNT; i++)` que sí hay dentro son
publicaciones de un lote de parámetros o de un proyecto: terminan en un número de pasadas conocido.

Eso **no** exime a la familia: una sección enmascarada que sea lenta (una llamada de flash dentro, por ejemplo) sigue
siendo un candidato, y es lo que la marca `/IRQ` de la próxima captura va a decir. Lo que se descarta es el bucle sin
salida escrito dentro de una máscara: hoy no existe, y `tests/irq_masked_spin_test.py` lo impide (control negativo:
se inyecta `while (fm1_ms - t0 < 100u) {}` dentro de una sección de `song_main.c` y el test falla nombrando archivo y
línea).

## 3. Las familias, con lo que la evidencia sostiene y lo que no

### 3.1 Por qué las capturas dicen `stage = DRAW`

`felucca_dbg.stage` es una migaja que el bucle escribe al entrar en cada etapa: **3 SONG, 4 FLASH, 5 DRAW** (el
propio `ui_draw.c` lo documenta). Un reset por watchdog deja la última migaja en `.noinit`, y el arranque la copia
al registro. `stage = 5` significa entonces "el bucle estaba dentro de `ui_draw()` cuando se escribió la última
migaja", **no** "el dibujo colgó": con el bucle detenido en cualquier otro sitio no se reescribe la migaja, así que
5 también es lo que queda si el bucle murió *después* de un cuadro. La captura del 2026-12-26 20:24 tiene `stage`
con forma de dirección (`0x01C75476`), que es basura de un layout viejo: ese campo no se lee como etapa.

### 3.2 Los plazos de ~169–177 s y ~227 s no son períodos

`LOOP` en la captura es `felucca_dbg.loop_ms`, **el uptime del último latido del bucle**, no una duración de
bloqueo (documentado en `docs/FASE1_FORENSICS_IRQ_WATCHDOG.md`, donde además `TR1` y `LOOP` son el mismo word y
difieren en 1). El watchdog del FM-1 da 8 s: los 169–177 s y los 227 s dicen **cuándo latió por última vez el
bucle**, no que exista un ciclo de ese largo.

### 3.3 TIMER5 detenido junto con el audio

`emu` (ticks de TIMER5) y `halves` (bloques de audio) se detuvieron juntos en las capturas de v3.6.0/v3.6.3. Hay
tres explicaciones que producen exactamente eso y **ninguna está probada**: (a) una espera con interrupciones
enmascaradas, (b) la ventana de flash con XIP apagado, (c) un evento de reloj o de alimentación que detuvo el
chip entero. Las marcas `FM1_CR_IROFF`, `FM1_CR_INFLASH`, `/IRQ` y `fm1_irq_depth` existen justamente para
separarlas, y la próxima captura con firmware ≥ v3.6.6 es la que puede decidir. Escribir una causa antes es
convertir una correlación en una conclusión.

### 3.4 Core 1 cuando core 0 se bloquea

`fm1_c1_beat` (pasadas del mailbox de core 1) está en `.noinit` desde v3.6.5/12-27 y **se lee** en el registro
(`emu`/`dbg` y la página). En las capturas existentes vale 0 (`.bss`, limpiado antes de leerlo, en las viejas). No
hay todavía una captura de este firmware que responda si core 1 seguía latiendo.

### 3.5 Alimentar el watchdog durante una espera que no progresa

Es la clase que la fase preguntaba y la peor de todas: no deja registro. Estado hoy: **cero** sitios con solo el
reloj como salida (§2), el bucle principal **deja de alimentar** cuando el cuadro no avanzó (`stage == 10`, con el
comentario que lo explica), y el test nuevo impide la próxima. No se agregó ninguna alimentación artificial en
esta fase: no hay ninguna que esconda un bloqueo.

## 4. Mejora de la captura forense: qué entra y qué no

Se revisó el espacio real antes de tocar nada.

| cosa | medida |
|---|---|
| `.noinit` | 15 652 / 15 696 B → **44 B libres**, y `proj_slot` es dueño de 15 360 |
| registro `fm1_crash_t` | **96 B exactos**, con `_Static_assert` que lo ata al protocolo `0x14` |
| `core + unattributed` (XIP) | 47 334 / 47 360 → **26 B libres** |
| `graph` | 120 058 / 120 064 → **6 B libres** |

Conclusión: **ningún campo nuevo entra** sin sacar otro, y sacar otro es otra fase (el candidato sigue siendo
`param_desc_t`, ~1 408 B). Los campos que la fase pide (último subpaso de DRAW, última operación crítica, estado de
DMA y mitades, watchdog) no caben en 44 B con el código que los escribiría.

Lo que **sí** se hizo, con coste cero de firmware y valor forense real: `tools/fm1_crash.py` ahora lee también la
**versión del build por `0x15`**, en el mismo enlace y justo después de `0x14`, y la guarda en el JSON como
`version` (o `version_error` cuando no contesta). Ese era el hueco que dejaba abierta la fase 1: sin la versión,
cada `pc`/`rets`/`etm[]` de una captura es una dirección sin build, y resolverla contra el ELF del árbol es una
afirmación sobre una unidad que nadie leyó. Las capturas viejas **no se reescribieron**.

Pendiente de captura mejorada (nombrado, no hecho): un campo de build dentro del registro, y el último subpaso de
DRAW. Ambos necesitan bytes que hoy no existen.

## 5. Correcciones demostradas en esta fase

**Ninguna corrección de firmware.** Se buscó el defecto y no apareció uno nuevo demostrable: las quince esperas
tienen salida propia, el bucle principal ya no alimenta un reloj congelado, la ventana de flash ejecuta solo
código de RAM, y `mc_wait`/`fl_wait_ready`/`st_erase`/`st_prog` tienen sus topes. Inventar un cambio "por si acaso"
habría gastado bytes de un presupuesto que no los tiene.

Lo que sí queda corregido es el **proceso**: una regla ejecutable que impide reaparecer a la clase que ya apareció
seis veces, con su control negativo.

## 6. Validación

| prueba | clase | resultado |
|---|---|---|
| `tests/wdt_feed_bound_test.py` (nueva) | HOST, sobre las fuentes | **verde**: 15 / 15 |
| el mismo test con `console.c` mutado | HOST | **rojo** (nombra el sitio y el defecto) |
| `tests/blocking_waits_test.py` | HOST | verde antes y después (no se tocó ninguna espera) |
| `tests/irq_masked_spin_test.py` (nueva) | HOST, sobre las fuentes | **verde**: 19 secciones, 0 bucles sin salida |
| el mismo test con un `while` de reloj inyectado | HOST | **rojo** (nombra `song_main.c:176`) |
| `tools/coherence_check.py` | HOST | `ok — v3.6.9` |
| `fm1_crash.py --hex` / `--help` | HOST | parsea y arranca; **no se ejecutó contra una unidad** |

No se corrieron en esta fase: soak, captura real, ni ninguna prueba en el FM-1. No hay unidad conectada.

## 7. Estabilidad física: el procedimiento, listo para cuando haya autorización

Requisitos antes de escribir nada en la unidad: autorización expresa del propietario, backup completo verificado y
el `sha256` del paquete que se va a instalar. Nada de esto ocurrió en esta fase y **no se flasheó**.

Cuando exista:

1. Instalar v3.6.9 (o la siguiente release) con el instalador y verificar el hash en la unidad.
2. `python3 tools/fm1_crash.py --save tests/data/fm1_crash_<fecha>_t0.json` **antes** de empezar: el registro
   previo queda como línea base, y desde esta fase el JSON lleva la versión del build.
3. Correr la matriz de la fase 1 (reposo, uso normal, audio, cinco partes, voces, FX, MIDI, secuenciador,
   grabación, save/load, cambio de engine, UI, power cycles) con `perf on 250` grabado a un archivo.
4. Al terminar: `fm1_crash.py` otra vez, con nombre nuevo.
5. Si hay un reset no provocado: **no tocar nada**, leer `0x14` a un archivo nuevo y seguir el procedimiento de
   `docs/RECOVERY_POINT_STABILITY_2026-12-28.md` §10.

Lo que esa corrida puede probar: que en N horas no hubo reinicio, y qué dicen `/IRQ`, `fm1_irq_depth`,
`fm1_c1_beat` y `loop_ms` en cada lectura. Lo que no puede probar: la ausencia de un fallo raro. Eso necesita más
horas, no una sesión.

## 8. Recursos: antes y después (sin cambios, es el punto)

| ventana | esta fase |
|---|---|
| XIP imagen | 580 964 / 584 306 (3 342 libres) |
| `ram_text` | 3 848 / 5 008 |
| RAM | 88 648 / 98 304 |
| POOL | 311 648 / 327 680 |
| LOWBUF | 26 840 / 32 768 |
| NOINIT | 15 652 / 15 696 (**44**) |

El firmware del árbol es byte a byte el de v3.6.9: `git diff aba0f9cc HEAD -- firmware/` no devuelve una línea.
Esta fase agregó un test, una mejora de herramienta y este documento.

## 9. Pendientes que pasan a la fase siguiente

1. **Captura con el firmware actual**: `/IRQ`, `fm1_irq_depth`, `fm1_c1_beat` y la versión por `0x15`. Es el único
   camino para cerrar #113.
2. **Campo de build en el registro**: necesita bytes; va con `param_desc_t` (~1 408 B) o con un recorte medido.
3. **Último subpaso de DRAW**: hoy `stage = 5` no dice dónde dentro del dibujo. Necesita un byte en `.noinit`.
4. **Prueba física prolongada** con el procedimiento de §7, cuando haya autorización y backup.
