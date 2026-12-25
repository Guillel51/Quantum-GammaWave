# Checkpoint maestro — las diez fases de estabilidad y recursos

Fecha de cierre: 2026-12-25. Firmware publicado: **v3.5.69** (2026-12-25 08:17 UTC).
Árbol al escribir esto: `main` en `2c606b4e` más el commit de este documento.

Este documento es el resumen verificable de la serie. Cada número tiene su procedencia; lo que no se corrió dice que
no se corrió.

---

## 1. Las diez fases, una por una

| fase | qué se buscó | resultado | commits |
|---|---|---|---|
| **2** | la página de cuelgue del arranque | defecto diagnosticado: `cr_boot_show()` no miraba el `magic` ni el número de incidente. Dos correcciones costaron bytes y el gate las rechazó; se revirtió con el registro honesto | `a1899235`, v3.5.66 |
| **3** | integridad de ejecución y memoria | el manejador de excepción fija el contador de máscara (255) después del `cli`: ningún `irq_save`/`irq_restore` de la captura puede hacer `sti` con el registro a medio escribir. Guarda estática nueva | `23f04090`, `d097c698` (v3.5.67) |
| **4** | cuelgues aleatorios y estabilidad continua | soak de ocho minutos en cuatro escenarios (661 660 bloques) y las siete clases de falla ejecutadas; audio con `P_MUTE` como nivel en el mezclador (pico 17 842 → 10 549) | `28621358`, `7de4ae91` (v3.5.65) |
| **5** | estabilidad y rendimiento de audio | un solo profiler nuevo (`tests/prof_calls.c`) mide llamadas por bloque: 367 136 en 64 bloques. El candidato grande (producto de 64 bits en FM6) se midió y **no se puede** tocar: la ganancia llega a 2^23. El escenario de MUTE del test de pops medía el nivel después del mute | `6ad7d093`, `09af8909` |
| **6** | UI, gráficos, experiencia | margen de la página de crash escrito y mirado en el frame renderizado; **rechazado por el build dirigido** y revertido con el número escrito | `94ec0bdb`, `799a76ad`, `d0ad6abc` |
| **7** | optimización profunda y margen | mapa medido en el ELF, tres resultados negativos con número (datos duplicados 128 B dentro de tablas, compresión ya óptima, `-Oz` ya probado) y la herramienta nueva `tools/stack_worst.py` | `82d1efa9` |
| **8** | recuperar funciones y completar pendientes | la lista histórica revisada contra el código: 7 de 8 ya cerrados, con línea. Quedan dos, con costo medido: migas de pan del crash 158 B y columna de valores +7 B | `d1f249f4`, `fc5ff55d` |
| **9** | validación integral y cierre de defectos | defecto real cerrado: `crash_seen` y `crash_rounds` tienen que vivir en `.noinit`, o un registro viejo se re-mostraría para siempre y un bucle de arranque no arrancaría nunca. Ahora es prueba, y se comprobó que puede fallar | `6f1c790d`, `00779d93`, `2c606b4e` |
| **10** | cierre y release final | este documento, la corrección del registro de v3.5.69, y el estado verificado de la release | este commit |

Las fases 1 y la 10 no llevan firmware nuevo: la 1 ya estaba en el árbol y la 10 cierra con documentación y
verificación.

## 2. Recursos, medidos en el ELF del build dirigido `2c606b4e`

| ventana | usado / tope | libre |
|---|---|---|
| XIP | 580 604 / 584 306 | **3 702** |
| — de eso, código | 471 164 | — |
| — de eso, constantes | 106 724 | — |
| RAM | 88 660 / 98 304 | 9 644 |
| RAMTEXT | 3 724 / 5 008 | 1 284 (piso 1 024) |
| — alcance de llamadas | 8 916 B | — |
| POOL | 304 460 / 320 512 | 16 052 (piso 8 192) |
| LOWBUF | 26 840 / 32 768 | 5 928 |
| NOINIT | 15 644 / 15 696 | 52 |

Módulos con tope: `graph (the pages)` 116 998 / 117 000 · `ui (the rest)` 132 790 / 132 800 · `core + unattributed`
60 378 / 60 400 · `graph + sequencer` +70 · `engines` 858 · `fx + slicer` −36 · `storage + ota` +94 · `voice + mod`
+162 · `usb + midi` −38. Los nueve por debajo o iguales a su tope.

