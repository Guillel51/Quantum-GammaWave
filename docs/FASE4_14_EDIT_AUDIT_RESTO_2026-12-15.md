# FASE 3/3 (punto 4) — Auditoría EDIT de LOFI, NOISE y ADDITIVE (v3.4.38, 2026-12-15)

Alcance: resto de motores activos EDIT (LOFI, NOISE, ADDITIVE) y páginas compartidas (TILT, FILTER, VOICE,
VOICE 2, LEVELS, SYNC, RETRIG), comparados contra su DSP real. FM6/VOICE/DRUM-X/WTABLE se auditaron en
v3.4.37 (`FASE4_13`). DIGITAL/FM4 está retirado (`FELUCCA_FM4=0`); no se construye ni aparece. No se tocaron
presets, proyectos, audio, formatos ni caps.

## Auditoría página por página (antes del cambio)

| Motor | Página | Dibujo previo | ¿Responde a su DSP? | Problema |
|---|---|---|---|---|
| ADDITIVE | PARTIAL 1/9 (`P_E0`) | espectro log (towers) + perfil 0.8 s + TILT + eje | Sí: `ad_motion`/`ag_spec` (EVOLVE, RULE, SPECTR, TILT, DECAY, STRETCH) | Ninguno |
| ADDITIVE | TONE 2/9 (`P_E4`) | espectro en eje del filtro + respuesta 2 polos `flt_mag` + DRIVE/SUB | Sí: CUT/RES/DRIVE/SUB/HARM | Ninguno |
| ADDITIVE | CHAR 3/9 (`P_X0`) | camino EVOLVE, RULE, 8 niveles DRAW | Sí: EVOLVE/RULE/DRAW | Ninguno |
| ADDITIVE | DRAW 6/9 (`P_LN0..3`) | `graph_card_bars` (respaldo EDIT) | Solo el valor en las 4 tarjetas; sin DSP detrás | Genérico: 4 barras de nivel sin perfil/espectro; H1..H4 |
| ADDITIVE | DRAW 2 7/9 (`P_LN4..7`) | `graph_card_bars` | Solo el valor en las 4 tarjetas | Genérico e idéntico a DRAW; H5..H8 |
| ADDITIVE | TILT/FILTER/VOICE/VOICE2 | compartidos `graph_tilt/filter/glide` | Sí (parámetros reales de track/voice) | Ninguno |
| LOFI | CHIP 1/8 (`P_E0`) | `graph_lofi`: chip, WAVE, DUTY, CRUSH, T.CLK, traza viva | Sí: CHIP/WAVE/ALGO/VAR/traza de audio; DUTY/CRUSH/T.CLK | Ninguno (WAVE/ALGO se leen en cabecera y traza viva) |
| LOFI | TONE 2/8 (`P_E4`) | `graph_lofi_tone`: MOTN, VIB, BEND, MASK | Sí: `lofi_mto` y las cuatro perillas | Ninguno |
| LOFI | CHAR 3/8 (`P_X0`) | `graph_lofi_chr`: BITS+ / RATE+ | Sí: xamt 0/1 | Ninguno |
| LOFI | RETRIG 4/8 (`P_LRTRG`) | `tech_retrig`: rampas NOTE/FREE, badge y 4 celdas | Sí: P_LRTRG (byte de `lofi_note_on`) | Ninguno |
| LOFI | TILT/FILTER/VOICE/VOICE2 | compartidos | Sí | Ninguno |
| NOISE | SRC 1/7 (`P_E0`) | `graph_noise`: 3 bandas (fuente, COLR, SVF) | Parcial: COLOR, FREQ, PEAK, DENSE y semilla de MODE; MODE cambia el patrón por hash, no dibuja tipo de fuente | No genérico; limite conocido: fuente estilizada |
| NOISE | MOVE 2/7 (`P_E5`) | `graph_noise_tail`: bloques retenidos, DRIFT, CRUSH | DENSE, DRIFT, CRUSH; TRK (`P_E4`) está en tarjeta y no se dibuja | Parcial: TRK sin marca (afecta corte por nota, no el tiempo) |
| NOISE | CHAR 3/7 (`P_X0`) | `graph_noise_tail`: barras con BAND, HPF, EVOL | Sí: BAND/EVOL/HPF | Ninguno |
| NOISE | TILT/FILTER/VOICE/VOICE2 | compartidos | Sí | Ninguno |
| DRUM-X | KIT 3 (`GR_DXIMG`) | `graph_colony` (pads) | No dibuja BP/FEEDBK de KIT 3 | Limitación conocida (ver abajo) |
| DRUM-X | X-MOD (`GR_DXSND`) | `graph_colony` + cinta MORPH | No dibuja RATE/DEPTH/SHAPE/RAND | Limitación conocida (ver abajo) |
| DRUM-X | STEREO (`GR_DXIMG`) | `graph_dximg` | Sí: P_DXIMG y `dx_img_k` (DRV/DIST/FILTER) | Ninguno |
| Compartidas | TILT / FILTER / VOICE / VOICE2 / LEVELS / SYNC | `graph_tilt`, `filter`, `glide`, `levels`, `sync` | Sí, ligadas a sus parámetros DSP | Ninguno |

