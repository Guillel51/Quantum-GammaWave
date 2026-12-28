# INCIDENTE P0 — el FM-1 no arranca tras v3.5.79 (2026-12-26)

Clases de evidencia: `[FÍSICO]` lectura del puerto USB de este PC con la unidad enchufada; `[HOST]` tests en este
equipo; `[ELF]`/`[CI]` el build de CI; `[UNIDAD]` lectura sobre la unidad — **no hubo ninguna**.

## 1. Estado físico medido ahora mismo `[FÍSICO]`

- `python3 tools/fm1_winusb.py --list` → «no USB device interface for VID 1209 / PID 0001 is present».
- Inventario USB del PC (`Get-PnpDevice`): solo aparecen el lector de tarjetas Realtek `0BDA:5803`, su interfaz
  `MI_00`, un adaptador Bluetooth `0BDA:C821` y el concentrador raíz. **Ningún dispositivo en error**, ningún
  «dispositivo desconocido», ningún `VID_1209`, ningún `WL82 UBOOT1.00`.

Conclusión de esta lectura, y nada más: **la unidad no se está presentando al bus USB en este momento**. Eso es
compatible con tres cosas distintas y esta fase no puede separarlas sin el propietario delante: la unidad está
apagada; está alimentada pero se paró antes de `usb_start()` (el USB se levanta en `fm1_main`, después del splash);
o está en un modo que no enumera. No es prueba de que el chip esté muerto.

Lo que **sí** queda demostrado es lo que el síntoma descrito produce en el código: ver §2.

## 2. El mecanismo que convierte «un reinicio» en «no prende más» `[HOST]`

`firmware/src/main.c`, `fm1_cstart()`: el guardián de arranque deja `bootguard.pending = 1` al empezar y solo lo
limpia el bucle principal cuando `fm1_ms > 30000`. Cualquier arranque que muera antes de esos 30 s deja el testigo
puesto; el arranque siguiente lo cuenta (`failed++`) y, al segundo, el firmware llamaba a `fm1_enter_uboot()`:

```c
if (bootguard.failed >= 2u) { bootguard.failed = 0; bootguard.pending = 0; fm1_enter_uboot(); }
```

`fm1_enter_uboot()` (`hal/fm1_sys.h`) escribe `usb_update_mode` en `0x01C7FD80` y pide un reset del núcleo. En ese
punto del arranque **el LCD no se ha inicializado**: no hay panel, no hay backlight, no hay splash. El resultado es
exactamente el síntoma del propietario: se ve el splash de la vuelta anterior, la unidad se reinicia, y después
«no prende» — pantalla negra, sin imagen, esperando a M-Flasher o a un unbricker por USB.

Y había un segundo defecto, el que hacía inevitable el segundo fallo: el primer arranque fallido **no cambiaba
nada**. Volvía a leer la misma sesión guardada (`autosave_boot`) y la dibujaba con el mismo código que acababa de
caer. Si el estado restaurado es lo que rompe, dos fallos seguidos están garantizados.

## 3. Lo que cambia en v3.5.82

`firmware/src/bootguard.h` (nuevo, sin registros) y su uso en `fm1_cstart()`:

| vuelta | antes | ahora |
|---|---|---|
| anterior limpia | sigue | sigue: `BG_GO` |
| **1er fallo** | sigue igual, con la sesión que falló | **`BG_SAFE`**: sin restaurar sesión, sin segundo núcleo |
| **2º fallo seguido** | UBOOT con la pantalla negra | UBOOT igual (es la única vía de escritura de M-Flasher) |
| tras UBOOT | contador a 0 | contador a 0 (no queda enclavado) |

- `fm1_cstart()`: la decisión se toma **después** del borrado de `.bss`, porque su respuesta vive en `.bss`
  (`boot_safe`); antes se borraba.
- `autosave_boot(boot_clean && !boot_safe)` en sus dos llamadas: un arranque seguro no vuelve a leer el estado que
  falló. Es la diferencia entre un bucle y un arranque.
