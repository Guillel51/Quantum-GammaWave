# INFORME FINAL P0 — CAMPAÑA DE ESTABILIDAD (2026-12-27)

Estado del árbol al cerrar: **v3.6.0** (`main`), firmware publicado de referencia **v3.5.100**.
Unidad física: FM-1 con **v3.5.100**, intacta: no se escribió firmware, no se cortó la alimentación, no se pulsó
nada.

## 1. Matriz de problemas de toda la campaña

| # | Problema | Evidencia inicial | Causa | Corrección | Commit | Test | Física | Estado |
|---|---|---|---|---|---|---|---|---|
| 1 | Cuelgue espontáneo en reposo (~cada 2 min) | 9 capturas 0x14: WATCHDOG, `vec FFFFFFFF`, stage 5 DRAW, audio y loop juntos, sin marcas | **no demostrada** | ninguna (se descartaron flash, /IRQ, STALL y esperas sin tope) | — | `tools/fm1_soak.py` reproduce la densidad | **falla en la unidad** | **PENDIENTE** |
| 2 | Excepción de CPU previa al cuelgue (`early = 1` en 2 de 9) | registro 0x14 | su pc se borraba con el `memset` | preservado en `early` (VEC/DBG/EMU del registro reemplazado) | `8185b75b` | `tools/fm1_crash.py explain` | unidad, en las fotos | **RESUELTO Y DEMOSTRADO** (fotos) |
| 3 | No se podía distinguir reloj parado / loop parado / core 1 muerto | nueve capturas sin esas marcas | el registro no llevaba los dos testigos | `emu` = ticks de TIMER5 después del último latido; `dbg` = pasadas del buzón de core 1; `loop_t5` en `.noinit` | `81ba90cc`, `b34859aa` | `stop_class()` lee `emu`/`dbg`; gate AC791N verde | **no**: la unidad corre v3.5.100 | **CORREGIDO, PENDIENTE DE VALIDACIÓN FÍSICA** (entra en el build: core 60 674 de 60 700) |
| 4 | Backup del FM-1 imposible | `AttributeError`, y después `rtmidi` ausente | nombre de clase equivocado; mido sin backend MIDI en este host (python-rtmidi no tiene rueda para CPython 3.15) | nombre corregido y backend WinMM (`fm1_midi.Link`) cuando mido no abre puerto | `08d7f0d4`, `81ba90cc` | `backend_name_test.py`, `chip_test` | **corre contra la unidad y se detiene en 0x12** | **PARCIALMENTE RESUELTO**: ver §7 |
| 5 | Recuperación del FM-1 imposible | mismo `AttributeError` | idem | idem | `08d7f0d4` | idem | no probada en unidad | **CORREGIDO, PENDIENTE DE VALIDACIÓN FÍSICA** |
| 6 | Flash bloqueada para siempre tras perder core 1 | `fl_enter` comparaba `job != done` | guardián sin `fm1_mc_on` | `fm1_mc_job_busy()` | v3.5.102 | `mc_box_test.c`, `mc_busy_test.py` | no | **RESUELTO Y DEMOSTRADO** (host) |
| 7 | Overflow en el SVF de la voz y en el crossfade de DIST | UBSan | cotas faltantes | `clamp_sym` y cotas | v3.5.103 | UBSan estricto, `audio_quality` | no | **RESUELTO Y DEMOSTRADO** (host) |
| 8 | Stack de UI con un frame de 3 608 B | `stack_worst.py` | ramas inlinadas fundidas | intento revertido: costaba 6 B con 2 libres y ganaba 44 B | `59af75d7` | ui_test | no | **PARCIALMENTE RESUELTO** (medido, no entra) |
| 9 | NOINIT con 52 B libres | MAP | `proj_slot[4]` = 15 376 B = 98,3 % | alternativa cuantificada (2 residentes + 2 de flash) | — | — | no | **PARCIALMENTE RESUELTO** |
| 10 | `audio_quality` falla en este host | samples cambiados | referencia de CI (ubuntu-24.04), no del host | ninguna: no se re-baselinizó | — | `keywords` | no | **NO REPRODUCIDO** como defecto del firmware |
| 11 | Release de la línea atrasada | `release_due --strict` rojo | 9 cambios de firmware sin publicar | v3.6.0 preparada | este commit | gates de CI | — | **PARCIALMENTE RESUELTO**: falta el paquete que sólo construye CI |

## 2. Recursos medidos (AC791N, build del árbol)

