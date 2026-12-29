# Cierre 13/13 — estabilidad, márgenes, bugs y release

Fecha: 2026-12-29. Estado del árbol al cerrar: **v3.6.17**. Esta fase no cambia el firmware: entrega la matriz de soak
en `tools/fm1_soak.py --matrix` con su prueba permanente, el mapa de recursos del primer baseline contra el último ELF,
el estado de las correcciones de las fases 1..12 y lo que sigue sin poder medirse.

Clases de evidencia (AGENTS §4) — son **cinco** y aquí no se mezclan: HOST limpio (tests nativos en esta máquina), CI
verde (los workflows de GitHub), build AC791N (el ELF del enlazador), soak físico (**no hay**) y ausencia de cuelgues
(**no se puede afirmar**).

## 1. Márgenes: primer baseline contra el último ELF

Baseline: `tests/margin_baseline.json`, commit `9c6f08ed` (el mapa con el que abrió el plan). Último:
`target build` de `ca0908da`, mismo ELF que `2e286002`, leído con `tools/resource_map.py`.

| Ventana | Baseline | Ahora (v3.6.17) | Δ |
|---|---|---|---|
| XIP (piso 2 304) | 581 072 / 584 306, libres **3 234** | 581 168 / 584 306, libres **3 138** | −96 B usados (contador de core 1 y tabla de slots) |
| RAM `.data+.bss` (piso 4 096) | 94 092 / 98 304, libres 4 212 | **88 648 / 98 304, libres 9 656** | **+5 444 B libres** |
| `.data` | 876 | 876 | 0 |
| `.bss` | 93 216 | **87 752** | **−5 464 B** |
| POOL (piso 8 192) | 311 200 / 320 512, libres 9 312 | 315 488 / 327 680, libres **12 192** | ventana y uso medidos hoy; +2 880 libres |
| LOWBUF (piso 1 024) | 29 144 / 32 768, libres 3 624 | **26 840 / 32 768, libres 5 928** | +2 304 libres |
| NOINIT | 15 696 usados, libres **0** | **11 812 / 15 696, libres 3 884** | **−3 884 usados** |
| RAMTEXT | 3 964 / 4 988 | 3 848 / 5 008 | −116 usados |
| Pila de usuario | ventana 14 080 B | cadena peor **7 644 B (54 %)** | sin cambio de ventana |
| Pila de excepción | 7 936 B | sin cambio | 128 B de hueco antes de NOINIT |

Leído con honestidad: **la región que abrió el plan (NOINIT, 0 B libres) tiene 3 884 B** y **RAM tiene 9 656 B**, más
del doble de su piso. Lo que creció es XIP: 96 B en total, y su margen sigue 834 B sobre el piso de 2 304 aunque esté
862 B debajo de la banda ideal de 4 096 — esa banda ya venía gastada antes del plan.

CPU: `BLOCK_PATH` 8 305 de presupuesto y `DRUM_PATH` 1 001 de su cap en el conteo estático del AC791N; coste por
muestra (HOST x86, 69 presets): mín 286, media 1 056, máx 1 574 instrucciones. **Peor bloque, underruns y FPS: no
medidos** — no hay unidad.

## 2. Causas demostradas y correcciones de las fases 1..12

| Causa | Corrección | Versión | Evidencia |
|---|---|---|---|
| `fm1_mc_wait` daba core 1 por perdido y nadie lo volvía a arrancar: un bloque lento dejaba una sola CPU hasta apagar | `fm1_mc_revive()` desde el lazo principal, nunca desde el ISR | v3.6.14 | `tests/mc_revive_test.c` (host) |
| La recuperación de core 1 no dejaba rastro | `fm1_mc_revs` + consola `cpu2_revives` + `since_prev_s` en el soak | v3.6.16 | `tests/mc_revive_test.c`, `soak_count_test` |
| NOINIT lleno (44 B) por cuatro imágenes de proyecto | las cuatro repartidas por `proj_slot_at()`, y la segunda fría a `.noinit` en v3.6.17 | v3.6.15 / v3.6.17 | `memory_layout_test`, build AC791N |
| `.bss` era la ventana más justa después de v3.6.15 | imagen fría 2 a `.noinit` (3 840 B) | v3.6.17 | `resource_map` (arriba) |
| `dv_kb()` dividía por constantes conocidas | tabla `DV_K1500 … DV_K10000` + test que la une a la función | v3.6.12 | `drumx_test` |
| MORPH sin divisiones en los extremos | **revertido**: `DRUM_PATH` lo medía como pérdida | — | `docs/DSP_MIX_DRUM_OPTIMIZATION.md` |
| Un bucle de salida de FM6 preguntaba por `fg` por muestra | **revertido**: el modelo estático empeoraba y el ahorro no era medible acá | — | `docs/PHASE9_CPU_MULTICORE_MARGIN.md` |

Ninguna de estas correcciones se declaró validada en la unidad. Todas tienen su prueba de host o su medida de ELF, que
es la clase que pueden dar.

## 3. Soak físico: preparado, **no ejecutado**

`tools/fm1_soak.py --matrix` camina las doce cargas que pide esta fase, una sesión etiquetada por fila, todo en un
log:

