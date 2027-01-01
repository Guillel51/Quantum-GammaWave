# FASE 1/4 — Liberación profunda de recursos y preparación multipista

Fecha: 2027-01-01. Base exacta: **v3.7.3** (`e032f65e`, HEAD real del repositorio).
Rama de medición: `measure/phase1_4` (commits `e94f4faa`, `53985a6d`, `94c7c835`, `76fe4fb3`).
Release de cierre: **v3.7.4** de la línea 3.7.x, desde el mismo commit (flujo `tools/ship.py` + CI).

Clases de evidencia, sin mezclarlas:

- **[ELF AC791N]**: ELF, `.dis`, `.map`, `manifest.json`, `resources.json` y `budget.json`
  producidos por el runner `target build` (`ubuntu-24.04`). No son lecturas de una FM-1.
- **[CI]**: runs de GitHub Actions.
- **[HOST]**: compilación y ejecución local x86-64 (clang del host).
- **[NO MEDIDO]**: todo lo físico (FM-1, DMA/ISR reales, underruns, watchdog, pilas en ejecución).
  No se conectó ni se flasheó ninguna unidad; no se tocó bootloader, particiones ni recuperación.

## 1. Baseline obligatoria [ELF AC791N]

Run `target build` **`53132414252`** sobre `e032f65e` (v3.7.3), artefactos descargados en
`build/p1_base/` y `build/p1_base_res/`. Cifras oficiales de `resources.json` / `budget.json`:

| magnitud | baseline v3.7.3 |
|---|---:|
| imagen / XIP usado | 580 396 B |
| XIP libre (ventana 584 306) | **3 910 B** (piso 2 304; recomendado 3 072; ideal 4 096) |
| `.text` (XIP) | 577 500 B |
| funciones / constantes en `.text` | 1 598 / 471 668 B · 714 / 87 922 B |
| código (`budget.json`) | 471 792 B |
| reach de llamadas RAM | 8 320 B (piso 8 192) |
| RAM `.data+.bss` | 86 752 / 98 304 B (11 552 libres; piso 4 096) |
| POOL (incluye stacks core 1) | 315 200 / 327 680 B (12 480 libres; piso 8 192) |
| LOWBUF | 26 332 / 32 768 B (6 436 libres; piso 1 024) |
| NOINIT | 11 840 / 15 696 B (3 856 libres; piso 0) |
| RAMTEXT | 3 904 / 4 976 B (1 072 libres; sin piso) |
| reach / RAMTEXT (+ reach, `budget.json`) | 3 904 / 10 416 B, libre 6 512, reach 8 320 |
| stacks user / exception / core 1 | 14 080 / 7 936 / 7 180 B |
| peor cadena estática usuario | 5 500 B (39 % de 14 080) |
| ALNK0 (ISR audio) / TIMER5 anidada | 756 B / 1 228 B (16 % de 7 808) |
| memoria por pista (HOST `sizeof`, 53 arrays) | **4 462 B**; +1 536 B de scratch LOWBUF con seis |
| memoria por voz (`voice_t`) | **104 B** |
| `track_t` / `eng_arena_t` / `slot_arena_t` | 2 008 / 1 200 / 92 B |
| `vpool[VPOOLN]` / `VPOOLN` | 17 slots (12 voces + 5 pistas) |

### 1.1 Módulos XIP del baseline

| módulo | XIP | cap | libre |
|---|---:|---:|---:|
| `core + unattributed` | 47 318 | 47 360 | 42 |
| `engines` | 30 602 | 30 720 | 118 |
| `fx + slicer` | 26 844 | 26 880 | 36 |
| `graph (the pages)` | 120 042 | 120 064 | 22 |
| `graph + sequencer` | 71 314 | 71 680 | 366 |
| `storage + ota` | 20 062 | 20 224 | 162 |
| `ui (the rest)` | 133 338 | 133 376 | 38 |
| `usb + midi` | 4 172 | 4 352 | 180 |
| `voice + mod` | 17 572 | 17 664 | 92 |
| `libc` | 330 | 512 | 182 |

### 1.2 Memoria por motor [ELF AC791N, `tools/engine_size.py` sobre símbolos]

Los diez motores no cambian en esta fase (`engines` 30 602 → 30 602 B).

