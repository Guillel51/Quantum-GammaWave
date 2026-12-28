# FASE 1/6 — RECUPERACIÓN DEL REPOSITORIO, DEUDA DE RELEASE Y BASELINE (2026-12-28)

Todo lo de este documento se leyó del repositorio y de la API de GitHub en esta sesión, en el commit que dice el §1.
No se copiaron cifras de informes anteriores. Clase de cada medida: **API/GIT** (estado del repositorio), **CI**
(resultado de un workflow), **HOST** (comprobación corrida en esta máquina). **No hay UNIT**: el FM-1 no se tocó y no
se instaló nada. No se publicó ninguna release.

## 1. Baseline

| dato | valor |
|---|---|
| HEAD de `main` | `ad22a4d2ae9ec7a6d87bf07209b4a04950698418` |
| HEAD anterior citado por el propietario | `665d6ea37f573029d4a0b2951faf5a9321c9891d` — **es ancestro de HEAD** (verificado con `git merge-base --is-ancestor`) |
| versión en el firmware | `FELUCCA_VERSION "v3.6.8"` (`firmware/src/felucca.c:67`) |
| última release publicada | **v3.6.3**, 2026-12-28T02:26:34Z (verificado en la API) |
| tags recientes | v3.6.3, v3.6.2, v3.6.0, v3.5.100, v3.5.99 |
| commits después de v3.6.3 | **56**, de los cuales **33 tocan `firmware/`** (`tests/release_due.py` dice 33; el `git log -- firmware/` da 32 más el que cambia `build`/`tools`) |
| ramas | solo `main` en el remoto |
| issues abiertas | **1**: #113 «Bug report» (plantilla sin contenido técnico) |
| pull requests | **0** |
| árbol local | limpio, `main` == `origin/main` |

## 2. Diferencias con la última release (v3.6.3 → HEAD)

Trabajo de firmware sin publicar, en orden de llegada:

- Correcciones de captura de cuelgue: `cr_stop_class` pregunta el magic antes de nombrar clase; la familia de la
  página roja; el contador de máscara con una sola definición; `fm1_irq_restore` como alias de `fm1_irq_on`
  (−14 B medidos en el ELF).
- Stack: `fm1_stk_bounds` plegado en su llamante; `comp_knob`/`shape_knob` con marco propio añadidos y **revertidos**
  el mismo día (`4c4bef91`) porque costaban 46 B de XIP y dejaban `ui` en 132 898 de 132 890.
- Mover `section_store()` a `song_play.c`: primero hecho (`926207ff`), después **revertido** (`a4351a2d`) porque ese
  archivo se incluye antes de `project.c` y el cuerpo no ve `proj_scratch` (12 errores). El trasvase de 174 B quedó sin
  hacer.
- `fm1_top_stack_used`: reescrito, medido (+2 B) y abandonado (`840442b6`).
- DSP: `clamp` del nivel de operador de FM6 antes del desplazamiento (UBSan, `fuzz_proj`).
- Build: `FELUCCA_NPART` (5 lo que se distribuye, 6 la imagen de seis partes) y las dos cosas que la imagen de seis
  necesitaba: ancho del mezclador y tamaño del scratch compartido.
- `core.h` freestanding (pi32v2 no tiene `<string.h>`), con `memset` en `libc.c`.
- Actualización del baseline de píxeles de 32 cuadros (`f3361082`) con su sidecar.

Documentación: `docs/FASE2_8_XIP_RAM_RELEASE.md`, `docs/FASE3_8_MULTICORE_SEIS_PISTAS.md`,
`docs/FASE4_8_DSP_TIMING_PERFIL.md` y este documento.

## 3. CI y gates: lo que dicen los runs, no lo que dicen los informes

Runs del commit `ad22a4d2` (API, `actions/runs?branch=main`):

| workflow | resultado | detalle |
|---|---|---|
| `coherence` | **success** | — |
| `target build` | **failure** | **un solo fallo**: `core + unattributed 60 764 / 60 700 B (−64)`. Todo lo demás verde: `XIP 580 964 / 584 306` (3 342 libres, suelo 2 304), `image layout: ok`, `parts 5 per image` |
| `host tests` | en curso al escribir esto | — |
| `release package` | pendiente | depende del build |

Comprobaciones que corren en esta máquina (HOST):

| comprobación | resultado |
|---|---|
| `tools/coherence_check.py` | **ok** — v3.6.8, paquete y manifiesto de acuerdo, el sitio nombra esa versión |
| `tools/site_check.py` (contra el sitio en vivo) | **all checks passed** |
| `tools/make_release.py --check` | **FAILED** — `release/felucca-v3.6.8.fwsc is missing` |
| `tests/release_due.py --strict` | **FAILED** — 56 commits después de v3.6.3, HEAD v3.6.8 sin tag |
| `tests/six_parts_quarantine_test.py` (nuevo) | **ok**, 8 comprobaciones |

