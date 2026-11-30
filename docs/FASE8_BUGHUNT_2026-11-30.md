# FASE 8/9 — bug hunt, regresiones y cierre de pendientes (2026-11-30)

Alcance de esta pasada, sin adornos: **no se ejecutó hardware**. Todo lo que sigue es host x86 (este VM) o
lectura del árbol. Nada aquí es una validación de la FM-1 física, y ningún paquete se publicó (§4 de
`AGENTS.md`).

## 1. Lo que se ejecutó, con su clase

| qué | cómo | resultado |
| --- | --- | --- |
| Suite de host completa | `NO_PACKAGE=1 ./tests/run_tests.sh` | **6 840 comprobaciones en verde, 3 grupos rojos** (detalle en §3) |
| Instalador | `python3 tests/install_test.py` | pasa (2 casos salteados por falta de paquete/restore oficial: no cuentan como verde) |
| Web / backup / límites de paquete | `node web/test_web.mjs`, `test_backup.mjs`, `test_pkg_bounds.mjs` | los tres pasan |
| ASan/UBSan | grupo `churn` de la suite (150 iteraciones de motores + preset + FX + MIDI bajo notas retenidas) | pasa |
| Golden renders | 320 renders, todos los motores y presets de fábrica | **0 cambiados, 0 perdidos** |
| Salud / voces / ruteo | mismas 320 escenas | 0 fallas de salud, 0 de voces/ruteo, 0 crashes |
| Seis pistas | `six_track_test` (60 s, 10 voces) | pasa solo y en la corrida A; falla en la corrida B (ver §4) |
| Filtros y EQ | `eq_dc_test`, `eq_response_test`, `eq_state_test`, `eq_sweep_test`, `filter_types_test` | pasan (NOTCH/SHELF medidos por `track_filter`) |
| Presets / bancos | `persistence_test`, `fm6bank_test`, `preset_swap`, `load` | pasan |
| Coherencia de release | `tests/release_due.py` | **10 commits después de `v2.29.1`, sin tag** |

## 2. Bug corregido en este pase: el arnés de CPU comparaba ticks de reloj como si fueran medidas

`tests/regress.c`, gate de `CPU ns`: en esta VM `getrusage` cuenta el tiempo de proceso en pasos de **10 ms**
(medido: `cpu_ns_tick()` = 10 000 000 ns). Cada ventana de un job es un segundo de audio y cuesta 2,8–3,7 ms,
o sea **menos de un tick**, así que todas las filas volvían el mismo número exacto: `idle_drums`,
`3parts_full_drums` y `6parts_full` leían las tres 226.78 ns/muestra y `idle_click` 0.00. Un mix de seis
pistas no puede costar lo mismo que un bombo quieto: eso era el reloj.

El gate latía `FAIL: every job on this host is 197 % slower than its baseline`, y el baseline del 8 de
noviembre en la misma máquina tiene valores variados (63.4 / 67.3 / 70.3 / 85.4 ns), o sea que el problema
apareció con la contabilidad del host, no con el código.

**Arreglo:** `cpu_ns_tick()` mide el paso del reloj de CPU y `ns_below_tick()` decide si ese paso es más
grande que la ventana de *todas* las filas. Si lo es, el grupo dice `NOT MEASURED (…the rows would report the
clock)`, imprime el paso y **no compara nada**: ni verde ni rojo, y el resumen lo repite. **Ningún umbral se
movió** (+20 % de mediana, +40 % de fila, `CPU_NS_*` intactos), y en un host cuyo reloj resuelve la ventana
todo se compara como antes. Verificado: `regress` sale 0, 320 goldens idénticos, y en la suite el grupo
reporta `CPU ns NOT MEASURED (this host cannot resolve a job window: not a pass)`.

## 3. Regresiones reales encontradas (no corregidas en este pase)

Ninguna es ruido: las tres salen del mismo trabajo de las fases 6/7 y son **bloqueos de publicación**.

