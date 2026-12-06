# FASE 2 (2026-12-06) — auditoría de XIP, inventario visual y lo entregado

Estado al empezar: `main` en `892e5d01` (docs de v3.3.13), firmware v3.3.13 publicado, árbol limpio.

## 0. Auditoría de XIP (ELF AC791N real, no HOST)

Medido con `tools/xip_audit.py` sobre `build/felucca.elf` del CI (commit `3682447d`):

- `.text` 576 040 B · `.ram_text` 3 792 B · `.c1_text` 148 B · `.data` 852 B · `.bss` 78 816 B
- `.pool` 311 200 B · `.c1_stacks` 7 168 B · `.lowbuf` 31 596 B
- 1 492 funciones (466 184 B) y 706 ventanas de constantes (87 568 B) en `.text`
- XIP libre **3 474 B** (piso 2 560, ideal 4 096), `tests/xip_gate.py` exit 0

Candidatos de ahorro que el auditor señala y **no** se tocaron, con la razón:

| candidato | bytes | por qué no |
|---|---|---|
| `mut_rr` / `grr` / `dk_rr` | 64 | mismo flujo de instrucciones pero **RNG distinto** en TUs distintas (`gr` vs `rng`): fusionarlas cambia el sonido |
| `xp_kt` / `snd_trk` / `drw_part` | 60 | stubs de una línea en tres módulos; una función compartida ahorra bytes sólo si deja de inlinearse, y ahí el ahorro neto es < 30 B con riesgo de tocar rutas de audio |
| `fx_eq_sqrt_gain_q24` / `fx_eq_gain_q24` | 32 | el compilador ya emitió el mismo cuerpo; el que queda se llama, un alias no cambia `.text` |
| `N_CLEN` ↔ `N_FM6_ALG` | 128 + 64 | las **cadenas** ya están deduplicadas; lo repetido es el array de punteros, y fusionarlo pide una indirección en tiempo de ejecución |
| `gch`/`chance`, `set_engine`/`apply_preset`, `drw_slot`/`ad_slot`, `lcd_rule`/`cv_rule`, `osc_tri`/`dx_tri`, `trk_index`/`ad_part`, `tl_take`/`steps_sig`, `drum_lane_name`/`drum_lane_abbr`, `gw_ring_tab`/`gw_ring_clip` | ~200 | mismo caso: duplicados de flujo entre módulos con estado o firmas propias |

No se encontró código inalcanzable nuevo: los tres casos reales (`tech_dly`, `tech_master`, `tech_voice`) se
retiraron en v3.3.6 y v3.3.10, con 1 728 B recuperados y medidos.

## 1. Inventario visual (lo que se revisó y lo que se encontró)

| pantalla / página | defecto encontrado | causa | estado |
|---|---|---|---|
| HOME MAIN (planetas) | el mapeo parte→planeta no era el documentado | `t % NPL` (5) con 6 partes | **corregido en v3.3.14** + prueba |
| HOME MAIN (planetas) | `pl_flash[4]` no se reiniciaba en el build congelado | asignación fija 0..3 | corregido en v3.3.14 |
| FILTER (EDIT) | respuesta dibujada como cuatro trazas | cuatro `cv_line_t` en profundidad | corregido en v3.3.13 (superficie) |
| FX (cuatro tarjetas) | medidores sólo reaccionaban arriba | `fx_meter_curve` (raíz) | corregido en v3.3.13 (`_soft`) |
| Cabecera (batería) | rayo de carga ilegible | tres tramos de anchos distintos | corregido en v3.3.13 |
| Pie de pantalla | 2 px de área perdidos | `H_FOOT` 36 con dos líneas que acaban en 30 | corregido en v3.3.13 (34) |
| LEVELS / LEVELS 2 | páginas sin dibujo | `GR_NONE` | corregido en v3.3.11 (`graph_levels`) |
| Cabecera (BPM, REC) | "reducir apenas" pendiente | los glifos de la barra miden 16 px y no hay fuente menor | **pendiente**, con la restricción documentada |

