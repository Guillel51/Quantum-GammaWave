# Fase 2/4 — DRUM-X MULTITRACK CORRUPTION FIX

**Objetivo:** encontrar y corregir la corrupción de DRUM-X cuando se usan más de tres pistas, sin bajar
voces, calidad, FX, motores ni parámetros, y sin habilitar seis pistas en el firmware distribuido.

**Clase de evidencia:** las mediciones de audio, ownership y coste de este informe son **HOST x86-64**
(`tests/hostsim.c` con las fuentes reales). El build AC791N se hizo en CI (`target build`, `npart=5` y
`npart=6`) y se indica más abajo. **NO MEDIDO:** FM-1 física, DMA/ISR reales, underruns/overruns de audio,
watchdog, pilas reales ni comportamiento electromecánico. WASM/emulador no se midieron en este turno local.

## 1. Reproducción con control

Se reprodujo el fallo con una matriz incremental en HOST:

| caso | pistas | escenario | resultado antes del arreglo |
|---|---|---|---|
| A | 1 | DRUM-X sola | sin corrupción |
| B | 2 | DRUM-X + 1 synth | sin corrupción |
| C | 3 | DRUM-X + 2 synth | sin corrupción |
| D | 4 | DRUM-X + 3 synth | **corrupción de lane DRUM-X al pedir ventana una synth** |
| E | 5 | DRUM-X + 4 synth (NPART=5) | **corrupción** |
| F | 6 | DRUM-X + 5 synth, build experimental NPART=6 | **corrupción** |

El primer escenario que corrompe es el de **4 pistas** (DRUM-X + 3 pistas que compiten por ventanas de
voces). En cada caso se usaron las 8 lanes, golpes simultáneos, cambios de kit/MORPH/TUNE/TONE/DECAY/NOISE/FM/
FOLD/DRIVE, X-MOD, modelos SNARE/CLAP, sends e IMAGE, cambios de preset/motor en pistas synth, grabación/
reproducción, ciclos de carga/descarga, valores extremos y ciclos prolongados.

### Escenario exacto que reproducía el defecto

En el host, con `NPART=5`:

1. Pista 0 = DRUM-X. Se toca KICK (`GM 36`, ventana índice 0), RIM (`GM 37`, índice 1, golpe corto) y después
   HATOP (`GM 46`, índice 2, golpe largo).
2. Se renderizan 120 bloques: la voz de RIM termina; KICK y HATOP siguen activas.
3. La pista 1 (synth) recibe 5 notas: necesita dos préstamos de ventana (`voice_window_grow()`).

Antes del arreglo, `voice_window_grow()` elegía un slot libre de la ventana del donante, prefería un hueco
interno (índice 1) y **reempaquetaba el último slot**: `o->vidx[best_i] = o->vidx[--o->vn]`. Eso movía la voz
activa de HATOP del índice 2 al índice 1. DRUM-X guarda `drum_lane_t.owner = vindex(t,v)+1` y
`drum_lane_of()` compara `L->owner == vindex(t,v)+1`; la voz pasó a tener `owner=3` con índice 1, su lane dejó
de reconocerse (`lane_found=0`) y la voz activa se retiraba mientras sonaba. El mismo cambio de índice afecta a
otras rutas que usan `vindex` (`eng_fm6.c`, `eng_digital.c`, `m_vi`).

Repro temporal (HOST) antes del arreglo:

```
before: vn=3 owners kick=1 rim=2 hatop=3 active=1,0,1 live=1,0,1
after:  vn=2 owners kick=1 rim=2 hatop=3 ix_old_idx2=1 active_old_idx2=0 hatop_live=1 lane_found=0
```

Con el arreglo:

```
after:  vn=3 owners kick=1 rim=2 hatop=3 ix_old_idx2=2 active_old_idx2=1 hatop_live=1 lane_found=1
```

## 2. Corrección aplicada

En `firmware/src/voice.c`, `voice_window_grow()`:

- Un donante solo puede prestar su **último slot** y solo si está **inactivo** (`active == 0 && stage == 0`).
- Se elimina el reempaquetado de índices.
- Al prestar: `s = o->vidx[best_i]; o->vidx[best_i] = VDEAD; o->vn--;`.
- Si ningún donante tiene su último slot libre, no se fuerza un préstamo que mueva una voz activa.

Resultado: ningún índice de ventana de una voz activa cambia. El préstamo usa huecos libres al final de la
ventana; no se bajan voces, ventanas, motores, presets ni parámetros. No se añadió estado global ni `.bss`.

## 3. Auditoría de DRUM-X y aislamiento

Revisados: `drumx_voice.c`, `eng_drum.c`, `ui_dx.c`, `project.c`, `seq.c`, `voice.c`, `fx.c`, `audio.c` y
`core.h` (más `ui_being.c` para la mejora visual).

Comprobado:

- `dx_kit[8]`, `dx_lay[8]`, `dx_mdl[8]`, `dx_snd[8]`, `dx_tone` y `dx_mot[4]` son el kit de la sección por
  diseño actual (project/save/kit global); no se duplica en una copia global nueva. El estado **por pista**
  (lanes, `drum_lane_t`, `owner`, `x`, envelopes, `st`, mutes) vive en `eng_arena[ti]` y se aísla por pista;
  se probó con dos pistas DRUM simultáneas.
- `drum_kit_row()` acota la pista a `[0, NPART)`; `drum_lane_of()` valida `owner == vindex+1` y `s[0]`.
- `eng_arena` se limpia al cambiar de motor; `slot_arena` es por slot de voz; `dx_core[2]` por núcleo.
- `drum_reuse`, `drum_note_on`, `drum_amp`, `drum_side_begin/drum_out/drum_bus` y `dx_run/dx_run_sn` no
  escriben fuera de `eng_arena`, `slot_arena`, `vpool` ni de los buffers del bloque.
- Los arrays de pista usan ` NTRK/NPART` (no dimensiones antiguas de 5 en el build de 6): el build
  `-DNPART=6` pasa la matriz F y los ciclos largos.
- Las rutas de FX (`mix_part`, `drum_mix`, `dx_mot_block`, `mc_split`, `fx_run`) no pisan las estructuras de
  DRUM-X; `fx_bad` quedó a 0 en todas las escenas y el test de dos pistas DRUM con cambios de preset/motor de
  una synth no perdió owners.
- No se encontraron índices fuera de rango, colliding buffers ni escrituras posteriores a liberar voz en
  DRUM-X Aparte del defecto de reempaquetado de `voice_window_grow()`. Los tests ASan/UBSan de CI cubren
  memoria y UB del camino completo.

## 4. SATURACIÓN Y AUDIO EXTRAÑO

Separación de los tres problemas:

- **A. Corrupción de memoria:** reproducida y corregida en `voice_window_grow()`; `owner_bad=0` en todas
  las escenas y fuzz.
- **B. CPU/deadlines:** en HOST, coste medido de 30–74 µs por bloque de 32 muestras (725,6 µs a 44,1 kHz), es
  decir ~4–10 % de tiempo real en un núcleo x86-64 con toda la matriz; no hubo `fx_bad`. **NO MEDIDO** en
  FM-1: underruns/overruns, ISR ni carga real.
- **C. Saturación/clipping:** sin clamps nuevos ni cambios de mezcla. El máster queda por debajo del techo
  (pico máximo observado 22 491 en la matriz, 22 483–22 491 en escenas; WAV golden 25 751/19 526), DC
  pequeño en escenas estables (< 2 % del pico en el peor caso A, ~1 %), `nonfinite=0`, `hot=0` (ningún salto
  > 0,9 de escala completa en muestras tras el ataque). Los picos internos de pista/bus (`t->peak`, `fx_vu`)
  tienen headroom interno y superan 32 767 en algunos casos (p. ej. pista 2 hasta 109 708; retorno reverb
  hasta 40 878) antes del limitador final; el máster no sale del campo de 16 bits. Los 25 WAV de referencia
  DRUM siguen byte a byte iguales (`tests/drum_wav_test.py`: 25/25).

### Medidas HOST por lane (DRUM-X sola, `tests/drumx_test.c`)

| lane | pico | DC |
|---|---:|---:|
| kick | 13 237 | -7 |
| snare | 8 580 | -1 |
| clap | 8 113 | -1 |
| hatcl | 7 186 | 0 |
| hatop | 8 001 | -1 |
| tom | 12 441 | -3 |
| rim | 11 792 | -1 |
| bell | 5 839 | 0 |

### Medidas HOST de la matriz (5 partes, `build/drumx_multitrack_test`)

| escena | pistas | pico máster | RMS | DC | `owner_bad` | `fx_bad` | `hot` | µs/bloque |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| A drums only | 1 | 20 846 | 7 385 | 798 | 0 | 0 | 0 | 30,2 |
| B +1 synth | 2 | 20 015 | 7 557 | 165 | 0 | 0 | 0 | 39,4 |
| C +2 synth | 3 | 20 442 | 6 614 | -95 | 0 | 0 | 0 | 45,0 |
| D +3 synth | 4 | 21 500 | 6 703 | 86 | 0 | 0 | 0 | 74,2 |
| long (4 synth) | 5 | 22 116 | 6 529 | 23 | 0 | 0 | 0 | 48,3 |

Picos por pista (post-FX/pre-master) y por bus en la escena `long`: p0=26 552, p1=26 840, p2=109 708,
p3=24 919, p4=84 107; sends c/d/r=71 161/69 291/66 084; wet c/d/r=50 126/44 137/46 815.

### Medidas HOST de la sexta parte (NPART=6 experimental)

`F +5 synth`: pico 20 914, RMS 6 729, DC 67, `owner_bad=0`, `fx_bad=0`, `hot=0`, 58,8 µs/bloque.
`long` 1200 bloques: pico 20 278, RMS 6 522, DC 122, `owner_bad=0`, `fx_bad=0`, `hot=0`, 53,1 µs/bloque.
El build distribuido sigue siendo de **5 partes**; NPART=6 solo se compila en tests y en el build experimental.

