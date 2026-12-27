# FASE EXTRA 2026-12-27 — el secuenciador más allá de 16 steps

## 1. Qué había (medido en el árbol, no supuesto)

| cosa | valor real |
|---|---|
| pasos por patrón | `NSTEP = 64` (`firmware/src/core.h:213`); el buffer `step_t step[NSTEP]` ya existe por pista |
| largo del patrón | `P_SLEN`, descriptor `PD("LEN", F_STEPS, 1, NSTEP, 16)` (`params.c:133`), por pista |
| quién lo reproduce | `len = clamp(t->p[P_SLEN], 1, NSTEP)` y el wrap en `seq_idx % len` (`seq.c`: 423, 826, 905, 1057, 1562) |
| quién lo guarda | proyecto FUN6: se guarda por pista; con el valor por defecto (16) no ocupa bytes, así que un proyecto viejo carga 16 (`tests/pattern_len_test.c`) |
| navegación del grid | `pages = (len + 15) / 16`; PAGE 1/4 y pines en el footer; `page_go()` con PGUP/PGDN; edición de steps sobre la página con las teclas (`ui_input.c:561, 585`) |
| columnas de la página PATTERN | LEN, DIV, SWING, GATE (`params.c:884`) |
| **quién escribe `P_SLEN` desde la UI** | **nadie**: `grid_edit()` toma las cuatro perillas (STEP, LANE, HIT, ACC, `ui_input.c:568`) y el grid es dueño de la página. Sólo STRETCH / REPEAT de SHAPE (`ui_tools.c:438`) y TOOLS lo tocan |

Conclusión: el secuenciador **ya reproduce y ya persiste** hasta 64 steps, y el grid **ya pagina y ya edita** más allá
del 16. Lo que faltaba era el control: la página mostraba LEN en una columna que ninguna perilla alcanzaba. Ese es el
"Length en dos pantallas" del reporte.

## 2. Qué se hizo (v3.5.100)

- `seq_len_turn(track_t *, int32_t)`: el **único** escritor del knob. Suma `d`, recorta a `[1, NSTEP]`, guarda y
  devuelve el valor. No toca los steps: un corte no borra.
  Vive en `core.h`, `static inline`: como función en `src/seq.c` costaba **36 B** de `graph + sequencer`
  (66 858 contra los 66 822 declarados, medido en el build AC791N de `f450d9c0`), y ese módulo tiene el techo
  declarado. Inline cuesta 0 B en ese módulo y el mismo código es el que corren las pruebas.
- `grid_edit()`, perilla 1 con **ACC** apretado: mueve LEN de a un step, muestra `LEN 24`, y recoge el cursor si quedó
  fuera del nuevo largo. Sin ACC, la perilla 1 sigue siendo el cursor, como antes.
- Prueba: `tests/pattern_len_test.c` suma cuatro casos que corren el escritor real (16+20 = 36, tope 64, piso 1, y la
  nota del step 20 intacta después de bajar a 12).

## 3. Lo que falta: la longitud global en GLOB

No está hecho. El costo estimado, con el mismo patrón que ya usa el árbol (`trks_ui` / `load_ui`, sin tocar el formato
de proyecto):

| pieza | bytes |
|---|---|
| entrada de página `page_t` + nombre | ~20 B |
| rama en `page_desc()` para el scope global | ~25 B |
| bucle que aplica el valor a las pistas activas | ~40 B |

Total ~85 B en `core + unattributed`, que tiene **52 B libres** en `6f80016f`. Por eso no se agregó a ciegas: primero hay
que liberar ~40 B reales en ese módulo. Candidato a medir antes de tocar: los dos `param_desc_t` estáticos repetidos y
las cadenas de una sola aparición del mismo módulo.

## 4. Pendiente de la prioridad 1 (freezes con varias pistas)

Sin causa confirmada todavía. Lo medido en las fases anteriores sigue en pie: `fm1_mc_wait` está acotado a 8 ms y
suelta el core 1 (`hal/fm1_multicore.h`), `fl_wait_ready` está acotado a 250 000 lecturas, y el tope de la pila de
supervisor ya no toca `.noinit`. Lo que **no** existe es instrumentación de bajo costo que diga qué pista, motor o voz
gasta el tiempo por bloque: `felucca_dbg` lleva mitades y etapa, no costo por motor.
