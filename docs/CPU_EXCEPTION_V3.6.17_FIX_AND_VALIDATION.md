# CPU EXCEPTION v3.6.17 — CORRECCIÓN Y VALIDACIÓN (FASE 3/3, 2026-12-30)

Cierre de las tres fases del incidente `CPU EXCEPTION v3.6.17`. Continúa los documentos
`docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md` (Fase 1), `docs/FASE2_P0_CAPTURE_PART_2026-12-30.md` (Fase 2) y
`docs/FASE3_P0_CANDIDATO_Y_VALIDACION_FISICA_2026-12-30.md` (candidato y protocolo físico).

Clases de evidencia: **[HOST]** = compilado/ejecutado en este PC con clang 23; **[ELF AC791N]** = símbolos, secciones o
manifiesto de un build de destino; **[CI]** = workflow de GitHub Actions; **[WASM/EMU]** = emulador;
**[NO MEDIDO]** = necesita la unidad FM-1. **No se flasheó, instaló ni tocó la unidad del propietario.**

## 1. Captura original

Se conserva sin cambios en `artifacts/forensics/v3.6.17/` (con `SHA256SUMS.txt`): `transcript_raw.txt`,
`transcript_normalized.txt`, `decode.txt`, los cuatro extractos de desensamblado, `symbols.txt`, `elf_symbols.json`,
`felucca.elf`, `felucca.map` y `manifest.json`. El paquete y la imagen de v3.6.17 están en `release/`
(`felucca-v3.6.17.fwsc`, SHA-256 `fb448061ac016eca573f263d1e0f00a0ffe2e114a5ade1fe744d81df792786bd`;
`felucca.bin` 581 168 B, `ae12bc1d…bc10`).

Registro v3.6.17 (foto de la unidad, 96 B; lectura completa en `decode.txt`):

| campo | valor | lectura |
|---|---|---|
| `vec` | 1 | CPU EXCEPTION (stub `fm1_fatal_stubs+6`) |
| `pc` (`reti`) | `0x02871310` | normalizado `0x02071310` = `graph_slicer+0x128` (bit 23 = PC flag) |
| `rets` | `0x0201407A` | `fm1_alnk0_irq+0x18`, retorno del `call fm1_ticks` en `0x02014076` |
| `usp` | `0x01C799DC` | dentro de la pila de usuario `[0x01C76900, 0x01C7A000]` |
| `emu` | `0` | sin bit de pila (bit 3 = 0) |
| `dbg` | `0x00001000` | solo bit 12: PC limit de core 0 |
| `nested` | `0x00` | **PART**: sin `FULL`, sin `NESTED`, sin `USP`, sin marcas |
| `core` / `reset` | 0 / `0x01` | core 0; POWER-ON |
| `etm[3]` | `0x53544B54` | centinela `STKT` intacto: el tail XIP no escribió la traza |
| `etm[1]` / `etm[2]` | `0xE92B6792` / `0x8118E040` | restos de la corrida anterior (no son direcciones de la imagen) |
| `icfg` | `0xE24F009B` | empaquetado del tail de la corrida anterior (no es `SFC_CON` de este fallo) |
| página | `PART`, `MASCARA`, `GR 22` | campos del tail mostrados como actuales aunque son del run anterior |
| PV | `-1281943912 C5131BBC` | registro previo (count `0xB3971698`, pc `0xC5131BBC`), no de este incidente |

## 2. PC y RETS simbolizados

Contra el ELF exacto de v3.6.17 (`felucca.elf`, SHA-256 `0a8bca3e…4fe11`; MAP `36839c52…48309`):

- `pc` normalizado `0x02071310` = `graph_slicer` (`0x020711e8`, tamaño `0x412`) `+0x128`; instrucción
  `2071310: 04 8a goto 0x2071326`; 2-byte alineada, dentro de `.text` (`[0x02000120, _etext 0x0208d438]`) y de
  la ventana PC de guarda.
- `rets` `0x0201407A` = `fm1_alnk0_irq` (`0x02014062`, tamaño `0x226`) `+0x18` = retorno del `call fm1_ticks`
  (`0x02001b76`, hoja, tamaño `0xa`) en `0x02014076`; la instrucción en `rets` es `r7 = r0`.
