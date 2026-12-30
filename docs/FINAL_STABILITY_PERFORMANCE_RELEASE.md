# Cierre 10/10 — estabilidad, rendimiento y release

Fecha: 2026-12-30. Línea: **3.6.x**. Versión de este cierre: **v3.6.21**.
No se creó ninguna versión 3.7.x.

Clases de evidencia usadas, sin mezclarlas:

- **HOST**: pruebas nativas x86-64 con las fuentes reales (`tests/run_tests.sh`, `tests/hostsim.c`).
- **AC791N**: ELF, mapa y enlazador pi32v2 del `target build` en CI; las ventanas y topes son bytes, no una ejecución.
- **CI**: workflows de GitHub Actions; el run se nombra en cada resultado.
- **WASM/EMU**: emulador y paquete construidos en CI.
- **FM-1 físico**: **no hay unidad en esta sesión**. No se flasheó, instaló, borró ni tocó ninguna FM-1. Nada de
  este informe es una validación física, un soak real, una medida de CPU de la unidad ni una prueba de que no
  haya cuelgues.

## 1. Estado de los objetivos de las fases 1–9

Resumen: el firmware de **cinco partes** (v3.6.21) es el candidato estable; la suite de host, los sanitizers,
el fuzzing, el enlace AC791N y el emulador están en verde en CI. **Seis partes no se habilitan**. La validación
física sigue bloqueada y no se declara el fin de los cuelgues. La única deuda de release conocida —el builder
atestiguado rojo por un falso verde de goldens— se corrigió en `main` y se comprueba con el tag nuevo v3.6.21.

| Punto de fases 1–9 | Estado | Evidencia / límite |
|---|---|---|
| Recuperación del repositorio, deuda de release y baseline | Resuelto y probado en HOST/CI | `docs/PHASE1_REPOSITORY_RECOVERY.md`; releases 3.6.x publicadas y sitio coherente. |
| Medidor de presupuesto y liberación de recursos (XIP, RAM, NOINIT, POOL, LOWBUF) | Resuelto y medido en AC791N; HOST en layout | `PHASE2_RESOURCE_RELEASE.md`, `PHASE11_MEMORY_NOInit_REBALANCE.md`; ventanas verdes en el ELF. |
| Watcher de core 1 perdido y su recuperación (`fm1_mc_revive`) | Resuelto y probado en HOST; enlazado en AC791N | `mc_revive_test.c`; el cuelgue de ~90 min **no** está validado en unidad. |
| Watchdog v3.6.3 / testigos de máscara y estado | Parcial | Testigos `/IRQ`, profundidad y marcas de core 1 en HOST; causa exacta no demostrada; pendiente de hardware. |
| Excepción de CPU v3.6.17: captura PART, `INISR`, `rete/retx`, SFC crudo | Resuelto y probado en HOST; medido en AC791N | `CPU_EXCEPTION_V3.6.17_FIX_AND_VALIDATION.md`; la causa raíz H1/H2 sigue **sin demostrar**. |
| Protocolo multicore, IRQ, ventana de flash, DMA y supervisor de audio | Invariantes en HOST; sin defecto de concurrencia demostrado | `mc_box`, `mc_join`, `mc_wait_bound`, `irq_pairs`, `irq_restore`, `flash_cuts`, `audio_supervisor`; ejecución real bloqueada. |
| Proyectos: EQ de master y M-WIDTH, migración, slots A/B/C/D | Resuelto y probado en HOST; AC791N en presupuesto | v3.6.18, bloque opcional `EM` de 7 B; `project_test`, persistencia y backup verdes; unidad pendiente. |
| Cambio de tempo interno en marcha | Resuelto y probado en HOST; AC791N en presupuesto | v3.6.20, `tempo_rescale()`; `tempo_live_test` rojo antes y verde después; unidad pendiente. |
| Calidad musical: timing, note-off, grabación, MIDI, presets | Parcial | `MUSICAL_QUALITY_TIMING_AUDIT.md`; HOST verde; matriz H1–H11 de unidad pendiente. |
| Acordes grabados de más de 4 notas, SysEx/MIDI OUT completo, USB | Pendiente de otras fases | Exige cambiar `step_t`, formato de proyecto y RAM; no se reabrió en este cierre. |
| DSP/DRUM/mezcla/FX: integridad y optimizaciones | Resuelto en HOST; optimizaciones dudosas descartadas con medición | 25 WAV DRUM idénticos, `audio_quality` y goldens verdes; `DRUM_PATH` y `MORPH` no se tocaron sin medida. |
| UI: renders, píxeles, alineación, flicker y caché | Resuelto y probado en HOST/CI; FPS de unidad pendiente | `ui_render`, `ui_pixels`, `ui_baseline` verdes; barrido de 6 pistas y FPS real bloqueados. |
| Dos mejoras de UI pedidas (tarjeta y note-off) | Bloqueado por tope XIP | `ui (the rest)` y `graph` sin bytes libres; no entran sin recorte medido. |
| Global Color | Descartado con evidencia (no habilitado) | 27 030 B en `fx + slicer` contra 26 880 y páginas contra su tope; rama HOST no integrada. |
| Seis pistas | Parcial en HOST; **bloqueado en AC791N**; no habilitado | `SIX_PARTS_READINESS.md`: desborda XIP en 2 050 B; faltan 4 354 B para el piso de 2 304 B. |
| Release atestiguado (`host tests` del builder compartido) | Corregido en HOST/CI; verificación en tag nuevo | `1854dd2d`, `c2aa93f2`, `RELEASE_ATESTIGUADO_HOST_SUITE_2026-12-30.md`; v3.6.20 conserva su run cancelado; v3.6.21 lo cierra. |
| Matriz de validación física y soak (12 filas, 690 min) | Pendiente de hardware | `tools/fm1_soak.py --matrix`; preparado y probado en contabilidad, **no ejecutado**. |

