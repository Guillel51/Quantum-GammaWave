# Optimización estructural, XIP y gráficas — auditoría medida y lo que se cambió

Fecha: 2026-11-28. Base: v2.24.1 (`edf98bbd`). Entrega: **v2.25.0**.

Clases de medición: **build AC791N** = `./build.sh` con el toolchain `pi32v2` (secciones del linker, `nm`,
`resource_map.py`, `target_budget.py`); **host x86-64** = suite de host y `ui_render`; **WASM** = emulador.
No hay FM-1 física en este entorno: ningún número de aquí es un ciclo de la unidad.

## 1. Línea base (v2.24.1, compilación limpia)

| | valor |
|---|---|
| XIP | 573 068 B (código 454 140 + constantes 118 928) |
| imagen / slot | 577 848 B de 583 612 (5 764 B libres) |
| `.data+.bss` | 90 624 B de 98 304 (7 680 libres) |
| POOL | 303 836 B (spare 16 672) |
| LOWBUF | 28 408 B de 32 768 |
| NOINIT | 15 620 de 15 696 (76 libres) |
| RAMTEXT | 12 916 de 17 408 (4 492 libres) |

Los cinco objetos más grandes de XIP, tal como los pone el linker:

| objeto | XIP |
|---|---|
| `ui_input_frame` | 30 358 B |
| `fm1_main` | 18 046 B |
| `draw_columns` | 14 124 B |
| `graph_tech` | 9 684 B |
| `gen_make` | 9 588 B |

Y en RAM: `cv_buf` 59 520 B, `rv_buf` 32 768, `sl_buf` 32 768, `dly_buf` 131 072 (`.pool`), `trk` 10 584,
`proj_scratch` 9 644, `sec_stage` 9 446, `undo_st` 7 680, `up_bank` 6 160, `eng_arena` 7 296.

## 2. Qué se investigó y por qué no se tocó

La regla de la fase es "no dividir funciones por estética: medir el resultado real del compilador y del linker".
Esto es lo que la medición dice de cada candidato:

- **`ui_input_frame` (30 358 B), `fm1_main` (18 046), `draw_columns` (14 124), `graph_tech` (9 684).** Son
  funciones de despacho: su tamaño es el de sus ramas, no el de una estructura repetida. Partirlas en funciones más
  pequeñas **no reduce el total** (el mismo código se emite una vez) y sí añade llamadas en caminos que se ejecutan
  en cada evento o en cada fotograma; el único efecto medible sería gastar XIP en los saltos. No se partieron.
- **Duplicaciones reales.** `clamp` aparece definida como `static` en nueve archivos y `sine_i` en cinco, pero el
  compilador ya sólo emite las copias que no consigue inlinear: son funciones de 3 instrucciones y consolidarlas
  (una función no estática) las convierte en **llamadas por muestra** en caminos DSP calientes. El ahorro medido de
  hacerlo no compensa el coste en el bloque de audio, así que se dejó como está.
- **Constantes y estructuras en `.pool`.** `resource_map.py` desglosa `.pool` (303 836 B usados, 16 672 de spare):
  son buffers de audio (`dly_buf`, `cv_buf`, `rv_buf`, `sl_buf`) que no se pueden solapar sin cambiar latencias o
  calidad, que la fase prohíbe expresamente reducir. Los `_PRESETS` por motor ya se compactaron en v2.21.0 y no se
  repiten aquí.
- **Buffers `.bss` que podrían compartirse.** `proj_scratch` (9 644) y `proj_slot` (`.noinit`, 15 360) tienen vidas
  que se solapan en la ruta de backup/restore del editor (`editor_backup.c` usa las dos a la vez), y `sec_stage` se
  usa mientras `proj_scratch` está vivo. Un `union` ahí sería un fallo silencioso, no una optimización: no se hizo.
- **Código de inicialización.** Las tablas generadas (`build/gen/*.h`) se construyen en tiempo de compilación; el
  código de arranque que queda (`settings_init`, `wt_gen_init`) se ejecuta una vez y ocupa unos cientos de bytes. La
  ventana `RAMTEXT` (4 492 B libres) permitiría moverlo, pero eso **gasta RAM para ganar flash**: no es una ganancia
  neta y no se hizo sin una medición que lo justifique.

