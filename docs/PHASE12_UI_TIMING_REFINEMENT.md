# Fase 12/13 — UI, FPS, timing, note-off y fluidez multipista

Fecha: 2026-12-29. Versión que entrega: **ninguna; el firmware queda en v3.6.17**. La fase no conservó ningún cambio de
firmware: lo que entrega es la medida de fluidez por pantalla, el inventario de lo que la UI ya cachea, la auditoría de
timing con sus pruebas corridas, y el diseño de las dos mejoras pedidas con el tope de XIP que las bloquea.

Clases de medición (AGENTS §4):

| Clase | Qué es |
|---|---|
| **HOST x86-64** | `tests/frame_bench.c` con `clock_gettime(CLOCK_MONOTONIC)`: ns de reloj de pared por llamada en esta máquina. **No es un ciclo del AC791N y no es un FPS de la unidad.** |
| **HOST (fuente/pruebas)** | las pruebas nativas con clang sobre el código real (`timing_fidelity_test`, `note_duration_test`, `seq_dur_test`) y las de la línea base de píxeles. |
| **unidad** | **no hay**. Ningún número de este documento es un FPS ni una latencia del FM-1. |

## 1. Fluidez, medida hoy (`tests/frame_bench`, ELF/nativo de v3.6.17)

Bucle principal con nada que hacer (4 000 llamadas, ns de reloj por llamada, HOST x86-64):

| Escena | ns por llamada |
|---|---|
| `frame` — `ui_input` + `ui_leds` + `ui_draw` con la pantalla en reposo | 98 142 |
| `keys` — lo mismo con una tecla de la matriz apretada | 75 288 |
| `poll` — `autosave_poll()` por pasada | 3 615 |
| `fill` — `proj_fill_poll` + `mutate_poll` | 124 |
| `sig` / `quiet` — `autosave_sig()` / `autosave_quiet()` | 5 / 4 |

Pantallas de HOME, ns por frame, forzando el repintado contra la pantalla ya asentada:

| Pantalla | forzado | asentado | razón |
|---|---|---|---|
| main | 1 796 539 | 352 367 | ×5.1 |
| visualizer | 2 048 136 | 2 201 447 | ×0.9 |
| overview | 2 404 894 | 70 776 | ×34.0 |
| mixer | 7 558 798 | 102 620 | ×73.7 |
| performance | 11 626 807 | 116 994 | ×99.4 |

Dos lecturas honestas. **La primera**: el trabajo por frame cuando nada cambia es una fracción del repintado completo —
MIXER y PERFORMANCE ahorran entre 74 y 99 veces, que es exactamente lo que el cacheo de bandas compra. **La segunda**: el
visualizador no ahorra nada (×0.9: anima por diseño, es su función) y `main` asentado sigue costando 352 µs de host, más
que MIXER y PERFORMANCE juntas: es el único número que esta fase habría querido bajar, y no lo bajé porque a 352 µs de
host le corresponde una escritura por frame que este host no puede atribuir al panel ni al CPU del AC791N.

## 2. Lo que la UI ya cachea (y por eso no se reescribió)

El inventario, leído en `ui_draw.c` / `ui.c`:

- **Firmas por banda**: `ui.head_sig`, `ui.foot_sig`, `ui.graph_sig`, `ui.menu_sig` — una banda se redibuja sólo cuando
  su firma cambia.
- **Cambio de piel**: detectado una vez por frame (`settings.palette` + `ui_style`), invalida todas las firmas y rellena
  el cuerpo en `T_BG` antes de repintar — el relleno previo es lo que evitó la banda celeste que el dueño reportó.
- **Cambio de página**: firma `ui.page * 64 + ui.home * 32 + ui.home_view * 8 + viz + menú + capa`, con `ui.force` y las
  tres firmas al máximo.
- **Énfasis de mando**: `ui.hot_col` / `ui.hot_t` (columna encendida al mover) y `ui.limit_col` / `ui.limit_t` (marca de
  MAX/MIN), que expiran por frames, no por repintado.
- **Un solo hash por poll**: la advertencia de llenado y el autosave comparten `autosave_sig()`; antes se hasheaba el
  proyecto entero dos veces por cuarto de segundo (v2.0.2).
- **Línea base de píxeles con papeles**: `ui_baseline.py verify` verde hoy — 7 601 frames, commit `feedd094`, run
  `52276040086`, runner `ubuntu-24.04`.

Lo que el enunciado pide (rectángulos sucios, caché de texto, gradientes, geometría reutilizable, menos conversiones
RGB565) **ya está implementado por bandas**; lo que queda por hacer no es "más caché", es bajar el costo de la pantalla
`main` asentada (§1), y eso necesita una medida que este host no da.

## 3. Bugs visuales: lo que se miró