- `isr_alnk0` (wrapper asm, vector 11) en `0x0207331e`; `_ecode` `0x02073330`; `_etext` `0x0208d438`;
  `_rt_start`=`_rf_start` `0x01c75470`; `_hot_end` `0x01c76378`; `fm1_fault_c` `0x01c754f2` (0xEE);
  `fm1_fault_tail` `0x02001b80` (0x17E); pilas `_ustack_lo` `0x01c76900`, `_ustack_top` `0x01c7a000`,
  `_sstack_lo` `0x01c7a100`, `_sstack_top` `0x01c7bf80`.

## 3. Causa raíz

Se separan dos cosas que la captura no permite mezclar:

1. **Demostrado (código + registro + HOST): por qué la captura quedó PART y sorda.** El bloque RAM de v3.6.17
   llamaba al tail XIP solo si `(int32_t)SFC_CON > 0`. Con XIP encendido y el bit 31 de `SFC_CON` (parte ocupada:
   recarga de línea de caché o la parte ocupada tras la propia búsqueda rechazada) el tail se saltaba: el registro
   quedaba PART sin `/XIP`, con `icfg` del run anterior y con `etm[1..2]` del run anterior. Además el bloque no
   guardaba `INISR`, ni `rete/retx` (`f[17]/f[18]`), ni el `SFC_CON` crudo. `tests/crash_v3617_fix_test.c` modela el
   manejador v3.6.17 y el v3.6.19 sobre el mismo marco: el viejo **falla** las propiedades que se piden (sin FULL,
   `icfg` viejo, sin contexto ISR, sin rete/retx, no permite decidir H1/H2); el nuevo las cumple.
2. **No demostrado: cuál fue la dirección de la búsqueda rechazada que produjo la excepción.** Siguen vivas **H1**
   (la excepción llegó dentro de `fm1_alnk0_irq`/`fm1_ticks`; `rets` es el testigo y `reti` valía el retorno de la
   IRQ) y **H2** (la excepción llegó en la tarea en `graph_slicer+0x128` y `rets` quedó de la ISR). La corrección
   no aplica clamps al PC ni cambia retornos: instrumenta el próximo registro para que H1/H2 se pueda decidir
   (`INISR`, `rete/retx`, `SFC_CON` crudo) y evita que un `SFC_CON` ocupado momentáneo convierta la captura en PART.

## 4. Corrección implementada

| # | cambio | archivos |
|---|---|---|
| D1 | Espera acotada (20 000 lecturas) al bit 31 de `SFC_CON` antes del mismo test de siempre; si el SFC sigue ocupado, PART y pedido de reset como antes | `firmware/hal/fm1_irq.h` |
| D2 | `icfg = FM1_SFC_CON_R` crudo en el bloque RAM antes de decidir el tail; el tail lo sobreescribe con `fm1_dbg_pack()` como primer store | `firmware/hal/fm1_irq.h` |
| D3 | `etm[1] = f[17]` (`rete`), `etm[2] = f[18]` (`retx`) en el bloque RAM; el tail reescribe los cuatro `etm` con la traza | `firmware/hal/fm1_irq.h` |
| D4 | `FM1_CR_INISR = 0x80` en `nested` cuando `ssp` (`f[23]`) está en `[_sstack_lo, _sstack_top)`; el tail lo conserva (`marks \| (nested & INISR)`) | `fm1_crash.h`, `fm1_irq.h`, `crash_info.h` |
| D5 | `STKT` (`etm[3] = 0x53544B54`) en **toda** captura del bloque RAM; `etm[0]` sigue siendo `*(usp)` solo si `usp` está en la pila de usuario | `firmware/hal/fm1_irq.h` |
| — | Herramienta: `layout_warning`/`explain` leen PART con STKT (contexto, rete/retx, SFC crudo) y rechazan PART sin STKT; **magic primero** (un `.noinit` frío 0xFF ya no da “FLASH WINDOW”); advertencia de ambigüedad cuando `INISR=0` | `tools/fm1_crash.py` |
| — | `tools/fm1_tr.py`: una captura PART no se simboliza como traza; con STKT simboliza `etm[1]/etm[2]` como `rete/retx` (normalizando el bit 23 de PC), con cautela si `INISR=0`; sin STKT no simboliza; verifica el magic; marca `2ND`; `PV` también en registros HANG | `tools/fm1_tr.py` |

