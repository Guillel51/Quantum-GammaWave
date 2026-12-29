# Fase 3/12 — Optimización 1/7: liberación real de XIP

Fecha: 2026-12-29. Clase de todas las cifras de este documento: **firmware AC791N**, ELF y MAP del
`target build` de GitHub Actions (acciones `zvenson/fm1-build`), no una estimación y no este host.

## 1. Baseline exacto

| qué | valor |
|---|---|
| commit medido | `1c41f407` (ELF `ac791n-1c41f407…`); la primera medicion fue la de `59dafa0b` |
| artefacto | `ac791n-59dafa0b…` (ELF + MAP + `.dis` + manifest, descargado de la API de Actions) |
| toolchain | el fijado por `target.yml` (`JIELI_TOOLCHAIN`, pi32v2 clang) y `AC79_SDK`; las versiones exactas van en `manifest.json` del artefacto |
| medición | `tools/budget.py`, `tools/resource_map.py`, `tools/margin_gate.py` sobre ese ELF |

Estado de las ventanas en ese ELF:

| ventana | usado / tope | libre |
|---|---|---|
| XIP | 581 072 / 584 306 | **3 234** (piso 2 304: 930 B de reserva) |
| `graph (the pages)` | 120 064 / 120 064 | **0** (el cambio movio 12 B aqui: es lo primero que hay que recuperar) |
| `core + unattributed` | 47 306 / 47 360 | **54** |
| `fx + slicer` | 26 782 / 26 880 | **98** |
| `graph + sequencer` | 71 578 / — | +14 declarado |
| `ui (the rest)` | 133 112 / — | −124 declarado |
| `voice + mod` | 17 574 / — | +112 declarado |
| NOINIT | 15 652 / 15 696 | 44 |
| LOWBUF | 26 840 / 32 768 | 5 928 |
| POOL | 304 460 / 320 512 | 16 052 |
| RAM | 88 648 / 98 304 | 9 656 |
| RAMTEXT | 3 848 / 5 008 | 1 160 |

Las cifras históricas de la referencia v3.6.12 (XIP libre 3 342, core 26 B, UI 140, engines 140, FX 136,
storage 166, `graph` 6 B) **no se reutilizan**: se remidieron en el ELF de arriba y salieron distintas, como
el propio pedido de la fase advierte.

## 2. Lo que se recuperó

| cambio | archivo | antes | después | bytes |
|---|---|---|---|---|
| `fmt_plus()`: F_BIPCT y F_SEMI imprimían el número con signo en dos copias | `firmware/src/params.c` | 2 bloques de 6 líneas | 1 helper + 2 llamadas | − |
| `fmt_hz()`: F_LFOHZ y F_CHHZ imprimían los Hz con las mismas dos ramas | `firmware/src/params.c` | 2 bloques | 1 helper + 2 llamadas | − |

Medido en el módulo que los contiene:

| módulo | antes (ELF `a36dfb4c`) | después (ELF `59dafa0b`) | recuperado |
|---|---|---|---|
| `core + unattributed` | 47 372 (12 B **sobre** el cap) | **47 306** | **−66 B**, 54 B libres |

Con esos bytes volvió a entrar la vuelta de core 1 de la fase 2 (bloque `fm1_mc_revive` en
`hal/fm1_multicore.h`, su llamada en `fx_rev_service` y `tests/mc_revive_test.c`), que antes no cabía por 12 B.
Su costo es de `fx + slicer`: 26 744 → 26 788, **+44 B**, declarados en `target.yml` con `--allow-growth
"fx + slicer=44"`. El cap de 26 880 **no se movió** y le quedan 92 B libres.

Equivalencia de salida: los cuatro casos imprimen el mismo texto que antes — `fmt_plus` hace el mismo
`fmt_int` y añade el `+` sólo con valores positivos; `fmt_hz` mantiene las dos ramas (bajo 1000, dos
decimales; desde 1000, un decimal). No se toca ninguna tabla, ningún nombre y ninguna unidad.

## 3. Candidatos rechazados, con la medición que los rechaza