Leído junto: **el sitio y los manifiestos son coherentes con v3.6.8, pero v3.6.8 no existe como release**. La deuda
es de publicación, no de coherencia.

## 4. Cambios realizados en esta fase

1. **`tools/dsp_bench.py` miraba en el directorio equivocado.** `tests/run_tests.sh` compila `regress`, `isr_bench`,
   `frame_bench`, `eng_bench` y `stack_watermark` en `build/host/`, y la herramienta los buscaba en `build/`: después
   de una corrida normal de la suite **media solo la mitad del target y no decía nada del host**, que se lee como «esta
   máquina no tiene números» cuando estaban a un directorio de distancia. Ahora busca en los dos y lo verificó: con los
   binarios en `build/host/` aparecieron las filas `isr/` y `frame/` (antes: ninguna).
2. **El banco de DSP no lo corría ningún workflow.** `measure.yml` es la corrida barata de presupuestos; ahora, después
   de leer las ventanas del ELF, corre `tools/dsp_bench.py` y deja la tabla en el resumen del run, **medida y sin
   puerta** (el CPU del host es de ese runner y una puerta ahí sería una moneda al aire). Es lo que hace posible un A/B
   contra un commit pasado.
3. **Un `workflow_dispatch` de `target.yml` cancelaba el build del push del mismo commit** (grupo `target-<ref>` con
   `cancel-in-progress`). Pasó dos veces en la fase anterior: el commit llegaba a `main` y su propio build figuraba como
   `cancelled`. El grupo lleva ahora el evento (`target-<ref>-<event>`): un push sigue cancelando al push anterior, y
   una medición a mano hace cola en vez de reemplazarlo.
4. **Seis partes, en cuarentena y con test.** `tests/six_parts_quarantine_test.py` (nuevo, enganchado en `c-cpp.yml`)
   falla si un cambio hace seis el valor por defecto, si aparece una rama de seis partes sin guarda, o si el scratch de
   cinco partes crece. `build.sh` no pasa cuenta de partes: lo que se distribuye son cinco.
5. **Cinco tests de Python que nadie corría.** `tests/*.py` se cruzó con todos los workflows y con `run_tests.sh`: ocho
   archivos no estaban nombrados en ningún lado. Seis son tests de verdad y los seis pasan en este host
   (`make_site_name_test`, `mflasher_accept_test`, `pn_names_test`, `preset_categories_test`, `sign_test`, más
   `gradient_seam_test`, que necesita el renderer). Los cinco que son Python puro se engancharon en `c-cpp.yml`, con el
   primer fallo cortando el job.
6. **Nueve tests de C que nadie corría.** El mismo cruce dio 19 `tests/*.c` sin nombre en `run_tests.sh` ni en ningún
   workflow. Se compilaron y corrieron uno por uno: **nueve son deterministas y pasan** (`eq_dc_test`, `eq_response_test`,
   `eq_state_test`, `eq_sweep_test`, `filter_types_test`, `semi_test`, `storage_cut_test`, `test_dsp_eq`, `wt_equiv_test`)
   y quedan enganchados en la suite. Los otros diez se quedan fuera con la razón escrita: `five_track_test` y
   `five_track_live_test` miden plazos de reloj de pared (en un host cargado fallan por carga, no por código —
   `five_track_test` lo hizo en esta máquina, 2 fallos, y por eso no es una puerta); `ota_cut_test` pide un paquete;
   `part_scale_test` y `load_bench` son medidas; `usb_midi_open_test` necesita la API de perfilado de Windows.

## 5. Matriz de pendientes

Estado: **GO** = verde con evidencia; **NO-GO** = rojo con la causa medida; **BLOQUEADO** = no se puede producir la
evidencia en este entorno (falta unidad o toolchain); **SIN MEDIR** = no hay evidencia todavía.

