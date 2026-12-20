# Recursos y pendientes, medidos (2026-12-20)

Clase de todas las cifras: **AC791N, ELF de CI**, run 50607685807, commit `39949707`
(`/tmp/qgart/felucca.elf`, `felucca.map`, `resources.json` del artefacto). No hay ninguna lectura de la
FM-1 física en este documento.

## 1. Ventanas, tal como las mide `tools/resource_map.py`

| Ventana | Usado | Ventana | Libre | Piso | Estado |
|---|---:|---:|---:|---:|---|
| XIP (app) | 580 172 | 584 306 | 4 134 | 2 304 | ok |
| RAM `.data+.bss` | 88 656 | 98 304 | 9 648 | 4 096 | ok |
| POOL | 317 792 | 327 680 | 9 888 | 8 192 | ok |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | ok |
| **NOINIT** | **15 696** | **15 696** | **0** | — | **sin reserva** |
| RAMTEXT | 3 940 | 5 988 | 2 048 | — | ok |

`tools/budget.py` con el mismo ELF da imagen 581 752 B, XIP libre 3 976 B sobre la reserva de 2 304 B.

Módulos con su cap (último run verde, `39949707`): `graph (the pages)` 116 988 / 117 000, `ui (the rest)`
132 688 / 132 800, `engines` 28 248 / 28 300, `core + unattributed` 59 484 / 60 400. Los dos primeros son
los que quedan sin aire: **12 B y 112 B**.

## 2. Qué está crítico y por qué no se mueve

- **NOINIT no tiene ni un byte libre.** Es `proj_slot` (15 360 B, la imagen del proyecto que sobrevive a un
  reinicio) más los diagnósticos de fallo. Un campo nuevo en el registro de crash exige liberar antes; bajar
  `proj_slot` recorta la capacidad de proyecto, así que no se toca sin decisión de producto.
- **`graph` y `ui` están a 12 B y 112 B de su cap.** No se mueven caps, pisos ni reservas para hacer sitio:
  el margen se recupera con código, y cada recuperación se mide en el ELF de CI, no aquí.
- **XIP tiene 4 134 B sobre un piso de 2 304 B.** Es el margen real para la próxima pantalla.

## 3. Los objetos más grandes (para saber de dónde saldría un recorte)

| Objeto | Ventana | Bytes |
|---|---|---:|
| `dly_buf` | POOL | 131 072 |
| `cv_buf` | POOL | 59 520 |
| `rv_buf` | POOL | 32 768 |
| `sl_buf` | POOL | 32 768 |
| `LZ4_TAB_BLOB` | .text (XIP) | 29 479 |
| `ui_input_frame` | .text | 21 382 |
| `fm1_main` | .text | 17 610 |

Un recorte de 4–8 KiB en XIP tiene que salir de código (`ui_input_frame`, `draw_columns`, `gen_make`,
`ed_handle` son los mayores); de datos no hay candidato que no sea una prestación: los tres buffers de
POOL son la reverb, el slicer y el delay, y `LZ4_TAB_BLOB` es la biblioteca de presets comprimida.

## 4. Pendientes cerrados el 2026-12-20

| Pendiente | Estado |
|---|---|
| `graph` sobre su cap (117 018 / 117 000) | cerrado: la prueba de decoración vive en `gw_viz_deep`/`gw_embers` |
| `graph` creciendo sin declarar (+872) | cerrado: `--allow-growth "graph (the pages)=872"`, medido |
| Límite `6u` sobre `trk[]` (NTRK=5) en `graph_home_viz` | cerrado: el límite es `NTRK` |
| Regla del pie con ancho 0 en un título vacío | cerrado |
| Línea base de píxeles de `v3.5.4` | pendiente de la corrida despachada; se commitea del runner |

## 5. Lo que sigue bloqueado

- Unidad FM-1 física: sin medir, sin flashear.
- Toolchain AC791N local: no existe aquí; el ELF y los presupuestos solo salen de CI.
- Recorte de XIP/RAM: cualquier cambio de bytes se demuestra en el siguiente `target build`, no en este host.
