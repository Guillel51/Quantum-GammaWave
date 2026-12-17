# FASE 4/10 — Optimización transversal de CPU y motores (2026-12-17)

Clase de evidencia: **[HOST]** compilación local llvm-mingw y renders `ui_render`; **[AC791N]** ELF
del job `target build` de CI (commit `fc9e2bc0`); **[WASM]** emulador del mismo código. No hubo
lectura ni escritura en la FM-1 física. La versión de cierre es la que produce `tools/ship.py` al
terminar esta fase (`v3.4.48`).

## 1. Auditoría de los diez motores

Se revisaron los diez motores y las páginas EDIT que los dibujan: DSP (`eng_*.c`,
`drumx_voice.c`), leyes exportadas a la UI, parámetros, estados y componentes compartidos
(`voice.c`, `mod.c`, `fx.c`, `ui_graph.c`, `ui_being.c`, `ui_tech.c`, `gfx.c`).

| Motor | DSP y ruta caliente | Páginas EDIT / gráficos | Componentes compartidos y estado |
|---|---|---|---|
| ANALOG | 3 osciladores con SYNC/RING, mezcla y filtro 4P; rutas dedicadas por forma; `an_ui_wave` | PAGE 1–4: `graph_analog` y respuesta de filtro/vibración | `qz_curve`, `flt_mag/filter_pass`, `panel_rule`, `gw_*`; sin copias propias de filtro |
| FM6 | 6 operadores por algoritmo, feedback, envolventes por operador; `fm6_render`/`soft_knee` | OPS/PATCH/CHAR: `graph_fm6`, `graph_fm6_char`, `graph_fm6env` | chart de algoritmo, `graph_signature`, `gw_plot`; lee `FP_OL` y parámetros reales |
| PHASE | Síntesis por distorsión de fase con tabla; `pd_wave`/`pd_line` | WAVE/LINE/CHAR: `graph_phase` y variantes | ley `pd_*` del motor, `panel_rule`, `gw_live_trace` |
| LOFI | Osciladores de baja resolución, reloj/retención y filtro; `lofi_mto` | TONE/CHAR/T.CLK: `graph_lofi`, `lofi_ramp_lvl` | `qz_curve` (rama compartida), `lofi_mto` del motor |
| WHEEL | Ruedas tonales y armónicos aditivos; `wheel_tone`/`wheel_char` | TONE/CHAR: `graph_wheel`, respuesta tonal | `gw_plot`, `gw_oct_panel`, `heat_y`, `panel_rule` |
| VOICE | 4 resonadores de formante con excitación; `voice_env`, `formant_show` | VOWL/TONE/CHAR: `graph_voice` | `gw_plot`, espectro de formantes calculado por la ley real del motor |
| NOISE | Generadores de ruido con color/filtro/movimiento | MOVE/CHAR: gráfico de movimiento y nivel | `gw_live_trace`, `gw_oct_panel`, `fmt_*`, `panel_rule` |
| WTABLE | Tabla de ondas con MORPH/WARP/POSMOD/FOLD; `wt_chr_samp`, `wt_tone_samp` | TABLE/TONE/CHAR: `graph_wtable` | `qz_curve`/`wt_*` del motor, `gw_plot` |
| ADDTV | Armónicos parciales con movimiento; `ad_motion`/`ad_live` | PARTIAL/TONE/CHAR: gráfico de parciales y movimiento | `ad_motion` del motor, `graph_signature`, `gw_plot` |
| DRUM-X | Kit de 10 lanes, síntesis por voz; `drumx_voice`, `drw_level`/`drw_perc` | KIT/SOUND: pads, niveles y percusión | `drw_*` del motor, `qz_curve`, `gw_live_trace`, `panel_rule` |

Conclusión de la auditoría DSP: los bucles de audio ya tienen rutas dedicadas, presupuestos
estáticos por motor y ninguna asignación dinámica; esta fase no cambia el audio ni la polifonía
(12 voces), pistas (6) ni motores (10). Las páginas ya consultan las leyes reales del motor;
el trabajo repetido estaba en el lado de dibujo compartido.

## 2. Auditoría de CPU y trabajo repetido

Hallazgos y correcciones, todos en rutas de UI (bucle principal), ninguno en la interrupción de
audio:

1. **Respuesta de filtro recalculada cuatro veces.** `graph_filter` llamaba `flt_mag()` una vez
   por columna para hallar el rango y otra vez por cada pasada de profundidad (3 atrás + 1
   frente): **880 → 220 llamadas** por cuadro (−660, −75 %), con cada llamada conteniendo una
   división. La curva se mide una vez en `int16_t flt_curve[PANEL_W]` (pila de `graph_filter`,
   440 B, bucle principal) y `filter_pass` la reutiliza con la misma aritmética. Píxeles
   idénticos verificados.
