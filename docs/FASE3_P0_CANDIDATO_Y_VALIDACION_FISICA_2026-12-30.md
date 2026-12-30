# FASE 3 P0 — CANDIDATO v3.6.19 Y PROTOCOLO DE VALIDACIÓN FÍSICA EN LA FM-1 (2026-12-30)

Deja documentado el firmware candidato reproducible de la release v3.6.19 y el protocolo para validarlo en la
unidad del propietario. **Este agente no instaló ni flasheó nada: la validación física la ejecuta el propietario**
(AGENTS §3). Hasta que él la haga, no hay evidencia física de Fase 3: todo lo de §1 es CI y el árbol del repo, y lo
de §2–§5 es protocolo, no resultado.

Sigue a `docs/FASE2_P0_CAPTURE_PART_2026-12-30.md` (instrumentación) y a
`docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md` (H1/H2 de Fase 1).

## 1. El candidato

| Campo | Valor |
|---|---|
| Versión | **v3.6.19** (`FELUCCA_VERSION`) |
| Commit de firmware (el que construye la imagen y el paquete) | `14626f4871853093ce82ecb6661ad84b8add1764` |
| Commit del conjunto de release (manifiestos, paquete, sitio) | `ecf6fc8c044e56c934eda3e42693714d17e14afa` |
| Tag | `v3.6.19` (anotado, sobre `ecf6fc8c`) |
| GitHub Release | publicada 2026-12-30T05:42:13Z |
| Paquete | `felucca-v3.6.19.fwsc` (asset de la Release; copia en `release/felucca-v3.6.19.fwsc`) |
| Identidad del build | `FM-1_965`, imagen 581 412 B |

**Verificado [HOST]**: `release/felucca-v3.6.19.fwsc` tiene el mismo SHA-256 que `felucca.fwsc` del artefacto
`target build` del commit `14626f48` (`sha256sum` local, coinciden byte a byte). El paquete publicado es el que
construyó CI desde `14626f48`; `ecf6fc8c` solo agrega lo que lo publica.

### 1.1 Hashes medidos

Manifiesto del paquete: `release/felucca-v3.6.19.fwsc.manifest.json`, formato `qg1-release-1`, `keyid` vacío
(sin firma), `created` 2026-12-30T05:41:22Z, `build_sha256`
`ac59443b44f0cd0e42c27a4c22ff83eadc6114de1068b68664c2cc4a56c5e250`, `commit`
`14626f4871853093ce82ecb6661ad84b8add1764`; manifiesto de build `release/build-manifest-v3.6.19.json`. Los dos
figuran en `release/SHA256SUMS` (raíz: `SHA256SUMS`).

| Archivo | Bytes | SHA-256 |
|---|---|---|
| `felucca-v3.6.19.fwsc` | 610 572 | `2728f5e5607ecea8c689607cc7662d1622432b145a9e32023a88be53e779a3bb` |
| `felucca.bin` (imagen de app) | 581 412 | `67aef0f0cfecc8722322ece6d05069ca7bce6c787d27ab16e96e010302cc7472` |
| `loader/ota.bin` | 7 416 | `fcf49562cd7510cf7e853f05a95300b0c20f988c5b364d0f617bf6d8fa3ec7d8` |
| `felucca-v3.6.19.fwsc.manifest.json` | — | `af6caa45eb5c2f09f7d4a4ad47ed001eb9117384bf1a45262c46675f3e74b44b` |
| `build-manifest-v3.6.19.json` | — | `1fcfe6b08b60d4187e0fdfc091c60c43c0c445e3614652135b85265dd9845642` |
| `felucca.elf` (artefacto `target build` de `14626f48`) | — | `0e10d3250f030071e818892aa9b3ccc03823614af802cb86c830b1f08862806e` |
| `felucca.map` (mismo artefacto) | — | `f6dca566a0ff8ce4c6e85734cf03262c25487f8f53fb4cbfdd38ec67a99cc403` |
| `felucca.dis` (mismo artefacto) | — | `03b74f0e152d33b7b547ffd2aa974b4f50ae5de12208d4e8883cd47dfda6a239` |
| `qg1-emulator-v3.6.19.zip` | — | `64a8d43824f8d419dd5cf808e733f80a7ccf1e336783a7e8dcaf3300be9ddab0` |
| `qg1.wasm` (del zip; commit `14626f48`) | 1 470 319 | `7e6a7296655f3803664f11769050ba8c7ab3cf70b40f6d235e2179b9c51d2e77` |

