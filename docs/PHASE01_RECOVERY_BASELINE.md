# FASE 1/16 — Recuperación integral, forense v3.6.17, baseline AC791N y ABOUT

Fecha: 2026-12-31. Rama de trabajo: `main` sobre `ea5d1304b34be833ae549d966253702e6f041464`
(v3.6.23, Fase 8/8 cerrada). Esta fase entrega código, medición antes/después, documento y la
release patch **v3.6.24** de la línea 3.6.x publicada con `tools/ship.py`; el cierre de pendientes
posterior (limpieza de módulos redundantes y release **v3.6.25**) está en
`docs/FASE1_16_CIERRE_MARGENES_2026-12-31.md`.

Clases de evidencia: **[ELF AC791N]** (artefacto de CI `ac791n-…`), **[CI]** (workflows de GitHub
Actions), **[HOST]** (clang local / runner x86-64), **[WASM]** (build de CI), **[FÍSICO]** (unidad
FM-1). **No hubo unidad FM-1 conectada en esta sesión**: todo lo físico es **[NO MEDIDO]**; no se
flasheó, no se tocó el bootloader ni las particiones.

---

## 1. Recuperación de pendientes

Revisado sobre el estado real del repositorio (issues, PRs, commits recientes, documentos de
continuidad y recovery points):

| elemento | estado al abrir la fase | acción en esta fase |
|---|---|---|
| Issue #113 (`CAUSE PC OUT OF RANGE` al cargar proyecto, v3.4.64) | abierto; necesita el proyecto original y captura física | **sigue abierto**; no se cierra por suposición. Es otro incidente que v3.4.64, no la captura v3.6.17 |
| PRs abiertos | ninguno | — |
| CI de `ea5d1304` | `host tests`, `coherence`, `target build`, `release package`, `tag and publish`, `emulator` verdes | línea base de esta fase |
| Release publicada | v3.6.23 (`tag bdaf8f87 → c70329cd`), 5 assets, 4 atestaciones | se mantiene intacta; esta fase publica v3.6.24 |
| Forense `CPU EXCEPTION v3.6.17` | cerrada en software (`docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md`, `docs/FASE2_P0_CAPTURE_PART_2026-12-30.md`, `docs/CPU_EXCEPTION_V3.6.17_FIX_AND_VALIDATION.md`) | verificada de nuevo contra sus ELF/MAP y tests; no se rehízo |
| `docs/RECOVERY_POINT_STABILITY_2026-12-28.md`, `docs/FINAL_STABILITY_RESOURCE_MARGIN.md`, `docs/FINAL_12_PHASES_STABILITY_OPTIMIZATION.md`, `docs/FASE_8_INTEGRACION_FINAL_2026-12-30.md`, `docs/FASE3_RESOURCES_2026-12-28.md`, `docs/UI_FPS_OPTIMIZATION.md` | vigentes | consultados; sin contradicción con el baseline medido |
| Gates de recursos (`resource_map`, `budget`, `margin_gate`, `stack_scan`, `xip_gate`) | verdes en `ea5d1304` | verdes con el ELF final; snapshot XIP actualizado desde el ELF medido |
| Mejora UI ABOUT/monitor | pendiente de esta fase | implementada, medida y probada (§6) |
| Seis pistas (`NPART=5`) | en cuarentena; faltan ~4,2 KB de XIP para el piso de 2304 | no se toca; sigue pendiente declarado |
| Workflow `release` atestiguado (`zvenson/fm1-build`) | rojo por su `host suite` propia desde v3.6.9; informe `docs/RELEASE_ATESTIGUADO_HOST_SUITE_2026-12-30.md` | no se tocó el workflow compartido ni se movió ningún golden; sigue pendiente heredado |
| JEDEC `0xB36014` (UC25HQ80) | sin lectura física | `[NO MEDIDO]`; sigue pendiente |

No se encontraron TODO/FIXME reales nuevos ni cambios revertidos que afecten a esta fase.

---

## 2. Forense del crash físico v3.6.17 (verificación)

**Evidencia de la unidad**: captura de pantalla transcrita en `artifacts/forensics/v3.6.17/`
(`transcript_raw.txt`, `transcript_normalized.txt`, `decode.txt`, `disasm_*.txt`, `symbols.txt`,
`elf_symbols.json`, `SHA256SUMS.txt`). No hay foto original adjunta; la transcripción es la
evidencia archivada. **[FÍSICO, captura de pantalla]**