| motor | XIP | `.data` | `.bss` | XIP mayor |
|---|---:|---:|---:|---|
| LOFI | 7 692 | 0 | 58 | `lofi_float` 2 330 |
| FM6 | 5 782 | 0 | 846 | `fm6_render` 2 014 |
| DRUM / DRUM-X | 3 562 | 4 | 1 549 | `dx_core` 1 320 |
| ANALOG | 3 996 | 0 | 146 | `analog_ext` 1 042 |
| WHEEL | 2 296 | 0 | 530 | `wheel_render` 712 |
| VOICE (formant) | 2 551 | 4 | 50 | `formant_render` 1 752 |
| WTABLE | 2 526 | 0 | 56 | `wt_render` 1 402 |
| NOISE | 2 474 | 0 | 48 | `noise_render` 1 666 |
| ADDTV | 1 812 | 0 | 214 | `add_render` 782 |
| PHASE | 1 880 | 0 | 68 | `phase_render_impl` 906 |
| DIGITAL | 0 | 0 | 0 | no se compila (`FELUCCA_FM4=0`) |

### 1.3 Memoria por FX [ELF AC791N]

`fx + slicer` = **26 844 B de XIP** y **0 B de `.data/.bss`** (el estado de audio vive en POOL/LOWBUF
o en `fx`). Buffers principales de FX en POOL, medidos por `llvm-nm --print-size`:

| recurso | símbolo | bytes | ventana |
|---|---|---:|---|
| Delay | `dly_buf` | 131 072 | POOL |
| Reverb | `rv_buf` | 32 768 | POOL |
| Slicer | `sl_buf` | 32 768 | POOL |
| Chorus | `cho_buf` | 4 096 | POOL |
| COMB (3 rings perezosos) | `comb_ring` | 3 072 | POOL |
| Generador Wavetable | `WT_GEN` | 6 192 | `.bss` |
| Canvas UI (no es DSP) | `cv_buf` | 59 520 | POOL |

Coste estático de CPU por FX (documento `docs/FASE_4_8_CPU_2026-12-02.md`, no re-medido aquí):
REVERB ROOM 152, REVERB SPRING 127, SLICER 801, buses 116, capa `perf_*` 335, metrónomo 30,
matriz de modulación 55. Esta fase no cambia el audio ni los motores/FX.

## 2. Cambios aplicados y bytes recuperados

Todo el margen sale de código fuente real. No se movieron caps, pisos, reservas, umbrales,
`--allow-growth` ni flags de aceptación. No se tocó DSP, motores, preset, formato de proyecto,
calidad de efectos ni el número de voces.

### 2.1 Tabla antes / después

Run final `target build` **`53140710651`** sobre `76fe4fb3` (`ac791n-76fe4fb3…` y
`resources-76fe4fb3…`, descargados en `build/p1_b4/` y `build/p1_b4_res/`):

| magnitud | baseline v3.7.3 | final Fase 1/4 | delta |
|---|---:|---:|---:|
| imagen / XIP usado | 580 396 B | **580 264 B** | **−132 B** |
| XIP libre (ventana 584 306) | 3 910 B | **4 042 B** | **+132 B** |
| `.text` | 577 500 B | **577 368 B** | −132 B |
| funciones en `.text` | 1 598 / 471 668 B | **1 599 / 471 534 B** | −134 B (una función más: `rowb_init` fuera de línea) |
| constantes en `.text` | 714 / 87 922 B | 715 / 87 938 B | +16 B (tabla `graph_diag.CN`) |
| código (`budget.json`) | 471 792 B | **471 656 B** | −136 B |
| reach RAM | 8 320 B | **8 456 B** | **+136 B** |
| RAM `.data+.bss` | 86 752 / 98 304 | 86 752 / 98 304 | 0 |
| POOL (incluye stacks) | 315 200 / 327 680 | 315 200 / 327 680 | 0 |
| LOWBUF | 26 332 / 32 768 | 26 332 / 32 768 | 0 |
| NOINIT | 11 840 / 15 696 | 11 840 / 15 696 | 0 |
| RAMTEXT | 3 904 / 4 976 | 3 904 / 4 976 | 0 |
| stacks user / exception / core 1 | 14 080 / 7 936 / 7 180 | 14 080 / 7 936 / 7 180 | 0 |
| peor cadena estática usuario | 5 500 B (39 %) | 5 500 B (39 %) | 0 |
| ALNK0 / TIMER5 anidada | 756 / 1 228 B | 756 / 1 228 B | 0 |

### 2.2 Bytes recuperados por módulo

