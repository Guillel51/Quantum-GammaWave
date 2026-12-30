# Fase 7/8 — Optimizaciones estructurales adicionales (2026-12-30)

Cierre de la fase 7/8. No se agregaron funciones, motores, presets, efectos, controles ni UI; no se
quitaron ninguno. No se cambiaron budgets ni umbrales. El comportamiento musical y el formato de
proyecto no cambian. La validación física en FM-1 queda **[NO MEDIDO]**.

## Resumen de la entrega

| Área | Oportunidad investigada | Resultado |
|---|---|---|
| Memoria / presets | `presets_pack_init()` decodificaba los 319 records del pack (`payload_fill` desde 0 para cada índice, O(n²)) solo para obtener el bit `legacy` | **Implementado**: el mapa de 40 B se genera en build (`tools/gen_preset_pack.py` → `PRESET_LEGACY`) y el arranque solo copia los nombres. |
| Carga de presets | Poda del bitstream en `payload_fill` para saltar records previos | **Descartado con medición HOST**: 200 pasadas de 319 `preset_take` dieron ~4.0 µs/preset contra ~3.4 µs/preset del original (rama de bits más lenta). Se dejó el algoritmo original. |
| Carga de presets | Tabla de offsets por record para evitar el recorrido secuencial O(idx) | **No implementado**: coste estimado 638 B de XIP (2 B × 319) sobre un margen de 570 B tras esta fase; no cabe sin romper el piso. |
| Carga de presets | `preset_take` dentro del IRQ o flash dentro del bloque con IRQ cerrado | Ya resuelto en fases previas: el record se decodifica antes de `fm1_irq_off()`, `fm6_track_loaded()` corre con IRQ abierto y el cambio de preset de una pista silenciosa no vacía buses/performance ajenos. |
| Persistencia / robustez | Hash y validación repetidos en proyecto/autosave | Ya unificados en fases previas: `proj_hash` usa el mismo `as_mix` FNV-1a por palabras de 4 B que el autosave; un solo hash compartido cada 250 ms. Sin cambio adicional. |
| MIDI y eventos | Cola `MQ=64`, overflow y orden de eventos | Revisado: `events_block` vacía la cola en orden, el overflow hace resync completo de notas retenidas y publica el ring; no se encontró una mejora medible sin cambiar semántica. Sin cambio. |
| Scheduler / concurrencia | `events_block` recorre NTRK y ejecuta `seq_tick`/`engine_block`/`arp_step` en cada bloque | Revisado; saltar pistas exige hipótesis de estado no demostradas y arriesga comportamiento musical. Sin cambio. |
| Energía / temperatura | Frecuencia/voltaje o apagado de relojes | No se tocó ningún reloj, frecuencia o voltaje (no hay documentación ni instrumento para medirlo en esta máquina). La única mejora es menos trabajo de arranque. |
| Calidad musical | Estabilidad de voces/transiciones bajo carga | Sin cambios de DSP, voces, presets ni FX; goldens no modificados. |

## Mejora implementada

`tools/gen_preset_pack.py` extrae el último byte de cada record de las tablas fuente (el campo
`preset_t.legacy`, índice 33 del record de 34 B) y emite `PRESET_LEGACY[40]` junto al blob
empaquetado. En el firmware, `engines.c` enlaza esa constante y `presets_pack_init()` deja de
decodificar los 319 records: solo copia los 319 nombres (638 B) como antes.

El blob empaquetado sigue siendo **idéntico** (7 245 B, mismos offsets y mismos records); los bits
legacy generados son los bits 196 y 197 (DRUM 10 y 11), los mismos dos alias de siempre.

## Métricas comparativas

### HOST (llvm-mingw 23, `-O2`, mismo benchmark, 3 ejecuciones por lado)

`voices_boot()` completo (incluye `presets_pack_init()`):

