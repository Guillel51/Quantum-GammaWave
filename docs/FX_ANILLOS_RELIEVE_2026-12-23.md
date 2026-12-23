# Lo que quedó fuera del rediseño de FX: los anillos de DELAY 3 y el relieve de CHORUS

Fecha: 2026-12-23. Clases de evidencia: `[ELF]` (`budget.json` del artefacto `resources-<sha>` del
build de destino), `[HOST]` (el barrido de frames y la captura de cada página en este equipo) y `[CI]`.
**No hubo unidad FM-1.**

## Qué se volvió a incorporar

`docs/FASE8_FX_AUDIT_2026-12-20.md` cerró la auditoría de FX con dos candidatos y el precio de cada uno:

- **DELAY 3/3 (`graph_echo`)**: "candidato a más anillos de túnel (0 B de código)". El túnel tenía tres
  anillos y el comentario decía cuatro; v3.5.42 devolvió el cuarto. Ahora son **seis** (26, 22, 18, 14,
  10 y 6 px): cuatro frames apilados se leen como una pila, seis como un túnel, y el paso de 4 px deja
  cada anillo libre del siguiente.
- **CHORUS (`graph_chorus`)**: "candidato a relieve de líneas (+bytes)". La traza delantera era una
  línea plana de 2 px sobre tres filas de sombra graduada. Ahora lleva **una fila encendida encima**
  (`tint_text(col, 68)`, mezclada una vez por frame con las otras tres tintas) sobre el mismo cuerpo y
  la misma sombra: se lee como una cresta levantada, no como un trazo impreso. Es una `cv_rect` por
  columna sólo en la traza delantera: 240 al frame, en la única página de FX que se redibuja siempre.

Capturas de este equipo (192 → 480 px), con las dos páginas dibujadas por el mismo binario del
barrido: `QUANTUM_chorus.ppm` y `QUANTUM_dly3.ppm`. Los frames cambian, y por eso el baseline de
píxeles se toma del runner en este mismo cambio (ver abajo).

## Costo medido en el build de destino

Artefacto `resources-24017fa4…` contra `resources-d9217c34…` (el commit anterior a este trabajo):

| Ventana / módulo | antes | después | delta | tope |
|---|---:|---:|---:|---:|
| `graph (the pages)` | 116 952 | **117 000** | **+48** | 117 000 (sin tocar) |
| `ui (the rest)` | 132 790 | 132 790 | 0 | 132 800 |
| XIP (imagen) | 580 480 | 580 528 | +48 | 584 306 (3 778 libres) |

Los 48 B van declarados en `target.yml` (`"graph (the pages)=930"`, antes 882) y el `target build`
de `8a71cb34` quedó **verde** `[CI]`. Ningún cap, piso ni reserva se movió.

## El recorte de contenido que pagó el margen

Dos decoraciones de `graph_tech` (módulo `graph (the pages)`, `firmware/src/ui_tech.c`) salieron para que las
figuras de FX no vinieran de otro lado:

1. **DIST: la diagonal punteada de unidad.** 26 puntos de 1 px a 45 grados, para decir "in = out" sobre un
gráfico que ya tiene los dos ejes, la cruz de 0 dB y la curva. Era la tercera vez que la página decía lo mismo.
Quedan la curva, los ejes, la cruz, el punto de nivel, la respuesta de tono y el badge.
2. **MASTER EQ: los 28 barras de energía del fondo.** El espectro del scope pintado bajo la respuesta, con el
comentario de la propia función diciendo que "no es una medición del EQ": una segunda señal bajo una curva de
filtro. Quedan la rejilla, la columna de dB, el relleno del piso (el gradiente de la consola por fila absoluta),
la curva, el plateau y el ancho de la banda, el punto de control con su frecuencia y ganancia, y la línea de modo.

Medido en el `budget.json` del artefacto `resources-03e5c896…` (run 51292815765 de `target build`, verde):

| Ventana / módulo | antes (`563b5f5e`) | después (`03e5c896`) | delta | tope |
|---|---:|---:|---:|---:|
| `graph (the pages)` | 117 000 | **116 876** | **-124** | 117 000 (sin tocar) |
| `ui (the rest)` | 132 790 | 132 790 | 0 | 132 800 (sin tocar) |

Los **124 B** liberados son más que los **48 B** que costaron los seis anillos y la cresta: las dos figuras de FX
siguen dentro y la ventana de páginas queda con **124 B libres** contra los 0 que tenía. `ui (the rest)` no cambia
porque el recorte vive en el módulo de páginas; sus 10 B libres siguen siendo 10. Ningún tope, piso ni reserva se
movieron, y `target.yml` conserva su declaración.

## El margen: la verdad, sin adornos

Antes del recorte la ventana de páginas quedaba en **117 000 / 117 000, 0 B libres**: las dos figuras
gastaron los 48 B que había. Con el recorte de DIST y MASTER EQ queda en **116 876 / 117 000, 124 B
libres** medidos, así que la segunda página del informe de fallo ya tiene con qué empezar.

Se intentó primero que los seis anillos costaran lo mismo que cuatro:

- `q = 26 - i * 5` con `i < 4` → `q = 26 - i * 4` con `i < 6`: **+48 B** (el compilador desenrolla el
  bucle, y seis iteraciones desenrolladas son 48 B más que cuatro).
- `q` llevado por el bucle (`for (i = 0, q = 26; i < 6; i++, q -= 4)`): el compilador lo desenrolla
  igual, **0 B de ahorro**. Se dejó la forma con `q` llevado porque no cuesta nada y no repite la
  multiplicación por frame.
- Dos variables muertas (`k` en `fx_emblem_ph`): **0 B** (el linker ya las descartaba).

## Baseline de píxeles: del runner, no de este equipo

Los 60 frames que cambian (3 páginas × 20 paletas: `chorus` y `dly3`) los dibuja `ubuntu-24.04`, no
este host: aquí 518 de 7 505 frames salen un tono distintos por el mezclado del texto. Por eso el
ciclo es el documentado en `AGENTS.md` §10: el primer push queda rojo sólo en `UI pixels` con la lista
de frames movidos, y la lista se adopta con

    GH_TOKEN=... python3 tools/ui_baseline.py fetch --wait 45 --write

que despacha `c-cpp.yml` sobre `main`, espera el run, verifica que sea **el commit de `main`**, compara
la lista y sella `tests/ui_pixels.meta.json` con run, runner y commit. Un `ui_pixels.py --update` local
no sirve: escribe un archivo que CI rechaza.

## Pruebas y estado

- `[HOST]` capturas de CHORUS y DELAY 3 desde el binario del barrido; los anillos se ven, la cresta se
  ve, nada se sale del panel.
- `[CI]` `target build` verde en `8a71cb34` con la declaración de los 48 B.
- `[CI]` `host tests` de `8a71cb34`: rojo por los 60 frames movidos (esperado, es el paso de re-base) y
  por un error real de compilación ajeno a este cambio: `tests/backup_test.c` incluía `storage.c` —que
  alimenta el watchdog desde v3.5.46— antes de declarar su propio stub, y el runner lo rechaza con
  "static declaration follows non-static". Corregido en `c2b3478d` (el stub se declara antes del
  `#include`).
- `[CI]` el run despachado por `ui_baseline.py fetch` sobre `c2b3478d` es el que produce la lista
  adoptada; su resultado se informa en el reporte del turno.
- FM-1 física: **no verificada**.