Vuelta atrás: `release/felucca-v3.6.18.fwsc`, 610 572 B, SHA-256
`67cb925d1c8561a9c626baed3ba252c6570561cca60a5d9b8b46387ec037a54b`.

### 1.2 Recursos y configuración del build

Del manifiesto de build (`checks: ok`): RAM `.data+.bss` 88 648 B de 98 304; pool 308 300 B, libres 12 192;
LOWBUF 26 840 B de 32 768; código XIP 471 736 B + constantes 106 780 B; código RAM 3 904 B de 5 008; alcance de
llamadas 8 344 B; `.ram_text` 1230 instrucciones, 5 llamadas dentro de `.ram_text.fault`, todas nombradas.
Config: la de defecto (`FELUCCA_CDC`, `FELUCCA_FLASH`, `FELUCCA_FM4`, `FELUCCA_HOTRAM`, `FELUCCA_OTA`, … todos
`default`). Toolchain: `jieli-linux-toolchains-20260730.1` (clang 4.0.1); SDK AC791N con `uboot.boot`
`4e3b4c22…6ded4`, `cfg_tool.bin` `27657995…d1b`, `cfg/eq_cfg_hw.bin` `41167491…ea7d` (los hashes completos están en
el manifiesto de build).

### 1.3 Reproducir

Con el SDK y la toolchain de §1.2, en el commit `14626f48`:

```bash
./build.sh --release 3.6.19
python3 tools/make_release.py --sync      # paquete + manifiestos
python3 tools/coherence_check.py
```

El resultado esperado es el `.fwsc` de SHA-256 `2728f5e5…a3bb` (el mismo del artefacto de CI y de la Release).
**No reproducido localmente [NO MEDIDO]**: en esta máquina no está la toolchain pi32v2; la igualdad medida es
entre el artefacto de CI de `14626f48` y el asset publicado.

### 1.4 Attestation: estado real (abierto)

- GitHub devuelve **2 attestations** para `sha256:2728f5e5…a3bb` (API de attestations, consultada hoy).
- El workflow `release` del tag `v3.6.19` (`ecf6fc8c`, run 52688776522) terminó **failure**: el job `build / build`
  falló en su propio `host suite` por `regression: golden renders, health, voices, CPU budget` y **no corrió** el
  emulador (`no emcc`); `verify` quedó `skipped`. El workflow `release` de `v3.6.18` falló igual. El `release
  package`, `host tests`, `target build` y `coherence` de `14626f48` (y los de `ecf6fc8c` / `1a381900`) están
  verdes.
- Es un asunto del entorno del build atestiguado (no de este cambio ni de Fase 2/3), y queda **pendiente**; no se
  corrigió acá. El paquete publicado no depende de ese job: es el asset del `release package`.

## 2. Antes de tocar la unidad (lo hace el propietario)

1. **Backup completo verificado** y firmware anterior preservado (`release/felucca-v3.6.18.fwsc`, hash de §1.1).
   Sin un backup que se pueda restaurar, no se instala (misma regla que `docs/CANDIDATO_V3.6.0_Y_CAPTURA.md` §2).
2. **Lectura previa del registro** (solo lectura de `0x14`, no borra nada):
   `python3 tools/fm1_crash.py --save artifacts/forensics/v3.6.19/pre_crash.json`. Si hay un registro anterior,
   guardarlo: el próximo incidente lo reemplaza.
3. **Instalar el candidato** con el instalador del sitio o
   `python3 tools/fm1_install.py release/felucca-v3.6.19.fwsc --sha256 2728f5e5…a3bb`. Antes se puede comprobar
   sin escribir con `python3 tools/fm1_install.py release/felucca-v3.6.19.fwsc --verify-only`.
4. **Confirmar que quedó v3.6.19**: `python3 tools/fm1_install.py --info` (identidad/versión) y/o
   `python3 tools/fm1_crash.py --save …` (la Release trae `v3.6.19`). Si no dice v3.6.19, no se sigue.

## 3. Protocolo de observación (no destructivo)

El agente no ejecuta nada de esto sobre la unidad; queda escrito para el propietario.