- `fm1_mc_start()` no se llama en un arranque seguro: un segundo núcleo no es prioritario cuando el primero aún no
  demostró que aguanta 30 s.
- La señal es que la unidad está arriba, con sus valores por defecto y sin la sesión que falló. El aviso `SAFE BOOT`
  que anunciaba esto se quitó en el mismo commit: su texto y su llamada ponían `voice + mod` 8 B por encima de un cap
  que no admite `--allow-growth`, y el arranque seguro ya es la diferencia que se ve.

Medido `[HOST]`: `tests/bootguard_test.c` conduce la secuencia completa (112 comprobaciones, 0 fallos): arranque
limpio, primer fallo → SAFE, segundo → UBOOT, contador limpio al entrar en UBOOT, vuelta a la normalidad tras
recuperar, y 100 fallos seguidos alternando SAFE/UBOOT sin desbordar ni enclavar. Registrado en `tests/run_tests.sh`.
`audio_supervisor_test.py`, `crash_stability_test.py`, `boot_order_test.py`, `install_test.py` y `ui_test` verdes.

## 4. La causa del primer fallo: qué se sabe y qué no

**No está identificada todavía**, y esta fase no la inventa. Lo que sí está delimitado por evidencia del árbol:

- La última versión con paquete publicado antes de esta es **v3.5.72** (`site/firmware/versions.json` lista 3.5.79,
  3.5.72, 3.5.70…): **v3.5.73 a v3.5.78 nunca se publicaron**. Por lo tanto v3.5.79 es la primera release que
  lleva, juntos, el supervisor de audio (v3.5.73/76/77/78), el descriptor USB MIDI corregido (v3.5.74), el registro
  de cuelgue de 96 B (v3.5.75) y el arreglo de la lectura de flash dentro del render (v3.5.79).
- Las versiones físicamente probadas por el propietario: **solo v3.5.72 con seguridad**. Cualquier afirmación sobre
  v3.5.73–78 arrancando es una suposición y no se hace.
- El supervisor de audio **no puede disparar antes de `timer5_start()`**, que ocurre después de `audio_init()` y del
  primer medio bloque renderizado; con la unidad en marcha `felucca_dbg.halves` avanza cada 2,9 ms. Queda como
  candidato, no como culpable: para confirmarlo hace falta el registro de cuelgue de la unidad, que está en `.noinit`
  y que hoy no se puede leer por ningún canal (`MI_00` sigue en `usbaudio`).

## 5. Recuperación — procedimiento, sin escribir nada desde aquí

La unidad **no está brickeada**: un ABI que arranca y se reinicia puede volver a `usb_update_mode`, y desde ahí
M-Flasher escribe `app.bin` sobre la aplicación. La región de aplicación es de una sola imagen: **no hay rollback A/B**,
así que la recuperación es un flasheo completo del paquete, no un «volver atrás».

1. Encender la unidad con **OCT- y OCT+ mantenidos** (la combinación documentada en
   `docs/FLASH_MAP_AND_RECOVERY_FORENSICS.md` §34 y la que usa el propio firmware): fuerza el modo UBOOT por USB.
2. En el PC debe aparecer **`WL82 UBOOT1.00`**. Comprobación sin escribir nada:
   `powershell -NoProfile -Command "Get-PnpDevice -PresentOnly | Where-Object {$_.FriendlyName -match 'WL82'}"`.
3. Con el dispositivo ahí, M-Flasher (o el unbricker de la comunidad) escribe **el paquete v3.5.82** de este repositorio.
   Esa escritura la hace el propietario: **este agente nunca escribe la unidad** (AGENTS §3).
4. Tras el flasheo, el primer arranque debe mostrar el splash y llegar a HOME. Si el guardián contó un fallo, ese
   arranque es seguro: sin la sesión guardada, que es lo que la unidad no puede volver a leer todavía.
