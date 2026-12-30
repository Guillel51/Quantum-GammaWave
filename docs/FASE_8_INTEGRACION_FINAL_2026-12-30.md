# Fase 8/8 — Integración total, validación y cierre de campaña 3.6.x (2026-12-30)

Documento de cierre de la Fase 8/8 sobre la línea **3.6.x**. No agrega funciones, motores,
presets, FX, controles ni UI; no cambia DSP, formato de proyecto, budgets, pisos ni umbrales.
No se crea ninguna versión 3.7.x ni se prepara migración a 3.7.x.

Clases de evidencia: **HOST** = x86-64 en esta máquina; **CI** = GitHub Actions ubuntu-24.04;
**AC791N** = enlazador/ELF estáticos del target; **WASM/EMU** = Emscripten/Node; **UNIT/FM-1** =
unidad física. Todo lo que necesita la FM-1 queda **[NO MEDIDO]**: no hay FM-1 conectada ni
accesible desde este entorno, no se flasheó ni se tocó la unidad.

La release final de la campaña es **v3.6.23** (tag `v3.6.23`, release publicada con 5 assets).
Este informe es un commit documental posterior; no cambia firmware, paquete, sitio ni manifiesto
y, según AGENTS §10, no debe una versión nueva.

## 1. Causas de crashes identificadas y corregidas

No apareció un crash P0 nuevo y reproducible en el árbol 3.6.23. Lo corregido en las fases
previas y verificado acá:

| Caso | Evidencia de origen | Estado en 3.6.23 |
|---|---|---|
| **Issue #113** (`CAUSE PC OUT OF RANGE`, `PC 02858E04`, `PAGE 68`, `STAGE 5`, `ENG 10`, `AUD 0`) | v3.4.64; PC normalizado `0x02058E04 = draw_graph+0x200`, RETS `0x0204108E = graph_h+0x6`, SP `_sstack_top-4`; la página PROJECT leía flash dentro del frame. | **Abierto como issue**. Mitigado y cubierto: lectura de flash fuera del dibujo (v3.5.13/v3.5.19), `act_ready()` usa el bit cacheado (v3.5.78), `tests/param_format_test.c` barre todos los descriptores × 65536 valores, y `UI_ONLY=load_draw` / `load_fuzz` restauran y dibujan las 92 páginas bajo ASan/UBSan. La causa raíz no está demostrada porque no existe el proyecto original ni un registro de la unidad; no se cierra con una suposición. |
| **Excepción de CPU v3.6.17** (`graph_slicer+0x128`, captura `PART`) | El tail XIP se perdía con `SFC_CON` ocupado. | **Instrumentación corregida en v3.6.19** (`INISR`, `STKT`, `rete/retx`, `icfg` crudo, espera acotada y mismo test). La causa raíz H1/H2 sigue pendiente de una captura física con el firmware actual. |
| **Familia de overflows de audio** | Correcciones de v3.5.97 (`2d68248f`) y auditadas en fases 2–6. | **Corregida**; goldens de audio re-basados solo con el procedimiento documentado y builder atestiguado verde desde v3.6.21. |
| **Falso verde de `GOLDEN_UPDATE`** | `"0"` activaba la reescritura del golden en `host tests`; el builder atestiguado comparaba de verdad. | **Corregido** en v3.6.21/commit `1854dd2d` (`env_on()` solo acepta `"1"`); golden del runner re-basado. |
| **Baseline UI / mock del editor** | Faltaban `G_GLEN` y 8 frames `LARGE` tras Fase 6. | **Corregido** en `a8d68189`; baseline de 7 601 frames confirmado por CI. |

`TODO`/`FIXME`/`XXX`/`HACK`: sin pendientes reales en `firmware/`, `tests/`, `tools/` ni `web/`
(solo texto histórico o literales de UI/pruebas). Issues/PRs: único issue abierto **#113**;
no hay PRs abiertos.

## 2. Resultados físicos

**[NO MEDIDO] en todos los puntos.** No hay FM-1 conectada; no se ejecutó ninguna sesión física
ni se flasheó la unidad. Quedan sin dato de unidad:

- Seis pistas, doce voces, acordes densos, presets exigentes, FX simultáneos, MIDI, grabación,
  automatizaciones, secuenciador, patrones 16/24/32/48/64, cambios de preset, navegación
  intensiva, guardado/recuperación y reproducción prolongada.
- Watchdogs, resets, crashes, audio perdido, jitter, latencia, máximo tiempo de render, uso de
  memoria, stack real, contadores de voz y contadores de eventos perdidos.
- La matriz `tools/fm1_soak.py --matrix` (12 filas, 690 min) está preparada y probada contra un
  puerto inexistente, **no ejecutada**.
