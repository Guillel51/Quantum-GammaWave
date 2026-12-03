# FASE 1/3 (2026-12-03) — 1 524 B de imagen recuperados: el descriptor de parámetro, medido, y las paredes que quedan

Versión `v2.42.42`. Clases de medida, nunca mezcladas: **build AC791N** (`tools/build.py`, secciones y símbolos del
ELF enlazado), **host x86-64** (los 3 481 fotogramas golden, `tests/editor_test`, `tests/target_budget.py`) y
**herramientas estáticas** (`xip_audit.py`, `budget.py`). Ninguna cifra es de una unidad FM-1: en este entorno no
hay unidad física y nada de lo que sigue se afirma sobre ella.

---

## 0. Punto de partida real, no el del informe anterior

El plan fija `v2.42.41` como referencia. Se compiló ese árbol (`af2c09ed`, limpio) con el toolchain pi32v2
instalado en este host y se midió antes de tocar una línea:

| medida | v2.42.41 (medido aquí) |
|---|---|
| Imagen en el slot | **581 572 B** de 584 306 (**2 734 B** libres; suelo 2 048 → 686 gastables) |
| XIP código (`_ecode`) | **466 164 B** |
| XIP constantes | **110 616 B** |
| `.text` (sección) | 576 780 B |
| margen de llamada (`reach`, suelo 8 192) | **8 508 B** (316 sobre el suelo) |
| RAM `.data+.bss` | 94 048 de 98 304 (4 256 libres) |
| `RAMTEXT` / `POOL` / `LOWBUF` / `NOINIT` libres | 6 476 / 10 016 / 1 356 / 0 |

La restricción que decide la fase **no es la imagen, es el código**: `reach` mide la distancia desde el final del
código hasta la ventana de llamada y tiene 316 B de margen. Las constantes no mueven `reach`; sólo el código.

## 1. Auditoría: lo que ya estaba agotado, comprobado en este árbol

`tools/xip_audit.py` sobre el ELF de baseline (1 477 funciones = 465 230 B; 706 constantes nombradas = 89 196 B):

| candidato | medición | decisión |
|---|---|---|
| Duplicados exactos de código | **218 B** en 5 grupos (`mut_rr`/`grr`/`dk_rr`, `xp_kt`/`snd_trk`/`drw_part`, `set_engine`/`apply_preset`, `fx_eq_*`, `gch`/`chance`) | no se tocan: son envoltorios de módulos distintos y dos están en camino caliente; 218 B no pagan el riesgo (la FASE 3.5 ya lo midió igual) |
| `TP` + `GP` en LZ4 | 2 113 B de XIP a cambio de **3 232 B de `.bss`** | rechazado: dejaría la RAM en 1 024 B libres, bajo el suelo de 4 096 |
| Cadenas (`const char *`, ~14 KB con zlib) | exige cambiar el acceso, no el empaquetado | fuera de alcance; es una fase entera |
| `AF_S_DATA` | ya está a 7,90 bits/byte; techo real ~418 B y pide 8 920 B de `.bss` | rechazado por aritmética |
| Compilador (`-Oz`, `-flto`, `-fmerge-all-constants`, `-inline-threshold`) | ya medidos antes: 0 B o peor | no se repiten |
| Funciones de dibujo (`ui_graph.c`) | 74,8 KB; el experimento de la FASE 3/3 bis ya midió que liberar kilobytes ahí es reescribirlas | pendiente de la fase de gráficos |

`readelf -r` no deja relocaciones en el ejecutable enlazado (0 `R_*`): las 247 del plan son los **campos puntero
de `TP`/`GP`** (127 + 75 descriptores con `label` y `names`), que es exactamente lo que impide empaquetarlos en LZ4
sin una copia en `.bss`.

## 2. Lo aplicado: el descriptor baja de 16 a 12 B (la palanca que no se había tocado)

De los ~395 descriptores del firmware, **tres** llevaban unidad: `NOISE` CLOCK (`"st"`) y los dos `DETUNE`
(`"ct"`). El campo `const char *unit` costaba **4 B en todos**, en XIP, para servir a tres cadenas.

El cambio:

- `param_desc_t` pierde `unit` y queda en 12 B (`label`, `fmt`, `min`, `max`, `def`, `names`).
- La unidad pasa a ser un `fmt` propio: `F_STCLK` ("st") y `F_CENTK` ("ct"), servidos por `param_unit()`.
- Los tres descriptores usan el `fmt` nuevo; `param_format` los formatea como enteros y añade su unidad.
- El editor sigue exportando `F_INT` para esos dos `fmt`, así que el fichero de librería no cambia ni un byte.
- 395 inicializadores pasan de 7 campos a 6 (script de una pasada; compilado después, no a ojo).

**Medido (build AC791N, mismo toolchain y mismo árbol):**

| medida | antes | después | delta |
|---|---|---|---|
| Constantes XIP | 110 616 | **109 036** | **−1 580 B** (= 395 × 4 B) |
| Código XIP | 466 164 | 466 220 | +56 B (`param_unit`, los dos `fmt` nuevos y el mapeo del editor) |
| Imagen | 581 572 | **580 048** | **−1 524 B** |
| Libre en el slot | 2 734 | **5 680** | +2 946 (suelo 2 048 → **3 632 gastables**) |
| `reach` | 8 508 | 8 452 | −56 B (margen 260 sobre 8 192) |
| RAM / RAMTEXT / POOL / LOWBUF / NOINIT | — | idénticos | 0 |