**No se tocó**: página del crash (`ui_dxb_crash.c`; el módulo `graph` tiene 12 B libres; sigue diciendo PART y no
nombra INISR — `tests/crash_part_ctx_source_test.py` lo sostiene), prioridades de IRQ, ventanas de guarda, ventanas
XIP/flash, watchdog, topes, suelos ni allowances. El registro sigue midiendo 96 B.

**Hallazgo de la validación del diagnóstico (Fase 3/3):** `STKT` no prueba por sí solo el build. v3.6.17/18
escribían el centinela cuando `usp` estaba en la pila de usuario (estaba dentro de ese test) y la captura real de
v3.6.17 lo llevaba. Un PART con `STKT` e `INISR=0` puede ser tarea de v3.6.19+ **o** un PART viejo con `usp` en
ventana cuyos `etm[1..2]/icfg` son de la corrida anterior. `INISR=1` sí prueba v3.6.19+ (el bit no existía). La
herramienta ahora lo advierte y el protocolo físico (Fase 3 P0 §4) exige confirmar la versión de la unidad (0x15)
antes de leer RE/RX de un PART con `INISR=0`.

## 5. Commits

| commit | contenido |
|---|---|
| `cd59f526` | Fase 1: informe forense v3.6.17 y artefactos en `artifacts/forensics/v3.6.17/` |
| `71cadfcb` | revisión/simplificación de tests y extractor forense (sin firmware) |
| `7e943f18` | Fase 2: instrumentación de la captura PART (`INISR`, `rete/retx`, `STKT`, `SFC_CON` crudo, espera acotada) y lectura en `fm1_crash.py` |
| `14626f48` | instantánea XIP del ELF de `7e943f18`; cierre documentado de Fase 2 ([ELF] y [CI]) |
| `ecf6fc8c` | paquete, manifiestos y sitio de v3.6.19 (build de `14626f48`) |
| `1a381900` | asserts de ventanas de guarda en el test de símbolos y revisión de rutas de memoria con tests existentes |
| `b7300878` | Fase 3 P0: candidato v3.6.19 y protocolo de validación física en la FM-1 |
| (commit que agrega este informe) | Fase 3/3: test de regresión viejo/nuevo, matriz de diagnóstico, arreglos de `fm1_crash.py`/`fm1_tr.py`, este informe |

## 6. Tests

### 6.1 Nuevos y modificados [HOST]

| test | checks | resultado |
|---|---|---|
| `tests/crash_v3617_fix_test.c` (nuevo) | 13 | verde: el manejador v3.6.17 falla las propiedades (PART sin FULL, `icfg` viejo, sin INISR, sin rete/retx, H1/H2 indecidible); el v3.6.19 pasa (espera acotada = 20 000 lecturas, FULL al liberarse, PART con STKT/INISR/rete-retx/SFC crudo si sigue ocupado, XIP off = 0 lecturas e `icfg=0`) |
| `tests/crash_diag_matrix_test.py` (nuevo) | 35 | verde: `fm1_crash.py` y `fm1_tr.py` contra registros reales guardados (watchdog v3.5.100, replies 0x14 del 2026-12-26/27) y sintéticos para los 13 casos de §4 del pedido (PC fuera de rango, vec 1/11, RETS inválido, PART/FULL, 2ND, fallo en ISR/fuera de ISR, pila fuera de rango, TR inválido, PV con contador alto, NOINIT vacío 0xFF, registro previo válido) |
| `tests/crash_part_ctx_test.c` | 11 | verde (sin cambios) |
| `tests/crash_part_ctx_source_test.py` | 8 | verde (sin cambios; descripción del registro en `run_tests.sh` corregida: la página no se tocó) |
| `tests/crash_tool_layout_test.py` | — | verde (sin cambios) |
| `tests/fm1_crash_tool_test.py` | — | verde (sin cambios) |
| `tests/crash_v3617_symbols_test.py` | 15 | verde (sin cambios) |

### 6.2 Estrés [HOST x86-64] (lo que este host pudo correr)