## 2. Causas de crash: qué está demostrado y qué no

| Captura / síntoma | Lo demostrado | Estado |
|---|---|---|
| Cuelgue sin pantalla a los ~90 min (v3.6.9) | Perder core 1 lo dejaba perdido toda la sesión: `fm1_mc_wait` pone `fm1_mc_on=0` y nadie llamaba a `fm1_mc_start`. Corregido con `fm1_mc_revive()` desde el lazo principal, nunca desde el ISR. | Corregido en código y HOST (`mc_revive_test`); **causa física no confirmada** en unidad. |
| Watchdog v3.6.3 (`VEC FFFFFFFF`, TIMER5 congelado a 1,5 ms) | Bucle, tick y audio se detuvieron juntos; no tomó vector. No distingue máscara puesta de chip detenido. Se añadieron testigos `/IRQ`, profundidad y marcas de core 1. | Causa raíz **no demostrada**; pendiente de hardware. |
| Excepción de CPU v3.6.17 (`graph_slicer+0x128`, dentro de ISR) | El registro quedó `PART` porque el tail XIP no corrió con SFC ocupado; se corrigió la captura (espera acotada, `INISR`, `rete/retx`, SFC crudo) en v3.6.19. | Captura resuelta y probada en HOST/AC791N; causa H1/H2 **abierta**; unidad pendiente. |
| Arranque frío que nombraba un cuelgue | `cr_stop_class()` leía `0xFFFFFFFF` de `.noinit` virgen como AUDIO DEAD; ahora exige el registro válido. | Corregido y probado en HOST (`crash_boot_states_test`). |
| Desplazamiento de negativo en FM6 (UB) | `fm6_note_init()` desplazaba un nivel negativo; hallado por ASan/UBSan y corregido. | Corregido y probado en HOST/ASan+UBSan. |
| TIMER4 (32 bits, vuelta de 178,96 s), esperas sin techo, watchdog dentro de esperas, comparaciones con signo | Auditado con pruebas permanentes (`TIME WRAP`, `WAIT AUDIT`, `WDT FEED BOUND`, `FLASH WAITS`). | **Descartado** como causa en este árbol; no explica la captura de flash ni la excepción. |
| Ventana de flash con XIP apagado | Todas las rutas RAM→XIP, pares IRQ y rechazo de core 1 ocupado están probados; esperas acotadas. | Invariantes HOST/AC791N; no prueba de que nunca ocurra en silicio. |

**No se declara «crash-free» ni «estabilidad absoluta».** Una sesión corta tampoco lo probaría.

## 3. Cambios y commits de este cierre

