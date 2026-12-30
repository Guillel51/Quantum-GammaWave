# FASE 1/3 P0 — Reconstrucción forense de `CPU EXCEPTION v3.6.17` (PC OUT OF RANGE)

Fecha: 2026-12-30. Firmware de la unidad en la foto: **v3.6.17**. Árbol: `main` en `0bd7fa8e` (v3.6.18).
Clases de evidencia usadas: `[SRC v3.6.17]` (código del tag), `[ELF v3.6.17]` (artefacto de CI `ac791n-c5312882…`,
run 52602937379), `[HOST]` (test ejecutado en este equipo). **No hubo unidad FM-1 conectada**: nada de este documento
afirma comportamiento observado en hardware hoy; lo que hay de la unidad es la captura de las dos pantallas.
No se modificó firmware, no se tocó el boot, no se flasheó.

Artefactos (con hashes): `artifacts/forensics/v3.6.17/` (ver §14).

---

## 1. Identidad exacta del build

| pieza | valor | comprobación |
|---|---|---|
| tag | `v3.6.17` → commit `2c10bfb74a86ade5d3b0bdcff6e50fb0e4bf179b` (release de CI) | `git rev-list -n1 v3.6.17` |
| fuentes del firmware | `c531288292fa7cd7bdcf2a6dbd17f33436aee76f` | mensaje del commit de release / `manifest.json` |
| artefacto | `ac791n-c5312882…` id 18180420954, run `52602937379` (`target build`, success) | descargado a `/c/tmp/f12/e/` |
| `felucca.elf` | 679 928 B, SHA-256 `0a8bca3e5ca8fa80544953b6ce0b361432e5117948e1c4a542fc2dea4024fe11` | `sha256sum`; copia en el artefacto |
| `felucca.bin` | 581 168 B, `ae12bc1d76da47a58bece57cfaee11fae155ab1ab8e5b6eb208690bd66ebbc10` | `manifest.json` |
| `felucca.fwsc` | 610 572 B, `fb448061ac016eca573f263d1e0f00a0ffe2e114a5ade1fe744d81df792786bd` | release v3.6.17 |
| `felucca.map` | 205 463 B, `36839c52def218f9f46a6cafdb23e8bbeb670fc816ba8c7770e75aec89448309` | copia en el artefacto |
| `felucca.dis` | desensamblado del ELF (9 067 985 B) | fuente de `disasm_*.txt` (extractos) |

No hace falta reconstruir nada: el ELF es el del tag. Todas las direcciones de este documento están resueltas contra
ese ELF. `git diff v3.6.17^{commit} HEAD -- firmware/hal/fm1_irq.h fm1_guard.h fm1_isr.S fm1_vec.S fm1_flash.h
firmware/src/audio.c ui_graph.c crash_info.h main.c ui_dxb_crash.c` está **vacío**: el código de captura, página,
ISR de audio, driver de flash y `graph_slicer` de v3.6.17 es el de `main`; solo cambiaron `project.c` y la versión.

---

## 2. Evidencia física original

- `transcript_raw.txt`: las dos pantallas **tal cual** fueron entregadas (sin corregir OCR/transcripción).
- **No hay fotografías adjuntas en este chat**: no existe imagen que archivar; la evidencia archivada es la
  transcripción literal. Hay que pedir/archivar la foto original si se quiere revisar la transcripción.
- `transcript_normalized.txt`: la misma captura contra el contrato de la página (`crash_page` / `crash_page2`), con
  cada diferencia explicada. Resumen de diferencias:

| crudo | contrato de la página | porque |
|---|---|---|
| `CORE 0 PAGE ?` | `CORE 0 ?   PAGE ?` | es una fila: `CORE <core> <stage>` + `  PAGE <n>`; el stage guardado no es un código conocido → `?` |
| `SP 01C799DC` | `SP 01C799DC MASCARA` | el arranque hace `nested |= cr_marks`; el handler deja `fm1_irq_depth=255` → `/IRQ` se pinta como `MASCARA` al final de la fila SP. La transcripción no trae la palabra: la foto debe confirmarla |
| `ID 21F53F5F POWER-ON` | igual, sin `/XIP` | `fm1_cr_marks & INFLASH == 0` al arrancar → el incidente **no** fue dentro de una ventana de flash |
| `TR 5354AB54` | centinela `0x53544B54` | el centinela del bloque RAM es `0x53544B54`; `0x5354AB54 − 0x53544B54 = 0x6000` → diferencia de transcripción (4→A). El crudo se conserva |
| `PV -1281943912 C5131BBC` | `PV <fm1_cr_prev[0] decimal con signo> <fm1_cr_prev[1] hex>` | `-1281943912` = `0xB3971698` (3 013 023 384 sin signo); no es dirección |
| `PC 02071310 XIP*` | crudo `0x02871310`, normalizado `0x02071310` | `XIP*` = `cr_pc_flagged()`: el crudo lleva `CR_PC_FLAG` (`0x00800000`) |

---

## 3. El contrato de la captura en v3.6.17 (quién escribe cada palabra)

