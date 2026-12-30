# Fase 12/12 — auditoría integral final, estabilidad y release

Fecha: 2026-12-29. Línea: **v3.6.18** (3.6.x; no se ha creado ninguna 3.7.x).

Clases de evidencia, sin mezclarlas:

- **HOST**: tests nativos en este Windows (clang llvm-mingw, `-Ibuild/gen -Ifirmware/src [-Itests]`).
- **CI**: los workflows de GitHub del commit que se indica.
- **TARGET AC791N**: el ELF que produce `target build` en CI (toolchain pi32v2: en este host no corre).
- **FM-1 físico**: **no hay**. No hubo prueba física, no se tocó ninguna unidad, no se declara
  estabilidad total, ni soak real, ni CPU real, ni ausencia de cuelgues.

## 1. Bug encontrado y corregido (v3.6.18)

**El EQ de master y M-WIDTH no viajaban con el proyecto.** `project.c` empaquetaba los 27 globales
del encabezado, el bloque de la capa de FX y el bloque `SL` del slicer; los cinco globales del EQ de
master y del ancho estéreo (`G_EQMODE`, `G_EQFREQ`, `G_EQGAIN`, `G_EQQ`, `G_MWIDTH`) quedaban fuera.
Cargar cualquier proyecto los devolvía a su default (EQ OFF, M-WIDE 64): un ajuste que el dueño hacía
y guardaba se perdía en la siguiente carga.

- Causa: el empaquetado (`proj_pack` / `proj_packed_size`) y el desempaquetado (`proj_unpack_c`) no
  tenían bloque para esos cinco parámetros.
- Arreglo: bloque opcional `'E' 'M'` de 7 bytes (2 de marca + 5 valores sesgados +64) **al final** de
  la cadena, tras `'M' 'X'`.
  - Se omite cuando los cinco están en su default: un proyecto que nunca los tocó queda **byte a byte**
    igual que antes.
  - Un firmware anterior lee la matriz y la cola fija y no mira lo que sigue a `'M' 'X'`.
  - Un proyecto sin bloque carga los defaults (el bucle `q->g[i] = ... : GP[i].def` de `proj_unpack_c`).
  - Al cargar, el valor se acota a `[GP[i].min, GP[i].max]` igual que los demás globales.
- Coste y tope: el primer intento dejaba `storage + ota` en 20 002 B contra su tope de 19 968. Se
  recortó el propio código del bloque (`proj_em_used` → `memcmp` contra `proj_em_def`, condición `7u`,
  sin `clamp` redundante en el `pack`) hasta entrar **bajo el tope**, sin mover el cap: 20 002 →
  19 984 → 19 974 → **19 952 B** medido en el ELF AC791N de `86a5b414` (16 B bajo el tope). El tope de
  19 968 B no se tocó.
- Prueba: `tests/project_test.c`, tres checks nuevos (defaults sin bloque y carga de defaults; ida y
  vuelta de modo, frecuencia, ganancia, Q y ancho; coste de 7 bytes empaquetados). El test se escribió
  antes del arreglo y fallaba con el árbol anterior. Corren además `editor_test`, `backup_test`,
  `persistence_test`, `storage_test`, `motion_test`, `robust_test`, `seq_hold_test` (**HOST**, verdes).

## 2. Pruebas de estabilidad (lo que hay y lo que no)

- **HOST**: `irq_pairs_test.py` (16 pares `fm1_irq_off`/`save` → cierre antes de cada `return`; 7
  nombrados; el de `project.c` re-anclado dos veces por el código nuevo: 1712 → 1734 → 1727, ventana
  de 45 líneas intacta), `watchdog`/`robust`/`persistence`/`seq_hold`/`storage`, `project_test`.
- **CI**: `host tests` (ASan + UBSan incluidos), `emulator`, `coherence`, `target build` (gates de
  XIP, módulos, margen, pilas), `release package` (wasm, installer, portal, site, checksums).
- **TARGET AC791N**: solo bytes del ELF y del mapa (XIP, ventanas, pilas). No es una prueba de
  ejecución.
- **No hecho**: soak físico con `fm1_soak.py`, pruebas de CPU reales, underruns reales, cuelgue de
  90 min (sigue **sin** declararse resuelto: no hay firmware validado en unidad). El procedimiento de
  soak está en `tools/fm1_soak.py --matrix` y `docs/PHASE7_FLASH_MULTICORE_STABILITY.md`.

## 3. Recursos (TARGET AC791N) — baseline de Fase 1 contra este árbol

Baseline: `tests/margin_baseline.json`, commit `9c6f08ed` (el mapa con el que abrió el plan), tabla
también en `docs/FINAL_STABILITY_RESOURCE_MARGIN.md`. Valores de ahora: gate de margen del
`target build` de `86a5b414` (ELF de `cbe6e780` como última medida completa; el recorte final solo
baja `storage + ota` y `.text`).

