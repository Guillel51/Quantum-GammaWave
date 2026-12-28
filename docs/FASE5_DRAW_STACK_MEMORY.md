# FASE 5/10 — DRAW, STACK Y MEMORIA (2026-12-28)

Estado: `main` = `2dd007cf` al cerrar. Clases de evidencia: **HOST** (x86-64, clang 23), **firmware AC791N**
(ELF y desensamblado del CI), **física** (no hubo: no se escribió el FM-1).

## 1. Stack: de dónde salían los 3 608 B de `edit_param`

Medido con `tools/stack_worst.py` sobre el ELF AC791N de CI (`ac791n`, commit `b5a894a0`):

```
stack_worst: 2411 functions, 5764 call edges
largest frames:  3608 edit_param (1 calls)   2616 ed_handle   1368 fm1_main   1168 ui_input_frame
deepest chains:  4288 fm1_cstart -> fm1_main -> ui_input -> ui_input_frame -> up_load -> ... -> fm4_convert
```

El desensamblado lo confirma: `edit_param` abre `[--sp] = {rets, r15-r4}` y después `sp += -3556`, con referencias
a `sp + 3536`. Es **7 040 B de código** con 191 llamadas: el compilador había **inlineado los manejadores de rama**
(`comp_knob`, `dx_knob`, `ev_knob`, `shape_knob`, `dx_kit3_knob`) dentro del despachador. El marco medido no era el
de `edit_param`: era la **unión de los locales de todas sus ramas**. Un giro de encoder que sólo movía un paso de
CHANCE reservaba igual 3 556 B.

**Corrección (`ec41681e`):** `comp_knob` y `shape_knob` son `__attribute__((noinline))`. Tienen un solo llamador
(`edit_param`), así que no se duplica código: el cuerpo sale del despachador y paga su propio marco cuando se usa.

Lo que esto cambia y lo que no: la **peor cadena** no baja (la rama más grande sigue costando lo mismo cuando corre),
pero las ramas **pequeñas** dejan de reservar 3,5 KB. El marco de `edit_param` y el de cada manejador se miden en el
ELF del CI; este documento no declara una cifra que no se haya leído del ELF.

`ed_handle` (2 616 B) y `fm1_main` (1 368 B) quedan como estaban: son un solo cuerpo con sus propios locales, sin
ramas inlinadas, y la cadena más profunda (4 288 / 14 080 = 30,5 %) no los incluye.

## 2. Bug real de memoria/UB encontrado por el fuzzer

`tests/fuzz_proj.c` bajo **ASan + UBSan** (`-fno-sanitize-recover=undefined`) abortó con:

```
firmware/src/fm6_core.c:524:36: runtime error: left shift of negative value -7
firmware/src/fm6_core.c:524:36: runtime error: left shift of negative value -124   (seed 11)
```

La línea era `ol = (ol > 127 ? 127 : ol) << 5;` en `fm6_note_init()`: el nivel de operador del motor **FM6**.
`fm6_scaleout() + fm6_scale_level()` puede dar negativo, y el desplazamiento de un entero negativo es **comportamiento
indefinido** en C. Afecta a **cada nota de cada preset FM6**, es decir al motor más usado del instrumento, y el
compilador puede dar cualquier resultado.

**Corrección (`2dd007cf`):** `ol = clamp(ol, 0, 127) << 5;`. La línea siguiente ya recortaba el resultado a 0, así
que el valor es idéntico para toda entrada; lo que desaparece es la operación indefinida. Verificado después:
`fuzz_proj 20000 7` → *ok, 2 099 importados*; `fuzz_proj 60000 11` → *ok, 6 126 importados*. **80 000 iteraciones
limpias.**

## 3. DRAW: lo que se revisó y lo que no se repitió

- `ui_draw.c`, `gfx.c`, `draw_graph`, `graph_pop_plate`, `draw_columns`, `draw_layer`: se leyeron los despachadores y
  la ruta del frame. `graph_pop_plate` tiene **dos llamadores** (`ui_graph.c:4993`, `5009`) y no hay índice calculado
  a partir del estado: no se le atribuye causalidad sin una regresión que la muestre (regla 7 de la fase).
- **La lectura de flash dentro del render ya no existe**: `graph_project_used()` sólo lee la caché
  (`graph_pname_mask`); el único lector de la NOR es `graph_bank_refresh()`, llamado desde el bucle principal
  (`main.c:758`) y nunca desde una función de dibujo. Queda un detalle: si la caché está fría y un dibujo pregunta
  antes de que el bucle la llene, `graph_project_used()` la llena ahí mismo una vez (`if (!graph_pname_ready)`). En la
  unidad el bucle la llena antes del primer frame; en un banco de pruebas sin bucle, esa primera lectura es la que
  mantiene la pantalla correcta. **No se cambió:** cambiarla alteraría los frames dorados y no hay defecto demostrado.

## 4. Pruebas ejecutadas (HOST)

| Prueba | Resultado |
|---|---|
| `tests/irq_pairs_test.py` (fase anterior, sigue verde) | 16 sitios, todos cierran la máscara |
| `tests/fuzz_ed.c` (ASan+UBSan, 20 000, seed 7) | *fuzz ok: 18 777 frames, 1 223 raw packets* |
| `tests/fuzz_proj.c` (ASan+UBSan, 20 000/7 y 60 000/11) | limpio **después** del arreglo; antes abortaba en la línea 524 |
| `tests/audio_sup_test.c` | 55 628 comprobaciones, 0 fallos |

No ejecutados aquí: la barrida de píxeles (`ui_render`, que necesita el clang de CI para que la referencia coincida),
el build AC791N y el soak. `ui_test` no termina la compilación en este host dentro del tiempo de una respuesta.

## 5. Recursos

Antes y después se miden en el ELF del CI de `ec41681e` y `2dd007cf`: `ec41681e` sólo mueve cuerpos entre funciones del
mismo archivo (`ui (el resto)`), `2dd007cf` cambia un compare/select por `clamp`, que ya existe en la imagen. Ningún
tope, reserva ni umbral se movió. `core + unattributed` sigue **+78 B** sobre su tope y por eso no hay release.

## 6. Riesgo residual

1. El stack de `edit_param` mejora en las ramas pequeñas; la peor rama no cambia.
2. El resto de los manejadores (`dx_knob`, `ev_knob`, `dx_kit3_knob`) siguen inlineados: sus archivos (`ui_dx.c`,
   `ui_events.c`) se cobran en `graph (the pages)`, que está en **117 020 / 117 020 (0 B libres)**. Moverlos pide bytes
   que ese módulo no tiene.
3. La medición real de stack en la unidad (pintado + `stack` por consola) sigue pendiente.

## 7. Commits

- `ec41681e` — `comp_knob`/`shape_knob` con marco propio.
- `2dd007cf` — recorte bajo cero antes del desplazamiento en `fm6_note_init` (UB), encontrado por `fuzz_proj`.
