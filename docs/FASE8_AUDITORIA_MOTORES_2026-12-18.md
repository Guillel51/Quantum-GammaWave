# FASE 8/10 — Auditoría de motores, páginas, mandos, gráficos y pruebas (2026-12-18)

Alcance: los diez motores activos (ANALOG 0, PHASE 2, LOFI 3, VOICE 5, WHEEL 7, DRUM-X 10, NOISE 11, FM6 12, WTABLE 14, ADDTV 15).
Se conservan todas las páginas, mandos y parámetros DSP: no se elimina ninguno. Los números de motor retirados (1, 4, 6, 8, 9, 13)
siguen reservados y no se ofrecen.

## 1. Cambios de firmware de la FASE 8

### WTABLE 1–3 (`firmware/src/ui.c`, `firmware/src/eng_wavetable.c`, `firmware/src/ui_graph.c`)
- **WTABLE 1 – EDIT 1**: rejilla MORPH con onda actual, fantasma del frame siguiente, segunda onda DETUNE (atenuada/encendida según UNI),
  curva SUB de media frecuencia, cursor de fase viva (`V(t,k).ph[0]`), marcador de interpolación y etiquetas `M/DET/UNI/SUB`.
  Knobs: MORPH (P119), DETUNE (P120), UNI (P121), SUB (P122).
- **WTABLE 2 – EDIT 2**: respuesta de filtro de 2 polos corregida sin desbordamiento (`32767·c²/(c²+i²)`), bache de RES, tilt HARM,
  saturación suave DRIVE con ganancia `(128+drv·2)>>7`, rejilla, cinta de profundidad, caja de curva DRIVE, pulso animado y etiquetas
  `CUT/RES/DRV/HARM` en dos filas (y=88/102). Knobs: CUT (P123), RES (P124), DRIVE (P125), HARM (P126).
- **WTABLE 3 – CHARACTER**: WARP/POSMOD/FOLD, modo SINE/KNEE/HOLD/X2, medidor y cursor POSMOD, fantasma interpolado Q8 y etiquetas
  `WRP/POS/FLD`. Knobs: WARP (P73), POSMOD (P75), FOLD (P71).
- **Causa del umbral ~17 % de POSMOD**: `wt_render` truncaba `morph = clamp(morph + (psm >> 8), 0, 127)`; `psm` es Q8 (máx. 32·posa),
  así que `psm>>8` valía 0 hasta posa≈8 y el primer paso visible llegaba a ~17 %. Ahora `wt_pos` y `wt_preview` llevan morph Q8 y
  `wt_render` suma `psm` sin `>>8`, manteniendo la misma escala máxima (~15.9 vs 15 unidades de morph). El sampler `wt_chrq_samp`
  interpola dos frames con fracción Q8; el medidor visual tiene profundidad máxima 32 unidades de morph y el cursor se mueve desde 1 %
  con `fm1_ms·5780000u` (fase Q32, ~1.35 ciclos/s como el DSP) y fase inicial `+0x40000000`. No se cambió la escala DSP.
- **Prueba**: `test_fase8()` en `tests/ui_test.c` y `--selftest fase8` en `tests/ui_render.c`: MORPH/DETUNE/UNI/SUB mueven el gráfico y UNI
  alterna 1V/2V; CUT/RES/DRIVE/HARM y el pulso; WARP/POSMOD/FOLD, POSMOD visible desde 1 % y caminando solo cuando está encendido.

### ADDTV DRAW / DRAW 2 (`firmware/src/ui_graph.c`, `firmware/src/ui_being.c`)
- Se conservaron las ocho torres 3D existentes (H1..H4 en DRAW, H5..H8 en DRAW 2) y se mejoró su lectura: ranura 34×68 en x=18+j·54,
  torre con cara superior y lateral sombreado, cinco bandas de gradiente, cabeza con tono armónico (`bg_col(88+k·18)`), riel de
  fase/actividad con marcador de perfil real (`T_ACCENT`), cabecera `H1-H4 OUT n/4`, etiquetas y porcentajes.
- Firma `GR_DRAW` incluye `ad_live_sig(t)` para que un cambio de fase/decay de una voz activa redibuje el panel; `addtv_main` prueba
  fase viva en DRAW y DRAW 2 (cambiando las fases visibles de cada página).
- **Prueba**: `--addtv` (`DRAW` y `DRAW 2` niveles 1..8 de 127 valores, fase viva, decay, PARTIAL/TONE vivos) y `--selftest fase8`.

