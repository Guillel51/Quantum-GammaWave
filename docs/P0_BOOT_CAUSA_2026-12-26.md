# P0 — por qué el FM-1 no volvía a encender, y qué se corrigió (2026-12-26)

Clases: `[FÍSICO]` puerto USB de este PC con la unidad enchufada; `[CI]` workflows de este repositorio;
`[HOST]` tests en este equipo; `[UNIDAD]` lectura sobre la unidad — **no hubo ninguna, la unidad no se presenta al bus**.

## 1. Estado físico medido, dos veces en este turno `[FÍSICO]`

- `python3 tools/fm1_winusb.py --list` → «no USB device interface for VID 1209 / PID 0001 is present».
- Inventario USB del PC: lector de tarjetas `0BDA:5803` (+ su `MI_00`), Bluetooth `0BDA:C821` y el hub raíz.
  **Ningún dispositivo en error, ningún `VID_1209`, ningún `WL82 UBOOT1.00`.**

Una unidad que no enumera no entrega JEDEC, ni registro de cuelgue, ni tiempos. Nada de lo que sigue se presenta
como medido en la unidad.

## 2. Causa raíz del bucle de arranque, demostrada en el código `[CI]`/`[HOST]`

Dos defectos se sumaban, y los dos están en `main.c`:

1. **El guardián de arranque convertía un fallo repetido en una pantalla negra.**
   `fm1_cstart` deja `bootguard.pending = 1`; solo el bucle principal lo limpia pasados 30 s. Cualquier arranque que
   muera antes cuenta como fallo, y al segundo seguido se llamaba a `fm1_enter_uboot()` **antes de inicializar el
   LCD**: escribe `usb_update_mode` y resetea. Resultado: splash, reinicio, unidad oscura esperando a M-Flasher.
2. **El primer arranque fallido no cambiaba nada.** Volvía a leer la misma sesión guardada (`autosave_boot`) y la
   dibujaba con el mismo código que acababa de caer, así que el segundo fallo era seguro.

Y había un tercero, el que podía provocar el primer fallo **sin ningún defecto del audio**:

3. **El supervisor de audio juzgaba el propio bring-up.** El arranque enciende ALNK0 en `audio_init` y arma TIMER5
   unas etapas después; desde el primer tick del temporizador, el detector miraba «periférico encendido y el contador
   sin moverse» y, si el primer medio bloque no llegaba en 0,5 s (una lectura de flash que retiene la ISR, un DAC
   asentándose), pedía un **reset del núcleo**. Ese reset es `SOFT`, deja el testigo de fallo y alimenta el bucle del
   punto 1. Un solo arranque lento se convertía en un bucle.

## 3. Lo que cambia (v3.5.82 → v3.5.84, commits `ca45891d` … `c2491e91`)

| cambio | archivo | por qué |
|---|---|---|
| `bg_step()` y **arranque seguro** tras un fallo | `firmware/src/bootguard.h`, `main.c` | el primer fallo ya no reintenta la sesión que falló: sin restaurar, sin segundo núcleo; el contador se limpia al entrar en UBOOT, así que la unidad no queda enclavada |
| `bg_step` escribe el testigo que queda | `bootguard.h` | `pending` se decide en un solo sitio, no en tres sentencias del arranque |
| **`armed` en el supervisor** | `hal/fm1_audio_sup.h`, `main.c` | el detector no juzga el bring-up: se arma con `felucca_dbg.ui_frames != 0u`, el contador que solo escribe el bucle principal. Un atasco **después** se sigue detectando y sigue reiniciando |
| `% NENGINES` fuera de tres sitios de `voice.c` | `voice.c` | el índice del motor vivo ya está validado donde se escribe: compare y select en vez de la unidad de división del pi32v2 (~9 ciclos) por pista y por bloque. `voice + mod` 15 408 → **15 366** |

Retirado en el mismo turno, con su medida: un rastro de trece etapas de arranque (`boot_stage()`, códigos 20..32 en
`felucca_dbg.stage`) que dejaba el informe diciendo **BOOT** en vez de la etapa anterior. El `target build` de
`02f1814c` lo midió: `core + unattributed` 60 834 / 60 700 (−134) y `graph (the pages)` −6. Ese módulo tiene **14 B**
libres; el rastro necesita 134 y la fase prohíbe tocar topes. Queda documentado como pendiente con su número: la
primera etapa del arranque que se pueda marcar sin gastar bytes hay que marcarla ahí.