Cambios de firmware de la campaña reciente (cinco partes, sin DSP/audio/UI nuevos): v3.6.14 recuperación de
core 1; v3.6.15–v3.6.17 reparto de slots de proyecto y rebalanceo NOINIT/RAM; v3.6.18 bloque `EM` de proyecto
(EQ master/M-WIDTH); v3.6.19 captura PART; v3.6.20 `tempo_rescale()` y recorte de presupuesto.

Commits de Fase 9/10 y corrección del release atestiguado:

- `c0a589b0`: causa documentada del release atestiguado rojo.
- `1854dd2d`: `env_on()` en `tests/regress.c`; `GOLDEN_UPDATE` solo con `1` exacto.
- `c2aa93f2`: `tests/golden.txt` re-basado con el artefacto del runner Linux (`preset/WTABLE/24_HOLD_GLASS`).
- `337737c0`: cierre documental de la investigación y márgenes.
- `92000cd9`: Fase 9/10, `SIX_PARTS_READINESS.md`, pruebas F/G de seis pistas y flags `-DNPART=6`.
- `69c6a0fa`: registro del `host tests` verde de Fase 9/10.
- `a1cdfc99`: v3.6.21, release del cierre con el árbol de pruebas corregido; mismo firmware funcional.
- `82b4bcb3`: release package/site v3.6.21 construido por CI (`a1cdfc99`); tag y publicación en CI.

No se movió ningún tope, piso, presupuesto, golden de audio ni baseline para tapar un fallo. La única
actualización de golden fue la del render `24_HOLD_GLASS` desde el runner Linux, necesaria porque el host
Windows dibuja distinto; el gate quedó verde con 329 renders.

## 4. Estabilidad ejecutada

Evidencia principal: `host tests` de `92000cd9`, run **52751018465** (success; ASan+UBSan incluidos) y
`host tests` de v3.6.21 (`a1cdfc99`), run **52761213850** (success; ASan+UBSan incluidos). El detalle por área:

| Área | Pruebas representativas | Resultado |
|---|---|---|
| Suite completa | `NO_PACKAGE=1 tests/run_tests.sh` en CI | Verde; `regress: 329 golden renders (0 changed, 0 gone), 0 health failures, 0 voice / routing checks failed, 0 CPU budget failures, 0 crashes`. |
| ASan/UBSan | 9 bloques nombrados (`editor`, `project`, `pattern_len`, `backup`, `robust`, `fm6bank`, `crash_trace`, `drum_bars`, `restore_bounds`) y pruebas con ASan/UBSan dentro de la suite | 0 fallos. |
| Fuzzing | `fuzz_ed` (20 000 paquetes SysEx/USB-MIDI, seed 7), `fuzz_proj` (5 000, seed 13) y proyectos (20 000, seed 7, el que halló el `vn=0`) | 3 campañas verdes. |
| Concurrencia / multicore | `MULTICORE WAIT`, `MULTICORE BUSY`, `MC REVIVE`, `IRQ RESTORE`, `IRQ CROSS TU`, `IRQ PRIORITY AND NESTING`, `mc_box`, `mc_join`, `mc_selfest` | Verdes en HOST; ejecución en dos cores reales pendiente de unidad. |
| Crash stability | `CRASH STABILITY`, `CRASH RECORD`, `CRASH BOOT STATES`, `CRASH TRACE`, `crash_part_ctx` | Verdes en HOST; capturas reales nuevas pendientes. |
| Watchdog | `WDT FEED BOUND`, `BLOCKING WAITS`, `WATCHDOG MARKS`, `HANG FAMILY`, `WAIT AUDIT`, `TIME WRAP` | Verdes en HOST; watchdog de la unidad no reproducido ni cerrado. |
| Storage / power-cut | `storage_cut_test` (los 40 objetos), `SAVED STATE`, corte y migración de persistencia, `fm6bank` con corte tras cualquier byte programado | Verdes en HOST (cortes simulados). |
| Ciclos de energía | `CRASH BOOT STATES`, persistencia y arranque en frío simulados | Simulado en HOST; ciclos reales on/off **pendientes de hardware**. |
| DMA / audio | `audio` (protección de sobrecarga, fades acotados y diagnóstico DMA), `audio_supervisor`, `AUDIO QUALITY`, `SOAK` (480 s simulados, 661 660 bloques), `POPS`, `DRUM` (25 WAV SHA-256) | Verdes en HOST; latencia, jitter, bloques tardíos y underruns de unidad **[NO MEDIDO]**. |
| UI | `UI pixels`, `UI baseline` (7 601 frames), `UI renders` (243 pantallas × 27 paletas, 0 hallazgos de lint, 4 989 195 medidas de alineación sin fallos), `Navigation`, `HOME round trip`, `Flicker` | Verdes en HOST/CI; FPS y tiempo de panel de la unidad **[NO MEDIDO]**. |
| MIDI | `TRS MIDI parser`, `MIDI overflow`, `midi_uart_test`, `midi_control_test`, `USB`, `timing_fidelity`, `timing_out` | Verdes en HOST; latencia/jitter y USB físico pendientes. |
| Presets | `PRESETS` (todos cargados y renderizados; sin silencio, NaN, DC ni duplicados), `PRESET SWAP` (600 cambios con notas), `PRESET CHANGE` | Verdes en HOST. |
| Grabación | `RATCH`, `SEQ DUR`, `SEQ HOLD`, `SEQ OVERDUB`, `note_duration`, `note_duration_load`, `tempo_live` | Verdes en HOST; grabación física pendiente. |
| Save/load | `project`, `editor`, `backup`, `persistence`, `motion`, `seq_hold`, `project6_test -DNPART=6` | Verdes en HOST. |
| Seis pistas (solo HOST) | `six_parts_ready_test` A–G, `mc_six6_test` (`MC_PM 0x3F`), `mix_sum_test -DNPART=6`, `project6_test -DNPART=6`, `six_parts_size_test` (4 462 B, 53 arreglos), `six_parts_quarantine_test.py` | Verdes en HOST; build AC791N de seis **falla por XIP**. |

