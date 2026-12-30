# FASE 8/10 — Calidad musical, timing, grabación, MIDI, secuenciador y audio

Versión de este árbol: **v3.6.20**. Clases de evidencia: `[HOST]` x86-64 con las fuentes reales
(`tests/hostsim.c`), `[STATIC]` lectura de código, `[CI]` workflow de GitHub Actions, `[NO MEDIDO]`
unidad FM-1 física. **No hubo unidad FM-1 en esta sesión**: nada de este documento es una medida del aparato.

## 1. Timing y duración de notas

### 1.1 Recorrido de una nota (lectura de código)

| Etapa | Dónde | Qué hace |
|---|---|---|
| Entrada física | `fm1_in.notes`, `fm1_in.note_t0` (TIMER4) → `key_age()` (seq.c) | Cada tecla guarda el tick en que se cerró/abrió el contacto; `IN_AGE` lo convierte a muestras (44,1 kHz). |
| Entrada MIDI | `midi_in_q[]`, `midi_in_ms[]`, `midi_in_source[]`, `midi_age()` | Milisegundo + fracción 1/64 ms y fuente USB/TRS; la cola conserva orden. |
| Grabación | `rec_note()` / `rec_release()` / `rec_hold()` (seq.c) | Redondea al paso más cercano (con SWING y microtiming), resta `IN_AGE`, y la duración sostenida escribe `ST_DUR` (dieciseisavos) en el último paso, o marca `ST_TIE`. |
| Scheduler | `events_block()` → `seq_tick()` → `seq_step()` (seq.c) | `seq_pos` cuenta muestras; `step_samples()` = `div_samples()` con swing por paso; `seq_off` es la compuerta; `ST_MICRO` adelanta/atrasa el paso. |
| Audio block | `events_block(n)` y `mix_block` en `CTL` muestras | Un bloque entero por vez; los eventos internos se aplican antes del render. |
| Envelope / voz | `trk_note_on` / `trk_note_off` / `voice_alloc` (voice.c) | Ataque/sostenido/release del motor; stealing según `voice.c`. |
| Salida DMA | `hal` / `audio.c` | No verificable en host; latencia y jitter del DMA quedan `[NO MEDIDO]`. |

### 1.2 Defecto reproducido y corregido: cambio de tempo interno en marcha

El reloj MIDI externo ya reescalaba la fase cuando cambiaba el tempo (`midi_clock_pulse`, `midi_rescale`),
pero el **BPM interno** (`G_BPM` movido por perillas, TAP, generadores o automatización) no lo hacía.
`beat_samples()` cambiaba de golpe mientras `seq_pos`, `seq_off`, `arp_pos`, `arp_off`, `clk_pos` y `beat_pos`
seguían contados con el largo viejo:

- **120 → 60 BPM a mitad de un paso de 1/16** (`[HOST]`, `tests/tempo_live_test.c` caso A):
  el paso siguiente llegaba a las **8256** muestras del cambio en vez de ~**5512** (mitad del paso nuevo);
  con la compuerta al 96/128 del paso, la nota se cortaba a las **32** muestras del cambio en vez de ~**2701**.
  La nota se oía cortada y el siguiente paso llegaba tarde.
- **60 → 120 BPM a mitad de paso** (caso B): el paso siguiente arrancaba de golpe con la posición vieja
  (`seq_idx` pasaba a 1 con `seq_pos` ≈ 56 en vez de quedar a ~2756 de la mitad del paso nuevo; el
  comportamiento correcto es terminar el paso actual en la mitad nueva y recién entonces avanzar).
- **ARP 1/16, 120 → 60 BPM a mitad de período** (caso C): la nota siguiente esperaba **8256** muestras en vez
  de ~**5512**.

**Arreglo** (firmware/src/seq.c): `tempo_rescale(old_beat, new_beat)` reescala en Q12 (`new/old`) las
posiciones que están contando muestras al ritmo del beat: por pista `seq_pos` (< 2 s), `seq_off`, `ext`,
`arp_pos`, `arp_off` y el `rdq[].off/slen` de una nota grabada sostenida; globales `beat_pos` y `clk_pos`.
Lo llama `events_block()` cuando `G_CLOCK` está en interno, el transporte anda y `beat_samples()` cambió
(respecto de `beat_prev`, el valor del bloque anterior), y `midi_clock_pulse()` para el reloj externo
(se eliminó su copia local `midi_rescale`; el reloj externo usa el mismo camino). Sin campos nuevos,
sin formato nuevo, sin bytes nuevos en `.bss` (solo `beat_prev`, 4 B de estado interno). El producto cabe en
32 bits: el paso más largo posible (66 150 muestras a BPM 40) por la relación máxima (240/40 en Q12 = 24 576)
es < 2^32.

