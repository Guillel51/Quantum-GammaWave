# FASE 10/10 — Rendimiento, timing musical, recursos y release final (2026-12-18)

Versión de árbol al cerrar: **v3.4.55** (v3.4.54 publicada antes, con FASE 8 y sus correcciones).
Clases de evidencia: `[HOST]` x86-64 Windows/llvm-mingw, `[TARGET]` ELF AC791N de CI, `[WASM]` emulador de CI,
`[STATIC]` lectura de código y `[UNIT]` unidad física (ninguna en esta sesión). No se flasheó ni escribió la FM-1.

## 1. Timing musical — discrepancia encontrada y corregida

**Hallazgo real**: `key_age()` en `firmware/src/seq.c` convertía ticks a muestras con la constante fija de 24 MHz
(`(d * 963) >> 19`) e ignoraba `FM1_TICKS_PER_US`. En el firmware objetivo (`FM1_TICKS_PER_US 24`) el número era
correcto; pero en los tests de host que simulan 1 tick/µs (`FM1_TICKS_PER_US 1`) la edad de una tecla se dividía
por ~544 en vez de convertirse a muestras. El test original solo pulsaba teclas dentro del mismo bloque (±31
muestras), así que el error quedaba oculto por el redondeo a 1/32 de paso.

**Corrección**: `key_age()` ahora usa `FM1_TICKS_PER_US`; en el objetivo conserva la ruta sin división
(`24 MHz`, `(d * 963) >> 19`) y en host/simulación usa `(d * 441) / (FM1_TICKS_PER_US * 10000)`.

**Prueba nueva** (`tests/timing_fidelity_test.c`, caso A2): una tecla que llegó **300+ muestras (6,8 ms, >8 bloques)**
antes del bloque que la procesa debe grabarse en su microtime real (+12/32 de paso). El código anterior **falla**
(caso A2 FAIL, verificado compilando el `seq.c` previo); el corregido **pasa** en `[HOST]`.

| Aspecto | Estado medido | Clase |
|---|---|---|
| Llegada de tecla vs posición grabada | 1/32 de paso; edad exacta aunque la tecla espere >8 bloques | HOST |
| Liberación / duración real | mide desde la primera muestra abierta; 8/16 y 4/16 correctos | HOST |
| MIDI note-on/off sub-ms | conserva 1/64 ms y orden de cola; dos notas simultáneas sin pérdida | HOST |
| Acorde de 3 teclas / 8 notas rápidas | todas conservadas, sin duplicar ni reordenar | HOST |
| Reproducción con microtime ± | +10/32 y -8/32 dentro de un bloque, en orden | HOST |
| Formato de proyecto | microtime de 5 bits sobrevive ida/vuelta | HOST |
| Latencia física de entrada / DMA / IRQ | **NO MEDIDA**: no hay FM-1 física; el firmware ya expone `inp` con `key_press`, `key_noteon`, `key_dac` | bloqueo externo |
| Cuantización automática | no se introdujo; REC Q sigue siendo un parámetro del usuario | STATIC |

## 2. CPU y peor bloque de audio

`tests/load_max_test.c` (host x86-64, presupuesto 725 µs por bloque de 32 muestras a 44,1 kHz; clases distintas
en AC791N, ver `tests/target_budget.py` en CI) se amplió con un sexto escenario FASE 10 que verifica que los
**10 motores** seleccionables son aceptados y los rota bajo 5 partes, 12 voces, FX en todos los buses, CC de
corte y MIDI entrando/saliendo:

| Escenario | avg | p50 | p99 | max | >725 µs |
|---|---:|---:|---:|---:|---:|
| 5 partes, 5 motores, todos los buses | 21,6 | 20,8 | 45,8 | 88,3 | 0 |
| igual, cambio de preset cada 64 bloques | 20,7 | 20,6 | 35,5 | 54,3 | 0 |
| igual, MIDI entrando mientras suena | 23,2 | 22,9 | 30,7 | 57,8 | 0 |
| 12 voces en una parte (robo repetido) | 10,3 | 6,4 | 24,0 | 25,5 | 0 |
| material denso del secuenciador + DRUM | 17,9 | 18,6 | 26,8 | 50,7 | 0 |
| **FASE 10**: 5 partes, 10 motores, 12 voces, FX, MIDI | 18,2 | 18,1 | 28,0 | 28,5 | 0 |

`tests/poly_stress_test.c` `[HOST]`: 24 notas a 12 voces, sin denegar notas, robo contado, pico = lo que suena,
cambio de motor bajo acorde sin voces colgadas; bloque 6 partes+FX (sí, el test conserva su nombre histórico)
28,30 µs de host. **No** hay medición de ciclos del AC791N en esta sesión: el presupuesto estático de
`target_budget.py` y los números de `.text`/RAM son la referencia objetivo de CI.