No se ejecutó la suite completa en este Windows: la clase que da la suite completa es CI. Lo local de este
cierre fueron las comprobaciones de coherencia, sitio, Hub y `release_due --strict` (ver §8).

## 5. Rendimiento contra el baseline de Fase 1

Baseline: `tests/margin_baseline.json`, commit `9c6f08ed` (apertura del plan; mapa del ELF). Valores actuales:
ELF AC791N de v3.6.20/v3.6.21, sin cambio de firmware funcional; el mapa de v3.6.21 conserva las mismas
ventanas.

| Recurso | Baseline `9c6f08ed` | Actual v3.6.21 | Cambio | Margen / piso |
|---|---:|---:|---:|---|
| XIP imagen (app 584 306 B) | 581 072 usados, 3 234 libres | **581 540 usados, 2 766 libres** | +468 usados | Piso 2 304: quedan 462 sobre el piso. Banda ideal de 4 096 ya estaba gastada antes; aceptada por escrito. |
| RAM `.data+.bss` (98 304 B) | 94 092 usados, 4 212 libres | **88 648 usados, 9 656 libres** | +5 444 libres | Piso 4 096; margen 5 560 sobre el piso. |
| `.data` / `.bss` | 876 / 93 216 | 876 / 87 752 | −5 464 `.bss` | Sin cambio de ventana. |
| POOL (`.pool`, 320 512 B) | 311 200 usados, 9 312 libres | **308 300 usados, 12 212 libres** | −2 900 usados | Piso 8 192; ventana de recursos 315 488 / 327 680, 12 192 libres. |
| LOWBUF (32 768 B) | 29 144 usados, 3 624 libres | **26 840 usados, 5 928 libres** | +2 304 libres | Piso 1 024. |
| NOINIT (15 696 B) | 15 696 usados, **0 libres** | **11 812 usados, 3 884 libres** | +3 884 libres | La región que abrió el plan ya no está llena. |
| RAMTEXT | 3 964 / 4 988 | **3 904 / 5 008**, 1 104 libres | −60 usados | Alcance RAM→XIP 8 216 B; ventana combinada 10 416 B. |
| Pila de usuario | Ventana 14 080 B | Peor cadena **7 644 B (54 %)** | Sin cambio de ventana | Pila de excepción 7 936 B, core 1 7 188 B; `stack_scan` verde. |

