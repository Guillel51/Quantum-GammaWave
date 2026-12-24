# El registro de crasheo, guardado en flash (2026-12-24)

## 1. El problema

El registro (`fm1_crash_t`, 92 B) vive en `.noinit` (`firmware/hal/fm1_crash.h`). Esa ventana sobrevive a un
reset, pero **está exacta**: 15 696 de 15 696 B, termina en `0x01C7FD50` donde empiezan las colas del arranque.
Un corte de alimentación borra la RAM y con ella el registro: la unidad vuelve a arrancar sin decir qué pasó.

## 2. Dónde se guarda ahora

`firmware/src/crash_flash.c` lo guarda en la capa de almacenamiento que ya existía (`storage.c`): el objeto nuevo
`OBJ_CRASH`, con sus **dos copias A/B en 0xE3000 y 0xE4000** (dos sectores de 4 KiB), registro de commit de
256 B **escrito al final**, CRC-32 del contenido, número de secuencia y relectura de verificación. Un corte en
medio de una escritura deja la otra copia intacta; un corte en medio de un borrado deja el otro sector intacto.
Es la propiedad para la que la capa está construida y la que ya prueban `storage_test` y `storage_cut_test`.

**Por qué esas dos direcciones.** El mapa de QG está lleno: `[0x97000, 0xE0000)` son los 40 objetos del store
(proyectos, canciones, índice, reel, presets de usuario), `0xE5000/0xE6000` el autoguardado, `0xE7000` el banco de
voces FM6, `0xFC000..0xFE000` los ajustes y el banco FM6, y de `0xE8000` para arriba manda el firmware de fábrica,
que QG nunca escribe. La única pareja libre es la **ventana de actualización** `FL_OTA_LO..FL_OTA_HI`
(`0xE0000..0xE4FFF`, `fm1_flash.h`), que QG ya usa para preparar el loader de una actualización. La consecuencia
está dicha: **una actualización borra el registro**, que es correcto, porque también reemplaza el firmware.

## 3. Cuándo se escribe, y por qué no en el manejador de fallos

El manejador corre desde XIP y un borrado o una programación apagan XIP durante milisegundos: ningún camino de
fallo puede tocar la flash, y `tests/isr_flash_test.py` es la regla que lo mantiene así. Por eso la llamada vive
en `fm1_main()`, **una vez por arranque**, después de que el bloque del reset por watchdog haya armado su registro
y antes de que se decidan las páginas rojas:

- si `.noinit` tiene un registro, se compara palabra por palabra con el de la flash y, si es otro incidente, se
  escribe (una escritura por incidente, no por arranque);
- si `.noinit` está vacío (corte de alimentación), el registro de la flash **vuelve a la RAM** antes de que
  `cr_boot_show()`, el camino del cuelgue y el comando `crash` lo lean, así que las dos páginas rojas y la consola
  muestran lo mismo que tras un reset.

## 4. Qué se probó, y qué no

Ejecutado en **host x86, contra el simulador de NOR del repositorio** (`tests/crash_flash_test.c`, 10
comprobaciones, 0 fallas): un arranque limpio no inventa registro ni escribe sector; el registro de `.noinit`
llega a la pareja A/B; un corte de alimentación lo recupera palabra por palabra y suma la incidencia; un registro
que ya está en la flash no se reescribe; un segundo incidente sobrevive y el primero no; un corte en medio de una
escritura conserva el registro anterior; un borrado que falla no lo pierde; un contenido corrupto se rechaza en vez
de decodificarse; y una parte protegida contra escritura falla la escritura y conserva lo anterior.

También se ejecutaron y pasan: `storage_test` (con el objeto nuevo), `storage_cut_test` (**41 objetos, 164
cortes**), `isr_flash_test`, `render_flash_test`, `crash_stability_test`, `boot_order_test`, `ram_fault_test`,
`no_self_call_test`, y la compilación de `firmware/src/felucca.c` con clang de host (`-fsyntax-only`).

**No probado, y se dice:** el comportamiento de una parte física (P25Q80H, UC25HQ80), el tiempo real de borrado y
programación de esas dos direcciones, y el cruce con una actualización real. La FM-1 del dueño **nunca** se
escribe: esta función no se ejecutó en ninguna unidad. Tampoco hay medición de tamaño AC791N en este host: el
costo en XIP lo da `target build`.

## 5. El emulador también lo tiene

`web/emu/felucca_web.c` arma su propia unidad y no incluía el módulo: el job WASM de `bba8c4b5` falló con
`call to undeclared function 'crash_flash_boot'` y `undefined reference` en `native_check`. Ya está incluido, así
que el emulador (que tiene `FELUCCA_FLASH 1` y una NOR de 1 MiB detrás de los hooks de `storage.c`) guarda y
recupera el registro igual que la unidad. En el run siguiente el job del emulador ya no falla al compilar: falla
en el control que pide el paquete `.fwsc`, que es el bloqueo de XIP de siempre.

## 6. Costo

Dos sectores de flash (8 KiB de la ventana de actualización) y el código de este módulo: **+320 B de XIP**, medidos
en el enlace AC791N del run `51589262351` (commit `95344af3`), que pasó de `overflowed by 1606 bytes` a
`overflowed by 1926`. El árbol ya estaba por encima de XIP antes de este cambio (ver
`docs/FASE_RECURSOS_2026-12-24.md` §9): la release sigue bloqueada por ese motivo y no por este registro.
