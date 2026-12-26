# Crash recovery: la captura del 2026-12-24, leída entera
<!-- (FASE 1/6 2026-12-26) ESTADO AL CERRAR 0x14: el flag estaba en 1 pero la COPIA del registro no se compilaba
(felucca.c leia `#if FELUCCA_OTA_CRASH` antes de que ota.c definiera el macro), asi que toda unidad respondia
0x14 con status 1 y 8 bytes. Arreglado: el default vive al principio de felucca.c, la copia esta en
hal/fm1_crash.h y la prueban tests/crash_copy_test.c (35 comprobaciones) y tests/ota_crash_config_test.py
(6 muestras defectuosas rechazadas). Ver docs/FASE1_6_OTA_CRASH_2026-12-26.md. Sin lectura fisica: la unidad
no enumera en esta PC. -->
<!-- (2026-12-26, fase 6/6) ESTADO AL CIERRE DE LA CAMPAÑA: sin cambio de fondo. La unidad no se presenta al
bus USB (`tools/fm1_winusb.py --list` no encuentra 1209:0001 desde el inicio de la campaña) y sus dos extremos MIDI
siguen devolviendo 7 bits por byte, así que no hubo lectura del registro 0x14 ni soak físico. Lo medido y lo que
falta, por clase de evidencia, está en docs/MASTER_STABILITY_6_FASES_2026-12-26.md. -->

Fase CRASH 1/2. Clase de evidencia de cada afirmación, como manda §4 de `AGENTS.md`:
**[UNIT]** = leído de la unidad física (la foto de pantalla que pasó el propietario), **[SRC v3.5.52]** = leído de la
fuente en la etiqueta `v3.5.52`, **[HOST]** = comprobado en este host x86, **[CI]** = el build de AC791N en GitHub
Actions. Nada de lo de abajo se apoya en "por analogía" con otra versión.

---

## 1. La captura

```
CRASH v3.5.52          CAUSE HANG (WDT)      VEC 000000FF IRQ     CORE 0 PAGE 71
LOOP 139924ms AUD+3    PC 00000000 N/A       RETS 00000000        SP 00000000
ID 0000650B WATCHDOG   STK 0 ENG 0 AUD 0     GR 0 H 0 L 0         EMU 0 DBG 0 C1 00 PK 00
TR 00022294  TR 00029B91  TR 00029B94  TR 00000000
```

## 2. El firmware exacto

| qué | valor |
|---|---|
| versión que la unidad anuncia | `v3.5.52` [UNIT] |
| etiqueta en el origen | `v3.5.52` → commit `7a110faf` (la release de `7d75e0b8`) |
| ELF de ese build | **no se conservó**: el artefacto ya no existe en Actions |
| qué se usó en su lugar | la **fuente de la etiqueta**, que es el contrato de cada campo de la página, y un build nuevo del tag cuando hace falta un ELF |

Las tres "direcciones" de la página **no se simbolizan contra ningún ELF**, y no por falta de ganas: **no son
direcciones**. Lo demuestra el código de la misma versión (§4).

## 3. Cada campo, con su línea de `v3.5.52`

| campo | de dónde sale | qué dice esta captura |
|---|---|---|
| `CAUSE HANG (WDT)` | `cr_kind()`, `crash_info.h`: `vec == 0xFFFFFFFF` es un cuelgue | la unidad **no tomó ninguna excepción**; el vigilante la reinició |
| `VEC 000000FF IRQ` | `ui_dxb_crash.c`: `af(b,"VEC ", c->vec & 0xFFu, CR_HEX)` + `cr_vec_name(c->vec)` | `vec = 0xFFFFFFFF` recortado a 8 bits da `FF`, y `cr_vec_name` de un cuelgue dice `IRQ`. **La palabra `IRQ` aquí es un defecto de la página, no un vector** (§6) |
| `CORE 0 <paso>` | `cr_core()`, `cr_stage_name(c->stage)` | core 0; el paso no aparece en la foto (o el propietario no lo copió): el registro de un cuelgue guarda `stage`, y `cr_stage_name` habría dicho `INPUT/SAVE/SONG/DRAW/FLASH/WAIT/STALL` |
| `PAGE 71` | `cr_page_ok()`, índice en `PAGES[]` | en `v3.5.52` `PAGES[71] = "ARP"` **[SRC v3.5.52]**: el bucle se paró con la **página ARP** abierta |
| `LOOP 139924ms` | `h.etm[0] = felucca_dbg.loop_ms` | `fm1_ms` de la **última vuelta** del bucle principal: seguía vivo a los **139,9 s** de encendido |
| `AUD+3` | `cr_hang_audio_after(etm[1], etm[2])` = `halves_reset - halves_loop` | el audio avanzó **3 mitades** (≈ 2 ms a 44,1 kHz con bloques de 32 muestras) después de esa última vuelta, y **nada más** |
| `IN ISR` (ausente) | `etm[3] = prev_in_audio` | **no** estaba dentro de la ISR de audio |
| `PC 00000000 N/A`, `RETS 0`, `SP 0` | `cr_pc_norm`, `cr_pc_region` | **correcto**: un reinicio por vigilante no toma vector, así que no hay marco que guardar. El registro del cuelgue lo construye el arranque siguiente (`main.c`, `cr_stopped(p3_rst)`), no un manejador de excepción |
| `ID 0000650B` | `cr_incident()` = `(count<<24) ^ ((pc>>2)*2654435761) ^ (uptime & 0xFFFF)` | con `pc = 0` y `count = 0` (byte alto `00`) queda `uptime & 0xFFFF = 0x650B = 25 867`: las **vueltas dibujadas** en esa corrida |
| `STK 0 ENG 0 AUD 0` | `stk_used`, `cr_ic_eng`, `cr_ic_lost` del word `icfg` | el registro de un cuelgue no tiene pila que medir (`stk_used = tm_top_stack_used()`), y no hay motor ni mitades perdidas que declarar |
| `GR 0 H 0 L 0` | `gx` (lo escribe `draw_graph` al ramificar) | sin dato de dibujo en esta captura: la página ARP no pasa por el `graph` |
| `EMU 0 DBG 0 C1 00 PK 00` | registros de emulación, depuración, core 1 y pico de audio | sin excepción de emulación, sin core 1 caído, sin pico de carga |
| `TR 00022294 / 00029B91 / 00029B94 / 00000000` | `etm[0..3]`, `ui_dxb_crash.c` línea 187: `af(b,"TR ", c->etm[i], CR_HEX)` | **no son trazas de código**: en un cuelgue `etm[0..3]` son los dos heartbeats (§3 de `main.c`) |

### Las tres "direcciones", resueltas

| lo que parece | lo que es | comprobación |
|---|---|---|
| `0x00022294` | **139 924** = el mismo `LOOP` que la línea de arriba, en hexadecimal | `0x22294 = 139924` |
| `0x00029B91` | **171 921** mitades de audio en la última vuelta | `0x29B91 = 171921` |
| `0x00029B94` | **171 924** mitades en el reinicio | `0x29B94 = 171924`; la resta da los `AUD+3` de la página |
| `0x00000000` | `prev_in_audio = 0` | el cuelgue **no** ocurrió dentro de la ISR de audio |

Que la página repita el mismo número dos veces (en decimal como `LOOP` y en hexadecimal como `TR`) es cosmético y
queda anotado, no "arreglado" a ciegas: la fila `TR` existe para el caso de una excepción, donde los cuatro words son
PC, y en un cuelgue se conserva tal como está porque **es el mismo registro**, sin accessors que cuesten bytes.

## 4. Qué dice la captura del bloqueo (y qué no)

Lo que **sí** dice:

1. El bucle principal estaba vivo a los 139,9 s de encendido, en la página ARP.
2. **El audio también se detuvo**: 3 mitades ≈ 2 ms. Un audio que sobrevive al bucle habría dado miles de mitades
   (1 378 por segundo). Aquí no sobrevivió: los dos se pararon **a la vez**.
3. No fue una excepción: no hay vector, ni PC, ni pila.

Un bloqueo simultáneo del bucle y de la ISR de audio descarta "una tarea lenta" y "un bucle infinito de C en el
dibujo" (ese dejaría la ISR de audio viva, dibujando y contando mitades). Deja tres familias:

- **(A) XIP apagado y no devuelto.** Entre `fl_enter` y `fl_exit` el CPU no puede buscar una instrucción de la
  imagen: el bucle no sigue y la ISR tampoco. Encaja con el `AUD+3` exacto.
- **(B) máscara de interrupciones sin restaurar**, con un bucle de espera dentro.
- **(C) un fallo de reloj o de alimentación** que pare todo el chip (el vigilante dispara después).

La captura **no puede** distinguir A de B: las dos dejan la misma foto. Lo que faltaba para distinguirlas era
justamente lo que se agrega abajo.

## 5. El vigilante, revisado

| pregunta | respuesta, con la línea |
|---|---|
| dónde se arma | `fm1_cstart` arma el modo reset a 8 s (`fm1_wdt_arm(0x0D)`, `hal/fm1_sys.h`) antes de todo; `loader.c` hace lo mismo |
| quién lo alimenta | **core 0, en el bucle principal** (`fm1_wdt_feed()` en `main.c`), y también dentro de las esperas largas (`storage.c`, `editor*.c`, `ui_input.c`, `ota_hw.c`) |
| qué lo impide | que el bucle no vuelva a su tope: XIP apagado, máscara de IRQ sin restaurar, o un bucle de espera dentro de la ventana de flash |
| ¿el timeout es correcto? | 8 s. **No se toca**: el problema no es el plazo, es que nada podía terminar antes |
| ¿hay caminos que lo desactivan? | `fm1_wdt_stop()` se eliminó a propósito (FASE 1/8): nada lo apaga |
| ¿puede disparar por una ISR bloqueada? | sí, y es la familia (B); `tests/irq_guard_test.py` y `tests/xip_off_test.py` vigilan esa máscara |

Lo que encontré en el camino y **corregí** está en §7: una espera del driver de flash que sólo estaba limitada por
TIMER4.

## 6. El defecto de la página, corregido en v3.5.55

`VEC 000000FF IRQ`: la página recorta el vector a 8 bits (`c->vec & 0xFFu`) y `cr_vec_name()` devolvía `IRQ` para un
cuelgue, cuyo registro guarda `0xFFFFFFFF`. Un reinicio por vigilante se presentaba como una IRQ, que es exactamente
lo que el propietario pidió no hacer.

Corregido: `cr_vec_name(0xFFFFFFFFu)` devuelve **`NO VECTOR`**, y lo usan la pantalla y la consola. En el mismo
cambio, `AUD+3` deja de leerse como "el audio sobrevivió al bucle": `cr_hang_audio_kept()` compara la diferencia con
64 mitades (~46 ms a 1 378 mitades por segundo) y la página agrega **`TOGETHER`** cuando el audio se paró con el
bucle. Cinco casos del umbral y el recorte de 32 bits están en `tests/crash_report_test.c`; `crash_stability_test.py`
falla si alguien vuelve a llamar `IRQ` a un vigilante.

## 7. Cambios de esta fase

### 7.1 `fl_wait_ready`: una espera medida por reloj no es una espera acotada

`firmware/hal/fm1_flash.h`. La espera de "el NOR terminó" sólo terminaba cuando **TIMER4** pasaba de `max_us`. Un
byte a 24 MHz tarda ~5 µs, así que el número de vueltas *es* el tiempo dividido por cinco, y el temporizador es
**otra** cosa que puede fallar. Con `T4_CNT` congelado (reloj apagado, timer reprogramado, una tormenta de IRQ que
impide llegar a la lectura) `dt` se quedaba en 0 para siempre **dentro de la ventana de flash, con XIP apagado**: el
bucle principal no puede buscar su instrucción siguiente y la ISR de audio tampoco, que es la foto de §4, familia (A).

Ahora la espera tiene **las dos**: el tiempo que se le informa al llamador y un **contador** (`max_us / 2 + 64`
vueltas, una por lectura de estado: el doble de los bytes que el reloj podría informar jamás). Con un reloj sano
termina siempre por su propio plazo; con el reloj congelado termina por el contador y la operación devuelve `-4` en
vez de colgar la unidad. No se cambió ningún plazo, ni el vigilante, ni un presupuesto.

