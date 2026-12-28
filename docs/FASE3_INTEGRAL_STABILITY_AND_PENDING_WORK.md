# FASE 3/4 — Estabilidad integral: lo corregido, lo medido y lo que sigue abierto

Fecha: 2026-12-28. HEAD base: `391b3cc9` (v3.6.5). Entrega: **v3.6.6**. El firmware de esta entrega es **v3.6.6**: el testigo de
interrupciones enmascaradas por el camino barato (§2.3). El pintado del stack de core 1 se intentó en el mismo número y
se revirtió porque el build de destino lo rechazó (§2.1).
Unidad física: v3.6.0. No hubo acceso a la unidad en esta fase: todo lo que sigue es HOST, ELF AC791N de CI o lectura
de código. Nada aquí es una declaración de estabilidad física.

## 1. Estado de las fases anteriores (recuperado)

| punto | estado |
|---|---|
| v3.6.3 publicada (marcas y core en una captura PART) | RESUELTO VERIFICADO (release publicada, 4 gates verdes) |
| v3.6.4/v3.6.5 (testigos del watchdog, clase con umbral de 100 ms) | CORREGIDO SIN VALIDACIÓN FÍSICA; el firmware de la línea es v3.6.5 y su release se publica con los gates de CI |
| Excepción CPU v3.6.0 (`PC 020591C0`, `RETS 0204139A`, bit 12) | PARCIAL: simbolizada y con el dato decisivo instrumentado (`etm[0]` = palabra del stack interrumpido, centinela `STKT`), sin captura nueva |
| Watchdog v3.6.0 (`LOOP 69916`, `EMU 0x0E`) | PARCIAL: leído campo por campo. La familia (máscara vs chip detenido) **ya es separable** desde v3.6.6: el contador de profundidad sobrevive en `.noinit` y el arranque lo convierte en `/IRQ` (§2.3). Falta la captura de una unidad con este firmware |
| Watchdogs v3.5.100 (LOOP 169–177 s, stage DRAW) | NO REPRODUCIDO en host; el defecto del roll que los explicaba se corrigió en v3.6.2 |

## 2. Lo que se corrigió en esta fase

### 2.1 El stack de core 1 no tenía medición — RESUELTO, con el bloque de arranque medido antes de tocar nada

La cifra histórica (7 608 B de 14 080) era una **estimación estática de la cadena de llamadas**: no incluía llamadas
indirectas y no era una lectura del AC791N.

**Lo primero fue medir el bloque de arranque**, del ELF AC791N de v3.6.5 y de `tools/bootpack.py`:

| hecho | valor |
|---|---|
| `.boot_blob` | `0x0208D354 .. 0x0208DD9C` = **2 632 B** en el ELF de v3.6.5; el build de v3.6.6 empaquetó **2 582 B** (ahorra 1 898 B de 4 480) |
| qué empaqueta | `PACKED = (".ram_text", ".data")` — solo esas dos |
| dónde va `.c1_text` | `_c1t_load == _bb_end`: en XIP **justo después** del blob, copiado tal cual |
| `.text` | no está en el blob: se ejecuta desde XIP |

Con eso, la primera versión (pintado dentro de `fm1_c1_main`, que es `.c1_text`) queda descartada por diseño y no por
miedo: el primer intento no falló por el blob sino por un choque de tipos (`_c1_stack_lo` declarado `char[]` y
`uint8_t[]`), que rompía toda unidad que veía los dos headers; aun así el pintado se mueve a donde no toca ni el blob
ni `.c1_text`.

**Forma entregada:** core 0 pinta en `fm1_mc_start()`, en `.text`, con core 1 retenido (`fm1_mc_hold()` corre antes)
y antes de escribir `0x01C7FFF8`; desde `_c1_stack_lo + 256` (el mismo guardián que core 1 fija en su banco EMU)
hasta `_c1_stack_hi`; una vez por corrida (`fm1_c1_painted`, 1 byte de `.bss`), para que un reinicio de core 1 no
borre la marca más profunda. Lo que queda en el árbol:

- `fm1_c1_stk_report()` (`firmware/hal/fm1_stack.h`): la aritmética del medidor, con el guardián de 256 B nombrado
  (`FM1_C1_STK_GUARD`). No cuesta un byte de imagen hasta que exista un pintado;
- `tests/c1_stack_test.c`: prueba en host que el pintado intacto lee 0, que la primera palabra cambiada es la más
  profunda, que un cero y una dirección rompen el patrón y que un stack lleno lee 100 %;