`fm1_fault_c` (RAM, `.ram_text.fault`, 0x01c754f2) se llama desde el stub `fm1_fatal_common` (`fm1_vec.S`) con el
marco `f[0..25]`: r0..r15, `f[16]=reti`, `f[17]=rete`, `f[18]=retx`, `f[19]=rets(stub+6)`, `f[20]=psr`, `f[21]=icfg`,
`f[22]=usp`, `f[23]=ssp`, `f[24]=sp`, `f[25]=rets interrumpido`.

**Bloque RAM (antes de la primera llamada; sin XIP; es lo único fiable en una captura PART):**

1. `nested = fm1_cr_marks & ~FM1_CR_FULL` — **antes del magic**. Es la familia del fallo: `0x10 /XIP` (lo pone
   `fl_enter` justo al poner `SFC_CON = 0`), `0x20 /IRQ` (lo pone el wrapper de flash con `irq_save`), `0x08 USP`,
   `0x04 USP_SUP`, `0x01 NESTED` (luego en el tail).
2. `core = cnum & 1` (una instrucción, sin llamada).
3. `magic`, `count = anterior+1`, `vec` (`f[19]==stub+6 ? 1 : 0x7F`), `pc = f[16]`, `rets = f[25]`,
   `emu = FM1_EMU_MSG`, `dbg = FM1_DBG_MSG`.
4. `sp = f[24]` (base del marco del handler), `usp = f[22]` (pila del código interrumpido), `psr = f[20]`.
5. Si `usp ∈ [0x01C76900, 0x01C7A000−4]`: `etm[0] = *(uint32_t *)usp` y **`etm[3] = 0x53544B54` ("STKT")**.
6. `reset = fm1_boot.p3_rst`.
7. `if ((int32_t)FM1_SFC_CON_R > 0) fm1_fault_tail(f);` y si no (o al volver), pide reset del núcleo
   (`*(0x10000) |= 1<<4`) y `for(;;)`.

**Tail (XIP, `fm1_fault_tail` 0x02001b80), en este orden:** `icfg = fm1_dbg_pack()` (→ `in_audio` se lee **aquí**),
`uptime_ms = TIMER4/24000`, `etm[0..3] = FM1_ETM_PC(i)` (sustituye el centinela y la palabra de pila), escaneo de
pila si `etm[0]` no es XIP, `early`, `core = cnum`, `stage`, `page`, `gx`, `stk_used = fm1_top_stack_used()`,
`nested = fm1_cr_marks` + `USP`/`USP_SUP` según `usp`, **`nested |= FM1_CR_FULL` (último store antes de usar el
registro)**, `fm1_crash_log_add`, `fm1_fault` (pantalla + reset).

**Qué significa PART aquí:** el registro salió del bloque RAM y el tail **no llegó a escribir** (`etm[3]` sigue siendo
el centinela y `FULL` no está). No es un fallo del manejador antes del registro: el bloque RAM no hace ninguna
llamada y llegó al final (hay `etm[0]`, centinela, `reset`, `core`). Lo que no corrió es el paso 7: en el instante
del fallo `(int32_t)SFC_CON <= 0`, es decir **`SFC_CON == 0` (XIP apagado) o bit 31 = 1 (SFC ocupado)**.
Como el registro no lleva `/XIP` (y el arranque tampoco lo añadió: no hay `/XIP` en la fila ID), **no había
ventana de flash**: `fl_enter` no estaba activo. Luego la única rama compatible es **SFC ocupado (bit 31)** en el
instante de leer `SFC_CON` — el caso normal de una lectura de flash en curso por un fallo de caché (línea que se
recarga) — o un `SFC_CON` que el propio fallo dejó con el bit de busy. El firmware no guarda ese valor: es dato
perdido.
Consecuencia: **`icfg` (C1 09 PK 62 ISR, ENG 11 AUD 79), `stk_used` (STK 1008568733), `gx` (GR 22 H 51 L 2),
`stage` (→ `?`), `page` (→ `?`), `etm[1]`, `etm[2]`, `early`, `uptime` y `FULL` NO son de este incidente.**
`fm1_crash_in_fault`/captura anidada no aplica: un segundo fallo dentro del handler daría `nested |= NESTED` y la
página diría `2ND`, y dice `PART`. El handler no puede dejar "PART" por otra vía que no sea no llamar al tail
(o morir antes de FULL, que exigiría un segundo fallo → `2ND`). No se ha marcado nada como FULL para taparlo.

---

## 4. PC y RETS resueltos contra el ELF exacto

### 4.1 PC

| paso | valor |
|---|---|
| crudo (pantalla `XIP*`, `cr_pc_flagged`) | `0x02871310` = `0x02071310 \| 0x00800000` |
| normalizado (`cr_pc_norm`, quita `CR_PC_FLAG`) | **`0x02071310`** |
| símbolo (`llvm-nm -S`) | `graph_slicer` en `0x020711e8`, tamaño `0x412` → **`graph_slicer + 0x128`** |
| instrucción | `2071310: 04 8a   goto 20 <graph_slicer+0x13E : 2071326>` |
| región | `.text` `[0x02000120, 0x0208d438]` (`_etext`); `_ecode` = `0x02073330`; PC < `_ecode` → **código**, no datos/padding |
| ventana de guard (`fm1_guard_enable(FM1_GUARD_PC)`, `fm1_guard.h`) | `PC_LIMIT0 = [0x02000120, _etext]`, `PC_LIMIT1 = [_rt_start 0x01c75470, _hot_end−1 0x01c76377]` → `0x02071310` **está dentro** de la ventana 0 |
| alineación | 2-byte, frontera de instrucción válida |

