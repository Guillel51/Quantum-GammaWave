# Punto de recuperación de estabilidad — 2026-12-28 (fase 1/10)

Este documento es el punto de partida de la ronda nueva. Dice dónde está el proyecto ahora, qué evidencia de
campo existe, qué se sabe de cada incidente y qué falta. **No declara resuelto el watchdog #113** y no reemplaza
ninguna captura: las transcripciones originales se conservan tal cual en `tests/data/`.

Clases de evidencia usadas acá: **HOST** (esta máquina, x86-64), **AC791N** (ELF enlazado por CI para el
`pi32v2`), **CI** (los workflows), **UNIDAD** (una lectura del FM-1 del propietario, hecha por él). Una cifra de
una clase no prueba nada de otra.

---

## 1. Identidad exacta del punto de recuperación

Verificado el 2026-12-28 por la tarde.

| qué | valor | cómo se verificó |
|---|---|---|
| release publicada | **v3.6.9**, 2026-12-28T16:57:20Z | API de GitHub |
| commit del firmware publicado | `aba0f9cc` (construido del commit `1bd05228`) | manifiesto + `git rev-parse` |
| tag | `v3.6.9` → objeto de tag `a8b8690e` → commit `aba0f9cc` | `git cat-file -p v3.6.9` |
| HEAD de `main` | **`82eb13f0`** (`82eb13f0848c3a8d6b96a429b17295163609b4b1`) | `git rev-parse HEAD` |
| `origin/main` | `82eb13f0` — `git push` responde *Everything up-to-date* | push con token |
| versión en el árbol | `FELUCCA_VERSION "v3.6.9"` | `firmware/src/felucca.c:67` |
| identidad del paquete | `FM-1_965` (cadena publicada en el README; el manifiesto dice `product: FM-1`) | `README.md:9`, manifiesto |
| tags en el repo | `v3.6.0`, `v3.6.2`, `v3.6.3`, `v3.6.9`, `v4.0.0`, `v4.1.0` | `git tag` |
| releases | `v3.6.9`, `v3.6.3`, `v3.6.2` (las demás son de otra línea) | API |

### Firmware publicado contra árbol actual

`git diff --stat aba0f9cc HEAD -- firmware/` **no devuelve una línea**: el firmware del árbol es byte a byte el
que se publicó como v3.6.9. Lo que cambió desde esa release son 11 archivos, ninguno de firmware: documentos de
fase, `tests/storage_cut_test.c`, `tools/budget.py`, `tests/ui_work.c`, `tests/run_tests.sh`, el README y este
documento.

### Artefactos y sus SHA-256 (de la API de la release, no calculados acá)

| asset | bytes | sha256 |
|---|---:|---|
| `felucca-v3.6.9.fwsc` | 610 572 | `fd3b24d8fd97a18afde2e9ea4551f47c67519c3e4b73df58420659c64aa4fb7f` |
| `felucca-v3.6.9.fwsc.manifest.json` | 3 105 | `50f697c565cd06906cd1d1c8db5934ae02c067c6cfadf04d3a97b9a878cd6116` |
| `build-manifest-v3.6.9.json` | 2 549 | `2971d78d66fae8142f5a238b8ba23356a451a1a123a041df39f9e4d2f9efe179` |
| `qg1-emulator-v3.6.9.zip` | 579 649 | `48730b2bca77f7b3510d6210cd2fe212c8a1297b74e7b480690a5b3d4ff0b216` |
| `SHA256SUMS` | 51 607 | `ad54214b196127f0d4a6c59c10fee479e2f117c309a2d344e8d3ed7c005f06ed` |

Del manifiesto del paquete: `build_sha256` = `88b21022468986b4d12bf985499a7bd7f269f5a4e5fa38a428735cac46ef22cb`;
imágenes `felucca.bin` = `9cc590857bc2607c8f2694b63a4ca7d53d8f66e80340e5f19288c1c55c30e68a` y
`loader/ota.bin` = `fcf49562cd7510cf7e853f05a95300b0c20f988c5b364d0f617bf6d8fa3ec7d8`.

### ELF y MAP de este punto