1. **Uso normal**: tocar el sintetizador como siempre (reposo, audio, menús, páginas con gráficos como SLICER,
   sesiones largas). No hace falta provocar el fallo; si aparece, se captura.
2. **Al ver la pantalla roja o un reinicio inesperado**: anotar hora y qué se estaba haciendo; fotografiar la
   página (las dos si hay segunda). La página sirve de corroboración (hora, `pc`, `rets`, flags); **no imprime
   INISR, RE/RX ni SF**: la fuente de esos campos es la lectura de `0x14`.
3. **Leer el registro lo antes posible**, sin volver a flashear y sin apagar si se puede evitar (el registro vive
   en `.noinit`; otro incidente o un cuelgue posterior lo reemplaza):

   ```bash
   python3 tools/fm1_crash.py --save artifacts/forensics/v3.6.19/crash_<n>.json --hex artifacts/forensics/v3.6.19/crash_<n>.hex
   ```

   Es solo lectura de `0x14`. Si el MIDI de Windows está bloqueado (ver `docs/FM1_USB_CRASH_CAPTURE.md` §13),
   la ruta alternativa es `python3 tools/fm1_winusb.py --read-crash --save … --raw …`.
4. **Sondeo pasivo opcional** (solo lee `0x14` y registra cada incidente nuevo):

   ```bash
   python3 tools/fm1_soak.py --scenario A --minutes 120 --period 30 --out artifacts/forensics/v3.6.19/soakA.jsonl
   ```

5. **Entregar**: JSON + `.hex` + foto + hora/acción. Con el JSON, `fm1_crash.py` imprime `LAYOUT` y `WHO STOPPED`;
   la lectura de §4 se hace sobre esos números, nunca sobre la foto.

## 4. Cómo leer el próximo registro y decidir H1 frente a H2

### 4.1 Campos (claves del JSON de `fm1_crash.py`)

El registro mide 96 B (`fm1_crash_t`, `firmware/hal/fm1_crash.h`). El JSON separa `etm` (lista de 4),
`icfg`, `nested`, `pc`, `rets`, `usp`, `core`, ….

| Nombre en el pedido | Dónde está | Qué es |
|---|---|---|
| **FULL / PART** | `nested & 0x02` (`FM1_CR_FULL`) | **FULL**: el tail XIP terminó y puso el bit como último store. **PART**: el tail no corrió (el bloque RAM quedó como quedó) |
| centinela `STKT` | `etm[3] == 0x53544B54` | lo escribe el bloque RAM en **toda** captura desde v3.6.19. Sin `STKT`, un PART es de otro build o está partido: `etm` e `icfg` son de la corrida anterior → **no sirve para H1/H2**. Ojo (Fase 3/3): v3.6.17/18 también lo escribían cuando `usp` estaba en la pila de usuario; `STKT` solo no prueba el build |
| **INISR** | `nested & 0x80` (`FM1_CR_INISR`) | `1`: el `ssp` del marco estaba por debajo de `_sstack_top` (0x01c7bf80) → había un marco de ISR vivo: la excepción interrumpió una **ISR** (y prueba v3.6.19+). `0`: código de **tarea** si la unidad corre v3.6.19+ (confirmar con 0x15); un PART viejo con `usp` en ventana también da 0. Se conserva en PART y en FULL |
| **RE** (`rete`) | PART con `STKT`: `etm[1]` | `f[17]` del marco de excepción (el bloque RAM lo guarda directo). En FULL **no existe**: el tail reescribe los 4 `etm` con la traza |
| **RX** (`retx`) | PART con `STKT`: `etm[2]` | `f[18]` del marco. Igual que RE |
| **SF** | PART con `STKT`: `icfg` | palabra **cruda de `SFC_CON`** leída a la entrada del manejador. `0` = XIP apagado; bit 31 = 1 (`≥ 0x80000000`) = parte ocupada (busy); positivo con bit 31 = 0 = XIP encendido y libre. En FULL `icfg` es el paquete de diagnóstico (`fm1_dbg_pack`), no `SFC_CON` |
| `pc` (`reti`), `rets`, `usp`, `psr` | bloque RAM, en PART y FULL | `f[16]`, `f[25]`, `f[22]`, `f[20]`. En el caso v3.6.17: `pc = 0x02871310`, `rets = 0x0201407A` |
| `etm[0]` | PART con `STKT`: `*(usp)` si `usp` está en la pila de usuario | no es dirección de código |
| `uptime_ms`, `early`, `stage`, `page`, `gx`, `stk_used` | solo FULL | en PART son de la corrida anterior |