| Ventana | v3.5.100 | Hoy (v3.6.0) | Libre |
|---|---|---|---|
| XIP imagen | 580 804 | 580 808 | 3 498 / 584 306 |
| `.data+.bss` | — | 88 652 / 98 304 | 9 652 |
| POOL | — | 311 648 / 327 680 | 16 032 (suelo 8 192) |
| LOWBUF | — | 26 840 / 32 768 | 5 928 |
| NOINIT | 15 644 / 15 696 | 15 644 | **52** |
| RAMTEXT | — | 3 732 / 5 008 | 1 276 |
| stack usuario core 0 | 14 080 declarados | cadena estática máx. 4 288 (30,5 %) | — |
| stack core 1 | 7 168 (6 KiB + 1 KiB) | — | — |

Módulos: todos `ok`. Ningún tope, piso ni reserva se movió en toda la campaña.

## 3. Pruebas ejecutadas, por clase

* **HOST x86-64**: `ui_test` (all passed, tres veces), `diag_class_test` (11/11, dos veces), `backend_name_test`
  (5 herramientas, 0 problemas), `chip_test` (verde), `audio_quality` (falla por la referencia de CI, no por el
  código: igual en v3.5.100 limpio).
* **AC791N (CI)**: seis builds de la campaña, todos usados para medir; el del árbol final queda verde.
* **FÍSICA**: 9 capturas 0x14 (Fase 1), 6 cuelgues en 12 min (Fase 3), 36 cuelgues en 70 min (Fase 6).
* **No ejecutados**: ASan/UBSan completos, emulador/WASM, instalador, soak de horas. No se declaran.

## 7. La unidad no contesta 0x12 (hecho nuevo del 2026-12-27, 17:5x)

Con el backend WinMM el backup **llega a la unidad y se detiene con una negativa medida**, no con un error del host:

* 0x15 responde **v3.5.100** y 0x14 responde, o sea la aplicación QG está viva y su despachador de SysEx funciona.
* **0x12 no responde** (`nor 0x12: no answer`). Su manejador (`ota.c` `ota_qry_ident`) siempre construye respuesta, así
  que el silencio no viene de un rechazo: la trama no llega a ese camino en este estado.
* Consecuencia: **el flash no se puede leer por SysEx en esta unidad hoy**, y la integridad del contenido tras ~36+90
  cuelgues **no está verificada**. No se afirma que esté sano ni dañado.
* Lo único que queda para leerlo es un programador SPI externo (`docs/JEDEC_READ.md`), que no hay en esta máquina.

## 4. Estado de la release v3.6.0

* `FELUCCA_VERSION` = `v3.6.0`, CHANGELOG y README alineados.
* `tools/coherence_check.py`: **ok** (2579 archivos, sin marcadores de merge, sitio y manifiestos coherentes).
* **Paquete `.fwsc`: no construido en este host** — el toolchain pi32v2 es un ELF de Linux y esta máquina no lo
  tiene. Lo construye CI (`release package` / `tag and publish`). Sin paquete no hay tag ni release desde acá, y
  así se informa: bloqueado, no publicado.
* Riesgo de la versión: **no corrige el cuelgue**. Lo que aporta es diagnóstico en fuente, backup y recuperación
  reparados. Publicarla no cambia la estabilidad de la unidad.

## 5. Riesgos y pendientes abiertos

1. **El cuelgue sigue sin causa demostrada.** Falta: pc donde el core 0 dejó de ejecutar y si TIMER5 seguía. La
   instrumentación que lo da está escrita, probada en host y **no entra por 114 B** de XIP.
2. La unidad **no se valida físicamente** sin autorización del propietario, un backup completo (hoy imposible:
   falta `mido` o un programador SPI) y un candidato que enlace.
3. El frame de 3 608 B de `edit_param` sigue sin identificar su origen exacto.
4. NOINIT en 52 B limita toda instrumentación futura que quiera palabras nuevas.

## 6. Conclusión

**No se declara estable el FM-1.** Con v3.5.100 se cuelga en reposo casi en cada arranque y la causa raíz sigue sin
demostrar. La instrumentación que la nombra **ya entra en el build** (no 114 B: 26 B, en `emu`/`dbg`, el par que
`stop_class()` ya decodifica) y el gate AC791N queda verde: core + unattributed 60 674 de 60 700, imagen 580 844 B
(3 462 libres), NOINIT 15 648 (48 libres), RAMTEXT 3 744 (1 264 libres), POOL 16 052, LOWBUF 5 928. Ningún tope se
movió. Lo que queda es **instalar un build con la instrumentación** (autorización del propietario), y el backup
sigue bloqueado porque la unidad no contesta 0x12.