Datos conservados: `PC 02071310 XIP*`, `RETS 0201407A`, `SP 01C799DC`, `VEC 00000001`,
`CORE 0`, `DBG 00001000`, `C1 09`, `PK 62`, `ISR PART`,
`TR 00000000 / E92B6792 / 8118E040 / 5354AB54`, `PV -1281943912 C5131BBC`.

### 2.1 Identidad exacta usada (no el ELF actual)

| pieza | valor | verificación |
|---|---|---|
| tag / commit firmware | `v3.6.17` → `2c10bfb7`; fuentes `c5312882` | `git rev-list` |
| `felucca.elf` | 679 928 B, SHA-256 `0a8bca3e5ca8fa80544953b6ce0b361432e5117948e1c4a542fc2dea4024fe11` | `sha256sum`; copia en `artifacts/forensics/v3.6.17/` |
| `felucca.map` | SHA-256 `36839c52def218f9f46a6cafdb23e8bbeb670fc816ba8c7770e75aec89448309` | `sha256sum` |
| `felucca.bin` | 581 168 B, `ae12bc1d…bc10` | manifiesto v3.6.17 |

Verificado en esta fase **[HOST]**:

- `SHA256SUMS.txt` de los archivos guardados: **todos coinciden**.
- `tests/crash_v3617_symbols_test.py`: verde contra el ELF/MAP de v3.6.17.
- `tests/crash_v3617_forensics_test.c` compilado y ejecutado: **verde (10 checks)** — PART es
  captura del bloque RAM, causa `PC OUT OF RANGE`, core 0, no segundo fallo; `usp` en pila de
  usuario; PC crudo con marca `XIP` normaliza a `0x02071310` dentro de XIP y bajo `_ecode`;
  `RETS 0x0201407A` alineado y en código; centinela `etm[3]`; palabras obsoletas y PV decodifican
  a la foto; `ID 21F53F5F` se reproduce con `count 2` y `uptime 0x90DB`.
- `tools/forensics_v3617.py` regeneró `symbols.txt` y `elf_symbols.json` **idénticos** a los
  archivados. Los extractos `disasm_*.txt` no se pudieron regenerar en este host Windows porque
  el `llvm-objdump` local no reconoce el objetivo pi32v2 y no hay herramienta JieLi local; esa
  parte se apoya en los tests y en los archivos archivados (no se afirma una comparación que no se
  corrió). **[HOST; extracción de disasm local: bloqueada]**

### 2.2 Resultado de la investigación (cerrada en software)

- **PC 0x02071310 = `graph_slicer+0x128`** (tarea de dibujo); **RETS 0x0201407A** cae dentro del
  wrapper `fm1_alnk0_irq` (ISR de audio). La captura es **PART válida del bloque RAM**: el tail
  XIP no llegó a escribir `FULL` ni reemplazó el centinela, coherente con un fallo de búsqueda
  XIP/SFC en el tail; no es un fallo del manejador antes del registro.
- **No se declara causa raíz del fetch rechazado.** Quedan dos hipótesis vivas: **H1** (excepción
  dentro de la ISR de audio; `rets` vivo en `[0x0201407A, 0x020140EA)` o `fm1_ticks`) y **H2**
  (excepción en la tarea en `graph_slicer+0x128`; `rets` quedó con el valor de la ISR). El
  registro actual no las separa.
- El arreglo de instrumentación ya está en el firmware desde v3.6.19 (fuera de esta fase):
  `nested.INISR`, `RE`/`RX` y `RAW` en la captura, y espera acotada del SFC para que un SFC
  ocupado momentáneo no convierta la captura en `PART`. **La próxima captura física decide H1/H2.**
  `FULL` sigue siendo la única marca de captura completa; no se aplicó clamp al PC ni se sustituyó
  ningún retorno.

Referencias: `docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md`,
`docs/FASE2_P0_CAPTURE_PART_2026-12-30.md`, `docs/CPU_EXCEPTION_V3.6.17_FIX_AND_VALIDATION.md`.

---

## 3. Baseline completo del ELF AC791N (v3.6.23, `ea5d1304`)

Fuente: artefacto de CI `ac791n-ea5d1304…` (run `52850371675`, `target build` verde), descargado a
`build/phase01_ci/`. No se usa el `build/` local para estas cifras. **[ELF AC791N]**

Identidad medida:

| archivo | SHA-256 | tamaño |
|---|---|---|
| `felucca.elf` | `905225933eccd9f5ff7fe2020aa2953849a0cd4d000d81dac3e5121b8c7ce046` | — |
| `felucca.map` | `077e53497b3dffa537203b3a40ddfddfa3a322763c85420ee5681d463b8d5710` | — |
| `felucca.bin` | `ab300f88f007d90c305acf19cfa4ce84c015dab3c5d4dee8fcb83ecf3600be` | 581 432 B |
| `felucca.dis` | `711463169f339e6a603d439dbb3a918c1808aa42d04f8b010a959d8559c4aded` | — |

### 3.1 Ventanas: usado, libre, piso, margen y tendencia

| ventana | usado | ventana / budget | libre | piso | margen sobre piso | tendencia | clase |
|---|---:|---:|---:|---:|---:|---|---|
| XIP (app slot) | 581 432 B | 584 306 B | 2 874 B | 2 304 B | **+570 B** | v3.6.17 581 168 → v3.6.23 581 432 (+264); vs v3.6.22 −136 | ELF AC791N |
| RAMTEXT (código RAM) | 3 904 B | 4 976 B | 1 072 B | n/a | — | estable | ELF AC791N |
| RAMTEXT `reach` | 8 428 B | — | — | 8 192 B | **+236 B** | v3.6.23 → v3.6.24 −208 (8220) | ELF AC791N |
| `.data` | 876 B | — | — | — | — | estable | ELF AC791N |
| `.bss` | 87 740 B | — | — | — | — | estable | ELF AC791N |
| `.data+.bss` (mapa) | 88 616 B | 98 304 B | 9 688 B | 4 096 B | **+5 592 B** | v3.6.17 88 648 → v3.6.23 88 636 (−12); vs v3.6.22 −44 | ELF AC791N |
| RAM usada (budget, incluye 20 B de relleno) | 88 636 B | 98 304 B | 9 668 B | 4 096 B | **+5 572 B** | −20 desde v3.6.17 | ELF AC791N |
| POOL (fila budget) | 308 300 B | 320 512 B | 12 212 B | 8 192 B | **+4 020 B** | constante desde v3.6.17 | ELF AC791N |
| POOL + pilas core 1 (mapa) | 315 488 B | 327 680 B | spare 12 192 B | 8 192 B | **+4 000 B** | pilas core 1 7 188 B constantes | ELF AC791N |
| LOWBUF | 26 844 B | 32 768 B | 5 924 B | 1 024 B | **+4 900 B** | +4 desde v3.6.17 (v3.6.22) | ELF AC791N |
| NOINIT | 11 812 B | 15 696 B | 3 884 B | 0 B | **+3 884 B** | constante | ELF AC791N |
| DMA | — | — | — | — | — | no hay región DMA separada en `app.ld`; los búferes de audio/DMA viven en `.pool`/`.lowbuf` | ELF AC791N; uso real DMA **[NO MEDIDO]** |

Tendencia de imagen por release (manifiestos firmados de `release/`):

| versión | imagen B | libre XIP | RAM `.data+.bss` | LOWBUF | POOL |
|---|---:|---:|---:|---:|---:|
| v3.6.17 | 581 168 | 3 138 | 88 648 | 26 840 | 308 300 |
| v3.6.18 | 581 340 | 2 966 | 88 648 | 26 840 | 308 300 |
| v3.6.19 | 581 412 | 2 894 | 88 648 | 26 840 | 308 300 |
| v3.6.20 | 581 540 | 2 766 | 88 648 | 26 840 | 308 300 |
| v3.6.21 | 581 540 | 2 766 | 88 648 | 26 840 | 308 300 |
| v3.6.22 | 581 568 | 2 738 | 88 680 | 26 844 | 308 300 |
| **v3.6.23** | **581 432** | **2 874** | **88 636** | **26 844** | **308 300** |
| v3.6.24 (candidato 40d368a9) | 581 648 | 2 658 | 88 636 | 26 844 | 308 300 |

### 3.2 Pilas (análisis estático del ELF AC791N; no es high-water físico)

