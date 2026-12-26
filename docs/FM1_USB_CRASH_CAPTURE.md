# FM-1 — captura del registro por USB y SysEx (FASE 2/3, 2026-12-26)
<!-- (2026-12-26, fase 6/6) ESTADO AL CIERRE DE LA CAMPAÑA: sin cambio de fondo. La unidad no se presenta al
bus USB (`tools/fm1_winusb.py --list` no encuentra 1209:0001 desde el inicio de la campaña) y sus dos extremos MIDI
siguen devolviendo 7 bits por byte, así que no hubo lectura del registro 0x14 ni soak físico. Lo medido y lo que
falta, por clase de evidencia, está en docs/MASTER_STABILITY_6_FASES_2026-12-26.md. -->

Este documento separa cuatro clases de evidencia y no las mezcla en ninguna frase:

- **[UNIT]** leído del FM-1 conectado a esta PC.
- **[HOST]** ejecutado en esta PC (compilador local, WinMM, Python).
- **[CI]** producido por GitHub Actions.
- **[SRC]** leído en el código del repositorio.

**Estado en una línea: el registro no se pudo leer. Los dos extremos MIDI de la unidad siguen devolviendo 7
(MMSYSERR_NOMEM) desde esta PC, y la fase no escribe en su flash.** Lo que sí quedó hecho y medido: el tamaño del
registro (96 B, resuelto con el compilador), la prueba cruzada del protocolo `0x14` entre el firmware y la herramienta,
y la corrección del descriptor USB que la FASE 1 encontró.

---

## 1. [UNIT] Lo que la unidad dice de sí misma, sin driver

`tests/usb_desc_dump.c` lee los descriptores del hub con SetupAPI y `IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION`.
No instala nada, no usa filtros, no escribe.

```
device: bcdUSB 0110 class 00/00/00 bcdDevice 0300 maxpkt0 64
port 2: 101 bytes of configuration
```

| Campo | Valor | Qué significa [SRC] |
|---|---|---|
| VID / PID | `1209` / `0001` | Felucca, la aplicación (el cargador es `0002`) |
| bcdUSB | `0x0110` | **sin consola CDC**: `usb_cdc_on = 0` (o build `FELUCCA_CDC=0`) |
| clase de dispositivo | `00 00 00` | sin IAD: una sola función, sin compuesto |
| bcdDevice | `0x0300` | `BCD_LO = 0x10 x (UAC + 48K) + 1 + 2 x layout` → **UAC = 0, 48K = 0**: build **solo MIDI** |
| configuración | 101 B, 2 interfaces | audio control (vacía) + MIDIStreaming |

**Consecuencia importante:** el firmware instalado **no es el build por defecto del release** (que presenta consola y
audio: 249 B de configuración). Es una imagen **MIDI-only**, que es la variante que el código documenta como
`bcdDevice 3.00 MIDI`. Por eso Windows no muestra ninguna interfaz de audio ni puerto COM, y por eso el `.fwsc` que
hay que asociar no es el último artefacto de Actions sin verificar: hay que buscar el build con `FELUCCA_UAC=0`.

Conector del registro: ver §5 (bloqueado).

## 2. [HOST] El registro: 96 bytes, medido, no copiado

La discrepancia que la fase marcaba existía y ya está resuelta con el compilador, no con una decisión editorial:

```
sizeof(fm1_crash_t) = 96   words = 24
magic 0  count 4  vec 8  pc 12  rets 16  emu 20  dbg 24  sp 28  psr 32  icfg 36  uptime_ms 40
usp 44  etm[4] 48..63  early 64  core 68  nested 72  stk_used 76  stage 80  page 84  reset 88  gx 92
```

`tests/crash_report_test.c` ya lo afirmaba (24 palabras / 96 B). Lo que estaba mal:

| Dónde | Decía | Es |
|---|---|---|
| `firmware/hal/fm1_crash.h` (comentario) | «23 palabras (92 B)» | 24 palabras (96 B); `early` y `gx` están |
| `docs/MASTER_CRASH_RECOVERY.md` (§ del .noinit, § de la FASE 2/2) | «92 B» | 96 B |
| `docs/FASE9_ESTABILIDAD_2026-12-18.md` | «92 B» | 96 B, documento histórico: se anota, no se reescribe |
| `tools/fm1_crash.py` (docstring) | «92 bytes» | 96 B (el código ya usaba 96) |
| `tests/ota_crash_test.c` (dos comentarios) | «92» | 96 |

