# TIMING MUSICAL, DURACIÓN DE NOTAS Y MULTIPISTA — FASE 9/12 (optimización 7/7)

Fecha: 2026-12-29 · Firmware: sin cambio (la fase entrega cobertura nueva, la traza y el
procedimiento físico; ver §8)

Clases de medición usadas en este documento, y solo estas:

| Clase | Qué significa | Qué puede afirmar |
|---|---|---|
| HOST | x86-64, fuentes reales de `firmware/src`, arnés de `tests/` | exactitud y orden lógico de eventos, en muestras, sin FM-1 |
| AC791N estático | ELF/build del AC791N, tamaños y presupuestos | que no se movieron caps, pisos, RAM ni XIP |
| CI | `host tests`, `target build`, `release package` | que la suite entera pasa |
| unidad | FM-1 física + MIDI externo | la duración real bajo carga, el único juez del §6 |

Todo lo de este documento es HOST o AC791N estático salvo donde se diga CI. La clase unidad **no
se corrió**: no hay FM-1 en esta máquina.

## 1. Qué ya estaba cubierto (no se repite)

| Prueba | Cubre |
|---|---|
| `tests/timing_fidelity_test.c` | A–G: llegada de tecla y de MIDI con su marca de tiempo real, microtiming 1/32, acordes y pasajes rápidos, orden de eventos |
| `tests/note_duration_test.c` | A–E: duración de una tecla mantenida (2 s / 500 ms / 100 ms / 30 ms) en un POLY, acordes de 3/4/5 con inicio y fin en un bloque, misma nota dos veces, release en frontera de bloque, cambio de preset bajo nota |
| `tests/seq_dur_test.c` | A–E: la duración grabada en el secuenciador y `dur 0` = GATE, grabación de un cuarto de paso como 4/16 |
| `tests/voice_steal_test.c`, `tests/steal_test.c` | robo de voz, saturación, robos repetidos, releases largos, las cuatro políticas |
| `tests/hostsim.c` (TRACKS), `tests/swing_test.c` | swing de pista y global, pasos del secuenciador, SLICER |
| `tests/ratchet_test.c`, `tests/motion_test.c` | RATCH x1..x4, ARP repeat y modos, STRUM (M.STRT), motion |
| `tests/midi_control_test.c` | clock USB/TRS, bend, sustain, recuperación |
| `tests/five_track_live_test.c`, `tests/poly_five_test.c` | 5 pistas y reparto del pool |

Lo que faltaba y añade esta fase: la misma medida de duración **con la máquina ocupada y por MIDI**
(§5), y la traza completa con la línea de código de cada etapa (§3).

## 2. Camino completo de una nota

```
TECLA física            firmware/src/main.c: escaneo del teclado en ui_input()  (~1 vez por ms)
  o MIDI IN             firmware/src/usb.c: mi_w, mi_r, MQ  ->  midi_in_q[at], midi_in_ms[at], midi_in_source[at]
                        (seq.c:2394-2410: bucle MIDI, midi_event(st, ch, d1, d2), midi_control.c:415)
  -> marca de tiempo    fm1_in.note_t0[k] (tecla: ticks al escanear)  o  midi_in_ms + fracción de ms en
                        midi_in_source (subms6)  --  la edad se descuenta al procesar (timing_fidelity_test A/B)
  -> note-on            seq.c:102 seq_note_on() -> seq.c:105 trk_note_on() (keys)  |  midi_event() -> trk_note_on()
  -> microtiming        step.micro (ST_MICRO, 1/32 de paso) y ST_DUR: seq.c:759 arp_step / seq.c:1273 keyboard_block /
                        seq.c:661 arp_step_index / seq.c:1216 keys_strum
  -> grabación          el paso guarda n, note[], micro y dur; seq_dur_test lo lee igual
  -> secuenciador       seq_tick() lleva seq_pos y dispara los pasos con su micro (inicio y fin)
  -> voice allocation   firmware/src/voice.c: trk_note_on asigna voz del pool compartido (NVOICE 12, core.h:132),
                        trk_note_off baja gate; un robo deja la voz despojada sin gate y con su cola
  -> envelope + render  voz -> engine (eng_*.c) dentro de fx.c mix_block()
  -> DMA                firmware/src/audio.c:153 audio_block(): ISR por medio búfer, bloques de CTL muestras,
                        mix_block -> Q15 -> 24 bit -> DMA
```

La nota suena de un bloque de control al siguiente: `CTL = 32 muestras = 0.726 ms` a 44,1 kHz
(audio.c:4, `audio_block`). Esa es la rejilla real donde se ve un note-on y un note-off.

## 3. Dónde se pierde precisión o duración

1. **Rejilla de bloque de control.** El note-off se aplica en el bloque que lo lee: no hay
   pérdida de más de un bloque (medido: −32 muestras = −0,726 ms en MIDI, §5 F; keyboard dentro de
   ±1 bloque en `note_duration_test`).
2. **Escaneo del teclado ~1/n ms** (`ui_input()` en main.c). No se tocó: el microtiming lo
   corrige con `note_t0`.
3. **MIDI**: la edad del paquete se descuenta en microsegundos (`midi_in_ms` + `subms6`); lo que
   queda es la rejilla de bloque.
