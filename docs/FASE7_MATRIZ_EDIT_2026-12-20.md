# FASE 7/9 — matriz EDIT y límites de recursos (2026-12-20)

## Medición base

El árbol está en v3.5.2. El build AC791N del commit `3d606927` (run 50580676625) da:

| Ventana | Usado | Tope | Libre |
|---|---:|---:|---:|
| Imagen XIP | 579 540 | 584 306 | 4 766 |
| `graph (the pages)` | 116 968 | 117 000 | **32** |
| `ui (the rest)` | 132 636 | 132 800 | 164 |

La auditoría EDIT del host recorre **89 páginas y 295 mandos en 10 motores**: **0 sin respuesta**.
La página WTABLE PHASE ya tiene dibujo propio (`tech_wtphase`); su coste dejó `graph` en 32 B.

## Matriz por motor

| Motor | Páginas EDIT principales | Gráfico / cuerpo | Estado | Nota de esta fase |
|---|---|---|---|---|
| ANALOG | EDIT 1-2, CHARACTER, FILTER, MORPH, SYNC, TILT | `graph_filter`, `graph_morph`, `graph_sync` | Completo | Figuras ligadas a CUT/RES/DRIVE/SYNC; sin hueco |
| FM6 | EDIT 1-2, CHARACTER, OPERATOR, OPERATOR 2, OP ENV, 4× ENV, OP LEVEL | `graph_fm6`, `graph_fmop*`, `graph_adsr` | Completo | Algoritmo y 4 operadores ya dibujados |
| PHASE | EDIT 1-2, CHARACTER, PHASE/LINE/CHAR | `graph_phase` | Completo | Línea, fantasma, SUB y CHAR con leyes del DSP |
| WHEEL | EDIT 1-2, BARS, TONE, CHAR | `wh_page_bars`, `wh_page_tone`, `wh_page_char` | Completo | Drawbars con `ag_col`, rotor y envolvente |
| VOICE | VOICE, VOICE 2, CHARACTER, VOWEL | `graph_glide`, `graph_voice` | VOICE 2 mínimo | VOICE y formantes completos; VOICE 2 perdió sus placas al pagar PHASE |
| LOFI | EDIT 1-2, TONE, CHAR, RETRIG | `graph_lofi_tone`, `tech_retrig` | Completo | NOTE/FREE conserva su pill; WTABLE ya no lo usa |
| DRUM-X | SOUND 1-4, KIT 3, X-MOD, STEREO, LEVELS | `graph_dxsnd`, `graph_dximg` | Completo | KIT 3 y X-MOD tienen figuras propias |
| NOISE | SRC, MOVE, CHAR | `graph_noise`, `graph_noise_tail` | MOVE plano | El ancho de CRUSH ya no desborda; el cuerpo 3D no cabe en 32 B |
| WTABLE | TABLE, TONE, CHARACTER, PHASE | `graph_wtable`, `tech_wtphase` | Completo | PHASE estrena ciclo por modo y eje |
| ADDTV | EDIT 1-2, DRAW, DRAW 2, TONE, CHAR | `ag_page_draw`, `ag_page_tone`, `ag_page_char` | Referencia 3D | Torres de `ag_col` son el patrón de profundidad |

## Oportunidades identificadas y su coste

| Oportunidad | Dónde | Coste mínimo estimado | Estado |
|---|---|---:|---|
| Devolver cuerpos 3D y etiquetas a VOICE 2 | `graph_glide` | +140 B en `graph` | Bloqueado por 32 B |
| Torres 3D en NOISE MOVE y CHAR | `graph_noise_tail` | +120 B | Bloqueado |
| Variantes con relieve KNEE/HOLD/X2 | `tech_wtphase` | +80 B | Bloqueado |
| Partículas de ANALOG CHAR | `graph_analog_chr` | +160 B | Bloqueado |
| Rotor con estela y volumen | `wh_page_bars` | +100 B | Bloqueado |

No se movió ningún cap, piso ni umbral. Las cifras son del compilador AC791N del run citado, no de host.

## Pruebas de esta fase

- HOST: `tests/ui_test.c` completo, `ui: all passed` (EXIT 0).
- HOST: `ui_render --editaudit`, 89 páginas / 295 mandos / 0 sin respuesta.
- CI AC791N: target build verde en `3d606927`; `graph` 116 968 / 117 000.
- Baseline de píxeles: 365 de 7 537 tramas movidas (4,8 %), sellada desde el run 50580730156.
- FM-1 física: **no verificada**. No hay unidad ni toolchain local.

## Conclusión

La fase 7 no puede añadir los dibujos que pide mientras `graph` tenga 32 B. Para entrar necesitan
liberarse 150-300 B reales en ese módulo. Las vías honestas son: mover una función de dibujo a otra
ventana con margen con una llamada exportada, o retirar una figura existente de bajo uso. Ambas
cambian el alcance funcional y necesitan decisión; ninguna se hizo en este turno.