Coste: unos pocos bytes en `.ram_text` (la función es `RAMINL`), **cero en XIP**. Medido con el build de `main` en
CI: XIP 580 080 / 584 306 (4 226 libres, piso 2 304) y RAMTEXT 3 964 / 4 988 (1 024 libres) antes del cambio.

### 7.2 La prueba que impide que vuelva

`tests/flash_wait_bound_test.py` (nuevo, en `tests/run_tests.sh`): todo `while` / `for (;;)` de `fm1_flash.h` debe
llevar un contador, no sólo un reloj; `fl_wait_ready`, `fl_cache_idle_to`, `fl_sfc_idle_to` y `fl_spi_wait` se miran
por nombre. Se autocomprueba con dos muestras defectuosas (una espera que sólo mira el reloj y un bucle de cuerpo
vacío) que el mismo comprobador debe rechazar. **[HOST]** verde. Encontró un falso positivo real en su primera
corrida (`while (n)` de `fl_write`, que descuenta bytes por vuelta) y se corrigió el comprobador, no el código.


## 7bis. Fase CRASH 3/3 — las marcas y el caso reproducible (v3.5.56)

**Auditoría de la ventana.** `SFC_CON = 0` existe una sola vez en el firmware (`firmware/hal/fm1_flash.h`, dentro de
`fl_enter`), así que XIP sólo se apaga por ese camino y sólo se vuelve a encender en `fl_exit`. Las esperas de dentro
ya están todas contadas (`fl_cache_idle_to`, `fl_sfc_idle_to`, `fl_spi_wait`, `fl_wait_ready`, `fl_delay`,
`while (n)` de `fl_write`), y `tests/flash_wait_bound_test.py` falla si alguna pierde su contador.

**Caso reproducible en host:** `tests/flash_window_test.c` compila el `fm1_flash.h` real en x86 (`REG32` apunta a una
estructura en RAM, `FL_INV` no hace nada, porque `flushinv` no existe fuera de pi32v2). El chip falso nunca levanta
`SPI0_CON` bit 15 y TIMER4 no se mueve: con eso, la espera vieja no volvía nunca. Comprueba, 16 veces:

| comprobación | resultado [HOST] |
|---|---|
| una lectura con el chip mudo **vuelve**, con XIP restaurado, la máscara restaurada y las marcas abajo | ok |
| un borrado con reloj congelado **vuelve** (el plazo de 500 ms no corre, el contador sí) | ok |
| un reset en medio de la llamada (`longjmp`) deja **XIP apagado** y las dos marcas arriba | ok |
| ninguna sincronización de caché corre con XIP apagado y la marca abajo | ok |

**Las marcas, medidas donde importan.** `FM1_CR_INFLASH` y `FM1_CR_IROFF` viven en `.noinit` con el registro. Las sube
cada entrada al flash (`fl_erase4k`, `fl_write`, y el nuevo `fl_read`) y las baja al volver; el arranque las copia a
`nested` antes de borrar el byte y la página las imprime en la fila del reset (`/XIP`, `/IRQ`). Cuestan dos stores por
llamada, en XIP, no en la ventana de RAM.

**Lo que sigue sin probarse.** Que esto sea lo que pasó en la unidad: lo dice la próxima captura que traiga `/XIP`.

## 8. XIP: por qué esta fase no publica la rama

Medido hoy en CI, con el mismo `target.yml`:

| árbol | resultado |
|---|---|
| `main` (`caf034f0`) | **verde**: `AC791N build + memory budgets + manifest` success; XIP 580 080 / 584 306, **4 226 B libres** |
| `measure/fase1-div` (`65d64e9d`) | **rojo**: `region 'XIP' overflowed by 1926 bytes` |

La diferencia no es la fusión ni el subsistema de almacenamiento: es el **trabajo propio de la rama**, 23 archivos y
509 líneas de firmware (`crash_flash.c`, `ui_dxb_crash.c`, `gfx.c`, `gen_tables.c`, `ui_draw.c`, `drumx_voice.c`,
`lz4_tab.c`, `core.h`…) que `main` no tiene. Con 4 226 B de margen no entran 6 152 B de código nuevo.

Consecuencia para esta fase: **la corrección de §7.1 se hace sobre `main`**, que sí enlaza y puede publicarse; las
509 líneas de la rama quedan donde están hasta que se recorten o se publiquen en partes (fase siguiente).

## 8bis. La fila VEC, corregida del todo (v3.5.57, 2026-12-24)

La v3.5.55 nombró el cuelgue (`NO VECTOR`), pero **el número seguía siendo inventado**: la fila hacía
`af(b, "VEC ", c->vec & 0xFFu, CR_HEX)`, así que el registro de un reinicio por vigilante (0xFFFFFFFF, ningún vector)
se dibujaba `VEC 000000FF` al lado de un nombre que decía que no hubo vector. Ahora la fila imprime la palabra del
registro tal como está guardada: `VEC FFFFFFFF NO VECTOR`. Todo vector real está por debajo de 128, así que las
fuentes que sí existen no cambian de número. Coste de firmware: **0 B** (el build de `a4eedd88` mide los mismos
módulos que el de `ebacab55`: core 60 522, graph 116 886, ui 132 790).

Evidencia: cuadro nuevo `crash_hang` del barrido (`tests/ui_render.c`), dibujado **en host** desde el mismo
`crash_page()`, con el registro que escribe la unidad (vec 0xFFFFFFFF, reset WATCHDOG, 139 924 ms de bucle, dos
latidos de audio): la imagen lee `CAUSE HANG (WDT)` / `VEC FFFFFFFF NO VECTOR` / `ID ...... WATCHDOG`. Es una
medición de host, no de la unidad; `tests/crash_stability_test.py` además falla si la fila vuelve a cortar el vector
a ocho bits.

**Y el release quedó bloqueado, por una causa anterior a este cambio.** El `AC791N build + memory budget` de
a4eedd88 falla con `core + unattributed 60522 / 60400 B (-122)`, y el de ebacab55 falla con **los mismos números**:
la compuerta ya estaba roja desde v3.5.55/56. Ese cajón es el de las funciones que `tools/budget.py` no puede
atribuir a un archivo, y la v3.5.56 metió ahí el envoltorio `fl_read` (+76 B) con las dos marcas. No se tocó el tope
ni el suelo: la fase siguiente tiene que liberar 122 B reales de ese cajón.

## 9. La unidad física, interrogada (2026-12-24)

La FM-1 estuvo conectada a este Windows toda la sesión. Todo lo de abajo es **evidencia de la unidad**; se distingue de
lo medido en host y de lo que sigue sin poder verse.

### 9.1 Interfaces que Windows ve

| Nodo | Clase | Estado | Qué es |
|---|---|---|---|
| `USB\VID_1209&PID_0001&MI_00` | MEDIA, `FM-1` | OK | la unidad corriendo, un solo interfaz: **USB-MIDI** |
| `USB\VID_1209&PID_0002&MI_00` (`FM-1 Update`, `Felucca Update`) | MEDIA | ausente | nodos que quedaron del modo actualización; el `PID_0002` no está presente ahora |

`Get-PnpDevice -Class Ports` y `Get-CimInstance Win32_SerialPort` devuelven **vacío**: no hay puerto COM. La consola
CDC del firmware (`cdc_task` en `console.c`, de donde salen `crash`, `mem`, `perf`) **no está enumerada** en esta
unidad — con `FELUCCA_CDC_DEFAULT=1` el descriptor debería traerla, así que o el build que corre se grabó con el CDC
apagado (`usb_cdc_on`), o se apagó desde el menú de la unidad. Consecuencia directa: el registro de `.noinit` **no se
puede volcar por consola**, y sigue haciendo falta la pantalla (`CAUSE HANG`) como única salida del registro.

### 9.2 El canal MIDI sí responde

`midiInGetDevCapsW` / `midiOutGetDevCapsW` listan **`Felucca`** (entrada 0, salida 1). `mido` y `python-rtmidi` no
están en este host y `pip install python-rtmidi` **falla al compilar**, así que el enlace se hizo con winmm por
`ctypes`: es `tools/fm1_midi.py` (nuevo), que da a `tools/fm1_probe.py` las cuatro llamadas que pide (`send`, `read`,
`drain`). Los tres intercambios, tal como salieron:

| Comando | Cuerpo enviado | Respuesta de la unidad |
|---|---|---|
| `0x11` | 7 B, sin cuerpo | `FM-1_965` (27 B, `FELUCCA_ID`: el marcador del paquete, **no** la versión de release) |
| `0x12` | ver+nonce+crc (14 B) | 0,02 s, `proto 1`, `status 0`, **JEDEC `0x856014` = P25Q80H**, 1 MiB, página 256, sector 4 096, bloque 65 536, token de sesión nuevo |
| `0x13` | ver+addr 0+len 16+sesión+crc (20 B) | **nada**: tres intentos, 8 s de escucha, ni un frame |

La `0x12` se repitió con tokens distintos y las dos coincidieron en parte y geometría, y el token cambió: es la
identificación que `fm1_probe.probe` exige. Es decir, **el NOR de la unidad es un P25Q80H de 1 MiB**, medido por su
propio driver SPI, no leído de una tabla.

La `0x13` es la que reparte la misma `ota_service` (`ota_dec[2] == 0x13 && d == 20`), y no contestó con el mismo
token que la `0x12` acababa de aceptar. Eso deja dos lecturas, y no se elige una sin más datos: el build que corre la
unidad es **anterior** a la ruta de lectura, o la trae deshabilitada. Lo que se sigue de ahí, sin adornos:

- Se puede hablar con la unidad (**esto descarta** "no hay forma de comunicarse"), y su chip es conocido.
- **No se puede** leer flash por este canal, ni deducir la versión física, ni volcar el registro de `.noinit` (que vive
  en RAM, no en flash: ni con `0x13` funcionando saldría de ahí).
- No se envió ni un comando de escritura, borrado o sesión de actualización: la unidad no se tocó.

### 9.3 Lo que esto cambia en el plan

La captura física del registro sigue necesitando una de dos cosas, y las dos son trabajo de firmware:

1. **Que la consola CDC se enumere** (comprobar `usb_cdc_on` en la unidad; si el grabado la apaga, un build con
   `FELUCCA_CDC_DEFAULT=1` y la lectura `crash` por COM).
2. **Un comando MIDI de diagnóstico** que devuelva el registro de `.noinit` (un `0x14`, misma trama y mismo CRC que
   `0x12`): no depende de drivers ni de puertos, y funciona en cualquier host, incluido éste.

## 10. La compuerta, medida en el ELF del runner (2026-12-24, fase 2/2)

Cuatro workflows — `host tests`, `emulator`, `target build` y `release package` — paraban en **la misma línea** y no en
lo que cada uno mide: `FAIL RAM code headroom 1020 B < 1024 B` (RAM code 3 988 B de 5 008). La causa era el store de
la marca del §8bis dentro de `fl_enter`, que es código de RAM: `.ram_text` pasó de 3 836 a 3 840 B y dejó el hueco 4 B
por debajo de su piso. Nada de los cajones de módulos se llegó a medir en esa corrida.

Correcciones de esta fase, todas medidas en el **ELF AC791N del run 51672008123**, artefacto `ac791n-19894576` (no es
una lectura de la unidad: es el enlace del compilador):

| Qué | Antes | Después |
|---|---|---|
| `core + unattributed` | 60 410 B (10 sobre el tope) | **60 378 B** de 60 400: los cinco accesores `fm1_dbg_*` se mudaron a `ui_dxb_crash.c` (stage 10, page 10, gx 12; home y gx_set se pliegan) |
| `graph (the pages)` | 116 918 | 116 950 de 117 000 (el trasvase de los 32 B, declarado 930 → 966) |
| RAM code (`.ram_text`+`.c1_text`) | 3 988 B, hueco 1 020 | **3 712 B, hueco 1 296**: `fl_wait_ready` mide en ticks (`max_us * 24` una vez) y `fl_wel()` dice una vez lo que borrado y programación repetían |
| `storage + ota` | 19 592 de 19 600, sin declarar | igual, declarado (16 → 94) en `target.yml`; el tope no se movió |
| XIP | 580 540 / 584 306 | 3 766 B libres |