Los del `target build` de v3.6.9 en esta máquina, que es el build del binario publicado (imagen **580 964 B**,
igual a la del `resource_map`):

| archivo | bytes | sha256 |
|---|---:|---|
| `build/felucca.elf` | 679 720 | `5d5bb36d346bcd325f340c828708539248a6af0f1c4cf1ccae654ceb93f19862` |
| `build/felucca.map` | 205 055 | `851e5a1e985e79889e589872612ff34446fd0eeff91467ab2807542c7a07dedd` |

**Límite explícito:** estos no son el ELF de ninguna captura anterior a v3.6.9. Una dirección de una captura
sólo se resuelve contra el ELF del build que esa unidad estaba corriendo, y de casi ninguna captura se sabe cuál
era. Cada resolución de abajo dice con qué build se hizo.

### Toolchain y configuración

Sin toolchain `pi32v2` en esta máquina (es un ELF de Linux, no hay WSL ni Docker): el build de destino es de
**CI**. Host: llvm-mingw clang en `~/.qg-tools`, Python 3.12/3.13, Node 26. CI: `target.yml` (build AC791N +
`budget.py`, `margin_gate`, `xip_gate`), `host tests` (ASan/UBSan, lint, goldens), `emulator.yml`,
`coherence.yml`, `pages.yml`, `tag-and-publish.yml`.

### Identidad física y flash

- Lectura real del propietario (`tests/data/fm1_ident_2026-12-27.json`): `jedec: 8740884` = **0x856014**,
  `part: P25Q80H`, `cap 1 048 576`, `page 256`, `sector 4 096`, `block 65 536`, `session 841677696`.
  Es una lectura de **UNIDAD** y es la única de JEDEC que hay en el repositorio.
- Allowlist del firmware: `0x856014` (P25Q80H) y `0xB36014` (UC25HQ80); cualquier otro ID se rechaza. El segundo
  sigue **sin lectura física**: capacidad compartida no es compatibilidad.
- El sondeo de versión por `0x15` falló en esa misma sesión (`version_error: no 0x15 answer`), y el de identidad
  por `0x12` falló en todas las capturas (`identity: {"error": "no 0x12 answer"}`). El protocolo de captura
  (`0x14`) sí responde: todas las capturas tienen `status: ok` y `crc` válido.

### Estado de CI y pendientes

En `82eb13f0` (consulta de esta sesión): `coherence` **success**, `target build` **success**, `ci-diag`
**success**, `emulator` success en el intento previo; `host tests` **in progress** y `release package`
**pending** al momento de escribir esto. No hay PR abiertos: se trabaja en `main` (§2 de AGENTS.md).

---

## 2. Experiencia física nueva: v3.6.9 en la unidad del propietario

Reportada por el propietario, **sin mediciones instrumentadas adjuntas**. Se registra como evidencia de campo, no
como certificación.

| # | escenario | duración | versión | resultado |
|---|---|---|---:|---|
| F-1 | uso normal con varias pistas en marcha | ~30 min | v3.6.9 | **0 crashes** reportados |
| F-2 | varios ciclos de apagado y encendido | dentro de F-1 | v3.6.9 | sin incidencias reportadas |
| F-3 | grabación | ~20 min adicionales | v3.6.9 | **0 crashes** reportados |

Lo que esto **sí** dice: con este firmware el patrón de reinicio que se veía en minutos no apareció en ~50 min de
uso con carga. Lo que **no** dice: la causa raíz del watchdog #113, ni que el incidente esté cerrado. Una sesión
sin fallo no es una prueba de ausencia: no hubo captura, no hubo `perf` grabado y no se sabe qué pantallas ni qué
proyecto se usaron.

### Plantilla para las próximas pruebas físicas (copiar y completar)

```
fecha:            versión (menú ABOUT):      sha256 del .fwsc:
captura #0x14 al empezar:      captura al terminar:
escenarios (marcar): idle / uso normal / audio / 5 partes / voces / FX / MIDI / secuenciador /
                     grabación / save-load / cambio de engine / UI / power cycle
duración total:      nº de power cycles:      pantallas usadas:
incidentes:          captura (tools/fm1_crash.py):      síntoma:
```