### DRUM-X: 15 páginas y mejoras KIT 3 / X-MOD (`firmware/src/ui_being.c`, `firmware/src/ui_dx.c`, `firmware/src/ui_graph.c`)
Clasificación sin eliminar páginas ni parámetros:
1. EDIT 1 (KIT): MORPH, TUNE, TONE, DECAY (P_E0..P_E3) + gráfico de kit.
2. EDIT 2 (KIT 2): NOISE, FM ENV, FOLD, DRIVE (P_E4..P_E7).
3. KIT 3: BP y FEEDBK globales (`dx_tone`), tiras de 16 segmentos con valores 0..15; firma `GR_DXIMG` incluye `dx_tone`.
4. X-MOD: RATE, DEPTH, SHAPE, RAND (`dx_mot`); LFO de panel con radio de DEPTH redondeado con mínimo 1 px, banda RAND de altura
   mínima 2 px, cursor animado por RATE y formas SINE/TRI/RAMP/SAW/S&H distinguibles desde el primer paso.
5. TILT: DETUNE, TILT, M.STRT, GLIDE.
6. FILTER: TYPE, CUT, RES, DIST.
7–10. SOUND 1–4: tarjetas de las cuatro capas A/B (MORPH, TUNE, DECAY, NOISE, COLOR, MODE, PM.TYPE, DRIVE, LAYER, FEEDBK, SEND).
11–12. LEVELS / LEVELS 2: niveles de las ocho voces (KICK..HATCL; HATOP, TOM, RIM, BELL).
13. STEREO: IMAGE (P74).
14. VOICE: VOICE, GLIDE, MODE, PRIO.
15. VOICE 2: M.STRT, N.RATE, IMAGE, ALLOC.

## 2. Auditoría de los diez motores

| Motor | Páginas EDIT | Gráfico | DSP / parámetros | Prueba | Resultado |
|---|---|---|---|---|---|
| ANALOG (0) | EDIT 1–2, CHARACTER, MORPH, FILTER, TILT, LEVELS, SYNC, VOICE, VOICE 2 | onda, MORPH 28, TILT 39, FILTER 41, LEVELS 48, SYNCW 51, VOICE 45 | WAVE, DETUNE, MIX, NOISE, CUT, RES, DRIVE, INT, KTR+, TONE | `--selftest fase6`, sweep, `--editaudit` | MORPH dibuja TILT y DETUNE (v3.4.56) |
| PHASE (2) | EDIT 1–2, CHARACTER, MORPH, TILT, FILTER, VOICE, VOICE 2 | onda, MORPH, TILT, FILTER, VOICE | WAVE, WAVE2, DCW, ENV, DETUNE, LINE, SUB, FB, HARM, NOISE | `--selftest fase7`, sweep, `--editaudit` | MORPH dibuja TILT y DETUNE (v3.4.56) |
| LOFI (3) | EDIT 1–2, CHARACTER, RETRIG, TILT, FILTER, VOICE, VOICE 2 | onda, RTRG 50, TILT, FILTER, VOICE | CHIP, WAVE, ALGO, VAR, MOTION, GRIT, BEND, LOOP, BITS+, RATE+ | `--selftest fase7`, sweep | Correcto; sin cambios |
| VOICE (5) | EDIT 1–2, CHARACTER, TILT, FILTER, VOICE, VOICE 2 | onda, TILT, FILTER, VOICE | VOWEL, VOWEL2, TALK, SHIFT, BUZZ, BREATH, Q, RAND, F3+, ARTIC, NASAL | sweep + control_map | Correcto; sin cambios |
| WHEEL (7) | EDIT 1–2, CHARACTER, TILT, FILTER, VOICE, VOICE 2 | onda, TILT, FILTER, VOICE | REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTOR, LEAK, ROTOR+, P.DCY | `--selftest fase7`, sweep | Correcto; sin cambios |
| DRUM-X (10) | 15 páginas (arriba) | DXSND/DXIMG, TILT, FILTER, LEVELS, VOICE | P_E0..P_E7, dx_tone, dx_mot, SOUND cards, P_LN0..7, P_74, voz | `--selftest fase8`, `--selftest fase7`, `--editpages`, sweep | KIT 3 y X-MOD mejorados; 15 páginas conservadas |
| NOISE (11) | EDIT 1–2, CHARACTER, TILT, FILTER, VOICE, VOICE 2 | onda, TILT, FILTER, VOICE | MODE, COLOR, FREQ, PEAK, TRK, DENSE, DRIFT, CRUSH, BAND, EVOL, HPF | `--selftest fase7`, sweep, `--editaudit` | CHARACTER/HPF lee P_XCH en el gráfico (v3.4.56) |
| FM6 (12) | EDIT 1–2, CHARACTER, OPERATOR, OP ENV, OPERATOR 2, TILT, FILTER, VOICE, VOICE 2 | onda, FMOP 23, FMENV 25, FMOP2 24, TILT, FILTER, VOICE | ALG, FB, MOD, RATIO, MEG, VMOD, DETUNE, SLOT, TONE, FOLD; tarjetas de operador | sweep + control_map, `--editaudit` | EDIT 1/2: barra por tarjeta (v3.4.56); motor 1 retirado sigue reservado |
| WTABLE (14) | EDIT 1–2, CHARACTER, TILT, FILTER, PHASE, VOICE, VOICE 2 | onda, MORPH, TILT, FILTER, WTPHASE 43, VOICE | MORPH, DETUNE, UNI, SUB, CUT, RES, DRIVE, HARM, WARP, POSMOD, FOLD | `--selftest fase8`, sweep | Renovadas 1–3 y precisión Q8 POSMOD |
| ADDTV (15) | EDIT 1–2, CHARACTER, TILT, FILTER, DRAW, DRAW 2, VOICE, VOICE 2 | onda, DRAW 42, TILT, FILTER, VOICE | SPECTR, TILT, DECAY, STRETCH, CUT, RES, DRIVE, SUB, EVOLVE, RULE, H1..H8 | `--addtv`, `--selftest fase8`, sweep | DRAW/DRAW 2 mejorados; fase viva probada |

