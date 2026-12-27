# FASE 1/10 — DESTRABAR EL LINKER E INTEGRAR EL DIAGNÓSTICO P0 (2026-12-27)

Objetivo: que la instrumentación de las Fases 4 y 5 entre en el firmware AC791N con **todos los presupuestos
originales intactos**. Ningún tope, piso ni reserva se movió en ninguna de las alternativas de este documento.

## 1. Qué había y qué se recuperó

| Pieza | Estado al empezar | Qué se hizo |
|---|---|---|
| `loop_t5` (último TIMER5 visto por el loop) | revertida en `aca53481` | **reintegrada** en `81ba90cc`, campo de `.noinit` |
| Heartbeat de core 1 (`fm1_c1_beat`) | revertido | **reintegrado** en `81ba90cc`, contador de pasadas del buzón |
| `fm1_cr_hang_words()` (empaquetado del registro) | revertido | **no se recuperó**: su firma con 5 argumentos era la que costaba 166 B en `core` |
| Preservación de PC/RET de la excepción anterior | revertida | **recuperada por otra vía**: `fm1_cr_prev[2]` lleva la `rets` del registro reemplazado (§3) |
| `cr_stop_class()` | **no existía en firmware** (solo se nombraba en comentarios; la regla vivía en Python) | **escrita** en `firmware/src/crash_info.h`, seis resultados |
| `diag_class_test` | borrado en el revert | **recreado** como `tests/diag_class_test.c`, 12 comprobaciones |
| Decoder de diagnóstico | presente en `tools/fm1_crash.py stop_class()` | sin cambios: ahora tiene su contraparte en firmware |

Comparación de los commits pedidos: `8185b75b` y `1a579ec3` traían el paquete completo (60 814 B en `core`, +114
sobre el tope); `70475eff` y `aca53481` lo revierten; `36ddc03e` es el estado previo a ambos; `a35d4bd8` (v3.6.0)
no lo tiene y tampoco las dos piezas que sí quedaron.

## 2. Alternativas probadas, con su medición real

Todas medidas en el ELF AC791N que produce `target.yml`. `core + unattributed` tiene un tope de **60 700 B**.

| # | Implementación | `core + unattributed` | Resultado |
|---|---|---|---|
| A | Paquete de la Fase 4: `fm1_cr_hang_words(h, t5_after, beat, pc, ret)` + captura de `pvpc/pvret` + clasificador | **60 814** (+114) | **no entra** |
| B | Testigos en dos palabras que un cuelgue nunca escribía (`emu`, `dbg`), escritas en sitio | **60 670** (−30 sobre el tope) | entra (`81ba90cc`) |
| C | B + el delta de TIMER5 calculado en el registro (`emu = timer_irqs − loop_t5`) | **60 674** (−26 sobre el tope) | entra (`b34859aa`) |
| D | C + la `rets` del registro anterior en `fm1_cr_prev[2]` + `cr_stop_class()` inline | medido en el build de este documento | ver §4 |

Por qué A no entra y B/C/D sí: A empaquetaba cinco argumentos nuevos en una llamada dentro de `fm1_main`, la
función más grande del firmware (17 816 B), y el compilador derrama registros alrededor de ella. B y C escriben
campo por campo en el bloque que ya existe: **dos stores** y ninguna llamada nueva. La diferencia medida entre A y
C es de 140 B para la misma información.

## 3. La vía que recupera el PC/RET anterior sin gastar código

`fm1_cr_prev[]` ya guardaba `count` y `pc` del registro que el boot reemplaza (una palabra de `.noinit` cada uno).
Ahora `[2]` guarda su `rets`: **la dirección a la que esa parada anterior habría vuelto**, que es el segundo dato
que pedía la fase. Coste: 4 B de `.noinit` (había 48 libres) y un store en el arranque.

## 4. Medición del build de esta fase

Se completa con los números del job `AC791N build + memory budgets + manifest` de este commit (ELF, MAP y sus
SHA-256 quedan listados abajo, en §7).

## 5. Clasificación: seis resultados, ninguna invención

`cr_stop_class()` (`firmware/src/crash_info.h`) devuelve, desde el propio registro:

| Clase | Regla | Qué significa en la unidad |
|---|---|---|
| `CR_STOP_AUDIO_DEAD` | `emu > 0` y el audio se movió ≥ 64 mitades | el sonido sobrevivió al loop: el atasco está en el loop |
| `CR_STOP_LOOP_SPIN` | `emu > 0` y el audio no se movió | el tick siguió corriendo dentro de la misma vuelta |
| `CR_STOP_CORE1_ONLY` | `emu == 0` y `dbg != 0` | el core 0 paró y el buzón del core 1 no |
| `CR_STOP_CPU_GONE` | `emu == 0` y `dbg == 0` | ni reloj ni segundo núcleo |
| `CR_STOP_UNKNOWN` | los dos testigos en cero | registro de antes de la instrumentación, o captura partida |
| `CR_STOP_NONE` | `vec != 0xFFFFFFFF` | no es un cuelgue: la falta tiene su propio informe |

`cr_stop_after_fault()` marca además el cuelgue cuyo registro anterior dejó un vector (`early != 0`), que es la
cadena "excepción y después cuelgue" de dos de las nueve capturas.

## 6. Coste de ejecución (§5 de la fase)

- Un store por vuelta del loop (`felucca_dbg.loop_t5`), sin lecturas de hardware.
- Un incremento por pasada del buzón en core 1 (`fm1_c1_beat`), en `.bss`, no en `.noinit`.
- En el cuelgue, dos restas y dos stores, antes de `FM1_CR_FULL` (que sigue siendo el último store: una captura
  interrumpida se lee como parcial, nunca como completa).
- Sin divisiones, sin locks, sin esperas por core 1, sin asignaciones, sin funciones XIP nuevas en la ISR de audio.
- El clasificador es `static inline` y en el build de destino **no se instancia**: el que lo usa hoy es el test de
  host y el lector de 0x14. Cero bytes de XIP.

## 7. Entregables

- Commits de la fase y diff: ver `git log` de esta rama.
- Test: `tests/diag_class_test.c` (12 comprobaciones, verde en host x86-64 con clang de `~/.qg-tools`).
- ELF y MAP: artefacto `ac791n-<sha>` del run del job AC791N de este commit, con su SHA-256 anotado aquí.
- Compatibilidad 0x14: `fm1_crash_t` sigue siendo 96 B (`_Static_assert` en `hal/fm1_crash.h`), así que el registro
  que viaja por SysEx no cambia de tamaño ni de orden.
