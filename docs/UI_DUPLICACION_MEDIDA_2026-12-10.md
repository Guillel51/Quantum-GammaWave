# UI: cuánta duplicación hay realmente (medido, 2026-12-10)

Clase: ELF y desensamblado de AC791N descargados del job `target.yml` (commit `10bb7aef`). No es host.

## 1. Atribución por módulo, desde el ELF

Con `build/ui_sizes.py` (usa las tablas y los patrones de `tools/budget.py`, sin su CLI):

| Módulo | XIP |
|---|---:|
| core + sin atribuir | 148 752 B |
| **ui (the rest)** | **133 488 B** |
| graph (las páginas) | 116 072 B |
| graph + sequencer | 66 874 B |
| engines | 27 408 B |
| fx + slicer | 26 368 B |
| storage + ota | 19 600 B |
| voice + mod | 15 230 B |
| usb + midi | 4 246 B |
| libc | 330 B |

`ui (the rest)`, las más grandes: `ui_input_frame` 30 968 B (`ui_input.c`), `draw_columns` 13 300 B
(`ui_draw.c`), `ed_handle` 9 552 B (`editor.c`), `draw_layer` 8 328 B (`ui_layer.c`), `edit_param` 7 034 B,
`part_dice` 6 662 B, `draw_column` 2 914 B, `splash_sig` 2 622 B, `draw_menu` 2 510 B, `draw_foot` 2 130 B.

## 2. Tres medidas que cierran la vía de la deduplicación

1. **Similitud entre funciones de UI** (`build/ui_pairs.py`, `difflib` sobre la secuencia de instrucciones con
   registros abstraídos): el par más parecido de dieciocho funciones grandes marca **0,07**. No hay dos
   funciones de UI que compartan un cuerpo.
2. **Cuerpos inlineados dos veces** (`build/inlined.py`): la secuencia completa de una función pequeña dentro
   del cuerpo de otra. **0 de 1 397**.
3. **Rachas `constante → misma llamada`** (`build/callruns.py`): solo `ed_handle`, ya convertida.

Conclusión: los 530 B que `ui` pasa de su cap **no son duplicación**. Son código de dibujo de verdad, y bajarlos
exige tocar las rutinas grandes una por una con el barrido de píxeles delante, porque cada byte de esas rutinas
es una decisión visual.

## 3. Estado de los gates

| Ventana | Valor | Límite | Falta |
|---|---:|---:|---:|
| REACH | 8 448 B | 8 192 B | ok (+256 B) |
| `ui (the rest)` | 133 488 B | 132 800 B | **688 B** (medido en `10bb7aef`; 530 B con los recortes de `editor.c` y `gen_reel.c`) |
| `usb + midi` | 4 246 B | 4 204 B | **42 B** |

`usb + midi` es la ventana más barata de cerrar: `midi_event` (1 000 B) y sus vecinas suman 4 246 B y el cap está
42 B por encima. `ui` es la cara: exige trabajo de dibujo, no de estructura.

## 4. La vía del descriptor, acotada (2026-12-10)

`draw_columns` llama a `draw_column` en **96 sitios** con siete argumentos cada uno. De ellos, solo **21** pasan
únicamente los valores por defecto (`unit` vacío, sin galga, `ICON_AUTO`), y de esos 21 solo 9 usan `VAL(c)`.
Un envoltorio `draw_col(c, label, val, vc)` ahorra tres preparaciones de argumento por sitio: **unos 200 B**,
no los 530 que hacen falta. La idea quedó medida y descartada como solución única; sirve como suma pequeña el día
que otra reduce el resto.