Notas de auditoría:
- Ningún motor cambió su DSP salvo WTABLE (`eng_wavetable.c`: precisión Q8 de POSMOD/`wt_pos`/`wt_preview` y suma sin `>>8`), con la misma
  escala máxima de morph. Los demás cambios son de interfaz/gráfico y firmas de caché de panel.
- FM-1 física no está disponible: pantalla/audio/batería/regresión física no se verifican aquí. El target AC791N/WASM se mide en CI.
- Los gráficos de todas las páginas se recorren con el sweep de píxeles y `control_map_test` (10 motores × sus páginas en cada estado
  computado); `ui_render --editpages` cubre las 15 páginas de DRUM-X y las páginas EDIT de los 10 motores.

## 3. Matriz motor / página / mando / parámetro DSP / gráfico / prueba

Parámetros entre paréntesis: `Pnn min..max def`. El gráfico 0 es el gráfico de página del motor (onda/kit/tarjetas); el resto usa el
nombre del enum `GR_*`.


### ANALOG (0)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | WAVE(P119 0..10 def0), DETUNE(P120 0..127 def10), MIX(P121 0..127 def64), NOISE(P122 0..127 def0) | `--selftest fase6`; sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | CUT(P123 0..127 def90), RES(P124 0..127 def30), DRIVE(P125 0..127 def0), INT(P126 -24..24 def0) | `--selftest fase6`; sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | KTR+(P73 0..127 def127), TONE(P75 0..127 def127) | `--selftest fase6`; sweep |
| MORPH | MORPH | MORPH(P71 0..127 def0), WAVE(P119 0..10 def0), TILT(P117 -64..63 def0), DETUNE(P44 0..127 def40) | `--selftest fase6`; sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P123 0..127 def90), RES(P124 0..127 def30), DRIVE(P125 0..127 def0) | `--selftest fase6`; sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--selftest fase6`; sweep |
| LEVELS | LEVELS | SYNC(P83 0..127 def127), SUB(P84 0..127 def127), CLAP(P85 0..127 def127), HATCL(P86 0..127 def127) | `--selftest fase6`; sweep |
| SYNC | SYNCW | SYNC(P83 0..127 def127), SUB(P84 0..127 def127) | `--selftest fase6`; sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--selftest fase6`; sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--selftest fase6`; sweep |

### PHASE (2)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | WAVE(P119 0..9 def0), WAVE2(P120 0..10 def0), DCW(P121 0..127 def60), ENV(P122 0..127 def64) | `--selftest fase7`; sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | DETUNE(P123 0..127 def0), LINE(P124 0..2 def0), SUB(P125 0..127 def0), FB(P126 0..127 def0) | `--selftest fase7`; sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | HARM(P73 0..127 def127), NOISE(P75 0..127 def127) | `--selftest fase7`; sweep |
| MORPH | MORPH | MORPH(P71 0..127 def0), WAVE(P119 0..9 def0), TILT(P117 -64..63 def0), DETUNE(P44 0..127 def40) | `--selftest fase7`; sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--selftest fase7`; sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `--selftest fase7`; sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--selftest fase7`; sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--selftest fase7`; sweep |