La causa es histórica, no un error de protocolo: el campo `home` salió del registro (4 B) y después entraron `early`
(4 B) y `gx` (4 B). El protocolo nunca cambió: `0x14` manda `sizeof(fm1_crash_t)` y el PC lee 96.

**Para que no vuelva a pasar:** `firmware/hal/fm1_crash.h` lleva ahora
`_Static_assert(sizeof(fm1_crash_t) == 96, ...)`. Un build con otro ancho no compila, en vez de mandar bytes que la
herramienta no sabe leer.

## 3. [HOST] El protocolo `0x14`, probado de punta a punta

`tests/ota_crash_test.c` compila `firmware/src/ota.c` en el host y arma la respuesta con **el código del firmware**;
con un argumento escribe esos 104 bytes como hex (`ver`, `status`, `nonce`, el registro de 96, el CRC).
`tests/fm1_crash_frame_test.py` le pasa ese archivo a `tools/fm1_crash.py --hex` y compara:

- 104 bytes de trama y 96 de registro;
- nonce `deadbeef` de ida y vuelta;
- CRC16 igual al que calculó el lado C;
- **las 24 palabras, una por una**, contra el patrón que el test C escribió (byte `i` = `i*7+3`);
- cada palabra en hexadecimal y en decimal en el JSON;
- y una trama con **un byte cambiado** debe ser rechazada (la prueba puede fallar).

Resultado: verde. Esto es lo que garantiza que, el día que el puerto abra, lo que llegue se lea bien.

La herramienta ahora guarda además **los papeles del registro**: fecha UTC de lectura, puerto, host, versión de
Python, protocolo, tamaño, nonce, CRC, estado, y la identidad `0x12` de la unidad cuando responde. Nada se corrige a
mano: el JSON conserva los valores originales.

## 4. [HOST] Por qué no se leyó: el mismo bloqueo de la FASE 1

```
in  [0] Felucca                      midiInOpen  -> 7 NOMEM
out [0] Microsoft GS Wavetable Synth midiOutOpen -> 0 NOERROR
out [1] Felucca                      midiOutOpen -> 7 NOMEM
```

Mismo resultado con un programa C nativo y con Python, con `CALLBACK_NULL` y con `CALLBACK_FUNCTION`. El programa C
es la prueba de que la capa ctypes no es la causa.

La causa medida en la FASE 1 sigue siendo el único incumplimiento del descriptor: el header MIDIStreaming declara
`wTotalLength = 0x41` (65) cuando la suma del header y sus cuatro jacks es `0x25` (37). Corregido en `v3.5.74`
(un byte, sin costo). **Sin flashear no se puede confirmar** que abra, y esta fase no flashea.

## 5. [CI] Asociar el registro a un ELF exacto: estado

Sin registro no hay PC que simbolizar, pero la pregunta de identidad ya tiene una respuesta parcial y una tarea:

1. La unidad corre un build **MIDI-only** (`UAC=0`, sin consola): §1. El ELF a usar tiene que salir de un build con
   esas banderas, no del release por defecto.
2. El registro guarda `magic`, `count`, `pc`, `rets`, `emu`, `dbg`, `sp`, `usp`, `etm[0..3]` y `gx`: con el ELF
   correcto, `pc` y `etm` se simbolizan con `llvm-symbolizer` (o `addr2line -e felucca.elf`) y se nombra función,
   offset y sección. Si una dirección cae fuera de `.text`/RAMTEXT, no se le pone nombre.
3. Los artefactos de Actions de los últimos builds **no se pueden bajar ahora**: el workflow falla al buscar el SDK y
   el compilador en gitee (§6). Hasta que eso vuelva, no hay ELF de CI para ninguna versión.

## 6. [CI] El bloqueo del pipeline, exacto

```
::error::could not fetch the pi32v2 toolchain (4 attempts)
::error::could not fetch the pinned AC79 SDK blobs from gitee
```

Es el primer paso del job, antes de compilar nada. Pasó igual en los tres relanzamientos del 2026-12-25.

## 7. Familias de fallo: qué hay y qué falta

