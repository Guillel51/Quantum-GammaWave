# Estabilidad del FM-1 — estado al 2026-12-21

Este documento fija lo que está **demostrado**, lo que está **medido**, y lo que falta, para que la próxima
sesión continúe sin repetir ninguna investigación. Todas las afirmaciones llevan su clase de evidencia:
`[HOST]` (x86-64, este equipo), `[CI]` (runner de GitHub), `[ELF]` (desensamblado del build AC791N),
`[UNIDAD]` (FM-1 física). No hay ninguna `[UNIDAD]` en este documento: no hubo acceso a hardware.

## 1. Las dos capturas reales, decodificadas `[ELF]`

Ambas traían un PC que el informe no podía nombrar (`?`). Las dos son **una dirección XIP válida con el
bit 23 encendido**, y ninguna instrucción de la imagen ni carga del árbol escribe ese bit.

| | Caso A (v3.4.64) | Caso B (v3.5.5) |
|---|---|---|
| PC crudo | `0x02858E04` | `0x02872F24` |
| PC sin el bit 23 | `0x02058E04` = `draw_graph+0xd8` | `0x02072F24` = `isr_timer5+2` |
| RETS | `0x0204108E` (función local del compilador) | `0x020015E0` = `cv_blit+0xec` |
| SP | `0x01C7BFFC` | `0x01C7BFF0` |
| STK | 1 312 B | 1 068 B |
| VEC / CORE | 1 / 0 | 1 / 0 |

- Las dos están en la **ruta de pantalla**; una dentro de la **ISR de scan TIMER5** (10 kHz, prioridad 4,
  `main.c:90`).
- **La pila no es la causa**: 1 068 y 1 312 B de 14 080 usados.
- `crash_info.h` decodifica el bit (`cr_pc_norm`), la pantalla roja imprime la dirección de ejecución y la
  región sale como `XIP*`. El registro crudo no cambia (`cr_incident` sigue leyendo `c->pc`).
  Regresión: `tests/crash_report_test.c` con las dos direcciones reales `[HOST]`.

## 2. Defecto corregido: la ventana XIP-off `[ELF]`

`fl_enter()` limpia `SFC_CON`: dentro de una operación de flash **no hay XIP**. El tick de TIMER5 (10 kHz)
busca su primera instrucción en la imagen, así que una interrupción que caiga en esa ventana falla en el
*fetch* de entrada del handler. Eso produce exactamente la forma del caso B: `pc = isr_timer5+2`.

Encontrado por código y corregido:

- `ota_hw.c` `ota_jedec()` llamaba a `fl_jedec_ram()` **sin** `irq_save` (único punto sin máscara de los
  siete). Ahora enmascara como `st_read`, `st_erase` y `ota_rawread`.
- Nuevo `tests/xip_off_test.py`: falla si alguna llamada a `fl_*_ram` queda sin máscara en su función o en
  todos sus llamadores; se autocomprueba con la forma exacta del defecto encontrado. En `run_tests.sh` `[HOST]`.
- Ya estaban protegidos: `storage_hw.c` (`st_read`, `st_erase`), `project.c` (`persist_boot`), `ota_hw.c`
  (`ota_rawread`).

Esto **no cierra la causa raíz**: es un punto real, y su forma coincide con la captura, pero no hay
reproducción ni unidad física. No se declara resuelto.

## 3. Diagnóstico ampliado `[HOST]`

Cuando el escaneo de pila del informe no encuentra ni una dirección de código, `fm1_fault_c` guarda las
cuatro palabras crudas junto al `sp` interrumpido en los mismos cuatro slots (`etm`), sin almacenamiento
nuevo. El informe ya las imprime: el próximo incidente dirá si el retorno ya estaba corrupto antes del
fallo o si lo rechazó el filtro.

## 4. Release v3.5.6: por qué no está publicado `[CI]`

El `target build` falla en un solo presupuesto (medido en el run de `fe2a0bbd`):

```
RAMTEXT (+ reach)   3940   10416   6476   8192   FAIL  reach 8024
```

El código de RAM debe alcanzar **8 192 B** más allá del final del código XIP y alcanzaba 8 024: **168 B
cortos**. `RAMTEXT` no se puede mover sola: su ventana tiene exactamente 2 048 B libres, que es el piso de
`build.py`. Hay que liberar RAM real primero.