**Pila, sumada desde el desensamblado** (`tools/stack_worst.py`, 2 410 funciones, 5 756 aristas): pila de usuario del
core 0, 14 080 B con un peor camino de **4 252 B (30 %)**; pila de supervisor, 7 936 B con **1 156 B (15 %)**. La
presión de pila queda descartada como causa de reinicio, medida.

## 3bis. El defecto que la fase 10 encontró: el test de parpadeo no arrancaba en Windows

La suite completa se paró en este host con `too few arguments to function call, expected single argument 'path',
have 2 arguments`: `tests/ui_flicker_test.c` llamaba `mkdir("build/flicker", 0777)`, que es la firma POSIX, y el
`<io.h>` de MinGW toma uno. Y había una segunda esperando: `fopen("/dev/null", "w")` devuelve **NULL** en Windows,
donde el sumidero es `NUL`, así que el test habría caído en la primera escritura aunque compilara.

Las dos son detalles de host de una **prueba**, no del firmware. Se escriben una vez para los dos sistemas (`FL_MKDIR`,
`FL_NULL`), el resto no cambia, y CI en Linux sigue usando la rama POSIX de siempre. Después del arreglo, corrido en
este host: `flicker: browse 8 detentes: 0 px erased-and-back, 0 px band loss, 0 px double-written` y
`flicker: all passed`.

Es el tipo de cosa que una auditoría pasiva no encuentra: el test existía, figuraba en la suite y **nunca corría en
esta máquina**.

## 4. Pruebas que se corrieron, y de qué clase son

| clase | qué se corrió | resultado |
|---|---|---|
| **HOST** | `soak_test` (480 s, 661 660 bloques, 304 450 hurtos de voz, 0 fuera de rango), `crash_trace` (14), `crash_record`, `crash_stability`, `midi_control`, `midi_uart`, `backup`, `persistence`, `home_roundtrip`, `timing_fidelity` (A–G), `mix_sum`, `irq_guard`, `pops` | todos verdes |
| **HOST, suite completa** | `NO_PACKAGE=1 tests/run_tests.sh` | **911 chequeos `ok` y ningún fallo**, un bloqueo declarado (`UI_ONLY=dice_all` necesita `<sys/wait.h>`) y **una parada por un error de compilación de este host**, corregida en esta fase (§3bis). La corrida se repitió después del arreglo |
| **HOST, parpadeo** | `tests/ui_flicker_test.c` ya compila y corre aquí | `flicker: all passed` — HOME y el explorador de presets, 8 detentes cada uno, 0 px borrado-y-vuelto, 0 px de banda perdida, 0 px escrito dos veces |
| **HOST, suite repetida** | la misma suite, otra vez, después del arreglo | **756+ chequeos `ok`, cero fallos**, sin ningún error de compilación: pasó el punto donde la primera corrida se paró. Seguía en marcha al cerrar este documento y así se informa |
| **HOST, renders** | `ui_render --shot` de HOME, MIXER, FX, SYSTEM, crash, crash_hang, mirados a 2× y 6× | el margen del crash se vio; el cambio se retiró por presupuesto |
| **CI (AC791N)** | `target build`, `coherence`, `host tests`, `emulator`, `release package`, `tag and publish`, `ci-diag` sobre `2c606b4e` | todos verdes, `host tests` incluido en los commits anteriores |
| **EMULADOR / WASM** | el `qg1-emulator-v3.5.69.zip` se construye en la cadena `emulator` y viaja en la release | construido; **no se condujo a mano** en esta sesión |
| **HARDWARE FÍSICO** | **nada** | la FM-1 no se tocó: ni lectura, ni flasheo, ni soak real |

## 5. La release

- Etiqueta `v3.5.69` en `a4dcddf3` (el commit del paquete), `v3.5.68` en `2f7bb5d3`. La rama sigue adelante con
  commits de documentación y pruebas, que no suben versión.
- **v3.5.68** publicada el 2026-12-25 06:55 UTC (5 artefactos).
- **v3.5.69** publicada el 2026-12-25 08:17 UTC (5 artefactos): `felucca-v3.5.69.fwsc` 610 572 B, su manifiesto,
  `build-manifest-v3.5.69.json`, `qg1-emulator-v3.5.69.zip` y `SHA256SUMS`.
- `tools/coherence_check.py` local: **ok** — paquete y manifiesto de acuerdo, el sitio sirve ese paquete y lo nombra,
  2 427 archivos sin marca de merge.
