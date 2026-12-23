# FASE 1 — cierre verificado: build, capturas historicas y ventanas XIP

Fecha: 2026-12-23. Este documento no abre una lista de problemas. Cierra lo que la Fase 1
pidio con evidencia medida y deja escrito lo que falta.

Clases de evidencia: `[ELF]` (artefacto de CI de un commit exacto), `[HOST]` (test ejecutado en este
equipo), `[CI]` (workflow de GitHub). **No hubo unidad FM-1.** Nada de este documento afirma
comportamiento en hardware.

## 1. El build de v3.5.46 estaba roto y ya no lo esta

`firmware/src/storage.c` incluyo `<string.h>` para `memcpy()`. El toolchain pi32v2 no tiene esa
cabecera: `fatal error: 'string.h' file not found`. El arbol ya no la incluye; `st_load` copia con un
lazo portable y el comentario del archivo explica por que no se usa `memcpy` (la libc del arbol no lo
declara y `__builtin_memcpy` puede emitir una llamada a un simbolo que no existe).

`[CI]` commit `82b88bfd` (HEAD de `main`): `coherence` verde, **`target build` verde** (el gate de
modulos necesito `--allow-growth "storage + ota=8"`, declarado y medido en ese mismo commit),
`host tests` y `release package` en curso al escribir esto.

## 2. Las dos capturas historicas, decodificadas con el ELF exacto de su version

Las capturas anteriores se decodificaron contra el ELF de **otra** version. Eso no es valido y este
trabajo lo corrige: se construyo el ELF del commit exacto de cada version en CI (`workflow_dispatch`
sobre una rama de diagnostico) y se resolvio cada direccion contra ese artefacto.

| Caso | Version | Commit del ELF | Artefacto | PC crudo | PC sin bit 23 | Simbolo |
|---|---|---|---|---|---|---|
| A (#113) | v3.4.64 | `7abe79b2` | run 51256910445 | `0x02858E04` | `0x02058E04` | **`draw_graph+0x200`** |
| A | v3.4.64 | `7abe79b2` | run 51256910445 | RETS `0x0204108E` | — | **`graph_h+0x6`** |
| B (v3.5.5) | v3.5.5 | `f26c1e59` | run 51256914616 | `0x02872F24` | `0x02072F24` | **`isr_timer5+0x2`** |
| B | v3.5.5 | `f26c1e59` | run 51256914616 | RETS `0x020015E0` | — | **`cv_blit+0xEC`** |

Instruccion en cada PC (`felucca.dis` del artefacto):

- Caso A, `0x02058E04`: `82 22  [sp+8] = r2` — una escritura en el marco de `draw_graph`.
- Caso B, `0x02072F24`: `60 04  [--sp] = {r3-r0}` — el **segundo** byte de la entrada de
  `isr_timer5`; la instruccion `+0` es `e9 04  [--sp] = {psr, rets, reti}`.

### Lo que esto demuestra

1. **El bit 23 lo pone el marco de excepcion, no el firmware.** Ninguna ruta del arbol escribe
   `0x800000` en un PC. Al quitarlo, cada PC cae exactamente sobre una frontera de instruccion en la
   imagen de **su** version: `isr_timer5+2` y `draw_graph+0x200`. Dos punteros malos independientes no
   aterrizarian los dos en instrucciones validas.
2. **El caso B es la ventana XIP sin mascara dentro de la ISR del temporizador.** El PC cae en la
   entrada de `isr_timer5`, que vive en XIP (`.text`): el tick de 10 kHz entro mientras `SFC_CON`
   estaba a cero y el CPU no pudo buscar la segunda instruccion del manejador. El RETS
   (`cv_blit+0xEC`) dice quien estaba dibujando: el bucle principal, dentro de un frame. La causa era
   `ota_jedec()` sin `irq_save` — corregido en v3.5.6, y hoy `tests/xip_off_test.py` exige la mascara
   en los cinco puntos de entrada del SFC.
3. **El caso A es `draw_graph`, en la pagina PROJECT.** La version anterior de este analisis dio
   `draw_graph+0xd8` contra el ELF de v3.5.13; con el ELF de v3.4.64 el desplazamiento es `+0x200`.
   La conclusion no cambia (la lectura del banco de proyectos dentro del frame, corregida en v3.5.13
   con `graph_bank_refresh()`), pero el numero que circulaba era de otra imagen.

## 3. Lo que se comprobo en este equipo `[HOST]`

Sobre `82b88bfd`, con `tests/run_tests.sh`:

- `xip_off_test.py`: las cinco entradas del SFC (`fl_jedec_ram`, `fl_status_ram`, `fl_read_ram`,
  `fl_erase4k_ram`, `fl_prog_ram`) y sus envoltorios `st_read`, `st_erase`, `fl_write`, `ota_jedec`,
  `ota_rawread` se llaman con interrupciones enmascaradas; 0 llamadas sin mascara.
- `ram_fault_test.py`: los stubs, el manejador y el registro del fallo corren desde RAM; 0
  discrepancias.
- `render_flash_test.py`: ninguna funcion de dibujo alcanza el flash ni `proj_scratch`;
  `graph_bank_refresh()` es la unica lectura del banco.
- `crash_stability_test.py`, `crash_record_test.c`, `boot_order_test.py`, `irq_guard_test.py`.

Orden de arranque comprobado en `firmware/src/main.c`: `lcd_init(T_BG)` (que enciende la luz de
fondo tras el primer frame completo) ocurre **antes** del bloque que muestra el informe de un fallo
anterior o de un reinicio por watchdog; el informe se dibuja antes del primer `splash_step()` y antes
de `felucca_init()`, asi que ni el splash ni la UI pueden taparlo.

## 4. Lo que sigue abierto (no se declara hecho)

1. **Ninguna prueba fisica.** Sin FM-1 no hay soak de 2 h, ni captura nueva, ni verificacion de que
   el reinicio aleatorio en reposo desaparecio. La Fase 2 no se puede cerrar sin eso.
2. **`isr_timer5` sigue en XIP.** Su entrada se busca en flash. La proteccion es la mascara de
   interrupciones de cada ventana del SFC, que el test exige punto por punto; el dia que una ventana
   nueva no la tome, el caso B vuelve. Un endurecimiento posible (stub de entrada en RAM) no se hizo
   porque no hay margen medido para el en esta fase (`.ram_text` esta al tope).
3. **Fase 2** (heartbeats de entrada, soak en host, mapa de tareas) y **Fase 3** (segunda pagina del
   informe, consola `crash` completa, icono de bateria en carga, release sincronizado) siguen
   pendientes.