| pila | ventana / presupuesto | peor cadena estática | uso | margen estático | clase |
|---|---:|---:|---:|---:|---|
| usuario core 0 | 14 080 B | 7 640 B~ (`fm1_main → … → lz4_expand`, lower bound por llamada indirecta) | 54 % | 6 440 B | ELF AC791N |
| excepción / ISR | 7 936 B | 1 228 B (ALNK0 + TIMER5 anidado; ALNK0 756, TIMER5 472) | 16 % | 6 708 B | ELF AC791N |
| core 1 (`c1_stacks`) | 7 188 B | desconocido (llamada por registro; `fm1_c1_main` lower bound no acotado) | — | **[NO MEDIDO]** | ELF AC791N / físico |

`tools/stack_scan.py --gate` verde: 2 299 funciones, 11 527 aristas, 34 llamadas indirectas;
`stack_worst`: peor cadena 7 644 B~ (54 % de la ventana). Pintura/high-water reales **[NO MEDIDO]**.

### 3.3 Código por módulo (XIP; `budget.py`, AC791N)

| módulo | usado (v3.6.23) | cap | libre | v3.6.24 (40d368a9) | libre v3.6.24 | tendencia |
|---|---:|---:|---:|---:|---:|---|
| `ui (the rest)` | 133 148 B | 133 376 B | 228 B | 133 280 B | **96 B** | +132 B por ABOUT |
| `graph (the pages)` | 120 060 B | 120 064 B | **4 B** | 120 060 B | 4 B | sin cambio; módulo crítico |
| `graph + sequencer` | 71 528 B | 71 680 B | 152 B | 71 528 B | 152 B | sin cambio |
| `core + unattributed` | 47 222 B | 47 360 B | 138 B | 47 222 B | 138 B | sin cambio |
| `engines` | 30 606 B | 30 720 B | 114 B | 30 606 B | 114 B | sin cambio |
| `fx + slicer` | 26 800 B | 26 880 B | 80 B | 26 800 B | 80 B | sin cambio |
| `storage + ota` | 20 074 B | 20 224 B | 150 B | 20 074 B | 150 B | sin cambio |
| `voice + mod` | 17 572 B | 17 664 B | 92 B | 17 572 B | 92 B | sin cambio |
| `usb + midi` | 4 222 B | 4 352 B | 130 B | 4 222 B | 130 B | sin cambio |
| `libc` | 330 B | 512 B | 182 B | 330 B | 182 B | sin cambio |

XIP de código total: 471 684 B en v3.6.23 (471 892 B en `40d368a9`); suma de módulos 471 562 B
(filtrado de funciones XIP); `.text` 578 536 B → 578 752 B (+216 B). Constantes en `.text`
(`xip_audit`): 721 ventanas, 88 788 B en v3.6.23 y en `40d368a9`; los 109 748 B de v3.6.23 eran
imagen − código (incluye copia flash del código RAM y bloque de arranque empaquetado), no
constantes de `.text`. `xip_audit`: 1 589 funciones `.text` (471 768 B en `40d368a9`), 721
constantes (88 788 B), 0 B duplicados, 0 cambios contra `tests/xip_snapshot.json` en `ea5d1304`.
**[ELF AC791N]**

### 3.4 Funciones críticas (tamaño XIP, `xip_audit`, AC791N)

| función | B | función | B |
|---|---:|---|---:|
| `ui_input_frame` | 19 648 | `gen_confirm_frame` | 5 934 |
| `fm1_main` | 18 010 | `events_block` | 5 780 |
| `draw_columns` | 10 762 | `draw_graph` | 5 526 |
| `gen_make` | 9 500 | `seq_step` | 4 496 |
| `ed_handle` | 9 400 | `graph_home_view` | 3 862 |
| `draw_layer` | 7 948 | `menu_document` | 910 → 1 106 (**+196** por ABOUT) |
| `draw_gen_page` | 7 694 | | |
| `edit_param` | 7 028 | | |
| `part_dice` | 6 828 | `graph_tech` | 6 510 |
| `LZ4_TAB_BLOB` | 29 479 | `PRESET_BLOB` | 7 245 |

Blobs mayores: `GENRE` 2 352, `PN_PACK` 2 051, `AF_S_G` 1 708; duplicado de 64 B
`N_FM6_PATCH ↔ N_BYTE` (informativo, no se tocó).

### 3.5 UI y EDIT: código y coste de render

- **Código [ELF AC791N]**: subsistema `ui/gfx` 82 865 B XIP + 10 012 B RAM; `generator`
  41 096 B XIP + 436 B RAM; `project` 21 485 B XIP + 32 180 B RAM. Módulos de páginas:
  `graph (the pages)` 120 060/120 064 B (4 B libres: no admite código nuevo);
  `graph + sequencer` 71 528/71 680 B. Funciones UI/EDIT listadas en §3.4.