Medido `[HOST]` antes/después:

| Caso | Antes | Después |
|---|---|---|
| A: paso siguiente tras 120→60 | 8256 muestras | 5472 (~5512 ± 2 bloques) |
| A: fin de la nota (compuerta 96/128) | 32 muestras tras el cambio | 2720 (~2701 ± 2 bloques) |
| B: posición tras 60→120 | `seq_idx=1`, `seq_pos`≈56 | `seq_idx=0`, `seq_pos`≈2800 (mitad nueva); paso 1 a ~2756 |
| C: ARP tras 120→60 | 8256 muestras | verde (~5512) |

### 1.3 Lo demás que se revisó en timing

| Sospecha | Estado | Evidencia |
|---|---|---|
| Notas cortadas antes de tiempo | Defecto de tempo corregido (§1.2). El resto: GATE, `ST_DUR`, `ST_TIE` y microtiming | `[HOST]` `timing_out_test` A/C/F, `seq_dur_test`, `note_duration_test`, `note_duration_load_test` |
| Releases inconsistentes | Un solo cierre por grupo de teclas (`rdq[].on`); liberación temprana restaura el TIE | `[HOST]` `seq_hold_test` A–H, `timing_fidelity_test` B/C |
| Acordes desfasados | Mismo bloque para todas las notas; STRUM solo si se pide | `[HOST]` `timing_out_test` B/C, `timing_fidelity_test` E |
| Microtiming | 1/32 de paso, `ST_MICRO` ±15, REC Q; `seq_early` adelanta el paso siguiente | `[HOST]` `timing_fidelity_test` D/F/G |
| Retraso de entrada | `IN_AGE` y `midi_age()` restan la llegada real; error de un bloque | `[HOST]` `timing_fidelity_test` A/A2/C |
| Eventos perdidos | Cola MIDI con desborde que hace panic y suelta notas; TRS corta en byte perdido | `[STATIC]` `events_block`/`uart_midi_take`; `[HOST]` `midi_control_test`, `midi_uart_test` |
| Voice stealing | Stealing y ventanas de voces del pool | `[HOST]` `voice_steal_test`, `voice_defer_test`, `poly_*` en la suite |
| Pausas de grabación | STOP cierra la cola de hold (`rdq.on`), count-in y cancelación | `[HOST]` `seq_hold_test` F/H; `[STATIC]` `seq_stop`, `cin_block` |
| Notas duplicadas | `st_add_note` no repite la misma nota; una tecla repetida no duplica el step | `[HOST]` `seq_overdub_test`, `timing_fidelity_test` E |

No se subió ningún GATE ni umbral: la causa era la fase sin reescalar.

## 2. Grabación y secuenciador

| Área | Estado en v3.6.20 | Evidencia |
|---|---|---|
| Grabación en vivo | Paso más cercano, microtiming, duración real, teclado y MIDI | `[HOST]` `timing_fidelity_test`, `seq_dur_test` |
| Overdub | Añade notas al step POLY (máx. 4); nota repetida no duplica; step lleno conserva las 4 primeras | `[HOST]` `seq_overdub_test` (A–D) |
| STOP / PLAY | Suelta notas, cierra holds, cancela count-in, detiene ARP externo | `[HOST]` `seq_hold_test`, `ratchet_test` |
| Cambios de tempo | **Corregido** §1.2; el tempo externo ya reescalaba | `[HOST]` `tempo_live_test` |
| Swing | Por track + global, tope 100; pasos pares 1,4× / impares 0,6×; ARP y SLICER usan el mismo largo | `[HOST]` `swing_test`, `ratchet_test` (swing) |
| RATCH | x1..x4, partes iguales con GATE de cada parte; chance una vez por paso | `[HOST]` `ratchet_test` |
| ARP | 14 modos, swing/gate/prob/latch, timing reescalado con tempo (§1.2) | `[HOST]` `tempo_live_test` C, `motion_test`/`etapa7_audit_test` en suite |
| STRUM | Teclado: cola por muestras; secuenciador: `P_CSTR` reparte notas del acorde | `[HOST]` `timing_out_test` C |
| Chance | Por step (0 = 100 %, >100 = nunca) escalada por `P_TCHAN`; una tirada por paso | `[STATIC]` `step_chance`/`trk_chance`; `[HOST]` `ratchet_test` |
| Automatización | `motion_capture` graba movimientos de perilla/CC en el track seleccionado; no se tocó | `[HOST]` `motion_test`, `mod_test` en la suite (no re-ejecutados localmente en esta pasada) |
| Longitud individual por patrón | `P_SLEN` por pista 1..64, guardado por pista, sin largo global | `[HOST]` `pattern_len_test` |
| Patrones hasta 64 steps | `NSTEP=64`, editor pagina 17..64 | `[HOST]` `pattern_len_test` (LEN 64) |
| Guardado y recuperación | Proyecto FUN1..FUN8, microtiming 5 bits y RATCH viajan | `[HOST]` `timing_fidelity_test` G, `ratchet_test` F, `pattern_len_test` |
| Acordes densos | Hasta 4 notas por step grabbed; una quinta se descarta (no pisa la cuarta). Más de 4 en un step sigue **pendiente**: exige cambiar `step_t`, formato de proyecto y ~1,5 KiB de RAM | `[HOST]` `seq_overdub_test` D, `timing_out_test` E |