5. Apagar y encender: la sesión se restaura y el arranque es normal. Si vuelve a reiniciarse antes de 30 s **también
   en el arranque seguro**, el fallo no está en el estado guardado sino en el arranque mismo, y el segundo intento deja
   la unidad en UBOOT con el contador limpio, lista para otro paquete.

Si la unidad **no aparece como `WL82 UBOOT1.00`** con OCT-/OCT+ mantenidos y tampoco como `VID_1209`: entonces el
bloqueo es anterior al USB (alimentación, cable, o el propio SoC) y hay que decirlo así, no llamarlo firmware.

## 6. Pendiente que pasa a la fase siguiente

1. Confirmar el estado de la unidad con el propietario delante: encendida, con cable de datos, y qué dice el panel.
2. Si enumera como `WL82 UBOOT1.00`: paquete v3.5.82 y flasheo por el propietario; después, lectura de `crash` por
   consola para cerrar la causa del primer fallo.
3. Si vuelve a arrancar y falla: v3.5.82 ya arranca en seguro en vez de irse a UBOOT; con la unidad viva se puede leer
   el registro y hacer la bisección real entre v3.5.72 y v3.5.79.
4. Sin canal de lectura sigue sin poder medirse el audio: eso continúa bloqueado y no se declara.

## 7. Los números del build que cierra esta fase `[CI]`

`target build` de `0d6c57ab`, verde:

- imagen **581 028 / 584 306 B** (3 278 libres en la ventana de la app).
- `ui (the rest)` 132 864 / 132 890 (+26); `graph (the pages)` 116 986 / 117 020 (+34);
  `graph + sequencer` 66 824 / 67 200 (+376); **`core + unattributed` 60 686 / 60 700 (+14)**;
  `engines` 28 268 / 28 300 (+32); `fx + slicer` 26 342 / 26 500 (+158); `storage + ota` 19 592 / 19 600 (+8);
  **`voice + mod` 15 366 / 15 400 (+34)**; `usb + midi` 4 142 / 4 204 (+62); `libc` 330 / 334 (+4).
- Ningún módulo por encima de su tope y **ningún tope movido**.

El camino hasta ese verde, con sus medidas, porque dos de los rojos no eran del arranque:

1. `ca45891d`: `voice + mod` 15 408 / 15 400 (−8). El aviso `SAFE BOOT` tenía la culpa de 28 B de la imagen; se quitó.
   (2026-12-28, v3.6.10) El aviso volvió: la re-basada de topes de v3.6.9 dejó `voice + mod` con 202 B libres y sus 28 B entran con margen. Ver `CHANGELOG.md` v3.6.10.
2. `1499a848`: imagen 581 076; `voice + mod` seguía en 15 408. El texto no era la causa del módulo.
3. `cc5708b6`: **`% NENGINES` fuera de tres sitios de `voice.c`** (`trk_trans`, `eng_kit`, `engine_block`):
   `t->engine` ya está validado donde se escribe, así que un compare y un select dan la misma garantía y no gastan la
   unidad de división del pi32v2 (~9 ciclos) en cada pista y en cada bloque. `voice + mod` 15 408 → 15 366 (−42).
   El mismo build subió `core + unattributed` a 60 714 (−14 sobre el tope): la decisión del guardián movía las
   decisiones de inlining de `-Oz`, y eso es ruido del compilador, no código nuevo.
4. `1690315f`: `bg_step` escribe el testigo que queda; `core + unattributed` 60 716.
5. `0d6c57ab`: el arranque seguro lleva su marca en `boot_clean` (un término en `boot_leds`, no dos pruebas más en
   cada lector). `core + unattributed` 60 686 / 60 700.

`[HOST]` `ui_test` completo: `ui: all passed`. `[HOST]` `tests/bootguard_test.c`: 112 comprobaciones, 0 fallos.
El `host tests` de CI de `0d6c57ab` seguía en curso al cerrar este documento: no se declara su resultado.
