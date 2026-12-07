# Fase: INT vuelve a mover ANALOG > FLT (v3.3.32)

Fecha: 2026-12-07. Archivo: `firmware/src/ui_graph.c`, `graph_analog_flt()`.

## El bug

`ANALOG > FLT` tiene cuatro tarjetas: **CUT, RES, DRIVE, INT**. El gráfico del panel dibujaba tres de ellas:

```c
int32_t cut = clamp(t->p[P_E4], 0, 127), res = clamp(t->p[P_E5], 0, 127);
int32_t drv = clamp(t->p[P_E6], 0, 127);
```

`P_E7` no aparecía. INT es el **intervalo del oscilador 2 en semitonos** (`eng_analog.c`: `{"INT", F_SEMI, -24, 24, 0}`,
y el motor lo usa como `cents_inc(m->pitch16 + p[P_E7] * 16, ...)`). Girar la perilla cambiaba el número de la
tarjeta y no un solo píxel del panel: la página dejó de contestar a esa perilla cuando el panel se recortó.

## El arreglo, y por qué no es una segunda curva

La reacción obvia —una segunda traza, el oscilador 2 pasado por el mismo filtro— es exactamente el trabajo por
píxel que este panel no puede pagar: sería un segundo lazo de 217 segmentos con su one-pole, su resonancia y su
clamp. En su lugar, INT mueve un **elemento de estado**, que es lo que el valor significa:

```c
cv_line_t(x0, mid + amp + 8, x0 + 216, mid + amp + 8, T_RAISE, 1);                 /* la regla: el 0 de osc 2 */
cv_line_t(x0 + 108 + itv * 9 / 2, mid + amp + 4, x0 + 108 + itv * 9 / 2, mid + amp + 11, c, 2);   /* INT */
```

Dos líneas: una regla sobre el pie del panel con el centro en 0 semitonos, y un tick de acento en la posición que
INT le da a osc 2 (±24 st cubren los 216 px de la traza). A `+7 st` el tick cae a la derecha del centro; a `-24 st`
en el extremo izquierdo. La curva del filtro no se toca: sigue siendo la misma, un solo lazo.

## Lo que además se pagó

La vuelta calculaba `mid - y * amp / 32767` **dos veces por píxel** (una para el segmento y otra para `py`). Ahora
sale una vez, en `yp`. La página dibuja lo mismo y cuesta menos, que es lo que deja lugar para la regla.

## Medición

- **Cara**: HOST x86 (`ui_render`), `QG_DUMP_NAME=edit_analog2` con INT `+7 st` y con `-24 st`: el tick se mueve.
- **Costo**: `.text` de `graph_analog_flt` en el ELF del build AC791N de CI. Antes de esta fase, en el ELF de
  v3.3.31, medía **206 B** (`llvm-nm -S`, 0xCE); en el ELF de este commit (`ac791n-c5371fa6`) mide **250 B**
  (0xFA): **+44 B**. El mapa sigue arriba de sus pisos: XIP 2 062 libres de 584 306 (piso 2 048), RAM 4 792,
  POOL 9 312, LOWBUF 1 172, calls reach 8 748 B.

Ninguna unidad física participó: todo esto es HOST x86 y build de CI.