Lectura honesta: el margen **no** creció en XIP; esta campaña gastó 468 B más que el baseline y dejó 2 766 B
libres. Lo que sostiene la campaña es NOINIT (+3 884), RAM (+5 444), `.bss` (−5 464) y LOWBUF (+2 304). No se
aceptan regresiones escondidas por promedios: cada ventana y cada módulo tiene tope propio en el gate.

Módulos XIP (AC791N, todos bajo su cap): `ui (the rest)` 133 142/133 376 (+234); `graph (the pages)`
120 064/120 064 (+0); `graph + sequencer` 71 638/71 680 (+42); `core + unattributed` 47 342/47 360 (+18);
`engines` 30 606/30 720 (+114); `fx + slicer` 26 796/26 880 (+84); `storage + ota` 19 952/19 968 (+16);
`voice + mod` 17 574/17 664 (+90); `usb + midi` 4 222/4 352 (+130); `libc` 330/512 (+182).

CPU, peor bloque, underruns, DRUM, TIMER5 y audio:

- **CPU HOST (x86-64, 69 presets)**: mínimo 286, media 1 056, máximo 1 574 instrucciones por muestra.
  `regress` dio **0 fallos de presupuesto de CPU** y `target_budget.py` acepta la tabla con su margen del 10 %.
  Es una cifra del host, no del AC791N.
- **CPU AC791N estática**: `BLOCK_PATH` 8 305 y `DRUM_PATH` 1 001 (topes de la tabla, sin subirlos); TIMER5:
  `t5_ms_account` 6, `t5_audio_sup` 0, `t5_key_scan` 226; `mix_block` 116. El modelo de escenarios de la
  Fase 9 separa fijo por tick 4,42 M/s, fijo por bloque 40,42 M/s y peor render por voz 0,66 M/s; es un modelo
  estático, **no un tiempo**.
- **Peor bloque, P99, bloques tardíos, underruns reales, latencia de controles y FPS [NO MEDIDO]**: hace falta
  la FM-1. El firmware ya expone `max_us`, `late`, `shed_count`, `cpu_q8`, `audio_lost` y `cpu2_*` para el soak.
- **DRUM**: 25 WAV de host idénticos por SHA-256; no se cambió el golpe. `MORPH` sin divisiones y el lazo de
  salida de FM6 se revirtieron porque el modelo estático o el coste empeoraban; quedan descartados con número.
- **Audio**: renders dorados 329/329 sin cambio, `audio_quality` con sus hashes intactos, `POPS` (19 movimientos)
  y `SOAK` de 480 s simulados verdes. No hay medida de audio real del AC791N en este cierre.
- **UI**: `ui_render` verde con 0 hallazgos de lint, 0 tintas sobre su color, 0 píxeles GREY/MONO fuera de
  gris y 4 989 195 medidas de alineación sin desalineación; la línea base de 7 601 frames se verifica. Las
  mejoras de rendimiento de UI siguen bloqueadas por el tope de `graph`; no se declara FPS de unidad.

## 6. Calidad de audio, UI y seis pistas

- **Calidad de audio**: los cambios de firmware recientes no tocan motores, DSP, FX ni mezcla; el único cambio
  de comportamiento es `tempo_rescale()`, que corrige el corte de nota y la fase del paso al mover BPM en
  marcha (probado en HOST con `tempo_live_test`). El gate de audio (goldens de 329 renders, calidad de audio,
  DRUM WAV, presets y voces) está verde en CI. La calidad subjetiva, latencia, jitter de DMA y glitches en la
  FM-1 quedan **[NO MEDIDO]**.
- **UI**: el árbol dibuja 243 pantallas × 27 paletas, sin errores de lint ni desalineaciones, y la línea base
  de píxeles es la del runner Linux. En la unidad no se midió FPS, latencia táctil ni el barrido de píxeles de
  seis pistas. `ui (the rest)` y `graph (the pages)` están llenos; las dos mejoras pendientes no entran sin
  liberar bytes medidos.
- **Seis pistas**: la arquitectura está preparada y en cuarentena (`NPART` = 5 por defecto; `FELUCCA_NPART=6`
  solo por dispatch). En HOST pasan FX (`MC_PM 0x3F`), mezcla, secuenciador, proyecto de 6 pistas (registro de
  3 840 B) y pruebas de motor; el coste es 4 462 B en 53 arreglos. En AC791N la sexta parte aumenta la imagen
  en 4 816 B y el enlazador falla con `.ram_text will not fit in region 'XIP'` y `region 'XIP' overflowed by
  2050 bytes` (run 52747006491). Con 2 766 B libres hoy, faltan **4 354 B** para volver al piso preventivo de
  2 304 B. No se habilitan seis partes: faltan margen, `TRK_DEF` de la sexta, barrido de UI de seis, ELF de
  seis para presupuesto, golden de audio de seis y validación física.