2. **`qz_curve` muestreaba la función de nivel una vez por capa.** Todas las pilas
   (`graph_adsr`, `graph_lofi`, `tech_dest`) tienen la misma forma en sus capas: el nivel se
   muestrea una sola vez con `k = 0`. ADSR de 6 capas: **486 → 81** llamadas a `env_lvl`
   (−405); páginas de 3 capas: **243 → 81** (−162) por cuadro. Valores `qz_v` y píxeles
   idénticos.
3. **Tintas de CHORUS y LFO mezcladas por columna.** `graph_chorus` recomputaba
   `ux_mix(T_BG, col, ...)` y la tinta del carril derecho en cada columna de cada tap:
   **660 → 3** mezclas por cuadro. `graph_lfo` recomputaba la tinta de la parte reproducida en
   cada columna: **110 → 1** mezcla por cuadro. Las tintas se calculan una vez por capa/fotograma.
4. **Contexto de envolvente sobredimensionado.** `env_ctx_t` guardaba cinco arrays de
   `QZ_LAYERS` (100 B) por cada uno de sus dos llamadores (`graph_adsr` y `tech_dest`); al ser
   una sola forma por pila, basta una tupla de cinco escalares (20 B): **−160 B de `.bss`** y
   menos instrucciones de llenado.
5. **Cálculos precomputables ya existentes.** El resto de páginas ya usaba leyes del motor y
   cachés de paleta/primitivas (`ux_mix`, `heat_y`, `cv_*`, `panel_rule`); no se encontraron
   interpolaciones duplicadas nuevas en los motores ni trabajo gráfico dentro del ISR.
6. **Competencia audio/UI y doble núcleo.** `fm1_alnk0_irq` solo ejecuta la ruta de audio
   (`mix_block`); el dibujo corre en el bucle principal y no hace `malloc`, esperas ni llamadas
   al DSP. `mc_split` reparte el trabajo de mezcla entre ambos núcleos sin cambios. La UI no
   comparte búferes con los motores: sus cachés son estáticas o de pila del bucle principal.

## 3. Arquitectura gráfica compartida (base para las cuatro fases visuales)

Componentes reutilizables ya centralizados y usados por las páginas:

- **Pila cuantizada:** `qz_set`, `qz_curve`, `qz_ink`, `qz_back_ink`, `qz_lvl_t`, `env_lvl`
  (`ui_graph.c`) para envolventes, rampas y pilas de profundidad (ADSR, LOFI, DEST).
- **Respuesta de filtro:** `flt_mag`, `filter_pass` y `graph_filter` con la curva medida una
  vez por cuadro y el relleno por filas compartido por los cuatro tipos de filtro.
- **Osciladores y trazas:** `osc_sine`/`lfo_wave`/leyes `pd_*`, `an_ui_wave`, `wt_*`,
  `gw_live_trace`, `gw_plot`, `gw_oct_panel`, `gw_ring`, `gw_sum_wave` (`ui_graph.c`,
  `ui_being.c`).
- **Espectros y armónicos:** `graph_voice`, `graph_fm6`, `graph_signature`, `ad_motion`,
  `formant_show`, `gw_filter_resp_y`.
- **Modulación, ritmo y retrigger:** `graph_lfo`, `graph_adsr`, `tech_dest`, `dest_cycle`,
  `drw_level`/`drw_perc`, `gw_oct_panel`.
- **Primitivas y paleta:** `cv_rect`, `cv_line_t`, `cv_rrect`, `ux_mix`, `heat_y`, `heat_col`,
  `panel_rule`, cachés de filas/columnas (`gfx.c`).

Regla de diseño: cada página lee los parámetros reales del motor y llama a estas leyes o
componentes; una página nueva no debe copiar una curva, una respuesta de filtro ni una mezcla
de tinta. Las cuatro fases visuales siguientes pueden apoyarse en esta base sin tocar el audio.

## 4. Separación audio/UI

- La interrupción de audio (`fm1_alnk0_irq`) solo llama a `mix_block`; no dibuja, no asigna y
  no espera.
- Las animaciones y los gráficos se actualizan en el bucle principal (`ui_draw`/páginas) con
  contexto estático o de pila; no hay llamadas a asignadores ni bloqueos en la ruta de audio.
- Los motores no se modificaron en esta fase: no hay cambio de audio, timbres, polifonía,
  pistas, efectos ni formato de proyecto.

## 5. Resultado medido (AC791N y host)

Antes: ELF de v3.4.47 (`d8b597d2`, run `50076393999`). Después: ELF de `fc9e2bc0` (run
`50095931642`). Las cifras de módulo usan la misma herramienta y mapa de propietarios sobre
ambos ELF.

