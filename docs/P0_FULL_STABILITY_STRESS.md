# P0 — FASE 4/5: estabilidad integral, memoria, multicore, audio y UI

Fecha: 2027-01-01. Base: `main` en `bcf751a4` (release v3.7.1). Documento de cierre de la fase 4/5
P0. La validación física de la fase 5/5 está en `docs/P0_FINAL_PHYSICAL_VALIDATION.md` y queda
**NO MEDIDA**.

Clases de evidencia: **[HOST]** tests y ejecutables nativos x86-64 (DSP entero de punto fijo);
**[CI]** workflow de AC791N / emulador / WASM / paquete (se registra el run de la release v3.7.2);
**[NO MEDIDO]** hardware FM-1, DMA, ISR reales, underruns/overruns de audio, watchdog físico.
**La FM-1 no se flasheó ni se probó.**

## 1. Defectos demostrados y corregidos

| # | Defecto | Causa | Corrección | Test |
|---|---|---|---|---|
| 1 | `voice_live` derivaba a la baja al terminar voces LOFI (`lofi_amp` ponía `active=0` sin descontar). | El contador de voces vivas solo se actualizaba en `voice.c`; el callback de amplitud del motor cambiaba `active` por su cuenta. | En `track_render`, tras `e->amp`, si `was_active && !v->active` se hace `voice_live--` y `continue`. Cubre también `drum_amp`. | `p0_stability_matrix_test` (stress, `P0LIVE` sin divergencia), `regress` de presupuesto. |
| 2 | `trk_all_off()` convertía voces en fade (`stage 4`) en release (`stage 3`). | El bucle ponía `stage = active ? 3 : 0` sin respetar `stage 4`. Un cambio de preset/panic con el pool lleno devolvía a `voices_busy()` voces que ya habían pagado su robo. | `trk_all_off` deja `stage 4` intacto; solo pasa a `stage 3` una voz activa que no está en fade. | `p0_stability_matrix_test`: el bloque 4940 (preset de UI con 12 voces + 3 fades) ya no salta a 15; máximo 12. |
| 3 | `wt_chr_samp()` (preview WTABLE, modo HOLD) multiplicaba `(h - ph) * warp` en `int32_t` y desbordaba. | El render ya usaba una división exacta en 7 bits desde la fase 2/6; el preview de la página no se actualizó. | Se aplica la misma división exacta que `wt_render` (sin cambio de salida, sin UB). | ASan/UBSan del matrix (encontró el overflow) y `wavetable_test` en CI. |
| 4 | `master_out()` multiplicaba `mid * k`, `side * w`, `side * k` en `int32_t` cuando `G_MWIDTH != 64`; con señales grandes el producto salía de rango. | El ancho M/S se calculaba con `>> 15` sobre un producto de hasta 35 bits. | Helper `mw_mul15()` (`noinline`): divide en 15 bits sin salir de `int32_t`; resultado exacto para ambos signos y sin multiplicación de 64 bits en la ruta de audio. | ASan/UBSan del matrix (encontró el overflow), `mwide_hoist_test` (hash y ancho neutro). |
| 5 | El feedback de saturación y carga de voces en MIXER no existía. | Mejora pedida en la fase 4/5 P0. | El título de `hv_mix` muestra `MIXER n/12 LIM` (sin `LIM` cuando el limitador está cerrado): `n` es el conteo real del pool (`hv_voices` de todas las pistas, guardado en `hv_view_sig`) y `LIM` se ilumina con `fx_lim_env() > FX_LIM_T` (`FX_LIM_T = 18000` en `core.h`). El bloque de medidores L/R/master comparte un bucle para no crecer el módulo `graph (the pages)` por encima de su tope. | `mix_feedback_test` (píxeles del título y redraw por firma). |

`fx.c` usa `#define LIM_T FX_LIM_T` y ya no redefine `FX_LIM_T`; el umbral es una sola macro en
`core.h`.

## 2. Matriz integral de ejecución (HOST)

`tests/p0_stability_matrix_test.c` combina en un solo recorrido:

- Tres pistas de síntesis densas (ANALOG, FM6, WAVETABLE) con acordes de 4 notas cada 7 bloques,
  ráfagas de 8 notas cada 19 bloques y voice stealing continuo.
- DRUM-X activo: notas de las 8 lanes, mutes de grupo, cambios de parámetros E0..E7, IMAGE, DIST,
  REV y BPM bajo carga.
- Cambios de preset y de motor bajo notas sonando (cada 29 bloques), con `P_VOICE=POLY`.
- FX simultáneos: DIST tipo/nivel, chorus, delay, reverb y modulaciones LFO, cambiados en vivo.
- Automatización MOTION en LEVEL, DIST, REV y PAN.
- MIDI de entrada note-on/note-off con canales 0..3.
- Secuenciador activo (patrones de 16 pasos) y grabación armada/desarmada.
- UI continua: giros de los 4 encoders y SELECT, cambios de página EDIT/FX/ENV/LFO/SEQ/MIXER/
  DRUM-X/PRESETS/SAVE-LOAD, cambios de vista HOME, selección de pista, paleta y redibujo forzado,
  todo con `frame()` real.
