# Fase 1/3 — liberación de recursos y pendientes (2026-12-14)

Todos los números de firmware son del ELF de CI (`target.yml`, artefacto `resources-<sha>`), clase AC791N.
Los de píxeles son HOST x86 (`ui_render --editpages`). Nada se probó en la FM-1 física.

## 1. Lo aplicado, con su medida

| Commit | Qué | `ui (the rest)` | imagen |
|---|---|---:|---:|
| `1cb0dc2e` | baseline de la fase | 130 438 | 576 900 |
| `b03d9ce6` | `draw_columns` lee `cur_page()` una vez (38 sitios) | 130 240 (−198) | 576 702 |
| `419979db` | `draw_columns` lee la pista una vez (27 sitios de `TSEL`) | **130 094 (−344)** | **576 564 (−336)** |

Runs 49291457679 y 49293889531, los dos verdes (gates de ventana, de reserva y de módulo incluidos).
Píxeles: 149 frames de EDIT con md5 idénticos al baseline, antes y después de cada commit.

## 2. Lo medido y descartado

- `ui_confirm_keys` con `chain_busy()` leído una vez (11 sitios), commit `b1829a53`, run 49296665058:
  `ui (the rest)` 130 094 → **130 202 (+108)** e imagen 576 564 → 576 676 (+112). El compilador ya reusaba el
  resultado dentro de las ramas; adelantar la lectura sólo añadió presión de registros. Revertido en `ea025657`.
- `ratio_1000()` (turno anterior, run 49278854563): +262 B en `ui`, 142 sobre el tope.
- `TP` + `GP` al bloque de arranque (turno anterior, run 49287702600): −1 452 B de XIP reales a cambio de
  **+2 432 B** de `.data+.bss`, que deja la RAM en 2 296 de 4 096: prohibido por la política de RAM.

## 3. Ventanas del árbol actual (`ea025657`, igual a `419979db`)

| Ventana | usado | tope | libre | piso |
|---|---:|---:|---:|---:|
| XIP (app area) | 574 456 | 584 306 | **9 850** | 2 304 |
| XIP (`budget.py`, imagen) | 576 564 | 585 728 | **9 164** | 2 304 |
| `.data+.bss` (RAM) | 93 576 | 98 304 | 4 728 | 4 096 |
| POOL | 318 368 | 327 680 | 9 312 | 8 192 |
| LOWBUF | 29 144 | 32 768 | 3 624 | 1 024 |
| NOINIT | 15 696 | 15 696 | 0 | — |
| RAMTEXT | 3 940 | 5 988 | 2 048 | — (reach 12 132 B) |

Módulos con tope: `ui (the rest)` 130 094/132 800 (**2 706 libres**), `graph (the pages)` 116 240/117 000
(760), `graph + sequencer` 66 672/67 200 (528), `core + unattributed` 59 886/60 400 (514),
`engines` 27 408/28 300 (892), `fx + slicer` 26 422/26 500 (78), `storage + ota` 19 498/19 600 (102),
`voice + mod` 15 230/15 400 (170), `usb + midi` 4 180/4 204 (24).

## 4. Margen para las fases 2 y 3

Un gráfico de EDIT cuesta 150–400 B en `ui (the rest)`; el margen pasó de 2 362 a **2 706 B**, y el XIP de la app
tiene 9 164 B. La RAM no se movió (4 728 libres sobre un piso de 4 096): la fase 2 no puede pagar gráficos con
`.bss`, sólo con XIP, o tiene que liberar RAM de otra parte.

## 5. Pendientes de esta fase, con su causa

- `host tests` de `b03d9ce6`, `419979db` y `f59f7c7a`: **cancelados** o todavía en curso. Cada push a `main`
  cancela la corrida anterior y ese workflow tarda 40–45 min, así que el gate `UI pixels` del runner no se vio
  verde para estos commits. No se declara aprobado.
- `release package` de esos commits: pendiente o cancelado por lo mismo (necesita el toolchain pi32v2 del CI).
- La entrega `v3.4.29` sigue sin etiqueta: el firmware cambió (UI) y §10 pide release del mismo commit. Bloqueada
  por los dos pendientes de arriba: `tools/ship.py` no puede cerrar la cadena con `host tests` en rojo o cancelado.
- `usb + midi` tiene 24 B de margen: cualquier función nueva ahí lo pasa. No se tocó.