---

## 3. Familias de incidentes y su evidencia

Se mantienen **separadas**. Un síntoma de una familia no se explica con la evidencia de otra.

### 3.1 Watchdog sin vector (familia 2) — la del #113

| incidente | registro literal | clase |
|---|---|---|
| v3.5.100 (idle repetido) | tres registros físicos, `stage DRAW`, sin vector, audio y loop detenidos juntos, a los 169–177 s | UNIDAD |
| v3.6.3 | sin vector, `LOOP` ≈ 227 028 ms | UNIDAD |
| 2026-12-26 20:24:55 (`fm1_crash_unit_2026-12-26.json`) | `reset WATCHDOG`, `vec 0x00000001`, `pc 0x000005DA`, `rets 0x02000CEC`, `nested 0x10`, `stage 0x01C75476`, `etm[3] 0x44424731` | UNIDAD |
| 2026-12-26 21:36:43 (`..._complete.json`) | `reset WATCHDOG`, `vec 0xFFFFFFFF`, `icfg 0x00000C00`, `uptime 884 ms`, `nested 0x12`, `pc/rets/sp = 0` | UNIDAD |

Dos lecturas que hay que decir fuerte:

- El registro de la 21:36 **no es un cuelgue**: `uptime_ms = 884` y `pc = sp = rets = 0` dicen que el run murió
  antes de que el registro existiera (la pantalla roja no llegó a pintarse). `reset 4` es watchdog.
- El registro de las 20:24 tiene `stage` con forma de dirección (`0x01C75476`) y `etm[3]` con basura ASCII
  (`DBG1`): ese layout de 96 B **no** estaba completo en ese firmware. No se usa como dirección ni como texto.
  No se "normaliza": queda como está.

### 3.2 CPU exception con vector (familia 1)

`tests/data/fm1_crash_unit_2026-12-27.json`, leído el 2026-12-27T02:29:20Z:

| campo | valor literal |
|---|---|
| `reset_name` | `POWER-ON` |
| `who.class` | `FAULT (CPU exception)` — "vec 0x00000001: a vector was taken, so this is not a hang" |
| `vec` | `0x00000001` |
| `pc` | `0x000005E4` |
| `rets` | `0x02000CEC` |
| `sp` / `usp` | `0x01C7C068` / `0x01C799E4` |
| `psr` | `0x00000000` |
| `icfg` | `0x33000C00` |
| `uptime_ms` | `164 662` (≈ 2 min 44 s) |
| `nested` | `2` |
| `stk_used` | `1 080` |
| `dbg` | `0x00080000` (bit 19: límite de PC, según la tabla del unit de debug) |
| `etm` | `0x02059196`, `0x02086CDA`, `0x0205EE48`, `0x020152D6` |

Resolución **contra `build/felucca.elf` de v3.6.9** (`5d5bb36d…`), y sólo válida si la unidad corría ese build,
cosa que **no se sabe** (el sondeo de versión falló en esa sesión):

| dirección | símbolo en el ELF de v3.6.9 |
|---|---|
| `0x02000CEC` | `text_run` |
| `0x02059196` | `draw_graph` |
| `0x02086CDA` | `??` (fuera de símbolo) |
| `0x0205EE48` | `.GJTIE1434_0_0_` (etiqueta de tabla de saltos) |
| `0x020152D6` | `cv_text_on` |

`pc = 0x5E4` está en la región baja (RAM/exception vector area), no en XIP: es coherente con un vector tomado y
con `dbg` marcando límite de PC, pero **no identifica una instrucción del firmware**. Este es el dato que falta y
no se rellena con una suposición.

### 3.3 Bloqueo de loop o core, TIMER5, DMA/audio y pérdida sin pantalla (familias 3, 4, 5, 6)

No hay captura que pruebe ninguna de estas familias por separado en v3.6.9. Lo que existe es la instrumentación
que las distingue (abajo) y capturas viejas de la familia 2 en las que loop, TIMER5 y audio se detuvieron juntos,
que es exactamente el patrón que hace falta separar.

---

## 4. Hipótesis: confirmadas, descartadas y abiertas

**Confirmadas**