| | carga | plan |
|---|---|---|
| A | idle (la ventana del P0) | 30 min |
| B | actividad normal | 60 min |
| C | cinco pistas | 60 min |
| D | doce voces | 45 min |
| E | DRUM | 45 min |
| F | FX | 45 min |
| G | MIDI | 45 min |
| H | grabación | 45 min |
| I | cambios de preset | 45 min |
| J | autosave | 45 min |
| K | UI activa | 45 min |
| L | sesión larga | **180 min** |

Total 690 min. Cada fila deja `run_start`/`row_start`/`run_end` con identidad y SHA-256 del `.fwsc`, las lecturas de
`0x14`, contadores, clases de error (NO_ANSWER, PORT_BUSY, COMM_ERROR, INVALID_RECORD, CRC_ERROR), la ventana de cada
hueco y si el incidente se puede fechar. `tests/soak_matrix_test.py` prueba el plan y el registro contra un puerto que
no existe: **prueba la contabilidad, no la unidad**. La fila L existe para superar el intervalo de 90 min en el que
aparecía el cuelgue.

**No se ejecutó ninguna fila**: no hay FM-1 en esta sesión y no se flashea. Una sesión limpia tampoco probaría cero
cuelgues para siempre, y así queda escrito.

## 4. Bugs buscados y su estado

- **Reproducibles**: el de `irq_pairs_test` (un `fm1_irq_off` a más de 45 líneas de su cierre por un comentario) lo
  levantó el CI en esta fase 11 y se corrigió re-anclando la exención nombrada; queda como prueba permanente.
- **Memoria inválida / desbordes**: los tests de host corren con ASan+UBSan en CI; el árbol no tiene un fallo abierto
  conocido de esa clase.
- **Races / deadlocks**: el reparto multicore usa mailbox no bloqueante; la única espera con tope es `fm1_mc_start`
  (20 ms) y no se llama desde el ISR de audio.
- **Audio corrupto / timing**: `drumx_test` (25 WAV byte a byte), `audio_test`, `timing_fidelity_test`,
  `note_duration_test` y `seq_dur_test` verdes en host. Nada de eso dice cómo suena en el FM-1.
- **UI**: `ui_baseline_test` y `ui_baseline.verify` verdes (7 601 frames del runner `ubuntu-24.04`); el barrido completo
  sólo corre en CI.
- **Persistencia**: `memory_layout_test` verde con el reparto nuevo; las pruebas de corte de energía y autosave son de
  CI.
- **HOST/target/WASM**: el contraste lo da CI (`target build`, `WASM builds and matches the native render`); no se
  comparó nada a mano en esta sesión.

## 5. Seis pistas: **no se habilitan**

El experimento anterior excedió XIP por 1 574 B. Hoy XIP tiene 3 138 B libres (834 sobre el piso, 862 debajo de la
banda ideal), RAM 9 656 (piso 4 096) y POOL 12 192 (piso 8 192). La parte de memoria cabría; **la de CPU no se puede
medir sin unidad**: una sexta parte añade un bus, su voz adicional en el reparto y una columna más en cada pantalla, y
el peor bloque y los underruns no son medibles acá. Con la regla de la fase ("habilitar sólo con margen suficiente en
XIP, RAM, POOL, CPU, stacks, audio y soak físico"), el trabajo queda preparado y las cinco partes se mantienen.

## 6. La mini mejora de ABOUT: diseñada, bloqueada por 0 B

Versión e identidad ya están en ABOUT; el estado de los cores y las recuperaciones de core 1 ya se publican (fila
MULTICORE de GLO > MONITOR, `cpu2_revives` en consola). Una sección propia en ABOUT cuesta una fila medida en **+28 B**
sobre `graph (the pages)`, que está **exactamente en su cap de 120 064 B desde v3.6.14**. No entra sin liberar bytes de
ese módulo, y mover el cap está prohibido por la fase. Queda como candidato con su coste medido.

## 7. CI y release

- `target build`, `coherence` y `target build` de `ca0908da`: **verdes**.
- `host tests` de `ca0908da`: en curso al cerrar esta fase (tarda ~55 min); `release package` publica `v3.6.17` cuando
  pase. `v3.6.16` ya está publicado.
- Línea **3.6.x** mantenida; no se creó 3.7.x.
- El `.fwsc`, su manifiesto, `versions.json`, el portal, el emulador/WASM y el instalador los sincroniza `release
  package` desde el mismo commit; `coherence_check` local dice ok para v3.6.17.

## 8. Riesgos que quedan, nombrados

1. **Sin unidad no hay soak, ni peor bloque, ni P99, ni underruns, ni FPS reales.** El cuelgue de ~90 min tiene sus
   causas atacadas (core 1 que no volvía, contadores para verlo), no una prueba física que lo descarte.
2. **XIP con 3 138 B libres**: 834 sobre el piso. Es el recurso que más rápido se gasta; `graph (the pages)` está en su
   cap desde v3.6.14.
3. **`ui (the rest)` con 140 B**: el feedback de parámetro y la duración real de nota de la fase 12 esperan esa
   liberación.
4. **La banda ideal de XIP (4 096) no se cumple** y no se cumplía antes del plan: 862 B debajo.
5. **Seis partes**: preparado, no habilitado, por CPU no medida.
6. **Nada de esto es "cero cuelgues"**: lo que hay es un árbol sin fallos conocidos en las pruebas que este host puede
   correr, un CI que corre las que este host no puede, y una matriz de soak lista para la primera unidad disponible.