| # | dónde | medición | causa |
| --- | --- | --- | --- |
| 1 | enlace AC791N (`./build.sh`) | `image 588 524 B` contra `APP_SLOT 583 612` → **+4 912 B**; `ld` falla | el árbol no entra en el área de aplicación; ver `docs/RELEASE_POLICY.md` |
| 2 | `tests/mem_budget.py` (mapa AC791N) | `NOINIT` **16 020 usados de 15 696 (−324)**, `RAM` 96 752 usados, **1 552 libres** contra suelo 4 096 | las tablas empaquetadas se mudaron a `.bss`/`.noinit` y se comió el aire; `.noinit` termina pegado a `boot_info`/mailboxes, no puede crecer |
| 3 | `tests/target_budget.py` | `BLOCK_PATH 34 582` contra presupuesto `34 380` (**+202**); `events_block` 34 317 con techo 33 321 también por encima | el lector de tablas LZ4 agregó trabajo al bloque de mezcla; el resto de las rutas está en presupuesto |

Las tres se miden igual: mapa de enlace y desensamblado pi32v2, clase "build AC791N", nunca dispositivo.

## 4. Falso positivo clasificado: `six_track_test`

- Corrida A (suite): **0 bloques tardíos** de 82 687, peor 230.7 µs, p99.9 24.2 µs → verde.
- Corrida B (suite): **23 tardíos (0.028 %)**, peor **3 637.7 µs**, p99.9 258.5 µs → rojo por
  `fewer than 0.01 % of blocks late`.
- Aislado, host quieto: **0 tardíos**, peor 122.1 µs, p99.9 23.9 µs → verde.

Mismo binario, mismo umbral. Un peor caso de 3.6 ms es un segmento del planificador, no cómputo de audio
(el p99.9 de 258 µs contra un deadline de 725 µs deja 2.8× de aire). Clase: host compartido. **El umbral no
se tocó.** Lo correcto es lo que ya hace `regress` con su mediana: repetir la ventana cuando solo falla el
criterio de tardíos y quedarse con la mejor pasada. Queda anotado como el siguiente cambio de ese test.

## 5. Pendientes históricos: estado re-verificado

| pendiente (dónde estaba) | estado hoy | evidencia |
| --- | --- | --- |
| DICE ALL dependía del `rng_state` que dejaban los tests previos (`AUDIT_PR1.md`) | **cerrado** | `tests/ui_test.c` siembra `rng_state` antes de cada tirada (10086, 10149, 10207: "the same diced song whatever ran before"), y la suite lo corre 50 veces |
| medidores de la página FX eran código muerto (`AUDIT_UI_2026-11-11.md`) | **cerrado** antes de esta fase | `perform_test` mide VU real L/R independiente; el grupo pasa |
| MORPH A/B persistentes | **no aplica como bug**: el MORPH es un parámetro (`P_MORPH`) con extremos A/B que el usuario define; lo que se guarda por preset es el valor, no una copia de la voz | `params.c` (rail `GR_MORPH`), `eng_drum.c` (MRPH), `morph_audible_test`, `morph_six_test` |
| PHASE sin pantalla propia | **no aplica como bug**: sus parámetros están en EDIT 1/2 + MORPH + FILTER y el render lo cubre | `AUDIT_UI_2026-11-11.md`, renders `edit_*`, suite UI |
| `AUDIT_PR1` "SHA-256 sin autenticidad" | **vigente como límite del diseño** (hash detecta corrupción, no manipulación); la firma Ed25519 es histórica (`docs/SIGNING.md`) | matriz de `docs/VALIDATION_MATRIX.md` |
| "no hay release" (`docs/RELEASE_POLICY.md`) | **vigente**: 10 commits sin tag; el árbol no linkea | `tests/release_due.py` |

## 6. Bloqueos reales para la publicación final

1. **El árbol no linkea**: 4 912 B de más en XIP. Sin enlace no hay paquete, no hay tag, no hay release.
2. **`NOINIT` −324 B y `RAM` con 1 552 libres** (suelo 4 096): aunque el enlace entrara, el mapa de RAM está
   por debajo del suelo declarado en `tests/mem_budget.json`.
3. **`BLOCK_PATH` +202** sobre su presupuesto absoluto.
4. **Instalador**: los dos casos que necesitan el paquete y el restore oficial se saltean; no hay paquete que
   probar mientras (1) siga abierto.
5. **Unidad física**: nada de esto se leyó ni se escribió en la FM-1, y no se va a hacer (§3 de `AGENTS.md`).

El orden de resolución no es negociable: (2) y (3) son RAM y ciclos, se arreglan con el mismo tipo de trabajo
que (1); (1) es el que desbloquea todo lo demás, y su camino medido está en `docs/RELEASE_POLICY.md`.
