# Fase 2 — los badges del FX (v3.1.8), 2026-12-05

## Lo que reportó el usuario

Tres páginas del FX > SLICER mostraban un mini icono que no mostraba nada: un cuadrado gris abajo. Y las
secciones CHORUS, MASTER y M-WIDE no tenían mini icono.

## Las cuatro causas

| Página | Qué se veía | Causa | Arreglo |
| --- | --- | --- | --- |
| SLICER (sus 4 páginas de parámetro y el grafo) | placa gris vacía | `fx_emblem` caso 31: `w = (s - 8) / 8`, y las barras se dibujaban con `w - 1` de ancho; a `s = 22` eso es `0`, ocho rectángulos de ancho cero | barras de 1 px sobre paso de 2 (`x + 4 + j * 2`), ocho barras que llegan a `s - 5` |
| CHORUS | sin badge (salvo con DETUNE > 0) | el `fx_emblem` estaba en `tilt_spread()`, helper de TILT que `graph_tilt` llama sólo si `det != 0` | el badge pasa a `graph_chorus`, al final, sobre los tres barridos |
| MASTER | sin badge | `tech_master()` (ui_tech.c) dibuja el badge de `G_CLIP`; la página MASTER la dibuja `graph_master()` (ui_graph.c) | badge caso 32 al final de `graph_master`, en la banda bajo los medidores |
| M-WIDE (MASTER > STEREO M/S) | sin badge | no existía un caso de badge para el ancho estéreo | caso 33: el campo abriéndose desde un punto, con la luz del ancho |

## Clase de la evidencia

- **Render host x86 con clang**: `tests/ui_render.c` compilado con el clang de `~/.qg-tools` y el barrido
  completo (22 paletas × 191 pantallas). Las cuatro páginas se miraron en la paleta GREY: el SLICER muestra
  sus ocho barras, MASTER sus dos faders con la línea de techo, CHORUS sus tres barridos en la placa, y M-WIDE
  el campo abriéndose. **No** es una medición sobre la unidad: es el código de dibujo del firmware corriendo
  en host.
- **`ui_render --fxicons`**: verde, con las comprobaciones de que las cuatro tarjetas del SLICER piden su
  glifo y de que M-WIDE pide el suyo.
- El build AC791N, el WASM y el emulador salen de CI para esta versión; su resultado está en el informe de
  entrega, no en este documento.

## Lo que este cambio no toca

Ninguna función de DSP, ninguna tabla de presets, ninguna ruta de audio: `fx_emblem` sólo pinta, y el badge
de MASTER y el de M-WIDE leen valores que la página ya tenía (`bg_energy()`, `G_MWIDTH`). El gate de píxeles
se re-basa para los fotogramas de estas cuatro páginas, con el mecanismo de dispatch de `c-cpp.yml`.
