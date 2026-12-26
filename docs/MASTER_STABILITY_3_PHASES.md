# Las tres fases de estabilidad (2026-12-23 → 2026-12-25)

Este documento cierra las fases 1/3, 2/3 y 3/3 que empezaron con la captura física del 2026-12-24
(`CAUSE HANG (WDT)`, `LOOP 139924ms`, `AUD+3`, `PAGE 71`). Cada cifra dice de dónde salió. **No hay ninguna
prueba física de estabilidad en estas tres fases**: la unidad no se tocó, y nada de lo que sigue se declara como
"libre de cuelgues".

## 1. Qué cambió, por fase, con su commit

| fase | cambio | commit |
|---|---|---|
| 1/3 | el cuelgue toma su propio número de incidente (`count + 1`) y las marcas se estampan en todo registro cuyo `magic` sobrevivió | `58dcea7f` |
| 1/3 | `fl_wait_ready` compara en ticks (una sola multiplicación) y la espera del flash tiene tope; RAM code 3 988 → **3 712 B** | `65def0d7` |
| 1/3 | los accesores `fm1_dbg_*` pasan de `main.c` a `ui_dxb_crash.c`: mismos bytes, otro cajón | `c5a06504` |
| 1/3 | `storage + ota` declara 94 B y `graph (the pages)` 966 B en `target.yml`; `margin_gate` 0 fallos | `57603733` |
| 2/3 | `tests/mc_join_test.c` + `.py`: una core y dos cores rinden la misma mezcla, en procesos separados | `22fe94b2` |
| 2/3 | `tests/xip_off_test.py` deja de leer prosa como código (falso positivo de `fl_wren`, rojo desde antes de la fase) | `361db4c5` |
| 2/3 | §13 de `MASTER_CRASH_RECOVERY.md` cierra pendientes ya medidos y declara de dónde sale cada número | `b6291610` |
| 2/3 | `ship.py` acepta `QG_PUSH_URL`: el push dejaba de colgarse pidiendo contraseña | `2e06d4ba` |
| 2/3 | `run_tests.sh`: `FLASH WINDOW` volvía a correr el binario (tenía `\` `n` literal) | `bf75dd64` |
| 2/3 | baseline de píxeles del runner: 0 cambiados, 32 nuevos de 7 569, sellado en `bf75dd64` | `9f096024` |
| 3/3 | el par del incidente anterior, medido tres veces y **revertido** (abajo) | `be17e244` … `e9dcb0f8` |

## 2. Causas confirmadas y corregidas

1. **Dos cuelgues seguidos llevaban el mismo número.** El registro del WDT copiaba `count` del anterior, así que el
   test de arranque (`count != crash_seen`) decía "este ya se mostró" y la página mezclaba las dos palabras.
2. **Las marcas sólo llegaban al registro nuevo.** Una captura que no terminó dejaba `/XIP` y `/IRQ` en el byte y
   nadie las copiaba.
3. **La espera del flash dependía de un reloj solo.** Con TIMER4 congelado no volvía nunca; ahora hay un contador que
   no depende del reloj y un tope por ticks.
4. **La página inventaba el vector**: `VEC 000000FF` en un reinicio por vigilante. Ahora `NO VECTOR`.
5. **`AUD+3` se leía como "el audio sobrevivió"**: son tres mitades, dos milisegundos. Ahora dice `TOGETHER`.
6. **CI tenía dos rojos que no eran del firmware**: la línea rota de `FLASH WINDOW` y un baseline de píxeles viejo.

## 3. Causas descartadas

- **`fl_wren()` escribiendo `SFC_CON`**: no lo escribe. El gate leía el comentario que explica la ventana; en el
  firmware sólo `fl_enter` y `fl_exit` tocan ese registro.
- **Los tres "TR" de la captura como direcciones**: son contadores (`TR 00022294` = 139 924 = `loop_ms`).
- **Un tercer dueño del switch XIP**: mismo falso positivo que el anterior, medido con `llvm-nm` sobre el ELF.

## 4. Pruebas que corrieron, y de qué clase

**Host x86-64 (este equipo), verdes:** `crash_stability`, `crash_record` (16 comprobaciones),
`crash_report`, `flash_window` (16), `hal_wait`, `irq_guard`, `xip_off`, `blocking_waits`,
`flash_wait_bound`, `mc_selfcheck`, `mc_join`, `xip_gate`.

**CI (runner `ubuntu-24.04`, clase build AC791N):** `target build` verde en `19894576`, `130ee5f3` (parcial) y
`2e06d4ba`; `AUDIO STRESS` **11 025 bloques** (8,0 s), pico L 0,294 / R 0,285, DC −0,0000, salto máximo 0,161;
**CPU p50 0,7 µs, p99 182,8 µs, máx 372,2 µs de 725,0 µs** (0 % sobre); `controls` 25 045 comprobaciones, 0 fallos.

**Multicore (host, dos procesos):** una core `CB6DABB6` / pico 18 635 / máscara `0x00`; dos cores `CB6DABB6` /
18 635 / `0x09`; trabajo perdido `A906311B` / 18 902. Mismo sonido, muestra por muestra.

**Emulador:** `emulator` verde en `2e06d4ba` (WASM 1 470 258 B, manifiesto con el commit). No se corrieron pruebas
de audio emulado más allá del render que compara con el nativo.

**Física:** ninguna en estas tres fases. La única evidencia física es de la sesión anterior: la unidad enumera como
`USB\VID_1209&PID_0001` clase MEDIA, contesta `0x11` → `FM-1_965` y `0x12` → JEDEC `0x856014` (P25Q80H, 1 MiB), y
601 s de vigilancia MIDI sin reinicios.

## 5. Recursos, medidos en el ELF del runner

| ventana | usado / tope | libre |
|---|---|---|
| XIP | 580 540 / 584 306 | 3 766 B |
| `.noinit` | 15 636 / 15 696 | 60 B |
| RAMTEXT | 3 712 / 5 008 | 1 296 B |
| RAM (.data+.bss) | 88 660 / 98 304 | 9 644 B |
| POOL | 311 648 / 327 680 | 16 032 B |
| LOWBUF | 26 840 / 32 768 | 5 928 B |

`.noinit` son 15 696 B y **`proj_slot` ocupa 15 360**: los cuatro proyectos que sobreviven a un reinicio. Lo demás
suma 276 B. Ningún campo nuevo de diagnóstico entra ahí sin sacar un proyecto.

## 6. Optimizaciones de rendimiento

- `fl_wait_ready`: una multiplicación por espera en vez de una división por lectura, y 276 B menos de RAM.
- El registro (`fm1_dbg_*`) se movió de cajón para bajar `core + unattributed` sin cambiar un byte de código.
- Nada más se tocó: **no hay una optimización de DSP medida en estas tres fases**, y no se declara ninguna.

## 7. Cambios visuales

Ninguno. Cero píxeles movidos por el trabajo de las tres fases; el único movimiento del baseline fueron los 32 marcos
`*_crash_hang` que v3.5.57 ya dibujaba y la lista no tenía.

## 8. Bloqueos resueltos

- Ramas `probe/g1..g4` y `probe/s1..s4` borradas del remoto (204 × 8).
- `ship.py` se colgaba en el push por falta de ayudante de credenciales: `QG_PUSH_URL`.
- `xip_off_test.py` daba rojo con el árbol limpio: leía comentarios.

## 8bis. Fase 4/4: la escalera de una a seis pistas, medida (2026-12-25)

`tests/mix_sum_test.c` (en `run_tests.sh`) sube la carga pista por pista, dos notas cada una, sin buses, y mide la
muestra de salida:

| pistas | plegado | pico | peor salto | DC |
|---|---|---|---|---|
| 1 | `BB74B0A9` | 13 241 | 7 172 | −272 |
| 2 | `4C2C88F9` | 17 728 | 7 883 | −127 |
| 3 | `CF2D866D` | 18 892 | 6 504 | 20 |
| 4 | `5842B2DF` | 17 972 | 5 802 | 15 |
| 5 | `1EC4572F` | 18 020 | 5 340 | 147 |
| 6 | `D08F3C63` | 17 851 | 5 297 | 121 |

Seis pistas juntas llegan al **54,5 % de escala completa**: la suma no se está saturando para entrar. El DC queda
dentro de 0,02 de escala (el techo de `audio_stress`), ningún salto pasa el límite de click, y tras soltar todas las
notas el último bloque es **exactamente cero** (0 voces colgadas). Un cambio de preset con las notas puestas, tres
veces, no produce click ni `fx_bad`.

**Hallazgo, y su corrección: `P_MUTE` no silenciaba una voz que ya sonaba.** Callar cinco pistas con las notas puestas
deja el pico en **17 842** de los **17 851** de las seis: `seq.c:97` gatea el **disparo** del secuenciador y `mix_part`
nunca leía `P_MUTE`. Ahora el mezclador pliega `P_MUTE` en la ganancia de la parte (`lvl = 0`, `fx.c`) y llega ahí por
la **rampa que ya tenía** (`mp_lvl`, cuatro pasos por bloque), así que no hace click ni pide estado nuevo. Medido:
el pico con cinco calladas baja de 17 842 a **10 549**.

**Lo que sigue abierto dentro del mute**: no es igual que `LEVEL 0` muestra por muestra (hash `DD2C4143` / 10 549
contra `D8F16FE5` / 11 631). Una parte en LEVEL 0 también deja de alimentar sus envíos y la entrada del nivelador;
`P_MUTE` hoy silencia sólo la salida de la parte, y los envíos siguen recibiendo el nivel previo al mute. Es el
pendiente siguiente y está medido, no supuesto.

## 9. Pendientes reales, con el número que falta

1. ~~**El par `fm1_cr_prev` (diez bytes).**~~ **Cerrado en v3.5.63.** Se midió tres veces (60 410 con las escrituras
   en el sitio de la copia, 60 422 `noinline`, y la fila de la página sola en 116 998). El corte que entró es el que
   ya estaba nombrado: el par se escribe en la rama del WDT de `main.c` reusando el `compare` de
   `fm1_crash.magic` que esa línea ya hacía. **Medido en el ELF de v3.5.63:** `fm1_cr_prev.0` y `.1` existen en
   `.noinit` (01C7FD14 y 01C7FD18), `.noinit` pasa de 15 636 a **15 644 B** (52 libres), `core + unattributed` de
   60 370 a **60 400 / 60 400** y `graph (the pages)` de 116 950 a **116 998 / 117 000**. El par sobrevive al build
de destino; el margen del cajón de código quedó en cero, y eso está dicho, no escondido.
2. **Core bloqueado no está en el registro.** El barrido de núcleo 1 vive en `fm1_mc_bar` (`.noinit`, 8 B) y se lee a
   mano. Meterlo pide el bit 6 de `nested` (libre) y una fila.
3. **DMA / ALNK0** no se puede probar sin la unidad: una ISR que no corre no deja rastro en el host.
4. **La release**: v3.5.60 y v3.5.61 no pasaron `target build` (los números de la tabla §15 de
   `MASTER_CRASH_RECOVERY.md`); v3.5.62 es el árbol sin el par. Sólo se publica si `host tests` y `target build`
   están verdes.

## 10. Fase 1/6 (2026-12-25, noche): los tres rojos de CI, por su causa

El cierre de la fase 3/3 dejó `host tests` y `target build` en rojo. Los dos se leyeron del log del run
`51852025157` (host) y de la tabla del ELF `ac791n-6d27f571` (target), y **ninguno era el firmware** salvo el
último punto:

| rojo | lo que decía | la causa | corrección |
|---|---|---|---|
| `t5_ms_account` 19 / 5 | `OVER BUDGET (+280 %)` | el supervisor de audio (v3.5.73) vivía dentro del `while` de los milisegundos: sus 14 instrucciones por vuelta se contaban como el reloj | `t5_audio_sup()` `noinline`, una llamada por ms; la decisión en `hal/fm1_audio_sup.h`; líneas 6 y 0 |
| `mirror_fetch_test` | `unpacked a toolchain from an archive that failed the pin` | el caso negativo dejaba pkgman como última fuente, y en un runner con red real instalaba la toolchain: nada que probar | pin imposible (`JIELI_TOOLCHAIN_SHA256=0…0`): la única salida posible es "nada se descomprimió" |
| `voice + mod` 15 420 / 15 400 | `-20` | `dx_run` y `dx_run_sn` llevaban el mismo par de topes de velocidad que el bloque de llamada ya puede hacer una vez | el tope se toma en `eng_drum.c`, una vez por golpe; el número final lo mide el runner |

**La regla de la primera mitad, corregida.** El supervisor de v3.5.73 sólo contaba con `seen && ++still`: si el
contador de mitades seguía en 0 al habilitarse el flujo (la ISR murió antes de la primera mitad), `seen` era 0 y
**no disparaba nunca**. Ahora la referencia es una sola, el bit de ALNK0 (`fm1_audio_running()`): habilitado y sin
avanzar `FM1_AUDIO_SUP_TICKS` (500 = 0,5 s) ticks es un cuelgue, se haya renderizado antes o no. Un flujo detenido
a propósito baja el bit y la ventana se limpia.

**Pruebas de estado, no de forma.** `tests/audio_sup_test.c` (nuevo, host x86-64) compila el header tal como está y
recorre ocho transiciones con su propio reloj: detenido (10 000 ticks, 0 resets), habilitado sin renderizar (no
dispara en el primero), ventana exacta (reset en el tick 501 de un flujo vivo y congelado después), stop/start
(ventana nueva, sin arrastre), flujo lento (nunca dispara), wrap de 32 bits (movimiento), y la secuencia real
(vivo → congelado → un reset por tick pasado el umbral). 15 316 comprobaciones, 0 fallos. El chequeo estático
(`tests/audio_supervisor_test.py`) quedó mirando las dos piezas: la llamada de `main.c` con el bit del periférico y
el contador de la ISR, y la ventana del header, con cuatro muestras defectuosas rechazadas.

**Lo que esto NO prueba.** Que el TIMER5 de la unidad corra a 10 kHz, que el bit de ALNK0 baje en la página de
cuelgue, ni cuántas mitades se pierden de verdad: eso se lee en la unidad.

## 11. La unidad, otra vez (clase UNIT, 2026-12-25 noche)

| qué | resultado de hoy |
|---|---|
| nodos USB | `USB\VID_1209&PID_0001` (compuesto, OK) y `&MI_00` (MEDIA, `FM-1`, OK): un solo interfaz, sólo MIDI |
| puertos MIDI | `midiInOpen(0)` y `midiOutOpen(1)` devuelven **0 (NOERROR)**: hoy abren. En §17.1 de `MASTER_CRASH_RECOVERY.md` devolvían 7 (MMSYSERR_NOMEM) |
| `0x12` | **sin respuesta** hoy (`ProbeError: no 0x12 answer`), con los dos extremos abiertos y el `midiOut` en 0. En §9.2 del 2026-12-24 contestaba. No es que el firmware no tenga `0x12`: el canal no responde ahora, y no se deduce más que eso |
| `0x14` | **sin respuesta** (timeout, `tools/fm1_crash.py`): puede ser un firmware anterior a v3.5.73, `FELUCCA_OTA_CRASH=0`, o el mismo silencio de la fila anterior. No se guardó nada; ningún campo se inventó |
| `--list` de WinUSB | el interfaz **no está ligado a WinUSB** (sigue usbaudio), así que la lectura por WinUSB no está disponible |

El puerto que abre es el cambio de estado que faltaba desde §17.1: la herramienta ya puede hablar con la unidad;
lo que falta es que el firmware grabado conteste `0x14`. Eso es una grabación, y esta sesión no graba.

## 12. Fase 3/6 (2026-12-25): caso A, la ruta del render al flash, y la restauración transaccional

Clases: `[ELF]` artefacto `17630996740` (run `51256910445`, commit `7abe79b2` = v3.4.64, descargado hoy),
`[SRC v3.4.64]` el árbol del tag, `[HOST]` tests de este equipo, `[UNIT]` la unidad conectada sin canal de lectura.

**Causa confirmada del caso A (#113), en lo que el árbol puede mostrar.** El par (PC, RETS) de la captura es
coherente: `draw_graph+0x200` (`0x02058E04`) es `[sp+8] = r2`, la instrucción inmediatamente posterior al `call
graph_h` de `0x02058DFA`; `graph_h+0x6` (`0x0204108E`) es el `rets` que **queda** en el registro porque `graph_h`
vuelve con `pc = [sp++]` (no restaura `rets`). El bit 23 lo pone el registro del fallo (también en el caso B) y no lo
escribe ninguna ruta del árbol. Por lo tanto: no hubo salto salvaje ni frame corrupto — el núcleo no pudo **buscar**
una instrucción válida de `draw_graph`. `PAGE 68` es `PAGES[68]` = PROJECT en el árbol del tag (92 páginas).

**Defecto demostrado en v3.5.78 y corregido (v3.5.79).** El guard de v3.5.13 era por prefijo de nombre
(`draw_*`, `graph_*`), y `act_ready()` — llamada desde la firma de `ui_draw`, desde la columna OCT y desde
`oct_leds` — llegaba al flash: `proj_import <- project_used <- act_ready <- oct_leds <- ui_leds`. Es una lectura del
SPI NOR con XIP apagado dentro del render, y escribe el `proj_scratch` compartido; en TOOLS eran cuatro
importaciones por frame. Ahora `act_ready()` lee el bit cacheado (`graph_project_used()`) y el único lector sigue
siendo `graph_bank_refresh()` en el lazo. `tests/render_flash_test.py` mide la regla como **grafo de llamadas** desde
`ui_draw`/`ui_leds` (falla sobre v3.5.78 con esa cadena, pasa ahora), con autocomprobación de una llamada de
profundidad.

**Restauración transaccional, medida como estado.** `project_restore_runtime()` valida antes de aplicar; ahora
`tests/restore_bounds_test.c` lo fija: registros 0xFF, magia dañada, motor 250, motor `== NENGINES` y tamaño +4 se
rechazan y el estado vivo queda idéntico (FNV-1a de pistas, canción, kits y sus envíos, macros, motion, nombre), con
control positivo del mismo registro intacto. ASan+UBSan, 0 fallos.

**Corridas `[HOST]`:** `render_flash_test.py`, `restore_bounds_test.c` (ASan/UBSan), `ui_test` completo,
`UI_ONLY=load_draw`, `UI_ONLY=load_fuzz`, `project_test`: verdes.

**Causas descartadas / abiertas.** Descartado: frame de excepción corrupto y PC basura (el par es coherente).
Descartado como causa de este caso: índices de motor/preset fuera de tabla en la restauración (validados antes de
aplicar, y ahora con test de estado). Abierto: que el disparador físico de #113 fuera el `proj_import` en vuelo — es
consistente, no está demostrado en hardware. **No hubo prueba física nueva**: `MI_00` sigue en `usbaudio`, el bind a
WinUSB exige administrador y MIDI abre sin transportar bytes. #113 no se cierra con esto.

## 13. Fase 4/6 (2026-12-26): la regla de las esperas, y dos que la violaban

Clases: `[HOST]` tests de este equipo, `[CI]` workflows, `[UNIT]` unidad conectada sin canal de lectura.

**La regla, ahora medida.** `tests/wait_audit_test.py` recorre todo `firmware/`, encuentra los 14 bucles que esperan
hardware o estado y exige una segunda salida en cada uno (contador, fecha de otra fuente o macro con dueño). Las 9
retenciones infinitas a propósito están declaradas con su razón y el test falla si desaparecen; la exención no cubre
un bucle con `break`/`return`, así que una espera dentro de una función declarada sigue necesitando su tope.

**Defecto 1, corregido:** `ed_flash_stop()` (`src/editor.c`) tenía por único tope `fm1_ms - t0 < 100u`, el contador
de TIMER5, y alimentaba el watchdog en cada vuelta. Con el audio muerto y el reloj parado el bucle no terminaba y el
perro seguía comiendo: unidad congelada dentro de una escritura del editor, sin reset ni registro. Ahora lleva
`n = 400000u`; al agotarse contesta «no se detuvo» y todos los llamadores ya lo tratan como «no escribas».

**Defecto 2, corregido:** `fm1_mc_start()` esperaba 20 ms de TIMER4 y nada más (8 s de arranque sin pantalla si el
reloj muere). Ahora comparte el contador de `fm1_mc_wait` (`FM1_MC_WAIT_SPINS`).

**Lo que el supervisor cubre y lo que no.** TIMER5 muerto: lo cubre el lazo (stage 10 deja de alimentar → reset del
watchdog). TIMER5 vivo con DMA parado o ISR sin avanzar: el supervisor de v3.5.78 (ALNK0 + `halves`, 0,5 s) con
marca `FM1_CR_STALL`. Núcleo 1 retenido con la música andando: no hay supervisor, sólo `fm1_mc_lost` en el
diagnóstico. Pérdida de alimentación: el registro no se conserva y esta fase no afirma lo contrario.

**No hecho:** ninguna prueba física. `MI_00` sigue en `usbaudio`, el bind a WinUSB pide administrador y por MIDI no
cruza un byte; no se escribe la flash del propietario. Detalle en `docs/FASE4_ESPERAS_2026-12-26.md`.