## 3. MIDI

- **Entrada y parser**: USB y TRS comparten cola y estado por canal; TRS 31250 baud con anillo de 128 B,
  running status, SysEx cancelado (sin UBOOT desde DIN), realtime F8/FA/FB/FC conservan running status y
  fuente. Byte perdido → espera status nuevo y marca desborde. `[HOST]` `midi_uart_test`.
- **Canal**: nota on/off, velocity 0 = off, bend 14 bits con RPN 0 (semitonos + cents), CC1/CC11/CC64,
  CC estándar mapeados a parámetros, CC de motor (74/71), MIDI Learn (CC 111/118/119), aftertouch de canal
  y polifónico, CC120/121/123 con pedal y ownership, Program Change de pista y del canal 16 (sección/proyecto).
  Desborde de cola → panic y limpieza de owners. `[HOST]` `midi_control_test`, `midi_uart_test`.
- **Reloj externo**: clock 24 ppqn con interpolación, Start (paso 0), Continue (preserva paso), Stop, cambio
  de tempo del maestro reescala la fase de pistas, compuerta, ARP, `beat_pos` y metrónomo con la misma
  `tempo_rescale` del BPM interno (`[HOST]` `midi_control_test`; `tempo_live_test` cubre el camino interno).
  Pérdida de cable > 500 ms detiene el transporte sin dejar notas colgadas.
- **Salida**: notas del secuenciador y teclado según `MO_KEYS / MO_CLOCK / MO_ALL / MO_OFF`, Start/Stop y
  reloj de 24 ppqn; los note-off salen antes de un re-disparo. `[STATIC]` `seq_note_on/off`, `mo_block`.
- **Pendiente (no reabierto en esta fase)**: USB como prioridad; SysEx completo (solo se ignora/entra el de
  editor por su ruta), MIDI OUT sin CC/aftertouch/Song Position; latencia y deriva del reloj externo en la
  FM-1 `[NO MEDIDO]`.

## 4. Audio y calidad

Sin cambios en motores, FX ni mezcla en v3.6.20; el arreglo es de fase de transporte. Se revisó:

| Chequeo | Cómo se protege |
|---|---|
| Clipping / softclip, DC, NaN/Inf | `audio_stress` (Fase 3, `[HOST]`: 20 s, 27 562 bloques, pico 0.294/0.285, DC 0, 0 no finitos), `preset_audit_test` (nivel, silencio, DC, duplicados), `stress_live_test` bajo UBSan cada suite |
| Distorsión / descontinuidades | `churn_test 150` ASan/UBSan (Fase 3, `[HOST]` verde); `ui_flicker_test`, `preset_fingerprint` (10 bandas, nivel y envolvente) |
| Ataques / releases / FX / presets | `preset_audit_test`, `param_sweep_test`, `fx_bench` (no usado: segfault en host Windows) |
| Voice stealing | `voice_steal_test`, `poly_*`, `timing_out_test` F (12 voces del pool, sin stagger) |
| Stereo | matrices de FX y comprobaciones de renders de la suite (goldens) |

Los renders golden y la suite de audio se confían a CI para este commit (`host tests`); ver §8.

## 5. Presets y sonido

Motores presentes (`ENGINES[]`, `firmware/src/engines.c`): **ANALOG** (0), DIGITAL/FM4 (1, reservado o
activo según `FELUCCA_FM4`), **PHASE** (2), **LOFI** (3), **FORMANT/VOICE** (5), **WHEEL** (7), **DRUM** (10),
**NOISE** (11), **FM6** (12), **WAVETABLE** (14), **ADDITIVE** (15). Los retirados (SAMPLE, TRIO, GRAIN,
PHYS, SLICE) quedan reservados y suenan por conversión documentada.