| escenario | test | resultado |
|---|---|---|
| A. Audio (5 partes, 16 teclas, todo bus, MIDI, cambios de motor) | `audio_stress 20` | verde: 27 562 bloques (20 s), pico L 0.294 / R 0.285, DC −0.0000, salto máx 0.161, 0 no finitos; cpu p50 0.1 µs / p99 734.3 µs / máx 3404.2 µs (host, 1 % sobre 725 µs) |
| A. Voces / churn de presets | `stress_live_test`, `poly_stress_test` | verdes |
| A/F. 12 voces, FM, DRUM-X, FX, transporte, 4000 bloques | `soak_test` (480 s simulados) | en la suite de CI de `1a381900` verde; **no re-ejecutado localmente** en esta sesión (superó el tiempo de este host) |
| B. Multipista | `multitrack_out_test` (5 partes) | verde |
| B. Seis partes (sólo build `-DNPART=6`; la imagen publicada es de 5) | `six_parts_ready_test` | verde |
| C. DRUM-X (8 lanes, choke, MORPH, DUCK, CLIP, demos) | `drumx_test` | verde |
| D. FX + motor/preset bajo notas | `stress_live_test`, `churn_test 150` ASan/UBSan | verdes: `live: all passed`; `churn: ok, 150 iterations of engine + preset + FX + MIDI churn under held notes (65 engine switches)`, rc=0 |
| E. UI | `ui_nav_test`, `ui_flicker_test`; `regress` (goldens, salud, voces, CPU) | verdes: `nav: 14 states walked, 0 differ from a full redraw`; `flicker: all passed`; `regress`/UI pixels verdes en CI (`host tests` de `1a381900`) |

### 6.3 Contexto ISR y ventanas [HOST]

Verdes en este host: `xip_off_test.py`, `irq_priority_test.py` (TIMER5 puede anidar en ALNK0, ALNK0 no en sí
misma), `irq_depth_boot_test.py`, `flash_wait_bound_test.py`, `flash_marks_test.py`, `isr_flash_test.py` (ningún
handler alcanza flash, estado guardado ni `SFC_CON`), `render_flash_test.py` (ni `ui_draw`/`ui_leds` alcanzan flash
ni el scratch de proyectos), `audio_supervisor_test.py`, `mc_busy_test.py`, `irq_cross_tu_test.py`,
`memory_layout_test.py`; `audio_sup_test` (DMA congelado, 55 628 checks) verde en la campaña de Fase 2 con el mismo
firmware.

Peor tiempo medido en host (`[HOST x86-64]`, no es la FM-1):

- **ISR de TIMER5** (`isr_bench 200000`): 171.8 ns CPU/tick en reposo, 167.1 ns con LEDs, 165.2 ns con una
  columna de teclas (0.17 % del tick de 100 µs). La ISR de audio no tiene bench directo en host: su peor tiempo
  queda **[NO MEDIDO]** en el AC791N y en la unidad.
- **Bloque de audio**: `audio_stress 20` da p99 734.3 µs y máximo 3404.2 µs sobre 725 µs en Windows compartido
  (p50 0.1 µs). Es wall-clock de este host con ruido de SO; el presupuesto de CPU de destino lo mide
  `tests/target_budget.py` en `target build` (verde en CI para `1a381900`).

### 6.4 Lo que no se corrió en este host

- `soak_test` (480 s simulados) local: se agotó el tiempo de este host; en la suite de CI de `1a381900` está
  verde. `fx_bench` (no es gate; mide) **falló con segfault en este host Windows**; no se usó su número.
  `memory_map_test.py` sigue necesitando el `objdump` de JieLi (verde en CI). `audio_stress` se corrió 20 s
  (la suite corre 8 s).
- La suite completa `NO_PACKAGE=1 tests/run_tests.sh` de este commit se confía a CI (§7.1).

## 7. Resultados CI

| commit | target build | host tests | coherence | release package | etiqueta / publicación |
|---|---|---|---|---|---|
| `14626f48` | verde | verde | verde | verde | — |
| `ecf6fc8c` | (mismo árbol) | — | verde | — | tag and publish verde; `release v3.6.19` **rojo** (ver abajo) |
| `1a381900` | verde | verde | verde | verde | tag and publish verde |
| `b7300878` | [CI] ver §7.1 | [CI] ver §7.1 | [CI] ver §7.1 | [CI] ver §7.1 | — |
| `53904cc7` (este informe + tests/herramientas) | verde | in_progress al cerrar la sesión | verde | verde | tag and publish verde; `release v3.6.19` in_progress |