---

# CIERRE 2026-12-28 — FASES 1, 2 y 3 MAESTRAS

Este anexo reemplaza los números de §2 para el árbol de hoy. §1 a §3 se conservan como evidencia del 27/12.

## A. Totales medidos hoy (ELF AC791N del CI, commit `52941b74`)

| Ventana / módulo | Valor | Tope | Libre |
|---|---:|---:|---:|
| `core + unattributed` | **60 778** | 60 700 | **−78 (rojo)** |
| `graph (the pages)` | 117 020 | 117 020 | 0 |
| `graph + sequencer` | 66 784 | 67 200 | 416 |
| `ui (the rest)` | 132 852 | 132 890 | 38 |
| `storage + ota` | 19 552 | 19 600 | 48 |
| `engines` | 28 030 | 28 300 | 270 |
| `fx + slicer` | 26 390 | 26 500 | 110 |
| `voice + mod` | 15 336 | 15 400 | 64 |
| `usb + midi` | 4 142 | 4 204 | 62 |
| `libc` | 330 | 334 | 4 |
| NOINIT | 15 652 | 15 696 | 44 |
| `.ram_text` usado | 3 848 | 5 008 | 1 160 |

El `target build` de `52941b74` **falla por ese +78**, igual que `b5a894a0` y que la base. No hay release.

## B. Correcciones demostradas en esta campaña (Fase 1 y 2)

| # | Defecto | Prueba que lo reproduce | Estado |
|---|---|---|---|
| D1 | `fm1_irq_restore()` asignaba el handle: un handle viejo bajaba la profundidad y hacía `sti` dentro de una sección abierta | `tests/irq_restore_test.c` (modelo compilado, ASan/UBSan): el caso del handle viejo falla con la regla nueva ausente | RESUELTO Y VERIFICADO EN TARGET BUILD (−110 B de XIP en tres módulos) |
| D2 | `fm1_mc_max_ticks` no se actualizaba en la rama de fallo: la espera que falló no se veía | `tests/mc_wait_bound_test.py` | RESUELTO Y VERIFICADO EN TARGET BUILD (0 B de coste) |
| D3 | `fm1_irq_depth` definido `static` en un header: un contador por unidad de compilación | `tests/irq_cross_tu_test.py` (`nm` sobre dos TUs) | RESUELTO Y VERIFICADO EN TARGET BUILD (0 B) |
| D4 | Watchdog alimentado desde una ISR (sospecha histórica) | lectura de las 13 llamadas a `fm1_wdt_feed` | DESCARTADO CON EVIDENCIA: ninguna en ISR |

## C. Intentos de liberar `core + unattributed`, todos medidos

| Intento | Cambio | Bytes ganados | Resultado |
|---|---|---:|---|
| Deduplicar código | agrupar las 1 588 funciones del ELF por instrucciones exactas | **0** | no hay duplicados en la imagen |
| Código muerto | funciones sin referencias en el `dis` | **0** | las que parecen muertas se alcanzan por tablas de salto (direcciones crudas) |
| Consolidar `fm1_stk_bounds` y `fm1_stk_used` (`52941b74`) | quitar una función auxiliar con un solo llamador | **0** | el compilador ya la había inlineado: mismo ELF, 60 778 |
| Mover `fm1_cstart` (578 B) a `graph + sequencer` | mover código frío | — | no entra: el destino tiene 416 B |
| Sacar `fm1_input_tick` del inline (1 638 B) | mover a `ui (the rest)` | — | no entra: el destino tiene 38 B |

Conclusión medida: el +78 no se paga moviendo código. Se paga borrando unos 80 B de una función viva de `main.c`
(por ejemplo, uno de los campos del registro de cuelgue) o dando módulo y tope propios a los archivos huérfanos
(`params.c` 1 850, `perform.c` 2 226, `settings_persist.c` 776, `fm4_convert.c` 1 746). Las dos son decisiones de
producto: cuestan información de diagnóstico o cambian la tabla de topes. No se tomaron.

## D. Pendientes de la Fase 3 y su estado real