Camino en `graph_slicer` (`ui_graph.c:1938`; invocada **indirectamente** desde `draw_graph` por `GR_TAB[k].fn(t,c)`,
`ui_graph.c:6854`, entrada `{GR_SLCR, 1, graph_slicer}`):

```asm
graph_slicer:
 20711e8: 7f 04        [--sp] = {rets, r15-r4}
 20711ea: e2 92        sp += -56
 20711ee: bd ea 0a 09  call -388588 <sl_pattern : 2012406 >   ; último call antes del bucle de abajo
 ...
 207128c: bd ea 31 23  call -375198 <bg_col : 20158f2 >
 ...
 207129e: bd ea 6c 1a  call -379688 <cv_rect : 201477a >
 20712a2: c4 21        r4 += 1
 20712a4: 84 f8 f1 05  if (r4 != 2) goto -30 <graph_slicer+0xA2 : 207128a >
 ...
 20712e0: d8 ed 08 e4  r14 = h[r0+r4<<1] (u)
 20712ec: 0e f8 05 00  if (r14 == 0) goto 10 <graph_slicer+0x112 : 20712fa >
 20712f0: 04 f8 09 02  if (r4 == 1) goto 18 <graph_slicer+0x11E : 2071306 >
 20712f4: 84 4e        if (r4 != 0) goto 28 <graph_slicer+0x12A : 2071312 >
 20712f6: 68 30        r0 = 176
 20712f8: 04 90        goto 32 <graph_slicer+0x132 : 207131a >
 20712fa: c5 ff 40 92 c0 01  r5 = 29397568 <graph_pname : 1c09240 >
 2071300: 50 ed 50 6b  r6 = h[r5+176] (u)
 2071304: 04 90        goto 32 <graph_slicer+0x13E : 2071326 >
 2071306: c5 ff 40 92 c0 01  r5 = 29397568 <graph_pname : 1c09240 >
 207130c: 50 ed 5c 6a  r6 = h[r5+172] (u)
 2071310: 04 8a        goto 20 <graph_slicer+0x13E : 2071326 >      <-- PC
 2071312: 78 20        r0 = 224
 2071314: b4 e8 02 00  if (r4 != 2) { r0 = 112 }
 207131a: bd ea ea 22  call -375340 <bg_col : 20158f2 >
 207131e: 06 16        r6 = r0
 2071320: c5 ff 40 92 c0 01  r5 = 29397568 <graph_pname : 1c09240 >
 2071326: 50 ed 52 1c  r1 = h[r5+194] (u)
```

(≥ 32 instrucciones antes y después en `disasm_pc_02071310.txt`: `graph_slicer` entera desde su inicio hasta
`0x020713c0`.) La instrucción del PC es un **salto incondicional dentro de la función**; las dos instrucciones
anteriores cargan `r5 = graph_pname` y `r6 = h[r5+172]`; la de RETS es la primera de una cadena que continúa en
`0x02071326`. Ninguna de ellas escribe memoria ni salta fuera de la ventana.

### 4.2 RETS

| paso | valor |
|---|---|
| valor | **`0x0201407A`** = `fm1_alnk0_irq` (`0x02014062`, tamaño `0x226`) **+ `0x18`** |
| por qué ese offset | es el retorno de `call fm1_ticks` en `fm1_alnk0_irq+0x14`: `0x02014076 + 4 = 0x0201407A` |
| instrucción en RETS | `201407a: 07 16   r7 = r0` (recibe el `t0` de `fm1_ticks`) |
| alineación | 2-byte, dentro de `.text`, es código |

Convención de `rets` en pi32v2 observada en este ELF (y ya usada en el informe de v3.6.0): `call` escribe `rets` sin
empujarlo; el callee guarda `rets` en su marco y vuelve con `{pc, …} = [sp++]` **sin restaurar el registro `rets`**.
Por eso, tras volver una llamada, `rets` sigue valiendo la dirección de retorno de la **última** llamada que ejecutó
el camino más profundo, y dentro de una función vale la de su último `call`.

`fm1_alnk0_irq` (`audio.c`) es el cuerpo C de la ISR de audio:

```asm
fm1_alnk0_irq:                              ; 0x02014062
 2014062: 7f 04        [--sp] = {rets, r15-r4}
 2014064: e2 9e        sp += -8
 2014066: c4 ff 68 c0 c7 01  r4 = 29868136 <felucca_dbg : 1c7c068 >
 201406c: 44 ea 01 40  [r4+16] = 0x1        ; felucca_dbg.in_audio = 1
 2014070: 60 e0 97 2b  r2 = 0x12E00
 2014074: 29 48        r1 = b[r2+8] (u)     ; p = fm1_audio_pending()
 2014076: bf ea 7e 6d  call -75012 <fm1_ticks : 2001b76 >
 201407a: 07 16        r7 = r0              ; <-- RETS (t0 = fm1_ticks())
 201407c: cf ff 80 84 c0 01  r15 = 29394048 <cv_fl_n : 1c08480 >
 2014082: 40 20        r0 = 0
 2014084: d1 ec fd 03  [r15+316] = r0       ; t5_nested_ticks = 0
 2014088..20140a6      INLINE de fm1_audio_ack_aux(p): b[0x12E08] |= 1/2/4 según bits 0x10/0x20/0x40 de p
 20140a8: 70 fe ea fe  ifs (r0 > -1) goto 468 <fm1_alnk0_irq+0x21E : 2014280 >   ; p<0: sin mitad, sale por el epílogo
 20140ac: 28 60        r0 = h[r2+0] (u)     ; (camino p>=0: mitad de audio)
 ...
 20140ea: bf ea f9 7e  call -66062 <shed_voice : 2003ee0 >    ; <-- primer call DESPUÉS de RETS
```