| Ventana / módulo | Baseline 9c6f08ed | v3.6.18 | Δ |
|---|---|---|---|
| XIP imagen (piso 2 304) | 581 072 / 584 306, libres 3 234 | 581 340 / 584 306, libres **2 966** | +268 usados, 662 sobre el piso |
| RAM `.data + .bss` (piso 4 096) | 94 092 / 98 304 | **88 648 / 98 304**, libres 9 656 | **+5 444 libres** |
| `.data` | 876 | 876 | 0 |
| `.bss` | 93 216 | **87 752** | −5 464 |
| POOL (piso 8 192) | 311 200 / 320 512 | **308 300 / 320 512**, libres 12 212 | −2 900 usados |
| LOWBUF (piso 1 024) | 29 144 / 32 768 | **26 840 / 32 768**, libres 5 928 | +2 304 libres |
| NOINIT | 15 696 / 15 696, libres 0 | **11 812 / 15 696**, libres 3 884 | **−3 884 usados** |
| RAMTEXT | 3 964 / 4 988 | 3 848 / 5 008, libres 1 160 | −116 usados |
| reach de llamadas RAM→XIP | — | 8 300 B (piso 8 192) | ok |
| Ramificación por módulo | — | `storage + ota` **19 952 bajo su cap de 19 968** (cap no movido) | `--allow-growth "storage + ota=150"` |

Lectura honesta: el margen **no** se ganó en XIP. Esta fase gasta 268 B de XIP (el bloque EQ/M-WIDTH
y su validación); el margen de XIP queda en 662 B sobre el piso. Lo que sostiene la campaña es lo que
liberaron las fases 6 y 11 (NOINIT +3 884, RAM +5 444, `.bss` −5 464), no este cambio.

`tests/xip_snapshot.json` se re-basó desde el ELF AC791N de `86a5b414` con `--accept-below-ideal`
escrito (la banda ideal de 4 096 B ya estaba 862 B por debajo antes de esta fase); el snapshot anota
la razón. `tests/xip_snapshot.json` es de solo-crecimiento en `.data/.bss/.pool/.lowbuf/.noinit/
.ram_text`: el árbol final queda por debajo o igual y el gate pasa.

## 4. CPU, underruns, FPS, tiempo y calidad musical

No hay medida nueva de CPU, underruns ni FPS en esta fase: no hay unidad física. Lo que la campaña
midió y dejó escrito, con su clase:

- CPU/multicore: `docs/CPU_MULTICORE_OPTIMIZATION.md`, `docs/PHASE9_CPU_MULTICORE_MARGIN.md`
  (los candidatos de firmware de la fase 4 se revirtieron con su medición).
- DRUM/mix: `docs/DSP_MIX_DRUM_OPTIMIZATION.md` (25 WAV del DRUM idénticos SHA-256, puerta
  `tests/drum_wav_test.py`; el MORPH sin división se revirtió por presupuesto).
- FPS/UI: `docs/UI_FPS_OPTIMIZATION.md` (13 pantallas, flicker, techos 693/18/1 px),
  `docs/UI_MICRO_REFINEMENT.md` (no implementado: `graph (the pages)` en 0 B libres).
- Timing y musicalidad: `docs/MUSICAL_TIMING_MULTITRACK_OPTIMIZATION.md`
  (`note_duration_load_test`, MIDI on/off 42 bloques = −32 muestras dentro de un bloque; doce voces,
  robo con compuerta, cinco pistas, DRUM).
- Audio de integridad: `docs/PHASE10_DSP_DRUM_AUDIO_INTEGRITY.md`.
- Global Color: **no habilitado**. Implementado y medido en **HOST** (78 checks en
  `tests/global_color_test.c`, rama `fase-10-global-color`, `449cefc0`), no entra: etapa por parte
  27 030 B en `fx + slicer` contra un tope de 26 880 y 120 070 B de páginas contra 120 064. Diseño en
  `docs/GLOBAL_COLOR_DESIGN.md`. Presupuesto para una versión ligera: ≤84 B en `fx + slicer` y ≤12 B
  en páginas.
- Seis pistas: **no habilitado**. `FELUCCA_NPART=6` desborda XIP en 1 714 B (`ld: region 'XIP'
  overflowed by 1714 bytes`, run 52629449373). Coste de la 6ª parte medido: 4 462 B en 53 arreglos
  (`tests/six_parts_size.c`, `tests/six_parts_size_test.py`). Con `-DNPART=6` pasan multitrack_out,
  mix_sum, mc_six6, project, editor; `ui_test` tiene 1 fallo esperado (aserción fija TRACKS 5) de
  1 835. Estado en `docs/SIX_PARTS_READINESS.md`, `docs/FASE2_PREPARACION_SEIS_PISTAS.md`,
  `docs/FASE3_8_MULTICORE_SEIS_PISTAS.md`.

Ningún cambio de esta fase toca audio, motores, UI ni presets: el único cambio de firmware es el
empaquetado de `project.c` y no altera ningún sonido.

## 5. Cambios y tests de la fase