**Conclusión honesta:** esta fase **no** recuperó XIP ni RAM. El cambio que sí se entrega (§3) cuesta 144 B de XIP
y devuelve trabajo de CPU y legibilidad. Inventar una cifra de ahorro no es una opción (AGENTS.md §4).

## 3. Lo que se cambió: las gráficas de pila (`ui_graph.c qz_curve`)

`qz_curve` es el motor compartido de ENV, ENV DEST, la pila del LFO, MOD y TILT: todo lo que dibuja una curva en
profundidad pasa por aquí, así que un arreglo en él vale para todas las gráficas de esa familia.

1. **El piso de la curva frontal es un degradado de tres filas.** Antes eran dos filas de un solo color plano: al
   lado de un ataque corto —donde la curva es un borde vertical limpio— el piso se leía como una barra que termina en
   seco. Ahora es la tinta del frente y dos mezclas más hacia el fondo de la página (`ux_mix(T_BG, …)`, el mismo
   criterio que usan las capas de atrás; MONO sigue negro, PAPER se disuelve en su papel), y la tercera fila no se
   dibuja si sale del recuadro que la página dio a la pila.
2. **El tramo casi vertical es sólo de la capa frontal.** Las cinco capas de atrás tomaban el mismo atajo, así que un
   ataque corto dibujaba un peine de seis barras verticales detrás del borde frontal: eso era el "se pixelea" que
   quedaba en ENV. Ahora la capa que el usuario edita conserva el borde vertical limpio y las de atrás se interpolan
   como cualquier segmento: la pila se lee como cinco curvas que retroceden.
3. **La división por muestra se intentó quitar y se revirtió, con el gate como evidencia.** `sw / (QZ_N - 1)` en la
   x de cada muestra son 162 divisiones por capa (972 por fotograma) en un núcleo donde dividir es una llamada.
   Sacarla del bucle cambia los píxeles: `i * sw / (QZ_N - 1)` redondea después del producto, `i * (sw / (QZ_N - 1))`
   trunca, las columnas se mueven hasta un píxel y las capas de atrás dejan de cerrar su parte plana con el release.
   `tests/ui_pixels.py` lo reportó en **42 frames** y la imagen revisada lo confirmó; se revirtió. Queda anotado en
   el código para que no se reintente a ciegas: no es un intercambio que valga la pena.

**Verificación visual**: `build/ui_new/ppm/GREY_env.ppm` antes y después (revisados a mano, 3×), lint de alineación
0 hallazgos, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris/neutro. Referencia de píxeles
rebasada **después** de revisar los 90 frames que cambian (ENV y ENV DEST en 22 paletas × estilos, más splash y
ABOUT por la versión).

## 4. Después (v2.25.0, compilación limpia)

| | v2.24.1 | v2.25.0 | Δ |
|---|---|---|---|
| XIP | 573 068 B | **573 212 B** | +144 B |
| imagen / libre | 577 848 / 5 764 B | **577 992 / 5 620 B** | +144 B |
| `.data+.bss` | 90 624 B | **90 624 B** | 0 |
| POOL / spare | 303 836 / 16 672 | **303 836 / 16 672** | 0 |
| LOWBUF | 28 408 | **28 408** | 0 |
| `BLOCK_PATH` / `FM6_PATH` / `phase_render` / `noise_render` | 34 529 / 404 / 100 / 218 | sin cambio | 0 |

El sonido no se toca: `tests/regress` (renders dorados) y `tests/param_sweep_test` tienen que salir idénticos, y la
pila de gráficas no está en la ruta de audio.

## 5. Para la siguiente fase (medido, no prometido)

- `ui_input_frame` y `fm1_main` no son el objetivo: son despachos. El gasto real está en `draw_columns` (14 124) y
  `graph_tech` (9 684), que calculan geometría y gradientes por página; una tabla de geometría compartida sería el
  camino, y necesita su propia revisión de píxeles.
- La ventana `RAMTEXT` con 4 492 B libres es el único sitio donde mover código de arranque **no** cuesta RAM real,
  pero hay que demostrar que no se paga en tiempo de arranque.
- `NOINIT` está a 76 B del borde: cualquier objeto nuevo ahí necesita revisar esa ventana primero.
