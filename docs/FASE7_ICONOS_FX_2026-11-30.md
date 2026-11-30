# FASE 7/9 — Los mini iconos de FX > DELAY: qué se movía de verdad, y por qué

Fecha: 2026-11-30 · Rama: `main` · Alcance de este commit: **el bug prioritario (§1) y su prueba**.

## 1. El informe

> "Los mini iconos de `FX > DLY` (página 1/3 y 2/3) se tambalean, vibran y se mueven erráticamente. No confundir el
> movimiento deseado de una animación con un defecto de posicionamiento."

## 2. Lo primero fue separar "se mueve" de "se mueve mal": dónde cambia un píxel

No se asumió que `param_icon()` fuera la causa (su asignación es constante por etiqueta). Se instrumentó el
banco de píxeles para decir **en qué filas** cambia la pantalla entre dos fotogramas consecutivos, con el reloj
avanzado 40 ms (`firmware/src` compilado en host x86-64, `tests/ui_render.c`):

```
dly   frame 0: y0-39 0   y40-79 0   y80-119 0   y120-159 0   y160-199 118   y200-239 0
dly2  frame 2: y0-39 0   y40-79 0   y80-119 0   y120-159 0   y160-199 192   y200-239 0
```

- **Las cuatro tarjetas no cambian ni un píxel** (filas 13..69: 0 cambios). Los iconos de 12 px de `param_icon()`
  y `draw_column()` están quietos: `param_icon()` es constante por etiqueta, el icono entra en la clave de caché
  de la tarjeta, y la tira que se repinta al girar un mando (`ROLL_Y` 20 .. 37) empieza **debajo** del icono
  (filas 19..30), así que no lo toca. Descartado con medición, no por lectura.
- El único cambio está en una caja de **17 × 19 px** en `(203, 163)`: el cuadro del ángulo inferior derecho del
  panel. Y cambia **en las dos páginas**, en todos los fotogramas.

## 3. La causa: el emblema del modelo se dibujaba con un diente de sierra de cuatro fotogramas

Esa caja es `fx_emblem()` (`firmware/src/ui_tech.c`), el emblema del modelo del bus (26 px), que la página DELAY
dibuja con la forma del *tipo* de delay: `ping ? 12 : DTYPE ? 10 : 11` → por defecto **11 (ANALOG)**; DIGITAL es
la 10. Las dos tomaban su geometría del contador de fotogramas:

```c
int32_t ph = (int32_t)(ui.frame & 63u);
case 10:  q = s - 8 - i * 4 - (int32_t)(ph & 3u);            /* el tamaño del túnel, 0..3 px por frame */
case 11:  cv_rrect(..., y + (s - q) / 2 + (int32_t)(ph & 3u) - 1, ...);   /* la fila, -1..+2 px por frame */
```

`ph & 3` no es una animación: es un **diente de sierra que repite cada cuatro fotogramas**. A 25 fps el túnel
saltaba 1..3 px veinticinco veces por segundo — un temblor, no una respiración. La prueba lo midió: **518 píxeles
distintos por cada cinco fotogramas** en la caja del emblema, en las dos páginas. No era el `param_icon`, ni el
centrado por tinta, ni el repintado parcial, ni la paleta.

## 4. El arreglo

La geometría del emblema es **fija** y lo que se mueve es el calor a lo largo del túnel, que sólo se mueve cuando el
bus suena: `hot` es el retorno real del efecto (`fx_dly_gen` en DELAY, `rev_act` en reverb), que `fx.c` publica.
Con el bus en silencio, dos fotogramas son **los mismos píxeles**; con el tren de ecos corriendo, el emblema cambia
al pasar cada repetición. Eso es "movimiento cuando corresponde" y posición estable siempre.

El cambio es de dos líneas por caso (`ui_tech.c`, casos 10 y 11) y **no toca ni un píxel de los fotogramas
quietos**: `tests/ui_pixels.py` sigue dando **3 449 frames idénticos** a la base, porque en el instante que el
barrido dibuja, `ui.frame & 3 == 1` hacía que el código viejo coincidiera con el nuevo. Es decir: la corrección no
cambia cómo se ve la pantalla quieta, sólo deja de moverla cuando nadie la está moviendo.

## 5. La prueba (§8 del encargo, en la parte que toca a este bug)

`tests/ui_render.c --fxicons`, conectado a `tests/run_tests.sh`:

| comprobación | antes | después |
|---|---:|---:|
| `dly`: el emblema mantiene su posición, cinco fotogramas, **las 22 paletas** | **518 px movidos → FAIL** | **0 px → ok** |
| `dly2`: ídem | **518 px → FAIL** | **0 px → ok** |
| `dly` / `dly2`: el emblema responde a la repetición viva (`fx_dly_gen` 2 → 5) | 122 px | **40 / 43 px → ok** |
| las cuatro tarjetas de cada pantalla FX (15 pantallas): quietas entre fotogramas | 0 px | 0 px → ok |

La fila "antes" no es una estimación: se midió volviendo a poner el código viejo y corriendo la prueba, que falló
con 518 px. Una prueba que no puede fallar no es una prueba.

## 6. Lo que este commit NO hace, y por qué

El encargo de FASE 7 tiene ocho partes. Ésta entrega la §1 (el bug prioritario) y su prueba. Las demás siguen
abiertas, y conviene decir por qué en vez de dar por hecho lo que no está:

- **§2–§3 (rediseño de los mini iconos y extensión al resto de FX)**: cada icono o animación nueva es código y
  bytes de XIP, y **el árbol sigue 6 804 B por encima del slot de la app** (`docs/ESTADO_PLAN_9_FASES_2026-11-30.md`
  §3–§4). Se puede diseñar y medir en host, pero no enlazar: lo que no enlaza no se puede entregar como firmware.
- **§4 (rediseño general de FX, línea de reverb que salta al tocar, textos redundantes)**: la línea de reverb que
  salta es un caso del mismo patrón que este bug (geometría derivada de un contador) y está localizada en
  `tech_reverb`; el arreglo es del mismo tipo y va con el rediseño, no antes.
- **§5 (botones que quedan en HOLD)**: es un defecto de entrada/sincronización, no de dibujo. El banco de host no
  tiene el camino de eventos real (debounce del panel, `fm1_input_edges`), así que necesita instrumentación en la
  unidad o un simulador de eventos; no se arregla a ciegas.
- **§6 (batería)** y **§7 (resto de la interfaz: HOME, splash, presets)**: pendientes, con la misma restricción de
  presupuesto.

## 7. Clase de cada medición

- **host x86-64** (`cc -O1`, las mismas fuentes de `firmware/src` que el panel ejecuta): las diferencias de
  píxeles, los recuentos de 518 / 0 px, las 3 449 huellas de `ui_pixels.txt`, las 4 261 800 mediciones de
  alineación (0 desvíos) y los 216 pantallas × 22 paletas del lint (0 hallazgos).
- **nada** se midió en la FM-1 física, y el firmware **no se enlazó** en esta fase (la razón, en §6).