- **Test de fase 11 que nunca corría bien**: `tests/six_parts_size_test.py` recibe las tablas impresas por
  `six_parts_sz5`/`sz6`, pero `tests/run_tests.sh` le pasaba los binarios; el `host tests` de la fase 12
  lo destapó (`UnicodeDecodeError` al leer el ejecutable) y el gate de coste de la sexta parte nunca
  había medido nada en CI. Corregido: la salida de los dos binarios va a `six_parts_sz5.txt` /
  `six_parts_sz6.txt` y el test los lee. **HOST**: 12 checks ok, 4 462 B por la sexta parte.

- Firmware: `firmware/src/project.c` (bloque `'E' 'M'` y `proj_em_def`), `FELUCCA_VERSION` →
  `"v3.6.18"` (`firmware/src/felucca.c`), README y CHANGELOG.
- Tests: `tests/project_test.c` (3 checks nuevos), `tests/irq_pairs_test.py` (ancla re-fijada, sin
  tocar la ventana).
- Release: `tests/xip_snapshot.json` re-basado desde el ELF AC791N de `86a5b414` con razón escrita,
  `.github/workflows/target.yml` declara `--allow-growth "storage + ota=150"` con comentario,
  `tests/margin_baseline.json` re-escrito desde ese mismo ELF (`--commit 86a5b414`).
- Commits: `2794fa89` (fix + bump + tests), `241747a0` (primer recorte, snapshot), `cbe6e780`
  (segundo recorte), `86a5b414` (tercer recorte) y el commit de este informe con la línea base.

## 6. CI y release

El release (tag `v3.6.18`, artefacto `.fwsc`, manifest, checksums, `versions.json`, sitio, portal,
QG1 emulator/WASM, installer) lo produce `tag and publish` → `release v3.6.18` en el push a `main`.
Estado por commit:

| Commit | coherence | emulator | host tests | target build | release package |
|---|---|---|---|---|---|
| `2794fa89` | verde | verde | rojo (`irq_pairs` ancla) | rojo (`storage + ota` 20 002 > 19 968) | rojo (arrastre) |
| `241747a0` | verde | verde | — | rojo (`storage + ota` 19 984) | — |
| `cbe6e780` | verde | verde | — | rojo (`storage + ota` 19 974) | — |
| `86a5b414` | verde | verde | cancelado (lo reemplaza el siguiente push) | rojo solo por la línea base vieja (gate con `--write`: 0 fallos, `storage + ota` 19 952 ≤ 19 968) | — |
| `f93fc401` | verde | — | rojo (`six_parts_size_test`, fase 11: le pasaba binarios en vez de tablas) | **verde** | rojo (arrastre) |
| `56d3ef35` | verde | — | **verde** | **verde** | **verde** |
| `489764ea` (release, CI) | verde | — | — | — | — (tag and publish y pages, verdes) |

`56d3ef35` es el último commit con firmware y el que produjo el release: `release package` commiteó
el paquete y el sitio (`489764ea`), `tag and publish` creó el tag y la release, `pages` publicó y
verificó el origen vivo, y `release v3.6.18` construye y atesta el binario. Comprobado aquí:
`tools/coherence_check.py` → ok (v3.6.18: paquete, manifest, sitio, emulador, installer, SHA256SUMS);
`tools/site_check.py` → ok; release `v3.6.18` publicada (no draft, no prerelease) con
`felucca-v3.6.18.fwsc`, `felucca-v3.6.18.fwsc.manifest.json`, `build-manifest-v3.6.18.json`,
`qg1-emulator-v3.6.18.zip` y `SHA256SUMS`. La emulación y el WASM van dentro de `release package`
(de ahí que en `56d3ef35` no haya un run `emulator` aparte).

Después del release solo se añadió este informe (sin cambio de firmware, sin bump).

## 7. Riesgos pendientes (sin disimulo)

1. **Sin unidad física**: nada de esto declara estabilidad, arranque o rendimiento reales. El cuelgue
   de 90 min sigue pendiente de una unidad con firmware validado.
2. **XIP al límite**: 662 B sobre el piso; la banda ideal de 4 096 B está 862 B por debajo desde
   antes. Global Color (≤84 B en `fx + slicer`, ≤12 B en páginas) y las seis pistas (1 714 B) no
   entran sin liberar XIP en otro módulo.
3. **Módulos al tope**: `graph (the pages)` 0 B; `fx + slicer` 92 B; `storage + ota` queda 16 B bajo
   su tope (19 952 de 19 968). Cualquier cambio en esos módulos pide recortar o declarar crecimiento;
   los caps no se mueven.
4. **Tests que no corren en este host Windows**: `morph_test`, `regress`, golden renders y la suite
   completa (`sys/wait.h`, `sys/resource.h`); los corre CI.
5. **`--allow-growth` es deuda declarada**, no margen: `XIP=3916`, `storage + ota=150` y el resto
   siguen anotados en `target.yml`; la línea base nueva es el punto de partida del próximo trabajo.
