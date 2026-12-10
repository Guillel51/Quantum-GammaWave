# ETAPA 2 — FX: inventario de partida y qué la bloquea

Estado al 2026-12-10, leído de `firmware/src/params.c` (tabla `PAGES`) y del build de AC791N de este árbol.
No es un informe de diseño: es el punto de partida medido, para que la fase no empiece inventando pantallas.

## 1. Las páginas FX que existen (17 de 92 páginas)

| Página | Sección | Gráfico | Cuatro knobs |
|---|---|---|---|
| FX | TRACK | `GR_FX` | DIST, CHOR, DLY, REV (los envíos de la pista) |
| BUSES | GLOBAL | `GR_FX_BUSES` | —, DMIX, RSIZE, CDEPTH |
| DIST | TRACK | **sin gráfico** | DIST, DTYPE, DTONE, — |
| AUTO PAN | TRACK | **sin gráfico** | APDEP, APRATE, APSYNC, APWAVE |
| DLY | GLOBAL | `GR_DLY` (tren de ecos) | DTIME, DFDBK, DCOLOR, DMIX |
| DLY 2 | GLOBAL | `GR_DLY` (mismo tren) | WIDTH, DPIT, DSPRY, DMOD |
| DLY 3 | GLOBAL | `GR_ECHO` (vista desde arriba) | DTYPE, DPING, DTIME, DFDBK |
| REVERB | GLOBAL | **sin gráfico** | RTYPE, RSIZE, RDAMP, RPRE |
| REVERB 2 | GLOBAL | **sin gráfico** | RMOD, RRATE, RFILT, RWIDE |
| CHORUS | GLOBAL | `GR_CHORUS` | CRATE, CDEPTH, CSTER, CTYPE |
| SLICER | GLOBAL | `GR_SLCR` | SLMODE, SLPAT, SLRATE, SLDEP |
| SL BUS | GLOBAL | `GR_SLCR` | los cuatro tiempos de la pista 1 |
| SL BUS 2 | GLOBAL | `GR_SLCR` | tiempos 5 y 6, FX |
| SL PITCH | GLOBAL | `GR_SLPIT` | SLP0, SLPLEN, SLPQ |
| MASTER | GLOBAL | **sin gráfico** | CLIP, PUNCH, DUCK, DREL |
| MASTER EQ | GLOBAL | **sin gráfico** | EQMODE, EQFREQ, EQGAIN, EQQ |
| STEREO M/S | GLOBAL | **sin gráfico** | MWIDTH, EQFREQ, EQGAIN, EQQ |

Con gráfico propio: 7 páginas (FX, BUSES, DLY, DLY 2, DLY 3, CHORUS, SLICER/SL BUS/SL BUS 2, SL PITCH).
Sin gráfico: **7** — DIST, AUTO PAN, REVERB, REVERB 2, MASTER, MASTER EQ, STEREO M/S.
Ese es el trabajo pendiente de la etapa: no es un cambio de color, son siete pantallas sin representación.

DELAY ya recibió una pasada (`ui_graph.c`, `graph_dly_train` y `graph_echo`, "FASE 1 FX, 2026-12-06"): el tren
de ecos tiene perspectiva, TIME lo estira, FDBK baja cada repetición, WIDTH y PITCH actúan sobre las repeticiones
y DLY 3 muestra el modelo desde arriba con PING-PONG cruzando los carriles. La etapa 2 lo profundiza, no lo
inventa.

## 2. Por qué la etapa no arranca todavía: el árbol no entra

Medido en el job de AC791N (`target.yml`) con el árbol de hoy:

- `reach` = cuánto alcanzan las llamadas del código en RAM al código en XIP: **7 296 B**, y el piso es **8 192 B**.
  Faltan **896 B** de código XIP.
- Ventana XIP de la imagen: **2 614 B** libres sobre el piso de 2 304 B.
- `RAMTEXT` está lleno exacto: 3 940 B de código en RAM + 2 048 B de margen obligatorio = 5 988 B = su longitud.
  No se puede mover hacia arriba sin romper el margen, y ese margen no se toca.

Con ese estado, un cambio de dibujo suma código, agranda la ventana y **no se puede validar**: el barrido de
píxeles (`pixels`) corre después del build, y el build se detiene en este gate. Cualquier captura "antes/después"
de la etapa sería una captura local que no coincide con la que sirve el release (la fuente del CI y la local no
son la misma), es decir, evidencia de la clase equivocada.

## 3. Lo que se midió para liberar esos 896 B (y no alcanzó)

| Vía | Resultado medido |
|---|---|
| `-tail-dup-size=0` (codegen) | **+172 B** de reach. Es lo único que paga y está en el árbol |
| `-unroll-threshold=0 -fno-vectorize -fno-slp-vectorize` | 0 B (mismo `XIP code 471 804 B`) |
| `-fno-inline` | **−2 040 B**: el código crece y el link no entra en la ventana XIP |
| `-enable-early-ifcvt`, `-disable-block-placement` | no existen en clang 4.0.1; el compilador falla al parsear |
| 16 funciones `static` sin uso en la fuente | 0 B: el linker ya las descarta (las usan los tests) |
| Deduplicación de cuerpos idénticos | 0 B: los 6 pares del audit solo comparten una ventana, no el cuerpo (`tl_take` y `steps_sig` son `memcpy` y `fnv`, no el mismo código) |
| Ventanas de constantes repetidas (192 B) | no sirven: las constantes no cuentan para `reach`, que mira el final del **código** |

## 4. Lo que falta y por dónde sigue

El recorte tiene que ser de código, en el módulo `ui` (133 488 B, y además 688 B por encima de su reserva).
El camino con tamaño suficiente es una función grande con tabla y bucle: `ui_input_frame` (31 030 B),
`fm1_main` (18 184 B), `draw_columns` (13 346 B). Antes de tocar dibujo de FX, este recorte tiene que dar el
build verde, porque es lo que habilita el barrido con el que se valida cada pantalla nueva.

Con el build verde, el orden de la etapa es el de la tabla del §1: las siete pantallas sin gráfico primero
(REVERB y MASTER son las que más pesan), reutilizando las primitivas que ya existen (`ux_mix`, `heat_col`,
`cv_*`, `gw_ring_*`, `graph_*`), y después el repaso de las diez que ya tienen representación.