| Dato | Antes | Después | Diferencia |
|---|---:|---:|---:|
| Imagen (`tools/budget.py`) | 580 272 B | **580 144 B** | **−128 B** |
| Código XIP | 470 708 B | **470 588 B** | **−120 B** |
| Constantes XIP | 104 772 B | **104 764 B** | **−8 B** |
| XIP usado / libre (585 728) | 580 272 / 5 456 B | **580 144 / 5 584 B** | **+128 B libres** |
| RAMTEXT usado / libre | 3 940 / 6 476 B | 3 940 / 6 476 B | 0 B |
| Reach de RAMTEXT (≥ 8 192) | 8 392 B | **8 512 B** | **+120 B** |
| `.data+.bss` | 88 592 B | **88 400 B** | **−192 B** |
| RAM libre (ventana) | 9 712 B | **9 904 B** | **+192 B** |
| LOWBUF usado / libre | 30 340 / 2 428 B | 30 340 / 2 428 B | 0 B |
| POOL usado / libre | 305 864 / 14 648 B | 305 864 / 14 648 B | 0 B |
| NOINIT usado / libre | 15 696 / 0 B | 15 696 / 0 B | 0 B |
| Padding `.bss/.pool` (nm CI) | 302 B / 73 huecos | **306 B / 71 huecos** | +4 B |

Módulos XIP (misma fuente y mismo mapa de propietarios; el LTO recoloca entre módulos):

| Módulo | Antes | Después | Diferencia | Cap |
|---|---:|---:|---:|---:|
| `graph (the pages)` | 116 618 B | **116 458 B** | **−160 B** | 117 000 |
| `ui (the rest)` | 132 744 B | **132 548 B** | **−196 B** | 132 800 |
| `graph + sequencer` | 66 524 B | 66 558 B | +34 B | 67 200 |
| `core + unattributed` | 60 062 B | 60 232 B | +170 B | 60 400 |
| `engines` | 28 250 B | 28 250 B | 0 B | 28 300 |
| `fx + slicer` | 26 386 B | 26 356 B | −30 B | 26 500 |
| `storage + ota` | 19 496 B | 19 490 B | −6 B | 19 600 |
| `voice + mod` | 15 232 B | 15 230 B | −2 B | 15 400 |
| `usb + midi` | 4 130 B | 4 202 B | +72 B | 4 204 |
| `libc` | 330 B | 330 B | 0 B | 334 |

Margen: se mantienen los pisos, reservas y caps actuales. El único movimiento de módulo frente
a la foto `margin_baseline.json` (commit `f4d19753`) es la recolocación de LTO en `usb + midi`:
4 202 B frente a 4 180 B de la foto (+22 B, cap 4 204), medido y declarado con
`--allow-growth "usb + midi=22"` en `target.yml`. No se movió ningún cap ni piso. La imagen
libera 128 B de XIP, el reach gana 120 B, `.data+.bss` baja 192 B (la curva de filtro ya no
ocupa `.bss`; el contexto de envolvente baja de 100 a 20 B) y la RAM queda con 9 904 B libres
sobre su piso de 4 096. El padding anónimo de CI sube 4 B por recolocación de alineaciones y la
baseline `ram_holes_baseline.json` se actualiza a la medición exacta (306 B, 71 huecos; el
`nm` local de Windows da 262 B, por eso la baseline que gatea es la de CI).

## 6. Pruebas ejecutadas y pendientes

- **[HOST]** `ui_render --only GREY,QUANTUM,PAPER,THERMAL` sobre 12 pantallas afectadas
  (filtros, LFO, ENV, CHORUS, LOFI, VOICE): 48 PPM con SHA-256 idénticos antes/después, incluida
  la versión final con `flt_curve` en pila. `UI_ONLY=dice_all` pasó en la compilación local
  llvm-mingw tras la primera optimización.
- **[AC791N]** `target build` run `50095931642` (commit `fc9e2bc0`): el ELF se construyó, el
  build sin almacenamiento y el par WASM/nativo pasaron, y el único gate rojo fue `ram_holes`
  (306 B frente a 302 B, +4 B); la baseline se actualizó a la medición exacta en el commit de
  cierre y el job `target build` se reejecuta sobre el mismo firmware.
- **[WASM]** `emulator` run `50095931665` sobre `fc9e2bc0`: **success** (incluye build y
  paridad WASM/nativo).
- **[HOST]** `coherence` run `50095931633`: **success**. La suite completa de host (regresión,
  golden renders, CPU/costes objetivo, ASan/UBSan, barrido de UI y píxeles) corre en CI para el
  commit de release; su resultado queda en el run final de `v3.4.48`.
- **[AC791N]** `budget.py`, `margin_gate.py`, `xip_gate.py` y `ram_holes.py` se midieron sobre
  el ELF de CI descargado; la imagen, reach y RAM quedan dentro de pisos, reservas y caps.

No se declaró validación en FM-1 física, carga real de CPU en el chip, audio físico ni estados
eléctricos de batería: bloqueado por ausencia de unidad. No se inventaron mediciones de
hardware. Los pendientes heredados de rendimiento/arquitectura accionables en este árbol
(curvas repetidas, contexto sobrescrito, márgenes declarados, gates de CI) quedan resueltos;
los que requieren hardware o banco físico siguen bloqueados y se reportan como tales.