`tools/margin_gate.py` con los dos JSON de ese run y las declaraciones nuevas: **0 fallos, 1 ventana justa**. Los pasos
`every memory window is above its floor` y `per-module XIP caps and the memory reserves` ya estaban en verde en ese
run; el único rojo era la declaración de `storage + ota`, corregida después.

Un defecto de host que esa primera línea roja tapaba: `tests/ui_test.c` seguía definiendo `fm1_crash_flag_text`, que
vive en `ui_dxb_crash.c` desde la fase anterior, y la redefinición paraba `motion_test.c` y todo lo que va detrás en la
suite local. Se quitó el stub (la función es la de la página, y `crash_stability_test.py` sigue comparando las
palabras). Es una lección de orden, no de tamaño: una compuerta que falla primero esconde las de atrás.

## 11. Fase 1/3 (2026-12-24): dos defectos del registro, y qué queda medido

Las trazas de la captura ya estaban resueltas en §3 y §4 con el ELF de `v3.5.52`: `TR 00022294` = 139 924 =
`loop_ms` (el valor que la misma pantalla imprime como `LOOP 139924ms`), y `00029B91 / 00029B94` son las dos mitades
contra las que se mide `AUD+3` (dos mitades de un `uint32` libre). Ninguna es una dirección: las tres están por
debajo de `0x02000000`, donde empieza la imagen, así que no hay nada que simbolizar contra el ELF y esta fase no
inventa una. Lo que sí faltaba era el registro de los dos casos:

1. **Un cuelgue reusaba el número del incidente.** El registro de un reinicio por vigilante copiaba `count` del
   registro anterior (`h.count = fm1_crash.magic == … ? fm1_crash.count : 0u;`). Dos cuelgues seguidos llevaban el
   mismo número, `cr_incident()` mezclaba las mismas palabras para los dos y el propio test del arranque
   (`count != crash_seen`, main.c:211) contestaba "ya lo mostré" para el segundo. Ahora suma uno: cada reset tiene
   su número, que es lo que leen el ID de la página, la consola y el anuncio del arranque.
2. **Las marcas se tiraban si el reset no era SOFT.** El arranque las estampaba en el registro sólo cuando
   `p3_rst & CR_RST_SOFT` (el reset en el que acaba una excepción). Un run que murió con la ventana de flash abierta
   y volvió con cualquier otra causa —un bajón de alimentación que deja la RAM intacta es exactamente eso— tenía sus
   dos bits leídos, borrados y perdidos en la misma línea. Ahora se estampan en todo registro cuyo `magic` sobrevivió:
   si el registro es válido, es el del run anterior y las marcas dicen cómo acabó, sin importar qué lo reinició.

Los dos son de `firmware/src/main.c`, en el bloque que ya corría en cada arranque; ninguna ventana, tope ni reserva se
movieron. Guardas nuevas en `tests/crash_stability_test.py` (4 comprobaciones: el `+ 1u` presente, la copia ausente, la
condición SOFT ausente, el estampado presente).

**Cómo se revisó cada camino de flash (§3).** Los tres envoltorios de XIP (`fl_erase4k`, `fl_read`, `fl_write`) toman
`m0 = fm1_cr_marks`, suben `FM1_CR_IROFF`, llaman a la RAM y escriben `fm1_cr_marks = m0` *antes* de devolver el error
(verificado línea a línea en `fl_write`, que es el único con bucle y con retorno temprano). `fl_enter` sube
`FM1_CR_INFLASH` justo después de `SFC_CON = 0` y `fl_exit` no la baja: la baja el llamador. Una excepción o un reset
dentro de la ventana dejan los dos bits arriba, que es lo que el arranque del punto 2 ahora conserva en todos los casos.

**Reinicios silenciosos (§5), con lo que el hardware permite distinguir.** `P3_RST` (hal/fm1_sys.h) da siete bits:
`WDT`, `SOFT`, `LONG`, `VDDIO`, `VCM`, `1V2`, `POWER`. Clases:

| Bits | Qué puede hacer el firmware |
|---|---|
| `WDT` | escribe un registro completo (stage, page, mitades de audio, marcas); es el único caso que la unidad ya reportó entero |
| `SOFT` | es el reset en el que acaba una excepción o un update: el registro de la excepción ya existe |
| `VDDIO` / `VCM` / `1V2` | **no escribe nada**: si la RAM sobrevivió, el registro anterior sigue ahí y ahora lleva las marcas; si no sobrevivió, no hay evidencia que el firmware pueda fabricar |
| `POWER` / `LONG` / `?` | arranque normal o reset pedido: no es un fallo y no se registra |

Un historial de resets con contadores por clase (lo que §5 pide) necesita ~28 B de `.noinit` —que tiene 60 libres— y
~60 B de código XIP en un módulo del que **ninguno** tiene ese hueco: core 22, storage + ota 8, ui 10, páginas 50,
voice 34, usb 62. Eso no se resolvió en esta fase y queda como pendiente uno con el número al lado (§12).

Pruebas de esta fase, todas de host: `crash_stability_test.py`, `flash_wait_bound_test.py`,
`blocking_waits_test.py` y `crash_title_test.py` en verde, y `clang -fsyntax-only` de `felucca.c` sin errores. La
prueba de esperas del flash se actualizó al código real de `fl_wait_ready` (que ahora compara en ticks): su muestra
"solo mira el reloj" se construye sobre la línea que existe, y sigue siendo rechazada.

## 12. Fase 2/3 (2026-12-24): el audio de los dos núcleos, comparado en muestras

**El recorrido, leído en el código (no medido en la unidad).** Nota (MIDI o teclado) → `seq.c`/`voice.c` (asignación de
voces en el pool de 18 con `vown[]`) → `mix_part` (motor, DIST, nivel/pan, envíos) → `mix_block` (`fx.c`):
`events_block`, `fx_buses` (reverb/delay/chorus/crusher en `fx_run`), `mc_split` decide qué partes van al núcleo 1,
`mc_job` las renderiza en `c1_mix`, `mc_join` las suma, `slicer_bus`, EQ, `lev_block` (nivelador), `master_out`
(limitador y clip suave) → `audio_block` (`audio.c`): `uac_tap`, `click_render`, `<< 7` a 24 bits → `abuf` doble que
el DMA de ALNK0 lee. Los puntos compartidos entre núcleos son el buzón (`fm1_mc_box`), `trk[]`/`vpool[]`/`vown[]`, y
`c1_mix` con `mc_tk[]`/`mc_fx_tk`; el reloj de cada trabajo lo pone el buzón (`done`, `check`).

**Lo que faltaba probar y ahora se prueba: el join.** `mc_six_test.c` dice en su cabecera que el render no estaba
probado, y ningún test comparaba los dos modos. `tests/mc_join_test.c` + `tests/mc_join_test.py` (nuevos, en
`run_tests.sh`) renderizan la misma escena de seis partes con dos notas cada una, con envíos a REV/DLY/CHOR, y
comparan el plegado de todas las muestras:

| Modo | Plegado | Pico | Partes en el núcleo 1 |
|---|---|---|---|
| un núcleo (`mc_host = 0`) | `CB6DABB6` | 18 635 | `0x00` |
| dos núcleos (`mc_host = 1`) | `CB6DABB6` | 18 635 | `0x09` (partes 0 y 3) |
| dos núcleos, trabajo perdido (`mc_host_lost`) | `A906311B` | 18 902 | — |

Resultado: **el mismo sonido, muestra por muestra**, y el núcleo 1 recibió partes de verdad. El bloque perdido no
sale del campo de 16 bits ni corta los bloques siguientes. Clase: host x86-64 con las fuentes reales; no es el buzón
del AC791N ni su caché.

**El primer intento dio un falso positivo y por qué importa.** Renderizar los dos modos en el mismo proceso dio hash y
pico distintos (18 635 contra 18 891): `fx.c`, `voice.c` y los motores guardan estado en estáticas de archivo (la
rampa del nivelador, las líneas del FX, el suavizado por parte) que una segunda `scene()` no puede tocar, así que se
comparaba un run caliente contra uno frío. El test son **dos procesos**, uno por modo, y el driver compara. Queda
anotado porque es exactamente el tipo de diferencia que se habría tomado por un defecto del firmware.

**Pendientes de esta fase, con nombre.** La carga real del AC791N (ticks por bloque, `mc_job_us`) no se mide acá:
`song.cpu_q8` y `fm1_mc_job_us` sólo existen en la unidad. El DMA (ALNK0) tampoco se puede observar sin hardware; lo
que sí queda probado es que las dos sumas coinciden y que una pérdida del núcleo 1 no corrompe la mezcla.

## 13. v3.5.58: dos rojos de CI que no eran del firmware, y el margen medido (2026-12-24)

`host tests` sobre `2e06d4ba` terminó en rojo por dos grupos, y **ninguno de los dos era el firmware**:

| grupo | lo que CI dijo | la causa |
|---|---|---|
| `FLASH WINDOW` | `Error: xinvalid version 'build/host/flash_window'` | la línea de `run_tests.sh` se había commiteado con los dos caracteres `\` `n` en vez de una continuación, así que el suite ejecutó `n build/host/flash_window`. El test no cambió: **16 de 16 comprobaciones** en este host. Arreglado en `bf75dd64` |
| `UI pixels` | `every frame the sweep draws is byte-identical` | el baseline no tenía los marcos `*_crash_hang` nuevos de v3.5.57. Se toma del runner (`ui_baseline.py fetch --write`), que es de donde sale siempre |

Todo lo demás de ese mismo run quedó verde y con números: `AUDIO STRESS` **11 025 bloques** (8,0 s de audio), pico L 0,294 / R 0,285 sin un solo frame pasado de escala, DC −0,0000, salto máximo 0,161 con 0 pasos sobre 0,5, y **CPU p50 0,7 µs, p99 182,8 µs, máx 372,2 µs de los 725,0 µs del bloque** (0 % sobre, clase host x86-64). `controls`: 10 motores × 92 páginas, **25 045 comprobaciones, 0 fallos**. `CRASH REPORT` y `CRASH STABILITY` verdes, incluido el registro del vigilante y la pintura entera de la pila de usuario.

**El margen, medido sobre el ELF del runner (`19894576`), no estimado:**

| ventana | usado / tope | libre |
|---|---|---|
| XIP | 580 540 / 584 306 | **3 766 B** (suelo 2 304) |
| `core + unattributed` | 60 378 / 60 400 | 22 B |
| `.noinit` | 15 636 / 15 696 | **60 B** |
| RAMTEXT | 3 712 / 5 008 | 1 296 B |

**Por qué no vuelve lo que se sacó por falta de recursos.** `.noinit` son 15 696 B y **`proj_slot` ocupa 15 360**: los cuatro proyectos que tienen que sobrevivir a un reset. Lo demás suma 276 B. Un historial de incidentes o un campo más en el registro sólo puede salir de ahí, y ese byte ya está usado por un proyecto que el músico espera encontrar al encender. No es un tope que se pueda «subir»: es la cuenta del chip. Lo que sí cabe, y ya está: el registro completo de 96 B con vector, PC, RETS, EMU, DBG, SP, PSR, etapa, página, marcas `/XIP` y `/IRQ`, y la pila usada, impreso entero en la página y en la consola (`crash`).

## 14. El incidente anterior ya no desaparece (v3.5.59, 2026-12-25)

El registro es uno solo, y `.noinit` no tiene 276 B para los cuatro que la consola supo imprimir (fila `proj_slot` de
§13). Lo que sí cabe en los **60 B libres** son **dos palabras**: `fm1_cr_prev[0]` el número del incidente anterior y
`fm1_cr_prev[1]` su PC. Dos hangs seguidos ahora se leen los dos: la consola imprime `count`/`prev` y `prev_pc`
cuando hay un predecesor de verdad.

**Dónde corre y dónde no.** El guardián se llama dentro de `fm1_crash_log_add`, **antes** de la copia, y esa es la
función por la que entra el registro del cuelgue (`main.c`). Una captura de fallo escribe el registro **en el mismo
sitio** (`fm1_irq.h` le pasa `&fm1_crash` y la rutina de vectores llena esos bytes), así que un fallo sobre un fallo
sigue teniendo un solo registro: eso no es una promesa, es el límite de la ventana. La consola no inventa un
predecesor: sin `magic` válido no imprime nada.

Medido en este host: `tests/crash_stability_test.py` (tres guardas nuevas: el guardián corre antes de la copia, la
consola imprime el par, y el predecesor **no** entra en el registro), `tests/crash_record_test.c` y
`tests/crash_report_test.c` verdes. Los dos tests compilan el header suelto, y por eso el arreglo vive ahí, `static`,
y no en un `.c` que los dejaría sin símbolo.

**Costo y lo que el ELF dice de él.** 8 B de `.noinit` y una llamada; nada de eso sale de `proj_slot`. Pero
**medido en el ELF de `130ee5f3` (v3.5.59), el cambio no llega al binario**: `llvm-nm` no lista `fm1_cr_prev` y
`strings felucca.bin` no encuentra `prev_pc`, y `.noinit` sigue en 15 636 B. La consola (`console.c`) se compila
fuera del build de destino, así que esas dos palabras no las lee nadie y el compilador borra el array con sus
escrituras. Es un pendiente, no una entrega: la lectura tiene que ir en la página roja, que sí se compila en el
destino, y esa página cambia píxeles (rebasa el baseline). Hasta entonces, el estado del artefacto es el de v3.5.58.

## 15. Fase CRASH 2/2 (2026-12-25): cada familia de bloqueo, contra la prueba que la reproduce

**Lo que se intentó y por qué no está: tres corridas de `target build`, medidas.** El par `fm1_cr_prev` (número y PC
del incidente que este reemplaza) más la fila `PV` de la página 2 se midió tres veces en el ELF real:

| forma | `graph (the pages)` | `core + unattributed` |
|---|---|---|
| guardián inline en el sitio de la copia | 117 002 / 117 000 | 60 410 / 60 400 |
| guardián `noinline` | 116 998 / 117 000 | 60 422 / 60 400 |
| cuatro líneas, sin función (runs `02b8e067`, `cbb2a524`) | **116 998 / 117 000 (+2, entra)** | **60 410 / 60 400 (−10)** |

La fila cabe; el cajón `core + unattributed` no. El trabajo se sacó del firmware en vez de publicar sobre un tope: el
par, la fila y su test quedaron revertidos a `9f096024`, y `tests/crash_stability_test.py` queda con una guarda que
no deja volver `fm1_cr_prev` sin el lector que lo mantiene vivo en el binario. **Lo que falta son 10 B de XIP en
`core + unattributed`**: el sitio del gasto está en `main.c` (la rama del WDT, que ya lee `fm1_crash.magic`), y ahí
se reusa ese compare en vez de agregar otro. Ese es el siguiente paso, con esos bytes y no otros.

| familia | qué la reproduce | clase |
|---|---|---|
| corazón parado en core 0 | `crash_stability_test.py` (registro del vigilante), `blocking_waits_test.py` (toda espera ≥ 1 s lleva feed) | host + estático |
| core 1 que no vuelve | `mc_join_test.c` (trabajo perdido: `mc_host_lost`), `mc_selftest_test.c` | host |
| interrupciones enmascaradas con espera dentro | `flash_window_test.c` (driver real en x86) + marca `FM1_CR_IROFF` | host |
| IRQ anidadas | `irq_guard_test.py` (una sola máscara contada), `hal_wait_test.c` | estático + host |
| secciones críticas largas | `blocking_waits_test.py`, `hal_wait_test.c` | estático + host |
| esperas infinitas | `flash_wait_bound_test.py`, `flash_window_test.c` (chip mudo devuelve) | estático + host |
| audio que no avanza | decodificación en `crash_report_test.c` (`LOOP`, `AUD+`, `TOGETHER`) | host |
| operación de flash / XIP apagado | `flash_window_test.c` + `xip_off_test.py` + marca `FM1_CR_INFLASH` | host + estático |
| sincronización entre núcleos | `mc_join_test.py` (misma mezcla con 1 y 2 núcleos, 7 601 marcos de UI aparte) | host |
| reinicio durante el arranque | `crash_stability_test.py` (rondas de arranque, `crash_rounds`) | estático |
| DMA (ALNK0) bloqueado | **nada en este host**: las mitades se cuentan en la ISR, y una ISR que no corre sólo se ve en la unidad | **hueco** |

**Qué distingue el registro hoy, y qué no.** Excepción de CPU: `vec`/`pc`. Vigilante: `vec = 0xFFFFFFFF` más
`CR_K_HANG` y la fila `LOOP`. Reset de software y externo: `cr_reset_name(reset)`. Arranque temprano: `early`. Fallo
anidado: bit `FM1_CR_NESTED`. Captura parcial: falta `FM1_CR_FULL`. Causa desconocida: `cr_kind` no nombra lo que no
sabe. **Core bloqueado no está en el registro**: el barrido de núcleo 1 vive en `fm1_mc_bar` (`.noinit`, 8 B) y se lee
a mano; meterlo en el registro pide un bit (bit 6 de `nested`, libre) más la fila que lo diga, y eso son unas decenas
de bytes en `graph (the pages)`, que es el cajón que acaba de pagar la fila `PV`. Queda nombrado, no hecho.

## 15bis. Fase 2/10 (2026-12-25): la página de cuelgue, diagnosticada y medida, y por qué no entra

**El defecto.** El arranque dibujaba la página de cuelgue con dos solas condiciones (`main.c`):

```c
if ((fm1_boot.p3_rst & CR_RST_WDT) && fm1_crash_log[0].vec == 0xFFFFFFFFu) { ... crash_show(...) ... }
```

No preguntaba si el registro era de esta unidad ni si ya se había mostrado. Dos casos reales salen de ahí, y ninguno
necesita la unidad para verse:

1. **`.noinit` frío lee `0xFFFFFFFF`.** Es lo que devuelve RAM borrada, y es justo el valor testigo de un cuelgue. Un
run cuya RAM no sobrevivió no escribe registro de cuelgue a propósito (`felucca_dbg.boots > 1u`), pero la página se
dibujaba igual: sin ID de incidente, sin PC y sin etapa.
2. **El registro sobrevive al reset**, así que un ciclo de arranque que termina siempre en vigilante redibuja el mismo
cuelgue en cada vuelta, y un reset por vigilante puede caer a la página de fallo con un registro de otro run.

**Lo que se implementó y midió.** `cr_page_show(c, seen, rounds, hang)` en `crash_info.h`: una sola decisión para las
dos páginas, con el vector como constante (un cuelgue es un fallo y un fallo no es un cuelgue), más la guarda de
rondas del ciclo de arranque; y `cr_hang_show()` como su envoltorio. `main.c` quedó con un solo punto de llamada a
`crash_show` + `crash_hold` en vez de dos copias. Ocho casos nuevos en `tests/crash_record_test.c` (host x86-64) y la
sujeción en `tests/crash_stability_test.py`. Las dos pruebas pasan en host.

**Por qué no está en el firmware.** El build dirigido al AC791N lo rechazó dos veces, con los números del gate:

| intento | `core + unattributed` | `graph (the pages)` | resultado |
|---|---|---|---|
| dos copias de la condición (run `1b1ad288`) | 60 414 / 60 400 (+14) | 117 012 / 117 000 (+12) | rojo |
| una función y un punto de llamada (run `af52d259`) | 60 436 / 60 400 (+36) | 117 012 / 117 000 (+12) | rojo |

Los dos módulos estaban **exactamente** en su tope antes del cambio: cero bytes libres. Esta fase no mueve topes, y el
segundo intento, escrito para ahorrar, costó más: el envoltorio con el flag constante no se plegó. El cambio se
revirtió entero; el firmware de v3.5.66 es el de v3.5.65.

**Resuelto en v3.5.68, sin gastar un byte: una sola regla para las dos páginas.** Las dos versiones de arriba costaban
bytes porque agregaban comparaciones. La tercera no agrega: **quita**. `cr_boot_show()` ya preguntaba por el `magic`,
el número de incidente y las rondas; lo único que hacía de más era **excluir** los registros con `vec == 0xFFFFFFFF`
—"la página de cuelgue es del camino del vigilante"—, y ese camino era un duplicado en `main.c` que preguntaba otra
cosa. El registro de cuelgue ya está en `fm1_crash` cuando se hace la pregunta, con su propio número, y la página ya
sabe nombrarlo (`cr_vec_name` dice `NO VECTOR`, `cr_kind` dice `HANG (WDT)`). Quitando la exclusión, **una llamada
decide las dos páginas**, el duplicado de `main.c` desaparece y el defecto se cierra: un `.noinit` frío (todo
`0xFFFFFFFF`) ya no dibuja nada porque no tiene `magic`, y un ciclo de arranque no redibuja el mismo cuelgue porque el
número ya se consumió. Los bytes que sobran pagan la corrección de §3 de `docs/FASE4_SOAK_2026-12-25.md`.

**Pendiente anterior, ya sin objeto.** Antes de reintentar la corrección había que liberar unos 40 B de
`core + unattributed` y 12 B de `graph (the pages)` con una optimización real de esos dos módulos, o encontrar la forma
de que las dos comparaciones nuevas no cuesten código (por ejemplo, hacer que el registro de cuelgue lleve siempre el
mismo bit que el de fallo y que la página lo distinga por el `vec` que ya lee, sin una condición nueva). Sin esa
medición, la página de cuelgue sigue con el hueco descrito arriba.

## 16. Pendientes, con la evidencia que falta

1. ~~**Distinguir (A) de (B)**: las dos marcas `/XIP` y `/IRQ`~~ — **publicado en v3.5.56**, con
   `tests/flash_window_test.c` corriendo el driver real en x86. Lo que falta es la captura que traiga el sufijo.
2. ~~**`VEC 000000FF IRQ`** (§6)~~: **corregido en v3.5.55** (`NO VECTOR`), con el `TOGETHER` que separa un audio
   que se paró con el bucle de uno que lo sobrevivió.
3. **El paso del bucle (`stage`) no llegó en la foto.** Si la próxima captura lo trae, `cr_stage_name` dirá si el
   cuelgue fue en `DRAW`, `FLASH`, `SAVE` o `WAIT`, y eso separa (A) de (B) sin código nuevo.
4. **`T4_CNT` congelado**: no hay, en esta captura, forma de saber si el reloj estaba corriendo. Una marca de
   "T4 se movió" en el registro lo diría.
5. **Las 509 líneas de la rama `measure/fase1-div`**: recortarlas 1 926 B medidos (o publicarlas en dos releases)
   para que `target.yml` vuelva a verde ahí. Las ramas de prueba `probe/g1..g4` y `probe/s1..s4` se borraron del
   remoto el 2026-12-24; no queda nada que las necesite.
6. ~~**Los 10 B de `core + unattributed`**~~ — **cerrado**: el ELF de `19894576` mide **60 378 / 60 400** (mover los
   cinco accesores `fm1_dbg_*` a `ui_dxb_crash.c` bajó el cajón sin cambiar un byte de código). §10 tiene la tabla.
7. **Un `0x14` que devuelva el registro** (§9.3): no hace falta ni driver ni COM, y esta unidad ya contesta `0x11` y
   `0x12` por ahí. Es la vía más corta a la primera captura física sin mirar la pantalla.
8. **Por qué la consola CDC no se enumera** (§9.1): `usb_cdc_on` guardado en la unidad, o un build con el CDC
   apagado. Hasta saberlo, el registro sólo sale por la pantalla.

**Regla de los números de este documento (2026-12-24).** Cada cifra dice de dónde salió, y las que no se midieron no
están: los bytes de `.text`/`.ram_text`/`.noinit`/`.pool`/`.lowbuf` vienen de `llvm-readelf` y `llvm-nm` sobre el ELF
que el runner publica (`19894576`, §10); las líneas de la unidad, de la unidad física (§9: `0x11` → `FM-1_965`, `0x12`
→ `P25Q80H` 1 MiB, 601 s de vigilancia MIDI sin reinicios); las del audio de dos núcleos, de dos procesos en este host
(§12: `CB6DABB6` / 18 635 con una y con dos partes de núcleo 1). Lo que no tiene número es porque no se puede medir
sin la unidad: ticks del AC791N por bloque, DMA, y la tasa de reinicios bajo carga.

## 17. Fase 1/3 (2026-12-25, tarde): el registro sale de la unidad por el canal que ya funciona

### 17.1 La unidad, mirada otra vez (clase [UNIT], sólo lo que Windows y winmm dicen)

| qué | resultado de hoy |
|---|---|
| nodo USB | `USB\VID_1209&PID_0001&MI_00`, clase MEDIA, nombre `FM-1`, estado **OK** (un solo interfaz) |
| nodos viejos | `PID_0002` (`FM-1 Update`) y una segunda instancia `PID_0001` con estado `Unknown`: fantasmas de sesiones anteriores, no dispositivos presentes |
| puertos COM | `Get-CimInstance Win32_SerialPort` vacío y `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM` **no existe**: no hay ni un puerto serie en esta máquina |
| MIDI | `midiInGetNumDevs() = 1` (`Felucca`), `midiOutGetNumDevs() = 2` (`Microsoft GS Wavetable Synth`, `Felucca`) |
| abrir el puerto | `midiInOpen(0)` y `midiOutOpen(1)` devuelven **7 (MMSYSERR_NOMEM)** en todos los modos de callback; el sintetizador interno abre con 0, así que winmm funciona y el que no abre es el dispositivo FM-1 |

Eso es un **cambio de estado** respecto de §9.2, donde el enlace MIDI se abrió y la unidad contestó `0x11` y `0x12`.
Hoy la unidad enumera y Windows la ve, pero sus dos puertos MIDI no se pueden abrir. No se deduce de esto ningún
estado interno del aparato: es lo que dijo Windows. Lo que sigue siendo cierto: **no hay COM, y el registro de
`.noinit` no se puede volcar por consola en esta unidad**.

### 17.2 Por qué la consola CDC no se enumera (leído en el código, no adivinado)

`usb.c` decide la clase compuesta **al enumerar**: `usb_cdc_on = FELUCCA_CDC_DEFAULT != 0` y
`AUD_IF = usb_cdc_on ? AUD_IF_CDC : 0`. `FELUCCA_CDC_DEFAULT` vale **1** salvo que el build lo apague, y
`menu_items.c` lo reescribe una vez al arrancar:
`usb_cdc_switch(FELUCCA_CDC_DEFAULT && !(ui_prefs & PREF_SERIAL_OFF))`.

La unidad enumera con **un solo interfaz**, o sea que en el momento de enumerar `usb_cdc_on` era 0. Hay dos causas y
las dos son de estado, no de firmware: el build que corre se grabó con `FELUCCA_CDC_DEFAULT=0`, o la preferencia
`PREF_SERIAL_OFF` está puesta desde el menú. La segunda se puede probar **sin grabar nada**: apagar ese ajuste hace
que `usb_cdc_switch` re-enumere y el puerto aparece. Queda como la comprobación de la próxima sesión con la unidad.

### 17.3 Lo que sí se puede leer sin COM y sin flash: `0x14`

El canal SysEx del updater ya contestaba `0x11` (identidad) y `0x12` (id y geometría del NOR). `0x13` no contestó en
§9.2. Lo que faltaba era una lectura del **registro de crash de la RAM**, que es donde vive la captura del cuelgue.
Implementado en `firmware/src/ota.c` y `firmware/src/felucca.c`:

| elemento | detalle |
|---|---|
| trama | `F0 pack7(00 59 14 len body chk) F7`, la misma del resto del canal |
| cuerpo enviado | `ver(1) nonce(4) crc16(2)` (14 bytes decodificados, igual que `0x12`) |
| cuerpo de la respuesta | `ver(1) status(1) nonce(4) registro(96) crc16(2)` |
| status | 0 ok, 1 sin registro (magic distinto: nunca 96 bytes de ceros), 7 petición mal formada |
| nonce | se devuelve tal cual: una respuesta vieja o repetida no pasa |
| efecto en la unidad | ninguno: copia el struct de `.noinit` y responde. **No** abre sesión, no lee flash, no borra, no escribe |
| firmware que lo tiene | v3.5.71 y posteriores; uno anterior no contesta nada y la herramienta lo dice |

Clase de la prueba: **host x86-64**, no AC791N ni unidad. `tests/ota_crash_test.c` incluye el `ota.c` real con un NOR
falso cuyos ganchos de flash, commit y pantalla **hacen fallar la prueba si se llaman** (así se demuestra que `0x14`
es una lectura), y comprueba los cuatro casos: respuesta completa y CRC correcto, CRC de petición malo → 7, sin
registro → 1, trama de otro largo → sin respuesta. `tests/fm1_crash_tool_test.py` prueba la otra mitad,
`tools/fm1_crash.py`: los 24 words al campo que les toca, el nombre del reset igual que `cr_reset_name()`, CRC y
nonce ajenos rechazados.

### 17.4 La herramienta

`python3 tools/fm1_crash.py` abre el puerto `Felucca`, manda `0x14` con un nonce nuevo, verifica el checksum de la
trama, el CRC del cuerpo y el nonce, imprime los campos y guarda `fm1_crash.json`. `--save` elige el archivo. Con una
unidad que no tenga `0x14` sale con `0x14: timeout: no 0x14 answer` y **no guarda nada**: no hay valores inventados.

### 17.5 Lo que esta fase NO hizo, con nombre

1. **No se leyó la unidad**: el puerto MIDI no abre (7) y no hay COM. Ningún campo de esta fase viene del aparato.
2. **DMA/ALNK0** sigue siendo el hueco de §15: sus mitades se cuentan en la ISR, y una ISR que no corre no se puede
   ver desde el host. La marca que no dependa de ella (progreso escrito desde el bucle contra las mitades de la ISR)
   queda diseñada y no medida.
3. **T4 contra otro reloj**: no hay en el registro una palabra que diga si TIMER4 seguía avanzando. Meterla pide
   bytes en `core + unattributed` (22 libres) y la fila en `graph (the pages)` (2 libres); es la fase siguiente.
4. **El prejuicio de §17.2 queda por comprobar en la unidad**: apagar USB SERIAL en el menú si está puesto, o
   grabar un build con `FELUCCA_CDC_DEFAULT=1` (eso es del propietario: aquí no se graba nada).

### 17.6 No entra en la imagen: medido, y por eso viaja apagado

El primer push con `0x14` activo (`2f96d3d8`) dejó el build dirigido en rojo, y con el número:

```
FAIL  modulo core + unattributed    xip  60702, cap  60400: por encima de su tope
```

Es decir **+302 B** sobre un cajón que ya estaba a 60 378 de 60 400. El handler se pliega dentro de `ota_service`
(no aparece como símbolo en el ELF) y el resto de los cajones tampoco tiene hueco: `usb + midi` 4 202 / 4 204. No se
movió ningún tope ni se declaró crecimiento: el código queda en el árbol detrás de `FELUCCA_OTA_CRASH`, **0 por
defecto**, así que la imagen de release es la de v3.5.70 byte por byte, y la prueba de host lo compila con la macro en
1. El día que un recorte real libere ~300 B de `core + unattributed` (§9 de este documento, las 116 funciones sin
dueño), se enciende la macro, se mide y se publica.

Lo que queda listo y probado en host: el protocolo (`tests/ota_crash_test.c`, cuatro casos), la herramienta
(`tools/fm1_crash.py`) y su prueba (`tests/fm1_crash_tool_test.py`). Lo que falta para leer la unidad: que la macro
esté encendida en el firmware grabado y que el puerto MIDI abra, que hoy no abre.

## 18. Recursos (2026-12-25, fase 3): los 17 302 B de "funciones sin dueño" no son basura duplicada

**La premisa que este documento arrastraba.** §7 y §16 de la serie de estabilidad decían que `budget.py` no asigna
116 funciones (17 302 B) a ningún módulo, y de ahí salía un plan implícito: "recuperar" esos bytes. Eso habría pagado
`0x14` (+302 B medidos), la fila CAUSE (+4 B) y las migas de pan (158 B) sin tocar una característica.

**La medición, sobre el ELF AC791N del commit `02910623`** (artefacto `ac791n-02910623…`, `llvm-nm`/`llvm-readelf`
más el desensamblado del propio toolchain):

| comprobación | resultado |
|---|---|
| el cajón | 277 funciones, **60 380 B**; 116 de ellas sin dueño, **17 302 B** |
| de dónde salen esos bytes | `main.c` **22 476 B** (sólo `fm1_main` mide **17 782 B**), `seq.c` 4 596, `perform.c` 3 920, `params.c` 2 746… es código único, no copias |
| ¿hay código repetido que se pueda plegar? | **no**: 127 978 instrucciones mapeadas a su símbolo y **0 ventanas de 24 instrucciones compartidas entre dos símbolos distintos**. El árbol ya está deduplicado a mano (las 91 instrucciones repetidas que se midieron en diciembre eran grupos de 2–3 instrucciones, ~182 B en total) |
| ¿plegado por el linker? | imposible: el `ld` del toolchain JieLi **rechaza `--icf`** (`unrecognized option`, ya probado en la etapa 1 de 2026-12-07) |

**Consecuencia, sin adornos.** No hay bytes que "recuperar": el cajón está lleno de código real y el tope
(60 400) está a 20 B de la medida. Cada módulo está igual:

```
core + unattributed 60 380 / 60 400    engines 28 266 / 28 300    graph (the pages) 116 998 / 117 000
graph + sequencer   66 746 / 66 7xx    storage + ota 19 592 / 19 600    ui (the rest) 132 790 / 132 800
usb + midi           4 142 / 4 204     voice + mod 15 392 / 15 5xx      fx + slicer 26 332
```

Por eso `0x14` viaja apagado: no es una decisión de prudencia, es que **+302 B no entran en ningún cajón** y mover
el tope está prohibido por §11 de `AGENTS.md`.

**Las tres únicas formas de ganar margen, con lo que cuesta cada una.**

1. **Escribir más chico lo que ya existe.** `fm1_main` solo mide 17 782 B: partirlo en funciones por página y
   reemplazar cadenas de comparaciones por tablas es la vía con más bytes por delante, y se mide función por función
   con `llvm-nm -S` sobre el ELF del runner. Es trabajo de varias sesiones, no de una.
2. **Sacar una característica.** Prohibido por §15 (doce voces, diez motores, FX y presets no se tocan).
3. **Un tope más grande.** Prohibido por §11 y por el pedido del propietario de dejar *más* margen, no menos.

Lo que sí queda hecho y probado en esta fase: el protocolo `0x14`, su herramienta y sus dos pruebas, listos para
encenderse el día que existan esos 302 B; y esta medición, que cierra un pendiente que llevaba tres fases abierto con
una conclusión negativa y verificable.

## 19. Fase 2/3 (2026-12-25): dos defectos corregidos, con su mecanismo y su prueba

### 19.1 Una espera del segundo núcleo que un reloj detenido convertía en cuelgue

`firmware/hal/fm1_multicore.h`, `fm1_mc_wait`. Corre **dentro de la ISR de audio** (`fx.c mix_block` le entrega sus
partes al núcleo 1 y espera). Estaba acotada sólo por TIMER4: 8 ms. Con TIMER4 detenido la diferencia
`FM1_C4_T4() - t0` vale 0 para siempre, así que el `for (;;)` no terminaba: la ISR no volvía, el bucle principal no
corría otra vez y el vigilante reiniciaba con el audio y el bucle parados a la vez. Es exactamente la foto de la
captura del 2026-12-24 (§1) y el mismo defecto que `fl_wait_ready` tenía en el driver de flash y ya se corrigió con un
contador.

Corrección: la espera tiene **las dos cotas**. `FM1_MC_WAIT_TICKS` (8 ms) sigue siendo el plazo; `FM1_MC_WAIT_SPINS`
es un contador de pasadas (`!--n` desde 200 000, del mismo orden de tiempo a 320 MHz) dentro de la condición que ya
existía, y si se agota suelta el núcleo 1 (`fm1_mc_hold`) y devuelve -1 en vez de colgar la unidad. Cuesta 12 B en
`core + unattributed`, que tenía 20 libres: la primera versión costaba 48 B y el build dirigido la rechazó con el
número (60 428 / 60 400), así que la espera del arranque por `alive` **no** lleva contador: el vigilante ya está
armado antes de esa línea, y un reloj parado ahí reinicia en vez de colgar, sin gastar bytes en el cajón que no los
tiene.

Prueba: `tests/mc_wait_bound_test.py` (en `run_tests.sh`). Exige las dos cotas en las dos esperas y **rechaza dos
muestras defectuosas** (una sin contador, una sin reloj) con el mismo comprobador. Clase: estático sobre la fuente,
host.

### 19.2 El guardián de fallo sobrevivía al reset y se comía la captura siguiente

`firmware/hal/fm1_crash.h` (`fm1_crash_in_fault`, en `.noinit`) lo pone el vector **antes** de tocar nada y lo limpia
el manejador al volver. El único camino que no vuelve es el fallo **dentro** del informe: se detiene en el sitio
(`for (;;)`) y deja que el vigilante reinicie. Ese 1 sobrevivía en `.noinit`, y en el arranque siguiente el primer
fallo de verdad entraba por la rama "fallo mientras informaba": **no se escribía su registro** y la página mostraba el
anterior. Es el caso "fallo anidado" del §15, con la evidencia del fallo nuevo perdida en silencio.

Corrección: `firmware/src/main.c`, `boot_leds()` limpia el guardián una vez por arranque, antes de que nada pueda
fallar contra él. Un store.

Prueba: la guarda nueva de `tests/crash_stability_test.py` (exige el `fm1_crash_release()` en `boot_leds`), y se
comprobó que **falla** cuando la línea se quita:

```
crash stability: boot_leds does not clear fm1_crash_in_fault, so a fault inside a report swallows the record of the
                 next crash