| módulo | baseline | final | delta | cap | libre final |
|---|---:|---:|---:|---:|---:|
| `graph (the pages)` | 120 042 | **119 918** | **−124** | 120 064 | 146 |
| `voice + mod` | 17 572 | **17 548** | **−24** | 17 664 | 116 |
| `core + unattributed` | 47 318 | 47 332 | +14 (atribución LTO/tablas) | 47 360 | 28 |
| `engines` | 30 602 | 30 602 | 0 | 30 720 | 118 |
| `fx + slicer` | 26 844 | 26 844 | 0 | 26 880 | 36 |
| `graph + sequencer` | 71 314 | 71 314 | 0 | 71 680 | 366 |
| `storage + ota` | 20 062 | 20 062 | 0 | 20 224 | 162 |
| `ui (the rest)` | 133 338 | 133 338 | 0 | 133 376 | 38 |
| `usb + midi` | 4 172 | 4 172 | 0 | 4 352 | 180 |
| `libc` | 330 | 330 | 0 | 512 | 182 |

Símbolos con cambio medido (`llvm-nm --print-size`, ELF baseline vs final):

| símbolo | baseline | final | delta |
|---|---:|---:|---:|
| `graph_diag` | 2 050 | 1 944 | **−106** |
| `draw_graph` | 5 480 | 5 462 | −18 (LTO) |
| `voice_stats` | 144 | 132 | **−12** |
| `slot_arena_at` | 26 | 14 | **−12** |
| `rowb_init` | 0 (inline) | 14 (noinline) | +14 |
| `graph_diag.CN` | 0 | 16 | +16 |
| `rowb_str` / `rowb_int` | 44 / 92 | 44 / 92 | 0 (ya estaban fuera de línea) |
| `trk_note_on` / `seq_src` | 1 598 / 44 | 1 598 / 44 | 0 (intentos revertidos) |

### 2.3 Qué se hizo, por archivo

- `firmware/src/rowb.h`: `rowb_init()` pasa a `noinline` (14 B, un solo cuerpo para las 9
  inicializaciones de `graph_diag`); `rowb_str()` y `rowb_int()` se mantienen fuera de línea.
- `firmware/src/voice.c` y `firmware/src/core.h`:
  - `slot_arena_at()` hace el acceso directo (los llamadores ya pasan `VSLOT()` válido) y se
    mantiene `noinline` para que LTO no lo copie dentro de `add_render`/`wheel_render` (26 → 14 B).
  - `voice_stats()` recorre `vpool[0..VPOOLN-1]` una sola vez en lugar de `NPART × NVOICE`.
  - se elimina la función muerta `voice_peak_now()`; el pico se conserva en `voice_peak` y se
    actualiza en `voice_stats()`.
- `firmware/src/ui_graph.c`:
  - `graph_diag()` (GLO > MONITOR): fila `VOICES` con `usado/cap ACT  FREE libre  PK pico`;
    segunda línea `REL / FADE / STL / DEN` construida en un solo lazo con la tabla `CN`;
    los bloques por pista (T1..T6) se calculan en un solo barrido de `vpool`/`vown`;
  - `graph_signature()` para `GR_DIAG` usa `voice_live`, `voice_peak`, `voice_kills` y
    `voice_denied` (ya no recorre pistas×voces por cada frame);
  - se conserva la estética Quantum: mismos glifos `AF_S`, misma placa, color de acento cuando
    `FREE == 0`, y la segunda línea solo muestra contadores distintos de cero.
- `firmware/src/fx.c`: `fx_ratio_q15()` calcula `rem = n - q * d` en vez de un segundo `%`
  (aritmética exacta; **0 B** de cambio de XIP, no se cuenta en los bytes recuperados).
- `tests/ui_test.c`: nueva prueba en `qg_monitor_follows()`: la banda de `VOICES` cambia al
  cambiar las voces activas y vuelve a pintarse cuando solo cambia el pico reciente; restaura
  el estado de la pool y los contadores.

### 2.4 Optimizaciones probadas y revertidas / descartadas