### LOFI (3)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | CHIP(P119 0..4 def0), WAVE(P120 0..7 def0), ALGO(P121 0..127 def64), VAR(P122 0..127 def0) | `--selftest fase7`; sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | MOTION(P123 0..127 def64), GRIT(P124 0..127 def0), BEND(P125 0..127 def0), LOOP(P126 0..127 def0) | `--selftest fase7`; sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | BITS+(P73 0..127 def127), RATE+(P75 0..127 def127) | `--selftest fase7`; sweep |
| RETRIG | RTRG | T.CLK(P61 0..1 def0) | `--selftest fase7`; sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--selftest fase7`; sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `--selftest fase7`; sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--selftest fase7`; sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--selftest fase7`; sweep |

### VOICE (5)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | VOWEL(P119 0..127 def0), VOWEL2(P120 0..127 def64), TALK(P121 0..127 def0), SHIFT(P122 -12..12 def0) | sweep + control_map |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | BUZZ(P123 0..127 def64), BREATH(P124 0..127 def10), Q(P125 0..127 def64), RAND(P126 0..127 def0) | sweep + control_map |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | F3+(P73 0..127 def127), ARTIC(P75 0..127 def127), NASAL(P71 0..127 def0) | sweep + control_map |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | sweep + control_map |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | sweep + control_map |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | sweep + control_map |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | sweep + control_map |

### WHEEL (7)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | REG(P119 0..15 def4), SUB(P120 -8..8 def0), BODY(P121 -8..8 def0), TOP(P122 -8..8 def0) | `--selftest fase7`; sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | PERC(P123 0..6 def0), CLICK(P124 0..127 def40), DRIVE(P125 0..127 def0), ROTOR(P126 0..2 def1) | `--selftest fase7`; sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | LEAK(P73 0..127 def127), ROTOR+(P75 0..127 def127), P.DCY(P71 0..127 def0) | `--selftest fase7`; sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--selftest fase7`; sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `--selftest fase7`; sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--selftest fase7`; sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--selftest fase7`; sweep |

### DRUM-X (10)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | MORPH(P119 0..127 def64), TUNE(P120 0..127 def64), TONE(P121 0..127 def64), DECAY(P122 0..127 def64) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | NOISE(P123 0..127 def64), FM ENV(P124 0..127 def0), FOLD(P125 0..127 def0), DRIVE(P126 0..127 def0) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| KIT 3 | DXIMG (KIT 3 / STEREO / X-MOD) | custom cards | `--selftest fase8` (`test_fase8`); sweep |
| X-MOD | DXSND/flujo DRUM | custom cards | `--selftest fase8` (`test_fase8`); sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| SOUND | DXSND/flujo DRUM | custom cards | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| SOUND 2 | DXSND/flujo DRUM | custom cards | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| SOUND 3 | DXSND/flujo DRUM | custom cards | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| SOUND 4 | DXSND/flujo DRUM | custom cards | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| LEVELS | LEVELS | KICK(P83 0..127 def127), SNARE(P84 0..127 def127), CLAP(P85 0..127 def127), HATCL(P86 0..127 def127) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| LEVELS 2 | LEVELS | HATOP(P87 0..127 def127), TOM(P88 0..127 def127), RIM(P89 0..127 def127), BELL(P90 0..127 def127) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| STEREO | DXIMG (KIT 3 / STEREO / X-MOD) | IMAGE(P74 0..127 def0) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `build/t5/ui_render --editpages` (15 páginas) + sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), IMAGE(P74 0..127 def0), ALLOC(P43 0..1 def0) | `build/t5/ui_render --editpages` (15 páginas) + sweep |