Direcciones crudas: si un valor tiene el bit 23 puesto (`0x00800000`, `CR_PC_FLAG`) y al quitarlo cae en la
ventana XIP (`0x02000000..0x020FFFFF`), la dirección normalizada es `valor & ~0x00800000`
(`cr_pc_norm()`); `0x02871310` → `0x02071310`. No normalizar `icfg` ni `nested`.

`nested` además lleva: bit 0 `0x01` = anidado (`2ND`), bit 2 `0x04` `USP_SUP`, bit 3 `0x08` `USP`, bit 4 `0x10`
`INFLASH` (XIP apagado en una llamada a flash), bit 5 `0x20` `IROFF` (interrupciones enmascaradas), bit 6 `0x40`
`STALL`.

### 4.2 Anclas de v3.6.19 (ELF `felucca.elf` del artefacto de `14626f48`, SHA-256 `0e10d325…806e`)

| Símbolo | Dirección | Tamaño / ventana |
|---|---|---|
| `graph_slicer` | `0x02071290` | 0x412 → `[0x02071290, 0x020716A2)` |
| `fm1_alnk0_irq` (ISR de audio) | `0x02014068` | 0x226 → `[0x02014068, 0x0201428E)` |
| `fm1_ticks` (hoja llamada por la ISR) | `0x02001b76` | 0xa |
| `isr_alnk0` / `_ecode` / `_etext` | `0x020733c6` / `0x020733d8` / `0x0208d4f4` | ventana XIP de guarda `[0x02000120, 0x0208d4f4)` |
| `fm1_fault_c` / `fm1_fault_tail` | `0x01c754f2` / `0x02001b80` | 0x126 / 0x184 |
| `fm1_c1_main` | `0x01c76304` | 0xac |
| `_rt_start`=`_rf_start` / `_rf_end` / `_hot_end` | `0x01c75470` / `0x01c75644` / `0x01c763b0` | ventana RAM de guarda `[0x01c75470, 0x01c763af]` |
| `_ustack_lo` / `_ustack_top` / `_sstack_top` | `0x01c76900` / `0x01c7a000` / `0x01c7bf80` | pila de usuario / pila de supervisor (ISR) |

Los offsets de v3.6.17 **no se trasladan**: el código cambió y `graph_slicer` pasó de `0x020711e8` a `0x02071290`
(+0xA8). Para nombrar una dirección, siempre contra este ELF (o su `.dis`).

### 4.3 Decisión H1 frente a H2 con un **PART con `STKT`** (el caso que se busca)

| | **H1** — la excepción llegó dentro de la ISR de audio | **H2** — la excepción llegó en la tarea |
|---|---|---|
| Qué dice | el núcleo estaba en `fm1_alnk0_irq` o en `fm1_ticks` cuando se rechazó la búsqueda; `reti` (`pc`) aún valía el retorno de la IRQ (la tarea en `graph_slicer+…`) | el núcleo estaba en la tarea (en v3.6.17: `graph_slicer+0x128`), y `rets = 0x0201407A` quedó de la ISR que devolvió a la tarea |
| **INISR** | `1` | `0` |
| **RE / RX** (normalizados) | al menos uno en `fm1_alnk0_irq` `[0x02014068, 0x0201428E)` o igual a `fm1_ticks` `0x02001b76` (dirección de ISR) | en código de tarea: dentro de `graph_slicer` `[0x02071290, 0x020716A2)` o cerca de él según el `pc`; el otro puede ser `0x020140xx` solo si es una dirección de retorno legítima de la tarea, no una dirección de la ISR |
| **PC / RETS** | `pc` normalizado puede caer en la tarea (`graph_slicer+…`); `rets` en la ISR (`0x020140xx`, p. ej. el `call` de `fm1_ticks`) | `pc` normalizado en la tarea (en v3.6.19, dentro de `graph_slicer` si el fallo es el mismo); `rets` en la ISR (`0x020140xx`) |

Reglas de lectura:

1. **Primero**: `nested & 0x02`. Si está, es FULL → ir a §4.4. Si no está, exigir `etm[3] == STKT`; sin centinela
   el registro no decide nada (PART viejo o partido).