Es un intercambio de 56 B de código por 1 524 B de imagen y cero RAM: la imagen deja de estar a 686 B del suelo y
pasa a 3 632 B gastables, que es lo que una tabla, un icono o una página plana necesitan. El código, que es la
pared de las páginas con gráfico, **no mejora**: se documenta, no se disimula.

## 3. CPU, ISR y doble núcleo

No se tocó una línea de audio, de ISR ni de reparto entre núcleos en esta fase. `fm1_timer5_irq` sigue fuera del
presupuesto estático (`tests/target_budget.txt`: 500) y `fm1_alnk0_irq` en 110; `mc_split` mide 98 contra 97
(+1 %, dentro del +10 %). No hay ninguna medida nueva de ciclos del AC791N: las de `target_budget.py` son
instrucciones en bucles del desensamblado, no ciclos, y el bloque CPU de `budget.py` es del host x86. Un cambio de
descriptor no altera el tick de 10 kHz, y no se presenta como si lo hubiera medido en el chip.

## 4. Presupuesto por módulo y estimador de coste (lo que pedía el punto 5)

- `tools/budget.py` atribuye ahora **cada función al fichero que la define** (1 398 de 1 484; el resto es el
  escritor de flash en `hal/fm1_isr.S` y los `static inline` de `core.h`, que van a "core + unattributed"). El
  regex anterior sólo veía 293 KB de 466 KB y dejaba 173 KB en "other": no servía como presupuesto.
- `tests/module_budget.json` fija un **tope por módulo** para el código XIP, congelado en este build. `budget.py
  --gate` falla si un módulo lo supera o si una ventana baja de su suelo. Subir un tope es una decisión que se
  escribe en ese fichero con su motivo y su medida, nunca un edit para apagar un rojo.
- `tools/cost_estimate.py` contesta **antes** de escribir: página plana (`PAGES[]` = 12 B medidos), página con
  gráfico (mediana de las funciones `graph_*` del ELF: 668 B, rango 130..9 136), mini icono (35/61/74 B de celdas
  según 12/16/24 px, medidos), tabla (bytes reales por `lz4blk.compress_opt`, con su RAM si hay que decodificarla),
  motor (`engine_size.py --json`) y efecto (funciones de `fx.c` que casan). Proyecta imagen, `reach`, `.data+.bss`
  y el tope del módulo, y sale 1 si algo rompe.

Ejemplo real de esta fase, con el árbol de después: una página con gráfico mediano (668 B) **no entra** — `reach`
quedaría en 7 784 B, bajo 8 192 — aunque la imagen tenga 5 680 B. Esa es la pared que la fase 2/3 tiene que abrir
con código, no con tablas.

## 5. Verificación ejecutada

- `./build.sh` (AC791N): verde, imagen 580 048 B, `reach` 8 452, RAM 94 048.
- `build/ui_render` + `tests/ui_pixels.py`: **3 481/3 481 fotogramas idénticos** a `tests/ui_pixels.txt` (el
  descriptor no cambia un píxel). Barrido: 218 pantallas × 22 paletas, 0 hallazgos de lint, 2 642 463 medidas de
  alineación, 0 fuera.
- `tests/editor_test`: verde, incluidos `MENU_DESC`/`MENU_SET` y el `DESC` de DRUM.
- `tests/target_budget.py`: verde en las 40 líneas (ninguna tocada).
- `tests/xip_gate.py` con el snapshot nuevo: `.text` no crece; constantes −1 524 B.
- `tools/budget.py --gate`: verde, seis ventanas y diez módulos dentro de su tope.
- **No ejecutado**: la suite completa (`NO_PACKAGE=1 tests/run_tests.sh`) ni ningún grupo de audio/presets; no hay
  unidad FM-1, así que no hay validación física.

## 6. Lo que queda, con su precio y su clase

1. **Código XIP: 260 B de margen sobre 8 192.** La única palanca grande medida sigue siendo reescribir los
   dibujantes (`ui_graph.c` y compañía, 115 296 B en "graph (the pages)"); el `switch` ya es tabla (`GR_TAB`) y los
   duplicados exactos son 218 B. Sin esa reescritura, los 6–8 KB libres de XIP que pide el plan no existen.
2. **`TP` + `GP` en LZ4**: 2 113 B de XIP por 3 232 B de `.bss`, con la RAM en 1 024 B. Sigue siendo una decisión
   de producto (comprar imagen con RAM) y hoy no se toma.
3. **`AF_S` por glifo**: el techo medido es ~400 B, no 2 100, y exige reescribir `cv_text`. No es de esta fase.
4. **CPU/ISR**: `fm1_timer5_irq` fuera de presupuesto exige medir el tick en la unidad, no en el host; queda
   declarado.
5. **Fase 2/3** (mini iconos y gráficos 3D) no se empezó: este documento cierra sólo la fase 1.

## 7. Cómo se reproduce

```sh
export JIELI_TOOLCHAIN=$HOME/.jieli/toolchain AC79_SDK=$HOME/fw-AC79_AIoT_SDK
PYTHON=.venv/bin/python ./build.sh          # baseline / después: imagen, código, constantes, reach
.venv/bin/python tools/budget.py --gate     # ventanas + topes por módulo
.venv/bin/python tools/cost_estimate.py page --graph
.venv/bin/python tools/xip_audit.py --diff tests/xip_snapshot.json
mkdir -p build/ui_new/ppm && ./build/ui_render build/ui_new && .venv/bin/python tests/ui_pixels.py build/ui_new/ppm
```