| | Antes | Después |
|---|---:|---:|
| Arranque HOST | 1 227 200–1 597 900 ns (≈1.2–1.6 ms) | 107 100–251 100 ns (≈0.1–0.25 ms) |
| Trabajo dominante | 319 llamadas a `payload_fill()` con recorrido O(n²) + `memset` | 319 copias de nombre, sin decode |

La mejora es ≈5–7× en el arranque medido; es una medición HOST, no del AC791N ni de la FM-1.

### AC791N (ELF de `target build` run 52826562174, commit `02825e77`)

| Recurso | Antes (v3.6.22) | Después | Diferencia |
|---|---:|---:|---:|
| `.text` | 578 672 B | 578 536 B | **−136 B** |
| `presets_pack_init` | 172 B | 78 B | **−94 B** |
| `eng_legacy_bit` | 106 B | 100 B | −6 B |
| `.bss` | 87 784 B | 87 740 B | **−44 B** |
| Imagen XIP | 581 568 B | 581 432 B | **−136 B** |
| XIP libre (piso 2304) | 2 738 B | 2 874 B | **+136 B** (570 sobre el piso) |
| RAM `.data+.bss` / libre | 88 680 / 9 624 B | 88 636 / 9 668 B | **−44 B / +44 B** (corregido en Fase 8: la tabla decía +64 B) |
| LOWBUF / RAMTEXT / POOL spare | 26 844 / 3 904 / 12 192 | 26 844 / 3 904 / 12 192 | iguales |

`PRESET_LEGACY` pasa de 40 B en `.bss` a 40 B de rodata constante; el ahorro neto de XIP es
−136 B porque el código de arranque baja 94 B y el resto del layout del TU acompaña. `payload_fill`
(194 B), `preset_take` (102 B) y `preset_take_pk` (66 B) no cambiaron.

Comprobaciones AC791N/HOST: `target build` verde; `resource_map.py --check` verde; `xip_gate.py`
verde (`.text` −136 B, reserva +570 B); `tests/target_budget.py` verde sin mover ningún budget;
`tests/memory_layout_test.py` e `tests/irq_pairs_test.py` verdes; snapshot XIP rebasado desde el ELF
de `02825e77` con `--accept-below-ideal` (la banda ideal de 4096 sigue 1 222 B corta, como antes);
`preset_library_test.py` (309 library sounds + DRUM legacy) y `preset_slots_test.py` verdes.

## Cierre de v3.6.22 y bloqueos encontrados

El host tests de v3.6.22 falló por dos causas ajenas al DSP: el mock del editor web no tenía el
global `G_GLEN` (LINK, `G_COUNT` 76) y el baseline de píxeles no incluía los 8 frames `LARGE` de las
pantallas GLO movidos por la página LENGTH de la Fase 6. Corregido en `a8d68189`:
`web/editor.html` con `LINK`/`G_COUNT 76`, `web/test_web.mjs` aceptando 76, y
`tests/ui_pixels.txt`/`.meta.json` con solo esos 8 hashes nuevos (7 593 idénticos). `web/test_web.mjs`
pasa localmente; el baseline quedó confirmado por el runner de CI (host tests run 52826282246, release package run
52826282256, tag `v3.6.22` y release publicados).

## Riesgos pendientes

- **[NO MEDIDO] FM-1**: tiempo real, CPU, underruns, soak físico y temperatura del dispositivo. El
  ahorro de arranque HOST/ELF no prueba comportamiento en hardware.
- `preset_take()` sigue decodificando desde el record 0; en loads de presets de índice alto el coste
  es O(idx) en el hilo de UI (fuera del render). La tabla de offsets no cabe en el margen XIP actual.
- La banda ideal de XIP (4096 B) sigue sin alcanzarse (1 222 B por debajo); el piso de 2304 B sí se
  respeta con 570 B de margen.
- No se cambió la cola MIDI ni el scheduler; cualquier optimización futura ahí necesita pruebas de
  regresión de orden/overflow y medición de carga sostenida en hardware.
- La validación de píxeles de los 8 frames corregidos ya quedó confirmada por el runner ubuntu-24.04 en el
  host tests run 52826282246 de `a8d68189`.
