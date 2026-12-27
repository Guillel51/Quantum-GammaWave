# FASE 6/7 — ESTABILIDAD FÍSICA DEL FM-1 (2026-12-27)

Unidad: **FM-1 física**, firmware **v3.5.100**, cable USB-MIDI. Todo lo de hoy es lectura: **no se instaló nada**,
no se cortó la alimentación y no se pulsó ningún control, porque cada cosa de esas necesita al propietario.

## 1. Candidato: no hay ninguno instalable hoy, y por qué

| Requisito | Estado |
|---|---|
| commit y versión identificados | sí: `main` = `984ef55c`, firmware publicado v3.5.100 (tag `7a6e804a`), árbol en v3.5.103 sin tag |
| paquete y SHA-256 | v3.5.100 verificado: `felucca-v3.5.100.fwsc` = `4d59a270…4841`, igual al release |
| candidato con la instrumentación de la Fase 4 | **no enlaza**: 114 B sobre el cap de `core + unattributed` |
| backup completo verificado | **no obtenido**: ver §2 |
| procedimiento de recuperación probado | **no probado**; su herramienta estaba rota y se arregló hoy (§2) |
| autorización del propietario | **no pedida**: sin candidato que enlaza, no hay nada que autorizar |

O sea: no se instala nada porque no hay firmware que instalar, y porque la prueba física exige un backup que hoy
no se pudo completar.

## 2. Dos herramientas del procedimiento estaban rotas, y se arreglaron

`tools/fm1_backup.py` (backup de sólo lectura de los 1 MiB) y `tools/fm1_restore.py` (la recuperación) llamaban a
`fm1_install.MidiBackend()`, **una clase que no existe**: se llama `MidoBackend`. Los dos morían con
`AttributeError` antes de abrir el puerto — es decir, la unidad **no se podía respaldar ni recuperar** con este
árbol. Arreglado en los dos, con `tests/backend_name_test.py` (5 herramientas, 0 problemas) y `tests/chip_test.py`
en verde (**chip / backup test passed, 0 failed**).

Lo que sigue faltando para el backup real: el módulo `mido` no está instalado en esta máquina (`ModuleNotFoundError`
al abrir el backend), y el lector externo (`tools/fm1_flash_read.py`) necesita un programador SPI que no hay.

## 3. Matriz de reposo: A medido, el resto pendiente

| Esc. | Condición | Estado | Evidencia |
|---|---|---|---|
| A | HOME sin interacción | **VERIFICADA EN HARDWARE** | `tools/fm1_soak.py --scenario A`: 17 sondeos, 7 incidentes en 13 min (`artifacts/…/soak/soakA.jsonl`); hoy de nuevo: count 54 → **90** en ~70 min de reposo |
| B–J | otras páginas, audio en silencio, sin MIDI, idle tras sesión | **PENDIENTE DE HARDWARE** | requiere que el propietario deje la unidad en cada estado |
| Matriz de actividad, audio y producción (§3–§5) | — | **PENDIENTE DE HARDWARE** | requieren manos, notas y transporte |

**Dato físico de hoy:** el `count` del registro pasó de 54 a 90 sin que nadie tocara la unidad: **unos 36 cuelgues
en ~70 minutos**, uno cada ~2 min. Todos con el mismo patrón ya documentado (WATCHDOG, `vec FFFFFFFF`, stage 5
DRAW, audio y loop juntos, sin marcas). La densidad es tal que cualquier sesión de soak en reposo falla.

## 4. Recuperación: lo que la evidencia alcanza a decir

* La unidad **sigue arrancando** después de 90 reset por watchdog: responde 0x14 en cada sondeo y el registro se
  reescribe completo (`FM1_CR_FULL` puesto, CRC y nonce correctos) captura tras captura.
* El registro de cuelgue **sobrevive** a los resets y no se pierde: los 34 incidentes nuevos se leyeron sin error.
* **No verificado**: integridad de flash, de presets y de proyectos. Eso necesita el backup completo del §2, que
  hoy no se pudo correr. No se afirma que estén sanos.

## 5. Soak prolongado: no hecho

No se puede hacer un soak de horas contra un firmware que se cuelga cada ~2 minutos: la primera hora ya da ~30
incidentes idénticos y no aporta información nueva. El soak de horas tiene sentido **después** de instalar un
candidato que enlace, y eso exige los 114 B y la autorización del propietario.

## 6. Qué queda preparado para cuando exista candidato

1. Liberar 114 B de XIP y aplicar la instrumentación (`1a579ec3`).
2. `python3 tools/fm1_backup.py --out backup/…` con `mido` instalado → backup de dos pasadas con SHA-256.
3. Autorización explícita del propietario y su firmware anterior preservado.
4. Matriz de §3–§5 con `python3 tools/fm1_soak.py --scenario <letra>` abierto en cada bloque y el propietario
   usando el instrumento.
5. Soak de 3 h en bloques de 20 min alternando reposo y actividad, con 0x14 cada 30 s.

## 7. Estados por prueba

| Prueba | Clase |
|---|---|
| Reposo sin interacción (A), 13 min + 70 min | VERIFICADA EN HARDWARE — **falla** (7 y ~34 incidentes) |
| Herramientas de backup y recuperación | VERIFICADAS EN HOST (test nuevo, `chip_test` verde) |
| Backup completo de la unidad | PENDIENTE DE HARDWARE (falta `mido` o programador SPI) |
| Matriz de actividad, audio, producción | PENDIENTE DE HARDWARE |
| Soak de 3 h | PENDIENTE DE HARDWARE, y sin sentido antes de un candidato que enlace |
| Estabilidad del FM-1 | **NO declarada**: la unidad se cuelga en reposo con la versión instalada |