`fm1_ticks` es **hoja** (`0x02001b76: r0 = 0x10804; r0 = [r0]; rts`), no toca `rets`.
Primer `call` posterior a `0x0201407A`: `0x020140EA` (`shed_voice`), y solo en la rama `shed_req`. La rama `p<0`
no llama: pasa por `0x02014280..0x02014286` (epílogo) y vuelve.

**Clave:** `rets = 0x0201407A` solo está vivo en el registro mientras el núcleo ejecuta `fm1_alnk0_irq` en la
ventana `[0x0201407A, 0x020140EA)` (o en `fm1_ticks`, 0x02001b76..0x02001b80) — o en la cola `0x02014280..0x02014286`
si `p<0`. Ningún otro camino del árbol puede dejar ese valor en `rets`: la dirección de retorno `0x0201407A` solo
existe en el `call` de `0x02014076`.

La ISR de audio completa está en `disasm_rets_0201407a.txt`; el wrapper en `disasm_isr_alnk0_wrapper.txt`:

```asm
isr_alnk0:                                  ; 0x0207331e (vector 11, fm1_isr.S)
 207331e: e9 04        [--sp] = {psr, rets, reti}   ; guarda el rets de la tarea, el reti y psr en la pila de supervisor
 2073320: 60 04        [--sp] = {r3-r0}
 2073322: bd ea 9e 06  call -389828 <fm1_alnk0_irq : 2014062 >
 2073326: 40 04        {r3-r0} = [sp++]
 2073328: a9 04        {psr, rets, reti} = [sp++]   ; restaura los tres
 207332a: 20 00        csync
 207332c: 81 00        rti
```

El wrapper es correcto (orden de push/pop coincidente con el del stub de excepción, que usa el mismo par
`[--sp] = {psr, rets, reti}` / `{psr, rets, reti} = [sp++]`): **la ISR devuelve el `rets` de la tarea**.

---

## 5. La ISR de audio: camino completo y qué dice de este registro

1. **Entrada**: vector 11 (`ALNK0`) → `FM1_VEC[11] = isr_alnk0` (RAM `0x01C7FE00+44`). La ISR corre en la **pila
   de supervisor** (`ssp`); la pila de usuario de la tarea queda intacta (aquí `usp = 0x01C799DC`,
   dentro de `[0x01C76900, 0x01C7A000]` — por eso el bloque RAM pudo leer `etm[0] = *(usp) = 0`).
2. **Guardado**: `isr_alnk0` empuja `{psr, rets, reti}` y `{r3-r0}`; `fm1_alnk0_irq` empuja `{rets, r15-r4}` y 8 B.
3. **Trabajo**: `in_audio=1`, `p = fm1_audio_pending()` (`b[0x12E00+8]`), `t0 = fm1_ticks()` (TIMER4), `t5_nested_ticks=0`,
   `fm1_audio_ack_aux(p)` en línea; si hay mitad: `fm1_audio_free_half`, `ack_half`, `shed_voice` (si `shed_req`),
   bucle `audio_block`/`mix_block` (llamadas XIP), `shed_check`, `audio_diag`, y `in_audio=0`.
4. **Estado compartido**: `felucca_dbg`, `load_diag`, `shed_req`, `song.cpu_q8`, `abuf` (DMA buffer).
5. **Llamadas XIP desde la ISR**: `fm1_ticks`, `shed_voice`, `mix_block`, `shed_check`, `audio_diag` — todas en `.text`;
   la ISR exige XIP encendido. `irq_priority_test.py` y `xip_off_test.py` `[HOST]` sostienen el contrato: las ventanas
   del SFC se abren con `irq_save` y TIMER5 (prio 4) anida en ALNK0 (prio 3) pero ALNK0 no anida en sí misma.
6. **Core 1**: no interviene en esta ruta (el render de pistas 4-5 se pide en `mix_block` por mailbox; en este
   registro `dbg` = `0x1000` no tiene ningún bit de core 1 — los bits C1 de `DBG_MSG` son 6, 8, 10, 11, 16..18 — y
   `C1 09` de la pantalla es `icfg` del registro anterior).
7. **Salida**: epílogo de `fm1_alnk0_irq` (`{pc, r15-r4} = [sp++]`), wrapper restaura `{psr, rets, reti}`, `rti`.
8. **Retornos**: la ISR no hace saltos indirectos; `fm1_ticks` vuelve con `rts` a `rets`; el wrapper con `rti` a `reti`.

### 5.1 Lo que el par (PC, RETS) dice — y lo que no dice