## 5. Tests permanentes y goldens

- Nuevo `tests/drumx_multitrack_test.c`, añadido a `tests/run_tests.sh` en build de 5 y de 6 partes, y a la
  lista ASan/UBSan:
  - matriz A–F con patrones densos, 8 lanes, golpes simultáneos, cambios de kit/parámetros/FX/IMAGE/presets/
    motor, X-MOD, modelos SNARE/CLAP;
  - `window lend`: regresión exacta del defecto (índice de HATOP 2→2, `lane_found=1`, `vn` conservado);
  - 8 lanes simultáneas con 12 voces y voice stealing; dos pistas DRUM con preset/motor de synth;
  - extremos 0/127, LAYER/FEEDBK/BP, SNARE/CLAP, sends e IMAGE; grabación MIDI y reproducción;
  - ciclo DRUM→synth→DRUM con panic; fuzz determinista con semillas `0x00000001` y `0x00C0FFEE` (180
    bloques cada una), invariantes de ownership, finitud y FX;
  - dos ciclos largos de 1200 bloques (5 y 6 partes) y WAV determinista de 250 bloques (`drumx_mt5.wav`,
    `drumx_mt6.wav`).
  - ASan/UBSan local: el build con sanitizers pasa con las exclusiones del proyecto para UB aritmética
    preexistente (`signed-integer-overflow,shift,bounds,object-size,pointer-overflow`); en CI corre la
    variante ASan/UBSan de la suite. Un UBSan estricto local detectó además un overflow firmado en
    `firmware/src/dsp.c:13` (`mulq15_i`, ya excluido por la suite por el código Q15 existente); no se tocó
    porque no pertenece a este cambio.
- `tests/drumx_test.c`: añadida la comprobación de 8 lanes simultáneas con owner único por voz, sin alterar
  los 25 WAV de referencia.
- Golden WAV: `tests/data/drumx_multitrack_wav.sha256` y `tests/drumx_multitrack_wav_test.py`.
  `drumx_mt5.wav`: `716cb5ad…`; `drumx_mt6.wav`: `c128cbb6…`. Determinismo comprobado ejecutando dos veces
  en directorios distintos: hashes idénticos. **Diferencia de audio:** el arreglo solo cambia muestras en
  escenas donde antes un préstamo de ventana cortaba una lane activa; el motor DRUM y los 25 WAV de
  `tests/data/drumx_wav.sha256` no cambian.

## 6. Mini mejora UI (DRUM-X > SOUND)

En `firmware/src/ui_being.c` (`graph_colony`) y `firmware/src/ui_dx.c` (`dx_cards`):

- En las páginas SOUND solo la lane seleccionada dibuja su onda completa; las otras siete dibujan una línea
  de actividad (sin siete osciloscopios por frame).
- La lane seleccionada tiene una marca de acento superior y una línea de pulso que sigue su ataque real
  (`K[l].x.ea`); su borde y su medidor ya seguían la actividad.
- La tarjeta SOUND muestra `BD A`/`BD B` (lado editado) además del ribbon MORPH A/B existente.
- Todo se dibuja en el canvas de UI; no hay llamadas de audio ni esperas por animación. No se añadieron
  controles ni se cambió el diseño.

## 7. Validación de build y pendientes

Build AC791N en CI (`target build`, `workflow_dispatch` sobre el commit de la fase, clase CI AC791N/ELF):

| build | resultado | XIP / margen | módulos |
|---|---|---|---|
| `npart=5` (distribuido) | **success** en `53155262825` | imagen 580 344 / 584 306; libre **3 962 B** (baseline 4 042, +996 autorizado; gate verde) | `graph (the pages)` 119 988 / 120 064 (76 libres), `ui (the rest)` 133 364 / 133 376 (12 libres, +216 autorizado), `voice + mod` 17 530 / 17 664 (134 libres, −44), `engines` 30 602 (−4); RAM/POOL/LOWBUF/NOINIT/RAMTEXT con gate verde |
| `npart=6` (experimental) | link **falla por overflow XIP de 734 B** (Fase 1 medía 686 B); no se distribuye | — | sigue en cuarentena (`tests/six_parts_quarantine_test.py` verde) |

En el mismo run de 5 partes, `WASM builds and matches the native render` y `FELUCCA_FLASH=0 build (no
storage, no OTA)` también terminaron **success** (clase CI, no FM-1 física). No se movieron caps, pisos,
reservas, umbrales ni `--allow-growth`.

- **NO MEDIDO:** FM-1 física, DMA/ISR, underruns/overruns reales, watchdog, pilas reales. La sexta pista
  sigue experimental y no se habilita en el firmware distribuido.
- Pendiente para fases siguientes: si se quisiera seis partes en el firmware distribuido, liberar el
  overflow XIP de 734 B medido aquí (no se hace en este cambio).