En esta fase **no se cambió ningún parámetro, curva, filtro, envelope ni preset**: pads, texturas, drones,
bells, pianos y timbres espaciales suenan byte a byte igual. `preset_audit_test` y el `preset_fingerprint`
de la suite son la barrera contra silencios, duplicados, DC y cambios de huella; no se rediseñó ningún
sonido por preferencia subjetiva.

## 6. Regresiones y casos nuevos

- **Nuevo permanente**: `tests/tempo_live_test.c` (4 checks, en `tests/run_tests.sh`), reproducido rojo
  antes del arreglo y verde después `[HOST]`.
- Corridos en este host tras el arreglo `[HOST]` (ver §8 para la lista final): `tempo_live_test`,
  `timing_fidelity_test`, `timing_out_test`, `tempo_test`, `seq_hold_test`, `seq_dur_test`,
  `seq_overdub_test`, `pattern_len_test`, `ratchet_test`, `note_duration_test`, `note_duration_load_test`,
  `midi_uart_test`, `midi_control_test`, `swing_test`: los 14 verdes (`rc=0`).
- Golden renders, salud, voces, presupuesto de CPU, fuzzing (`fuzz_ed`, `fuzz_proj`), persistencia y
  presets: en la suite `tests/run_tests.sh` (CI `host tests`); no se corrió la suite completa en este host.

## 7. Matriz de prueba física FM-1 (pendiente, `[NO MEDIDO]`)

| # | Prueba | Procedimiento | Esperado |
|---|---|---|---|
| H1 | Teclas mantenidas | Sostener 1, 2 y 5 teclas; grabar y reproducir | Sin cortes ni release antes del key-up; duración guardada ≈ mantenida |
| H2 | Acordes | Acordes de 3, 4 y 5 notas en POLY y en DRUM | 4 notas suenan juntas; quinta descartada sin pisar la cuarta al grabar |
| H3 | Varias pistas | 5 pistas con LEN 4/6/12/16/64 | Cada una da la vuelta en su largo; sin drift entre pistas |
| H4 | DRUM | Patrón de bombo/caja/charles con ACC y RATCH | Hitos en grilla, sin dobles ni perdidos; lane hits correctos |
| H5 | Grabación | En vivo y overdub, con count-in y REC Q 0 % / 100 % | Notas en el paso esperado, microtiming audible, sin duplicados |
| H6 | Reproducción | PLAY/STOP/replay varias veces; GLO+PLAY | Misma posición inicial; sin notas colgadas |
| H7 | Cambios de tempo | BPM 120→60 y 60→120 a mitad de paso; TAP; reloj externo | Sin saltos ni cortes: fase y compuerta siguen §1.2 (medir con osciloscopio/oido) |
| H8 | MIDI | Nota/CC/bend/sustain/aftertouch desde USB y TRS; clock externo Start/Continue/Stop | Sin notas colgadas; reloj sigue al maestro; latencia percibida aceptable |
| H9 | FX | Delay/reverb/coro/distorsión con cambios de preset en marcha | Sin glitches ni colas colgadas; fade de cambio audible si corresponde |
| H10 | Presets | Recorrer los 10 motores y una selección de pads, drones, bells, pianos | Nivel, DC y dinámica iguales a la referencia de fábrica |
| H11 | Ciclos de energía | 10 ciclos on/off con proyecto y ajustes guardados | Arranque silencioso, proyecto íntegro, sin crash (registro FULL/PART revisado con `tools/fm1_crash.py`) |

## 8. Cierre de la fase

- **Corregido**: fase y compuerta sin reescalar ante cambio de tempo interno (§1.2), con el mismo camino
  que ya usaba el reloj externo.
- **Prueba permanente**: `tests/tempo_live_test.c` en la suite.
- **Medido**: `[HOST]` la tabla de §1.2 y los 14 tests de §6, más `sh -n tests/run_tests.sh` y
  `tools/coherence_check.py` (v3.6.20, 2744 archivos) verdes. `[CI]` `target build`, `release package`,
  `host tests`, `coherence`, `pages` y `emulator` de v3.6.20 quedan en curso al hacer el push; el resultado
  real se lee en los runs del commit.
- **No medido**: toda la matriz física §7; latencia/jitter de DMA; deriva del reloj MIDI; `fx_bench` en host.
- **Pendiente de otras fases**: acordes grabados de más de 4 notas (formato + RAM); SysEx y MIDI OUT
  extendido; USB sin reabrir.