### 7.1 Estado de este commit

Medido por API de GitHub Actions para `53904cc7` (2026-12-30): `coherence` verde, `target build` verde,
`emulator` verde, `release package` verde, `tag and publish` verde; `host tests` (run 52707797796) y
`release v3.6.19` (run 52708046654) seguían `in_progress` al cerrar la sesión. `tools/coherence_check.py` y
`tools/site_check.py` locales verdes. La suite completa local no se corrió (tiempo de este host); los nuevos tests
sí se corrieron en este host [HOST]: `crash_diag_matrix_test.py` (35 checks, verde), `crash_v3617_fix_test.c`
(13 checks, verde), `crash_tool_layout_test.py`, `fm1_crash_tool_test.py`, `crash_part_ctx` y
`crash_part_ctx_source_test.py` verdes.

### 7.2 Pendiente abierto: workflow `release` atestiguado

El workflow `release` (que delega en `zvenson/fm1-build`) terminó en **failure** para v3.6.19 (`ecf6fc8c`, run
52688776522) y para todas las releases desde v3.6.9: el job `build / build` falla en su propio `host suite` con
`regression: golden renders, health, voices, CPU budget` y no corre el emulador (`no emcc`); `verify` queda
`skipped`. Es anterior a esta fase y no lo causa Fase 2/3; el mismo árbol pasa `host tests` en este repositorio.
El paquete publicado es el del `release package` de CI y la API devuelve **2 attestations** para
`sha256:2728f5e5…a3bb` (una de ellas de `tag-and-publish.yml`, que publica y atestigua el paquete comprometido).
La attestation de "construido desde la fuente" del constructor compartido no se emite mientras su suite esté roja.
Queda como ítem abierto, no se tocó el workflow compartido ni se movió ningún golden para taparlo.
Investigación posterior (causa y corrección propuesta): `docs/RELEASE_ATESTIGUADO_HOST_SUITE_2026-12-30.md`.

## 8. ELF/MAP exactos y comparación de instrucciones

| | v3.6.17 | v3.6.19 |
|---|---|---|
| tag → commit de firmware | `v3.6.17` → `2c10bfb7` (fuentes `c5312882`) | `v3.6.19` → `ecf6fc8c` (firmware `14626f48`) |
| ELF | `0a8bca3e…4fe11` (`artifacts/forensics/v3.6.17/felucca.elf`) | `0e10d325…806e` (artefacto `ac791n-14626f48`) |
| MAP | `36839c52…48309` | `f6dca566…cc403` |
| `felucca.bin` | `ae12bc1d…bc10`, 581 168 B | `67aef0f0…7472`, 581 412 B |
| `.fwsc` | `fb448061…86bd`, 610 572 B | `2728f5e5…a3bb`, 610 572 B |

Símbolos comparados [ELF AC791N]:

| símbolo | v3.6.17 | v3.6.19 | cambio |
|---|---|---|---|
| `graph_slicer` | `0x020711e8` / 0x412 | `0x02071290` / 0x412 | +0xA8 (el offset `+0x128` de v3.6.17 no se traslada) |
| `fm1_alnk0_irq` | `0x02014062` / 0x226 | `0x02014068` / 0x226 | +6 |
| `fm1_ticks` | `0x02001b76` / 0xa | `0x02001b76` / 0xa | 0 |
| `isr_alnk0` | `0x0207331e` | `0x020733c6` | +0xA8 |
| `_ecode` / `_etext` | `0x02073330` / `0x0208d438` | `0x020733d8` / `0x0208d4f4` | +0xA8 / +0xBC |
| `fm1_fault_c` | `0x01c754f2` / 0xEE | `0x01c754f2` / 0x126 | **+56 B** (INISR, rete/retx, SFC crudo, espera) |
| `fm1_fault_tail` | `0x02001b80` / 0x17E | `0x02001b80` / 0x184 | +6 B (conserva INISR) |
| `fm1_c1_main` | `0x01c762cc` / 0xAC | `0x01c76304` / 0xAC | +0x38 |
| `_rt_start` / `_hot_end` | `0x01c75470` / `0x01c76378` | `0x01c75470` / `0x01c763b0` | 0 / +0x38 |
| pilas usuario / supervisor | `0x01c76900..0x01c7a000` / `0x01c7a100..0x01c7bf80` | iguales | 0 |
| `.text` / `.boot_blob` / `.ram_text` | 578 328 / 2 668 / 3 676 | 578 516 / 2 724 / 3 732 | +188 / +56 / +56 |

