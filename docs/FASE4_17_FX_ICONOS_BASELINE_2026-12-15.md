# Fase 4.17 (2026-12-15): iconos FX, baseline del runner y recuperación de `ship.py`

## 1. Estado inicial y causas raíz

- `main` estaba en `c837a1f0` (v3.4.40) con la release aún sin publicar. El último `ship.py` terminó con
  `SHIP_EXIT=1` porque `host tests` falló y `release package` depende de él.
- El fallo real de `host tests` era **solo `UI pixels`**: 6 541 de 7 537 frames movidos (86,8 %), 0 perdidos,
  0 nuevos. Es el cambio visual intencional de v3.4.40 (degradado completo, superficies THERMAL, biseles 3D y
  marcas min/max), no una regresión.
- La baseline trackeada era de `c375b606` (run `49617591115`), anterior a v3.4.40. El runner solo regenera
  `tests/ui_pixels.txt` en `workflow_dispatch`; un push normal no sube el artefacto `ui-pixels`.
- `ship.py` no adoptó la baseline porque `tools/ci_loop.py` recortaba las últimas 12 líneas del log: eran 12
  líneas `ui pixels: NAME changed` y tapaban la línea resumen `FAIL: UI pixels: ...`. `ship.py` no veía el
  texto `UI pixels` y se detenía.
- `tests/ui_baseline.py` ya validaba frames perdidos, duplicados, orden, versión del sweep, commit, run,
  runner y tope de cambio masivo (20 %). El problema era el enlace entre `ci_loop.py` y `ship.py`, no el
  validador.

## 2. Correcciones

| Componente | Cambio |
|---|---|
| `tools/ci_loop.py` | Conserva la línea resumen de `ui pixels` y descarta el ruido de una línea por frame. |
| `tools/ship.py` | Detecta `UI pixels` sin distinguir mayúsculas; avisa de `--accept-mass`; rechaza versiones ya etiquetadas en `origin`; falla si `README.md` o `felucca.c` aún nombran la versión anterior. |
| `tests/ui_pixels.txt` | Baseline de v3.4.40 tomada del artefacto `ui-pixels` del dispatch `49675666701`, commit `c837a1f0`, runner `ubuntu-24.04`; sellada por `tools/ui_baseline.py`. |
| `firmware/src/ui_graph.c` | CHORUS baja una fila el mini icono; SLICER pasa de 18 a 17 px y sube una fila. En DELAY la leyenda SYNC/FREE + tiempo + repeticiones baja al pie del panel y los beads dejan 20 px libres, para que el texto `FREE 189ms` deje de solaparse con una placa (lint de UI). |
| `tools/gen_aa_icons.py` | Restaura el glifo original de DIST (`cv_dist_mini`, histórico `9a4a045f`) en la celda generada de 12 px. No añade XIP: usa la misma celda, el mismo decodificador y el mismo `ink_box`. |

La baseline nueva dice: 7 537 frames, sweep `v9.9.99`, commit `c837a1f0`, run `49675666701`, runner
`ubuntu-24.04`. No se generó en Windows ni se aceptó una lista local.

## 3. Recursos medidos (ELF AC791N de CI)

Del run `49669277900` (commit `c837a1f0`, target build verde):

- `graph (the pages)` 116 968 / 117 000 (32 libres).
- `ui (the rest)` 132 710 / 132 800 (90 libres).
- `core + unattributed` 60 272 / 60 400 (128 libres).
- RAM `.data+.bss` 89 644 / 98 304 (8 660 libres).
- XIP imagen 578 520 / 584 306 (5 786 libres); gate libre 5 100 con `--allow-growth XIP=1180` declarado.
- POOL 311 200 / 320 512; LOWBUF 31 128 / 32 768; RAMTEXT 3 940 / 5 988; NOINIT 15 696; reach 8 200.

La restauración de DIST es un cambio de datos de la fuente de iconos, no de código de firmware. El ajuste de
CHORUS/SLICER mueve coordenadas existentes; no añade funciones ni tablas. El target build del commit de
iconos debe confirmar que los caps no se mueven.

## 4. Pruebas

- `python3 tools/gen_aa_icons.py build/gen/ui_icons.h`: genera la celda de DIST y mantiene 7 270 B de iconos.
- Build host con clang y `./build/X9.exe --fxicons`: verde; los iconos FX mantienen posición y respuesta.
- Capturas host revisadas: DIST, CHORUS, SLICER, MASTER, MASTER EQ, M-WIDE, DELAY 1-3, REVERB 1-2, BUSES.
  MASTER EQ mantiene título, modo, escala, chip de lectura y etiquetas dentro del cuadro.
- Target CI de `c837a1f0`: verde; `tests/ui_pixels.meta.json` y `ui_baseline.py verify` verificados.
- No se ejecutó hardware físico ni se escribió la FM-1.

## 5. Pendientes que pasan a la siguiente fase

1. Confirmar la release v3.4.41 y los artefactos publicados (firmware, emulador, instalador, sitio).
2. Validación física del FM-1: pop de encendido y prueba de instalación/recuperación. Sin unidad no hay
   evidencia física; no se simula.
3. Toolchain local AC791N/JieLi ausente en este host (`local_session.sh --check`: `AC79 MISSING`,
   `jieli MISSING`); el target solo se comprueba por CI.
4. Si una animación FX nueva mueve más del 20 % de los frames, usar `ship.py --accept-mass` de forma explícita
   y dejar la razón en el commit de la baseline.