- **Render [HOST x86-64, clang -O1; solo las proporciones valen en el dispositivo]**: redibujo
  completo `menu` 1 020 µs, `home` 2 760 µs, `edit_analog` 1 305 µs, `env` 1 730 µs, `lfo` 1 855 µs,
  `fx` 1 755 µs, `pattern` 1 700 µs, `mixer` 2 200 µs (LARGE `mixer` 2 200 µs); cuadro sin
  cambios en `roll_chords` 1,25 µs / `roll_playing` 3,75 µs / `drum` 0,00 µs; HOME visualizer
  1 073,8 µs; splash 410,3 µs por cuadro escrito.
- **Lint/alineación**: el barrido final de `ui_render` sobre este árbol da **0 hallazgos de lint,
  0 tintas sobre su propio color, 0 píxeles GREY/MONO desviados y 0 textos desalineados** (detalle
  del resultado final en §7). **[HOST]**
- **Dispositivo**: tiempo de cuadro y carga real de UI/EDIT en AC791N **[NO MEDIDO]**.

### 3.6 CPU por bloque de audio (lo medible y lo no medible)

- **[HOST x86-64, `tests/cpu_baseline.txt`, cc -O2]**: 69 presets; instrucciones por muestra
  44,1 kHz: mínimo 286, media 1 056, máximo 1 574. Por bloque de 32 muestras (≈725 µs):
  **mín. 9 152, media 33 792, máx. 50 368 instrucciones de host**.
- **[ELF AC791N, `tests/target_budget.py`, estático]**: presupuesto de instrucciones en bucles
  por función (ponderado por anidamiento y divisiones), no ciclos; `target build` verde en
  `ea5d1304` y en el candidato. Ejemplos de la tabla: `mix_block` 116, `events_block` 7 981,
  `analog_morph` 105, `fm6_render` 301, `fm6_op_run` 42, `noise_render` 245, `formant_render` 247,
  `wheel_render` 236.
- **Ciclos reales de CPU del AC791N por bloque** (core 0 y core 1) **[NO MEDIDO]**: hace falta
  instrumentación/lectura en la unidad; no se presentan los números de host como si fueran del
  chip.

---

## 4. Mejora UI: monitor de recursos en MENU > ABOUT

Cambio en `firmware/src/ui_menu.c` (bloque `AUDIO LOAD` de `menu_document`), más la firma de
caché `menu_sig` con `load_diag.valid` (`* 12289u`) para que el primer dato redibuje. Elegido
ABOUT porque `ui (the rest)` tenía margen y `graph (the pages)` solo 4 B libres; sin gráficos
nuevos ni búferes persistentes (solo se añade una barra con `cv_rect`, un rectángulo relleno y el
texto existente).

**Antes**: `NOW n%  PEAK m%` en una línea y `LATE l  SHED s` en otra; sin estado ni aviso visual;
los valores instantáneos y los acumulados iban mezclados y no se distinguía una medición ausente.

**Después**:

- Fila 1, **instantánea**: `NOW n% OK` / `NOW n% HIGH` (acento a partir del 85 %) /
  `NOW -- WAIT` sin medición; a su derecha, barra de margen de 84×6 px (pista `T_LINE`, relleno
  `T_THEME` o `T_ACCENT` si `HIGH`).
- Fila 2, **acumulada desde el encendido**: `PEAK m%  LATE l  SHED s`; la fila entera pasa a
  color de acento (`T_ACCENT`) si `PEAK ≥ 85 %`, o hay `LATE` o `SHED`.
- Colores por `T_*`/`ux_mix`, sin rampas ni estado propio; sin `printf`, sin memoria nueva.

**Coste medido [ELF AC791N]**:

| intento | módulo `ui (the rest)` | imagen XIP | reach | resultado |
|---|---:|---:|---:|---|
| base `ea5d1304` | 133 148 / 133 376 | 581 432 | 8 428 | — |
| primer diseño (`53c81ed2`) | 133 426 (**cap −50**) | 581 820 (+388) | 8 076 | rojo: cap y reach |
| compactado (`590187dc`/`f54b6ca2`) | 133 434 (**cap −58**) | 581 828 (+396) | 8 068 | rojo |
| mínimo (`e7711629`) | 133 332 (ok, +44 libres) | 581 700 (+268) | 8 168 (**−24**) | rojo: reach |
| **final (`40d368a9`)** | **133 280 / 133 376 (96 libres, +132)** | **581 648 (+216)** | **8 220 (+28 sobre piso)** | **verde** |

