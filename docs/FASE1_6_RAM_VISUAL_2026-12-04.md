# FASE 1/6 — RAM, SRAM, POOL, LOWBUF y primera renovación visual global (v3.1.0, 2026-12-04)

Clase de cada cifra de este documento: **build AC791N** (pi32v2 clang 4.0.1 + ld, host x86-64, sobre
`build/felucca.map` y `build/felucca.elf`), **host x86-64** para los renders (`tests/ui_render`), y **nada**
medido en una FM-1 física (§3 de `AGENTS.md`: la unidad no se toca). Ninguna fila se declara "funciona en
hardware".

## 1. Auditoría de memoria: lo medido, y contra qué

`tools/resource_map.py` sobre el enlace real de v3.0.11 (el árbol del que sale esta fase):

| ventana | usado | tope | libre | suelo |
| --- | --- | --- | --- | --- |
| XIP (imagen en el slot) | 581 520 B | 584 306 B | **2 786 B** | reserva 2 548 B / publicación 2 560 B |
| RAM `.data+.bss` | 93 644 B | 98 304 B | **4 660 B** | 4 096 B |
| POOL | 318 624 B | 327 680 B | **9 056 B** | 8 192 B |
| LOWBUF | 31 412 B | 32 768 B | **1 356 B** | 1 024 B |
| NOINIT | 15 696 B | 15 696 B | **0 B** | — |
| RAMTEXT | 7 668 B | 7 700 B | **32 B** | — |

RAMTEXT = 3 940 B de código RAM + 3 728 B de cola fría (`.ramdata`), y su origen está subido a propósito
para que la llamada RAM→XIP alcance 9 532 B (mínimo exigido 8 192). NOINIT está lleno: `proj_slot` son
15 360 B (cuatro slots de proyecto) y el resto es el anillo de crash, la guarda de arranque y el panel.

### Dónde están los bytes (los diez mayores por ventana)

| ventana | símbolo | B | qué es |
| --- | --- | --- | --- |
| POOL | `dly_buf` | 131 072 | línea de delay (estéreo) |
| POOL | `sl_buf` / `rv_buf` | 32 768 + 32 768 | slicer / reverb |
| POOL | `cv_buf` | 59 520 | canvas 240 × 124 (la tira de dibujo) |
| POOL | `up_bank` | 6 160 | banco de presets de usuario |
| POOL | `song_keep`, `mut_anchor`, `proj_wire_u` | 3 840 × 3 | snapshots `project_store_t` |
| POOL | `undo_st` | 7 680 | dos snapshots de undo |
| RAM | `trk` | 10 040 | cinco pistas (`track_t[5]`) |
| RAM | `AF_M_DATA_B` / `AF_L_DATA_B` | 6 316 / 4 948 | caras M y L expandidas desde el blob LZ4 |
| RAM | `WT_GEN`, `eng_arena` | 6 192 / 6 080 | tablas generadas / arena de motores |
| LOWBUF | `proj_scratch` / `sec_stage` | 8 140 / 7 946 | proyecto decodificado / sección de canción |

### Lo que se comprobó y NO da bytes

- **Reempaquetar con el compresor LZ4**: `compress_opt` ya hace parse óptimo. Con `CHAIN` 96 → 1024 las
  ocho tablas dan **0 B** de diferencia (medido tabla por tabla), así que la palanca no existe.
- **Fusionar los buffers de 3 840 B** (`proj_wire_u`, `song_keep`, `mut_anchor`, `st_buf`): sus vidas se
  solapan (el snapshot del undo vive mientras se serializa; `song_keep` guarda la música mientras suena la
  canción). Un union cambiaría comportamiento, no solo el mapa.
- **`cv_buf` 59 520 B**: es el canvas real de 240 × 124 que usan las tiras de gráficos; recortarlo recorta
  pantallas.
- **Mover tablas constantes a XIP**: cuesta flash (el recurso más escaso) para liberar RAM; la aritmética ya
  está medida en `docs/RELEASE_POLICY.md` y no cierra.
- **`midi_sel_on` (1 024 B)**, `ota_stage` (944 + 512 + 512 B), `hc_tab` (1 548 B), `fm6_exp2_tab`
  (4 100 B): son tamaños de protocolo o de estado vivo, no reservas sobradas.

**Conclusión honesta de la auditoría:** con las reglas actuales (sin quitar funciones) no hay un ahorro de
flash disponible por reempaquetado ni por fusión de buffers. La única palanca con evidencia sigue siendo la
que dejó anotada `docs/RELEASE_POLICY.md`: **empaquetar la cara S por glifo** (LZ4 por glifo + caché del
último), que vale del orden de **2 100 B de XIP por ~200 B de RAM**, y es una reescritura del camino de
`cv_text`/`cv_alpha`, no un ajuste. No se tomó en esta fase y no se declara hecha.

## 2. Primera renovación visual global: profundidad en las superficies (coste 0 B)

La pasada se hizo **en las primitivas compartidas**, no página por página, para que las 191 pantallas y las
22 paletas se muevan juntas y para no gastar imagen (el presupuesto era de 226 B sobre el suelo):

| qué | antes | ahora |
| --- | --- | --- |
| superficie derivada (`UI_DEEP_SURF_PCT`) | 5 % | **13 %**: el panel se separa del fondo |
| borde superior de un panel | `LINE` 55 % | **`TEXT` 15 %**: borde iluminado |
| pie del panel | `LINE` 38 % | **`BG` 58 %**: borde en sombra |
| lateral derecho | `LINE` 48 % | **`BG` 44 %** (luz desde arriba a la izquierda) |
| cresta del degradado | `TEXT` 4 % | **9 %** (y el pie a `BG` 82 %) |
| moduladores con bisel | cresta 4 % | 11 % |
| rank ambiental (fondo 3D) | rim 45 % | **62 %**; polvo 20 + 18·d |

Medido con los renders del propio firmware: **HOME 27,5 % de píxeles distintos, MENU 49,1 %, EDIT ANALOG
68,7 %** (QUANTUM, 240 × 240). El barrido completo sigue en **0 hallazgos de lint, 0 tintas sobre su propio
color, 0 píxeles GREY/MONO fuera de gris, 4 149 316 medidas de alineación con 0 desvíos**, y el enlace
AC791N **no gasta un byte**: imagen 581 520 B, RAM 93 644 B, POOL y LOWBUF iguales que antes del cambio.

Antes / después de HOME: `docs/shots/fase1_6_home_before_after.png` (izquierda antes, derecha después).

## 3. Lo que esta fase NO hace

- No reescribe el camino de glifos ni recupera flash: los 2 786 B de imagen siguen ahí.
- No rediseña páginas una por una (ENV, LFO, FX, Mixer, Performance, secuenciador, MOD, SCL, MIDI,
  Presets, System): lo que cambia en ellas es la superficie, el borde y el fondo compartidos, no su dibujo.
- No toca DSP, presets, voces, motores ni el mapa de flash.
- No se probó en hardware.

## 4. Verificación

`./build.sh --release 3.1.0` (AC791N, verde), `tools/resource_map.py`, `tests/ui_render` (219 pantallas ×
22 paletas + barridos `--regions/--idle/--bands/--headers/--announce/--fxanim/--fxicons`), `tests/ui_pixels.py`
(re-basado a propósito: los píxeles cambiaron por diseño), `tests/target_budget.py`, `tests/resources_test.py`,
`tests/install_test.py`, las suites web y `tools/make_release.py --check` + `tools/coherence_check.py`.