| Familia | Evidencia que existe | Evidencia que falta |
|---|---|---|
| A. Excepción de CPU | `vec`, `pc`, `rets`, `usp`, clase SP^/SP!, `nested`, `etm[4]` en el registro; página roja y consola | un registro real de la unidad |
| B. HANG / watchdog | `P3_RST` WDT, etapa/página/`frames`, `loop_ms`/`loops_halves` en `etm`, supervisor de audio en TIMER5 (v3.5.73) | un registro real |
| C. Reset silencioso | bits VDDIO/VCM/1V2 leídos al arrancar y nombrados en la fila CAUSE; `count` por incidente | un registro real |
| D. Restauración (#113) | historial del issue; el registro de 96 B puede llevar `pc`/`gx` del fallo | el registro original del propietario: **#113 sigue abierto** |

Ninguna de estas familias se cierra con una prueba de host. La tabla dice lo que es y lo que no.

## 8. Qué haría falta para cerrar la fase

1. Reconstruir (o bajar de CI) el build **MIDI-only** cuyo descriptor es el de §1, y guardar su ELF/MAP como el
   artefacto de referencia de la unidad.
2. Instalar en la unidad ese build con el descriptor corregido (`v3.5.74` en adelante). **Lo hace el propietario:**
   esta sesión no escribe en la flash.
3. `python3 tools/fm1_midi.py --check` → los dos extremos en 0.
4. `python3 tools/fm1_crash.py --save fm1_crash.json` → registro con nonce y CRC; si devuelve `no-record`, no se
   interpreta como «nunca hubo un cuelgue»: se documenta la pérdida de `.noinit` y se busca el porqué (arranque en
   frío, sobrescritura, captura incompleta).
5. Con el JSON, simbolizar `pc`/`etm` contra ese ELF y escribir el informe.

Si no aparece registro, el mecanismo para no perder el próximo ya está en el firmware y probado: `0x14` lee
`.noinit` sin tocar flash, el registro se escribe entero o no se escribe (`FM1_CR_FULL` como último store), y el
arranque siguiente lo muestra en la página roja.

## 9. [SRC] Si `0x14` devuelve `no-record`: qué significa y qué no

`no-record` (status 1) es una sola comparación: `fm1_crash.magic != FM1_CRASH_MAGIC` (`firmware/src/felucca.c`,
alrededor de la línea 178). Auditado el árbol, **nadie limpia `.noinit` en el arranque**: no hay `memset` sobre el
registro, `magic` se escribe sólo en las rutas de captura (`hal/fm1_irq.h:259`, `main.c:339` para el cuelgue por
watchdog). Así que `no-record` puede significar tres cosas distintas, y no tres iguales:

1. **Un power-on**: la RAM llega con basura y el magic no es `CRSH`. Es lo normal y no dice nada.
2. **Un reset que perdió RAM**: el registro vive en RAM y sobrevive un reset caliente (fallo, watchdog, software),
   no un corte de alimentación. Un VDDIO bajo que apaga el chip lo borra.
3. **Una captura que no llegó a correr**: el fallo ocurrió antes de que el vector escribiera el magic (arranque muy
   temprano, o el chip se reinició antes).

Por eso `no-record` **no** se reporta como «la unidad nunca se colgó». Lo que sí garantiza el diseño: el registro se
escribe entero o no se escribe (`FM1_CR_FULL` es el último store, el magic el primero), así que no puede haber un
registro a medias que parezca completo.

**Pendiente que este análisis deja anotado:** no hay un contador de arranques con la causa del reset *por fuente* que
sobreviva a la pérdida de RAM. Lo que hay es `fm1_boot.p3_rst` (leído al arrancar) y `felucca_dbg.boots`. Añadir un
`.noinit` que sobreviva a un corte de alimentación no es posible sin flash, y escribir en flash en mitad de un fallo es
justamente lo que no se hace. Si el próximo incidente llega con `no-record`, el siguiente paso es leer `P3_RST` y
`boots` en la misma sesión, y eso ya lo muestra la consola y la fila CAUSE de la página roja.

## 10. Hecho, hipótesis y alternativas: por qué el fix del descriptor NO está probado

El byte `wTotalLength 0x41 -> 0x25` **no es la causa demostrada** de `MMSYSERR_NOMEM`. Es la corrección de un
incumplimiento medido, y una hipótesis sobre el síntoma.

### Hechos medidos

| # | Hecho | Clase |
|---|---|---|
| 1 | `midiInOpen` y `midiOutOpen` sobre `Felucca` devuelven 7; el GS Wavetable abre con 0 | HOST |
| 2 | Un C nativo con los prototipos del SDK da los mismos códigos, con `CALLBACK_NULL` y `CALLBACK_FUNCTION` | HOST |
| 3 | `waveOutGetNumDevs` = 9 y `waveInGetNumDevs` = 9, y el sintetizador del sistema abre: no es falta de memoria | HOST |
| 4 | Capacidades de Felucca: `wMid = wPid = 0xFFFF`, `vDriverVersion = 0x0300`, `dwSupport = 0`; el GS da `0001 / 001B / 0100` | HOST |
| 5 | Instalada el 2026-11-01, última llegada 2026-12-25 16:43, sin fecha de remoción: **no es una instancia vieja** | HOST |
| 6 | No hay Windows MIDI Services ni `usbmidi2-acx` en `DriverStore`: solo `wdmaud.drv` + `wdma_usb.inf` | HOST |
| 7 | El descriptor de 101 B de la unidad es **byte por byte** el de este árbol como build solo MIDI, salvo el byte del header MS | UNIT + SRC |
| 8 | Ese descriptor rompe **una sola** regla de la clase: el `wTotalLength` del header MS (65 donde son 37) | UNIT + SRC |
| 9 | `wMid/wPid = 0xFFFF` y `vDriverVersion` = el `bcdDevice`: el puerto está registrado y el driver **nunca llenó sus datos**. El fallo es al instanciar el dispositivo | HOST |

### Hipótesis A (la implementada): un driver que camina con `wTotalLength`

`usbaudio` arma el mapa de jacks con ese campo; con 65 termina dentro de los dos descriptores de endpoint y lee como
jacks bytes que no lo son. Los dos sentidos fallan, que es lo que se ve.

**A favor:** es la única regla rota (#8) y el síntoma es de instanciación (#9).
**En contra:** ningún host vio abrir la unidad después del cambio. No es falsable sin una imagen nueva.

### Alternativas revisadas

| Alternativa | Estado | Por qué |
|---|---|---|
| La interfaz AC con **solo el header** (sin terminales) es inválida | **Descartada** | USB MIDI 1.0, anexo B.2/B.3: sin función de audio, la interfaz AC es obligatoria y su bloque class-specific "solo contiene el header". Es lo que la unidad envía |
| La capa Python (argtypes, callback truncado) | **Descartada** | El C nativo da los mismos códigos (#2) |
| Falta de memoria del host | **Descartada** | 9 wave devices, el GS abre (#3) |
| Instancia de driver vieja en el registro | **Descartada** | Fechas de instalación y llegada (#5) |
| El driver nuevo (`usbmidi2-acx`) se comportaría distinto | **No comprobable aquí** | No está instalado (#6) |
| Un host Linux/Android abriría igual | **No comprobable aquí** | No hay otro host conectado |
| Los jacks o cables están mal | **Descartada** | Coinciden byte por byte con el fuente (#7) |

### Decisión

1. El cambio se mantiene y queda marcado como **candidato, no causa probada**: en `firmware/src/usb.c` (arriba de
   `D_MIDI`), en el CHANGELOG y aquí.
2. Es lo que la especificación pide y **no cuesta bytes**: mismo tamaño, otro valor, y el resto de los bytes idéntico.
3. La prueba que lo confirma está escrita: instalar una imagen con el byte corregido y correr
   `python3 tools/fm1_midi.py --check`. Si los dos extremos siguen en 7, la hipótesis A queda **refutada**.

### Si después de corregido sigue fallando

1. Probar el otro driver de clase de Windows (`usbmidi2-acx`): separa «descriptor» de «este driver».
2. Probar la unidad en un host Linux/Android: separa «descriptor» de «Windows».
3. Capturar el tráfico USB con USBPcap: ver qué pide el host y qué hace después.
4. Recién entonces tocar el firmware otra vez.

## 10b. [HOST] Dónde falla exactamente la apertura: el filtro existe, la instancia no

`midiInOpen`/`midiOutOpen` devuelven 7. La pregunta útil es **en qué punto** de Windows falla. Dos mediciones nuevas,
read-only, con SetupAPI y propiedades de kernel-streaming (`tests/ks_pins.c`, `printf` de las categorías):

```
CAPTURE: 20 filtros, entre ellos \\?\usb#vid_1209&pid_0001&mi_00#...#{65e8773d-...}\global
RENDER : 19 filtros, entre ellos \\?\usb#vid_1209&pid_0001&mi_00#...#{65e8773e-...}\global
abrir el filtro -> ok   KSPROPERTY_PIN_CINSTANCES del pin 0 -> error 1170 (sin esa propiedad)
```

**Lo que esto dice, y lo que no.**

- **El filtro existe en los dos sentidos.** `usbaudio` registró un filtro de captura y uno de render para la unidad.
  Eso descarta que el dispositivo no se haya instanciado: se instanció, y por eso `midiInGetNumDevs`/`midiOutGetNumDevs`
  lo listan.
- **El fallo es al crear el flujo (la instancia del pin), no al registrar el filtro.** El `NOMEM` aparece en ese paso.
- El driver no responde `KSPROPERTY_PIN_CINSTANCES` (error 1170, «propiedad inexistente»), así que **no se puede leer
  de él cuántas instancias admite**; esa vía queda cerrada y no se usa como prueba.
- Consecuencia para la hipótesis A: la creación del flujo es justamente donde el driver arma el mapa de jacks, que es
  el campo `wTotalLength` que la unidad declara de más. **Sigue siendo compatible con A, y sigue sin probarla.** Un
  driver que hubiera fallado al parsear el bloque podría no haber registrado los dos filtros; registró los dos, así
  que el error está más adentro, no en la enumeración.

Queda una prueba que este host no puede hacer y que separaría las dos cosas: **atar la interfaz a WinUSB y hablar con
EP1 sin pasar por el MIDI de Windows** (§13, ruta 3). Si la unidad contesta `0x14` por ahí, el firmware y el descriptor
funcionan y el problema es la capa MIDI del host; si tampoco contesta, el problema está en el dispositivo.

## 11. [UNIT]+[SRC] Qué build corre la unidad, demostrado byte por byte

`tests/usb_unit_desc_emit.c` compila `firmware/src/usb.c` como build solo MIDI y escribe su descriptor;
`tests/usb_unit_desc_match_test.py` lo compara con el que la unidad envió:

```
unit descriptor: this source's MIDI-only build, byte for byte, except offset 41
(unit 0x41, source 0x25 -- the v3.5.74 correction)
```

La imagen instalada queda identificada a nivel de descriptor: **este árbol, variante solo MIDI, con el byte anterior
a la corrección**. No es el build por defecto del release (249 B, 5 interfaces) ni un firmware ajeno.

## 13. Otras formas de leer `0x14` sin flashear: las que hay y las que no

El registro se lee hoy por un camino: una trama SysEx sobre el canal de actualizacion (EP1). Ese camino depende del
MIDI de Windows, y el MIDI de Windows rechaza la apertura. Asi que la pregunta correcta es: **que otros caminos llegan
al mismo `ota_service`**. Revisado en el codigo:

| Ruta | Estado | Por que |
|---|---|---|
| MIDI de Windows (actual) | **bloqueada** por 7 | el driver registra los dos filtros y no crea el flujo (seccion 10b) |
| **WinUSB directo a EP1** (`tools/fm1_winusb.py`) | **implementada, no usada todavia** | no pasa por wdmaud: escribe y lee el mismo EP1 con `winusb.dll`, que ya viene con Windows. Necesita atar la interfaz `USB vid_1209 pid_0001 mi_00` a WinUSB: es un cambio en esta PC, reversible, y necesita permisos de administrador. No toca la unidad |
| Consola serie por CDC (`crash`) | **no existe en esta unidad** | corre un build `FELUCCA_CDC=0` (lo dice su `bcdUSB 0x0110` y la clase `00 00 00`): el menu tiene USB SERIAL pero no hay funcion detras; necesitaria otra imagen |
| MIDI DIN por UART | **no lleva `0x14`** | `ota_frame_get()` vive en `usb.c` y lee el anillo de EP1; `midi_uart.c` entrega los bytes al motor de MIDI, no al canal de actualizacion. Un cable DIN no llega al comando |
| Cargador (PID `0002`) | **no implementa `0x14`** | es otra imagen, y entrar en el pide el canal que no abre; tampoco se provoca a proposito |
| Otro sistema operativo (Linux/Android por OTG) | **posible, no disponible aqui** | su driver de MIDI ignora `wTotalLength`; probaria si el problema es de Windows. No hay otro host conectado |
| Lectura de RAM por SWD/JTAG | **posible, fuera de alcance** | hay que abrir la unidad y usar una sonda; no es firmware, pero si hardware |

### Como se usa la ruta de WinUSB (cuando se decida atar la interfaz)

```
python3 tools/fm1_winusb.py --list          # dice si la interfaz esta atada a WinUSB
python3 tools/fm1_winusb.py --read-crash --save fm1_crash.json
```

Estado hoy, medido: `--list` encuentra el dispositivo y responde

```
WinUsb_Initialize failed: the interface is not bound to WinUSB
```

Eso es lo esperado con `usbaudio` atado, no un error del tool. Antes de atar la interfaz hay que **pedir el cambio**:
la unidad deja de aparecer como dispositivo de audio/MIDI mientras dure, y se revierte desinstalando el dispositivo y
volviendo a escanear.

La trama es la misma que ya esta probada de punta a punta (seccion 3): `0x14` con nonce, CRC16, respuesta decodificada
por `fm1_crash.decode` y guardada con sus papeles por `fm1_crash.as_json`.

---

## 11. FASE 2/6 (2026-12-25 noche): los dos caminos, medidos por separado

La fase anterior cerró con una contradicción sin resolver: `midiInOpen`/`midiOutOpen` devolvían 7 (MMSYSERR_NOMEM) el
2026-12-24 y hoy devuelven **0**. Abrir no es hablar, y esta fase midió la diferencia.

### 11.1 [HOST] Los puertos abren y no cruza un byte

| comprobación | resultado de hoy |
|---|---|
| `midiInOpen(0)` / `midiOutOpen(1)` | **0 (NOERROR)** en los dos |
| trama `0x11` (identidad, body vacío) enviada y 2 s de escucha | **0 bytes recibidos** |
| trama `0x12` (identidad del NOR, nonce nuevo) | **0 bytes recibidos** (`ProbeError: no 0x12 answer`) |
| `0x14` (`tools/fm1_crash.py`) | timeout, sin archivo guardado |

Es decir: los puertos existen y aceptan mensajes, y **el driver no entrega ni recibe nada**. Eso es distinto de "la
unidad no contesta": la unidad nunca recibió la petición.

### 11.2 [UNIT] Qué driver tiene atada la interfaz

| propiedad | valor |
|---|---|
| instancia | `USB\VID_1209&PID_0001&MI_00\6&9F47685&0&0000`, estado OK, clase MEDIA |
| servicio (`DEVPKEY_Device_Service`) | `usbaudio` |
| INF del driver | `wdma_usb.inf`, versión 10.0.19041.5794 |
| binario del servicio | `\SystemRoot\system32\drivers\usbaudio.sys` (USB Audio **1.0**) |
| padre | `USB\VID_1209&PID_0001\...` con `usbccgp` (compuesto) |

La clase es la correcta (el descriptor declara `bcdADC 0x0100` y MIDI 1.0), así que el silencio no es "driver
equivocado": es el arranque del flujo MIDI dentro del driver. Eso **deja viva** la hipótesis del `wTotalLength 0x41`
de la unidad, y no la convierte en causa: para eso hay que leer el descriptor corregido en la unidad, y eso es una
grabación.

### 11.3 [HOST] WinUSB directo: preparado, bloqueado por el permiso

`tools/fm1_winusb.py` ya abre la interfaz por WinUSB y habla EP1, y esta fase le agregó lo que faltaba para que una
captura sea evidencia completa:

- `--ident` (0x12) además de `--read-crash` (0x14), con el mismo decodificador que el camino MIDI
  (`fm1_probe.ident_fields`, compartido, así los dos aceptan y rechazan exactamente las mismas tramas).
- `--raw FILE`: guarda la **trama original** en hex (por defecto `<save>.hex`), también cuando no hay respuesta.
- Códigos de salida separados: `1` no-record / sin unidad, `2` interfaz presente pero no atada a WinUSB, `3` falla la
  escritura, `4` timeout (con los bytes vistos guardados), `5` respuesta rechazada, `6` nonce ajeno. Un timeout ya no
  se puede leer como `no-record`.
- `--list` imprime el alt setting, cada pipe con su tipo, tamaño de paquete e intervalo, y el timeout efectivo.

Estado de la atadura: **no hecha**. `python3 tools/fm1_winusb.py --list` responde

```
WinUsb_Initialize failed: the interface is not bound to WinUSB
this is the measurement, not a crash: with usbaudio bound the interface cannot be opened by WinUSB
```

El comando preparado es `pnputil /add-driver C:\tmp\fm1winusb\fm1winusb.inf /install` (INF para
`USB\VID_1209&PID_0001&MI_00` solamente, sin tocar otras interfaces). Requiere administrador y **la aprobación no
llegó** en dos intentos (tiempo agotado). No se forzó ninguna política de firma ni de Windows. La reversión está
escrita y probada en su sintaxis: `C:\tmp\fm1winusb\rollback.ps1` (desinstala ese INF y vuelve a escanear, con lo que
Windows reasigna `usbaudio`).

### 11.4 Qué queda demostrado y qué no

- **Demostrado [HOST]**: los puertos abren; **no cruza ni un byte**; la interfaz no está atada a WinUSB; el binario
  que la maneja es `usbaudio.sys`; la herramienta distingue y reporta cada uno de esos estados sin traceback y sin
  escribir archivos cuando falla.
- **No demostrado**: que la unidad conteste `0x12`/`0x14` (necesita EP1 o un driver que arranque el flujo); que el
  `wTotalLength` sea la causa (necesita grabar el descriptor corregido); ningún dato del registro de crash.

**Criterio de éxito de la fase**: no cumplido. No hay comunicación física bidireccional todavía, y no se declara
`no-record` porque la unidad no respondió **nada**: son hechos distintos.

### 11.0 [UNIT] El descriptor de hoy, leído del hub (sin driver, sin instalar nada)

`tests/usb_desc_dump.c 1209 0001` (SetupAPI + IOCTL_USB_GET_DESCRIPTOR_FROM_NODE_CONNECTION), ejecutado hoy:

```
device: bcdUSB 0110 class 00/00/00 bcdDevice 0300 maxpkt0 64
port 2: 101 bytes of configuration
09 02 65 00 02 01 00 80 32      config: 101 B, 2 interfaces, bus powered, 100 mA
09 04 00 00 00 01 01 00 00      interface 0: audio control, 0 endpoints
09 24 01 00 01 09 00 01 01      AC header: bcdADC 0x0100, 9 B, 1 interface
09 04 01 00 02 01 03 00 00      interface 1: MIDI streaming, 2 endpoints
07 24 01 00 01 41 00            MS header: wTotalLength 0x41 = 65  <-- la unidad sigue con el byte viejo
06 24 02 01 01 00               jack IN  1 -> 3 (embedded)
06 24 02 02 02 00               jack OUT 2 -> 4 (embedded)
09 24 03 01 03 01 02 01 00      endpoint OUT 0x01, 64 B, 1 jack
09 24 03 02 04 01 01 01 00      endpoint IN  0x81, 64 B, 1 jack
09 05 01 02 40 00 00 00 00      bulk OUT 0x01, 64 B
05 25 01 01 01                  MS bulk OUT
09 05 81 02 40 00 00 00 00      bulk IN  0x81, 64 B
05 25 01 01 03                  MS bulk IN
```

Los 101 bytes están en `docs/fm1_usb_desc_2026-12-25.hex` (una línea por byte, como los imprime el volcado), y el
decodificador los lee con `python3 tools/usb_desc_read.py docs/fm1_usb_desc_2026-12-25.hex`.

**Qué fija esto.** La suma correcta del header y sus cuatro jacks es 37 (0x25); la unidad declara **65 (0x41)**, el
mismo byte que la FASE 1 midió. Es la primera vez que el descriptor se vuelve a leer *después* de la corrección de
`v3.5.74`: el árbol corrigió el byte y **la unidad no lo tiene**, así que el firmware grabado es anterior a ese
commit (o se grabó desde uno anterior). No dice nada, en cambio, sobre por qué el flujo MIDI no arranca hoy y sí el
2026-12-24: eso cambió, y el descriptor no cambió.

---

## 14. FASE 1/6 (2026-12-26): el descriptor, regla por regla, y la ruta alternativa en el árbol

Pregunta: por qué `midiInOpen`/`midiOutOpen` devuelven 7 (MMSYSERR_NOMEM) mientras los demás puertos de esta PC
abren. Antes de esta fase la respuesta era «un solo incumplimiento medido, el `wTotalLength` del header MS», sostenida
por una lectura a mano y por una herramienta que **en una fila se equivocaba**. Las dos cosas se corrigieron.

### 14.1 [HOST] El auditor aplica ahora nueve reglas

`tools/usb_desc_read.py` camina el bloque como un driver y comprueba:

| regla | de dónde sale | qué ve en el bloque de la unidad |
|---|---|---|
| el `wTotalLength` del header MS es header + jacks | MIDI 1.0 tabla 6-2 | **falla**: 65, header + 4 jacks = 37 |
| `bLength` del header MS = 7 | MIDI 1.0 §6.3.1 | 7 |
| ids de jack únicos y ≠ 0 | MIDI 1.0 §5.2.1 | 1, 2, 3, 4 |
| cada OUT jack nombra un source que existe y es IN | §5.2.1 | 3←2, 4←1 |
| el pin del source es 1 | §5.2.1 | 1, 1 |
| el jack empotrado existe y su dirección es la del endpoint | tabla 6-4 | EP 0x01→jack 1 (IN), EP 0x81→jack 3 (OUT) |
| ningún jack empotrado queda colgado | §5.2 | ninguno |
| `bNumEndpoints` = los endpoints que siguen | USB 2.0 §9.6.3 | 2 y 2 en las dos interfaces |
| `wMaxPacketSize` de bulk es 8/16/32/64 (512 en HS) | USB 2.0 §5.8.3 | 64 y 64 |

Resultado sobre los 101 bytes de la unidad (`docs/fm1_usb_desc_2026-12-25.hex`): **un solo problema**, el
`wTotalLength`. Resultado sobre el descriptor que este árbol genera hoy (`tests/usb_unit_desc_emit.c`,
MIDI-only): **cero problemas**. La corrección de v3.5.74 (0x41 → 0x25) es la única diferencia.

### 14.2 [HOST] Dos errores del propio auditor, corregidos

- Imprimía `bNumEmbMIDIJack 6` para el header MS. Ese campo **no existe** en el descriptor (7 bytes) y el 6 era la
  longitud del descriptor siguiente. La fila de la evidencia era falsa.
- Leía el id del jack empotrado del endpoint con un byte de menos: daba `[1]` para los dos endpoints. La tabla 6-4
  dice `bLength(4+n) type subtype bNumEmbMIDIJack BaAssocJackID[n]`, sin `iJack`, así que el quinto byte es el id: el
  endpoint IN de la unidad declara **jack 3**, como debe. Un auditor que se equivoca acusa al dispositivo de un
  defecto que no tiene; ahora las dos reglas tienen su muestra defectuosa en `tests/usb_desc_read_test.py`
  (id duplicado, source inexistente, jack equivocado en el endpoint, paquete 128, `bNumEndpoints` que no coincide) y
  cada una falla con su propio mensaje.

### 14.3 Qué queda en pie sobre la causa

La corrección del byte **sigue siendo la hipótesis A, no una causa probada**: es la única regla que el bloque rompe,
y el síntoma (filtros registrados, `wMid/wPid = 0xFFFF`, fallo al crear el flujo) es compatible con un driver que
camina el mapa de jacks con ese campo. Lo que esta fase agrega es que la afirmación «es la única» ahora la produce una
herramienta, no una lectura a mano, y que el resto de las reglas —incluida la dirección de los jacks empotrados y el
grafo completo— **pasan**. Confirmarlo sigue pidiendo una imagen nueva en la unidad, y este proyecto no escribe su
flash.

### 14.4 La ruta alternativa, en el árbol y sin pedirle nada al propietario

`tools/fm1_winusb.py` habla EP1 por WinUSB y no pasa por `wdmaud`. Lo que faltaba era que la atadura fuera
reproducible y que el fallo de un camino no bloqueara la lectura:

```
python3 tools/fm1_winusb.py --read-crash          # --via auto: WinUSB primero, el puerto MIDI después
python3 tools/fm1_winusb.py --via midi --read-crash
python3 tools/fm1_winusb.py --bind --dry-run      # imprime el comando, no cambia nada
python3 tools/fm1_winusb.py --bind                # tools/winusb/fm1winusb.inf (pide administrador)
python3 tools/fm1_winusb.py --unbind              # tools/winusb/rollback.ps1: vuelve usbaudio
```

- `tools/winusb/fm1winusb.inf` matchea **solo** `USB\VID_1209&PID_0001&MI_00` y pide el servicio `WINUSB.NT` que
  Windows ya trae; no toca otro dispositivo ni otra interfaz de la unidad.
- `tools/winusb/rollback.ps1` borra **solo** el paquete que ese INF agregó, reescanea y muestra qué servicio quedó.
- `--via auto` es el valor por defecto: si WinUSB no puede abrir, prueba el puerto MIDI; si el puerto no existe o
  devuelve 7, lo dice con su código (2) y nombra la otra ruta. El JSON guarda `source` con el camino que respondió.
- Ninguna de las dos rutas escribe en la unidad: `0x14` copia el struct de `.noinit`.

Lo medido hoy en esta PC: la unidad **no está presente en el bus**, así que `--list` responde «no USB device interface
for VID 1209 / PID 0001 is present» (WinUSB) y «no MIDI device matching 'Felucca'» (MIDI), con código 1 y 2. Eso es
el estado del enlace, no una prueba de la ruta: la ruta queda lista y probada en su manejo de estados, y la lectura
del registro sigue **bloqueada** hasta que la unidad vuelva a enumerar.