El barrido (`tests/ui_render.c`) trae su propio lint de alineación y solapamiento, y el gate de píxeles compara 7 601
frames contra la lista del runner. En este turno corrí `tests/ui_baseline_test.py` (las guardas de la lista: un frame
perdido, uno renombrado, un movimiento masivo y una lista de otro renderizador) y `tools/ui_baseline.py verify`, los dos
verdes. **El barrido completo no se corrió en este host**: dibuja con llvm-mingw/Windows, y AGENTS §13 dice que 518 de
7 505 frames salen un paso de tono distintos acá, así que una lista local no es la del CI. El barrido es del CI.

De la lista del enunciado, lo que esta fase puede afirmar con lo corrido: no hay frame perdido ni movido en la lista
publicada; los estados de PLAY/PAUSE, los filtros 100/1k/10k, la batería y los subrayados están dentro de esos 7 601
frames y ninguno se movió. **No** puedo afirmar que no quede un caso de gradiente desplazado o de flicker cian en una
combinación que la lista no dibuja: eso pide mirarlo en la unidad o ampliar el barrido, y ninguna de las dos cosas pasó.

## 4. Timing musical: las pruebas, corridas hoy

| Prueba | Resultado |
|---|---|
| `timing_fidelity_test` (microtiming de 5 bits, ±10/32 y −8/32 de bloque, orden, round trip del proyecto) | **verde**, 0 FAIL |
| `note_duration_test` (un release en la frontera del bloque termina la nota en ese bloque, sobrevive a un cambio de preset y su release la termina) | **verde**, 0 FAIL |
| `seq_dur_test` (las duraciones grabadas vuelven donde estaban, y sin duración no se gasta un byte) | **verde**, 0 FAIL |

No se tocó ningún GATE, ni la tasa, ni el reloj del secuenciador. La cadena entrada → timestamp → scheduler → note-on →
note-off → grabación → voz → envolvente → render → DMA está recorrida en `docs/FASE3_TIMING_2026-12-26.md`; lo que falta
para declararla sana es la unidad, no una prueba más en este host.

## 5. Las dos mejoras pedidas: diseñadas, bloqueadas por el tope de XIP

**§4, feedback de parámetro** (nombre exacto + valor, breve, en una zona reutilizada). El mecanismo temporal existe
(`ui.limit_t`, `ui.hot_t` expiran por frames) y el formateo también (`param_format(d, v, val, &unit)`); lo que falta es
la función que dibuje la tarjeta y su llamada desde `edit_param`. Cuesta entre 150 y 250 B de XIP y **`ui (the rest)`
tiene 140 B libres** (133 236 de un cap de 133 376), con `graph (the pages)` exactamente en su tope de 120 064. La fase
prohíbe mover caps, así que primero hay que liberar bytes de UI; no se inventó un recorte para que entrara.

**§5, duración real de nota en la vista de grabación.** El dato ya está guardado por paso (`dur`, verificado por
`seq_dur_test`), así que no hace falta almacenamiento nuevo ni tocar el formato del proyecto: es una línea de dibujo
cuando el paso se seleccionó, dentro de una tarjeta que ya existe. Mismo bloqueo: bytes de UI.

Condición única para las dos: **una fase que libere al menos ~300 B de `ui (the rest)`**, y para la de feedback además
el visto bueno del dueño sobre el texto que aparece (es estética, y la estética no la decide un agente).

## 6. Carga simultánea y UI durante audio

Lo medido en fases anteriores sigue vigente y no se re-midió: `tools/budget.py` da media 1 056 instrucciones por muestra
sobre 69 presets (HOST dinámico), `BLOCK_PATH` 8 305 de presupuesto y `fm1_alnk0_irq` dentro de su línea en el conteo
estático del AC791N. La UI corre en el lazo principal, fuera del ISR de audio; `frame_bench` mide ese lazo, no el audio.
**Underruns, FPS reales y latencia de controles: no medibles sin unidad.**

## 7. Pendientes que pasan a la fase 13

1. **Liberar ~300 B de `ui (the rest)`** para que entren el feedback de parámetro y la duración real de nota (§5).
2. **Bajar el costo de la pantalla `main` asentada** (352 µs de host por frame): necesita saber si ese trabajo llega al
   panel o se queda en CPU, y eso lo dice un perfil en la unidad.
3. **Barrido de píxeles en el CI tras cualquier cambio de dibujo**, con `ui_baseline.py fetch` (el runner es
   `ubuntu-24.04`, no este host).
4. **Ampliar el barrido** con las combinaciones que el enunciado nombra y que la lista no dibuja (gradientes en extremos de
   paleta, PLAY/PAUSE con la canción en pausa y en grabación, batería en los tres estados).