- En contexto de **tarea** dentro de `graph_slicer`, el último `call` ejecutado antes de `0x02071310` es
  `call cv_rect` (`0x0207129e`) o `call bg_col` (`0x0207128c`), y `rets` valdría el retorno del último `call` del
  camino más profundo de esas funciones — **nunca `0x0201407A`**, que solo lo produce el `call` de
  `fm1_alnk0_irq+0x14`.
- En contexto de la **ISR** en `[0x0201407A, 0x020140EA)`, `rets` es exactamente `0x0201407A`.
- `reti` (el campo que la página llama PC y que el registro guarda como `f[16]`) es, en el precedente v3.5.5
  (caso B, `isr_timer5+2`), la dirección de la búsqueda rechazada, y `rets` (allí `cv_blit+0xEC`) era el resto del
  **codigo interrumpido**, la tarea. En **esta** captura el reparto es el otro: lo que está vivo es `rets` de la ISR, y
  `reti` es `0x02871310 = graph_slicer+0x128 | XIP` — precisamente la dirección donde la IRQ de ALNK0 interrumpió a la
  tarea si el núcleo marca el `reti` de la IRQ con el bit de XIP.

**Lecturas posibles, ordenadas por evidencia:**

| # | lectura | a favor | en contra | qué la decide |
|---|---|---|---|---|
| **H1** | La excepción llegó con el núcleo dentro de `fm1_alnk0_irq` (ventana `[0x0201407A, 0x020140EA)` o en `fm1_ticks`). `rets` es el testigo; `reti` todavía valía el retorno de la IRQ (tarea en `graph_slicer+0x128`) y **no** la dirección de la búsqueda rechazada. El PC del fallo está en `f[17]/f[18]` (`rete`/`retx`), que el registro no guarda. | `rets` solo puede valer `0x0201407A` dentro de la ISR; `usp` en la pila de usuario (la tarea); `in_audio` de la ISR encaja con que la página del registro anterior dijera `ISR` (débil: es stale); `DBG bit 12` en un fetch de la ISR encaja con una búsqueda con el PC marcado (`0x028140xx` fuera de `[0x02000120,_etext]`) o con el flash ocupado | exigiría que el marco de excepción no sobreescriba `reti` cuando la excepción cae dentro de una ISR, cosa que el caso B (v3.5.5) no muestra (allí `reti` = dirección rechazada) | `f[17]`/`f[18]` (ya en el marco, descartados por `fm1_fault_c`) y el registro de PC de error del debug unit |
| **H2** | La excepción llegó en la **tarea** en `graph_slicer+0x128` (búsqueda rechazada = `0x02871310`, bit 23 = marca del marco); `rets = 0x0201407A` se quedó porque la ISR devolvió la tarea con el `rets` de la ISR | es la lectura estándar del proyecto (caso A, v3.6.0): `reti` = dirección de la búsqueda, `rets` = resto del último `call` del código interrumpido | `rets` entonces tendría que ser el del camino de dibujo (`cv_rect`/`bg_col`/…), no `0x0201407A`; para que lo sea la ISR tendría que haber vuelto sin restaurar `rets` o con el marco de supervisor corrupto: el wrapper del ELF es correcto y el registro no marca `USP`/`USP_SUP` (aunque esos flags son del tail, que no corrió) | lo mismo: `f[17]`/`f[18]` + PC de error del debug unit; y el valor de `SFC_CON` en el fallo |

Lo que **sí** queda demostrado en las dos lecturas: la búsqueda rechazada (bit 12) fue una **búsqueda de instrucción**
(no write: bit 13 ausente; no bus: 19..21 ausentes; no MMU: 7 ausente; no pila: `emu=0`), en la ruta de dibujo de la
página SLICER (`GR 22`/`graph_slicer` sería el testigo si H2; en H1 la tarea estaba en `graph_slicer+0x128` al entrar
la IRQ), con **XIP encendido** (sin `/XIP`) y **sin escritura fuera de límites**.
El patrón "PC válido en ventana + bit 12" ya apareció en v3.6.0 y en los casos A/B; la causa de A fue una lectura de
flash dentro del render (`proj_import`), la de B una ventana XIP sin máscara en TIMER5. Ninguna de las dos existe ya en
v3.6.17 (`render_flash_test.py` y `xip_off_test.py` verdes en la campaña, HOST); esta captura es de otra clase: el
propio registro no guarda la dirección rechazada ni el valor de `SFC_CON`.

---

## 6. Por qué la captura es PART (obligatorio)

- Palabras escritas **antes** de `FULL`: todas las del bloque RAM (§3) y, si el tail corre, `icfg` (con `in_audio`),
  `uptime`, `etm[0..3]`, `early`, `core`, `stage`, `page`, `gx`, `stk_used`, `nested = marks`, `USP`/`USP_SUP`.
- Palabras escritas **después**: ninguna: `FULL` es el último store antes de `log_add` y `fm1_fault`.
- `icfg` se captura en el **tail** (primera línea); `in_audio` en `fm1_dbg_pack()` dentro de `icfg`; la traza
  (`FM1_ETM_PC(0..3)`) inmediatamente después; `stk_used` al final; `core` en el bloque RAM y otra vez en el tail;
  `stage/page/gx` en el tail; `reset` en el bloque RAM.