## 7. Validación física prolongada (bloqueada)

No hay FM-1 disponible y no se escribe la unidad sin autorización expresa y backup verificable. La matriz
preparada en `tools/fm1_soak.py --matrix` tiene 12 filas y 690 min planificados: idle 30 min; actividad
normal, cinco pistas, DRUM, FX, MIDI, grabación, cambios de preset, autosave y UI activa de 45–60 min; sesión
larga de 180 min para superar el intervalo de 90 min del cuelgue. Cada fila registra versión, SHA-256 del
`.fwsc`, duración, contadores (`0x14`), clases de error, huecos y si el incidente se puede fechar. Está
probada la contabilidad contra un puerto inexistente (`soak_matrix_test.py`), **no la unidad**.

La matriz musical H1–H11 de `MUSICAL_QUALITY_TIMING_AUDIT.md` (teclas mantenidas, acordes, varias pistas, DRUM,
grabación, reproducción, cambios de tempo, MIDI, FX, presets y 10 ciclos de energía) también queda pendiente.
No se ejecutó ninguna fila: no se puede declarar ausencia de cuelgues, ni latencia, ni duración de batería, ni
compatibilidad de instalación en unidad.

## 8. Gates y estado de CI

`release_due.py --strict`: `v3.6.21 is v3.6.21 and there is nothing after it: up to date` (rc 0).
Comprobaciones locales sobre el árbol de v3.6.21: `coherence_check.py` verde (paquete y manifiesto
coinciden, sitio/emulador/instalador en 3.6.21, SHA256SUMS verifica, 2 757 archivos sin marcadores de merge),
`site_check.py` verde, `check_fmhub.py` verde y `release_due.py --strict` verde.

| Gate | Clase | Resultado / evidencia |
|---|---|---|
| Host tests (ASan+UBSan, fuzz, suite completa) | CI | v3.6.21 (`a1cdfc99`): run **52761213850** success. `92000cd9`: run **52751018465** success. |
| Target build / resource map / budget / stack / margin | CI + AC791N | v3.6.21 run **52761213853** success; ventanas y topes verdes del §5 (image 581 540 B, XIP libre 2 766 B). |
| Emulador / WASM / paquete / instalador | CI + WASM/EMU | v3.6.21 run **52761214084** success; WASM 1 470 977 B. |
| Release package / sincronización | CI | v3.6.21 run **52761213844** success; commit de release `82b4bcb3`. |
| Coherencia / portal / sitio | CI + HOST | v3.6.21 run **52761213912** success; release commit `82b4bcb3` run **52767391937** success; `site_check`/`coherence_check` locales verdes. |
| Tag / publicación / pages | CI | Tag `v3.6.21` → `82b4bcb3`; run **52767395382** (tag and publish) success; pages run **52767388712** success; Release publicada 2026-12-30T14:13:39Z. |
| Release atestiguado (builder compartido) | CI | Run **52767525587** success: `gate` success, `build / build` success (host suite, installer, web, backup, package bounds y provenance verdes), `verify` success. Atestación emitida para `felucca-3.6.21.fwsc@sha256:cd141b23…6741e60`; la API devuelve 2 atestaciones para ese digest. |
| Firmware Hub | HOST/CI | `fmhub.json` cumple las reglas (`check_fmhub.py` verde); el builder compartido emitió la procedencia del paquete v3.6.21. |

No se publica nada con un gate cancelado o en curso: si un gate de v3.6.21 no queda verde, la release se
considera bloqueada y se documenta como tal.

## 9. Release y hashes

### v3.6.20 (base real anterior)

- Tag `v3.6.20` → `75b793a35a3653980dd7273b8c642c779fe41b40`; commit de firmware/paquete
  `76f58a044905064de869c4aefb70f038f9f024e3`.
