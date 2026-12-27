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