`tests/crash_v3617_symbols_test.py` sostiene las direcciones, las ventanas de guarda y el orden de apertura de
core 1 contra el ELF de v3.6.17; `tests/xip_snapshot.json` guarda la instantánea de XIP del ELF de v3.6.19.

## 9. Comparación de recursos

[ELF AC791N], de `release/build-manifest-v3.6.17.json` y `release/build-manifest-v3.6.19.json` (checks: ok) y
`tools/resource_map.py` sobre los dos ELF; las ventanas se leen de `firmware/app.ld`, no se movió ningún tope.

| recurso | v3.6.17 | v3.6.19 | cambio | estado |
|---|---|---|---|---|
| imagen XIP (app slot 584 306 B) | 581 168 B (3 138 libres) | 581 412 B (2 894 libres) | +244 B | ok: piso 2 304, 590 B sobre el piso |
| código XIP + constantes | 471 568 + 106 760 | 471 736 + 106 780 | +168 +20 | ok |
| RAM `.data+.bss` (98 304) | 88 648 | 88 648 | 0 | ok |
| `POOL` (308 300 usados; spare) | 12 192 | 12 192 | 0 | ok (piso 8 192) |
| `LOWBUF` (32 768) | 26 840 | 26 840 | 0 | ok |
| `NOINIT` (15 696) | 11 812 | 11 812 | 0 | ok |
| `RAMTEXT` (5 008) | 3 848 (1 160 libres) | 3 904 (1 104 libres) | +56 B | ok; alcance de llamadas 8 516 → 8 344 B |
| pila core 0 / excepción | 14 080 / 7 936 | 14 080 / 7 936 | 0 | ok |
| pila core 1 (`.c1_stacks`) | 7 188 | 7 188 | 0 | ok |
| DMA / buffers de audio en `.pool` | `dly_buf` 131 072, `cv_buf` 59 520, `rv_buf` 32 768, `sl_buf` 32 768 | iguales | 0 | ok |
| `.bss` (buffers DMA de audio incluidos) | 87 752 | 87 752 | 0 | ok |

El +244 B de imagen es la instrumentación de Fase 2 (`.text` +188, `.boot_blob` +56) y el +56 B de `.ram_text` es
`fm1_fault_c`. No se habilitó la sexta pista en la imagen publicada (sigue siendo de 5 partes; el build de 6 no
entra en XIP y es sólo de prueba). Coste de CPU/audio/UI: `[HOST]` en §6.2/§6.3; el gate de presupuesto de CPU por
instrucciones de destino está verde en `target build` [CI]. No hay medición de CPU en la FM-1 [NO MEDIDO].

## 10. Pruebas físicas

**No se realizó ninguna prueba física: [NO MEDIDO].** La unidad no se flasheó, no se instaló, no se reinició y no
se borró nada. El protocolo completo (requisitos previos, lectura no destructiva de 0x14, lectura de FULL/PART,
INISR, RE/RX y SF, y decisión H1/H2) está en `docs/FASE3_P0_CANDIDATO_Y_VALIDACION_FISICA_2026-12-30.md` §2–§4.
Resumen:

1. Backup verificado y v3.6.18 preservado (`67cb925d…a54b`); `fm1_install.py … --verify-only`; instalación del
   asset `felucca-v3.6.19.fwsc` (`2728f5e5…a3bb`) por el propietario; confirmar `v3.6.19` con `--info` y 0x15.
2. Uso normal (reposo, audio, cinco pistas, DRUM-X, FX, knobs, MIDI, grabación, navegación, guardado/carga) con
   sesiones prolongadas. Al ver pantalla roja o reinicio: hora y acción, foto de la página, y lectura inmediata
   `python3 tools/fm1_crash.py --save … --hex …` (solo lectura; alternativa `fm1_winusb.py`).