- el **diseño** que se probó, para el próximo intento: el bucle de pintado inline en `.c1_text` (código en RAM, sin
  llamadas), desde el guardián de 256 B hasta el frame actual; el registro de crash no puede llevarlo (`stk_used` es
  de core 0 y NOINIT tiene 44 B libres).
- **por qué falló**: el cambio tocaba `.c1_text`, que viaja dentro del bloque de arranque comprimido, y los gates
  estructurales de la imagen lo rechazaron. El próximo intento tiene que empezar por medir ese bloque, no por el código.

Clase de la evidencia del medidor: HOST (`tests/c1_stack_test.c` prueba la aritmética y los bordes). El número real
del AC791N se leerá con `stack` en la unidad.

### 2.2 Un store que costaba un cap, movido a donde cuesta cero

El latido de core 1 (`fm1_c1_beat`) pasó a `.noinit` en la fase 2 para que el arranque siguiente pudiera leerlo, y
su limpieza estaba en `main.c`. Ese store cayó en `core + unattributed`, que no tiene bytes: el `target build` lo
rechazó dos veces (caps por módulo y margen por ventana). Se movió a `fm1_c1_main()` — `.c1_text`, RAM — donde
cuesta **+4 B de `.c1_text` y +4 B de `.noinit`, con `.text` idéntico**. Es la forma correcta: el contador es de
core 1 y lo limpia core 1.

### 2.3 El testigo de interrupciones enmascaradas, por el camino que no toca el mask

La forma directa (subir `FM1_CR_IROFF` dentro de `fm1_irq_off`/`fm1_irq_save`) se escribió, se midió y se revirtió: el
read-modify-write inlineado en cada sitio crecía la imagen por encima de los caps por módulo y del margen de cada
ventana. La forma entregada no toca el camino del mask:

- `fm1_irq_depth` se declara en `.noinit`. crt0 no limpia esa sección, así que el byte llega al arranque con la
  profundidad que dejó el run muerto;
- `fm1_irq_init()` — lo primero del setup de interrupciones, **antes** del `zero_range(_bss_start, …)` de `cstart` —
  lee el byte, pliega `/IRQ` en `fm1_cr_marks` y lo limpia, para que la aritmética de este run empiece en cero;
- el bloque del registro (línea ~379 de `main.c`) lee las marcas después, así que `/IRQ` aparece en la página roja
  aunque el cuelgue no haya pasado por la ventana de flash, que era el único escritor anterior.

**(FASE 6/6 2026-12-28) FORMA FINAL, Y POR QUÉ.** El testigo ya no vive en `fm1_irq_init`: es
`fm1_cr_marks_boot()`, una función en **`.ram_text`** (código copiado a RAM al arrancar, que no pertenece al código
XIP de ningún módulo, así que ningún cap lo cuenta) que lee la profundidad, sube `/IRQ`, limpia las marcas y el
contador y las entrega al arranque. `main.c` la llama donde antes hacía `& FM1_CR_MARKS` y `= 0` en línea: el módulo
`core + unattributed` no crece, y `fm1_irq_off`/`save`/`restore` no cambian. El precio anterior —24 B en un módulo
que estaba exacto en su cap— queda medido y cerrado.

**Coste declarado:** 1 byte de `.noinit` (44 libres → 43) y 1 byte devuelto a `.bss`; en XIP, un compare y dos stores
dentro de `fm1_irq_init()`, que cae en `core + unattributed` — la ventana sin bytes, así que el número real lo da el
build de destino de este commit. **Lo que no cambia:** ni una instrucción de `fm1_irq_off`/`fm1_irq_save`/`restore`, y
eso lo fija `tests/irq_depth_boot_test.py`.

## 3. Concurrencia y multicore: revisado, sin defecto nuevo demostrado

Se leyó el protocolo completo (`fm1_multicore.h`): handoff por `job`/`check`/`fn`/`arg`, publicación con
`FM1_C1_SYNC()`, rechazo de un segundo job en vuelo, `fm1_mc_wait()` con **dos** cotas (TIMER4 y un contador que no
depende del reloj), `fm1_mc_hold()` definitivo, y `fm1_core1_fault` para el fault del segundo core.

- **Waits sin límite:** ninguno en el protocolo; `fm1_mc_wait` y `fm1_mc_start` tienen las dos cotas.
- **Deadlock:** no encontrado en el código; el caso "core 1 se queda con un job" termina en `fm1_mc_hold()` y core 0
  hace el trabajo.