- `docs/VALIDATION_MATRIX.md` mantiene las filas de instalación física en **NO-GO/GO CONDITIONAL**
  para la unidad; esto no se convirtió en GO por pruebas HOST/CI.

## 3. Pruebas de carga (HOST/CI)

| Prueba | Clase | Resultado |
|---|---|---|
| `soak_test` (modelo de audio, 130 min) | HOST/CI | 10 749 575 bloques, 0 mitades perdidas, 0 muestras fuera de campo. |
| `stress_live` | HOST/CI | 4 000 bloques, 592 note-ons, 12 voces en el peor momento, sin clip ni corrupción. |
| `audio_stress` | HOST/CI | Multicanal con buses/FX, 0 NaN, 0 clics, p99 dentro de presupuesto en el runner. |
| `six_parts_ready_test`, `multitrack_out_test` (`NPART=6`) | HOST/CI | Seis pistas, pool de 12, 18 notas sin starvation, proyecto de 6 pistas 3 840 B. |
| `mc_join_test`, `voice_defer_test`, `poly_voices_test` | HOST/CI | Un core y dos cores con el mismo hash `CB6DABB6`; cola de notas diferidas sin pérdida. |
| `tests/run_tests.sh` completo (`NO_PACKAGE=1`) | CI | Verde en `0b0c0535` (run **52833287654**) y en el commit documental de cierre. Incluye ASan/UBSan, fuzz, audio, secuenciador, persistencia, UI y goldens. |

No se reemplaza ninguna prueba física por estas cifras HOST.

## 4. Audio y timing

- **Goldens**: 329 renders en `tests/golden.txt`, 0 cambiados/desaparecidos en el runner Linux;
  el builder atestiguado de v3.6.21 comparó de verdad y quedó verde.
- **Calidad de audio**: `audio_quality` con sus 8 hashes sin cambio; `DRUM` con 25 WAV por
  SHA-256; presets y voces sin cambios de DSP desde v3.6.20.
- **Timing**: `tempo_rescale()` corrige el corte y la fase al cambiar BPM en marcha (v3.6.20);
  `timing_fidelity`, `timing_out`, `note_duration` (error +0 muestras en 2 s/500 ms/100 ms/30 ms),
  `scheduler`/secuenciador y `voice_defer_test` verdes en HOST/CI.
- **Latencia, jitter de DMA, underruns y reloj MIDI reales**: **[NO MEDIDO]** en FM-1.

## 5. Seis pistas y doce voces

- **HOST (`NPART=6`)**: seis pistas y doce voces pasan pruebas de mezcla, secuenciador,
  grabación, cambio de motor, FX, proyecto y pool; sin clip ni voz colgada.
- **Firmware publicado**: `NPART=5`; `FELUCCA_NPART=6` está en cuarentena. En AC791N la sexta
  parte suma ~4 816 B y el enlazador falló por `region 'XIP' overflowed by 2050 bytes` (run
  52747006491). Con v3.6.23 hay 2 874 B libres y el piso es 2 304 B: faltan ~4 246 B para
  volver al piso con seis pistas. Faltan además `TRK_DEF` de la sexta, barrido UI de seis, ELF
  de seis para presupuesto, golden de audio de seis y validación física.
- **Bloqueo explicado**: no es un fallo oculto; está documentado en
  `docs/FASE3_8_MULTICORE_SEIS_PISTAS.md`, `docs/SIX_PARTS_READINESS.md` y
  `tests/six_parts_quarantine_test.py` (verde). No se habilitan seis pistas en 3.6.x.

## 6. Longitud global y por patrón

- `GLOB > LENGTH` con `LINK` (`G_GLEN`, `G_COUNT=76`): con LINK 0 las longitudes propias por
  pista se conservan; con LINK activo, PATTERN LEN, grid y STRETCH/REPEAT siguen la longitud
  global; al volver a 0 se recuperan las propias.
- Persistencia compatible: byte libre 65 del proyecto; proyectos viejos cargan con LINK 0.
- Patrones de 16, 24, 32, 48 y 64 pasos: cubiertos por `pattern_len_test`, `project_test`,
  `backup_test`, `ui_test` (grid, LINK, playback 64) y `web/test_web.mjs` en HOST/CI.
- Validación táctil/audio de longitudes en la unidad: **[NO MEDIDO]**.

## 7. Recursos antes/después (AC791N estático)

Antes = v3.6.22; después = v3.6.23 (ELF de `target build` en `0b0c0535`, run 52833287656).

