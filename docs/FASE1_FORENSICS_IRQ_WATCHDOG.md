# FASE MAESTRA 1/3 — Forense: IRQ, watchdog y excepción de CPU

Fecha: 2026-12-29. Clase de la evidencia, por afirmación:

| afirmación | clase |
|---|---|
| versiones, tags, commits, releases | Git + API de GitHub |
| decodificación de las dos capturas (símbolos, offsets, instrucciones) | **ELF AC791N** de cada tag, reconstruido por CI desde ese tag |
| `fm1_irq_depth`: una sola instancia en la imagen | **ELF AC791N** (`llvm-nm`) + regla de C demostrada en host |
| el defecto del `static` en el header | **HOST**: `tests/irq_cross_tu_test.py`, compilado y leído con `nm` |
| comportamiento en la unidad | **no medido**: no se instaló ni se reinició el FM-1 |

Nada de este documento es una lectura del equipo. Las capturas son fotografías del dueño; aquí se las contrasta
contra el código y el ELF exactos de la versión que las produjo.

## 1. Estado real del repositorio (verificado hoy)

- `HEAD` de `main`: `7f3e5e3f` (documentación) — el código de firmware del árbol es el de `6a8425e9`/`3fa0167e`.
- Tags: `v3.6.0`, `v3.6.2`, `v3.6.3`. Releases publicadas: hasta **v3.6.3** (2026-12-28 02:26Z).
- `v3.6.3` → commit **`dc2c3a29a720a7972c1577bafe23adbda089473f`**.
- `v3.6.0` → commit **`6233bc918ec946404449d578bc64592bdb02edfc`**.
- Cambios desde v3.6.3: v3.6.4 … v3.6.8 **sin release**. `main` no publica firmware desde v3.6.3.
- La unidad del dueño corre **v3.6.3**. Toda decodificación de esa captura usa el ELF de `dc2c3a29`.

El ELF de un tag se reconstruye sin tocar la unidad: `workflow_dispatch` de `target.yml` sobre el tag. Hoy se
disparó para `v3.6.0` y `v3.6.3`; los dos builds terminaron en verde y sus artefactos son la base de todo lo que sigue.

## 2. Captura A — watchdog, v3.6.3

Lo que imprime la página (foto) y qué es cada campo en **ese** código (`ui_dxb_crash.c` de `dc2c3a29`):

| fila | valor | qué es, leído en el código de v3.6.3 |
|---|---|---|
| CAUSE / VEC | `WATCHDOG` / `FFFFFFFF NO VECTOR` | `cr_kind` = hang; el registro de un cuelgue escribe `vec = 0xFFFFFFFF` |
| CORE / PAGE | `0` / `31` | core 0; página de UI 31 (un número de pantalla, **no** una dirección) |
| LOOP | `227028 ms` | `c->etm[0]` = `felucca_dbg.loop_ms`: uptime del **último latido**, no una duración de bloqueo |
| AUD+0 TOGETHER | — | `cr_hang_audio_after(etm[1], etm[2])` = 0 y `cr_hang_audio_kept` = 0: el audio no sobrevivió al bucle |
| PC / RETS / SP | `00000000` | un cuelgue no toma vector: esos tres no los escribió nadie. **No son direcciones** |
| STK / ENG / AUD | `0 / 0 / 0` | stack high-water 0 (el scan no corrió), motor y audio del registro |
| GR | `0 H0 L0` | el hito de dibujo no se escribió en v3.6.3 |
| EMU | `0000000F` = 15 | **ticks de TIMER5 después del último latido del bucle** (`h->emu = timer_irqs - loop_t5`) |
| DBG | `00000000` | **no prueba nada en v3.6.3**: `fm1_c1_beat` vivía en `.bss` y crt0 lo limpiaba antes de que el arranque lo leyera (corregido en v3.6.5, `.noinit`) |
| C1 / PK | `00 / 00` | conteo de fallos de core 1 y pico de carga de audio, del word `icfg` |
| TR 1..4 | `000376D5`, `00012FBE`, `00012FBE`, `00000000` | `c->etm[0..3]` en hexadecimal, en ese orden |

Contraste y decodificación:

