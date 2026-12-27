# FASE 3/10 — Qué firmware corre la unidad, y qué era el bloque de 96 B

Fecha: 2026-12-26, unidad conectada (MIDI `Felucca`). Sólo lectura: ningún comando escribió flash ni RAM.

## 1. 0x11 sí responde: faltaba el cuerpo vacío

`ota_service` contesta al handshake sólo cuando la trama decodificada mide **exactamente 7 bytes**, es decir la
cabecera sin carga útil (`d == 7u`, `ota.c`). Todas las pruebas anteriores le pusieron el cuerpo habitual
`ver+nonce+crc16` (7 bytes más), que el firmware lee como otra cosa y descarta. Con el cuerpo vacío:

```
0x11 -> 27 B  "FM-1_965"
```

Eso da el **modelo**, no la versión. Y hay un segundo hecho, medido tres veces: **después de contestar el handshake,
la unidad deja de contestar** — 0x11, 0x12 y 0x15 quedaron sin respuesta hasta que el vigilante la reinició. Por eso
`tools/fm1_probe.py` manda 0x12 y 0x15 primero y el 0x11 al final, y lo dice en el código.

## 2. El bloque de 96 B: la captura estaba rota, no era otro build

La lectura de las 21:41Z devolvió un registro **completo** y ése cierra con el layout de HEAD **sin una sola queja**
(`tools/fm1_layouts.py`, que prueba las disposiciones históricas de `fm1_crash_t` contra la captura):

```
0x14 ok, record 96 B
  magic  CRSH      count 1        vec 0xFFFFFFFF (cuelgue, sin vector)
  pc/rets/sp/usp   0              psr 0
  nested 0x00000012               = FM1_CR_FULL | FM1_CR_INFLASH
  stage  5 (DRAW)                 page 0        reset 4 (WATCHDOG)
  uptime_ms 884                   = frames del loop de la corrida que murió
  etm  [0]=23 776 ms (loop_ms)  [1]=37 005 mitades  [2]=37 006 mitades  [3]=0
  icfg 0x00000C00                 = wdt_con 0x0C en los bits 8..15
```

Auditoría de `fm1_layouts.py` sobre las 24 palabras: **FITS 7fef1b44 (el layout de HEAD), 0 quejas**. La captura
anterior (20:24Z) tenía `nested` **sin** `FM1_CR_FULL` y `DBG1` en `etm[3]`: era una **captura rota** — el escritor
pone FULL como último store, así que las palabras posteriores a `nested` no son de ese incidente, son lo que `.noinit`
tenía (entre ellas la magia de `felucca_dbg`, del build anterior). Corrijo lo que dije en la fase 1: **no** hay un
firmware distinto, hay una captura incompleta y un registro completo.

Con esto el build que corre la unidad queda acotado sin la versión: layout de HEAD (`usp`, `gx`) y registro de 96 B,
es decir **v3.5.75 o posterior, hasta v3.5.94**.

## 3. El `/XIP` de la captura es la marca de la fase 2, no una ventana abierta

`stage 5` es DRAW. En ese paso el loop no hace ninguna llamada a flash (la lectura del banco va en el paso 3). El bit
`FM1_CR_INFLASH` de esta captura lo puso **el sondeo de identidad del propio arranque** (`flash_identify`), que hasta
el arreglo de la fase 2 no restauraba la marca. Es la confirmación física del defecto: una corrida que murió dibujando
quedó marcada como si hubiera muerto con XIP apagado.

## 4. Disección del cuelgue que sí está registrado

- `vec 0xFFFFFFFF`: no hubo vector. Fue reinicio por vigilante.
- `loop_ms` 23 776 ms y `uptime` 884 frames: el loop latió 23,8 s desde el arranque.
- `etm[1]`/`etm[2]`: 37 005 y 37 006 mitades → **AUD+1**, por debajo del umbral 64 → loop y audio se detuvieron
  juntos (parada del chip entero, no del audio solo).
- `stage 5`, `page 0`: la última miga es DRAW.

La secuencia observada hoy encaja con un disparador concreto pero **no está demostrada**: el handshake 0x11 se
contestó, la unidad quedó muda, y el registro que apareció después es de una corrida que murió en DRAW. Puede ser el
envío de la identidad (15 paquetes SysEx) atascando el camino de salida dentro del frame, y puede ser coincidencia.
Para demostrarlo hace falta un registro de esa corrida con la etapa que estaba corriendo el loop en el instante del
0x11, y eso ya lo da esta captura: DRAW.

## 5. Camino de sólo lectura para la versión: 0x15

No existía. Está implementado en `firmware/src/ota.c` (`ota_qry_crash(0x15)`, sólo bajo `FELUCCA_OTA_CRASH`, sólo
lectura). Su primera versión (`e0d0b35a`, rama `wip/x15`) medía `core + unattributed` en **60 840 / 60 700**, 140 B
sobre el tope, porque el manejador va inlineado en el despachador que vive en ese módulo. La **FASE 4/10** lo metió sin
mover el tope: comparte encabezado, nonce, crc y envío con 0x14 y cuesta **8 B** (60 686 → 60 694). Ver
`docs/FASE4_10_X15_2026-12-27.md`. El formato:

```
0x15 body: ver(1) nonce(4) crc16(2)
0x15 reply: ver, st, nonce(4), width(4), "vX.Y.Z", crc16(2)
```

`width` es `sizeof(fm1_crash_t)` del mismo build que manda el 0x14: es el dato que resuelve una disposición sin
adivinar. La unidad de hoy no lo contesta (su build es anterior al comando) y la herramienta lo dice así —"la versión
es desconocida, no 0"— en vez de inventarla.

Herramientas nuevas o extendidas, todas de sólo lectura:

- `tools/fm1_probe.py`: `hello()` (0x11 con cuerpo vacío), `version()` (0x15) y un CLI que pregunta identidad, NOR y
  versión, en el orden que no se atasca.
- `tools/fm1_layouts.py`: prueba una captura 0x14 contra **todas** las disposiciones de `fm1_crash.h` en la historia
  de git y dice cuál cierra, con las quejas de cada una. Si el registro no lleva FULL, juzga sólo el prefijo que la
  captura puede avalar.

## 6. Pruebas (host)

- `tests/crash_tool_layout_test.py`: 23 comprobaciones, verdes. Incluye la captura completa de la unidad (sin aviso de
  layout, cuelgue sin vector, familia "ventana de flash"), las dos capturas rotas (avisadas) y las ocho clases.
- `tests/flash_marks_test.py`: verde.
- `tools/fm1_layouts.py` sobre las tres capturas guardadas: la completa cierra en HEAD con 0 quejas; las rotas no
  cierran en ninguna disposición, y el script imprime por qué.

## 7. Pendientes

1. ~~Los 140 B de 0x15 en `core + unattributed`~~ **cerrado en la FASE 4/10**: el comando cuesta 8 B y la ventana
   quedó en 60 694 / 60 700 (medido en el ELF AC791N de `783c0d4a`).
2. Versión exacta: sale del 0x15 cuando la unidad corra un build que lo tenga; hoy está acotada a v3.5.75..v3.5.95.
3. Publicar (§10) desde `main`: v3.5.96.
