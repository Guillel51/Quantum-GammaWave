# FASE 1/10 — LOS BYTES DE `ui (the rest)` Y EL GUARD DEL ROLL (2026-12-27)

Pregunta de la fase: liberar al menos **40 B** en `ui (the rest)` y con ellos meter el guard del roll (una sola
lectura de `lock_held()` y un recorrido de bits acotado). Medición antes y después de cada intento, gate AC791N,
sin tocar topes.

## 1. Punto de partida, medido

| Estado | `ui (the rest)` | Libre sobre el tope (132 890) |
|---|---|---|
| `1e8bd0b0` (limpio, sin guard) | **132 888** | **2 B** |
| con guard, recorrido por desplazamiento (fase 7) | 132 920 | −30 |
| con guard, desplazamiento por variable + cota | 132 936 | −46 |

El guard cuesta **32 B** en su versión más barata: pasar de un recorrido que el compilador ya generaba bien a una
lectura única más un recorrido que mueve el propio word. Para dejarlo dentro y con 40 B libres hacen falta **74 B**
nuevos, no 40.

## 2. Intentos, cada uno medido en el ELF AC791N

| # | Cambio | `ui (the rest)` | Neto | Resultado |
|---|---|---|---|---|
| 1 | `lock_held()` con `noinline` (se creía copiada en 5 sitios) | **132 920** | **0 B** | no recupera nada: la función ya no se copiaba, el compilador ya emitía un cuerpo y llamadas |
| 2 | `lock_low`: el primer paso tomado se fija dentro del bucle que arma la máscara, y el dibujo deja de recorrer el word | **132 926** | +6 B | peor: el store por vuelta y el compare dentro del bucle cuestan más de lo que el recorrido ahorraba |
| 3 | `slot_label_q()`, cuerpo compartido por los diálogos OVERWRITE y ERASE | incluido en el 132 926 | +6 B | no compensa el costo de la llamada |

Números crudos: `core + unattributed` pasó de 60 674 a 60 686 con los tres cambios juntos (dos stores más en el
camino del cuelgue no, en el del input). Imagen XIP: 580 892 (+48 sobre el build de `1e8bd0b0`).

**Ninguna de las tres libera bytes.** La conclusión es la contraria a la hipótesis de partida: en esta ventana no hay
duplicación que cobrar, porque el compilador ya deduplica los cuerpos y las copias que quedan son las llamadas. Por
eso los tres intentos se revirtieron en `918db136` y el árbol volvió a su estado verde (132 888 de 132 890).

## 3. Qué haría falta de verdad

1. **Bajar el costo del guard a ~0**, no liberar bytes: el recorrido del primer bit se puede eliminar del todo si el
   dato sale de donde ya se conoce (`lock_low`), pero medido cuesta +6 B en vez de ahorrar 32. La razón es que el
   bucle que arma la máscara corre 27 veces por vuelta y el compare nuevo está dentro.
2. **Sacar código de la ventana por atribución, no por tamaño**: `ui (the rest)` incluye `gfx.c`, `icons.c`, `lcd.c`
   y `announce.c`. Mover una función *definida* en esos archivos a un módulo con margen (por ejemplo `engines`, con
   270 B libres) cambia la atribución sin cambiar el binario. Es legal y es la vía con más recorrido: hay que
   elegir una función de dibujo que no sea de las calientes y que no dependa de estáticos de su archivo.
3. **Recortar de verdad** en la ventana: 40 B son, por ejemplo, un `if` de tres ramas que se puede tabular. No se
   encontró ninguna en esta pasada; la búsqueda automática de tres líneas repetidas y de cuerpos idénticos no
   encontró duplicados en la ventana.

## 4. Estado del guard del roll

**No entra.** El cuelgue que cierra está descrito y sigue sin arreglar: en el roll con un paso tomado, el dibujo
llamaba a `lock_held()` dos veces y, si una tecla se soltaba entre las dos lecturas, la segunda valía cero y el
recorrido de bits no terminaba (stage 5 DRAW). Hay dos caminos, en este orden: (a) mover 74 B de la ventana por
atribución, (b) cambiar el guard por una forma que no agregue código — por ejemplo, hacer que `lock_held()`
devuelva el paso ya resuelto a través de un campo que el dibujo no tenga que escanear, midiendo su costo real en
el bucle de 27 teclas.

Todo lo de este documento está medido en el job `AC791N build + memory budgets + manifest`; ningún tope, piso ni
reserva se movió.