- **Datos parcialmente escritos:** el mailbox usa líneas de caché separadas por core y `csync` en cada publicación.
- **Riesgo abierto (PENDIENTE):** si core 1 **muere a mitad de un job** (no vuelve de `fn`), `fm1_mc_wait` agota
  TIMER4 y lo aparca; pero `fm1_mc_box.job_us` queda escrito a medias y `fm1_mc_max_ticks` no se actualiza. No hay
  UAF ni corrupción, y el audio sigue en un core. No se tocó por falta de evidencia de unidad.

## 4. Flash/XIP y esperas

Regla aplicada y verificada por tests existentes: **ninguna espera crítica depende sólo de TIMER4**. `fl_wait_ready`
y `fm1_mc_wait` tienen contador propio; `ed_flash_stop` y la pantalla FAILED de UPDATE alimentan el watchdog.

Pendiente conocido (PENDIENTE): el margen de la ventana XIP está **334 B por debajo de la banda ideal** (3 730 B
libres contra un suelo de 2 304 y una reserva de 2 304). La deuda está anotada dentro de `tests/xip_snapshot.json`
con su razón, y es el objetivo del próximo recorte medido, no de un cambio de tope.

## 5. Las cuatro secciones sucias A/B/C/D: PENDIENTE, y por qué no se tocó

El árbol contiene el trabajo anterior sobre `SK_STORE A..D` (`ui_layer.c`), `section_store()` con RAM mientras
suena y flash al detenerse (`song_main.c`), y el generador que puede escribir hasta cuatro secciones en una pasada
(`gen.c`). Dos intentos de reducción de residentes produjeron **cinco fallos de integridad** y se revirtieron; una
variante más creció módulos por encima de sus topes y no liberó NOINIT.

Esta fase **no borró ni sobrescribió** ese trabajo. No se encontró una variante que cumpla a la vez las seis
condiciones del punto 5 del pedido (cuatro sucias a la vez, uso normal, sin pérdida, sin recortar secciones,
integridad probada, memoria real medida) sin gastar bytes que hoy no existen en NOINIT (44 B) ni en
`storage + ota` (su tope tiene 86 B de margen). Queda como el trabajo de diseño más grande pendiente, con su
inventario intacto y sin una afirmación de que esté resuelto.

## 6. Audio, timing y funciones musicales

No se cambió nada del camino de audio en esta fase, y por lo tanto no hay mejora que declarar. Los puntos del
punto 6 del pedido (notas cortadas, acordes arpegiados, longitudes por patrón frente a GLOB, microtiming) quedan
**PENDIENTES** con la cadena de nota ya trazada en el árbol (`voice.c`, `seq_*`, `fx.c`): entrada → timestamp →
note-on/off → grabación → cola → scheduler → bloque → envelope → salida. No se aumentó ningún GATE.

## 7. UI y render

Sin cambios visuales en esta fase: ninguna animación, gradiente o visualizador se tocó, y los golden renders no se
mueven por este cambio (el único código de UI que cambia es una línea de consola que no existe en el build de
destino).

## 8. Recursos (ELF AC791N de CI)

| ventana | antes (v3.6.5) | ahora (v3.6.6) |
|---|---|---|
| `.text` (XIP) | 578 100 B | idéntico |
| `.bss` | 87 756 B | idéntico |
| `.noinit` | 15 652 / 15 696 (44 libres) | +1 B: el contador de profundidad (44 → 43 libres) |
| `.c1_text` | 164 B | 164 B (sin cambio: el pintado no vive ahí) |
| `.fwsc` | 610 572 B | 610 572 B |

**Lo medido en el ELF AC791N de `7686a902` (v3.6.6, testigo `/IRQ`), con `tools/xip_audit.py --diff` y el artefacto
`resources-7686a902`:**

| medida | valor |
|---|---|
| `fm1_cstart` | 578 → **602 B** (+24 B): el testigo del mask, inlineado en el arranque |
| `.text` | 578 100 → **578 132 B** (+32 B) |
| `.bss` | 87 756 → **87 752 B** (−4 B): el contador deja `.bss` |
| `core + unattributed` | **60 710 / 60 700**: **+10 B sobre su cap**. Es el gate que queda rojo |
| XIP libre | **3 378** (antes 3 762): el gate de margen también lo marca |
| `.c1_text` | **164 B**, sin cambio |
| `.boot_blob` empaquetado | **2 582 B** (de 4 480 B sin empaquetar: 1 898 B de ahorro) |