| candidato | hipótesis nueva | resultado medido |
|---|---|---|
| `fx_rev_service` fuera de línea | el cuerpo se expandía en `fm1_main` | 47 372 → **47 372**: sin un byte de cambio (`7d2fa8de`) |
| la vuelta `noinline`, sin retorno | una sola copia en `fx` | 47 438, **+66 B peor** (`223517ae`) |
| llamada en `main.c` | el módulo del lazo paga el cuerpo | 47 446, **+112 B** (`a5a298ec`) |
| mover `fm1_delay_us`/`fm1_delay_ms` a `fx.c` | el header da una copia a `core` | no compila: los tests de host que definen su propio `fm1_ticks` chocan con el `#include` de `hal/fm1_time.h`; retirado |
| buscar funciones casi duplicadas en el ELF | `-Oz` deja copias | **0 pares** con ≥80 % de instrucciones iguales entre 863 funciones analizadas (`felucca.dis` del artefacto) |
| dividir `fm1_main` / `ui_input_frame` / `draw_columns` | descomposición reduce | sin medición todavía: cualquier intento entra con su propio build comparativo, como pide el punto 4 de la fase |

`fm1_main` (17 986 B), `ui_input_frame` (19 720 B) y `draw_columns` (10 762 B) son las tres funciones más
grandes del ELF. No se tocaron en esta entrega: no hay todavía una hipótesis con bytes medibles, y dividir no
reduce por sí solo.

## 4. Margen final y pendientes

- XIP libre: **3 234 B**, 930 B sobre el piso de 2 304 y bajo el ideal de 4 096 (la misma banda que traia v3.6.12).
- El módulo más ajustado es `graph (the pages)`, ahora **0 B**: los helpers movieron 12 B alli. Es la primera cosa que la
  proxima optimizacion tiene que recuperar, y no cuenta como margen liberado.
- Pendiente para la próxima optimización: `graph (the pages)` (12 B) y la descomposición medida de
  `ui_input_frame`, con MAP y desensamblado antes y después.
- Nada de esto se probó en hardware. La unidad no se flasheó ni se reinició.

## 5. Cuatro gates que estaban rojos por medidas viejas (arreglados en la misma fase)

1. `tests/mc_wait_bound_test.py` leia el primer `fm1_mc_start` del header, que ahora es el stub de host: recortado el
   brazo `#ifdef FM1_MC_HOST` antes de buscar.
2. `tests/target_budget.txt`: `dx_run_sn` seguia en 275 desde que la fase 5/10 de DRUM lo subio a **371** (las
   llamadas se hicieron codigo en el bucle). Re-basado con el porque escrito; `tests/target_budget.py` da 0 entradas
   sobre presupuesto.
3. `build/snap_rebase.py` rechazaba un simbolo de 1 B que cabe en el relleno de `.bss` (`.bss` no crece), y fallaba
   cuando la instantanea no tenia la clave `xip`. Acepta el relleno absorbido hasta 16 B, lo imprime, y sigue
   rechazando todo lo demas.
4. `tests/xip_snapshot.json` re-basado desde el ELF con `tools/xip_audit.py --save` y su motivo (`.text` +108 B,
   `.bss` igual); el piso de XIP no se movio.

### Lo que se buscó en `graph (the pages)` y no dio bytes (medido, no supuesto)

- **Funciones duplicadas**: `tools/dup_code.py` da **0 B** en toda la imagen.
- **Ventanas de 32 B repetidas dentro del módulo**: `dup_blocks.py` encuentra 158 ventanas en `.text`, y **ninguna**
  con todas sus copias dentro de `graph (the pages)` (filtrado con el mapa de dueños de `budget.py`).
- **Funciones muertas**: de las 260 funciones del módulo, sólo dos aparecen sin referencia en el desensamblado, y las
  dos están vivas: `graph_seq_tools` (596 B) se llama desde la tabla de páginas de `ui_graph.c`, y `graph_retrig`
  (4 B) desde otra tabla. Un detector por desensamblado no ve las tablas de punteros; se comprobó a mano.
- **Des-enlazado de ayudantes diminutos**: `emb_heat` y `emb_mix` se marcaron `noinline` y el build de destino de
  `6819ca85` dio **el mismo ELF byte a byte** (XIP 581 072, graph 120 064): el compilador ya las emitía como llamada.
  El cambio se revirtió; no se deja ruido que no libera nada.

Queda como la primera tarea de la fase siguiente: `graph (the pages)` está **exactamente en su cap** y su código es
todo vivo, así que el margen tiene que venir de una página nueva más barata o de mover una página entera con su cap,
no de limpiar duplicados que no existen.

Candidato que aparece en la auditoria y queda para la siguiente: `N_FM6_PATCH` y `N_BYTE` comparten 64 B de
tabla segun `xip_audit` (`tools/dupdata.py --gate` cuenta 0 B, sus criterios difieren).