- Guardado y carga de proyecto en dos ciclos (bloques 4000 y 8000), con `P_SUS` (sin automatización)
  y `P_SLEN`. `P_LEVEL` se automatiza con MOTION, por lo que el proyecto guarda su valor base; la
  comprobación usa un parámetro no automatizado para no confundir ambos contratos.

### 2.1 Golden render

Escena fija, 12 notas iniciales y golpes DRUM-X cada 16 bloques durante 384 bloques.

| Métrica | Valor |
|---|---:|
| Bloques | 384 |
| Pico | 18 922 |
| RMS | 8 372 |
| DC | 72 |
| Clips duros | 0 |
| Hash FNV-1a de todas las muestras | `0x246aaa43de1494eb` |

### 2.2 Stress prolongado

| Métrica | Valor |
|---|---:|
| Bloques | 12 000 |
| Note-ons | 16 852 |
| Máximo de voces sonando | **12** (límite `NVOICE`) |
| Pico | 20 474 |
| RMS | 6 792 |
| DC | -2 |
| Clips duros | **0** |
| Bloques con limitador activo | 11 939 |
| `fx_bad` | nunca |
| Voces DRUM-X con lane fuera de 0..7 | 0 |
| Stages de voz fuera de 0..4 | 0 |

### 2.3 DRUM-X aislado

Cada una de las 8 lanes de DRUM-X se dispara sola con las tres pistas de síntesis muteadas:
todas suenan, el pico queda por debajo de 32 700, la lane activa conserva índice 0..7 y ninguna
voz de las otras pistas queda activa.

## 3. Pruebas de memoria y concurrencia

- `p0_stability_matrix_test` se ejecuta en la suite normal y dentro del bloque ASan/UBSan. En este host, el build ASan/UBSan (mismas banderas que la suite, `-O0` local) pasa con los mismos valores de stress: 12 000 bloques, 16 852 note-ons, máximo 12 voces, pico 20 474, RMS 6 792, DC -2, 0 clips, `matrix: all passed`. Durante esa ejecución se detectaron y corrigieron los overflows de `wt_chr_samp()` (preview WTABLE HOLD) y `master_out()` (ancho M/S), ya incluidos arriba.
- `mix_feedback_test` verifica píxeles del título de MIXER y que `hv_view_sig()` detecte el cambio de
  limitador sin `ui.force`; no añade ninguna ruta de audio.
- Los tests previos de concurrencia/memoria de la suite (`mc_*`, `irq_*`, `xip_*`, `flash_window`,
  `fuzz_proj`, `uBSan strict` de `ui_test` y `stress_live`) siguen sin cambios de aserciones.
- No se añadió `malloc` ni memoria nueva en la ruta de audio. El título de MIXER solo lee contadores y
  el sobre del limitador.

## 4. Watchdog y capturas previas

- No se tocó el supervisor, el watchdog, los plazos ni la captura de excepciones de v3.7.0/v3.7.1.
- Las capturas y documentos forenses previos se conservan:
  `docs/P0_V3630_FORENSICS.md`, `docs/P0_V3630_ROOT_CAUSE.md`, `docs/P0_V3630_ROOT_FIX.md`,
  `docs/P0_BOOT_CAUSA_2026-12-26.md`, `docs/P0_ESTABILIDAD_2026-12-26.md`.
- No se alimentó el watchdog de forma artificial.
- La distinción entre bloqueo real y carga alta y el avance real de audio/TIMER5 en la unidad son
  **[NO MEDIDOS]** en hardware; solo se cubre la lógica de host y las capturas de crash existentes.

## 5. Cómo reproducir (HOST, Windows Git Bash)

```bash
CC="$HOME/.qg-tools/llvm-mingw-20261202-ucrt-x86_64/bin/clang.exe"
"$CC" -O1 -w -DUI_NO_DRIFT=1 '-DFELUCCA_VERSION="3.7.2"' -Ibuild/gen -Ifirmware/src -Itests \
  -o build/p4/p0_matrix.exe tests/p0_stability_matrix_test.c -lm && ./build/p4/p0_matrix.exe
"$CC" -O0 -w -DUI_NO_DRIFT=1 '-DFELUCCA_VERSION="3.7.2"' -Ibuild/gen -Ifirmware/src -Itests \
  -o build/p4/mixfb.exe tests/mix_feedback_test.c -lm && ./build/p4/mixfb.exe
```

Resultados de esta sesión: `matrix: all passed` y `mixfb: all passed` (clase HOST).

## 6. Pendiente y límites de esta fase

- **[CI / NO MEDIDO AÚN]** recursos AC791N de la imagen v3.7.2, compilación del target, WASM,
  emulador y paquete: se miden en los workflows de la release v3.7.2.
- **[NO MEDIDO]** underruns, overruns, pérdida de halves, jitter, carga máxima real, DMA, ISR reales
  y recuperación de audio en la FM-1.
- **[NO MEDIDO]** pruebas físicas A–E de la fase 5/5 (ver `docs/P0_FINAL_PHYSICAL_VALIDATION.md`).
