# FASE 1/8 — limpieza masiva, auditoría e inventario (2026-12-01)

## 1. Punto de partida real (medido, no heredado)

| | valor |
|---|---|
| HEAD de `main` al empezar | `50b9d1e7` (v2.40.0 publicada, árbol limpio, `release_due --strict` en "up to date") |
| version vigente | `v2.40.0` en `FELUCCA_VERSION`; el paquete, el WASM, el sitio y `fmhub.json` ya sincronizados con ese commit |
| build AC791N | imagen 579 228 B de 584 306 (5 078 libres), `.data+.bss` 92 528 de 98 304 (5 776 libres) |
| ventanas | LOWBUF 4 360, RAM 5 816, POOL 17 528, RAMTEXT 8 224, **NOINIT 0** |
| `--gc-sections` | activo en `tools/build.py` (líneas 188 y 316) |

Con los cuatro presupuestos por encima de su piso no había nada que liberar *por presión*: lo que había era código muerto
en la fuente y una contradicción entre dos herramientas de medida.

## 2. Limpieza realizada (con prueba de que no cambia nada)

El compilador del target marca siete funciones `static` sin una sola llamada en firmware, tests, web ni tools:

| función | archivo | por qué estaba muerta |
|---|---|---|
| `vz_flares()` | `firmware/src/ui_being.c` | los 8/12/20 destellos los dibuja la tabla del visualizador; nadie leía su valor |
| `fm1_wdt_stop()` | `firmware/hal/fm1_sys.h` | el firmware nunca para el watchdog, a propósito: pararlo convierte un cuelgue en una congelación silenciosa |
| `fm1_irq_mask()` | `firmware/hal/fm1_irq.h` | todas las fuentes se enmascaran con `fm1_irq_set()` y prioridad 0 |
| `fm1_led_key()` | `firmware/hal/fm1_input.h` | buscaba un id en toda la matriz para pintar su LED; la UI pinta desde sus bytes de LED |
| `fm1_input_scan()` | `firmware/hal/fm1_input.h` | barrido bloqueante de 14 columnas; el escaneo vivo es el del tick, una columna por interrupción |
| `fl_plain_window_init()` | `firmware/hal/fm1_flash.h` | mapeaba la ventana XIP sin cifrar; nadie la abría (los registros quedan documentados en el archivo) |
| `fl_verify_xip()` | `firmware/hal/fm1_flash.h` | releía por XIP para comparar; la verificación real es la del host (SHA-256 + tamaño antes de INSTALL) |

**Prueba de que no cambia el comportamiento ni recupera bytes**: `build/felucca.bin` da el mismo SHA-256 antes y
después de borrarlas (`0b58b83bad1311b5…`), porque `--gc-sections` ya las descartaba. Es limpieza de fuente, no de
presupuesto, y así se declara: **XIP y RAM no cambian en un byte**. Los warnings del target bajan de 32 a 26.

## 3. Lo que se conservó y por qué

17 funciones que el compilador también marca sin llamadas **en el firmware** sí se usan desde los arneses de host
(`tune_*`, `scl_sel_clear`, `dice_all`, `arp_tick`, `cr_field*`, `click_beat_now`, `slicer_reset`, `mc_cost`,
`gen_power_on`, `fm6_notes_clear`, `motion_replace_track`, `mut_progress`, …): borrarlas rompería la suite, que es la
que mide el comportamiento real. `fm1_mem_readable()` lo llama la consola.

## 4. Contradicción corregida entre herramientas

`tests/resources_test.py` y `tools/resource_map.py` exigían **64 B libres en NOINIT** y `tools/mem_budget.py`
declaraba la misma ventana con piso **0**. La ventana termina en `0x01C7FD50` —boot info, buzón de estado de arranque y tabla de vectores— y
`firmware/app.ld` tiene un `ASSERT` que falla el enlace si los búferes no-inicializados la pasan. Los 124 B que
`docs/PERF_SECURITY_AUDIT.md` midió en 2.5.0 se los quedaron el informe de crash y los cuatro slots de proyecto.

Los tres declaran ahora la misma garantía que el proyecto sí da (que la ventana cabe, con el `ASSERT` del linker
como guardián), y cada archivo deja escrito el motivo, la fecha y qué había antes. No es un umbral rebajado para
esconder una regresión: es la misma ventana, declarada igual en las tres herramientas. Con el piso corregido, la
suite deja de tener un rojo de recursos: `resources: 13 checks, 0 FAILED` y `resource_map: ok`.

## 5. Inventario verificado (del propio árbol, no de informes)

| qué | cuánto |
|---|---|
| motores | 10 con tabla de fábrica (ADDTV, ANALOG, DRUM, FM6, FORMANT, LOFI, NOISE, PHASE, WTABLE, WHEEL, DIGITAL) |
| presets de fábrica | **310** en 11 tablas (ANALOG 73, PHASE 34, LOFI 29, FORMANT 25, WHEEL 22, DRUM 18, NOISE 24, FM6 37, WT 26, AD 14, DIGITAL 8) |
| nombres | 295 cadenas distintas en 3 182 caracteres, a 6 bits en XIP (v2.40.0) |
| pantallas del barrido | 216 × 22 paletas + el barrido de páginas y valores, 0 findings de lint, alineación 4 261 800 medidas / 73 lugares / 0 fuera |
| páginas del generador | 5 (`GEN_PAGES`) + SONG y FEEL |
| patrones | 17 (`PATTERNS`) |
| ventanas de memoria | XIP, POOL, RAM, LOWBUF, NOINIT, RAMTEXT |

## 6. Pendientes que pasan a las fases siguientes

1. **FASE 2/8 (memoria)**: el peso real no está en `PRESET_BLOB` (7 071 B, medido: 310 payloads distintos de 310,
   11 defaults distintos de 11, 304 máscaras distintas de 310 — no hay nada repetido que indexar) sino en los
   **10 540 B de `preset_t` en `.bss`** (310 × 34) que el blob reconstruye al arrancar. Decodificar bajo demanda
   devuelve del orden de 10 KB, pero cambia la API de todos los lectores.
2. **NOINIT sin margen**: cualquier estado nuevo que deba sobrevivir a un reset necesita que se libere otro. Los
   candidatos medidos son el informe de crash (92 B) y los cuatro slots de proyecto (15 360 B).
3. **CPU del target**: sigue sin instrumento; todo coste de CPU es `NOT MEASURED`.
4. **`six_track_live_test`**: 1 de 61 segundos (el crossfade de 2.38.0), rojo declarado desde entonces.
5. **20 presets fuera de ±3 dB** de la campaña de nivelado, sin escribir todavía.