| intento | medida [ELF AC791N] | decisión y motivo |
|---|---:|---|
| `voice_alloc()` sin `% np` (normalización + resta condicional) | `trk_note_on` 1 598 → 1 608 (+10 B) | **revertido**: costaba XIP y el objetivo era liberar bytes |
| `seq_src()` con resta/residuo sin segundo `%` | `seq_src` 44 → 52 (+8 B), `graph + sequencer` +8 | **revertido**: el compilador ya optimizaba el original |
| `slot_arena_at()` directo pero dejando que LTO lo inline | `engines` +28, `voice + mod` −16 (neto +12) | **corregido** con `noinline`: 26 → 14 B y `engines` vuelve a 30 602 |
| `rowb_str()` / `rowb_int()` `noinline` | 44 / 92 B en baseline y final | **sin cambio**: el compilador ya los emitía fuera de línea; se conserva la declaración explícita |
| `fx_ratio_q15()` con `rem = n - q*d` | 0 B de XIP | se conserva por aritmética exacta; no se contabiliza como ahorro |
| barrido único de `vpool` en `voice_stats()` y bloques T1..T6 | bytes netos 0 frente a la tanda anterior; imagen 580 288 → 580 288 B en ese paso | se conserva por menos trabajo por frame (17 slots en vez de 60 y 5×12), medido en la tanda final junto al lazo de contadores |
| `% NENGINES` (16, potencia de 2), `-flto`, `-O2`, `--icf=all`, `merge-functions`, quitar `--sort-section=alignment` | ya medidos/descartados en fases anteriores (`docs/PHASE02_XIP_OPTIMIZATION.md`, `docs/XIP_EXPERIMENTOS_2026-12-14.md`) | no se repiten sin hipótesis nueva |

## 3. Margen por ventana

Base: `resources.json` del run `53132414252`; final: `resources.json` del run `53140710651`.
Piso de cada ventana según `tools/memmap.py` y `tools/budget.py`; no se movió ninguno.

| ventana | usado / total final | libre final | piso | margen sobre piso | delta de libre vs baseline |
|---|---:|---:|---:|---:|---:|
| **XIP (app)** | 580 264 / 584 306 | **4 042** | 2 304 | **+1 738** | **+132** (1 606 → 1 738) |
| XIP frente al objetivo recomendado 3 072 | — | 4 042 | 3 072 | +970 | +132 |
| XIP frente al ideal 4 096 | — | 4 042 | 4 096 | −54 (bajo ideal) | 186 → 54 bajo ideal |
| RAM `.data+.bss` | 86 752 / 98 304 | 11 552 | 4 096 | +7 456 | 0 |
| POOL (incluye stacks core 1) | 315 200 / 327 680 | 12 480 | 8 192 | +4 288 | 0 |
| LOWBUF | 26 332 / 32 768 | 6 436 | 1 024 | +5 412 | 0 |
| NOINIT | 11 840 / 15 696 | 3 856 | 0 | +3 856 | 0 |
| RAMTEXT | 3 904 / 4 976 | 1 072 | sin piso | — | 0 |
| RAMTEXT + reach (`budget.json`) | 3 904 / 10 416 | 6 512 | reach 8 192 | reach 8 456 → **+264** | +136 de reach |

Nota de `margin_gate.py`: el run de CI `53140710651` pasó con los `--allow-growth` declarados
por el workflow (`target.yml`); no se añadió ninguno nuevo ni se cambió `tests/margin_baseline.json`.
La ejecución local sin esos flags muestra los diferimientos heredados de fases previas, no de este
cambio. `resource_map.py --check` local sobre el ELF final: **ok**; `stack_scan.py --gate`: **verde**;
`tests/xip_snapshot.json` guardado desde el ELF final con `--accept-below-ideal` (4 042 libres,
54 B bajo el ideal de 4 096; sobre el piso y sobre el objetivo recomendado).

## 4. Seis pistas: preparación y medición final

No se habilita la sexta pista en producción: `NPART` por defecto sigue en **5** y
`tests/six_parts_quarantine_test.py` sigue verde.

Medición [CI] con `workflow_dispatch` de `target.yml` y `npart=6` sobre `76fe4fb3`
(run **`53140063373`**, job AC791N `164555604547`, log con `FELUCCA_NPART: 6`):

```
ld: build/felucca.elf section `.data' will not fit in region `XIP'
ld: region `XIP' overflowed by 686 bytes
```

| medida de seis pistas | antes (base v3.7.3, run 53133039450) | ahora (Fase 1/4, run 53140063373) |
|---|---:|---:|
| sobrepaso de enlace `XIP` | 886 B | **686 B** |
| delta proyectado de la sexta | 4 796 B | **4 728 B** (584 306 + 686 − 580 264) |
| falta para enlazar con el piso 2 304 | 3 190 B | **2 990 B** |
| estado | cuarentena | **cuarentena** |

El coste estático de una parte medido en HOST sigue en **4 462 B** (53 arrays; ver
`docs/SIX_PARTS_READINESS.md` §3.1), más 1 536 B de scratch de proyecto en LOWBUF cuando
`NPART > 5`. El desglose por pista está en §1; no se redujo `NVOICE`, `ENG_ARENA_BYTES` (1 200 B,
FM6 4×300) ni `SLOT_ARENA_BYTES` (92 B). La sexta sigue necesitando ~3 KiB de XIP reales y las
validaciones funcionales/físicas listadas en `docs/SIX_PARTS_READINESS.md`.