- `TR1` y `LOOP` son **el mismo word**: `0x376D5` = 227 029 y la fila LOOP dice 227 028. Difieren en 1: una de las
  dos lecturas OCR está mal por un dígito (`D4` vs `D5`). No se corrige en silencio; se deja anotado. Las dos
  coinciden dentro de la resolución de la foto.
- `TR2 = TR3 = 0x12FBE` = **77 758** medias de audio: `etm[1]` (medias en el último latido) y `etm[2]` (medias al
  llegar el reset) son **iguales**, o sea que el audio ya estaba congelado cuando el bucle latió por última vez.
- `TR4 = 0`: el reset no llegó desde dentro del ISR de audio.
- `EMU = 15`: 1,5 ms de TIMER5 después de ese último latido. El tick de 10 kHz murió prácticamente con el bucle.
- Con `ETM` filtrado a XIP (v3.6.3), `TR` no son direcciones de retorno aquí: en un cuelgue esos cuatro words llevan
  los latidos, no la traza.

Lo que **falta** en v3.6.3 para separar las familias, y está medido en su ELF:

```
v3.6.3  fm1_irq_depth  0x01C1590D  (1 B, `b`)   <- .bss: crt0 lo limpia, no sobrevive al reset
v3.6.3  fm1_c1_beat    0x01C18418  (4 B, `B`)   <- .bss: DBG 0 por construcción
v3.6.8  fm1_irq_depth  0x01C7C001  (1 B, `b`)   <- .noinit, junto a fm1_cr_marks (0x01C7C000)
```

O sea: en el build que produjo esta captura **no existía la marca `/IRQ`** (llegó en v3.6.5/v3.6.6, con el contador en
`.noinit`). Por eso esta foto no puede separar "máscara puesta" de "reloj detenido": no había testigo. **No se
declara una familia cerrada con esta captura.**

## 3. Captura B — excepción de CPU, v3.6.0

Símbolos resueltos en el ELF de `6233bc91`:

| campo | valor | símbolo | instrucción en ese PC |
|---|---|---|---|
| PC | `0x020591C0` | `draw_graph+0x208` (`draw_graph` = 5 524 B en `0x02058FB8`) | `[sp+8] = r2` — **un store a la pila** |
| RETS | `0x0204139A` | `graph_h+0x6` (`graph_h` = 18 B en `0x02041394`) | `r1 = r0`, justo después de `call large_kind` |
| SP | `0x01C799F8` | dentro de `FM1_USTACK_LO 0x01C76900 .. FM1_USTACK_TOP 0x01C7A000` | pila de usuario, **no** el supervisor stack |

Contexto del desensamblado (`felucca.dis` de ese ELF):

```
20591b6:  call  graph_h                     ; la llamada cuyo retorno es RETS
20591ba:  r3 = r0
20591bc:  r1 = h[r6+2] (u)
20591be:  r2 = h[r6+0] (u)
20591c0:  [sp+8] = r2      <-- PC del registro; el store a la pila
20591d0:  call  cv_rrect
...
2041394:  [--sp] = rets                     ; graph_h
2041396:  call  large_kind
204139a:  r1 = r0                           ; <-- RETS: el retorno que graph_h guardó
```

Qué se puede afirmar y qué no:

- **PC es una dirección válida**, dentro de `draw_graph`, y apunta a un **store a `[sp+8]`**. No es una búsqueda de
  instrucción fuera de rango: el nombre `PC OUT OF RANGE` viene de los bits de causa que decodifica la página, y
  esos bits describen la **operación**, no una instrucción inexistente.
- **RETS es válido**: es el retorno de la llamada a `graph_h` que el propio `draw_graph` hizo dos instrucciones antes
  del PC. Un retorno corrupto habría dejado cualquier cosa; este encaja exactamente.
- La excepción ocurrió **escribiendo la pila** con `SP = 0x01C799F8`, dentro de la ventana de usuario y a 0x608 B del
  tope de 0x01C7A000. Una escritura fuera de la ventana permitida (bit de límite del `DBG`) con SP todavía dentro
  apunta a un **frame grande o mal calculado**, no a un desborde del tope: el store cayó en una dirección que el
  hardware no aceptó.
