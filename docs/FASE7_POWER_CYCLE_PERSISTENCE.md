# FASE 7/10 — POWER CYCLE, ESTADOS PERSISTENTES Y RECUPERACIÓN (2026-12-28)

Estado: `main` al cerrar esta fase. Clases: **HOST** (x86-64), **firmware AC791N** (ELF del CI), **física** (ninguna:
no se escribió el FM-1). El boot general no se tocó.

## 1. Defecto demostrado y corregido: una RAM virgen nombraba un cuelgue

`cr_stop_class()` (`firmware/src/crash_info.h`) leía `vec`, `emu` y `dbg` y **nunca preguntaba si había un registro**.
`cr_family()`, al lado, sí lo hacía.

En un arranque frío, `.noinit` es RAM que **no sobrevivió**: 0xFF en todas partes. Eso se lee como

```
vec = 0xFFFFFFFF   <- el vector del cuelgue
emu = 0xFFFFFFFF   <- más ticks que los 80 000 que caben en 8 s
```

y la función contestaba **AUDIO DEAD** (o LOOP SPIN) para un encendido en el que no pasó nada. La página estaba a
salvo porque su llamador pasa antes por `cr_boot_show()`, que sí pide el magic; la función no. Cualquier otro lector
habría impreso un cuelgue que la unidad nunca tuvo.

**Prueba que falla antes y pasa después:** `tests/crash_boot_states_test.c` (nuevo, registrado en `tests/run_tests.sh`).
Corre seis encendidos sobre el mismo firmware:

| Estado | Qué debe decir |
|---|---|
| RAM virgen (0xFF) | sin registro, sin familia, sin página, **sin clase** |
| registro de watchdog | la clase que nombran los testigos (AUDIO DEAD / LOOP SPIN) |
| registro de excepción (VEC 1) | no es cuelgue: `CR_STOP_NONE` |
| registro roto (magic sí, `emu` imposible) | **sin clase** |
| marca de máscara | `CR_FAM_MASK` |
| testigos en cero | `UNKNOWN` |
| el mismo incidente dos veces | una sola página; dos rondas y el bucle de arranque se corta |
| 3 mitades después del loop | "juntos", no "el audio sobrevivió" (la captura del 24/12) |

Antes del arreglo: **2 FAILED** (`cold 0xFF: no stop class invented`, `torn: an impossible tick count names no class`).
Después: **`crash boot states: passed`**, y siguen verdes `crash_report`, `crash_stability` y `diag_class`.

**Corrección:** la función pide el magic primero y rechaza un `emu` imposible (`0xFFFFFFFF`) con el mismo test. Una
comparación más en `graph (the pages)`, que está en 117 020 / 117 020; el ELF del CI dice el coste exacto.

## 2. Inventario de `.noinit`: cada objeto y su guardia

Lo que sobrevive a un reset suave y **no** a un apagado es exactamente esto. Cada uno tiene su regla, y las leí en el
código:

| Objeto | Guardia | Dónde |
|---|---|---|
| `fm1_crash` (96 B) | magic `CRSH` antes de copiar, mostrar o clasificar | `fm1_crash.h`, `crash_info.h` |
| `felucca_dbg` | su propio `magic` | `audio.c` |
| `fm1_mc_bar` | magic `JAR1` + `barred` | `fm1_multicore.h` |
| `fm1_cr_marks` | lo lee y lo limpia `fm1_cr_marks_boot()` (RAM) | `fm1_irq.h` |
| `fm1_irq_depth` | lo pone a 0 el mismo `fm1_cr_marks_boot()` | `fm1_irq.h` |
| `fm1_crash_in_fault` | lo limpia `boot_leds()` en **cada** arranque | `main.c:301` |
| `fm1_c1_beat` | lo pone a 0 el propio core 1 al entrar en su bucle | `fm1_multicore.h` |

No quedó ningún objeto de `.noinit` sin guardia o sin reinicio declarado.

## 3. Diferencias entre un arranque limpio y uno tras una sesión

Lo que **cambia** (y lo que el firmware hace con eso):

- **`fm1_crash` y `fm1_cr_marks`**: un arranque tras un cuelgue encuentra un registro; el boot escribe uno nuevo, copia
  el anterior a `fm1_cr_prev` y **no** restaura la sesión (`boot_clean = 0`). Un apagado limpio no deja registro.
- **`fm1_mc_bar`**: si el core 1 se perdió, la barra sobrevive al reset suave y el equipo sigue con un core hasta que
  se apaga. Un **apagado la borra**: tras el power cycle el core 1 se vuelve a probar (autotest de ocho trabajos).
- **`felucca_dbg`**: los contadores son absolutos desde el arranque; el boot conserva los del ciclo anterior para el
  registro de cuelgue (`loop_halves`, `halves`, `gdb`).
- **`boot_safe`** (`.bss`): lo pone `fm1_cstart` si la corrida anterior murió en sus primeros 30 s; sobrevive solo a un
  reset suave.

Esa lista **no explica todavía** que los cuelgues aumenten después de un power cycle. El estado que el power cycle
borra (la barra del core 1, los contadores) hace la corrida *más* instrumentada y con el core 1 recién probado, no
menos. **No declaro una causa**: ninguna de las hipótesis de esta fase tiene una reproducción que la sostenga.

## 4. Integridad de los datos de usuario (leída y probada, no reescrita)

`storage.c` guarda dos copias por objeto, con **CRC de cabecera** (`hcrc`) y **CRC de carga** (`crc`), y `st_current()`
elige la copia válida; `st_body()` verifica el CRC antes de entregar el cuerpo. Lo cubren, ya en el árbol, con cortes
de energía simulados:

- `tests/storage_cut_test.c` — corte en cada paso de escritura.
- `tests/persistence_test.c` — corte en cada paso de la migración y del guardado de presets ("el siguiente arranque lo
  rehace"), más el rollback de un guardado fallido.
- `tests/project_test.c`, `tests/proj_cache_sim_test.c` — importación y caché de slots.

Ninguno de esos tests se debilitó ni se re-baselinizó. **No se borró ni se reemplazó ningún dato de usuario.**

## 5. Pruebas ejecutadas en esta fase (HOST)

| Prueba | Resultado |
|---|---|
| `crash_boot_states_test.c` (nuevo) | **2 FAILED antes del arreglo**, `passed` después (16 comprobaciones) |
| `crash_report_test.c` | ok (decodificación, región, diag pack, stack plan) |
| `crash_stability_test.py` | ok |
| `diag_class_test.c` | las cuatro clases, el umbral, el wrap, NOT DETERMINED, AFTER FAULT |
| `irq_pairs_test.py` | 16 sitios, todos cierran la máscara |
| `storage_cut_test.c` | **40 objetos, 160 cortes, passed**: cada corte en una escritura deja la copia anterior legible |
| `persistence_test.c` | *persistence test passed* (migración con corte en cada paso, rollback de un guardado fallido) |

No ejecutados aquí: el build AC791N y **cualquier power cycle físico**, que no se hizo.

## 6. Riesgo residual

1. **Sin acceso físico no hay verificación** de que el power cycle real se comporte como el estado simulado.
2. El aumento de watchdogs después de un apagado **sigue sin causa demostrada**.
3. `graph (the pages)` está en 0 B libres y `core + unattributed` +78 B: cada corrección en esos módulos sigue
   costando un rojo más.

## 7. Commits

Este commit: `cr_stop_class()` pide el magic y rechaza el `emu` imposible; `tests/crash_boot_states_test.c` nuevo y
registrado; este documento.