## 2. Lo que NO se hizo en esta pasada (sin ocultarlo)

El encargo de esta fase es mucho mayor que una sesión (§15 fija 1 h–1 h 30 de trabajo efectivo, nunca más de 2 h).
Entregado: la auditoría de XIP con sus números, el defecto real de HOME y su prueba, y la publicación v3.3.14.
**No hecho**, con el estado exacto:

- Corona de la estrella, banda galáctica, órbitas/planetas (profundidad, iluminación, partículas ligadas a eventos):
  sin cambios en esta pasada.
- Visualizador (osciloscopio, X/Y, espectro): sin cambios; no se auditó su coste ni su disparo.
- OVERVIEW / MIXER / PERFORMANCE (`ui_homeviews.c`): sin cambios; no se verificaron las costuras de 88 filas.
- Renovación de los diez motores EDIT: sólo se auditó qué páginas dibujan (v3.3.11); ningún motor nuevo.
- FLT 2/10: la decisión técnica ya está tomada y documentada (`docs/FASE2_EDIT_2026-12-06.md`, v3.3.11): **no es
  redundante** — filtra cada parte dentro del motor (`P_FTYPE/P_E4..E6` o `P_FCUT/P_FRES/P_DIST`) frente al
  paramétrico del bus maestro (`song.g[]`); se conserva y en v3.3.13 pasó de trazas a superficie.
- LEVELS/SYNC/VOICE: LEVELS recibió `graph_levels` (v3.3.11); SYNC ya estaba dibujada por título; VOICE sigue con
  `graph_glide` y no se rediseñó en esta pasada.
- WASM/emulador: no verificados (sin emsdk en esta máquina).


## 6. Estado al cerrar la fase (v3.3.16, 2026-12-06)

Lo que estaba pendiente en §2 y lo que es ahora:

| pendiente | estado |
|---|---|
| VISUALIZER: banda galáctica | **corregido en v3.3.16**: `gw_viz_milky` escribía en las columnas 2 y 236, fuera del panel (4..235); ahora 5..233 |
| VISUALIZER: coste | **medido en v3.3.16** (`ui_render --cost`, HOST x86): 780 µs/frame, la más cara de HOME por 6 µs sobre MAIN |
| HOME MAIN: corona, órbitas, profundidad, partículas | **no cambiado**: la escena ya tiene corona giratoria, fulgor, fulguraciones, arcos de atmósfera, anillos y polvo (gw_star, gw_planet, gw_ring_*, gw_embers); lo que falta es criterio de arte, no código ausente. No se tocó para no romper 6 182 frames sin una dirección visual acordada |
| OVERVIEW / MIXER / PERFORMANCE: costuras de 88 filas | **verificado por el gate, no por ojo**: 4 194 861 mediciones de alineación en 73 lugares, 0 desalineadas, con `home_overview`, `home_mix`, `home_perf` y `mixer` en el barrido; los dos pases del visualizador son 26..113 y 114..201 por construcción (`top_y = pass ? 114 : 26`, 88 filas) |
| EDIT: los diez motores | los dos que perdían páginas enteras están corregidos (v3.3.15: ANALOG FLT y VOICE TONE); los otros ocho conservan sus gráficos. Sigue **pendiente** el repaso página por página con reactividad medida |
| Cabecera: reducir apenas | **no hecho**: los glifos de la barra miden 16 px y no hay cuerpo menor en el set; reducirlo pide cambiar la tipografía de la barra, y eso no es un ajuste sutil |
| `tests/run_tests.sh` completo | **no ejecutado** en esta sesión: se corrieron los modos de `ui_render` (`--cost`, `--planets`, barrido con lint) y el barrido de píxeles, no la suite entera |
| WASM / emulador | **bloqueado**: no hay emsdk en esta máquina; el workflow `emulator.yml` lo construye en CI |