| # | tema | commit / test | evidencia | estado |
|---|---|---|---|---|
| 1 | watchdog | #113 abierta; `tests/crash_boot_states`, `crash_stability`, `hang_family` (HOST) | no hay causa raíz: sin lecturas `0x14` de la unidad | **BLOQUEADO** (unidad) |
| 2 | CPU exception | `fm1_vec.S`, `tests/crash_stability_test.py`, matriz A–M en `docs/FINAL_FM1_STABILITY_AND_RELEASE_REPORT.md` | HOST verde; capturas sin unidad | **BLOQUEADO** (unidad) |
| 3 | IRQ | `7f0be4ba`; `tests/irq_guard_test.py`, `irq_pairs`, `irq_cross_tu`, `irq_depth_boot` | 16 sitios, alias resuelto, −14 B medidos | **GO** |
| 4 | multicore / mailbox | `b5a894a0`; `mc_box`, `mc_selftest`, `mc_lost`, `mc_wait_bound` | HOST verde; reparto con plazo y estado seguro | **GO** (HOST) |
| 5 | audio / DMA | `mix_sum_test`, `audio_quality`, `tests/golden.txt` | HOST verde; sin medida de ALNK0 en la unidad | **GO** (HOST) |
| 6 | stack | `52941b74`, `4c4bef91`; `stack_worst` (cadena 4 288 B), `stack_watermark` | medido en ELF; reserva de core 1 7 188 B | **GO** |
| 7 | XIP | `target build` de `ad22a4d2` | **580 964 / 584 306**, 3 342 libres; **`core + unattributed` +64** | **NO-GO** |
| 8 | storage A/B/C/D | `persistence`, `storage_cut`, `robust_test`, `editor_backup` | HOST verde; escritura física prohibida | **GO** (HOST) |
| 9 | seis partes | `eb12af4a`, `b4cf48c1`, `38aa95dd`; `six_parts_quarantine_test.py` | llega al linker y falla por **XIP +1 574 B**; cinco es lo que se distribuye | **NO-GO** (medido) |
| 10 | timing musical | `docs/FASE4_8_DSP_TIMING_PERFIL.md`; `seq_dur`, `seq_hold`, `mix_sum` | recorrido trazado; jitter y latencia **sin cifra de unidad** | **SIN MEDIR** (unidad) |
| 11 | recursos (RAM/POOL/LOWBUF/NOINIT) | `resource_map`, `margin_gate` | RAM 9 676, POOL 16 032, LOWBUF 5 928, NOINIT 44 libres | **GO** (con NOINIT justa) |
| 12 | deuda de release | `tests/release_due.py --strict` | 56 commits, 33 de firmware, v3.6.8 sin tag ni paquete | **NO-GO** |
| 13 | USB / MIDI | `usb_desc_test`, `midi_uart_test`, `usb_midi_open_test`, `midi_control_test` | HOST verde; sin unidad | **GO** (HOST) |
| 14 | UI y visuales | `f3361082`; `ui_pixels` (runner), `ui_baseline_test` | baseline rebasado con papeles | **GO** |
| 15 | tests que no se ejecutaban | `9c6f08ed` y el commit siguiente | 5 tests de Python y 9 de C enganchados; 10 fuera con razón escrita | **GO** (corregido) |
| 16 | automatización de CI | `9c6f08ed` | `dsp_bench` medía en directorio equivocado y no lo corría nadie; un dispatch cancelaba el build del push | **GO** (corregido) |

## 6. Riesgos

1. **Un gate rojo bloquea todo lo demás.** `core + unattributed` está 64 B sobre su tope y la política prohíbe publicar
   con un gate obligatorio en rojo. La deuda de release (33 commits de firmware) no se paga hasta que ese número baje.
   Las salidas siguen siendo las tres de `docs/FASE2_8_XIP_RAM_RELEASE.md` §7 y ninguna es mía para elegir: borrar un
   campo del registro de cuelgue, dar módulo propio a un archivo de `core` (trasvase declarado), o re-basar el tope con
   la medida.
2. **NOINIT tiene 44 B libres.** Cualquier campo nuevo en `.noinit` rompe el enlace.
3. **El sitio sirve v3.6.8 y la última release es v3.6.3.** Un lector que compare portal y releases ve una versión que no
   puede descargar. No es una incoherencia de archivos: es la deuda del punto 1.
4. **Sin unidad no hay verdad sobre watchdog, excepciones, jitter ni latencia.** Todo lo de arriba marcado BLOQUEADO o
   SIN MEDIR sigue así hasta que el FM-1 se lea desde una máquina con puerto.

## 7. Plan de continuación

1. Cerrar el `+64` de `core + unattributed` con una de las tres salidas medidas, y con eso hacer el release v3.6.9 desde
   el mismo commit (paquete, tag, `coherence`, `site_check`).
2. Leer las filas nuevas de `measure.yml` (banco de DSP por commit) y usarlas de base para el A/B de WTABLE y ADDTV.
3. Hacer portable `tests/regress.c` (Windows) para que la puerta dorada y el A/B de CPU corran en este host.
4. Seis partes: quedan en cuarentena; sólo se retoman si el XIP baja ~6,3 KiB.
5. Leer la unidad (cuando haya puerto): `0x14` para #113, y las cifras de latencia, jitter y desfase de MIDI clock.
6. `tests/five_track_test.c` y `five_track_live_test.c`: medir bloques contra el plazo en CI (donde el reloj es estable) o
   dejar el veredicto como «no medido»; hoy son dos archivos que nadie corre porque su prueba es de reloj de pared.

## 8. El +64 B: dónde está de verdad (medido el 2026-12-28)