No se cambió el DSP ni se recortaron voces/motores para bajar tiempos: 12 voces, 10 motores y 5 partes se
mantienen. El único cambio de ruta caliente es el acceso a `FM1_TICKS_PER_US` en `key_age()`, resuelto en
compilación a la misma expresión sin división del objetivo.

## 3. Rendimiento gráfico

`tests/frame_bench.c` `[HOST]`, 5000 llamadas (no es el panel de la FM-1):

| Medida | ns/call host |
|---|---:|
| `ui_input()` solo | 532 |
| `ui_leds()` solo | 374 |
| `ui_draw()` solo (pantalla asentada, sin forzar) | 15 933 |
| frame completo input+leds+draw | 18 022 |
| igual con una tecla mantenida | 17 520 |
| `autosave_sig` / `autosave_quiet` / `fill` / `poll` | 5,6 / 3,1 / 16,3 / 296,9 |

Coste por pantalla HOME (ns/call host, forzado vs asentado): main 631 401 / 141 159; visualizer 661 394 / 424 550;
overview 446 653 / 31 111; mixer 2 569 680 / 39 792; performance 3 645 289 / 43 033. El redibujado parcial
(funciones de firma) es 4,5–84,7× más barato que pintar la pantalla completa. Los gráficos corren en el bucle
principal, nunca dentro de `fm1_alnk0_irq`; el test de carga de audio mide el ISR aparte. No se vio flickering ni
solapes nuevos: la matriz de píxeles y el lint de UI se verifican en `host tests` (CI); en host local se ejecutó
`ui_render --selftest fase8` y `--addtv` sin errores, no la revisión visual completa.

## 4. Recursos críticos (medidos en ELF AC791N de CI, commit 71f8d6bc, v3.4.55)

| Recurso | Usado | Ventana / cap | Margen | Estado |
|---|---:|---:|---:|---|
| XIP imagen | 580 256 B | 584 306 B (app slot) | 4 050 B | 46 B bajo el ideal 4 096; sobre piso 2 304; aceptado en `tests/xip_snapshot.json` |
| RAM `.data+.bss` | 89 376 B | 98 304 B | 8 928 B | sobre piso 8 192 |
| POOL | 310 604 B | 320 512 B | 9 908 B | sobre piso 8 192 |
| LOWBUF | 26 840 B | 32 768 B | 5 928 B | |
| RAMTEXT (RAM code) | 3 940 B | 5 988 B | 2 048 B | en el piso |
| NOINIT | 15 696 B | 15 696 B | 0 B | exacto; no crece (diagnóstico empaquetado en `icfg`) |
| Módulo `ui (the rest)` | 132 706 B | 132 800 B | 94 B | FASE 8 declarada (+116 sobre baseline) |
| Módulo `graph (the pages)` | 116 560 B | 117 000 B | 440 B | página de fallo movida aquí |
| Módulo `core + unattributed` | 59 336 B | 60 400 B | 1 064 B | margen recuperado en FASE 10 |
| Módulo `engines` | 28 248 B | 28 300 B | 52 B | |
| Módulo `voice + mod` | 15 266 B | — | — | +36 declarado |
| WASM emulador | build `emulator` de CI | — | — | empaquetado y verificado en CI |

Stack: usuario 14 080 B / supervisor 7 936 B / guardas 256 B; núcleo 1: 6 144 B + 1 024 B de excepción
(`firmware/app.ld`). No hay medición de pila real en unidad (bloqueo externo); `tests/stack_watermark.c` es host.

**Vigilancia al publicar v3.4.55**: FASE 9 añadía código en `main.c` (core + unattributed, 202 B libres) y en
`fm1_irq.h`/`fm1_stack.h` (XIP libre 4 098 B). Se liberó core moviendo la pantalla de fallo (`crash_page`,
`ap/apx/api/af`, `crl`) a `ui_dxb_crash.c` (presupuesto de `graph (the pages)`), con lo que el ELF final de CI
quedó en 59 336/60 400 B de core, 116 560/117 000 B de graph y 4 050 B de XIP libre. No se movieron caps, pisos
ni reservas; el XIP se aceptó explícitamente bajo el ideal en `tests/xip_snapshot.json` por FASE 9/10.

## 5. Auditoría de funcionalidades contra la última referencia oficial (v3.4.54)