- La captura es **PART** (el doc de Fase 3 ya lo dice): el tail XIP no corrió, así que no hay `STKT`/`etm[0]` que diga
  si la palabra devuelta era válida. Sin eso, "store a pila fuera de ventana" queda como **causa no demostrada** de la
  familia H (corrupción de pila/memoria), con una instrucción concreta señalada.
- ¿Relación con los watchdogs posteriores? **Familias distintas, por evidencia de código**: la de v3.6.0 tomó vector 1
  y dejó `vec = 1`; las de v3.6.3 no tomaron vector (`vec = FFFFFFFF`) y su registro lo escribió el arranque
  siguiente. Comparten el síntoma (la unidad se detiene dibujando), no el mecanismo demostrado.

## 4. `fm1_irq_depth`: la arquitectura, demostrada

Antes de esta fase: `static volatile uint8_t fm1_irq_depth __attribute__((section(".noinit")));` **dentro de**
`hal/fm1_irq.h`. Enlace interno: una copia por unidad de compilación. En el ELF de v3.6.8 aparece como símbolo
**local** (`b`), que es la firma de ese enlace.

Lo que se verificó, y cómo:

1. **Hoy hay una sola instancia en la imagen**, porque el firmware es *un* build de unidad: `felucca.c` incluye
   todos los `.c` y el header una vez. `llvm-nm` del ELF v3.6.8 muestra **un** `fm1_irq_depth` (`01C7C001`, 1 B, `b`).
   No hay una segunda copia que buscar.
2. **Eso es una propiedad del build, no del diseño.** Lo demostró `tests/irq_cross_tu_test.py` (HOST, compilado y
   leído con `nm`): con la forma del defecto (byte `static` en un header compartido) cada unidad de compilación
   **define su propio byte**; con `extern` en el header y una definición en un `.c`, ninguna unidad lo define, las dos
   lo referencian como externo y el link los une en uno. Una segunda definición no enlaza.
3. **Corregido:** el byte se define **una vez** en `firmware/src/audio.c` (junto a `fm1_c1_beat`, también `.noinit`),
   y `hal/fm1_irq.h` lo declara `extern`. Coste: **0 B de código** (dato en `.noinit`, misma dirección); el linker
   ahora es el dueño de "un contador para la imagen".

Mapa de llamadas, verificado por búsqueda en todo el árbol:

- `fm1_irq_off`/`fm1_irq_on`: contador con saturación en 255, `cli` antes de tocar el byte, `csync`+`sti` sólo al
  llegar a cero.
- `fm1_irq_save`/`fm1_irq_restore`: leen y devuelven con la misma cuenta; `hal/fm1_flash.h` los usa como
  `irq_save`/`irq_restore`, así que la ventana de flash y una sección de `fm1_irq_off` **comparten** el contador.
- `fm1_icfg_set` directo: sólo en el arranque (`fm1_irq_init`, `fm1_irq_enable_all`) y en `motion`/`morph`, que
  guardan y restauran el registro entero. Esos dos caminos **no** pasan por el contador: si uno se ejecuta dentro de
  una sección enmascarada, al volver deja el `icfg` que encontró, no el que la sección puso. Queda anotado como
  riesgo R1, no como defecto demostrado (no hay evidencia de que ocurra).
- Sólo core 0 toca el contador: core 1 arranca en `.c1_text` con su propio `icfg` y no llama a estas funciones.
  Por eso hay **un** contador y no dos: el estado de core 1 no se mide porque core 1 no lo cambia.

## 5. Las dos familias, clasificadas