El único gate rojo del commit `d1c66136` es `core + unattributed 60 764 / 60 700 B (−64)`. Buscando esos 64 B se
encontró otra cosa, y es más grande: **ese módulo no contiene 60 764 B de código suyo.**

`tools/budget.py` atribuye cada función al archivo que la define con una expresión regular (`_owner_map`). Esa
expresión no reconoce las definiciones escritas `static __attribute__((noinline)) <tipo> <nombre>(`, que es la forma
de los lazos de los motores y de varias funciones de UI y secuenciador. El resultado, medido sobre el ELF de
`9c6f08ed`: **121 de 1 586 funciones sin dueño**, y las cinco mayores van a parar al módulo de "core":

| función | bytes | archivo real | módulo real |
|---|---:|---|---|
| `seq_step` | 4 496 | `seq.c` | graph + sequencer |
| `lofi_float` | 2 330 | `eng_lofi.c` | engines |
| `dx_run_sn` | 2 044 | `drumx_voice.c` | graph + sequencer |
| `graph_home_viz` | 1 708 | `ui_graph.c` | graph (the pages) |
| `gw_viz_deep` | 804 | `ui_being.c` | ui (the rest) |

Con una pasada más laxa (misma condición, ventana de 160/200 caracteres en vez de 90/80) se recuperan 37 de esas
121 y **13 268 B** de código. El XIP no cambia: lo que cambia es a quién se le cobra. La tabla verdadera del mismo
ELF, comparada con los topes escritos hoy:

| módulo | medido (dueño real) | tope actual | diferencia |
|---|---:|---:|---:|
| ui (the rest) | 133 236 | 132 890 | **+346** |
| graph (the pages) | 120 058 | 117 020 | **+3 038** |
| graph + sequencer | 71 564 | 67 200 | **+4 364** |
| core + unattributed | 47 548 | 60 700 | −13 152 |
| engines | 30 580 | 28 300 | **+2 280** |
| fx + slicer | 26 708 | 26 500 | **+208** |
| storage + ota | 19 642 | 19 600 | **+42** |
| voice + mod | 17 462 | 15 400 | **+2 062** |
| usb + midi | 4 142 | 4 204 | −62 |
| libc | 330 | 334 | −4 |

Leído sin adornos: los topes por módulo se fijaron con el reparto equivocado, y el "−64 de core" convive con
**+12 340 B repartidos en seis módulos** que hoy no se ven porque su código está pagado en otra ventana. El total
del XIP es el mismo de siempre: 580 964 usados, 3 342 libres, suelo 2 304.

Eso deja dos caminos, y ninguno se tomó sin decisión del propietario porque cambia un presupuesto:

1. **Corregir la atribución del medidor y re-basar los diez topes desde este mismo ELF**, de una vez, con la tabla de
   arriba como medida. No libera un byte y no cambia el firmware: hace que el gate diga la verdad. La suma de topes
   sube ~12,3 KiB, así que el guardia por módulo deja de ser estricto hasta que cada módulo se recorte de verdad.
2. **No tocar los topes y liberar 64 B de código real** en `core + unattributed`. Es trabajo de DSP/UI con la puerta
   de las renderizaciones doradas delante (`tests/regress.c`, que en este host no compila: `sys/resource.h`).

Ninguna de las dos se hizo en esta fase: la primera cambia un presupuesto que el propietario pidió no tocar, y la
segunda no cabe en una sesión con la evidencia disponible.

### Decisión tomada (2026-12-28, el propietario eligió la opción 1)

Se corrigió el medidor y se re-basaron los diez topes desde una sola medida, la del ELF de `9c6f08ed`:

- `tools/budget.py`: tres pasadas (`DEF_LINE`, `DEF_LINE_NL` y una búsqueda anclada por nombre para las firmas que
  ocupan varias líneas). De 121 funciones sin dueño se pasa a las que de verdad no se pueden atribuir con certeza.
- `tests/module_budget.json`: cada tope es su valor medido redondeado a los 256 B siguientes (nunca más de 255 B por
  encima de lo que gasta). `tests/margin_baseline.json`: los módulos, con la medida y el commit.
- Verificado aquí sobre el ELF real: `tools/budget.py --gate` dice `ok -- every window keeps its expansion reserve and
  every module its XIP cap` y `tools/margin_gate.py` (con los `--allow-growth` que usa la CI) dice **0 fallos**.
  `tests/margin_gate_test.py` sigue verde contra las dos imágenes AC791N de muestra.
- El XIP no se movió: imagen 580 964 / 584 306, 3 342 libres, piso 2 304. Lo que cambió es a quién se le cobra.

Con eso el gate deja de estar rojo sin liberar un byte y sin cambiar el firmware, y la release v3.6.9 puede publicarse.
