# Fase 7/7 — Auditoría final, matriz de pendientes y gates (2026-12-03)

## 1. Matriz de pendientes (lo que se pidió, contra lo que hay)

| Solicitud | Fase | Módulo | Estado real | Implementación | Falta | Coste | Prueba | Resultado |
|---|---|---|---|---|---|---|---|---|
| Tick de 10 kHz medible | 3/7 | `main.c`, `tests/target_budget.txt` | **Hecho** | `t5_ms_account` (5) + `t5_key_scan` (1 021), IRQ 213 con su 500 intacto | — | 0 B | `target_budget` | verde |
| Bucle de 33 en `wheel_block` | 3/7 | `eng_wheel.c` | **Hecho** | `drw_bars` noinline, `wheel_block` 0 en bucles | — | 0 B | `target_budget` | verde |
| Ahorro de RAM tipo `WT_COEF` | 2/7 | `eng_wavetable.c` | **Hecho** | `wt_coef()` derivado de máscaras | — | −2 048 B `.bss` | `wavetable_test`, `resources_test` | verde |
| `voice_t` con edad/tiempos/prioridad | 5/7 | `core.h`, `voice.c` | **Hecho** | `t_on`, `t_off`, `prio` sobre `vclock` | que `prio` se fije desde las capas | +188 B `.bss`, +240 B `.text` | `steal_strategy_test` | verde |
| Robo de voces seleccionable | 5/7 | `voice.c` | **Hecho** | release / quietest / oldest / hybrid + auto | crossfade de 16 muestras en el robo | +160 B `.text` | `steal_strategy_test` | verde |
| Pruebas de polifonía | 5/7 | `tests/poly_fase5_test.c` | **Hecho** | 9 escenarios, 20 comprobaciones, criterio de 20 000 bloques para nota colgada | sostenuto (CC66), NOTE OFF fuera de orden por MIDI | 0 B | `run_tests.sh` | verde |
| Presupuesto consolidado por subsistema | 4/7 | `docs/FASE_4_7_AUDIO.md` | **Hecho** | XIP/RAM/LOWBUF/POOL/NOINIT/CPU medidos | POOL y NOINIT medidos en v2.42.53 | 0 B | `mem_report --check` | verde |
| Pops, DC y transiciones | 4/7 | `tests/pops_test.c`, `eq_dc_test.c` | **Medido**: 19 escenarios sin discontinuidad, DC < 1 000 unidades | rampas existentes (`boot_fade`, `ux_mix`, fade de motor) | captura en la unidad; el robo queda en ×1.6 | 0 B | `pops_test`, `eq_dc_test` | verde |
| Fase 6/7 (motores, síntesis, FX, UI) | 6/7 | — | **No entregada** | — | todo el alcance; el tramo izquierdo del ENV ya tiene suelo (`ui_graph.c:294`) pero sin prueba que lo fije | — | — | **pendiente** |

## 2-4. Auditoría de audio, UI y seguridad: lo que corre hoy

- Audio: `poly_fase5_test` (20/20), `pops_test` (19 escenarios, 0 fuera de límites), `five_track_test`, `eq_dc_test`
  (DC por debajo de 1 000 unidades a niveles de audio), `steal_strategy_test` (una víctima por política).
- Gates: `target_budget` 0 OVER/0 FAIL, `xip_gate` verde tras re-basar el snapshot con `xip_audit --save` (el
  `.text` había crecido 160 B con el robo seleccionable y el snapshot seguía en v2.42.54), `resources_test` 14/14,
  `mem_report --check` verde.
- Ecosistema: `install_test`, `web/test_web.mjs`, `web/test_backup.mjs`, `web/test_pkg_bounds.mjs` verdes;
  `make_release --check` y `coherence_check` verdes en la versión publicada.
- Seguridad: los *fuzzers* del repositorio (`fuzz_proj`, `fuzz_*`) y ASan/UBSan no se corrieron en esta pasada —
  quedan como pendiente explícito, no como verde.

## 6. Presupuesto permanente

Los gates que impiden regresiones silenciosas ya existen y se ejecutan en cada build: `tests/xip_gate.py`
(crecimiento por sección y reserva de XIP), `tools/mem_report.py --check` (RAM, LOWBUF, POOL, NOINIT con suelo),
`tests/target_budget.py` (CPU estático por camino con +10 %) y `tests/resources_test.py`. La regla para toda
función nueva queda escrita: declarar XIP, RAM, CPU, LOWBUF y POOL en el mismo commit que la introduce.

## 5 y 7. Publicación

El paquete, el emulador, el sitio, el instalador, los manifiestos y los SHA256SUMS se publican en la misma
versión desde este commit (`make_release --sync`, `--check`, `coherence_check`). El tag se crea local: este host no
tiene credenciales para empujar tags, así que la GitHub Release no se dispara y se informa como bloqueada, nunca
como publicada.

## Lo que esta fase NO puede afirmar

Ciclos reales, POP del códec, latencia NOTE ON→DAC, JEDEC, escritura de flash ni audio USB: requieren la FM-1
física. Nada de lo anterior se declara medido en hardware.