Ahorros aplicados (todos con suite host o fotogramas):

| Cambio | Evidencia |
|---|---|
| `tech_wtphase`: una pasada en vez de dos (sombra + trazo) | 4 fotogramas PHASE + DIST idénticos `cmp` `[HOST]` |
| `motion_has` / `motion_has_id`: un cuerpo | `motion_test` ASan+UBSan `[HOST]` |
| `fm4_level` / `fm4_outlevel`: un cuerpo | `fm4_test` 18/18 `[HOST]` |
| `fl_enter`/`fl_exit` fuera de inline: una copia en `.ram_text` | compila `[CI FELUCCA_FLASH=0]` |
| `RAMTEXT` sube 200 B (`0x01C75164`, `LEN 0x169C`) | **sin verificar en `[CI]`** |

**Lo que falta exactamente**: confirmar en el ELF de CI que `.ram_text` bajó ≥ 200 B, que `RAMTEXT` conserva
2 048 B libres y que `reach` ≥ 8 192. Si el ahorro fuese menor de 200 B, el *floor* falla: bajar el
desplazamiento de `RAMTEXT` a la mitad del ahorro medido.

## 5. CI

- El paso de toolchain del action compartido descargaba **una sola vez**: una conexión caída ponía el run
  en rojo y se leía como defecto de firmware. Ahora reintenta en cuatro esperas, como la mitad del SDK.
  Con eso, el job `FELUCCA_FLASH=0 build` pasó de rojo a **verde** `[CI]`.
- `host tests` sigue en rojo y **no se pudo leer el log** (la API dejó de responder al token de este
  equipo). No se sabe si es un fallo real o previo.

## 6. Verificación local

`NO_PACKAGE=1 ./tests/run_tests.sh` `[HOST]`: **688 comprobaciones `ok`, ninguna `FAIL`**, y se corta por un
`clang-23: error: linker command failed due to signal` al enlazar una prueba grande (límite de este equipo,
no del código). La batería completa no terminó aquí.

## 7. Pendientes concretos, en orden

1. `git push` del commit local pendiente (la credencial de este equipo expiró: `git credential fill` se
   cuelga; hay que volver a iniciar sesión con Git Credential Manager).
2. Leer el log de `host tests` de CI y arreglar lo que sea (es rojo desde `fe2a0bbd`).
3. Confirmar `reach`/`.ram_text` con el ELF del run; ajustar el desplazamiento de `RAMTEXT`.
4. Con `target build` verde: `tools/coherence_check.py`, tag `v3.5.6`, push del tag; `tag-and-publish.yml`
   construye, atesta y publica.
5. Causa raíz: la siguiente captura trae las cuatro palabras crudas de pila. Con eso se distingue retorno
   corrupto de dirección transformada. Sigue sin haber reproducción en host ni en emulador.

## Cierre de la tarde (05:55Z): qué queda demostrado y qué no

### Corregido en este tramo

- **La máscara de IRQ no contaba su anidamiento** (`firmware/hal/fm1_flash.h`). `irq_save()` devolvía 0 siempre e
  `irq_restore()` encendía siempre, así que un `irq_save` dentro de otro tiraba la máscara externa al restaurar el
  interno. Hoy no hay anidamiento en el árbol (`persist_boot` es el único llamador enmascarado y entra directo a
  las funciones del SFC), y por eso el defecto habría seguido oculto. Ahora cuenta profundidad: solo el save
  externo apaga y solo el restore externo enciende. `tests/xip_off_test.py` lo vigila (contrato textual exacto).
- **La consola imprime los dos PC** (`firmware/src/console.c`): la palabra cruda tal como la tenía el registro y,
  cuando el bit 23 está puesto, la dirección que nombra. La pantalla roja sigue mostrando la dirección.

### Auditoría XIP-off, completa

Las siete llamadas `fl_*_ram` del árbol están enmascaradas; `tests/xip_off_test.py` recorre el árbol, se
autocomprueba y ahora exige también el contrato de anidamiento. Núcleo 1: su bucle de espera vive en `.c1_text`
(RAM) y nunca vuelve a XIP; un trabajo en vuelo no puede solaparse con una operación de flash porque la ISR espera
el trabajo y, si se pierde, `fm1_mc_lost` deja al núcleo 1 detenido. Esto está verificado **por código**, no con la
unidad delante.

