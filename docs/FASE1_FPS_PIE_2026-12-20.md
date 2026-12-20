# FASE 1 — la línea del pie y la decoración que cede (2026-12-20)

Versión del árbol: **v3.5.4**. Clases de evidencia: `[HOST]` x86-64, llvm-mingw, `tests/frame_bench` y
`tests/blend_budget_test` compilados aquí; `[STATIC]` lectura de código. **No hay ninguna `[UNIT]`**: no se
midió la FM-1 física, no se flasheó y no hay toolchain AC791N local (solo CI).

## 1. La regresión visual: la línea bajo el título

**Causa.** `draw_foot()` (`firmware/src/ui_draw.c`) dibujaba el nombre de la página con `title_3d()` y usaba
su valor de retorno como borde izquierdo de la regla. `title_3d()` devuelve la **pluma después del texto**, no
su comienzo: la regla arrancaba en x = 232 y solo sus primeros 8 px caían en pantalla. De ahí "casi
completamente cortada". El cambio que la introdujo es `8ffd2db5` (los dos nombres de la pantalla en relieve),
que sustituyó `cv_text_r()` —que devolvía el comienzo— por `title_3d()`.

**Corrección.** El borde izquierdo se calcula antes de dibujar (`tx = r - text_w(...)`), la regla ocupa ese
ancho y termina en 232, en la fila 33 del pie (la última de las 34 del pie, debajo del texto y dentro del
área de dibujo). Lleva el degradado de la paleta en cuatro tramos de 1 px, de `ux_mix(T_BG, T_THEME, 42)` a
`T_THEME`: cuatro `ux_mix` por fotograma, sin mezcla por píxel.

**Protección.** Los renders dorados (`tests/ui_pixels.txt`) y la auditoría de UI del suite comparan los
píxeles del pie: la regla ahora ocupa su ancho real, así que cualquier cambio futuro que la corte cambia el
fotograma y la puerta de píxeles lo señala.

## 2. Rendimiento: lo medido y lo que no

`[HOST]` x86-64, `tests/frame_bench`, 200–300 llamadas, misma máquina, antes y después:

| Medida | antes (ns/fotograma) | después |
|---|---:|---:|
| `ui_input()` | 589 | 590 |
| `ui_draw()` asentado (S_PRESETS) | 19 606 | 19 500 |
| lazo completo input+leds+draw | 22 585 | 22 400 |
| main `settled` | 218 776 | 224 784 |
| **visualizer `settled`** | **541 751** | **507 640** |
| visualizer `force` | 869 073 | 790 000 |
| overview / mixer / performance `settled` | 61 559 / 61 492 / 85 243 | 78 212 / 98 324 / 95 896 |

El visualizador cuesta 6–9 veces lo que las otras pantallas asentadas, y su cociente forzado/asentado es
×1,6: **se repinta entero de todos modos**. El campo profundo y las ascuas son el **9 %** del fotograma
forzado (935 960 → 854 400 ns con `ui.deco = 0`). Por eso la decoración cede cuando el lazo va tarde y no se
presenta como la solución de los bajones: **el 91 % restante no está atribuido**, y sin atribución no se
declara una mejora de fluidez.

## 3. Lo que se implementó

- `main.c`: mide el fotograma (el lazo está pautado a 15 ms). Si pasa de 20 ms, `ui.deco = 0` para el
  siguiente; vuelve a 1 en el primero de 16 ms o menos. `ui_input()` no se retrasa: corre primero y dentro de
  la espera.
- `ui_graph.c` y `ui_being.c`: con `ui.deco = 0` no se dibujan el campo profundo ni las ascuas. La traza, las
  barras, los picos, los metros, los mundos y todas las etiquetas siguen. En reposo `ui.deco = 1` y el
  fotograma es el de los dorados.

## 4. Bloqueado

- **Atribución del 91 % restante del fotograma del visualizador**: `tests/blend_budget_test` no terminó en
  este host dentro del tiempo de la sesión (se colgó y se cortó a los 180 s); no hay perfilador en este
  equipo. Sin ese número no se toca el dibujo del panel.
- **FPS real, latencia de entrada y carga por núcleo en la FM-1**: sin unidad física, sin medir. Las cifras
  de este documento son host x86-64 y no se presentan como fluidez del panel.
- Toolchain AC791N local: solo CI.