| familia | ¿qué dice la evidencia? |
|---|---|
| A. IRQ enmascaradas para siempre | **No demostrada** en v3.6.3: no existía la marca. El contador en `.noinit` de v3.6.6+ la mide desde el próximo build |
| B. TIMER5 detenido | **Compatible** con la captura A: `EMU = 15` ticks (1,5 ms) tras el último latido |
| C. ALNK0/DMA detenido | **Compatible**: las medias de audio se congelaron con el bucle (`TR2 == TR3`) |
| D. Core 0 detenido | **Sí**, es lo que dice LOOP: el bucle no latió más |
| E. Core 1 detenido | **No se puede afirmar** en v3.6.3: `DBG` se limpiaba en `.bss` |
| F. Ambos cores detenidos | **No demostrada** por la misma razón |
| G. Reloj/PLL/alimentación | **Compatible** y es la hipótesis que mejor encaja: bucle, tick y audio paran en 1,5 ms |
| H. Corrupción de pila/retorno | **v3.6.0 sí** (store a `[sp+8]`), con causa no demostrada al 100 % |
| I. ISR storm / nesting | **Descartada** por código: `t5_nested_ticks` existe y la página lo imprimiría en `PK`; `PK = 00` |
| J. Otra | abierta |

No se declara ninguna familia cerrada para el watchdog de v3.6.3. Lo que sí queda cerrado es la **incapacidad de
medirla** en ese build, y eso ya está corregido en el árbol.

## 6. Cambios de esta fase

1. `firmware/hal/fm1_irq.h`: el contador pasa a `extern`, con el razonamiento y el defecto escrito al lado.
2. `firmware/src/audio.c`: la única definición, en `.noinit`, junto a `fm1_c1_beat`.
3. `tests/irq_cross_tu_test.py` (nuevo, HOST): compila las dos formas y lee los objetos con `nm`; prueba el defecto y
   la corrección, y que una segunda definición no enlaza. Registrado en `tests/run_tests.sh`.
4. `tests/irq_guard_test.py`, `tests/irq_priority_test.py`, `tests/irq_depth_boot_test.py`: ahora exigen que el
   header **declare** y que `audio.c` **defina**, en vez de exigir el `static` del header.

## 7. Tests corridos en esta fase (HOST)

```
tests/irq_cross_tu_test.py     ok  (defecto: un byte por objeto; corrección: uno para la imagen; segunda definición no enlaza)
tests/irq_guard_test.py        ok
tests/irq_priority_test.py     ok
tests/irq_depth_boot_test.py   ok
tests/hang_capture_test.c      ok
tests/hang_family_test.c       ok
tests/crash_part_test.c        ok
tests/crash_stability_test.py  ok
tests/crash_family_page_test.py ok
tests/persistence_test.c       ok  (16/16 máscaras + reintento)
```

No corridos aquí, y por qué: `./build.sh` (pi32v2 es un ELF de Linux), `web/emu/build.sh` (sin emsdk), y cualquier
prueba sobre la unidad (prohibido escribirle flash).

## 8. Recursos

Medidos con los artefactos de CI: `core + unattributed` 60 778 / 60 700 (**+78**, rojo, ajeno a esta fase: el
contador no cambia `.text`), `graph (the pages)` 117 020 / 117 020 (0 libres), `noinit` 15 652 / 15 696 (44 libres).
El cambio de esta fase es **0 B de XIP**: un byte de dato que ya existía, en la misma dirección.

## 9. Fase 2 — instrucciones exactas

1. Publicar v3.6.9 con este árbol (cuando el cap de `core + unattributed` baje; ver §12 del doc de Fase 3: el gasto
   está en archivos que ningún módulo nombra, no en `main.c`).
2. Con esa versión en la unidad, una captura nueva del mismo patrón trae `MASCARA` o `CHIP DETENIDO` en la fila SP y
   `/XIP` en la fila ID: eso separa la familia A de la G en la primera foto, sin más instrumentación.
3. Si vuelve a aparecer una excepción de CPU, pedir la foto de la página 2 (`TR` + `STKT`): con `etm[0]` se decide si
   la palabra que `draw_graph` devolvió era válida.
4. Ninguna captura nueva se decodifica con el ELF de otra versión: el build de cada tag está a un `workflow_dispatch`.

## 10. Riesgos que quedan

- R1: `motion`/`morph` restauran `icfg` entero sin pasar por el contador (§4). No hay evidencia de que pase dentro de
  una sección enmascarada; un test de host puede provocarlo.
- R2: el contador es de core 0. Si una fase futura enmascara interrupciones en core 1, hace falta un segundo byte.
- R3: la familia del watchdog de v3.6.3 sigue **sin demostrar**. Este documento no la cierra.
