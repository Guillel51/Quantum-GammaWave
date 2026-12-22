# Rescate de recursos y coherencia — 2026-12-22

Clase de cada número, siempre:

- **AC791N build**: leído del ELF enlazado por el corredor (`felucca.elf`, artefacto `ac791n-…`). No es una lectura del FM-1.
- **HOST**: medido aquí, x86-64 con llvm-mingw y el clang del corredor. No son ciclos del pi32v2.
- **Nada** de este documento se midió en una unidad física.

## 1. HEAD y estado

| Qué | Valor |
|---|---|
| HEAD de partida (auditoría) | `97bd8a54` (v3.5.33 sin publicar) |
| HEAD con la suite reparada | `e924cafb` |
| Última release publicada | v3.5.20 |
| `tests/release_due.py --strict` | 23 commits después de v3.5.20, HEAD v3.5.33 sin tag |

## 2. El gate rojo de `host tests`: causa raíz

`host tests` fallaba **tres** veces por motivos distintos, y cada uno se cerró con la causa:

1. `tests/lofi_tclk_test.c:135` limpiaba `comb_buf`, que los rings perezosos del COMB reemplazaron en v3.5.22. Ahora
   limpia `comb_ring`.
2. `tests/particle_bounds_test.py` exigía `if (q >= 2u) return` en `gw_viz_deep`. La regla de la Fase 2 es la
   contraria: la banda, el polvo y el gigante se dibujan a toda calidad. La comprobación pide ahora lo que el código
   hace.
3. **`tests/run_tests.sh` tenía dos `run` terminados en `\n` literal** (barra invertida y una `n`, en vez de una
   continuación de línea). El shell partía la invocación en dos palabras y `run` recibía `\n` como comando, así que
   COMB RINGS y SIX PARTS `-DNPART=6` **nunca ejecutaban su binario** y el grupo se reportaba rojo. Los dos binarios
   pasan en host: `comb_rings_test` 4 grupos ok, `mc_six_test` con `NPART=5` y `NPART=6` ok.

Esto es un fallo de la suite, no del firmware: el test no llegaba a correr. Es la misma clase de defecto que el
`ui.late` de `viz_layers_test` (v3.5.32): una prueba desincronizada con el árbol.

## 3. Márgenes medidos (AC791N, `e924cafb` == `a2901385` en firmware)

| Recurso | Uso | Ventana | Libre | Piso / reserva | Estado |
|---|---:|---:|---:|---:|---|
| XIP (área app) | 580 296 | 584 306 | **4 010** | piso 2 304 · ideal 4 096 | verde, **86 B bajo el ideal** |
| `.data + .bss` | 88 656 | 98 304 | 9 648 | 4 096 | verde |
| POOL (sección) | 304 460 | 320 512 | **16 052** | 8 192 | verde |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | verde |
| NOINIT | 15 628 | 15 696 | **68** | 0 | verde, sin reserva |
| RAMTEXT | 3 964 | 6 012 | 2 048 | — | verde |
| Alcance de llamadas RAM | 8 204 | — | 12 sobre 8 192 | 8 192 | **al piso** |
| Stack usuario | 14 080 | — | — | — | mapa estático, no medido en la unidad |
| Stack excepción | 7 936 | — | — | — | idem |
| Stack core 1 | 7 188 | — | — | — | idem |

## 4. Módulos XIP (AC791N, `budget.json`)

| Módulo | Uso | Cap | Libre |
|---|---:|---:|---:|
| `core + unattributed` | 60 322 | 60 400 | **78** |
| `engines` | 28 266 | 28 300 | **34** |
| `fx + slicer` | 26 324 | 26 500 | 176 |
| `graph (the pages)` | 116 884 | 117 000 | **116** |
| `graph + sequencer` | 66 746 | 67 200 | 454 |
| `storage + ota` | 19 480 | 19 600 | 120 |
| `usb + midi` | 4 142 | 4 204 | **62** |
| `ui (the rest)` | 132 790 | 132 800 | **10** |
| `voice + mod` | 15 392 | 15 400 | **8** |
| `libc` | 330 | 334 | **4** |

Ningún cap ni piso se movió. `voice + mod` declara sus 162 B medidos (`--allow-growth "voice + mod=162"`, el anillo
del COMB desde v3.5.22); el tope sigue en 15 400.

## 5. Qué falta para el objetivo de 8 192 B de XIP libre

`tools/xip_audit.py` sobre el ELF del corredor, con el mismo veredicto que las etapas anteriores:

- **Funciones duplicadas (≥16 B): un merge devuelve 0 B.** No quedan copias.
- **Ventanas de constantes repetidas:** una de 64 B (`N_FM6_PATCH` ↔ `N_BYTE`). Son dos matrices de punteros a textos
  distintos (`F1…OWN` frente a `B01…B32`); el parecido es del comparador de bytes, no del contenido. No es un ahorro.
- **`LZ4_TAB_BLOB` 29 479 B**: es el blob comprimido de las tablas (presets, fuentes, iconos, `AF_S_DATA`). Se
  expande en `.bss` al arrancar. Recomprimirlo ya se midió con **0 B** de ahorro (el parser es óptimo) y generarlo en
  ejecución no ahorra: lo que guarda XIP es el resultado del compresor.
- Las tres funciones más grandes son `ui_input_frame` 19 730 B, `fm1_main` 17 724 B y `draw_columns` 10 764 B. Bajar
  de ahí exige reescribir esas tres rutas, no un recorte cosmético.

**Conclusión honesta:** el árbol ya está minado. Pasar de 4 010 a 8 192 B libres necesita ~4 200 B de código y en esta
sesión no hubo tiempo de hacerlo sin tocar comportamiento. El margen demostrado hoy es **4 010 B, 86 B bajo el ideal**,
verde; el ahorro concreto que falta es una reescritura de `draw_columns` y `ui_input_frame` (las dos suman 30 494 B).

## 6. Lo que no se tocó, y por qué

- **NOINIT (68 B libres):** sin reserva. Cualquier campo nuevo del registro de crash entra sacando bytes de otro lado,
  y el registro creció en v3.5.32 con la guarda `SP!`. No se agregó nada.
- **Alcance de llamadas RAM (8 204, piso 8 192):** 12 B. Mover código a `RAMTEXT` lo empeora; por eso no se movió
  nada nuevo a `.ram_text`.
- **Seis pistas:** `mc_six_test` prueba que `MC_PM` tiene un bit por partida y que la máscara del job llega a la
  sexta con `-DNPART=6`, y que no choca con `MC_FX` ni con el conteo de samples. Falta el resto del costo medido
  (4 448 B por partida según la auditoría anterior) y el ancho del MIXER a 240 px. **No se declara soportado.**
- **Bug #113:** el handler y sus guardas están documentados (`firmware/hal/fm1_irq.h`, `firmware/src/crash_info.h`,
  `ui_dxb_crash.c`), y la pantalla de crash se verificó por captura en host (`build/ui_crash/QUANTUM/crash.png`).
  La relación PC `0x02858E04` ↔ RETS `0x0204108E` sigue **sin cadena de ejecución reconstruida**: el PC cae en la base
  FNV-1a de `draw_graph`, y el mecanismo real es un fetch con XIP apagado (`ota_hw.c`, `isr_timer5+2`). Sin unidad
  física no hay evidencia nueva.
