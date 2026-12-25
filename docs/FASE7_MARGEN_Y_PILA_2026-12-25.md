# FASE 7/10 — recursos medidos y la pila que nadie había sumado

Fecha: 2026-12-25. ELF y desensamblado medidos: `ac791n-09af8909` (build dirigido de CI, v3.5.68).

## 1. El mapa, medido en el ELF (no estimado)

`llvm-size -A` sobre `felucca.elf`:

| sección | bytes | dirección |
|---|---|---|
| `.text` (XIP) | 577 888 | `0x02000000` |
| `.boot_blob` | 2 568 | `0x0208D000` |
| `.ram_text` | 3 576 | `0x01C75470` |
| `.c1_text` | 148 | |
| `.data` | 876 | |
| `.bss` | 87 764 | |
| `.pool` | 304 460 | `0x01C20000` |
| `.lowbuf` | 26 840 | |
| `.c1_stacks` | 7 188 | |
| `.noinit` | 15 644 | `0x01C7C000` |

Módulos con tope (del build dirigido de `09af8909`): `ui (the rest)` 132 790 / 132 800 (**10 B**),
`graph (the pages)` 116 998 / 117 000 (**2 B**), `core + unattributed` 60 378 / 60 400 (22 B),
`graph + sequencer` +454, `fx + slicer` +168, `engines` +34.

## 2. Lo que se buscó y **no** hay: tres resultados negativos, medidos

La fase pide encontrar duplicados, tablas repetidas y datos compartibles. Se midió uno por uno y todos están ya
gastados; lo digo con el número, porque un "no hay" sin medición no vale nada:

1. **Datos duplicados**: `python3 tools/dupdata.py` sobre el ELF dice **128 B** en total, y son cuatro ventanas de
   32 B *dentro de dos tablas* (`TP`, 1 524 B, y `GP`, 900 B): son entradas repetidas del propio dato, no dos
   copias que se puedan fusionar. No se recupera nada.
2. **Compresión de tablas**: el empacador ya lleva el parse óptimo (`lz4blk.compress_opt`, medido **19 649 → 19 549 B**
   sobre 22 874 B de tablas). El decodificador no cambia con eso; no queda nada por ganar ahí.
3. **Compilación**: `-Oz` para todo el árbol ya se probó (**582 052 vs 583 232 B** en el mismo árbol = 1 180 B) y se
   descartó por el costo en los caminos de audio; `gc-sections` está activo y el *identical code folding* lo rechaza
   este `ld` (está escrito en `tools/build.py`).

Además, **138 029 B de `.text` (23,9 %) no son funciones**: son pozos de literales, cadenas y tablas de salto
(`.GJTIS*`). Eso no es grasa: es el dato que el código lee.

## 3. Lo nuevo de esta fase: la pila, sumada desde el desensamblado

La pila era el único recurso sin número estático. `tools/stack_worst.py` (nuevo) lee el desensamblado del target,
suma el marco de cada función (el `sp += -N` del prólogo más los bloques `[--sp] = {...}`) y encadena las llamadas
hasta el camino más profundo:

```
python3 tools/stack_worst.py build/xc/felucca.elf --dis build/xc/felucca.dis
```

2 410 funciones, 5 756 aristas de llamada. Resultado contra lo que declara `firmware/app.ld`:

| región | tamaño | peor cadena medida | uso |
|---|---|---|---|
| pila de usuario core 0 (`_ustack_lo` 0x01C76900 .. `_ustack_top` 0x01C7A000) | 14 080 B | **4 252 B** | 30 % |
| pila de supervisor / ISR (`_sstack_lo` 0x01C7A100 .. `_sstack_top` 0x01C7C000) | 7 936 B | **1 156 B** (`fm1_alnk0_irq`) | 15 % |
| pila de usuario core 1 | 6 144 B | (mismo código de audio) | — |

La cadena más profunda del core 0 es un **cambio de preset**: `fm1_cstart → fm1_main → ui_input →
ui_input_frame → up_load → set_engine_of → fm4_load_preset → fm4_apply → fm4_convert`.

**Conclusión medida: la presión de pila no es la causa de los reinicios.** Con 30 % y 15 % de uso en el peor camino
estático, y bandas de guarda de 256 B en los dos extremos, no hay un desbordamiento de pila posible en este árbol.
Queda descartada esa hipótesis, que era la que faltaba probar.

Dato aparte: el marco más grande del firmware es `edit_param`, **3 584 B** en una sola función. Cabe de sobra, pero
es el primero a mirar si alguna vez la pila se aprieta.

## 4. Por qué esta fase no libera kilobytes

No es falta de búsqueda: es que el árbol ya pagó las tres monedas grandes (paquete de presets 10 404 → 7 680 B,
bloque de arranque comprimido, parse óptimo en las tablas) y los módulos que quedan al tope están al tope por
código vivo, no por grasa. Con `.text` a 577 888 B y tres módulos con 10, 2 y 22 B libres, el margen real de la fase
7 tiene que venir de una **fase de reparto de módulos**, no de un truco de compresión: hay 116 funciones (17 302 B)
que el mapa de `budget.py` no asigna a ningún dueño, y esa atribución es la que decide si un módulo está "lleno".

## 5. Pendientes nombrados

1. **Repartir los 17 302 B sin dueño** entre los módulos que los llaman (`tools/attr_core.py --elf`), con el
   `margin_gate.py` como juez. Eso sí crea margen de kilobytes sin tocar una línea de audio ni de UI.
2. **`edit_param` 3 584 B de marco**: candidato a bajar a un buffer de `.bss` reutilizado, sólo si la pila se aprieta.
3. **XIP libre por módulo**: 10 B y 2 B. Toda mejora visual o de página queda detrás del punto 1.
