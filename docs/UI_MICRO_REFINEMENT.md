# Fase 8/12 — refinamiento visual puntual

Fecha: 2026-12-29. Versión que entrega: **ninguna; el firmware queda en v3.6.17**. Esta fase eligió su mejora, la midió y
la dejó escrita con su causa a medio demostrar: **no se implementó**, y este documento dice exactamente por qué en vez de
declarar un cambio que no pasó su verificación.

## 1. El candidato elegido: el parpadeo de la tarjeta de FX

De los diez candidatos del enunciado, el de más valor inmediato es el hallazgo que la fase 7/12 midió y no pudo
arreglar: **en la página FX, al girar KNOB 1, la tarjeta DIST cambia de color durante un frame y vuelve al siguiente**
(693 px, caja (4,40)-(57,56), detentes 2 y 3). Es lo único de la lista que cumple las tres condiciones a la vez:
se ve al instante, está medido y no pide diseño nuevo.

### Lo que el frame dice, medido

Comparando los tres frames del caso (`build/flicker/fx_2_{0,1,2}.ppm`, HOST, determinista) en la caja del hallazgo:

| Fila | Frame antes | Frame del detente | Frame después |
|---|---|---|---|
| 40 | (65,194,205) | (65,230,8) | (65,194,205) |
| 47 | (0,161,205) | (0,198,8) | (0,161,205) |
| 55 | (230,129,131) | (230,161,197) | (230,129,131) |

**No es un borrado: es un cambio de color.** El píxel no pasa al fondo y vuelve; pasa a *otro tono* — un verde donde
había un cian — y regresa. Eso descarta las dos causas que un parpadeo de este tipo suele tener (banda borrada y
redibujada; dos escrituras del mismo elemento en un frame) y apunta al tinte del glifo y de la barra: `heat_col()` y
`ux_ground_at()` mezclan el color con el nivel, y el nivel que leen (`bus[0]`/`send[0]`, o sea `t->vu` y
`fx_vu[...]`) cambia de un frame al siguiente por el balístico del medidor, no por el mando.

**Lo que falta para arreglarlo**: confirmar si el `heat0` de la tarjeta se calcula con el valor del mando (que no vuelve)
o con el medidor (que sí vuelve), y en el segundo caso pintar el glifo con un tinte estable y dejar el nivel solo en la
barra. Es un cambio de dos o tres líneas en `graph_fx` (`ui_graph.c`, la zona del glifo y de `gw_segbar`), sin diseño
nuevo y sin adorno: el mismo glifo, el mismo alto, el mismo gradiente.

## 2. Correcciones menores asociadas (no implementadas)

- **GLOBAL, 18 px en (124,2)-(133,15)**, detente 1: ocho filas del header. Mismo tipo de hallazgo, sin causa aún.
- **ENV, 1 px en (26,53)**, detente 4: un píxel del trazo.

Las tres están en `tests/ui_flicker_test.c` con su **techo** (`out_ok`): 693 / 18 / 1. Un empeoramiento falla; un
arreglo baja el techo y deja el test más estricto que antes.

## 3. Por qué no se implementó en esta sesión

Un cambio de píxeles no se cierra con "compila y parece bien". La regla del proyecto es que la línea base de píxeles
la genera el **runner de CI** (`ubuntu-24.04`), porque este host dibuja 518 de 7 505 frames un paso de tono distintos
(AGENTS §10). El ciclo completo es: empujar, ver `UI pixels` en rojo en ese commit, `tools/ui_baseline.py fetch`
(dispara `host tests`, espera, verifica el commit, compara, firma), empujar la lista y esperar otra corrida — del orden
de dos horas de CI, más que la ventana de esta sesión. Escribir el cambio y dejarlo sin esa verificación sería
declarar una validación que no se corrió.

**Y hay un tope de memoria encima**: `graph (the pages)` está exactamente en su cap de 120 064 B (0 B libres) desde
v3.6.14. Un arreglo de dos líneas que añada código a `graph_fx` no entra sin liberar bytes primero, y mover caps está
prohibido por la fase.

## 4. Coste estimado de la mejora (para la sesión que la implemente)

| Recurso | Estimado | Cómo se mide |
|---|---|---|
| XIP | 0 a +24 B en `graph (the pages)` — **hoy no hay 0 B**, hay que liberarlos | `tools/part_cost.py` sobre el ELF del build |
| RAM | 0 B (no hay estado nuevo: el tinte se calcula de lo que ya se lee) | `resource_map.py` |
| CPU | 0 por frame: se pinta cuando la firma de la página cambia, como ahora | `tests/frame_bench` |
| Píxeles | los mismos 693 px, en el color que corresponde | `ui_flicker_test.c` (techo baja a 0) |
| FPS | no medible sin unidad | — |

## 5. Lo que sí queda de esta fase

- El hallazgo, **acotado**: no es un borrado, es un cambio de tinte, y eso reduce el problema a un cálculo de color.
- El instrumento que lo prueba, con techo por pantalla (13 pantallas desde la fase 7/12).
- El criterio de aceptación escrito: el techo de `fx` baja de 693 a 0, `env` de 1 a 0 y `global` de 18 a 0, y los
  frames asentados no cambian (la referencia son los 7 601 frames del runner).

## 6. Pendientes que pasan a la fase siguiente

1. **Implementar el tinte estable del glifo de FX** y bajar el techo a 0 con el ciclo de línea base de CI.
2. **Causa de GLOBAL (18 px) y ENV (1 px)**: mismo instrumento, mismo procedimiento.
3. **Liberar bytes de `graph (the pages)`**: sin eso no entra ningún arreglo de dibujo, ni el feedback de parámetro,
   ni la duración de nota, ni la sección de diagnóstico de ABOUT.