- El manejador **sí puede** quedarse sin completar: si `(int32_t)SFC_CON <= 0` no llama al tail, pide reset y se queda
  en `for(;;)` con `cli` y `fm1_irq_depth=255`. Aquí pasó (centinela intacto, sin `FULL`, la página se dibujó en el
  arranque siguiente con `cr_boot_show`).
- Estado anterior mezclado: **sí** en `icfg`, `stk_used`, `gx`, `stage`, `page`, `etm[1]`, `etm[2]`, `early`,
  `uptime_ms` (no impreso), `count` no (lo reescribe el bloque RAM).
- `fm1_crash_in_fault` / anidado: no; habría dado `2ND`.
- Dependencia de XIP dentro de una condición que impide XIP: el tail **es** XIP y solo se llama si `SFC_CON > 0`;
  pero el test confunde "XIP encendido" con "SFC no ocupado": con XIP encendido y bit 31 = 1 (línea de caché en
  recarga, o la parte ocupada tras el propio fallo de búsqueda), el tail se salta y la captura queda PART sin `/XIP`.

---

## 7. TR y PV

| fila | valor | escritor | lectura |
|---|---|---|---|
| `TR 00000000` | `etm[0] = 0` | **bloque RAM**: `*(uint32_t *)usp` | la palabra en la cima de la pila de la tarea (`usp = 0x01C799DC`) es 0. No es un retorno a grabar |
| `TR E92B6792` | `etm[1]` | **nadie en este incidente** (bloque RAM no lo toca; tail no corrió) | resto del registro anterior; no es XIP ni RAM → no es código |
| `TR 8118E040` | `etm[2]` | ídem | ídem |
| `TR 5354AB54` | `etm[3]` | **bloque RAM**: centinela `0x53544B54` ("STKT") | prueba de que el tail no escribió la traza; la transcripción difiere en `0x6000` (se conserva cruda) |
| `PV -1281943912 C5131BBC` | `fm1_cr_prev[0]`, `fm1_cr_prev[1]` | `main.c`, bloque de reinicio ambiente/watchdog (antes del `memset`), en un arranque anterior | `-1281943912` es `0xB3971698` impreso en **decimal con signo** (`CR_DEC`): el `count` del registro que un cuelgue pisó. `0xC5131BBC` es el `pc` de ese registro anterior: no cae en XIP (`0x02xxxxxx`) ni en RAM (`0x01Cxxxxx`) → **no es código**. No describe este incidente |

`tools/fm1_tr.py` no aplica a esta captura: su decodificación de traza supone `etm` del tail (o de un cuelgue); aquí
`etm[3]` es el centinela, y la propia herramienta debe rechazar/marcar esa mezcla (`etm[3] == 0x53544B54`). No se
cambió `tools/` en esta fase.

---

## 8. ID (no es una dirección)

`cr_incident(c) = (count << 24) ^ ((pc >> 2) * 2654435761) ^ (uptime_ms & 0xFFFF)`, con el **pc crudo**
(`0x02871310`). `ID 21F53F5F` → `X = ID ^ ((0x02871310 >> 2) * 2654435761 mod 2^32) = 0x020090DB`:

- bits 24..31: **`count` bajo 8 bits = `0x02`** (el anterior era `…01`); el `count` completo no se imprime.
- bits 0..15: **`uptime_ms & 0xFFFF = 0x90DB = 37 083 ms`** (más un múltiplo desconocido de 65 536 ms).
- bits 16..23: `0x00` ✓ (deben ser 0; comprueba que el pc usado fue el crudo y que la fórmula cuadra).
Reproducido en `[HOST]` por `tests/crash_v3617_forensics_test.c`: con `count = 2`, `uptime = 0x90DB` y
`pc = 0x02871310`, `cr_incident()` devuelve `0x21F53F5F`.

---

## 9. Tabla de fiabilidad campo a campo