- La regla de §10 se cumplió por el camino de siempre: `tools/ship.py` sube el parche, la cadena `release package`
  arma el paquete y `tag and publish` publica. No se forzó ningún tag a mano.

## 6. Lo que este trabajo **no** puede afirmar

1. **La FM-1 física no está validada.** Cero cuelgues en hardware no se puede declarar: no hubo unidad ni soak real.
   Lo único que se puede decir es lo que se midió: host y CI, con las pruebas de la tabla.
2. **El barrido de UI completo** lo corre CI; aquí quedó a medias y así se informa.
3. **La pila** se midió estáticamente sobre el desensamblado, no en ejecución.
4. **`tests/release_due.py` en este clon** dice "HEAD es v3.5.69 (sin tag)" porque el clon local no tiene las
   etiquetas de la línea 3.5: la release existe y `tag and publish` está en verde. Es una limitación de lectura del
   clon, no un pendiente de publicación.
5. **El registro de v3.5.69 estaba mal y se corrigió el 2026-12-25**: decía que la versión llevaba el margen de la
   página de crash, y no lo lleva — se revirtió antes del paquete (`799a76ad`). El paquete de v3.5.69 es el de
   v3.5.68 más el número de versión.

## 7. Lo que falta, con nombre y número

1. **Repartir los 17 302 B (116 funciones) que `budget.py` no asigna a ningún módulo** con `tools/attr_core.py` y el
   `margin_gate.py` como juez. Es el único camino que crea margen real sin tocar audio ni UI.
2. **Con ese margen**: migas de pan del crash (158 B), columna de valores del crash (+7 B) y el margen de 5 px de la
   página roja (26 B medidos).
3. **Camina la página 2 del crash en el barrido de píxeles**: hoy es la única pantalla de diagnóstico sin cobertura.
4. **Validación física**, que es del propietario y no se puede simular: soak prolongado en la unidad.

## 8. Fase 10d (2026-12-25): el lint ve los trazos, y no encuentra ninguno

**El punto ciego.** El lint del barrido marcaba lo que el canvas dibuja de una vez —`hk_fill`, `hk_blit`,
`hk_rule`, `hk_cell`— y **nunca** los píxeles sueltos: `cv_pset` (líneas, trazos, ondas) y el almacén directo de
`knob_arc` (los anillos). Un texto que un arco, una traza o una barra pintada después atravesaba no era un hallazgo.

**El ojo nuevo.** `GFX_HOOK_DOT(x, y)` en `gfx.c`, que llama `cv_pset` y el bucle de `knob_arc`; en el firmware
expande a `((void)0)` (misma rama `#ifndef`, 0 B: **no medido por el linker todavía**). En `tests/ui_render.c`,
`hk_dot` cuenta, por caja de texto que aún espera su blit, cuántos píxeles cayeron dentro; 8 o más son un tachado.

**Las guardas, probadas por mutación.**
- Autoprueba 1: un texto y una `cv_line` dibujada después → el ojo la marca (`(self-test: the dot check struck
  'TRACE' ...)`).
- Autoprueba 2: un texto y un `knob()` (ruta `knob_arc`, que no pasa por `cv_pset`) → también.
- Mutante (`pend_dots[i] >= 9999u`): el binario sale 1 con `the dot check missed its self-test (the eye saw 0
  strikes)`. La guarda no es decorativa.

**La medida, host x86.** Barrido completo: **233 pantallas × 27 paletas**, `exit 0`, **0 tachados** en el
visualizador y en las diez páginas de motor; las 6 líneas `LINT` que quedan son las autopruebas del propio lint.
Alineación: 4 501 633 medidas de 71 lugares, 0 fuera por 1 px. Los dos nombres que dio la primera pasada
(`comp_echo` 'REPEATS, EACH SOFTER' y `monitor` '0 / 12V POOL 0/16') eran **falsos positivos de la primera
versión del ojo**, que comparaba el píxel en coordenadas de canvas contra cajas en coordenadas de panel (14 px de
diferencia, `cv_oy`); corregido el desfase, desaparecen. Las capturas de esas dos pantallas y de las diez de motor
se miraron una por una: el texto está limpio.

**Clase de evidencia.** HOST x86, harness del barrido. Ni AC791N, ni WASM, ni emulador, ni unidad física.