1. El medidor de presupuesto no veía las definiciones `noinline`: 121 de 1 586 funciones y 13 268 B se cobraban a
   `core + unattributed` (v3.6.9). Corregido y re-basado; gate en 0 fallos.
2. `mc_join_test`: un core y dos cores dan el mismo hash `CB6DABB6`; el camino de trabajo perdido da `A906311B`.
3. Los 44 B libres de `.noinit` y los 6 B de `graph` son reales y medidos en el ELF (abajo, §7).

**Descartadas con evidencia**

1. Duplicados exactos de código: `dup_code.py` sobre el ELF de v3.6.9 da **0 B** con `--min 24` y `--min 32`.
2. `panel`/`settings` fuera de `.noinit`: rompe los builds con `FELUCCA_FLASH=0`, donde `.noinit` es la única
   persistencia.
3. Seis partes en la imagen distribuible: el enlazador da `region XIP overflowed by 1574 bytes`.

**Abiertas**

1. Qué instrucción tomó el vector del 2026-12-27 (`pc 0x5E4`, `icfg 0x33000C00`).
2. Si el watchdog #113 se dispara con las interrupciones enmascaradas o con el chip detenido: la marca `/IRQ` y
   `fm1_irq_depth` existen desde v3.6.6 y **no hay captura posterior con ese firmware**.
3. Qué pantalla y qué proyecto había cuando ocurrió cualquiera de las capturas (el campo `page` vale 0 en todas).

---

## 5. Instrumentación: la que hay y la que falta

**Existe y viaja en el firmware**

| pieza | dónde | qué da |
|---|---|---|
| registro de crash de 96 B | `.noinit` | `magic`, `vec`, `pc`, `rets`, `emu`, `dbg`, `sp`, `psr`, `icfg`, `uptime_ms`, `usp`, `etm[0..3]`, `early`, `core`, `nested`, `stk_used`, `stage`, `page`, `reset`, `gx` |
| `fm1_irq_depth` | `.noinit` | profundidad de la máscara al morir → marca `/IRQ` tras el reset |
| `fm1_c1_beat` | `.noinit` | si core 1 latía |
| pintado del stack de core 1 | `.c1_text` | `c1stack usado/tamaño` en consola |
| consola `perf` | `console.c` | una línea CSV por entrevista: `perf,ms,halves,late,shed,t5_nested,max_us,last_us,cpu_q8,ui_frames,in_audio,stage,page,home,song` |
| consola `status` / `c1stack` / `ustack` / `sstack` | `console.c` | contadores vivos |

**Falta**

1. Una captura del firmware ≥ v3.6.6 con su `sha256`: sin eso, `/IRQ` y la familia del cuelgue no se pueden leer.
2. El registro del **build** (o al menos la versión) dentro de la captura: hoy hay que adivinar con qué ELF se
   resuelven las direcciones, y por eso el §3.2 no cierra.
3. `page` y `home` reales en el registro (valen 0 en todas las capturas).
4. Una prueba de que el registro sobrevive a un `POWER-ON` real en el que el watchdog no llegó a pintar (la 21:36
   sugiere que no siempre).
5. Medición de `TIMER5` y de progreso de DMA **por separado** para separar familias 4 y 5.

---

## 6. Herramientas forenses (y cómo se usan)

