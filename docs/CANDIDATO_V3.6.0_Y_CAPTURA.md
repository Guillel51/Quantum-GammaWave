# CANDIDATO v3.6.0 Y PROCEDIMIENTO DE CAPTURA (2026-12-27)

Este documento deja listo el firmware candidato y cómo se captura con él. **No se instaló nada en la unidad del
propietario**: la unidad sigue con v3.5.100 y su flash no se tocó.

## 1. Qué es el candidato

| Campo | Valor |
|---|---|
| Versión | **v3.6.0** (`FELUCCA_VERSION`, `firmware/src/felucca.c`) |
| Commit | el de este documento en `main` (ver §5; el paquete y su manifiesto nombran el mismo) |
| Paquete | `release/felucca-v3.6.0.fwsc`, producido por el workflow `release package` de ese commit |
| ELF/MAP | artefacto `ac791n-<sha>` del workflow `target build` del mismo commit |
| Recurso medido | XIP 580 844 / 584 306 (3 462 libres); `core + unattributed` 60 674 / 60 700; NOINIT 15 648 / 15 696; POOL 16 052 libres; LOWBUF 5 928 libres |

Qué trae, sobre v3.5.100:

1. **Los dos testigos del cuelgue en el registro 0x14**: `emu` = ticks de TIMER5 corridos después del último
   latido del loop, `dbg` = conteo de pasadas del buzón de core 1. Cuestan 26 B y el registro sigue midiendo 96 B.
2. **`cr_stop_class()`** en el firmware: la regla que convierte esos dos números en una clase (§4), la misma que
   lee `tools/fm1_crash.py`.
3. `fm1_cr_prev[2]`: la `rets` del registro que el arranque reemplaza.
4. `fm1_mc_job_busy()` en la ventana de flash (v3.5.102): después de perder core 1, guardar o cargar vuelve a
   funcionar sin apagar la unidad.
5. Los clamps de audio de v3.5.103 (SVF de la voz y crossfade de DIST).
6. Backup y recuperación del FM-1 arreglados (la clase del backend se llamaba mal y no abrían el puerto).

Qué **no** trae: ninguna corrección de la causa del cuelgue. No está demostrada.

## 2. Antes de instalar (lo hace el propietario, no este agente)

1. **Backup completo verificado**. Hoy no se pudo: la unidad no contesta 0x12, así que el backup por SysEx no está
   disponible y la alternativa es un programador SPI externo (`docs/JEDEC_READ.md`). Sin un backup que se pueda
   restaurar, no se instala.
2. **Firmware anterior preservado**: el paquete v3.5.100 publicado (`release/felucca-v3.5.100.fwsc`, SHA-256
   `4d59a270…4841`) es la vuelta atrás.
3. **Autorización expresa del propietario.** La instalación la ejecuta él; este agente no escribe en la unidad.

## 3. Instalación (procedimiento, no ejecutado)

`python3 tools/fm1_install.py --package release/felucca-v3.6.0.fwsc` con la unidad en modo instalación, o el
instalador del sitio. Después de instalar, **una lectura de 0x15** tiene que decir `v3.6.0`: si dice otra cosa, la
instalación no ocurrió y no se sigue.

## 4. Procedimiento de captura

### 4.1 Sondear cada 30 s

```bash
python3 tools/fm1_soak.py --scenario A --minutes 120 --period 30 \
    --out artifacts/forensics/v3.6.0/soakA.jsonl
```

`--scenario A` es reposo sin interacción (la condición donde la unidad se cuelga hoy). Cada sondeo lee 0x14 y
escribe una línea; al final, `python3 tools/fm1_soak.py --summary <archivo>` da sondeos, minutos, sondeos sin
respuesta e incidentes nuevos por `count`.

Recomendado: una pasada **con el cable conectado y el sondeo andando** (120 min) y una pasada **con la unidad
aislada** (sin host hablando, 120 min, con una sola lectura al final). La segunda es la que dice si el cuelgue
necesita al observador: nunca se midió.

### 4.2 Leer el registro

```bash
python3 tools/fm1_crash.py --save artifacts/forensics/v3.6.0/crash_<n>.json
```

El JSON trae los 96 B del registro y el texto de `explain()`/`stop_class()`: `vec`, `stage`, `page`, `gx`, `emu`,
`dbg`, `etm[0..3]`, `early`, `reset`.

### 4.3 Qué significa cada clase

`cr_stop_class()` mira `vec`, `emu`, `dbg` y las mitades de audio (`etm[1]` al latido, `etm[2]` al reset):

| Clase | Condición | Lectura |
|---|---|---|
| `CPU GONE` | `emu == 0` y `dbg == 0` | ni el reloj de milisegundos ni core 1 se movieron: el CPU dejó de atender interrupciones o se detuvo |
| `CORE 1 ONLY` | `emu == 0` y `dbg != 0` | core 1 siguió pasando por el buzón y core 0 no: el atasco es del core 0 |
| `LOOP SPIN` | `emu > 0` y el audio no se movió | el tick siguió corriendo dentro de la misma vuelta del loop |
| `AUDIO DEAD` | `emu > 0` y el audio se movió ≥ 64 mitades | el sonido sobrevivió al loop: el atasco está en el loop, no en el audio |
| `NOT DETERMINED` | `emu == 0` y `dbg == 0` en un registro anterior a esta versión | los testigos no existen: no se inventa una clase |
| `NONE` | `vec != 0xFFFFFFFF` | no es un cuelgue: es una falta y tiene su propio informe |

`cr_stop_after_fault()` agrega **AFTER FAULT** cuando el registro anterior dejó un vector (`early != 0`).

Con los nueve registros de v3.5.100, la expectativa es `CPU GONE` o `CORE 1 ONLY`: las mitades de audio no
avanzaron entre el último latido y el reset, así que el audio se paró con el loop (ver
`docs/REVISION_CRITICA_CAMPANA_2026-12-27.md` §1). El candidato dirá cuál de las dos, y eso es lo que hoy no se sabe.

## 5. Paquete y hashes (medidos)

Artefacto `ac791n-e577c13c04ac1a2fb854659b504e8284adedbbaa` del workflow `target build` del commit `e577c13c`
(`target build` y `coherence` verdes; `host tests` y `release package` seguían corriendo al escribir esto):

| Archivo | Bytes | SHA-256 |
|---|---|---|
| `felucca.fwsc` | 610 572 | `268c3ecceb85f5f74c6e7b301899cc27881cfca754f4373bfc3fd1904224f153` |
| `felucca.elf` | — | `18e9862d10146644c1555d604b8d9a476f4b9b815242aa451e2005cdc559e6e1` |
| `felucca.map` | — | `0e4c016dc444d64e2620022ad2a54bb817c1ab4d6321d43c71904c7919689d21` |
| `felucca.bin` | — | `6ba4335877f200ff6bb1fd082e7f56b556b179dcd38e28e5d73911d0d1c86f53` |

**Reproducibilidad medida**: el `.fwsc` de `e577c13c` es byte por byte el mismo que el de `7c3ae386` y el de
`1e8bd0b0`, tres commits con el mismo firmware y distinto árbol de documentos. Mismo SHA-256 en los tres. El
paquete de release con su manifiesto (`release/felucca-v3.6.0.fwsc` + `build-manifest-v3.6.0.json`) lo produce el
workflow `release package`; hasta que ese job cierre, el candidato está **construido, medido y descargable desde el
artefacto de CI**, pero no publicado como release.