| Recurso | v3.6.22 | v3.6.23 | Diferencia |
|---|---:|---:|---:|
| `.text` | 578 672 B | 578 536 B | **−136 B** |
| `presets_pack_init` | 172 B | 78 B | **−94 B** |
| `.bss` | 87 784 B | 87 740 B | **−44 B** |
| Imagen XIP | 581 568 B | 581 432 B | **−136 B** |
| XIP libre (piso 2 304) | 2 738 B | 2 874 B | **+136 B** |
| RAM `.data+.bss` | 88 680 B | 88 636 B | **−44 B** |
| RAM libre (presupuesto 98 304) | 9 624 B | 9 668 B | **+44 B** |
| LOWBUF | 26 844 B | 26 844 B | igual |
| RAMTEXT | 3 904 B | 3 904 B | igual |
| POOL spare | 12 192 B | 12 192 B | igual |

Corrección documental de Fase 8: `docs/FASE_7_8_OPTIMIZACIONES_2026-12-30.md` decía RAM libre
`+64 B`; la medida del ELF/manifiesto es `+44 B` (88 680 → 88 636 B; 9 624 → 9 668 B libres).
La tabla de la Fase 7 quedó corregida. `PRESET_LEGACY` (40 B) pasó de `.bss` a rodata; el blob
empaquetado de presets sigue idéntico (7 245 B).

## 8. Márgenes por región (v3.6.23, AC791N)

| Región | Usado | Ventana | Libre | Piso/reserva | Margen sobre piso | Estado |
|---|---:|---:|---:|---:|---:|---|
| XIP imagen | 581 432 | 584 306 | **2 874** | 2 304 | **+570** | ok; ideal 4 096 queda 1 222 corto |
| RAM `.data+.bss` | 88 636 | 98 304 | **9 668** | 4 096 | +5 572 | ok |
| POOL | 308 300 | 320 512 | **12 212** | 8 192 | +4 020 | ok |
| LOWBUF | 26 844 | 32 768 | **5 924** | 1 024 | +4 900 | ok |
| RAMTEXT | 3 904 | 4 976 | **1 072** | mínimo 1 024 | +48 | ok |
| NOINIT | 11 812 | 15 696 | **3 884** | — | — | ok |
| alcance RAM | 8 428 | piso 8 192 | — | — | +236 | ok |
| pilas | usuario 14 080 / excepción 7 936 | — | — | — | — | `stack_scan`: peor cadena usuario 7 640 B (54 %), supervisor anidado 1 228 B (16 %); core 1 no resoluble estáticamente |

Gates verdes en el ELF de `0b0c0535`: `resource_map --check`, `budget --gate`,
`margin_gate` (0 fallos, con las autorizaciones declaradas en `target.yml`), `xip_gate`
(0 B de crecimiento, reserva +570 B), `image_layout_test --require`, `memory_layout_test`,
`target_budget.py` (sin mover budgets; `DRUM_PATH` en el techo +10 %), `stack_scan --gate`.
Ningún cap, piso o reserva se movió en Fase 8.

## 9. UI y rendimiento

- **UI**: `tests/ui_pixels.txt` 7 601 frames verificados (`--check-set` y
  `tools/ui_baseline.py verify` verdes); 243 pantallas × 27 paletas, sin hallazgos de lint ni
  alineación en las fases previas; `ui_test` completo y `web/test_web.mjs` verdes.
- **Rendimiento HOST**: `voices_boot()` ~1.2–1.6 ms → ~0.1–0.25 ms por `PRESET_LEGACY`;
  `frame_bench` ~22.2 µs por frame quieto y ~8.7 ms de repintado forzado de PERFORMANCE (HOST).
- **WASM/EMU**: `web/emu/emu_test.mjs` verde sobre el WASM publicado (1 471 672 B, SHA-256
  `5b97b1a6…e795e0`, 1 s de canción pesada en 22.5 % del tiempo real en Node); smoke de emulador,
  editor, backup y paquete verdes.
- **FPS, latencia táctil y barrido real de seis pistas**: **[NO MEDIDO]** en FM-1.

## 10. Commits

Cadena de release v3.6.23:

- `ed81a6fd` — Fase 7/8: mapa legacy de presets generado en build; arranque sin decodificar 319 records.
- `69329c3a` — Fase 7/8: informe de oportunidades, métricas y snapshot XIP del ELF `02825e77`.
- `34778ef9` — docs: cierre CI de v3.6.22 en el informe Fase 7/8.
- `0b0c0535` — **v3.6.23**: optimización del arranque de presets (commit de firmware/pruebas; run CI propio).
- `c70329cd` — **release set v3.6.23**: paquete, manifiestos, checksums, WASM, sitio, instalador y emulador; tag `v3.6.23`.
- Commit documental de Fase 8/8: este informe, corrección de `docs/VALIDATION_MATRIX.md`,
  corrección aritmética de RAM en el informe Fase 7/8 y nota de CHANGELOG; sin cambio de
  firmware/paquete.

## 11. Checksums (v3.6.23)