| campo (pantalla) | valor | escritor | ¿de este incidente? | por qué |
|---|---|---|---|---|
| `VEC` | `0x00000001 CPU EXCEPTION` | RAM (`f[19] == stub+6`) | **sí** | fiable por construcción |
| `CAUSE` | `PC OUT OF RANGE` | derivado de `dbg` | **sí** | `cr_kind` con `dbg=0x1000` |
| `PC` | `0x02871310` → `0x02071310 graph_slicer+0x128` | RAM (`f[16]=reti`) | **sí como palabra del registro**; como *dirección del fallo* depende de H1/H2 (§5.1) | `reti` en contexto de ISR puede ser el retorno de la IRQ |
| `RETS` | `0x0201407A fm1_alnk0_irq+0x18` | RAM (`f[25]`) | **sí** | registro en el instante de la excepción |
| `SP` | `0x01C799DC` (`usp`) | RAM (`f[22]`) | **sí** | dentro de la pila de usuario; coherente con `EMU=0` |
| `ID` | `21F53F5F` | derivado | **sí** | lleva `count` bajo 8 y `uptime` bajo 16 |
| `... POWER-ON` | `reset = 0x01` | RAM (`fm1_boot.p3_rst`) | **sí** | el arranque que falló fue un power-on normal |
| `EMU` | `0x00000000` | RAM (`FM1_EMU_MSG`) | **sí** | bit 3 (pila) en 0 |
| `DBG` | `0x00001000` | RAM (`FM1_DBG_MSG`) | **sí** | solo bit 12 = PC limit core 0 |
| `CORE` | `0` | RAM (`cnum & 1`) | **sí** | una instrucción, sin llamada |
| `C1 09 PK 62 ISR` / `ENG 11 AUD 79` | `icfg = 0xE24F009B` | **tail** (`fm1_dbg_pack`) | **no** | tail no corrió; `in_audio` se lee en el tail |
| `STK 1008568733` | `0x3C1D899D` | **tail** (`fm1_top_stack_used`) | **no** | ídem |
| `GR 22 H 51 L 2` | `gx = 0x00043322` → id 34, H 51, L 2 | **tail** (`fm1_dbg_gx`) | **no** | ídem |
| `PAGE ?` | fuera de tabla | **tail** | **no** | ídem; no se inventa página |
| `... ?` (stage) | no es 1,2,3,4,5,9,10 | **tail** | **no** | ídem |
| `TR[0]` | `0` | RAM (`*(usp)`) | **sí como lectura** | palabra en la pila de la tarea, no un retorno |
| `TR[3]` | `5354AB54` (crudo) | RAM (centinela `0x53544B54`) | **testigo** | dice que el tail no escribió la traza |
| `TR[1]`, `TR[2]` | `E92B6792`, `8118E040` | nadie aquí | **no** | restos del registro anterior |
| `PV` | `-1281943912` = `0xB3971698`, `C5131BBC` | `main.c` bloque ambiente | **no** | registro anterior; `C5131BBC` no es código |
| `PART` | `nested & FULL == 0` | RAM + tail | **sí** | el tail no llegó a `FULL` |
| `/XIP` | ausente (fila ID) | RAM (`marks`) + arranque | **sí** | no hubo ventana de flash |
| `/IRQ` (`MASCARA`) | ausente en la transcripción; esperado en la fila SP | arranque (`fm1_irq_depth=255`) | **sí** (del handler) | la foto debe confirmar la palabra final |
| `f[17] rete`, `f[18] retx` | no impresos | — | **perdidos** | el marco los tiene; `fm1_fault_c` no los guarda |

---

## 10. Búsqueda en todo el repositorio

- **Ruta de dibujo**: `graph_slicer` solo se alcanza por la llamada indirecta de `GR_TAB` en `draw_graph`
  (`ui_graph.c:6854`); el resto de `GR_TAB` son funciones del mismo tipo. `render_flash_test.py` (grafo de llamadas
  desde `ui_draw`/`ui_leds`) no encuentra lecturas de flash ni `proj_scratch` en la ruta: `[HOST]` verde en la campaña.
- **Driver de flash**: los cinco puntos del SFC (`fl_jedec_ram`, `fl_status_ram`, `fl_read_ram`, `fl_erase4k_ram`,
  `fl_prog_ram`) y sus wrappers (`st_read`, `st_erase`, `fl_write`, `ota_jedec`, `ota_rawread`) llaman con la máscara
  puesta; la marca `/XIP` la pone `fl_enter` y la quita el llamador. En esta captura no hubo ventana de flash.
- **ISR de audio**: cuerpo revisado entero (§5); sin saltos indirectos ni llamadas a flash; `fm1_ticks` hoja; el
  wrapper del ELF es simétrico. TIMER5 (prio 4) anida en ALNK0 (prio 3) y solo hace scan + contabilidad + supervisor
  de audio (que resetea si el DMA se para); no toca flash.
- **Core 1**: `[HOST]` (`mc_wait_bound_test.py`, `mc_busy_test.py`, `c1_stack_paint_test.py`, `irq_depth_boot_test.py`).
  `DBG_MSG` de este registro no tiene bits de core 1; los fallos de core 1 se atienden sin registro (`fm1_core1_fault_c`).
- **Cambios entre versiones**: `git log v3.6.14..v3.6.17 -- firmware`: fase 5..11 de la campaña — MORPH (revertido),
  reparto `.noinit` de las cuatro imágenes de proyecto (`project.c`), FM6 `fg` por bloque, `fm1_mc_revs`. Ninguno toca
  `ui_graph.c`, `audio.c`, `fm1_irq.h`, `fm1_guard.h`, `fm1_flash.h` ni `main.c`: `git diff v3.6.17^{commit} HEAD`
  de esos archivos está vacío. No hay una regresión de código entre v3.6.14 y v3.6.17 en esta ruta.
- **Antecedentes en la misma función**: el registro anterior del incidente v3.5.95 (`docs/INCIDENTE_V3595_2026-12-27.md`)
  tenía `PV1 = 0x02071308 = graph_slicer+0xF2` (otro registro, `FULL`, clase **STACK LIMIT**, `emu=8`, `sp` por encima
  del tope del supervisor, `pc = 0x5E4` no código). Es un incidente distinto (clase distinta, versión distinta); se
  menciona porque muestra que el camino de dibujo de `graph_slicer` ya había aparecido antes, pero no se mezcla con
  esta captura.

---

## 11. Causas descartadas y método

