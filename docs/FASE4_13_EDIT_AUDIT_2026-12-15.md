# FASE 3/3 (punto 4) — Auditoría EDIT de FM6, VOICE, DRUM-X y WTABLE (v3.4.37, 2026-12-15)

Alcance: páginas EDIT de FM6, VOICE, DRUM-X y WTABLE contra su DSP real, y renovación de los gráficos
genéricos, estáticos o sin respuesta. WHEEL/PHASE ya se renovaron en v3.4.36 (`FASE4_12`). No se tocaron
presets, proyectos, audio ni formatos.

## Auditoría antes del cambio (página por página)

| Motor | Página (id) | Dibujo previo | ¿Responde a su DSP? | Problema |
|---|---|---|---|---|
| VOICE | VOWL 1/7 (`P_E0`) | 3 torres fijas + línea entre cimas | Parcial: altura por BUZZ/BREATH/Q, anchos; usa `P_E7` (RAND) como mezcla VOWEL→VOWL2 | Ignora TALK, SHIFT, F3+, ARTIC, NASAL; VOWEL2 sin efecto real; 3 picos en vez de 4 resonadores |
| VOICE | TONE 2/7 (`P_E4`) | idéntico a VOWL | igual | RAND en el sitio equivocado, Q sin ancho real |
| VOICE | CHAR 3/7 (`P_X0`) | idéntico a VOWL | casi nada | F3+/ARTIC/NASAL no mueven el gráfico |
| WTABLE | TABLE 1/6 (`P_E0`) | `wt_preview(MORPH)` + tira de 8 frames | Sí solo a MORPH | Correcto en su página; sin ondas por página |
| WTABLE | TONE 2/6 (`P_E4`) | mismo `wt_preview` y tira | No: ignora CUT/RES/DRIVE/HARM | Página genérica |
| WTABLE | CHAR 3/6 (`P_X0`) | mismo `wt_preview` y tira | No: ignora WARP/POSMOD/FOLD y `P_LRTRG` | Página genérica |
| FM6 | OPS 1/10 (`P_E0`) | chart de algoritmo | Sí a ALG/FB/MOD/RATIO (hot/resaltado); sin niveles por operador | Faltaba lectura de FP_OL |
| FM6 | PATCH 2/10 (`P_E4`) | mismo chart | Sí a MEG/VMOD/DETUNE/SLOT por resaltado/cabecera | Sin niveles; comparte chart con OPS |
| FM6 | CHAR 3/10 (`P_X0`) | mismo chart | No: TONE/FOLD no se dibujaban | Página genérica |
| DRUM-X | KIT 1/15 (`P_E0`) | ribbon MORPH + 8 pads, onda fija por lane | No a TUNE/TONE/DECAY ni al patch `dx_kit` | Ondas estáticas |
| DRUM-X | KIT 2/15 (`P_E4`) | idéntico a KIT 1 | No a NOISE/FM ENV/FOLD/DRIVE | Idéntico |
| DRUM-X | SOUND 1..4 (`P_E0..` SOUND) | pads con lane resaltado | Solo resaltado; onda fija | Sin relación con PITCH/PMOD/DECAY/NOISE/COLOR/modo |

## Qué se dibuja ahora

- **VOICE** (`graph_voice`, `voice_env` en `ui_graph.c`): espectro de los 4 resonadores que afina
  `formant_show()` (F1..F4) como suma de picos sobre `gw_plot`; cuerpo relleno y cresta. VOWEL sólido,
  VOWEL2 fantasma; TALK controla la intensidad del fantasma (transición); SHIFT escala las frecuencias
  (±12 semitonos); F3+ mueve F3 (×1..2); NASAL sube F2 (hasta +50 %); Q estrecha y realza; BUZZ/BREATH
  altura; BREATH/ARTIC granos; RAND lleva el fantasma hacia la vocal aleatoria determinista del track;
  VOWEL/VOWEL2 mueven los picos. Las tres páginas usan el mismo código ligado a todos sus parámetros.