## 4. Márgenes del build que cierra el turno `[CI]` — `c2491e91`

- imagen **581 028 / 584 306 B** (3 278 libres), igual que el build verde de antes de la fase.
- `ui (the rest)` 132 864 / 132 890 (+26); `graph (the pages)` 116 986 / 117 020 (+34);
  `graph + sequencer` 66 824 / 67 200 (+376); **`core + unattributed` 60 690 / 60 700 (+10)**;
  `engines` 28 268 / 28 300 (+32); `fx + slicer` 26 342 / 26 500 (+158); `storage + ota` 19 592 / 19 600 (+8);
  **`voice + mod` 15 366 / 15 400 (+34)**; `usb + midi` 4 142 / 4 204 (+62); `libc` 330 / 334 (+4).
- Pila: usuario `0x01C76900–0x01C7A000` (8 960 B), supervisor `0x01C7A100–0x01C7C000` (7 936 B), con guardas de
  256 B en `0x01C76800` y `0x01C7A000` (`firmware/app.ld`). No se movieron.
- **Ningún tope, piso, reserva ni flag movido.**

## 5. Crasheos históricos, reverificados y no cerrados

- **#113 (v3.4.64)**: `PC 0x02058E04` = `draw_graph+0x200`; `RETS 0x0204108E` = `graph_h+0x6`. `graph_h()` es una
  línea (`large_kind() == LK_TALL ? LG_H_GRAPH : H_GRAPH`), así que ese rets es el que quedó de su llamada interna y
  **no** dice que el fallo estuviera en `graph_h`: el fallo fue en `draw_graph`. `SP 0x01C7BFFC` es `_sstack_top - 4`,
  el marco del handler, no el de la función interrumpida.
  **Hipótesis (no demostrada)**: el fallo llegó con `usp` en la pila de supervisor — es decir, dentro de una ISR, o
  dentro del propio handler — y la familia a mirar es profundidad de la pila de supervisor con TIMER5 anidada en
  ALNK0, no el grafo. Para confirmarlo hace falta el registro de la unidad (`usp`, `dbg`, `emu`), que hoy no se puede
  leer por ningún canal.
- **v3.5.5 (PAGE 33)**: no se reverificó en este turno. Queda abierto con la misma familia como sospecha.

## 6. Reinicios sin pantalla roja

Los caminos que no pasan por el handler son: watchdog (8 s, `0x0D`), reset del núcleo pedido por software
(`fm1_reset_now()`, `fm1_reboot()`, `fm1_enter_uboot()`, `fm1_enter_update()`), reset por alimentación (bits VDDIO /
VCM / 1V2 en `P3_RST`) y una excepción **antes** de `fm1_irq_init()`, que en `fm1_cstart` son las primeras instrucciones.
Los cuatro primeros ya escriben registro (`CR_RST_AMBIENT` + la marca `FM1_CR_STALL`); el último no tiene evidencia
posible, y es la razón por la que el rastro de etapas era la pieza que faltaba. Está retirado por bytes, no por idea.

## 7. Sin validar, y por qué

1. **Arranque físico**: la unidad no está en el bus. No hay arranque probado, ni ciclos de encendido, ni soak de 3 h.
2. **Causa del primer fallo de v3.5.79**: el supervisor ya no puede producirla durante el bring-up; si el primer fallo
   era otra cosa (una excepción en el render, la pila, el flash), sigue sin demostrarse.
3. **Crasheos espontáneos**: sin unidad no hay registro; lo único que se hizo fue quitarles el camino que los
   convertía en bucle y en pantalla negra.
4. `host tests` de CI de `c2491e91` seguía en curso al cerrar este documento: no se declara su resultado.

## 8. Lo que hay que hacer cuando la unidad vuelva al bus

1. Enchufarla con cable de datos y encenderla con **OCT- y OCT+ mantenidos**: si aparece `WL82 UBOOT1.00`, está en
   modo actualización y el paquete de este commit se puede escribir con M-Flasher (esa escritura la hace el propietario).
2. Con la unidad viva: `crash` por consola y `stack` (uso real de las dos pilas) — son las dos lecturas que cierran
   #113 y la familia de reinicios silenciosos.
3. Recién entonces: soak de 3 h y `release` (§10 de AGENTS).