2. **INISR y RE/RX tienen que coincidir**. INISR = 1 con RE/RX en dirección de ISR → **H1**. INISR = 0 con RE/RX
   en dirección de tarea (p. ej. dentro de `graph_slicer`), **con la unidad confirmada en v3.6.19** (0x15) → **H2**.
   Con INISR = 0 y sin esa confirmación, el registro puede ser un PART de v3.6.17/18 con `usp` en la pila de
   usuario (`STKT` presente, `etm`/`icfg` de la corrida anterior): no se lee como H2.
3. **Si no coinciden**, es una tercera lectura, no H1 ni H2: INISR = 1 con RE/RX fuera de la ISR; INISR = 0 con
   RE/RX en la ISR; INISR = 0 con RE/RX en una zona que no es `graph_slicer` ni la tarea del caso. Se reporta así
   y no se fuerza la hipótesis.
4. **SF no decide H1/H2**: en las dos hipótesis el tail pudo saltarse por `SFC_CON` ocupado. SF dice **por qué** la
   captura es PART: bit 31 = 1 → `SFC_CON` estaba ocupado a la entrada (si el tail igual no corrió, o la espera
   acotada venció o se volvió a ocupar); SF = 0 → XIP apagado (y entonces `nested & 0x10` debería estar); SF > 0
   con bit 31 = 0 y sin FULL → contradicción con la corrección de Fase 2: anotarlo como hallazgo.
5. **Si el registro es un cuelgue** (`vec = 0xFFFFFFFF`), no es este caso: no hay marco de excepción ni RE/RX.

### 4.4 Si el próximo registro es **FULL**

El tail corrió: `etm[0..3]` son la traza/barrido de pila (no RE/RX), `icfg` es el paquete de diagnóstico, y
`early`, `stage`, `page`, `gx`, `stk_used`, `uptime_ms` son de este incidente. La decisión usa solo:

- **INISR** (se conserva): `1` → excepción en ISR; `0` → en tarea.
- `pc` (normalizado) y `rets` contra las anclas de §4.2, y los `etm` que sean direcciones de código
  (`[0x02000120, _ecode)` pares) contra las mismas anclas.

FULL con INISR = 1 y `pc`/traza en la ISR → **H1**. FULL con INISR = 0 y `pc`/traza en `graph_slicer` (o en la
tarea) → **H2**. Cualquier otra combinación deja H1/H2 **abierto**: ese registro no guarda RE/RX.

### 4.5 Qué cierra cada resultado (criterios de Fase 3)

| Resultado en la unidad | Lectura |
|---|---|
| Próximo fallo con **FULL** donde antes daba PART con `SFC_CON` ocupado | la tolerancia de busy de Fase 2 (D1) quedó confirmada en la unidad [físico] |
| Próximo fallo **PART con `STKT`** y SF con bit 31 = 1 | el tail se saltó igual: la espera acotada venció o se re-ocupó; el registro sigue siendo utilizable para H1/H2 |
| Próximo fallo PART sin `STKT` | build anterior o registro partido: no sirve; verificar versión instalada |
| PART con `STKT`: INISR = 1 y RE/RX en ISR (o FULL equivalente de §4.4) | **H1** confirmada en la unidad [físico] |
| PART con `STKT`: INISR = 0 y RE/RX en tarea/`graph_slicer` (o FULL equivalente) | **H2** confirmada en la unidad [físico] |
| INISR y RE/RX no coinciden | tercera lectura: se documenta, H1/H2 sigue abierto |
| Ningún incidente en la ventana de observación | sin datos para H1/H2; se reporta el tiempo y las condiciones, no se inventa conclusión |

La causa raíz no queda demostrada hasta que exista un registro con INISR + RE/RX (o la lectura FULL de §4.4) que
caiga en una de las dos filas. Sin eso, el candidato está publicado y verificado como paquete, pero la validación
física está **[NO MEDIDA]**.

## 5. Estado de esta fase

- Documento y protocolo: este archivo. Sin cambios de firmware, tests ni versión (solo documentación).
- No se instaló, no se flasheó, no se borró nada en la unidad del propietario.
- Pendiente del propietario: §2 y §3; y de CI: el fallo del workflow `release` atestiguado (§1.4).