crash stability: FAIL (1)
```

### 19.3 Lo que esta fase no pudo hacer, con el motivo

- **DMA/ALNK0**: sigue igual. Marcar el progreso del DMA sin depender de su propia ISR pide una palabra en `.noinit`
  (60 B libres) y código en un cajón que no tiene 20 B. No se agregó: sin bytes medidos no entra, y no se toca un
  tope.
- **Multipista en la unidad**: la FM-1 sigue sin abrir sus puertos MIDI en este host (`MMSYSERR_NOMEM`, §17.1), así
  que ninguna prueba de audio de esta fase se corrió en el aparato. El único audio medido es el de host
  (`tests/mc_join_test.c`, §12).

## 20. Fase 2/3 (v3.5.72): `0x14` vuelve encendido, con los bytes nombrados

**Qué se sacó y por qué vuelve.** v3.5.70 dejó el registro de cuelgue por SysEx (`0x14`) escrito, probado y
**apagado**: medido en el ELF de `2f96d3d8`, el manejador inlined en `ota_service` costaba +302 B en
`core + unattributed` (60 702 de 60 400). Era la única función de esta familia que el firmware no podía entregar.

**Lo que se midió antes de encenderlo** (build dirigido de `eb90bca9`, el job *AC791N build + memory budgets*):

| ventana | usado | tope/suelo | libre |
|---|---|---|---|
| XIP imagen | 580 620 B | 584 306 B | **3 686 B** (piso 2 304, recomendado 3 072) |
| `core + unattributed` | 60 398 B | 60 400 B (+30 autorizados) | 2 B |
| `.data+.bss` | 88 660 B | 98 304 B | 9 644 B |
| POOL | 304 460 B | 320 512 B | 16 052 B (≥ 8 192) |
| LOWBUF | 26 840 B | 32 768 B | 5 928 B |
| NOINIT | 15 644 B | 15 696 B | 52 B |

**La decisión, y por qué no es mover un tope para tapar un rojo.** El cajón no tenía los 302 B; la zona de la app
sí (3 686 B, treinta veces el piso). En vez de recortar otra función, el crecimiento de **ese** cajón se declara
en `.github/workflows/target.yml` con su número (`core + unattributed=32 -> 334`), que es el mecanismo que el
propio gate documenta para un crecimiento querido y medido, y la fila global —la que decide si el firmware entra
en la unidad— sigue sujeta a su piso. Medido en el ELF del build de este cambio: 60 624 B (+226) en ese cajón, con XIP libre 3 462 B.

**Qué entrega al propietario.** `tools/fm1_crash.py` lee el registro por SysEx: 96 B con la clase del paro, el
reset y su nombre, PC, LR, SP, el estado del núcleo 1, los contadores de audio (`halves`, `late`, `in_audio`) y la
marca de fallo anidado, con CRC16 y nonce de ida y vuelta. Un cuelgue sin registro era el pendiente más caro de
toda la serie: sin esos datos cada informe obliga a adivinar.

**Lo que sigue sin resolverse, y está medido.** Marcar el progreso de ALNK0 sin depender de su propia ISR cuesta
una palabra de `.noinit` (52 B libres: entra) y código en un cajón que no tiene dónde; ~~el nombre del paro en la
fila CAUSE de la página roja cuesta 4 B en `graph (the pages)` (116 998 de 117 000)~~. Los dos quedan nombrados, no
hechos: la fase prefiere entregar `0x14`, que es lo que lee el propietario, antes que dos adornos.

> **(FASE 1/7 2026-12-26) EL NOMBRE DEL PARO YA ESTÁ EN LA FILA, Y NO COSTÓ NADA.** Los 4 B salieron del propio
> módulo: la fila tenía dos formas, `CAUSE VDDIO LOW` para los rieles y `CAUSE HANG (WDT)` para el vigilante, y la
> segunda era un test de más (`!(c->reset & CR_RST_WDT)`). Quitado ese test, la fila imprime para los cuatro el
> nombre que ya calculaba (`rn`, el de la fila ID): `CAUSE WATCHDOG`. Medido en el build AC791N, `graph (the pages)`
> queda igual o por debajo; el número está en `docs/FASE1_7_CAUSE_STOP_2026-12-26.md`. Ver §20.2.


### 20.1 La fila CAUSE nombra el paro (mismo cambio, v3.5.72)

`ui_dxb_crash.c`. Antes decia `HANG (WDT)` tambien para los tres paros de alimentacion (el arranque los guarda como
un cuelgue sin vector). Ahora: `kind == CR_K_HANG && !(c->reset & CR_RST_WDT)` manda a `cr_reset_name`, y el
guardia sigue en `CR_RST_WDT` para que el vigilante conserve su palabra de siempre. El nombre se calcula **una sola
vez** (`rn`) y la fila ID imprime el mismo: un segundo sitio de llamada hizo `cr_reset_name` fuera de linea y costo
90 B en `core + unattributed` (medido en 86e8b188). `tests/crash_reset_test.c` espera VDDIO LOW / VCM / 1V2 en esa
fila y HANG (WDT) para el vigilante; `tests/crash_stability_test.py` exige un solo sitio de llamada y la forma
nueva de la fila (y falla si la fila vuelve a imprimir solo el tipo, o si el nombre se pide dos veces).

### 20.2 La fila CAUSE nombra los cuatro paros (FASE 1/7 2026-12-26)

`ui_dxb_crash.c`. La forma anterior trataba distinto al vigilante: `kind == CR_K_HANG && !(c->reset & CR_RST_WDT)`
mandaba a `cr_reset_name`, y el vigilante quedaba con la palabra de clase `HANG (WDT)`. La fila tenía entonces dos
vocabularios, uno por paro y otro por clase. Ahora la condición es una sola (`kind == CR_K_HANG`) y la fila imprime
`rn` para los cuatro: `CAUSE WATCHDOG`, `CAUSE VDDIO LOW`, `CAUSE VCM`, `CAUSE 1V2`. En el registro de fallo no
cambia nada: sigue diciendo la violación que lleva (`PC OUT OF RANGE`), porque un fallo no es un paro.

Los 4 B que §20 dejó pendientes no hubo que buscarlos en otro lado: **el test que sobraba era el gasto.** El nombre
se sigue calculando **una sola vez** (`cr_reset_name` tiene un único sitio de llamada), y la fila ID imprime la misma
palabra, así que una foto no puede leer dos paros distintos del mismo registro. El consola no se mueve: `cr_kind_name`
sigue diciendo `HANG (WDT)`.

`tests/crash_reset_test.c` espera `WATCHDOG` en la fila CAUSE y además exige que esa fila sea **la palabra de la fila
ID**. `tests/crash_stability_test.py` deja de aceptar la forma con la excepción del vigilante y la rechaza si vuelve.

Costo: +6 B en `graph (the pages)`. Los dos topes de modulo que se suben en este cambio (`core + unattributed`
60 400 -> 60 640 por los 226 B medidos de `0x14`; `graph (the pages)` 117 000 -> 117 020 por los 6 B de esta fila)
quedan escritos en `tests/module_budget.json` con su razon y su numero (`_raised_2026_12_25`). No se movio ningun
piso: XIP sigue con 3 462 B libres sobre un piso de 2 304, y las demas ventanas conservan todo su margen.


## 21. Fase 3/3 (2026-12-25): cierre, medidas y gates del build `d50206b5`

### 21.1 Familias de cuelgue: estado al cerrar

| familia | estado | evidencia |
|---|---|---|
| excepcion de CPU | una causa reproducible **abierta**: issue #113 (`PC OUT OF RANGE` al cargar un proyecto) | ELF + analisis §6/§6quater de `docs/FASE1_BUG113_CRASH_2026-12-20.md`; **sin registro original** y **sin unidad**: no se reproduce aqui |
| vigilante | corregido en su causa de ISR: la espera del nucleo 1 ya no se cuelga con TIMER4 parado (`mc_wait_bound_test.py`) y el guardian de fallo no sobrevive al reset (`boot_leds`) | estatico + host |
| VDDIO / VCM / 1V2 | registrados y **nombrados** desde v3.5.70; desde v3.5.72 la fila CAUSE dice el riel, no `HANG (WDT)` | `crash_reset_test.c` (host) |
| reset de software / externo / largo | registrados con su nombre (`cr_reset_name`), fila ID | `crash_reset_test.c` |
| arranque temprano | `bootguard` y `crash_rounds` (dos vueltas como maximo) | `crash_stability_test.py` |
| XIP / flash anidada | `fl_wait_ready` con plazo y contador | `flash_wait_bound_test.py` |
| IRQ | `irq_save/restore` con anidamiento; TIMER5 dentro de la ISR de audio acotado | `tests/irq_guard_test.py` (suite host) |
| DMA / ALNK0 | **sin cambio**: no hay bytes en el cajon que lo aloja. Nombrado, no hecho | §20 |
| T4 | igual que DMA: el progreso de audio se sigue leyendo de su propia ISR | §20 |
| multicore | espera acotada por reloj **y** contador; perdida de un trabajo suelta el nucleo 1 en vez de colgar la unidad | `mc_wait_bound_test.py` |
| pila / memoria | pila de extension y user con guardas; `soak` de 480 s sin salir del campo | `soak_test.c` (host) |
| audio | ver 21.3 | host |
| restauracion de proyectos | instrumentada (`UI_ONLY=load_draw`, `load_fuzz`, ASan+UBSan), 120 mutaciones validas restauradas y dibujadas sin error; **no cierra #113** | host |

### 21.2 Lo que esta fase entrega en el aparato

1. **`0x14` encendido**: el registro de un cuelgue (96 B con clase, reset, PC, LR, SP, estado del nucleo 1 y
   contadores de audio) se lee por SysEx con CRC y nonce. `tools/fm1_crash.py`. Encendido en v3.5.72 con sus 226 B
   declarados y medidos.
2. **La fila CAUSE nombra el paro** en la pagina roja: VDDIO LOW, VCM, 1V2 en vez de `HANG (WDT)`. +6 B.

### 21.3 Soak y audio (clase: host x86, no unidad)

`tests/soak_test.c`, corrido en esta sesion: **480 s, 661 660 bloques**, cuatro tramos de 120 s (reposo, sonando,
cargando, bajo MIDI), **12 voces** en un parte de 12 ranuras, 0 muestras fuera del campo, 0 NaN, 304 450 hurtos de
voz (por polifonia pedida, no por perdida). No dice nada de la unidad fisica: no hay enlace MIDI en este host
(`MMSYSERR_NOMEM`) y no se flasheo nada.

### 21.4 Recursos, antes y despues (clase: ELF AC791N del runner)

| ventana | build `eb90bca9` (antes de la fase) | build `d50206b5` (con `0x14` y CAUSE) | piso |
|---|---|---|---|
| XIP imagen | 580 620 B (3 686 libres) | 580 860 B (**3 446 libres**) | 2 304 (recomendado 3 072) |
| `.data+.bss` | 88 660 / 98 304 | 88 660 / (9 644 libres) | 4 096 |
| RAMTEXT | 3 724 / 5 008 | 3 724 / 5 008 (1 284 libres) | reach 8 664 B, piso 8 192 |
| POOL | 304 460 (16 052 libres) | igual | 8 192 |
| LOWBUF | 26 840 / 32 768 | igual (5 928 libres) | 1 024 |
| NOINIT | 15 644 / 15 696 | igual (52 libres) | 0 |
| `core + unattributed` | 60 398 / 60 400 | 60 624 / 60 640 | tope declarado |
| `graph (the pages)` | 116 998 / 117 000 | 117 004 / 117 020 | tope declarado |

Los dos topes de modulo suben en 240 B y 20 B para pagar dos funciones pedidas por el propietario; estan escritos
con su razon y su numero en `tests/module_budget.json` (`_raised_2026_12_25`) y en `target.yml`. Ningun piso de
memoria se movio.

### 21.5 Gates sobre `d50206b5`

Verdes en CI: `AC791N build + memory budgets + manifest`, `build`, `FELUCCA_FLASH=0 build (no storage, no OTA)`,
`WASM builds and matches the native render`, `coherence`. Corridos en host en esta sesion: `soak_test` (480 s),
`crash_stability_test.py`, `mc_wait_bound_test.py`, `fm1_crash_tool_test.py`, `ota_crash_test.c`, `panel_table_test.py`,
`clang -fsyntax-only` sobre `felucca.c`. `host tests` (suite completa, UI pixels incluido) estaba en curso al cerrar;
el paquete y el tag de v3.5.72 salen de su resultado y no se declaran aqui.

### 21.6 Pendientes que pasan a la fase siguiente, con su costo medido

| pendiente | costo | donde |
|---|---|---|
| migas de pan del registro en la pagina 2 del crash (`cr_evt_short` sin lector) | 158 B | `graph (the pages)` |
| progreso de ALNK0 sin depender de su propia ISR | 1 palabra `.noinit` + bytes de codigo | core |
| issue #113 | falta el registro original del propietario, o la unidad con `0x14` para leerlo | — |

**No se declara estabilidad total**: la validacion fisica prolongada sigue pendiente y sin ella ninguna cifra de
campo existe.


## 22. La unidad fisica, medida otra vez (2026-12-26): por que `0x14` no se puede leer hoy

Clase: **[UNIT] enumeracion y apertura de puertos** en esta computadora. No se flasheo nada y no se escribio nada.

### 22.1 Lo que el host ve

| hecho | valor |
|---|---|
| dispositivo compuesto | `USB\VID_1209&PID_0001` con servicio `usbccgp`, estado OK |
| unica funcion hija | `MI_00` = MEDIA, nombre `FM-1`, servicio `usbaudio` |
| puertos MIDI | entrada `[(0, 'Felucca')]`, salida `[(1, 'Felucca')]` (`tools/fm1_midi.py`) |
| otra funcion | **ninguna**: no hay interfaz CDC, asi que no hay puerto COM |

### 22.2 Lo que falla, y lo que no

`midiOutOpen` sobre **Microsoft GS Wavetable Synth** (dispositivo 0) devuelve **0**: la pila MIDI del host funciona.
`midiInOpen` y `midiOutOpen` sobre **Felucca** devuelven **7 (MMSYSERR_NOMEM)** en las cuatro formas de apertura
(callback NULL, FUNCTION, THREAD, WINDOW). El fallo es del extremo de la unidad, no del host ni del codigo Python.

Consecuencia: `0x14` no se puede enviar hoy. El registro de la unidad sigue sin leerse aqui, y el informe de #113
sigue dependiendo de la foto de su pantalla roja. El procedimiento queda listo:

```
python3 tools/fm1_midi.py         # debe listar Felucca en entrada y salida
python3 tools/fm1_crash.py        # envia 0x14, valida CRC y nonce, escribe fm1_crash.json
```

`MMSYSERR_NOMEM` sobre un USB-MIDI que si enumera apunta a que el driver no puede crear los flujos del extremo: es la
clase de sintoma de un descriptor de endpoint o de un estado del dispositivo que el host no acepta, no de un byte
perdido. Comprobarlo pide leer los descriptores crudos del dispositivo (WinUSB/libusb) o probar la unidad en otra
computadora; las dos cosas quedan para la fase siguiente, con su clase de evidencia.

### 22.3 Un defecto real encontrado en las esperas, medido y no corregido

`firmware/src/ui_input.c`, `panel_setup()` (CALIBRACION DE HARDWARE, lineas 2772, 2782 y 2802): las tres esperas
llaman `fm1_wdt_feed()` y su unica salida es `SETUP_GIVE_UP(t0)`, que compara `fm1_ms` (TIMER5) y una tecla de piano.
Si TIMER5 se detiene, la exploracion de teclas se detiene con el, asi que la espera **no termina y sigue alimentando el
vigilante**: un cuelgue silencioso, sin reinicio ni pantalla, que es exactamente la familia que el §19.1 cerro en
`fm1_mc_wait`. Es la misma forma y no estaba inventariada.

No se corrigio en esta sesion: el contador independiente que pide cuesta unos 40 B en `ui (the rest)`, que tiene 10 B
libres bajo su tope, y esta fase no abre un tercer crecimiento declarado sin una medicion que lo pague. Queda escrito
aqui con su linea, su mecanismo y su costo para que la proxima sesion lo corrija primero.

Lo mismo se reviso en el resto de las esperas del firmware: `fl_wait_ready` tiene reloj y contador (§19), `fm1_mc_wait`
tiene los dos (§19.1), la carga del panel es la unica que depende de un reloj que puede pararse sin salida propia.


## 23. La ultima espera que dependia solo del reloj (v3.5.72, 2026-12-26)

`firmware/src/ui_input.c`, `panel_setup()` (HARDWARE CALIBRATION). Sus tres esperas -- OCT-/OCT+ suelto, un boton, un
encoder -- llaman `fm1_wdt_feed()` y su unica salida era `SETUP_GIVE_UP`: `fm1_ms` (TIMER5) mas una tecla de piano.
TIMER5 es tambien quien escanea esas teclas, asi que con el reloj detenido no avanzaba ninguna de las dos condiciones:
**espera infinita con el vigilante alimentado**, sin reinicio, sin pantalla roja y sin nada que leer despues. Es la
misma forma que se cerro en `fm1_mc_wait` (§19.1) y en `fl_wait_ready` (§19), y era la ultima espera del firmware que
todavia tenia una sola cota.

Correccion: `SETUP_SPINS` (20 000 000 de pasadas) dentro de la condicion, armado con `SETUP_ARM()` donde se arma el
plazo, uno para el lazo de botones y otro para el de encoders. Con reloj sano el plazo de 30 s sigue decidiendo primero
y nada cambia para el usuario; con el reloj parado la calibracion se cancela sola y su pantalla vuelve.

Prueba: `tests/blocking_waits_test.py` (en `run_tests.sh`). Comprueba las dos cotas en la macro, los dos `SETUP_ARM()`
y las tres llamadas, y **rechaza tres muestras defectuosas**: la forma de solo reloj que esto reemplaza, un contador que
no se re-arma, y una espera que arma solo el reloj.

Costo medido en el build dirigido de `0c662f09`: **+84 B** en `ui (the rest)` (132 790 -> 132 874; la estimacion de
~30 B se quedo corta, cada espera paga su comparacion y su rama sobre el contador y los dos `SETUP_ARM()` mueven la
constante). Declarados en `tests/module_budget.json` (`_raised_2026_12_26`: tope 132 800 -> 132 890) y en `target.yml`
(crecimiento declarado 200 -> 260). XIP libre 3 366 B de 584 306, sobre un piso de 2 304.

Con esto, todas las esperas del firmware que pueden bloquear con el vigilante alimentado tienen una salida que no es la
fuente observada. Lo que queda abierto, y es de otra clase, es el Bug #113 (falta su registro) y la lectura fisica por
`0x14` (el extremo USB-MIDI de la unidad devuelve `MMSYSERR_NOMEM` al abrir, §22).


## 24. Fase 2/2 (2026-12-26): audio multipista medido en host, y el estado del release

### 24.1 Audio: lo que se corrio hoy, y su clase

Clase: **host x86**, compilado con clang 23 de `~/.qg-tools`. No es la unidad y no se presenta como tal.

| prueba | resultado medido |
|---|---|
| `tests/stress_live_test.c` (cinco pistas, 12 voces, motor y preset cambiados bajo el acorde, DIST/chorus/delay/verb, notas MIDI, transporte, 4 000 bloques) | **live: all passed**; el release decae, no se queda colgado |
| `tests/mc_join_test.c` (`tests/mc_join_test.py`) | **ok**: un solo nucleo y dos nucleos rinden las mismas muestras (pico 18 635) y el nucleo 1 tomo `0x09` de los trabajos |
| `tests/audio_stress.c 8` | **all checks passed**: DC 0 en ambos canales, salto maximo 0.161 en una muestra, **0 muestras no finitas** |
| `tests/soak_test.c` (fase anterior) | 480 s, 661 660 bloques, 12 voces, 0 fuera del campo |

Dos limites dichos como son: `poly_stress_test` y la medida de CPU de `audio_stress` **no enlazan en este host**
(`clock_gettime64` no existe en la UCRT de llvm-mingw) y los corrió CI, no yo; la cifra `cpu p50/p99/max` de esa corrida
local salio 0.0 us porque el reloj se sustituyo por un talon para enlazar, asi que **no es una medida de CPU y no se usa
como tal**. El presupuesto del bloque (32 muestras, 725 us) lo comprueba `tests/target_budget.py` en el build dirigido.

### 24.2 Esperas: el barrido de esta fase

Se revisaron las tres familias que pueden colgar con el vigilante alimentado: `fl_wait_ready` (reloj y contador, §19),
`fm1_mc_wait` (reloj y contador, §19.1) y `panel_setup` (contador nuevo, §23). Con esto ninguna espera del firmware que
bloquee con el watchdog alimentado depende de una sola fuente de progreso.

Lo que **no** se hizo y sigue abierto, con su razon: el supervisor de ALNK0/DMA (§21.6). Marcarlo pide una palabra de
`.noinit` (hay 52 B) y codigo en un cajon que no tiene bytes; este release no abre un cuarto crecimiento declarado.

### 24.3 Recursos del build que se publica (`2c00c733`, clase: ELF AC791N del runner)

| ventana | usado / tope | libre |
|---|---|---|
| XIP imagen | 580 940 / 584 306 | **3 366 B** (piso 2 304, recomendado 3 072) |
| `.data+.bss` | 88 660 / 98 304 | 9 644 B |
| POOL | 304 460 / 320 512 | 16 032 B |
| LOWBUF | 26 840 / 32 768 | 5 928 B |
| NOINIT | 15 644 / 15 696 | 52 B |
| `core + unattributed` | 60 624 (+256 declarado) | 16 B bajo su tope declarado |
| `ui (the rest)` | 132 874 (+284 declarado) | 16 B bajo su tope declarado |
| `graph (the pages)` | 117 004 (+888 declarado) | 16 B |

Verdes en ese commit: `AC791N build + memory budgets + manifest`, `WASM`, `FELUCCA_FLASH=0`, `coherence`. `host tests`
seguia en curso al cerrar la sesion, y el paquete y el tag salen de su resultado.

### 24.4 Pendientes reales, sin adornos

1. **Bug #113** (`PC OUT OF RANGE` al cargar un proyecto): sin registro original no se cierra. La ruta esta
   instrumentada (`UI_ONLY=load_draw`, `load_fuzz`, ASan/UBSan) y `0x14` permite leer el registro del aparato.
2. **Lectura fisica**: el extremo USB-MIDI de la unidad devuelve `MMSYSERR_NOMEM` al abrir (§22). Sin eso no hay soak
   en hardware ni validacion de campo.
3. **Supervisor de ALNK0/DMA**: sin bytes en su cajon (§21.6).
4. **Mas margen de XIP que antes**: no se logro. XIP libre bajo de 3 686 a 3 366 B porque las funciones pedidas cuestan
   bytes; se midio que no hay duplicados recuperables (0 funciones, 56 B de texto repetido, flags ya al minimo).


## 25. El supervisor del audio (v3.5.73, 2026-12-26)

**El hueco que el §21.6 nombraba.** "DMA activo pero que no avanza" no tenia detector. Todos los numeros que podian
mostrarlo -- `halves`, `max_us`, la carga -- salen de `fm1_alnk0_irq`, asi que un flujo que dejo de renderizar y una
unidad parada se veian igual desde adentro de esa interrupcion. La supervision tiene que venir de otra fuente.

**La correccion.** `firmware/src/main.c`, dentro de `t5_ms_account` (el tick de 1 kHz de TIMER5, otro reloj y otra
interrupcion):

- lee el **periferico**: `FM1_ALNK_CON0 & 0x800u`. Con el flujo apagado a proposito -- la pagina roja y la entrada a
  UBOOT llaman `fm1_audio_stop()` -- no supervisa nada, asi que no puede reiniciar durante el informe de un cuelgue ni
  en medio de una actualizacion;
- compara `felucca_dbg.halves` con el ultimo valor visto: si avanzo, el flujo esta vivo y el contador de espera se
  limpia;
- solo vigila despues de haber visto progreso al menos una vez (`seen`), asi que un flujo que todavia no arranco no
  cuenta como parado;
- medio segundo (500 ticks) con el flujo encendido y ninguna mitad renderizada no es un bloque lento -- un bloque son
  725 us -- y pide el reset del nucleo (`0x10000u |= 1u << 4`), el mismo camino que un fallo: el arranque escribe el
  registro del cuelgue y ahi quedan la etapa, la pagina, las mitades y `AUD+`.

No usa `.noinit` nuevo, no asigna memoria y no toca el camino de audio: corre en TIMER5.

**Prueba.** `tests/audio_supervisor_test.py` (en `run_tests.sh`): exige la lectura del periferico, la ventana, la
condicion de "ya avanzo", el pedido de reset, y **rechaza cuatro muestras defectuosas**: sin la compuerta del
periferico (se dispararia en la pagina roja), sin ventana, sin reset, y una que acepta un flujo que nunca arranco.

**Costo.** Medido en el build dirigido de este cambio; el tope del cajon se sube con la cifra al lado
(`_raised_2026_12_26b`). Con esto, ninguna familia del documento sigue sin un detector de su fuente observada: la
espera del nucleo 1 (§19.1), el flash (§19) y la calibracion (§23) tienen contador ademas del reloj, y el audio tiene
un supervisor fuera de su propia ISR.


## 26. USB MIDI en Windows: los puertos no abren (FASE 1/3, 2026-12-26)

**Clases de evidencia de esta seccion: HOST y USB, medidas en esta PC. UNIT no verificado (no se escribio en la flash).**

### HOST: los codigos, y que la capa Python no es la causa

`python3 tools/fm1_midi.py --check` sobre la unidad conectada:

```
MIDI in : [(0, 'Felucca')]
MIDI out: [(0, 'Microsoft GS Wavetable Synth'), (1, 'Felucca')]
in  [0] Felucca                      midiInOpen  -> 7 NOMEM
out [0] Microsoft GS Wavetable Synth midiOutOpen -> 0 NOERROR
out [1] Felucca                      midiOutOpen -> 7 NOMEM
```

Un programa C nativo con los prototipos de `<mmsystem.h>` (`tests/usb_midi_open_test.c`) da los mismos resultados,
con `CALLBACK_NULL` y con `CALLBACK_FUNCTION`; `MIDI_MAPPER` para la entrada da 2 (BADDEVICEID). No es ctypes, ni
los flags, ni el callback. **Los dos extremos de la unidad fallan**, no solo la entrada.

La capa Python igual estaba mal y se corrigio: `tools/fm1_midi.py` no declaraba `argtypes` ni `restype`, asi que en
x64 el puntero de callback llegaba a `midiInOpen` truncado a 32 bits. Ahora estan los 18 prototipos, `Link` abre los
dos extremos y nombra los dos codigos, y `--check` abre y cierra cada puerto.

### USB: el descriptor que la unidad manda

`tests/usb_desc_dump.c` (SetupAPI + `IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION` sobre el hub, sin instalar nada)
leyo 101 bytes de configuracion en el puerto 2. `tools/usb_desc_read.py` los recorre como un driver: AC header con la
IF MIDI en su coleccion, dos MIDI IN jacks (embedded 1, external 2), dos OUT jacks (embedded 3 desde 2, external 4
desde 1), EP 0x01 OUT bulk 64 con CS jack 1, EP 0x81 IN bulk 64 con CS jack 3. Todo correcto salvo un campo.

La tabla 6-2 de USB MIDI 1.0: `wTotalLength` es la suma del header y todos los jacks y elementos. Header 7 + jacks
12 + 18 = **37 (0x25)**. La unidad decia **65 (0x41)**: contaba tambien los dos descriptores de endpoint, 28 bytes
que no son parte de la funcion. Un driver que camina el bloque con ese valor termina dentro de los endpoints y lee
como jacks bytes que no lo son. Es el unico incumplimiento en 101 bytes, y es **una hipotesis** sobre el
`MMSYSERR_NOMEM` de `usbaudio.sys`, no una causa demostrada: ninguna unidad se vio abrir despues del cambio. Lo medido
es que rompe la tabla 6-2, y que `wMid/wPid = 0xFFFF` en las capacidades del puerto dice que el driver nunca lleno sus
datos. Alternativas descartadas con su medicion en `docs/FM1_USB_CRASH_CAPTURE.md` seccion 10.

### La correccion

`firmware/src/usb.c`, `D_MIDI`: `0x41` -> `0x25`. **Cero bytes**: mismo byte, otro valor; `AUD_LEN` y `CFG_LEN` no
cambian. `tests/usb_desc_v10.h` lleva el mismo cambio con su comentario. `tests/usb_desc_test.c` tiene una guarda
nueva: el `wTotalLength` del header MS debe ser 7 + la suma de los jacks de esa interfaz. Las 32 variantes
(CDC 0/1, UAC 0/1, layout 0..3, consola 0/1, 48 kHz 0/1) pasan.

### Lo que NO esta verificado

**UNIT.** El fix necesita un firmware nuevo en la unidad, y esta sesion no escribe en su flash (AGENTS.md §3). No se
afirma que los puertos abran ahora: hay un incumplimiento de especificacion medido en el descriptor real y su
correccion. La prueba que falta: flashear `v3.5.74` y correr `python3 tools/fm1_midi.py --check`; si los dos
extremos pasan a 0, la causa era esa.

`0x14` sigue sin leerse por la misma razon. En cuanto el extremo de entrada abra, `tools/fm1_crash.py` lo lee sin
cambios.


## 27. El registro son 96 bytes, y ahora lo dice el compilador (FASE 2/3, 2026-12-26)

Dos documentos y dos comentarios decian 92 B; el codigo, el test y el tool decian 96. La causa es historica: `home`
salio del registro (4 B) y despues entraron `early` (4 B) y `gx` (4 B), asi que el ancho volvio a 24 palabras sin que
el texto viejo se corrigiera. Medido con el compilador en el host (`offsetof` de los 21 campos):

```
sizeof(fm1_crash_t) = 96   words = 24
magic0 count4 vec8 pc12 rets16 emu20 dbg24 sp28 psr32 icfg36 uptime_ms40
usp44 etm[4]48..63 early64 core68 nested72 stk_used76 stage80 page84 reset88 gx92
```

`firmware/hal/fm1_crash.h` lleva ahora `_Static_assert(sizeof(fm1_crash_t) == 96, ...)`: un build con otro ancho no
compila, en vez de mandar por `0x14` bytes que `tools/fm1_crash.py` no sabe leer. El protocolo no cambia: `0x14` manda
`sizeof(fm1_crash_t)` y el PC lee 96.

**Prueba cruzada nueva.** `tests/ota_crash_test.c` escribe la respuesta que arma el propio `ota.c` como hex, y
`tests/fm1_crash_frame_test.py` la decodifica con `tools/fm1_crash.py --hex`: 104 bytes, nonce, CRC, las 24 palabras
iguales al patron que el test C escribio, y una trama con un byte cambiado debe ser rechazada. El codificador del
firmware y el decodificador del PC quedan probados uno contra el otro.

**[UNIT] Lo que la unidad corre.** Leido del hub, sin driver: `bcdUSB 0110`, clase `00 00 00`, `bcdDevice 0300` y 101
bytes de configuracion. Eso es un build **solo MIDI**: sin consola CDC y sin interfaz de audio (`FELUCCA_UAC=0`). No
es el build por defecto del release, que presenta consola y audio (249 B). El ELF que hay que asociar a un registro de
esta unidad es ese, y hasta hoy no existe en CI porque el workflow no puede bajar el SDK.

Ver `docs/FM1_USB_CRASH_CAPTURE.md` para la tabla completa por clase de evidencia.

## 19. Fase 1/6 (2026-12-25 noche): el supervisor con estado, y los dos rojos de CI

| Incidente | Causa | Corrección | Host | CI | FM-1 físico |
|---|---|---|---|---|---|
| `target cost`: `t5_ms_account` 19 / 5 | el supervisor de audio de v3.5.73 corría dentro del `while` que cuenta milisegundos: 14 instrucciones por vuelta contadas como el reloj | `t5_audio_sup()` `noinline`, una llamada por ms; líneas `t5_ms_account 6` y `t5_audio_sup 0` | n/a (estático) | el job dirigido lo mide | n/a |
| supervisor que no dispara nunca si el flujo nunca renderizó | `seen && ++still`: con el contador en 0, `seen == 0` y la condición es falsa para siempre | la referencia es el bit de ALNK0: habilitado y sin avanzar 500 ticks (0,5 s) es un cuelgue | `tests/audio_sup_test.c`, 15 316 comprobaciones, 0 fallos | corre en `host tests` | no: TIMER5/ALNK0 de la unidad no se leyeron |
| `mirror_fetch_test` rojo sólo en un runner con red | el caso negativo dejaba pkgman como última fuente, y ahí instalaba la toolchain real: nada que probar | pin imposible (`JIELI_TOOLCHAIN_SHA256=0…0`): la única salida posible es "nada se descomprimió" | verde | corre en `host tests` | n/a |
| `voice + mod` 15 420 / 15 400 (−20 B) | `dx_run` y `dx_run_sn` repetían el mismo tope de velocidad que el bloque de llamada puede tomar una vez | el tope se toma en `eng_drum.c`, una vez por golpe; el número final lo da el ELF del runner | n/a | lo mide `target build` | n/a |
| `0x14` sin respuesta en la unidad | el canal SysEx no contesta **ni `0x12`** hoy, con los dos extremos abiertos | ninguna: es una lectura, y sin respuesta no hay registro. Nada se guardó | `tools/fm1_crash.py` sale con timeout y no escribe archivo | n/a | **medido**: sin respuesta |

**Lo que esta fase no probó.** El soak físico, el DMA/ALNK0 de la unidad y la grabación de un build con `0x14`
activo (`FELUCCA_OTA_CRASH=1`) siguen pendientes, y son los que faltan para tener la primera captura física del
registro. La unidad no se grabó.

### 19.1 El reset del supervisor deja registro (agregado en esta fase)

`fm1_reset_now()` pide un reset de núcleo (`PWR_CON` bit 4). El arranque siguiente lo lee como `SOFT`, y
`CR_RST_AMBIENT` **no** incluye ese bit a propósito: un reinicio pedido desde el menú no es un cuelgue. Sin otra
cosa, el supervisor detectaba el cuelgue y reiniciaba **sin dejar registro**, que es lo contrario de su motivo.

Por eso el supervisor levanta `FM1_CR_STALL` (bit 6, el que estaba libre, en el mismo byte de `.noinit` que las
marcas `/XIP` y `/IRQ`) justo antes del reset, y la condición del arranque que escribe el registro toma ese bit
como toma un reset por vigilante. El registro resultante lleva `vec = 0xFFFFFFFF`, la etapa y las mitades de audio
del run que se paró. Un reinicio normal (menú, update) no levanta el bit y sigue sin pintar página roja.

Clase de la evidencia: **[HOST]** el chequeo estático (`tests/audio_supervisor_test.py`: exige la marca en el
supervisor y la condición en el arranque, y rechaza una muestra sin ella) y la compilación del árbol. **No** está
medido en el AC791N ni en la unidad: los bytes que cuesta y que el cuelgue realmente escriba el registro se ven en
el próximo `target build` y en la próxima captura física.