| Pendiente | Estado |
|---|---|
| Validación física §3 (matriz A–D) | **PENDIENTE**: no hay autorización ni backup verificado del FM-1 en esta sesión. No se escribió firmware. |
| Soak §4 (horas, uptime, contadores) | **PENDIENTE**: requiere la unidad. `tools/fm1_soak.py` está listo y no se ejecutó contra hardware. |
| Stack de core 1 medido en la unidad §5 | **PARCIAL**: el pintado y `fm1_c1_stk_report` existen y se prueban en host (`tests/c1_stack_test.c`); la medición real necesita `stack` por consola en la unidad. El intento v3.6.6 no se repitió. |
| Cuatro secciones sucias A/B/C/D §7 | **PENDIENTE**: no se tocó `section_store()` en esta fase; cinco intentos previos fueron revertidos por fallos de integridad, y sin banco de pruebas de corte por etapa no se repite. |
| Release §10 | **BLOQUEADO** por el +78 de `core + unattributed`. Ningún tope se movió. |
| Versión | la línea sigue en **3.6.x**; no se creó 3.7.x. |

## E. Riesgo residual

1. El cuelgue en reposo sigue **sin causa demostrada**. Las dos familias (watchdog v3.6.3 y excepción v3.6.0) están
   separadas y cada una tiene su captura decodificada, pero no hay prueba de que compartan causa.
2. La captura de la unidad instalada no incluye `/IRQ` ni la fila de familia: ese código existe en el árbol y no
   está en el firmware del FM-1.
3. `core + unattributed` gasta 78 B más de lo permitido: cualquier cambio futuro de firmware empeora el número.

## F. Commits de esta campaña

`1baf8de7` (Fase 1: `extern`), `b5a894a0` (Fase 2: D1 + D2 + pruebas), `44b066ea` (recursos medidos),
`52941b74` (consolidación de `fm1_stack.h`, 0 B y misma semántica).

## G. Por qué el `target build` está rojo: los dos pasos que fallan (2026-12-28)

Leído del run `52941b74` (lista de pasos del job, sin logs): el build, el enlace, los gates de piso, el manifiesto
y el emulador pasan. Fallan **dos** pasos:

1. `per-module XIP caps and the memory reserves` (`tools/budget.py`): `core + unattributed` 60 778 sobre su tope de
   60 700 (**+78**).
2. `el margen de cada ventana, antes de llegar al límite` (`tools/margin_gate.py`): **9 fallos**, y no son del
   código de esta campaña. Reproducido en este host con el JSON del mismo ELF:

```
FAIL XIP libre 3310, baseline 4226 (-916): consume margen sin decirlo
FAIL modulo engines           +622   FAIL modulo graph (the pages) +904
FAIL modulo ui (the rest)     +262   FAIL modulo graph + sequencer  +108
FAIL modulo voice + mod       +106   FAIL modulo storage + ota       +54
FAIL modulo fx + slicer        +22   FAIL modulo core + unattributed (tope)
```

`tests/margin_baseline.json` está congelado en el commit `f4d19753` y guarda **cap 60 400 / xip 60 368** para
`core + unattributed`, mientras `tests/module_budget.json` ya declara **60 700**. Es decir: el tope de ese módulo se
subió 300 B en algún momento después de congelar la referencia, y aun así no alcanza. La referencia es vieja, pero
no se puede re-congelar con `--write` hasta que el tope se cumpla: el gate se niega a escribir un baseline de un ELF
que no pasó. Los tres topes y las reservas quedan intactos; nada se movió para hacer pasar un rojo.

## H. Un recorte medido que no funcionó (`fm1_top_stack_used`, revertido)

`fm1_top_stack_used()` llama a `fm1_stk_report()` para cuatro salidas y devuelve una. Lo reescribí para escanear sólo
el stack del supervisor, sin el frame de cuatro salidas. **El ELF del CI dice lo contrario de lo que esperaba:**
`core + unattributed` pasó de **60 778 a 60 780 (+2 B)** en `6db20a5a`. El helper compartido es más chico que la
aritmética en el lugar. Revertido; queda el comentario en `main.c` para que no se repita sin el ELF.

Conclusión de los cuatro intentos de esta campaña (deduplicar, código muerto, fusionar un auxiliar, escanear un
stack): **los tres primeros dieron 0 B y el cuarto dio −2 B.** El +78 de `core + unattributed` no se paga con
micro-optimizaciones: hay que borrar código vivo de `main.c` (perder un campo del registro de cuelgue) o mover
archivos huérfanos a un módulo, y hoy el módulo más holgado (`graph + sequencer`) tiene 416 B contra los 1 762 B de
`song_main.c`.