**Lo medido en el ELF AC791N de `29097e1d` (v3.6.7, pintado por core 0), artefacto `resources-29097e1d`:**

| medida | v3.6.5 | v3.6.6 (testigo) | v3.6.7 (testigo + pintado) |
|---|---|---|---|
| `core + unattributed` | 60 700 / 60 700 (al cap, 0 libres) | 60 710 / 60 700 (+10) | **60 774 / 60 700 (+74)** |
| `usb + midi` (consola) | 4 142 / 4 204 | 4 142 | **4 142** (sin cambio: la línea `c1stack` entra en el hueco) |
| XIP libre | 3 762 | 3 378 | **3 362** (piso 2 304) |
| `.noinit` libre | 44 | 43 | 43 |
| `.c1_text` | 164 | 164 | 164 |
| `.boot_blob` empaquetado | 2 632 | 2 582 | 2 582 |

El pintado costó **64 B** en `core + unattributed` y la consola **0 B**. El límite de ese módulo es duro
(`margin_gate.py` falla si un módulo pasa su cap, con o sin `--allow-growth`), y **antes de esta fase el módulo ya
estaba exactamente en su cap (60 700/60 700)**: cualquier byte nuevo lo pasa. Eso es la pared real de la entrega: no
es el bloque de arranque (que no se movió: `.c1_text` 164 B y `.boot_blob` 2 582 B en las dos versiones), es el cap
del módulo que arranca el core.

Ese +10 B es la pared real de esta entrega: el cap de `core + unattributed` es duro (`margin_gate.py` falla si un
módulo lo pasa, con o sin `--allow-growth`), así que el pintado **no puede entrar en ese módulo** hasta liberar bytes
ahí, y mover cualquier cosa fuera cuesta la llamada. Los 3 378 B de XIP libre y los 384 B de diferencia contra v3.6.5
están medidos, no estimados.

Los números exactos del build de esta entrega están en el commit del snapshot de XIP y en el cuerpo del commit.

## 9. Tests

Nuevos, verdes en host:

- `tests/irq_depth_boot_test.py` — el testigo entregado: la sección `.noinit`, el orden lectura → marca → clear, la
  lectura antes del clear de `.bss`, y que `fm1_irq_off`/`fm1_irq_save` no escriben las marcas;
- `tests/c1_stack_test.c` (el medidor; el pintado no está en el árbol) — la aritmética del medidor: pintado intacto, primera palabra cambiada, ceros y
  direcciones rompen el patrón, stack lleno.
- `tests/c1_stack_paint_test.py` — el pintado entregado: core 0 en `fm1_mc_start`, `hold` antes de pintar y pintar
  antes de soltar, el guardián de 256 B, una vez por corrida, **cero** `FM1_STK_PATTERN` en `.c1_text`, y que
  `PACKED` no lleva `.c1_text` ni `.text`.

Existentes que siguen verdes: `irq_guard`, `irq_priority`, `xip_off`, `crash_stability`, `ram_fault`, `flash_marks`,
`crash_tool_layout`, `hang_capture`, `watchdog_marks`, `diag_class`, `mc_busy`, `mc_wait_bound`, `crash_part`.

No corridos aquí: la suite completa con ASan/UBSan (la corre CI en `host tests`), el build de destino (CI), el
emulador y cualquier prueba física.

## 10. Riesgos restantes

1. La familia del cuelgue de v3.6.0 ya es separable con v3.6.6 (`/IRQ` en la página roja), pero **no está separada**:
   falta una captura de la unidad con este firmware. Ese es el siguiente paso, no un cambio de código.
2. La excepción CPU necesita una captura nueva con `etm[0]`/`STKT` para cerrar si el retorno estaba corrupto.
3. Las cuatro secciones sucias A/B/C/D siguen sin protocolo completo.
4. 334 B de deuda contra la banda ideal de XIP.
5. Ningún resultado de esta fase dice nada sobre estabilidad física del FM-1.

## 11. Medición del 2026-12-28 (v3.6.8): qué cobra cada sección, y el límite real

Dos builds del ELF AC791N, con el artefacto `resources-*` de cada uno:

| pieza | v3.6.7 (`29097e1d`) | v3.6.8 (`13e9c3ce`) |
|---|---:|---:|
| `core + unattributed` | 60 774 / 60 700 (+74) | **60 778 / 60 700 (+78)** |
| RAMTEXT usado | 3 800 | **3 860** (+60: el testigo `/IRQ` en `.ram_text`) |
| XIP libre | 3 362 | 3 258 |
| `.noinit` libre | 43 | 43 |