### NOISE (11)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | MODE(P119 0..4 def0), COLOR(P120 0..127 def64), FREQ(P121 0..127 def80), PEAK(P122 0..127 def30) | `--selftest fase7`; sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | TRK(P123 0..127 def64), DENSE(P124 0..127 def0), DRIFT(P125 0..127 def0), CRUSH(P126 0..127 def0) | `--selftest fase7`; sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | BAND(P73 0..127 def127), EVOL(P75 0..127 def127), HPF(P71 0..127 def0) | `--selftest fase7`; sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--selftest fase7`; sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `--selftest fase7`; sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--selftest fase7`; sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--selftest fase7`; sweep |

### FM6 (12)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | ALG(P119 0..32 def0), FB(P120 -7..7 def0), MOD(P121 -64..63 def0), RATIO(P122 -16..16 def0) | sweep + control_map |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | MEG(P123 -64..63 def0), VMOD(P124 -7..7 def0), DETUNE(P125 0..127 def0), SLOT(P126 0..40 def0) | sweep + control_map |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | TONE(P73 0..127 def127), FOLD(P75 0..127 def127) | sweep + control_map |
| OPERATOR | FMOP (cards operador) | custom cards | sweep + control_map |
| OP ENV | FMENV | custom cards | sweep + control_map |
| OPERATOR 2 | FMOP2 | custom cards | sweep + control_map |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | sweep + control_map |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | sweep + control_map |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | sweep + control_map |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | sweep + control_map |

### WTABLE (14)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | MORPH(P119 0..127 def0), DETUNE(P120 0..127 def20), UNI(P121 0..1 def1), SUB(P122 0..127 def0) | `--selftest fase8` (`test_fase8`); sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | CUT(P123 0..127 def110), RES(P124 0..127 def8), DRIVE(P125 0..127 def0), HARM(P126 0..127 def64) | `--selftest fase8` (`test_fase8`); sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | WARP(P73 0..127 def127), POSMOD(P75 0..127 def127), FOLD(P71 0..127 def0) | `--selftest fase8` (`test_fase8`); sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--selftest fase8` (`test_fase8`); sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `--selftest fase8` (`test_fase8`); sweep |
| PHASE | WTPHASE (modo fase) | MODE(P61 0..3 def0) | `--selftest fase8` (`test_fase8`); sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--selftest fase8` (`test_fase8`); sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--selftest fase8` (`test_fase8`); sweep |

### ADDTV (15)

| Página | Gráfico | Mandos y parámetros DSP | Prueba asociada |
|---|---|---|---|
| EDIT 1 | onda del motor (GR_NONE: gráfico de página) | SPECTR(P119 0..127 def0), TILT(P120 0..127 def64), DECAY(P121 0..127 def0), STRETCH(P122 0..127 def0) | `--addtv` (fase viva/decay); sweep |
| EDIT 2 | onda del motor (GR_NONE: gráfico de página) | CUT(P123 0..127 def110), RES(P124 0..127 def8), DRIVE(P125 0..127 def0), SUB(P126 0..127 def0) | `--addtv` (fase viva/decay); sweep |
| CHARACTER | onda del motor (GR_NONE: gráfico de página) | EVOLVE(P73 0..127 def127), RULE(P75 0..127 def127) | `--addtv` (fase viva/decay); sweep |
| TILT | TILT | DETUNE(P44 0..127 def40), TILT(P117 -64..63 def0), M.STRT(P115 0..127 def0), GLIDE(P38 0..127 def0) | `--addtv` (fase viva/decay); sweep |
| FILTER | FILTER | TYPE(P112 0..7 def0), CUT(P113 0..127 def127), RES(P114 0..127 def0), DIST(P33 0..127 def0) | `--addtv` (fase viva/decay); sweep |
| DRAW | DRAW armónicos 1..8 | H1(P83 0..127 def127), H2(P84 0..127 def127), H3(P85 0..127 def127), H4(P86 0..127 def127) | `--addtv` + `--selftest fase8`; sweep |
| DRAW 2 | DRAW armónicos 1..8 | H5(P87 0..127 def127), H6(P88 0..127 def127), H7(P89 0..127 def127), H8(P90 0..127 def127) | `--addtv` + `--selftest fase8`; sweep |
| VOICE | VOICE (glide/asignación) | VOICE(P37 0..3 def0), GLIDE(P38 0..127 def0), MODE(P41 0..1 def0), PRIO(P42 0..2 def0) | `--addtv` (fase viva/decay); sweep |
| VOICE 2 | VOICE (glide/asignación) | M.STRT(P115 0..127 def0), N.RATE(P116 0..5 def5), VEL(P74 0..127 def0), ALLOC(P43 0..1 def0) | `--addtv` (fase viva/decay); sweep |