| herramienta | para qué | comando |
|---|---|---|
| `tools/fm1_crash.py` | leer el registro `0x14` por USB y guardarlo en JSON | `python3 tools/fm1_crash.py --port Felucca --json tests/data/fm1_crash_unit_<fecha>.json` |
| `tools/fm1_ident.py` / `fm1_flash_read.py` | identidad y lectura de flash (JEDEC, geometría) | ver `--help`; nunca escribe |
| `tools/perf_log.py` | leer el CSV de `perf` y dibujar CPU%, por pantalla y por canción | `python3 tools/perf_log.py --file capture.log --json out/perf.json` |
| `tools/stack_scan.py`, `tools/stack_depth.py`, `tools/stack_worst.py` | pilas: peor cadena y uso por función (`--dis` para el desensamblado) | `python3 tools/stack_worst.py build/felucca.elf --dis build/felucca.dis` |
| `tools/dup_code.py`, `tools/dup_blocks.py`, `tools/dupdata.py` | duplicados de código, bloques y datos | `python3 tools/dup_code.py build/felucca.elf syms.txt --min 24` |
| `tools/budget.py`, `tools/resource_map.py`, `tools/margin_gate.py` | presupuesto por módulo y por ventana | `python3 tools/budget.py build/felucca.elf --gate` |
| `tools/coherence_check.py`, `tools/make_release.py --check`, `tools/site_check.py` | que firmware, paquete, manifiestos, sitio, emulador e instalador sean uno | §8 |
| `tests/crash_*_test.*`, `tests/hang_capture_test.c`, `tests/watchdog_marks_test.py` | que el registro y las marcas se lean y se interpreten como dicen | dentro de `tests/run_tests.sh` |
| `tests/wdt_feed_bound_test.py` | (fase 2/10) que toda alimentación del watchdog esté registrada con su salida que no es el reloj | `python3 tests/wdt_feed_bound_test.py` |

Regla de lectura: **una dirección se resuelve sólo contra el ELF del build que la produjo.** Si no se sabe el
build, la dirección queda sin resolver y se escribe así.

---

## 7. Recursos del HEAD (clase AC791N, del ELF de v3.6.9 enlazado por CI)

`tools/resource_map.py --elf build/felucca.elf`, ELF `5d5bb36d…`, imagen **580 964 B**:

| región | usado | ventana | libre | suelo | margen sobre el suelo |
|---|---:|---:|---:|---:|---:|
| XIP (app slot) | 580 964 | 584 306 | 3 342 | 2 304 | 1 038 |
| `.xip_text` | 578 124 | | | | |
| RAM `.data+.bss` | 88 648 (data 876 + bss 87 752 + 20) | 98 304 | 9 656 | 4 096 | 5 560 |
| POOL | 311 648 | 327 680 | 16 032 | 8 192 | 7 840 |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | 4 904 |
| NOINIT | 15 652 | 15 696 | **44** | 0 | 44 |
| RAMTEXT | 3 848 | 5 008 | 1 160 | — | — |
| pilas de core 1 | 7 188 | | | | |

Módulos (`budget.py --gate`, 0 fallos):

| módulo | XIP | cap | margen |
|---|---:|---:|---:|
| ui (the rest) | 133 236 | 133 376 | +140 |
| graph (the pages) | 120 058 | 120 064 | **+6** |
| graph + sequencer | 71 564 | 71 680 | +116 |
| core + unattributed | 47 334 | 47 360 | +26 |
| engines | 30 580 | 30 720 | +140 |
| fx + slicer | 26 744 | 26 880 | +136 |
| storage + ota | 19 802 | 19 968 | +166 |
| voice + mod | 17 462 | 17 664 | +202 |
| usb + midi | 4 160 | 4 352 | +192 |
| libc | 330 | 512 | +182 |

CPU (host x86, instrucciones por muestra sobre 69 presets): min 286, media 1 056, máx 1 574 — **cifra de host,
no del AC791N**. El peor repintado de UI medido por contador (no por reloj, que en este host varía 2,1× entre
corridas): OVERVIEW 482 llamadas al compositor y 91 586 px; MIXER 260 / 94 382; PERFORMANCE 221 / 103 730.

Lo que falta de este baseline y no se puede medir sin toolchain ni unidad: coste por bloque de TIMER5, ALNK0,
DRUM, mezcla y FX en el AC791N; peor caso de carga con 12 voces y 5 pistas; latencia y underruns reales; pilas de
core 0 e ISR en la unidad (sólo hay la cadena estática, que pide `--dis`).

---

## 8. Reconstruir el firmware (comandos exactos)

```bash
python3 tools/check_build_env.py --strict          # sin toolchain + SDK, no hay build: se reporta, no se sustituye
python3 -c "import sys; sys.path.insert(0,'tools'); import build; build.generate()"   # build/gen/*
./build.sh --release X.Y.Z                         # imagen, ELF, MAP, .bin, .fwsc
sh web/emu/build.sh                                # WASM del mismo commit
python3 tools/make_release.py --sync && python3 tools/make_release.py --check
python3 tools/coherence_check.py && python3 tools/site_check.py
```

