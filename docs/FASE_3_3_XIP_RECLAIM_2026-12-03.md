# FASE 3/3 bis (2026-12-03) — 512 B de código XIP recuperados: el `switch` de `draw_graph`, medido y consolidado

Versión `v2.42.28`. Clase de medida: **build AC791N** (el mapa y las ventanas que imprime `tools/build.py`;
`readelf` sobre `build/felucca.elf`) y **host x86** (golden renders de 3 481 fotogramas). Ninguna medida es de una
unidad FM-1. No hay FM-1 en este entorno.

---

## 1. Antes de tocar nada: qué cuesta de verdad el `switch`

`draw_graph()` tenía 45 ramas. Dos experimentos, cada uno un build completo, para saber dónde está el peso:

| experimento | XIP código | qué dice |
|---|---|---|
| baseline `v2.42.27` | 466 452 | — |
| `switch` sustituido por una sola llamada | 391 636 | **−74 816 B**: eso son las funciones de gráfico que el `switch` mantiene vivas, no el despacho. `gc-sections` se las lleva enteras cuando nadie las referencia |
| despacho por tabla (implementado) | 465 940 | **−512 B**, con todas las funciones vivas y los 3 481 fotogramas idénticos |

Conclusión medida: consolidar el despacho da **cientos de bytes**, no decenas de miles. Liberar kilobytes de aquí
exigiría reescribir las funciones de dibujo (los 74,8 KB), no la selección.

## 2. Lo que se hizo

Treinta y cinco de las 45 ramas hacían lo mismo: fijar `cv_oy`, llamar a una función con `(t, c)` y salir. Ahora
son **una tabla** (`GR_TAB`: código, si el gráfico va en la escala de 100 px o en el panel entero, y la función),
una búsqueda lineal de 35 entradas y un `goto gr_done` que salta al resto. El `switch` queda con las 8 ramas que
de verdad difieren: `DXIMG` (elige entre colonia y espejo), `CHANCE`, `ROLL`/`SHAPE` (pista de batería o piano
roll), `FMOP`/`FMOP2`/`FMENV` (guardadas por `fop_ok()`), `DXSND` (colonia con carril) y el `default` (que lee el
título y el ámbito para MASTER, MSTEREO, los motores y el being).

Para que la tabla tenga una sola firma, 18 funciones de dibujo pasan a `(const track_t *, uint16_t)` (las que no
usaban los argumentos los ignoran; las que ya usaban `t` o `c` conservan ese nombre y reciben el otro). Nada de
casts de puntero a función: un tipo, una llamada.

## 3. Mapa antes / después (build AC791N)

| medida | antes (`v2.42.27`, worktree limpio en `504d76b2`) | después (`v2.42.28`) | delta |
|---|---|---|---|
| `.text` (mapa, sección entera) | `0x8CD70` (576 368) | `0x8CC88` (576 136) | **−232 B** |
| XIP código (hasta `_ecode`) | 466 452 | 465 940 | **−512 B** |
| XIP constantes (`_ecode.._etext`) | 110 428 | 110 708 | +280 B (la tabla: 35 × 8 B) |
| Imagen en el slot | 581 672 | 581 440 | **−232 B** |
| Libre para la imagen | 2 634 | **2 866** | +232 |
| Margen de llamada (`reach`, suelo 8 192) | 8 220 | **8 732** | **+512** |
| RAM `.data+.bss` | 94 048 | 94 048 | 0 |
| RAMTEXT / POOL / LOWBUF / NOINIT | 10 084 / 10 016 libre / 1 356 libre / 0 | idénticos | 0 |

El mapa se generó dos veces sobre el mismo árbol y la misma toolchain: el baseline en un worktree aparte
(`git worktree add /tmp/qgbase 504d76b2`) para que el "antes" no fuera una resta a mano.

## 4. Qué abre

El margen de código pasa de **28 B a 540 B** (8 732 − 8 192), y la imagen tiene **2 866 B** libres (suelo 2 048 →
818 gastables). Una página plana con su gráfico —el caso DIST medido en la FASE 2/3 costaba 616 B de código y
~600 B de imagen— **sigue sin entrar entera**; un gráfico de hasta ~500 B sí. La segunda pasada para abrir las 23
páginas tiene que atacar las funciones de dibujo: ahí están los 74,8 KB que el experimento del §1 dejó a la vista.

## 5. Verificación

- Golden renders: **3 481 fotogramas idénticos** a `tests/ui_pixels.txt` después del cambio (el despacho elige la
  misma función y el mismo `cv_oy` para cada página).
- Barrido de pantallas: 218 × 22 paletas, **0 hallazgos de lint**, 4 262 471 medidas de alineación, 0 fuera.
- `ui_test` completo y la suite de host: los mismos resultados que en `v2.42.27` (los dos fallos abiertos siguen
  siendo los de `MONO/edit_phase` y la placa de DLY, documentados en `FASE_3_3_CIERRE`).