| Artefacto | Bytes | SHA-256 |
|---|---:|---|
| `release/felucca-v3.6.23.fwsc` | 610 572 | `7afce24aac2ff2e9761fbe2414c00eadf34678251ec1f6cecda751bcd4b4b268` |
| `release/felucca-v3.6.23.fwsc.manifest.json` | — | `bc5efb5e833f06d764ba9a82fa268d7e421d67305deeeb7fe60f898321f9d46c` |
| `release/build-manifest-v3.6.23.json` | — | `bea953f4069ca8c0d6b91a49b1740719296543d25c04e21c5491f016e13d2950` |
| `felucca.bin` (imagen app) | 581 432 | `ab300f88f007d90c305acf19cfa4ce84c015dab3c5d4dee8fcb83ecf364600be` |
| `loader/ota.bin` | 7 416 | `fcf49562cd7510cf7e853f05a95300b0c20f988c5b364d0f617bf6d8fa3ec7d8` |
| `release/emu/felucca.wasm` | 1 471 672 | `5b97b1a6f714215e06396b67a21ed9542d4f0dfce6d9b256c651519287e795e0` |
| `release/emu/qg1-emulator-v3.6.23.zip` | 580 105 | `b390f3809581ac128252ef4dcb29e72d7be5e1ce7a999f27f63729ba8aa01bc9` |
| `release/SHA256SUMS` | — | `6a08aa84fcae66ad240dc4bccbf1d8e0802aa3d8e37e3f755f68e6614da3aec5` |
| `SHA256SUMS` (raíz) | — | `5a22a113effe49dfba511d08d6c0a843b8c8c5f77419e05202ed36778c22abb8` |

`release/` y `site/firmware/` sirven el mismo `.fwsc` (`sha256sum` idéntico), y
`make_release --check` + `coherence_check.py` verifican manifiesto, `versions.json`, emulador,
instalador y ambos `SHA256SUMS`.

## 12. Release 3.6.x

- **Tag**: `v3.6.23` → `bdaf8f875162caf7fcab03a04f7b7dc108eca4ea` (sobre `c70329cd`).
- **GitHub Release**: publicada 2026-12-30T20:55:38Z con 5 assets:
  `felucca-v3.6.23.fwsc`, su manifiesto, `build-manifest-v3.6.23.json`,
  `qg1-emulator-v3.6.23.zip` y `SHA256SUMS`.
- **Sitio/portal/instalador/emulador/Firmware Hub**: `tools/coherence_check.py`,
  `tools/site_check.py`, `web/test_site.py`, `tools/check_fmhub.py` verdes; sitio y portal
  sirven v3.6.23; instalador con la versión publicada; WASM v3.6.23 en `site/emulator`;
  `fmhub.json` cumple las reglas del Hub.
- **CI de release**: `release package` 52833287593, `target build` 52833287656, `host tests`
  52833287654, `emulator` 52833287605, `coherence` en `0b0c0535`; `tag and publish`
  52838105649, `pages` 52838100162, `coherence` 52838102965 en `c70329cd`, todos verdes.
- **Release atestiguado** (`release` run 52838237682 sobre `c70329cd`): gate verde; el job
  `build/build` del builder compartido estaba en ejecución al redactar este informe. El
  resultado se registra en la entrega final; no se mueve el tag ni se cambia la release por eso.
- **Versionado**: prohibido y no hecho: no existe v3.7.0 ni v3.7.x de esta campaña, no se cambió
  canal ni se preparó migración. Los tags históricos antiguos `v4.0.0`/`v4.1.0` no se tocaron.

## 13. Pendientes que realmente no pudieron resolverse

1. **Validación física FM-1**: **[NO MEDIDO]** (sin unidad accesible); toda la matriz de soak
   y las pruebas de estrés físico quedan para el propietario con la unidad conectada.
2. **Issue #113**: abierto; falta el proyecto original o un registro de la unidad para demostrar
   la causa raíz. No hay crash P0 reproducible en el árbol actual.
3. **Excepción de CPU v3.6.17**: H1/H2 sin demostrar; falta captura física con v3.6.19+.
4. **Seis pistas en firmware**: en cuarentena por XIP (faltan ~4 246 B para el piso con la sexta;
   además faltan artefactos/golden/validación de seis). El bloqueo está explicado; no se
   habilita a ciegas.
5. **Límites musicales heredados**: más de 4 notas por step grabbed/chord, SysEx/MIDI OUT
   completo, USB físico/MIDI real y grabación física.
6. **Toolchain local**: sin pi32v2 ni emsdk en esta máquina; target AC791N, WASM y paquete se
   validan por CI/artefactos. `tests/regress.c` no compila en Windows (fork/sys/resource);
   los goldens corren en CI Linux.
7. **Release atestiguado v3.6.23**: resultado del run 52838237682 al cierre (ver entrega).
8. **XIP**: piso preventivo respetado (+570 B), pero la banda ideal de 4 096 B sigue 1 222 B
   corta; cualquier optimización futura debe medir y no mover pisos.