- **WTABLE** (`graph_wtable`, `wt_chr_samp`, `wt_tone_samp`): rama por página. TABLE: tabla real y tira de
  frames (sin cambios de sentido). TONE: respuesta paso-bajo de dos polos en `CUT`, bulto de `RES`, tilt de
  `HARM`, `DRIVE` con saturación y fantasma del filtro sin procesar. CHAR: ciclo real con `WARP` en sus cuatro
  modos de `P_LRTRG`, `POSMOD` como fantasma en la posición recorrida y `FOLD` con la misma ley
  `softclip((v*(4096+fold*24))>>12)` del motor.
- **FM6** (`graph_fm6`, `graph_fm6_char`): OPS y PATCH mantienen el chart de algoritmo, ahora con barra de
  nivel por operador (`FP_OL`, 2 px dentro del bisel). CHAR dibuja una senoide de prueba por la cadena real
  de `fm6_render` (TONE `soft_knee` + FOLD `softclip`), con fantasma de la senoide sin procesar.
  Límite: OPS y PATCH comparten chart (PATCH responde por resaltado de MEG/VMOD y cabecera DETUNE/SLOT);
  no se dibujan las seis envolventes a la vez (siguen en OP ENV con `graph_fm6env`).
- **DRUM-X** (`gw_drum_wave` en `ui_being.c`): la onda de cada pad lee `dx_kit` (PITCH, DECAY, NOISE,
  COLOR y modo `mode&3`) mezclado A→B por MORPH y los macros del track: TUNE, TONE (shelf), DECAY, NOISE,
  FM ENV, FOLD y DRIVE (clip suave); el clap conserva sus ráfagas y en SOUND pages el lane elegido queda
  resaltado. Límite honesto: es una síntesis ilustrativa del comportamiento del lane (no una captura de
  audio); no reproduce el modelo SNARE/CLAP ni el filtro exacto.
- **Primitiva compartida** `gw_plot` en `gfx.c` (módulo `ui (the rest)`): dibuja cuerpo + cresta + fantasma
  y evita repetir el bucle en cada página. El margen del módulo se declara/ajusta si el gate lo pide.

## Estado de gates (medido en CI)

Run target 49568638390 (commit `dabd0fff`, rama `edit-audit`, PR 112): `ok -- every window keeps its
expansion reserve and every module its XIP cap`.

- `graph (the pages)` 116 796 / 117 000 B (+204 libres) — el código de VOICE y WTABLE pasó a `ui.c`
  (módulo `ui (the rest)`) y `gw_plot` a `gfx.c`; `graph` creció +4 B netos sobre v3.4.36.
- `ui (the rest)` 132 784 / 132 800 B (+16 libres), crecimiento +194 dentro del `--allow-growth 210`
  ya declarado. Ningún cap se movió y no hizo falta cambiar `target.yml`.
- XIP 579 924 / 585 728, RAM .data+.bss 91 596 / 98 304, POOL 311 200 / 320 512, LOWBUF 31 128 /
  32 768, RAMTEXT 3 940 / 10 416, NOINIT 15 696 / 15 696; snapshot XIP actualizado con ese ELF.
- Host x86 CI (run 49572489311, runner `ubuntu-24.04`): sweep completo 231 pantallas x 27 paletas con
  **0 hallazgos de lint**, 4 502 652 medidas de alineación con 0 fuera de 1 px, 0 tintas sobre su
  propio color, 0 píxeles GREY/MONO fuera de gris/neutro. Baseline de píxeles re-baseado del runner:
  7 537 cuadros, 415 líneas cambiadas (VOICE/WTABLE/FM6/DRUM-X y sus paletas), `ui_baseline.py
  verify` ok. Renders `--editpages` revisados a ojo en HOST local; la suite local completa no se
  ejecutó porque falta el toolchain AC791N/JieLi en esta máquina.