En este host sólo corre la segunda mitad (generadores, coherencia, sitio): `build.sh` y el WASM son **CI**.

## 9. Tests y gates que deben correr

```bash
NO_PACKAGE=1 ./tests/run_tests.sh                  # host: ASan/UBSan, lint, goldens, storage, IRQ, mc_*
python3 tests/ui_pixels.py build/ui_new/ppm         # 7 601 frames byte a byte
python3 tests/margin_gate_test.py                   # el gate de margen, contra dos ELF AC791N reales
python3 tools/budget.py build/felucca.elf --gate    # 10 módulos contra su cap
python3 tools/resource_map.py --elf build/felucca.elf --check
node web/test_web.mjs && node web/test_backup.mjs && node web/test_pkg_bounds.mjs
python3 tests/install_test.py && python3 tests/manifest_test.py
```

CI añade `target build` (AC791N real), `emulator` (WASM idéntico al render nativo), `coherence`, `pages` y el
`release package`. Un gate no se cierra moviendo un umbral ni salteando un test (§4 de AGENTS.md).

## 10. Procedimiento si aparece otro crash

1. **No escribir nada en la unidad.** No flashear, no borrar, no "recuperar".
2. Al arrancar de nuevo, antes de tocar ningún menú: `python3 tools/fm1_crash.py --port Felucca --json
   tests/data/fm1_crash_unit_<fecha>_<hora>.json`. El nombre **nuevo** es obligatorio: nunca se sobrescribe una
   captura.
3. Anotar al lado: versión del menú ABOUT, sha256 del `.fwsc` que está instalado, qué pantalla había, qué
   proyecto, cuánto tiempo llevaba encendido, qué sonaba.
4. Clasificar con la tabla de familias (§3): ¿vector?, ¿watchdog?, ¿`uptime` chico?, ¿`/IRQ`?
5. Resolver `pc`, `rets` y `etm[]` **sólo** contra el ELF de ese build; si no se tiene, pedirlo a CI por el commit.
6. Leer las pilas y el `.noinit` con `stack_scan.py` y `fm1_crash.py --dump`.
7. Escribir la conclusión en un documento nuevo de `docs/`, con la transcripción literal y su incertidumbre.

## 11. Pendientes de hardware y cómo seguir sin repetir trabajo

| pendiente | bloqueado por |
|---|---|
| causa raíz del #113 | una captura con firmware ≥ v3.6.6 y su sha |
| `pc 0x5E4` del 2026-12-27 | el build que corría esa unidad |
| JEDEC `0xB36014` (UC25HQ80) | una unidad con ese chip (la del propietario es `0x856014`) |
| soak de horas, jitter físico, cortes de alimentación | autorización + unidad conectada + backup verificado |
| pilas de core 0 e ISR en la unidad | consola `c1stack`/`ustack`/`sstack` en una sesión física |

Trabajo de software que no necesita unidad, ya identificado y medido: **`param_desc_t` de 12 B a 8 B** (352
descriptores, ~1 408 B de XIP) es la palanca que devuelve margen a `graph` (+6 B), `core` (+26 B) y `ui` (+140 B).
Es lo que desbloquea, entre otras cosas, el recorte de trabajo de UI de la fase 5/8 (medido: 35–38 % menos
llamadas al compositor, 7 601 frames idénticos) que hoy no entra por el cap de `graph`.

Regla para las fases siguientes: **este documento es el índice**. Cada fase nueva añade su documento y actualiza
la tabla de identidad (§1) y los pendientes (§11) en el mismo commit; ninguna reescribe capturas.

## 12. Índice de fases de esta ronda

- 1/10: este documento (punto de recuperación y baseline).
- 2/10: `docs/PHASE2_P0_AUDIT_2026-12-28.md` — auditoría de las 15 alimentaciones del watchdog, la regla ejecutable (`tests/wdt_feed_bound_test.py`), la versión por `0x15` en `tools/fm1_crash.py`, y por qué no entra ningún campo nuevo de captura.