4. **No se encontró** ninguna ruta que acorte una nota por carga: ni el DRUM en cada bloque, ni un
   acorde sobre nueve voces, ni un robo (los tres medidos en §5).

## 4. Timing y scheduler — decisión

No se cambia resolución (1/32 de paso), microtiming por nota ni el del paso: las pruebas
existentes (A–G de `timing_fidelity_test`, A–E de `seq_dur_test`) fijan su valor actual, y la
medida nueva cabe entera en un bloque de control. Ampliar GATE o cuantizar a 1/16 para "ocultar"
el bloque está prohibido por el enunciado y tampoco hace falta: el error máximo ya es un bloque.

## 5. Prueba nueva: `tests/note_duration_load_test.c` (HOST, x86-64)

Arnés de `note_duration_test.c` (mismas `setup()/block()/gated()/play()/report()`), con la carga
puesta. Tolerancia declarada: **un bloque de control (32 muestras, 0,726 ms)**.

| Escenario | Qué mide | Resultado (HOST) |
|---|---|---|
| F | MIDI note-on (CH1, 0x90) y note-off (0x80) separados 42 bloques → duración de la nota | medido −32 muestras (−0,726 ms) sobre 1344; `note-off` la corta en su bloque |
| G | la misma nota (60) en dos partes (CH1 y CH2): soltar una no corta la otra | OK |
| H | acorde de 3 sobre 9 voces ya mantenidas (3 partes × 3 notas): las 3 compuertas suben en el mismo bloque y no se toma ninguna de las 9 | OK (3 en un bloque; 9 intactas) |
| I | tres partes sintetizadoras (ANALOG, LOFI, ANALOG) mantienen 1 nota cada una mientras DRUM dispara en cada bloque (30 bloques): conservan la compuerta y caen en su bloque de release | OK |
| J | pool lleno (12 voces con compuerta en 3 partes) y nota nueva en otra parte: cuántas voces siguen con compuerta | 12 con compuerta + 1 sin compuerta (cola del robo) — la parte 1 conserva 3 de sus 4 |

Lectura de J: el presupuesto de 12 voces del pool (`NVOICE`, core.h:132) se cumple sobre las voces
con compuerta; la voz despojada queda sin compuerta con su cola (medida: seguía activa 400 bloques
después = 290 ms, es cola de release, no una voz retenida). No es una fuga: `voice_steal_test` y
`poly_five_test` ya fijan el caso por la otra vía.

Registrada en `tests/run_tests.sh` (junto a NOTE DURATION).

## 6. Distribución multipista

Con lo medido (H):
- Un acorde denso nuevo no se arpegia ni roba a las notas mantenidas mientras haya hueco en 12.
- Con el pool lleno, una nota extra solo toca una voz que pasa a cola sin compuerta; las demás
  pistas conservan sus compuertas hasta su propio release (J, y `poly_five_test`).
- Un DRUM que dispara en cada bloque no retrasa ni acorta los releases de los sintetizadores (I).
- Carga de 5 pistas, 5 motores, FX y automatización: cubierta por `LOAD` (run_tests.sh:694),
  `LOAD MAX` (:1072), `AUDIO STRESS` (:834), `STRESS LIVE` (:723), `five_track_live_test` y
  `five_live_golden.txt`. Lo que falta es la **unidad**, no la prueba.

## 7. Prueba física de duración con FM-1 y MIDI externo

No se corrió (clase unidad, sin unidad). Procedimiento:

1. FM-1 con v3.6.17 o posterior, modo de sonido de fábrica, pista 1 POLY ANALOG, 12 voces.
2. FM-1 como interfaz USB de audio a 44,1 kHz; grabar en WAV estéreo 16 bit con dos tomas:
   a) una sola nota; b) el patrón de carga de §5 (5 pistas, acorde de 3, DRUM en cada corchea).
3. Generar desde el PC la secuencia MIDI (CH1) con marcas de tiempo conocidas: note-on a t=0,
   note-off a 30 ms, 100 ms, 500 ms, 1000 ms y 2000 ms; luego la misma nota dos veces seguidas
   con 40 ms entre el off y el on; luego la misma nota en CH1 y CH2 con off por separado.
4. Medir en el WAV el gate y la cola de cada nota (primer tramo por encima de −40 dBFS entre el
   ataque y el release) y restar la cola de release del preset (medida en la nota aislada).
5. Criterio de aceptación: |duración medida − (off_MIDI − on_MIDI)| ≤ 1 bloque (0,73 ms) + 1 ms por
   latencia del cable/RME; los cuatro valores (30/100/500/2000 ms) y los dos canales deben pasar.
   Cualquier release acortado con la toma (b) es un fallo de esta fase.
6. Guardar el WAV, el fichero MIDI y la tabla en `docs/` como evidencia de la clase unidad.

## 8. Lo que esta fase NO entrega

- Sin cambio de firmware: no hay bump ni release nuevo por esta fase. La duración ya cabe en un
  bloque de control y lo que faltaba era medirlo bajo carga y por MIDI, que es lo que se añadió.
- Sin validación física, sin underruns ni peor bloque medidos en la unidad.

Archivos: `tests/note_duration_load_test.c` (nuevo), `tests/run_tests.sh` (registro).
Ejecutar: `tests/run_tests.sh` (sección NOTE DURATION UNDER LOAD) o
`clang -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o note_duration_load_test tests/note_duration_load_test.c -lm`.