3. Decidir con el registro: FULL vs PART (`nested & 0x02`), `STKT` (`etm[3]`), `INISR` (`nested & 0x80`, con la
   ambigüedad vieja descrita en §4), RE/RX (`etm[1]/etm[2]`), SF (`icfg` = `SFC_CON` crudo). H1: INISR=1 y RE/RX en
   `fm1_alnk0_irq` `[0x02014068, 0x0201428E)` de v3.6.19 o `fm1_ticks` `0x02001b76`; H2: INISR=0, unidad en
   v3.6.19 y RE/RX en tarea (`graph_slicer` `0x02071290` en v3.6.19). Si no coinciden, H1/H2 queda abierto.
4. Un soak físico prolongado en la unidad no se declara libre de crashes sin evidencia; hoy no hay ninguna.

## 11. Estado de la release

- **v3.6.19** publicada en GitHub Releases el 2026-12-30T05:42:13Z: `felucca-v3.6.19.fwsc` (`2728f5e5…a3bb`,
  610 572 B), `.fwsc.manifest.json` (`af6caa45…b44b`), `build-manifest-v3.6.19.json` (`1fcfe6b0…5642`),
  `qg1-emulator-v3.6.19.zip`, `SHA256SUMS`. Es el mismo `.fwsc` del artefacto `target build` de `14626f48`
  (verificado con `sha256sum` local) y contiene la corrección de Fase 2.
- `tools/coherence_check.py`: ok (v3.6.19, paquete y manifiesto de acuerdo, sitio, emulador, SHA256SUMS, 2 741
  archivos sin marcador de merge). `tools/site_check.py`: verde (instalador y sitio sirven v3.6.19).
- Fase 3/3 no cambia firmware: sólo tests, herramientas de diagnóstico y documentación; **no** sube versión ni
  publica release nueva (§10, cambio que no toca firmware).
- Pendientes antes de dar el incidente por cerrado: (a) el workflow `release` atestiguado (§7.2); (b) la
  validación física (§10); (c) que terminen `host tests` y `release v3.6.19` en CI para `53904cc7` (§7.1; al
  cerrar la sesión seguían `in_progress`; `coherence`, `target build`, `emulator`, `release package` y
  `tag and publish` verdes).

## 12. Riesgos residuales

1. **Causa raíz del fetch rechazado sin demostrar** (H1 vs H2). La corrección no la declara; la decide el próximo
   registro con `INISR`, `rete/retx` y `SFC_CON` crudo. [NO MEDIDO]
2. **Validación física pendiente**: no hay soak en la unidad, ni medición de la espera acotada en el AC791N
   (20 000 lecturas con interrupciones enmascaradas; orden esperable ~0,1–1 ms, no medido). Si core 1 sigue
   ejecutando desde XIP durante la excepción de core 0, su recarga puede volver a poner el bit 31 entre la espera
   y el test: la captura queda PART con el SFC crudo y el pedido de reset, como antes.
3. **Ambigüedad de `PART` con `STKT` e `INISR=0`** (§4): puede ser un registro de v3.6.17/18 con `usp` en ventana.
   La herramienta lo advierte y el protocolo pide confirmar 0x15; un registro así no decide H2 por sí solo.
4. **La página y la consola no muestran INISR**: el contexto ISR/tarea de un PART se lee con `tools/fm1_crash.py`;
   `graph` tiene 12 B libres y no se tocó.
5. **XIP con 2 894 B libres** (590 B sobre el piso de 2 304; por debajo de la banda ideal ya vigente en
   `tests/xip_snapshot.json` con motivo `accepted_below_ideal`): no hay margen para crecer sin liberar.
6. **Workflow `release` atestiguado rojo** desde v3.6.9 en su propio `host suite` (§7.2): la attestation de build
   desde la fuente del constructor compartido no se emite; sí existen las del publicador del paquete.
7. **Seis pistas no habilitadas** en la imagen (no entran en XIP; el build de 6 es sólo de prueba).
8. Sin evidencia física no se declara "0 crashes" ni estabilidad absoluta en la FM-1.