| Función | Referencia v3.4.54 | v3.4.55 | Evidencia |
|---|---|---|---|
| Pistas | **5** (`NPART 5`, `NTRK 5`; la 6.ª se retiró en `ffe482e9`, v2.42.1) | 5 | `core.h`; load_max/poly_stress; no se perdió nada en FASE 8–10 |
| Voces | 12 compartidas | 12 | load_max, poly_stress, steal_strategy |
| Motores | 10 seleccionables (0,2,3,5,7,10,11,12,14,15) | 10 | load_max FASE 10 verifica los 10 aceptados |
| Presets / proyectos | biblioteca, SAVE/LOAD, compatibilidad 6→5 | igual | preset_swap, project_test, robust_test |
| FX / cadenas | REVERB/CHORUS/DELAY/DIST/… por pista y buses | igual | load_max, stress_live, fx tests |
| MIDI / USB / TRS | USB-MIDI, clock, CC, PC, learn | igual | timing_fidelity, midi_control, midi_uart |
| Secuenciador / ARP / SCL | 64 pasos, swing, microtime, 14 modos ARP, escalas | igual | timing_fidelity, etapa7_audit, seq tests |
| DRUM / DRUM-X | KIT 3, X-MOD, 8 torres ADDTV, WTABLE 1–3 | igual | selftest fase8, --addtv, matrices FASE 8 |
| Modulación / automatización / grabación | matriz, motion, REC/overdub | igual | motion_test, timing_fidelity |
| Voice stealing | 4 políticas | igual | steal_strategy, voice_steal |
| Instalador / Web Studio / emulador | versión de la release | sincronizado por CI | coherence/site/emulator |
| Seis pistas | **no** existen en la referencia | sigue en 5 | retirar la 6.ª costó 3 036 B RAM y 1 388 B XIP; restaurarla pide +4 448 B RAM y deja 4 480 B < piso 8 192 B, además de proyecto/UI/tests |

## 6. Pruebas de estrés y regresión ejecutadas

| Prueba | Clase | Resultado |
|---|---|---|
| `timing_fidelity_test` (A, A2 nuevo, B, C, D, E, F, G) | HOST x86 | ok; el caso A2 falla con el `seq.c` anterior |
| `load_max_test` (6 escenarios, incluido 5 partes/10 motores/12 voces/FX/MIDI) | HOST x86 | ok, 0 bloques >725 µs, ningún pico >4× p99 |
| `poly_stress_test` | HOST x86 | ok, 5 partes + FX, 12 voces, robo contado |
| `load_max_test` verificación de 10 motores | HOST x86 | ok (10/10 aceptados) |
| `crash_report_test`, `crash_stability_test.py` | HOST x86 + static | ok tras FASE 9 |
| `frame_bench` | HOST x86 | medido (tabla §3) |
| `ui_render --selftest fase8`, `--addtv` | HOST x86 | ok |
| `host tests` de CI (run 50368610067) | CI ubuntu-24.04 | ok |
| `target build` (50368610047), `emulator` (50368610008), `coherence` (50368610252), `release package` (50368610071), `ci-diag` (50369498229), `tag and publish` (50367209719) | CI | ok; release/tag v3.4.55 con 5 assets; sitio, emulador e instalador sirven v3.4.55 |

No ejecutadas / bloqueadas: hardware físico FM-1 (latencia, jitter, pila real, JEDEC, escritura, recuperación),
toolchain AC791N local (solo CI), `frame_bench` no demuestra fluidez del panel real, y no se reprodujo ningún
reinicio aleatorio.

## 7. Pendientes revisados

- Issues abiertos: **0**. PR abiertos: **0** (API GitHub, 2026-12-18).
- `TODO`/`FIXME`/`XXX` en `firmware/src` y `firmware/hal`: **0**.
- Checks rojos heredados de FASE 8 resueltos antes de esta release: UB de fase ADDTV (`ui_graph.c`), 6 goldens
  WTABLE por POSMOD Q8, baseline de píxeles del runner, snapshot XIP del ELF AC791N y declaración `ui=210`.
- `release package` del commit fa93ad59 falló porque el árbol aún tenía host tests rojos (píxeles/XIP); la
  publicación de v3.4.54 se rehizo con el commit e9b20b50 (target OK, coherencia OK, host y release en curso).
- Bloqueos externos reales que no se declaran resueltos: unidad FM-1 física (no disponible; no se flashea por
  regla del propietario), credenciales/entorno de hardware, y la decisión de producto sobre restaurar una sexta
  pista (requiere liberar ≥4,5 KiB de RAM y cambiar formato/UI/tests/goldens; no cabe hoy sin violar el piso).
- Documentación: este informe y `docs/FASE9_ESTABILIDAD_2026-12-18.md`; CHANGELOG/README se actualizan con
  `tools/ship.py` en el commit de v3.4.55.

## 8. Cierre de publicación

El cierre usa el flujo oficial (`tools/ship.py --note ...`) sobre `main` limpio: bump v3.4.55, CHANGELOG,
README, push, CI completo, tag/release, emulador/WASM, Web Studio, instalador, sitio, manifiestos y SHA-256.
**Cierre real de v3.4.55**: publicada con `tools/ship.py` el 2026-12-18 (release `v3.4.55`, 5 assets, tag
`v3.4.55`); `host tests`, `target build`, `emulator`, `coherence`, `release package` y `ci-diag` en verde;
`site_check.py` sin fallos (portal, emulador e instalador sirven la versión). Recursos del ELF en §4.