- `felucca-v3.6.20.fwsc`: 610 572 B, SHA-256 `9088284e0aa84cb4f0456faf8ea7622dcb67deb6961f7e7aaa85c1e2f9c8d007`.
- `felucca.bin`: 581 540 B, SHA-256 `5f8b6bf83eaa7aec2aaea791d0770251ccb75c24205a27c2115904ef9af0f3a9`.
- Emulador WASM: 1 470 977 B, SHA-256 `b12397a5b4ff4c33a2d9414a99290b111b1bb1bf26cbd6963447f600dfc261ef`.
- Publicada 2026-12-30T10:40:06Z con 5 assets; sitio, portal, instalador y `versions.json` coherentes.
- **Pendiente histórico**: su run `release` atestiguado (`52732819606`) fue cancelado porque el tag es
  anterior a la corrección de `GOLDEN_UPDATE`; el tag no se mueve.

### v3.6.21 (este cierre)

- Commit de firmware/pruebas: `a1cdfc991df626fbe058e370ed62852e4177dc31`; commit de release: `82b4bcb3de3d137b93e2fd19782ec8a070172707` (tag `v3.6.21`).
- `felucca-v3.6.21.fwsc`: 610 572 B, SHA-256 `cd141b23b9634bf243c1b1c7d86f0c502590ca21da189283a33504abc6741e60`; copia del asset y `release/SHA256SUMS` coinciden.
- `felucca.bin`: 581 540 B, SHA-256 `274defc61fe4d55faa423929423f77d4dd4c94dc3ad34d0b211bccddf763bf02`.
- Emulador WASM: 1 470 977 B, SHA-256 `efa5975f5704172ced51d1bee09382d48c364484a721e791b955db38c3d9fc99`.
- Build manifest / checksums / `versions.json` / sitio / portal / instalador: sincronizados en `82b4bcb3`; `site/firmware/versions.json` y el manifiesto nombran 3.6.21 con el mismo SHA-256; release con 5 assets.
- Release atestiguado: run **52767525587** (gate, build/build y verify) **success**; el paso de atestación creó
  la procedencia para `felucca-3.6.21.fwsc@sha256:cd141b23b9634bf243c1b1c7d86f0c502590ca21da189283a33504abc6741e60`
  y quedó en el registro de transparencia de Sigstore. La API devuelve 2 atestaciones para ese digest.
- Mismo firmware funcional que v3.6.20 (solo cambia la cadena de versión y el árbol de pruebas/docs); el
  paquete no contiene cambios de audio, motores, UI ni DSP.

## 10. Riesgos y trabajo futuro

1. **Validación física**: ejecutar la matriz de 690 min y H1–H11 en FM-1, con backup verificado y autorización;
   medir CPU real, peor bloque, underruns, DMA, FPS, ciclos de energía y latencia. Hasta entonces la
   estabilidad en hardware es **[NO MEDIDO]**.
2. **XIP**: quedan 2 766 B libres (462 sobre el piso) y los módulos `ui`, `graph` y `graph + sequencer` casi
   llenos. Cualquier función nueva exige liberar bytes o justificar growth medido.
3. **Seis pistas**: no habilitar sin ≥4 354 B adicionales para el piso, `TRK_DEF` de la sexta, barrido de UI,
   golden de audio, presupuesto de seis y estabilidad física.
4. **Causa de la excepción v3.6.17 y del watchdog**: la captura mejorada permitirá nombrar la próxima, pero la
   causa raíz sigue abierta; no debe marcarse como resuelta sin captura física nueva.
5. **Deuda musical**: acordes grabados de más de 4 notas, SysEx/MIDI OUT completo, USB; requieren formato/RAM y
   validación física.
6. **Atestación**: si el builder compartido vuelve a fallar en v3.6.21, no se declara verde; se corrige el
   workflow de pruebas y se vuelve a publicar una versión nueva, nunca reescribiendo el tag.

## 11. Condición final

El árbol queda con la suite de host, sanitizers, fuzzing, enlace AC791N, emulador y coherencia en el estado que
se detalla en §8; la release v3.6.21 se publica solo si todos esos gates están verdes. El instrumento conserva
cinco partes estables, su audio y sus funciones; seis partes queda en cuarentena con la medida que impide
habilitarla. La validación física no se inventa y queda bloqueada hasta que el propietario autorice y conecte
la FM-1.