| descartada | método |
|---|---|
| Pila perdida / desbordada | `emu = 0` (bit 3 de `EMU_MSG` en 0) y `usp = 0x01C799DC` dentro de `[_ustack_lo, _ustack_top]` |
| Escritura fuera de límites (guard de escritura) | `dbg` solo bit 12; el bit 13 (write core 0) está a 0 |
| Acceso inválido de bus / MMU / división | `dbg` bits 19..21 y 7 a 0; `EMU_CON` bit 2 (div0) apagado por `fm1_irq_init` |
| Retorno a dirección fuera de la imagen por corrupción de pila de dibujo | si `rets` es de la tarea, tendría que ser del camino `cv_rect`/`bg_col`; lo medido es `0x0201407A`, que solo produce `fm1_alnk0_irq+0x14` (§4.2/§5.1): no hay retorno del dibujo en el registro |
| ISR de audio reentrante o anidada en sí misma | ALNK0 no puede anidarse (misma prioridad, la ISR no hace `sti`); TIMER5 es la única anidada y no toca flash ni la pila de ALNK0 más allá de lo suyo (`[HOST]` `irq_priority_test.py`) |
| Captura incompleta por segundo fallo en el handler | `nested` sin `NESTED` (la página diría `2ND`) |
| El tail corrió y "se perdió" `FULL` | el centinela `etm[3]` sigue escrito; el tail lo sustituye por `FM1_ETM_PC(3)` antes de `FULL` |
| Incidente dentro de ventana de flash o con IRQ enmascaradas en el fallo | `fm1_cr_marks` sin `/XIP` (y el arranque tampoco lo añade) |
| `PV`, `STK`, `GR`, `C1/PK/ISR` como datos del incidente | son campos del tail o de `fm1_cr_prev`; §7 y §9 |
| Regresión de firmware v3.6.14 → v3.6.17 en la ruta | `git log/diff` sobre `firmware/` (§10) |

---

## 12. Lo que falta para demostrar la causa raíz (dato concreto)

No se cierra con "es la ISR" ni con una lista de sospechosos. **Causa raíz no demostrada.** Lo que falta, exacto:

1. **La dirección de la búsqueda rechazada**: el marco ya la tiene en `f[17]` (`rete`) y `f[18]` (`retx`), y
   `fm1_fault_c` no las guarda; el registro de PC de error del **debug unit** tampoco se lee. Con `f[17]`/`f[18]` se
   decide H1 vs H2 (¿`0x020140xx` = ISR, o `0x02071310` = tarea?).
2. **El valor de `SFC_CON` en el instante del fallo** (no solo `> 0`): dice si el tail se saltó por `XIP off`
   (contradiría la ausencia de `/XIP`) o por `busy` (bit 31, coherente con lo observado).
3. **La foto de la fila `SP`** para confirmar `MASCARA` (la transcripción no lo trae).
4. Un **registro `f[17]/f[18]` + `SFC_CON` guardados en el bloque RAM** y un test HOST que reproduzca el caso
   `XIP on + busy → PART` son la instrumentación natural de la Fase 2 (no se hizo firmware en esta fase, por
   instrucción expresa).

---

## 13. Reproducción HOST y tests de esta fase

- `tests/crash_v3617_forensics_test.c` (nuevo, `[HOST]`): el registro v3.6.17 contra `crash_info.h` — PART, causa,
  PC crudo/normalizado, RETS, `etm[3]` centinela, `icfg`/`gx` decodificados, `ID` → `count` bajo 8 (`0x02`) y
  `uptime` bajo 16 (`0x90DB`), `cr_incident()` reproduce `0x21F53F5F`, `PV` como `0xB3971698`, marcas del arranque.
- `tests/crash_v3617_symbols_test.py` (nuevo, `[HOST]`): PC y RETS contra `artifacts/forensics/v3.6.17/elf_symbols.json`
  y los extractos de desensamblado: `graph_slicer+0x128` con `04 8a goto 0x02071326`, `fm1_alnk0_irq+0x18`,
  `call fm1_ticks` en `+0x14`, `fm1_ticks` hoja con `rts`, `isr_alnk0` simétrico con `rti`, ventana del guard, `usp`
  dentro de `[_ustack_lo, _ustack_top]`, centinela y `PV`.
- `tools/forensics_v3617.py --elf felucca.elf --dis felucca.dis` regenera los cuatro extractos de desensamblado,
  `symbols.txt` y `elf_symbols.json` byte a byte (el script que se usó en la fase vivía en un temporal y se
  incorporó al repositorio).
- Los dos quedan en `tests/run_tests.sh`. Resultado de esta fase: ambos **verdes** en este equipo (`[HOST]`).
  No se corrió la suite completa (no es necesario para este cambio: solo docs/tests/artefactos; no se tocó firmware).

---

## 14. Archivos de esta fase

- `docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md` (este documento).
- `artifacts/forensics/v3.6.17/`: `transcript_raw.txt`, `transcript_normalized.txt`, `decode.txt`, `README.md`,
  `disasm_pc_02071310.txt`, `disasm_rets_0201407a.txt`, `disasm_isr_alnk0_wrapper.txt`, `disasm_fm1_ticks.txt`,
  `symbols.txt`, `elf_symbols.json`, `felucca.elf`, `felucca.map`, `manifest.json`, `SHA256SUMS.txt`.
- `tests/crash_v3617_forensics_test.c`, `tests/crash_v3617_symbols_test.py`, líneas nuevas en `tests/run_tests.sh`.
- `tools/forensics_v3617.py`: extracción reproducible de los artefactos derivados (sin cambios en `firmware/`,
  bootloader ni particiones).