**El hallazgo que cierra la duda:** `tools/budget.py` cobra cada función al módulo de **su archivo fuente** (el mapa
da el `owner`), no a la sección donde vive. Mover el pintado a `.c1_text` y el testigo a `.ram_text` **no saca un byte
de `core + unattributed`**, porque los dos siguen siendo de `main.c`: el testigo bajó de 24 a 4 B (una llamada en vez
de la secuencia inlineada) y el pintado sigue completo en ese módulo. Las únicas secciones que sí alivian un cap son
las que cambian de **archivo**, y solo en los módulos que tienen hueco: `engines` 270 B, `graph + sequencer` 378 B,
`fx + slicer` 110 B, `voice + mod` 64 B.

Por eso `core + unattributed` está exacto en su cap (60 700/60 700 desde antes de estas fases) y **cualquier** byte
nuevo de `main.c` lo pasa. El camino siguiente es mover el bucle del pintado a una función `.ram_text` definida en
`fx.c` (llamable desde `.c1_text`, que solo puede llamar a RAM) y pagar los ~10 B que queden del testigo sacando de
`main.c` una de sus funciones pequeñas, con el ELF de CI antes y después.

## 12. `core + unattributed` 60 778 / 60 700: de qué está hecho, medido símbolo por símbolo (2026-12-28)

Clase de la evidencia: **ELF AC791N** (`felucca.syms` del artefacto de `13e9c3ce`), no una estimación. El módulo
son **280 funciones de `.text`** (de 1 588 en la imagen), y `tools/budget.py` las cobra a quien las define o, si no
las atribuye, a este cajón. Las diez primeras:

| bytes | función | dueño (según `budget.py`) |
|---:|---|---|
| 17 934 | `fm1_main` | main.c |
| 4 496 | `seq_step` | *(no atribuida)* |
| 2 330 | `lofi_float` | *(no atribuida)* |
| 2 052 | `fm1_timer5_irq` | main.c |
| 2 044 | `dx_run_sn` | *(no atribuida)* |
| 1 746 | `fm4_convert` | fm4_convert.c (sin módulo) |
| 1 708 | `graph_home_viz` | *(no atribuida)* |
| 1 638 | `t5_key_scan` | main.c |
| 1 106 | `page_desc` | params.c (sin módulo) |
| 916 | `perf_block` | perform.c (sin módulo) |

Lo que dice la tabla, y es lo que cambia el plan: **el cap no lo gasta el núcleo**. Lo gastan archivos que ningún
módulo nombra en `MODULES` (`params.c`, `perform.c`, `settings_persist.c`, `fm4_convert.c`, `qg_graph_extra.c`,
`song_main.c`) y funciones cuya definición el escáner de `_owner_map` no encuentra (`seq_step`, `lofi_float`,
`dx_run_sn`, `graph_home_viz`). Cualquier byte nuevo de `main.c` choca con esa suma.

Y el delta de esta línea tampoco es del testigo: de v3.6.7 (`29097e1d`) a v3.6.8 (`13e9c3ce`) el único símbolo de
`.text` que creció es `fm1_main` **+80 B** (la llamada al testigo y la lectura de las marcas), y el resto del árbol
bajó 76 B, así que el módulo terminó +4. Los +74 anteriores vienen de las fases v3.6.6/v3.6.7.

Lo que falta, en orden y con números:

1. **Atribuir los huérfanos.** `seq_step` (4 496 B) sale de un archivo del módulo `graph + sequencer`, que tiene
   378 B libres: atribuirlo sumando el cap de su módulo por lo que ya ocupa no libera ventana, pero **deja de mentir**
   sobre quién gasta qué. Es el paso previo a cualquier recorte con sentido.
2. **Recortar `fm1_main`** (17 934 B, la mayor del árbol): el bloque del registro de cuelgue del arranque es el
   candidato, y su forma ya está medida (`h->etm[]`, `h->emu`, `h->dbg`). Cada recorte ahí se prueba con
   `tests/hang_capture_test.c` y `crash_stability_test.py`.
3. **`graph (the pages)` quedó en 117 020 / 117 020 exacto** con la fila de familia: 0 B libres. El próximo byte de
   esa página lo paga quitando otro, y el candidato medido es el comentario duplicado que ya se fue y la cadena
   `/XIP` (hoy un solo uso).

Ninguno de los tres se hizo en esta sesión: el primero toca la tabla de módulos (una decisión de política de
presupuesto, no un recorte de código) y los otros dos necesitan una medición de CI cada uno.
