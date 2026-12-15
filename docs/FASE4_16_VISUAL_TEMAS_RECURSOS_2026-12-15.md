# FASE 4/16 — Temas oscuros, bisel 3D, marcas min/max, recursos y NOISE MOVE TRK (v3.4.40, 2026-12-15)

Alcance: corregir el degradado y las superficies de los temas oscuros (THERMAL y el resto), añadir el bisel 3D
que faltó en iconos de motor y encabezados de página, marcas de mínimo/máximo en los knobs, cerrar el pendiente
de NOISE MOVE TRK, y dejar los módulos apretados con más margen que en v3.4.39. No se tocaron presets,
proyectos, formatos de audio ni los caps de módulo.

## 1. Temas oscuros

- **Superficie negra (THERMAL)**: en `palette_set` (gfx.c) cuando `T_SURF == 0` y el tema no es MONO, `ux.surf`
  se levanta con `ux_mix(T_BG, ux_mix(theme, accent, 45), 22)`. Solo THERMAL tiene `bg == surf == 0`; MONO queda
  fijo (`ux.bw`). Con `T_SURF != T_BG` las placas, las tarjetas de knobs y las cajas SCL dejan de ser cuadros
  negros sin degradado, y el chamfer de `cv_rrect` ya no salta la rampa. El resto de los temas oscuros
  (QUANTUM, GRAPHITE, OXIDE, ECLIPSE, NIGHT) ya tenían `surf != bg` y se revisaron con capturas: todos pintan
  degradado y placas.
- **Degradado de altura completa**: `ux_ground_rows` y `ux_ground_at` usan ahora la rampa lineal (`k = j*100/(h-1)`)
  sin la curva cuadrática ni la amortiguación `*4/5` y `/2` que dejaban el tercio superior casi en el fondo.
  Afecta a HOME (OVERVIEW, MIX, PERFORMANCE) y a todas las páginas que usan el suelo compartido.

## 2. Bisel 3D y marcas min/max

- **Cabeceras de página**: `pg_head` (compartido por las páginas de motor) dibuja ahora una línea de luz superior
  y el título con `title_3d`; la regla inferior se mantiene. `graph_fm6_char` usa `pg_head` en vez de su par de
  textos plano.
- **Iconos de motor**: `cv_icon_eng` (deco.c) dibuja la placa biselada bajo el glifo (cara, luz arriba, sombra
  abajo) y centra el glifo igual que `cv_icon_bands`. Se usa en el icono de motor del pie de pantalla y en el
  icono de motor de la cabecera.
- **Marcas de mínimo y máximo**:
  - `ux_gauge_marks` (deco.c) dibuja los dos ticks de 1×5 px en los extremos de la barra de las tarjetas
    (`card_gauge`, ui_draw.c).
  - `knob_arc` (ui_graph.c) dibuja dos ticks de 2×2 px en los extremos del anillo de 270° (7:30 y 4:30).
  - `gw_mini_bakelite_knob` (ui_being.c) dibuja dos marcas de 1×2 px en los extremos de su arco.

## 3. Pendientes de motores y auditoría básica

- **NOISE MOVE TRK**: `graph_noise_tail` (MOVE) dibuja un riel con su muesca en la posición de `P_E4` (TRK), así
  los cuatro knobs de la página responden en el dibujo. Se cierra el pendiente que documentaba `FASE4_15`.
- Revisados con capturas HOST x86: HOME 1/5, OVERVIEW, MIX, PERFORMANCE, SCL SCALE/TUNE/CHORD, EDIT ANALOG,
  PRESETS, MIXER, NOISE MOVE, FLT 2/10, y GREY/MONO sin cambio de reglas de color. Todos los knobs de las
  páginas compartidas (TILT, FILTER, VOICE, VOICE 2, LEVELS, SYNC, RETRIG) ya respondían a su DSP; no se halló
  otro control sin marca visual en las secciones revisadas.

## 4. Recursos: mediciones, decisiones y resultado

Candidatos medidos/decididos en esta fase:

- **Compresión de `icon_bus_pk`** (icons.c): el `switch` de 7 brazos por enlace FX se reemplazó por una tabla
  de máscaras de 8 bits y un solo lazo sobre los 8 medidores; misma respuesta pico a pico.
- **`palette_set`**: máscara de bits para `ux.chamfer` y un solo `% NPALETTES` (había dos); mismos índices.
- **`cv_icon_eng` `noinline`** y helpers compartidos en `deco.c` (`pg_head`, `cv_icon_eng`, `ux_gauge_marks`):
  un cuerpo para dos llamadores; el costo queda en `core + unattributed` (cap 60 400, 128 B libres).
- **Rechazados**: bajar `PLATE_CACHE`/`NRAMP` (ahorra 128–1 200 B de RAM pero quita caché a paneles altos y
  sube CPU; RAM ya tiene 8 660 B libres, no es la ventana crítica); tocar la arena LZ4 o presets/proyectos
  (riesgo sin ganancia). No se movió ningún cap de módulo.

Resultado medido en el ELF AC791N de CI (run 49667477376, commit 97d4061e):

| Ventana / módulo | v3.4.39 | v3.4.40 | Libre |
|---|---|---|---|
| XIP imagen (app 584 306) | 578 660 aprox. | 578 520 | 5 786 (piso 2 304) |
| XIP gate presupuesto | libre 5 364 | usado 580 628 / 585 728 | 5 100 (autorizado 1 180) |
| RAM `.data+.bss` | 89 644 / 98 304 | 89 644 / 98 304 | 8 660 |
| POOL | 311 200 / 320 512 | 311 200 / 320 512 | 9 312 |
| LOWBUF | 31 128 / 32 768 | 31 128 / 32 768 | 1 640 |
| RAMTEXT | 3 940 / 5 988 | 3 940 / 5 988 | reach 8 200 (≥ 8 192) |
| `graph (the pages)` | 116 986 / 117 000 | 116 968 / 117 000 | 32 (−18 vs v3.4.39) |
| `ui (the rest)` | 132 762 / 132 800 | 132 710 / 132 800 | 90 (−52 vs v3.4.39) |
| `core + unattributed` | 59 954 / 60 400 | 60 272 / 60 400 | 128 |

`--allow-growth XIP=1180` declarado en `target.yml` (crecimiento medido 1 148 contra la referencia; reemplaza a
980). Módulos apretados (`graph`, `ui`) bajan en bytes absolutos aun con el dibujo nuevo; el costo de los
helpers nuevos se trasladó a `core`, que sigue bajo su cap. Capturas antes/después 240×240 en HOST x86:
`THERMAL home_overview`, `scl_scale`, `home_perf`, `mixer` (pares en `build/final_shots/` antes de limpiar).
El baseline de píxeles se toma del runner `ubuntu-24.04` con `tools/ship.py` (UI pixels re-basea en el runner).