El coste XIP de la mejora es **216 B** (imagen) / **132 B** en `ui`; XIP libre queda en 2 658 B
(sobre el piso de 2 304, bajo el ideal de 4 096; registrado con
`tests/xip_snapshot.json --accept-below-ideal`). `menu_document` crece 196 B (910 → 1 106 B) y el
resto se reacomoda por LTO. No se movió ningún cap, piso, reserva ni baseline de márgenes; el
`--allow-growth` existente de `ui (the rest)=298` cubre los 132 B declarados.

**Prueba [HOST]**: `tests/ui_test.c` añade `qg_about_load()`:
1. sin medición: `WAIT`/`--`; con la primera medición: barra viva y `OK` (píxeles cambian);
2. `song.cpu_q8 = 240` (≈94 %): cambia barra/estado y avisa (`HIGH`, acento);
3. `load_diag.late = 3`: cambia el aviso de la fila acumulada.
Los tres checks pasan en local (`ui: all passed`, log `build/ui_test_final.log`).

---

## 5. Pruebas y compuertas ejecutadas

| prueba / gate | clase | resultado |
|---|---|---|
| `tests/crash_v3617_forensics_test.c` | HOST | verde (10 checks) |
| `tests/crash_v3617_symbols_test.py` | HOST | verde |
| `tools/forensics_v3617.py` símbolos | HOST | `symbols.txt` y `elf_symbols.json` idénticos; disasm local bloqueado (sin objdump pi32v2) |
| `tests/ui_test.c` (suite completa, con `qg_about_load`) | HOST | `ui: all passed` (rc 0) |
| `ui_render` barrido completo/lint/alineación | HOST | **0 lint, 0 tintas, 0 desalineados** (resultado final abajo) |
| `target build` del candidato `40d368a9` (run `52869517662`) | AC791N + WASM + CI | **verde**: AC791N, budgets, FLASH=0, WASM paridad |
| `resources_test.py`, `resource_map --check` | HOST sobre ELF AC791N | 14 checks, 0 fallidos |
| `budget.py --gate` | ELF AC791N | verde (XIP, reach 8220, módulos, .data+.bss, LOWBUF, POOL, NOINIT) |
| `margin_gate.py` | ELF AC791N | 0 fallos, 1 aviso XIP (354 B de reserva preventiva) |
| `xip_gate.py` contra snapshot actualizado | ELF AC791N | verde (`.text` +0 contra snapshot, XIP 2658 ≥ 2304) |
| `stack_scan --gate` / `stack_worst` | ELF AC791N | verde (7640 B~ peor cadena, 54 %) |
| `release` v3.6.24: `tools/ship.py` + CI (`host tests`, `coherence`, `emulator`, `release package`, `tag and publish`) | CI | ver §6 (se completa al publicar) |

No se debilitó ningún gate ni se movió ningún umbral. Los builds AC791N/WASM y la suite POSIX
completa se validan por CI (no hay toolchain pi32v2/emsdk local).

---

## 6. Release v3.6.24

La línea publicada es 3.6.x; un cambio de firmware sube un parche y se publica con
`python3 tools/ship.py --note "..."` (bump de `FELUCCA_VERSION`, README/CHANGELOG, commit, push,
CI, baseline de píxeles del runner si se movió, coherencia y sitio). Base de la release:
`ea5d1304` + commit de firmware/prueba/documento/snapshot XIP + commit de bump de `ship.py`.

Resultado de la publicación:

- commit de bump (`ship.py`): `5ef3e8b9`; commit de release/paquete: `69ded0da`;
- tag anotado `v3.6.24` → objeto `bfb15995` → commit `69ded0da`;
- assets publicados: `felucca-v3.6.24.fwsc` (610 572 B, SHA-256
  `3bb25feaa11d0982f6e85cdddfed8744024bacf7fe76eb9aad771fdeebb6d93e`),
  `felucca-v3.6.24.fwsc.manifest.json`, `build-manifest-v3.6.24.json`,
  `qg1-emulator-v3.6.24.zip` y `SHA256SUMS`;