## 3. Auditoría conductual EDIT de los diez motores (v3.4.56, 2026-12-18)

Prueba nueva `tests/ui_render.c --editaudit` (también en `tests/run_tests.sh`): recorre todas las páginas
`FAM_EDIT` visibles de los diez motores activos (0, 2, 3, 5, 7, 10, 11, 12, 14, 15), incluidos los controles
de páginas no rediseñadas, y para cada mando con descriptor mueve el valor a mínimo/medio/máximo (o al rango
físico con `F_PCTINV`) comparando el hash de la región panel/gráfico aislado de las tarjetas. Un mando cuyos
tres valores no cambian el panel se reporta como `FAIL`. Clase: `[HOST]` x86-64 (mide píxeles dibujados, no
audio ni la FM-1 física).

**Resultado inicial**: 89 páginas EDIT y 295 mandos auditados, **11 sin respuesta** en 4 motores/páginas:
- ANALOG MORPH: TILT, DETUNE (2).
- PHASE MORPH: TILT, DETUNE (2).
- NOISE CHARACTER: HPF (1). El gráfico leía `xamt(t->p, 2)` (`P_X2`) mientras el slot 3 de CHARACTER
  escribe `P_XCH` (`P_MORPH`), que es el que ya lee el DSP de NOISE; ahora el gráfico lee `P_XCH`.
- FM6 EDIT 1: MOD, RATIO (2); EDIT 2: MEG, VMOD, DETUNE, SLOT (4). El mapa de algoritmo solo resaltaba
  operadores mientras `ui.hot_t` estaba activo y no dibujaba el valor de esos mandos; ahora EDIT 1/2
  dibujan una barra por tarjeta debajo del mapa (misma columna que su tarjeta). SLOT sigue recargando el
  patch por `fm6_poll` en el bucle principal.

**Correcciones de gráfico** (solo `firmware/src/ui_graph.c`; sin tocar DSP, parámetros, presets ni páginas):
- `graph_morph`: dos rieles con marca para TILT (`P_HARM`, bipolar centrado) y DETUNE (`P_DETUNE`, 0..127)
  debajo del recorrido de MORPH, visibles en ANALOG y PHASE.
- `graph_noise_tail`: HPF de CHARACTER lee `P_XCH`.
- `graph_fm6`: barras de valor por tarjeta en EDIT 1 (`P_E0..P_E3`) y EDIT 2 (`P_E4..P_E7`).

**Resultado final**: `ui_render --editaudit` → `editaudit: 89 paginas EDIT, 295 mandos en 10 motores, 0 sin respuesta`
(EXIT 0, compilado con `-O1` y `-O0`); `--fase6`, `--selftest fase7`, `--selftest fase8` en verde; revisión
visual de ANALOG MORPH, PHASE MORPH, NOISE CHAR y FM6 EDIT 1/2 en frames `--editpages` (marcas y barras
dentro del panel, sin solapes). El barrido completo `ui_render` en host local dio 231 pantallas x 27 paletas,
0 hallazgos de lint, 0 tintas sobre su color, 0 píxeles GREY/MONO fuera de eje y 0 de 4 492 525 mediciones de
alineación fuera por 1 px; en CI el barrido dibuja 231 pantallas y la línea de base de píxeles se adoptó del
runner (run 50380894135: 341 frames cambiados de 7537, 0 perdidos, 0 nuevos). Recursos del ELF AC791N de CI
(commit c1f0e4ee): imagen 580 496 B, XIP libre 3 810 B, `graph (the pages)` 116 796/117 000 B (204 B libres),
`core` 59 336/60 400 B, RAM 89 376/98 304 B; snapshot XIP actualizado y aceptado bajo el ideal (286 B) con
motivo v3.4.56. No se verificó en la FM-1 física (no disponible; no se flasheó).

## 4. Estado de publicación

- v3.4.53: release, instalador, emulador y sitio publicados; `release package` (run 50306616138) y `host tests` (50306616288) en verde;
  `coherence_check.py` y `site_check.py` ok.
- v3.4.54: cambios de FASE 8; se publica con `tools/ship.py` tras CI (host, coherence, target build, release package) y rebase de píxeles
  si corresponde. Presupuestos AC791N vigilados en `.github/workflows/target.yml` (`engines`, `ui`, `graph`).