## Qué cambia ahora

- **ADDITIVE > DRAW y DRAW 2** (`ag_page_draw` en `ui_graph.c`, entrada `GR_DRAW` en `GR_TAB`): cuatro torres 3-D
  con el nivel de cada armónico (`P_LN0..P_LN7`), su etiqueta H1..H4 / H5..H8 y su valor; una marca accent sobre
  cada torre es el parcial que el perfil/TILT/DECAY/EVOLVE/RULE deja en la suma (`ag_spec`, la misma ley del
  DSP), y una torre gris indica que el perfil lo deja mudo. Las dos páginas comparten dibujo y se diferencian
  por página y armónicos. Antes caían en `graph_card_bars` (genérico).
- Se retiró `graph_card_bars`: ninguna página EDIT activa lo usaba ya (verificado: los 149 cuadros de
  `--editpages` son idénticos byte a byte antes y después de quitarlo en HOST x86); el respaldo de EDIT queda
  en `graph_scope`. Esto libera bytes reales de `graph (the pages)` para el dibujo nuevo sin mover el cap.

## Límites que quedan documentados (sin cambio en esta fase)

- NOISE SRC: MODE cambia el patrón por la semilla de hash (responde al control), pero la fila superior es una
  fuente estilizada, no una onda literal de ANLG/DUST/LFSR/META/RING. MOVE: TRK (`P_E4`) es seguimiento de
  corte por nota y no tiene eje de tiempo en la página; las otras tres perillas sí se dibujan. CHAR: completo.
- DRUM-X KIT 3 y X-MOD siguen usando `graph_colony` (pads y cinta MORPH); BP/FEEDBK y RATE/DEPTH/SHAPE/RAND
  están en las tarjetas y en el DSP, pero no tienen dibujo propio. Se separan de esta entrada para no forzar el
  cap de `graph (the pages)` (250 B libres tras este cambio).

## Medición

- Target build CI run 49584521162 (commit 7b82413e, ELF de CI):
  `graph (the pages)` 116 750 / 117 000 (+250 libres), `ui (the rest)` 132 746 / 132 800 (+54), XIP
  579 860 / 585 728, RAM .data+.bss 91 596 / 98 304, POOL 311 200 / 320 512, LOWBUF 31 128 / 32 768,
  RAMTEXT 3 940 / 5 988, NOINIT 15 696 / 15 696; margin gate 0 fallos; sin mover caps.
- `tests/xip_snapshot.json` actualizado con el ELF de CI (xip_gate --update).
- Píxeles: baseline del runner ubuntu-24.04 (ver `tests/ui_pixels.meta.json`).