### Evidencia de la batería de host (esta máquina, `NO_PACKAGE=1`)

- 1 218 comprobaciones `ok`, **un solo fallo**: `UI pixels` (6 993 cambiados, **0 perdidos, 0 nuevos**).
- Los 32 `menu_viz` que faltaban en barridos anteriores eran un artefacto de correr dos barridos a la vez: el
  barrido completo de la batería dio 7 537 fotogramas y los 6 993 cambios son el header, que llevan todas las
  pantallas. `ui_pixels.py --update` con ese barrido deja `7537 frames identical`.
- El fallo de `host tests` en CI es exactamente este, y no otro.

### Por qué la lista de píxeles no se rebasó aquí

`tests/ui_baseline_test.py` exige que los papers nombren al corredor de CI ("the sidecar names the runner that drew
the frames"). Lo intenté con un `--runner` honesto y el propio test lo rechaza; aflojar esa regla sería tapar un
rojo. La re-toma tiene que salir del corredor:

    python3 tools/ui_baseline.py fetch --write --accept-mass     # necesita GH_TOKEN

### Bloqueo de publicación

Git Credential Manager ya no tiene credencial: `GIT_TERMINAL_PROMPT=0 git push` responde
`could not read Username`. Por eso el commit local `aee379f4` (máscara + consola) **no está publicado**; `main`
remoto sigue en `46463f92`, que tiene `target build`, `emulator` y `coherence` verdes.

### Orden exacto para cerrar

1. `git push` con credencial (2-3 intentos) para subir `aee379f4`.
2. `ui_baseline.py fetch --write --accept-mass` y commit de la lista con el motivo.
3. `host tests` verde.
4. `python3 tools/coherence_check.py`; tag `v3.5.6`; push del tag; comprobar assets.
5. Validación física (§6 del pedido): sin unidad no hay ningún resultado físico que declarar.

## 2026-12-21, segunda pasada: las otras fuentes de crash (v3.5.7)

Fuera de la ruta XIP-off ya estaba cerrada (`ota_hw.c` sin `irq_save`, v3.5.6). Se revisaron las otras tres que
quedaban: el retorno del marco de excepción, las esperas de `fm1_mc_wait` y cualquier otro apagado de XIP.

### 1. `fm1_vec.S`: el retorno del marco de excepción — sin defecto, ahora con test

La aritmética cierra: 26 palabras empujadas (16 registros + 9 + el `rets` del stub), `reti` en f[16], `psr` en
f[20], el `rets` interrumpido en f[25]; el retorno lee esas tres, las escribe en f[23..25] en el orden inverso al
pop `{psr, rets, reti}` y `sp` queda donde la excepción lo encontró (104 B de pop = 26 palabras). El test nuevo
`tests/vec_frame_test.py` lo comprueba en el fuente y se verificó que **falla** cuando se mueve un store o el paso
de 28 B. No se encontró ningún defecto que corregir aquí.

Lo que sí queda abierto, y no se declara resuelto: **la cadena entera del crash vive en XIP** (`fm1_fatal_stubs` en
`.text.fm1vec`, `fm1_fatal_common`, `fm1_fault_c` 492 B y sus llamadas). La tabla de vectores está en RAM
(`FM1_VEC` = 0x01C7FE00), pero el código al que apunta no. Una excepción tomada dentro de una ventana XIP-off
—bus error del SFC/SPI, desborde de pila, un fallo del segundo núcleo mientras corre durante un autosave— salta a
código XIP con XIP apagado: el fetch falla en el mismo vector, y el bucle dura hasta que el watchdog reinicia la
unidad **sin informe**. El arreglo es mover esa cadena a `.ram_text` (≈1 490 B: 768 de stubs, ~52 del común, 492 de
`fm1_fault_c`, 108 + 50 + 10 de las funciones que usa antes de escribir el registro); la ventana tiene 2 452 B
libres. No se hizo en este turno: toca el reparto de `RAMTEXT` (origen, alcance de llamadas, números de release) y
necesita el ELF del corredor para medirlo. Es el próximo trabajo de esta serie.

### 2. `fm1_mc_wait` y las esperas — un hallazgo corregido, uno medido y dejado

- **Corregido:** `fl_spi_wait` esperaba hasta 50 000 000 iteraciones (≈4 s con XIP off e interrupciones apagadas) y
  `fl_tx` la llama por byte, así que un bus trabado podía tener la unidad minutos dentro de un program y el watchdog
  la reiniciaba en medio de la operación. Ahora son 50 000 iteraciones (~6 ms, mil veces el byte) y `fl_io_err`
  corta el resto del byte a byte. `tests/xip_off_test.py` lo fija.
- **Medido, sin cambio:** `fm1_mc_wait` espera hasta 8 ms dentro de la ISR de audio, con las interrupciones
  apagadas: eso son ~11 bloques de 725 µs, o sea una garantía de underrun del DMA y, con un watchdog de 1 s, sin
  riesgo de reinicio. El tope no se tocó: bajarlo sin unidad es adivinar, y subirlo empeora la pérdida de audio.
  Un trabajo lento pierde el núcleo 1 para el resto de la sesión (`fm1_mc_lost` = 2, pegajoso); está documentado y
  es la decisión vigente.

### 3. XIP apagado fuera de `fl_enter` — ninguno, y ahora es un test

Barrido de `firmware/`: `SFC_CON` se escribe solo en `fl_enter` (a cero) y `fl_exit` (lo repone). `ota_hw.c` y el
loader no lo tocan; `ota_jedec` corre con la máscara puesta. `tests/xip_off_test.py` ahora recorre todo el árbol y
falla si aparece un tercer escritor, o si los dos dejan de escribir el registro.

Sin unidad física: nada de esto se probó en hardware. Los tests nuevos son de fuente y corren en `host tests`.

### Pendiente 1, intento y limite (v3.5.8): por que la cadena del crash no puede ir a `.ram_text`

Se movieron `fm1_fatal_stubs`, `fm1_fatal_common` y `fm1_fault_c` a `.ram_text` y el `target build` del commit lo
rechazo: `tools/build.py` falla con `.ram_text contains calls` y el desensamblado de `fm1_fatal_common` empieza con
`call fm1_fatal_common`. La regla no es burocracia: el codigo de RAM no puede depender de la imagen, y este camino
tiene que llamar a la pantalla del crash, que vive en la imagen. Con las dos condiciones a la vez hace falta una
seccion propia (`.ram_fault`), copiada al arranque como `.ram_text` y excluida de la regla de "sin llamadas", con
la garantia de que el registro se escribe **antes** de la primera llamada. Ese es el proximo trabajo; el arbol queda
con la cadena en `.text` (como estaba), los tests nuevos y este limite escrito. No se declara resuelto.

### Recursos, v3.5.9: la ventana XIP de vuelta arriba del ideal

Medido en el `target build` de d364b2d0: XIP 582 232 de 585 728 (3 496 libres, 600 bajo el ideal), RAMTEXT 6 800
libres, .data+.bss 9 648, LOWBUF 5 928, POOL 14 004, NOINIT 0, reach 8 216 de 8 192. La ventana que bloquea las
proximas actualizaciones es XIP. Los 128 stubs (768 B) pasan a 2 (12 B): el vector 1 con indice, el resto con un
stub compartido sin indice. Se esperan 756 B; se confirma con el ELF de este commit.

## FX, fase 8/9: la grilla del delay y el tope por modulo (v3.5.10, retirada)

La pagina de DELAY (1/3 y 2/3) ya dibuja el cuarto en perspectiva, las perlas con el pico medido de cada repeticion
(`fx_dly_rep[]`), la cabeza del playhead con `fx_dly_gen`/`fx_dly_frac` y la leyenda SYNC/FREE. Lo que no dibujaba
era el reloj: los ecos se separan por FEEDBK, no por la division, asi que "SYNC 1/8" solo existia como texto. Se
agregaron diez fichas bajo el piso del cuarto, una por division de `N_DTIME`, con la de `song.g[G_DTIME]` encendida.
Verificado `[HOST]`: QUANTUM DLY 1/3, ficha de 1/8 encendida, sin solapamiento con el piso ni con la leyenda.

NO SE PUDO PUBLICAR: el `target build` de 05fa25b9 la rechaza en dos gates.

- per-module XIP caps: `ui (the rest)` estaba en 132 766 de 132 800 B (34 B libres) y el bloque nuevo pide ~150 B;
- margin gate: la ventana XIP pierde el margen declarado en `tests/margin_baseline.json`.

O sea: el presupuesto por modulo, no el dibujo, es lo que bloquea la fase FX. Cualquier mejora grafica de las
paginas de `ui.c`/`ui_graph.c` necesita bytes libres en ese modulo primero. El cambio se retiro para no dejar `main`
con un gate rojo, y vuelve en cuanto haya margen: lo primero es liberar ~150 B de `ui (the rest)`, y el candidato
medido es la tabla de 128 stubs de vector que ya se redujo a 2 (736 B de XIP global, v3.5.9) mas la compilacion por
tamano de las pantallas frias.

## IRQ, TIMER5 y Nucleo 1 (v3.5.12): las tres mascaras, la ventana y el buzon

Revisado el punto 5 del pedido sobre las correcciones de IRQ, TIMER5 y Nucleo 1. Clase de evidencia de todo esto:
`[HOST]` (pruebas de fuente y runners x86) salvo donde se dice; no hubo unidad.

### 1. Anidamiento de la mascara — defecto real, corregido

Habia tres mecanismos: `fm1_irq_off()/fm1_irq_on()` (cli/sti sin contador), `irq_save()/irq_restore()` en
`hal/fm1_flash.h` (contador privado `fl_irq_depth`) y `motion_guard`/`msc_guard`, que guardaban `icfg` y lo devolvian
con `fm1_icfg_set(f)`. Un save dentro de una seccion `fm1_irq_off()` leia profundidad 0, armaba su propio 0 y al
restaurar ejecutaba `sti`: la ISR de audio volvia en medio de una seccion protegida (carga de project, publicacion de
un sonido). El par de motion/morph, al devolver el registro, hacia lo mismo.

Corregido: un unico contador en `hal/fm1_irq.h`; `fm1_irq_off`/`fm1_irq_on` cuentan; `fm1_irq_save`/`fm1_irq_restore`
son ese par; `irq_save`/`irq_restore` del flash delegan; motion y morph usan el par del HAL. El loader, que compila
`fm1_flash.h` sin el HAL, tiene su rama propia (`fl_loader_depth`), documentada y permitida por el test.

### 2. Retornos anticipados — ninguno encontrado

Se recorrio todo `firmware/` emparejando cada `fm1_irq_off()` con su `fm1_irq_on()` por funcion y buscando
`return`/`goto` entre ellos: cero casos. `tests/irq_guard_test.py` lo repite en cada corrida y se autocomprueba con
una muestra que si tiene el defecto.

### 3. Nucleo 1 durante flash con XIP apagado — hueco real, cerrado

`fl_enter()` limpia `SFC_CON` y desde ahi no hay imagen. El comentario de `fm1_multicore.h` decia que no puede haber un
trabajo en vuelo porque "el nucleo 1 solo trabaja para la ISR de audio, y la ISR espera": cierto para el camino del
bloque, no para una llamada de flash hecha desde una ISR (TIMER5) anidada dentro de ese bloque, ni para un llamador
futuro. Ahora `fl_enter` lee el buzon antes de apagar XIP y devuelve -6 sin tocar `SFC_CON`; la operacion falla y el
llamador reintenta despues.

### 4. `fm1_core1_stop`, `fm1_mc_hold`, DMA y buffers compartidos — contratos fijados

- `fm1_mc_hold()` detiene el nucleo 1 y apaga `fm1_mc_on`; el estado perdido (`fm1_mc_lost` 1/2/3) es pegajoso.
- El buzon conserva sus dos lineas de cache (`pad0`/`pad1`, `aligned(64)`) y sus vallas `csync` en cada publicacion y
  consumo; el test cuenta las vallas de `fm1_c1_main` y de `fm1_mc_run` y falla si desaparece una.
- La mitad de audio se reconoce **antes** de renderizarse (`fm1_audio_ack_half` antes de `audio_block`), la mitad
  perdida se cuenta (`audio_lost`) y el DMA que avanzo durante el render se cuenta (`felucca_dbg.late`). El test fija
  el orden, no solo la presencia.

### 5. Pruebas agregadas

`tests/irq_guard_test.py` (nuevo, en `run_tests.sh`): un solo contador, sin `fm1_icfg_set` fuera del HAL, sin salida
anticipada de una seccion, la ventana rechazando al nucleo 1 ocupado, el ack de la mitad primero, el buzon con sus
lineas y vallas. Autocomprobado con dos muestras defectuosas. `tests/xip_off_test.py` actualizado al contrato nuevo.

Verificado en este host: `irq_guard_test.py` ok, `xip_off_test.py` ok (7 llamadas, 0 sin mascara), `ram_fault_test.py`
0 discrepancias, `crash_stability_test.py` ok, `crash_record_test.c` ok, `motion_test` y `project_test` ok; `-fsyntax-only`
de `firmware/src/felucca.c` (FELUCCA_FLASH=1), `firmware/loader/loader.c` y `web/emu/felucca_web.c` sin errores.
Bloqueados aqui: `morph_test` (`sys/wait.h`) y `./build.sh --release` (toolchain pi32v2 es ELF de Linux).

## Caso A, causa raiz (v3.5.13): la pagina PROJECT leia el flash dentro del dibujo

Clase de evidencia: `[ELF]` y `[HOST]`. No hubo unidad.

**El registro, leido entero.** `pc = 0x02858E04`, `rets = 0x0204108E`, `sp = 0x01C7BFFC`, `stk = 1 312`, `vec = 1`,
`core = 0`, `PAGE 68`. Las dos capturas (A y B) traen el mismo bit 23 encendido y **ningun** camino del arbol lo
escribe; dos punteros malos independientes no comparten el mismo bit, asi que el bit lo pone el marco de excepcion y
la direccion de abajo es la real: `0x02058E04` = `draw_graph+0xd8`. PAGE 68 es PROJECT y su `graph` es `SLOTS`.

**La causa.** `draw_graph()` llama a `graph_signature()`; para `GR_SLOTS` esa firma llama a `graph_project_used()`, que
llamaba a `project_name()`, que es `proj_import(&proj_scratch, &proj_slot[slot], ...)`: una lectura del SPI NOR
(ventana XIP-off, `irq_save` + `SFC_CON = 0`) **dentro del frame**, y una escritura del buffer compartido
`proj_scratch`. Un fallo dentro de esa ventana se reporta en la direccion del llamador, dentro de `draw_graph`: la forma
del caso A, en la pagina que la captura nombra. Es el mismo mecanismo que el caso B (`isr_timer5+2`), visto en el hilo
principal.

**La correccion.** `graph_bank_refresh()` en `ui_graph.c` hace las cuatro lecturas del banco una vez por redibujo o
cada 500 ms, la llama el bucle principal antes de `ui_draw()`, y se salta mientras `busy_save()` (el banco se esta
escribiendo). `graph_project_used()` y `graph_project_name()` leen solo la cache (mascara de cuatro bits + cuatro
nombres), y el primer uso de una corrida la llena una vez si nadie lo hizo (un banco de pruebas que dibuja sin bucle).

**La prueba.** `tests/render_flash_test.py` (en `run_tests.sh`): ninguna funcion de dibujo (`draw_*`, `graph_*`,
`tech_*`, `ui_draw`) nombra `project_name`, `proj_import`, `proj_scratch`, `st_read`, `st_erase`, `fl_*_ram`,
`project_save/load/delete/rename`; `graph_bank_refresh` contiene la unica lectura y respeta `busy_save()`; `main.c` la
llama antes de `ui_draw()`. Se autocomprueba con una muestra que si lee el flash desde una `graph_`.

**Lo que sigue abierto, y no se declara.** Sin unidad no hay captura nueva: el proximo registro de la pagina PROJECT
debe traer `GR` (el breadcrumb) y la pantalla ya imprime `GR id H L`. Si un caso A repitiera con `GR` apuntando a
`SLOTS` y el mismo PC, la ventana flash dentro del frame queda descartada por esta correccion y el siguiente candidato
es corrupcion de pila (el `sp` de la captura, cuatro bytes bajo la cima, es el dato que hay que volver a leer).

## v3.5.14: la cadena del crash, entera en RAM

El pendiente que este documento dejo abierto con nombre ("la cadena entera del crash vive en XIP") se cierra en su
ultima pieza. `.ram_text.fault` ya tenia los dos stubs, `fm1_fatal_common` y `fm1_fault_c`; la que faltaba era
`fm1_core1_fault_c`, y no por descuido del reparto sino por orden: la llamada ocurria **antes** de los nueve stores
del registro, asi que era exactamente la dependencia que el bloque no puede tener.

Medido `[ELF]` en el artefacto `ac791n-d3388dd9…`: `_rf_start.._rf_end` = `0x01C75084..0x01C75148` (196 B) con
`fm1_fatal_stubs`, `fm1_fatal_other`, `fm1_fault_c` (138 B) y `fm1_fatal_common` adentro, y `fm1_core1_fault_c` en
`0x02000192`, fuera, con 110 B. Con este cambio la funcion entra al bloque y el desensamblado del camino del fallo
queda: guarda, chequeo del nucleo 1, stores, cola. La unica llamada que sale del bloque es la cola, y el build lo
verifica por nombre y por direccion.

Lo que sigue sin poder afirmarse: que en la unidad ese camino se ejecute. Ninguna captura nueva existe; lo que hay
es que la clase de fallo "sin informe" por XIP apagado ya no puede ocurrir por esta causa.

### Lo que queda abierto de esta serie

1. **Caso B** (`isr_timer5+2`): mismo mecanismo que el caso A pero en la ISR del temporizador; el barrido de
   ISRs contra flash sigue siendo el candidato. `tests/irq_guard_test.py` cubre la mascara, no el uso del flash
   dentro de cada ISR. Tarea: recorrer las 128 entradas y probar que ninguna llama a `fl_*` ni a `st_*`.
2. **`ui (the rest)` con 10 B**: los numeros y los caminos descartados estan en
   `docs/VENTANAS_CRITICAS_2026-12-21.md`. El siguiente paso medido es despacho por tabla en `ui_input_frame`.

## Caso B (`isr_timer5+2`), v3.5.15: la regla ejecutada

El caso B se documento como "mismo mecanismo que el A, en la ISR del temporizador" y quedo como tarea. Ahora hay una
prueba que lo recorre: `tests/isr_flash_test.py` parte de los manejadores reales (`FM1_ISR isr_timer5, fm1_timer5_irq`
y `FM1_ISR isr_alnk0, fm1_alnk0_irq` en `hal/fm1_isr.S`, mas lo que `src/` adjunte), camina el grafo de llamadas del
desensamblado y compara contra una lista construida por ubicacion del codigo.

Evidencia `[ELF]` (artefacto `ac791n-7d5f976f…`): 2 401 funciones en el listado, dos manejadores, 179 nombres
prohibidos, cero alcanzables. Las llamadas sin rotulo se resuelven por desplazamiento; la de `fm1_timer5_irq` cae en
`sie_rd`, fuera del conjunto.

Lo que la prueba demuestra y lo que no: demuestra que en ESTA imagen no hay ruta de ISR al flash, al estado guardado
ni a una escritura de `SFC_CON`. No demuestra nada sobre la unidad, ni cubre rutas que el enlazador haya duplicado por
inlining de una funcion prohibida dentro de una permitida (el nombre no apareceria en el listado); esa es la unica
ventana que queda, y se cierra enumerando las funciones prohibidas como simbolos no eliminables si alguna vez muerde.

## v3.5.16: el coste de la histéresis, medido en el ELF del corredor

`[ELF]` `ac791n-3db5bec0` (target build 50950642507) contra `ac791n-ea0e9446` (50940545054): `.text` 577 148 -> 577 164 B,
**+16 B**, y nada más se movió (`.ram_text` 3 800, `.pool` 306 508, `.lowmem` y `.noinit` iguales). Son los dos
contadores de `main.c` y el `thin` de `gw_viz_deep`: el campo profundo deja de encenderse y apagarse y sobrevive a un
frame tardío, y cuesta 16 B de XIP. `tests/xip_snapshot.json` se rebasa con el ELF de ese mismo run.

`[CI]` el mismo run: `ui pixels: 7537 frames identical to the baseline`, 0 hallazgos de lint, 4 501 471 medidas de
alineación sin una sola fuera de su lugar. El único rojo fue este audit, por los 16 B.