## 5. UI: GLO > MONITOR

La fila de voces pasó de mostrar un único recuento tras barrer toda la pool a:

- fila principal: `<usado>/<cap> ACT  FREE <libre>  PK <pico>`, con `usado = sounding + release`
  (voz sostenida + cola de release; `fading` queda en la segunda línea), `libre = cap - usado`, y
  color de acento si `libre == 0`;
- segunda línea: `REL`, `FADE`, `STL`, `DEN` solo cuando cada contador es distinto de cero,
  construida con el mismo `rowb` acotado y un solo lazo;
- el pico se conserva entre frames (`voice_peak`) y se reinicia al abrir la pantalla
  (`voice_stats_reset()`), sin recorridos por frame;
- los bloques T1..T6 leen el estado de la pool y de `vown` en un solo barrido, no en un bucle
  de pistas × voces.

Prueba [HOST]: `tests/ui_test.c` `qg_monitor_follows()` verifica que la banda de `VOICES`
cambia al pasar de 1 a 2 voces activas y que se repinta cuando solo cambia el pico de 2 a 9.
Resultado local: `ui: all passed`, **0 FAIL**, rc 0.

## 6. Tests y compuertas

| prueba / gate | clase | resultado |
|---|---|---|
| `target build` `53135498151` (tanda 1) | CI + ELF AC791N + WASM | **verde** |
| `target build` `53137295985` (tanda 2) | CI + ELF AC791N + WASM | **verde** |
| `target build` `53139069095` (tanda 3) | CI + ELF AC791N + WASM | **verde** |
| `target build` `53140710651` (final, `76fe4fb3`) | CI + ELF AC791N + WASM | **verde** (AC791N/budgets/manifest, FELUCCA_FLASH=0, WASM) |
| `target build npart=6` `53140063373` | CI + ELF AC791N | fallo esperado de enlace: `XIP overflowed by 686 bytes` |
| `tests/ui_test.c` completo, clang -O1 local | HOST | **`ui: all passed`**, rc 0, 0 FAIL |
| `tests/rowb_test.c` local | HOST | **ok**, todos los casos y canario intacto |
| `tools/resource_map.py --check` sobre ELF final | HOST sobre ELF AC791N | **ok**, todas las ventanas sobre su piso |
| `tests/xip_gate.py` / snapshot XIP | HOST sobre ELF AC791N | snapshot guardado; 4 042 libres (≥ piso 2 304) |
| `tools/stack_scan.py --gate` sobre `.dis` final | HOST sobre `.dis` AC791N | **verde**: peor cadena 5 500 B (39 %), ALNK0 756 B, TIMER5 1 228 B (16 %) |
| `margin_gate` en target CI final | CI | **verde** en `53140710651`, sin caps/pisos/umbrales nuevos |
| `host tests` completo / ASan-UBSan | CI | se ejecuta en el push de `main` de v3.7.4 (ver CHANGELOG y run de release) |
| emulador / WASM / coherencia / release package | CI | WASM verde en `53140710651`; emulador, coherencia y paquete se verifican en el flujo de release v3.7.4 |
| FM-1 física | — | **[NO MEDIDO]**: DMA/ISR reales, underruns, watchdog y pilas en ejecución no medidos |

## 7. Riesgos y pendientes

- **XIP**: 4 042 B libres es margen real sobre el piso (+1 738) y sobre el objetivo recomendado
  (+970), pero quedan **54 B bajo el ideal** de 4 096. El siguiente candidato conocido es reducir
  `param_desc_t` o reescribir rutas grandes (`ui_input_frame`, `fm1_main`, `draw_columns`); no se
  hizo aquí para no tocar formato/UI sin una medición propia.
- **Seis pistas**: sigue en cuarentena con **686 B** de sobrepaso y ~2 990 B de falta para el piso;
  no se promete soporte hasta liberar XIP real y validar CPU/soak/unidad.
- **Audio**: no se cambió ninguna ruta DSP, motor, voz, bus ni calidad de FX; los goldens de audio
  no se tocaron. `fx_ratio_q15()` es aritmética exactamente equivalente.
- **Físico**: **[NO MEDIDO]**. No se flasheó ni se tocó la FM-1; no hay evidencia de hardware en
  esta fase.