- CI en `69ded0da`: `coherence`, `pages` y `tag and publish` verdes (run `52876383142`,
  `52876380499`, `52876385765`); el flujo `ship.py` dejó `ship_phase01.rc=0`; la verificación de
  coherencia/sitio/instalador/emulador quedó en v3.6.24;
- workflow `release` atestiguado run `52876498248`: heredado, sigue sin conclusión verde por su
  suite propia; no se tocó.

Release posterior de cierre de esta fase: **v3.6.25**, con la limpieza de módulos redundantes
(416 B de XIP y 408 B de `reach` recuperados), snapshot XIP actualizado y documentación en
`docs/FASE1_16_CIERRE_MARGENES_2026-12-31.md`.

---

## 7. Resultados finales de la sesión

- `ui_render` final de v3.6.24: ver `build/ui_render_final.log` / `report.txt`; `compile_rc`/`run_rc`
  en `build/ui_render_final.rc`; 0 lint, 0 tintas, 0 desalineados.
- `tests/ui_test.c` en v3.6.25 (clang -O1 local, HOST): `ui: all passed`, rc 0, 0 FAIL.
- `target build` de v3.6.25 (`4610f8ae`, run `52879613804`): verde en sus 3 jobs; AC791N
  581 232 B, XIP libre 3 074 B (+416), `reach` 8 628 B (+408), `graph (the pages)` 236 B libres
  (+232), `graph + sequencer` 308 B libres (+156), `ui` 16 B libres; `.text` 578 336 B (−416).
- Snapshot `tests/xip_snapshot.json` actualizado desde el ELF `7f982d1b…` con la razón de estar
  1 022 B bajo el ideal; `xip_gate.py` verde (`.text +0` contra snapshot).
- Release v3.6.25 publicada con `tools/ship.py`; los assets y el tag se verifican en la release de
  GitHub `v3.6.25` y su CI.

---

## 8. Pendientes reales al cierre de la fase

1. **Física FM-1 [NO MEDIDO]**: estabilidad, temporización, high-water de pilas, JEDEC, geometría,
   flasheo, recuperación y CPU real no se midieron; no se declara estable el dispositivo por un
   build verde ni por tests de host. No se flasheó ni se tocó bootloader/particiones.
2. **Causa raíz H1 vs H2 del crash v3.6.17** y excepción `pc 0x5E4` del 2026-12-27: necesitan
   captura física con el firmware instrumentado actual; issue #113 (v3.4.64) sigue abierto.
3. **Seis pistas (`NPART=5`)**: siguen en cuarentena; faltan ~4,2 KB de XIP para el piso de 2 304 B
   y ninguna ventana lo permite hoy sin sacrificar otra.
4. **Márgenes tras v3.6.25**: `reach` queda en +436 B sobre el piso (8628/8192),
   `graph (the pages)` con 236 B libres, `graph + sequencer` con 308 B libres y `ui (the rest)` con
   16 B libres; XIP queda en 3 074 B libres (+770 sobre el piso, 1 022 bajo el ideal de 4 096). El
   próximo cambio de UI/páginas debe liberar sus propios bytes antes de entrar.
5. **Workflow `release` atestiguado compartido**: rojo por su `host suite` propia; el paquete se
   publica con el `release package` de CI y atestaciones de `tag-and-publish.yml`; no se tocó el
   workflow heredado.
6. **JEDEC `0xB36014` (UC25HQ80)**: sin lectura física.

---

## 9. Reproducibilidad (comandos)

```bash
# baseline y ELF de una release (desde CI):
python3 tools/resource_map.py --elf <felucca.elf> --check --json <resources.json>
python3 tools/budget.py --elf <felucca.elf> --json
python3 tools/xip_audit.py --elf <felucca.elf> --dis <felucca.dis> --save tests/xip_snapshot.json
python3 tools/stack_scan.py <felucca.dis> <felucca.elf> --gate
python3 tools/stack_worst.py <felucca.dis> <felucca.elf>
python3 tests/xip_gate.py --elf <felucca.elf>
# forense v3.6.17:
python3 tests/crash_v3617_symbols_test.py
clang -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/crash_v3617_forensics_test.exe \
    tests/crash_v3617_forensics_test.c -lm && build/host/crash_v3617_forensics_test.exe
# release de firmware:
python3 tools/ship.py --note "FASE 1/16: ABOUT AUDIO LOAD con NOW/PEAK/LATE/SHED y barra de margen; baseline y forense v3.6.17 verificados"
```
