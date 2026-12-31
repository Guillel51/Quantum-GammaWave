# P0 CRASH ELIMINATION — FASE 1/5 — FORENSE EXACTA DE LA EXCEPCIÓN v3.6.30

Fecha: 2026-12-31. Base: `main` en `e13502f1` (release v3.6.31). La captura es de **v3.6.30**; todas las
direcciones se resolvieron contra el ELF exacto de v3.6.30, no contra v3.6.17, v3.6.31 ni `main`.

Clases de evidencia: **[ELF v3.6.30]** = artefacto CI exacto del commit de fuentes `8a0b4bfb`;
**[SRC v3.6.30]** = fuente del mismo commit (`git show 8a0b4bfb:...`); **[HOST]** = herramienta ejecutada
en este PC; **[NO MEDIDO]** = necesita la unidad FM-1. No se flasheó ni se tocó la unidad.

## 1. Build exacto

| pieza | valor |
|---|---|
| firmware mostrado | `v3.6.30` |
| tag | `v3.6.30` (anotado) → commit de release `db36e4554ff6427d8d35ffab49d5a479b0e9a357` |
| fuentes del firmware | `8a0b4bfb8cb8edc44c7cc521b07410f884f2bbf1` |
| run de CI / artefacto AC791N | run `52987442898`, artefacto `ac791n-8a0b4bfb` (id `18339736977`) |
| ELF | `felucca.elf`, SHA-256 `60efe6bcb930bebb32ba1e64e082c4345772c30bc177c6b777beeb7d2e4012a9` |
| MAP | `felucca.map`, SHA-256 `efa5e9a41cf11002b6facb73cf38772b29e2b00d5d73b74eec428447ff5155f5` |
| desensamblado | `felucca.dis`, SHA-256 `1ac224f61949d8064f5e6cf796b51551ed5d61705d542b140d38f9eb869e9089` |
| `felucca.bin` | 580 072 B, SHA-256 `af51303a665836f76cf7a33c1fc72d2beaf50ef31d6b95c34bbaed05deee541e` |
| `felucca.fwsc` release | 610 572 B, SHA-256 `9e4a060b00696af026ab2ff29b52462a39c389d934b287501c3c76697a49556d` (idéntico al asset publicado) |
| toolchain | `jieli-linux-toolchains-20260730.1`, clang 4.0.1, `clang_sha256 c45189ee...` |
| configuración | los 15 `FELUCCA_*` en `default`; `dirty: []`; manifiesto `qg1-build-1` |
| SDK | `cfg/eq_cfg_hw.bin 41167491...`, `cfg_tool.bin 27657995...`, `uboot.boot 4e3b4c22...` |

El artefacto del workflow se descargó y se comparó con el asset de la release v3.6.30: `.fwsc` y `.bin`
coinciden byte a byte. No se usó `build/measure_b87e` (es v3.6.29). Todo está archivado en
`artifacts/forensics/v3.6.30/` (ELF, MAP, DIS, manifiestos, extractos, símbolos, transcripciones,
`manifest.json`, `SHA256SUMS`).

## 2. Transcripción y contrato de la página

La transcripción literal se conserva sin cambios en `artifacts/forensics/v3.6.30/transcript_raw.txt`:

```
CRASH v3.6.30
CAUSE PC OUT OF RANGE
VEC 00000001 CPU EXCEPTION
CORE 0 PAGE 3
PC 0207330C XIP*
RETS 02000388
SP 01C799F8
ID 43B3B1CF WATCHDOG
STK 1240 ENG 0 AUD 0
GR 2 H 100 L 0
EMU 00000000 DBG 00001000
C1 00 PK 4E

--- SEGUNDA PANTALLA ---
TR 0201450E
TR 0205EF4E
TR 02000736
TR 02000738
```

La lectura contra el contrato de `ui_dxb_crash.c` / `crash_info.h` / `fm1_irq.h` está en
`transcript_normalized.txt` y `decode.txt`. Puntos que no se corrigen en silencio:

- `CORE 0 PAGE 3`: la página dibuja `CORE <core> <stage>  PAGE <n>`; el token de `stage` no está en la
  transcripción. No se asume `DRAW`. `PAGE 3` es el índice 3 de `PAGES[]` = **LFO** (`params.c`).
- `PC 0207330C XIP*`: la página imprime `cr_pc_norm(c->pc)`; `XIP*` prueba que el crudo lleva
  `CR_PC_FLAG = 0x00800000`: crudo = **`0x0287330C`**.
- `ID 43B3B1CF WATCHDOG`: `WATCHDOG` es `cr_reset_name(c->reset)`, con `c->reset = fm1_boot.p3_rst`;
  bit 2 (WDT) puesto. Es el reset que **inició** esta corrida, no la causa de la excepción.
- No hay sufijos `PART`, `2ND`, `SP!`, `SP^`, `/XIP`, `MASCARA` ni `ISR`.
- La fila `SP` muestra `c->usp` (la pila interrumpida), no el `sp` del handler.

## 3. Direcciones simbolizadas (ELF v3.6.30 exacto)

`_text` / `.text`: `0x02000120..0x0208CFB8` (`_ecode = 0x0207332C`, `_etext = 0x0208CFB8`).
Ventana de guardia PC: `PC_LIMIT0 = [0x02000120, _etext)` XIP; `PC_LIMIT1 = [_rt_start 0x01C75490, _hot_end-1]` RAM.
Todas las direcciones siguientes caen en `.text` (< `_ecode`), dentro de `PC_LIMIT0` y fuera de `PC_LIMIT1`.

| campo | valor | símbolo + offset | sección / módulo | instrucción exacta | anterior → siguiente | tipo | clasificación |
|---|---|---|---|---|---|---|---|
| PC | `0x0207330C` (crudo `0x0287330C`) | **`isr_timer5+0x2`** (`0x0207330A`, 0x10 B en map) | `.text.isr_timer5`, `hal/fm1_isr.S` (`build/fm1_isr.o`) | `60 04  [--sp] = {r3-r0}` | `e9 04 [--sp] = {psr, rets, reti}` → `call fm1_timer5_irq` | instrucción válida; PC del marco `f[16]=reti` | ISR **TIMER5** (wrapper, vector 63); NO ALNK0 |
| RETS | `0x02000388` | **`lcd_sync+0x16`** (`0x02000372`, 0x28 B) | `.text.lcd_sync`, `src/lcd.c` | `r0 = 327808` (`0x50080`) | `call fm1_lcd_wait` → `[r0+0] |= 0x80` | retorno del `call fm1_lcd_wait` (`0x02000330`) | UI/LCD; llamador `lcd_sync`, llamado `fm1_lcd_wait` |
| TR0 | `0x0201450E` | **`ui_say+0x2C`** (`0x020144E2`, 0x4A B) | `.text.ui_say`, `src/ui.c` | `r0 = 40` | `call str_cpy` → `b[r7+82] = r0` | retorno del `call str_cpy` (`0x020142FA`) | UI, mensaje de la barra superior |
| TR1 | `0x0205EF4E` | **`fm1_main+0x3E1C`** (`0x0205B132`, 0x46DA B) | `.text.fm1_main`, `main.c` con `ui_draw.c` inlined | `r0 = [r6+112]` | `call draw_graph` → `if (r0 == 0) goto ...`; antes `call draw_columns` | retorno del `call draw_graph` (`0x02058FD8`) | UI, ruta de dibujo (`ui_draw`) |
| TR2 | `0x02000736` | **`cv_begin+0x54`** (`0x020006E2`, 0x66 B) | `.text.cv_begin`, `src/gfx.c` | `[r5++=4] = r3` | `goto 4` → `r2 += -1` | dirección de instrucción; destino del `goto -6` | canvas/gfx, bucle de llenado de `cv_buf` |
| TR3 | `0x02000738` | **`cv_begin+0x56`** | `.text.cv_begin`, `src/gfx.c` | `r2 += -1` | `[r5++=4] = r3` → `if (r2 != 0) goto -6` | dirección de instrucción, consecutiva a TR2 | canvas/gfx, mismo bucle |

### 0x0207330C: no es ALNK0

En el ELF exacto de v3.6.30:

```
isr_timer5:                      ; 0x0207330A, 0x10 B  (vector 63, TIMER5)
 207330a:  e9 04   [--sp] = {psr, rets, reti}
 207330c:  60 04   [--sp] = {r3-r0}            <-- PC normalizado
 207330e:  bd ea 54 1a  call -379736 <fm1_timer5_irq : 020167ba>
 ...
 2073318:  81 00   rti

isr_alnk0:                       ; 0x0207331A, 0x10 B  (vector 11, ALNK0)
 207331a:  e9 04   [--sp] = {psr, rets, reti}
 207331c:  60 04   [--sp] = {r3-r0}
 207331e:  bd ea 54 06  call -389976 <fm1_alnk0_irq : 02013fca>
 ...
_ecode = 0x0207332C
```

`isr_alnk0` está 16 B después (`0x0207331A`); `0x0207330C` pertenece a `isr_timer5` y llama a
`fm1_timer5_irq` (`0x020167BA`, 0x804 B), no a `fm1_alnk0_irq` (`0x02013FCA`, 0x226 B). No hay salto
indirecto en el PC; el wrapper es asm fijo de `fm1_isr.S`. Los extractos completos están en
`artifacts/forensics/v3.6.30/disasm_*.txt`.

## 4. DBG, EMU, PC, RETS y la causa

- **`CAUSE PC OUT OF RANGE`** = `cr_kind()` sobre `dbg = 0x00001000`: solo el bit 12 de `FM1_DBG_MSG`
  (`FM1_DBG_C0`, PC limit de core 0). No hay bit 13 (write), 7 (MMU), 19..21 (bus) ni bit 3 de EMU.
  `cr_kind_name(CR_K_PC)` devuelve el texto. Es un **fetch de instrucción rechazado por el límite de PC**
  del debug unit (`fm1_guard.h`: fetch fuera de `[0x02000120, _etext]` / ventana RAM).
- **`PC 0207330C`** (`f[16] = reti`) es una dirección **válida** y alineada, dentro de la ventana
  permitida, en la segunda instrucción del wrapper TIMER5. El bit 12 no puede venir de una escritura:
  la instrucción es un push a pila, no un store que dispare write limit. El registro del debug unit que
  guarda la dirección de fetch rechazada **no lo lee el firmware**, y `f[17]/f[18]` (`rete/retx`) fueron
  guardados por el bloque RAM en `etm[1]/etm[2]` pero el tail FULL los reemplazó por la traza ETM.
  Por tanto: **el PC mostrado es el último PC válido del marco de excepción; la dirección exacta del
  fetch rechazado no está en esta foto.** Que el PC sea `isr_timer5+2` es compatible con una excepción
  en la entrada de TIMER5 (segunda instrucción del wrapper), no una prueba de qué fetch falló.
- **`EMU 00000000`**: `FM1_EMU_MSG` bit 3 = 0, sin violación de la ventana de pilas. `SP` en la página
  es `usp = 0x01C799F8`, dentro de `[_ustack_lo 0x01C76900, _ustack_top 0x01C7A000]` (0x608 B bajo el
  tope): la pila interrumpida estaba en su ventana.
- **`RETS 02000388 = lcd_sync+0x16`** (`f[25]`, `rets` interrumpido que guarda `fm1_fatal_common`): es
  el retorno del `call fm1_lcd_wait` que `lcd_sync` hizo en `0x02000384`. El código interrumpido estaba
  dentro de `fm1_lcd_wait` llamado por `lcd_sync`; `lcd_sync` es el driver LCD, no flash ni audio.
- **`STK 1240`**: `fm1_top_stack_used()` devuelve `s_used` de `fm1_stk_report()`: bytes usados de la
  pila de supervisor `[_sstack_lo 0x01C7A100, _sstack_top 0x01C7BF80]` (7808 B totales), medidos por
  la pintura de patrón y escritos por el tail. No es un puntero; quedan 6568 B libres.
- **`ID 43B3B1CF WATCHDOG`**: no es una dirección. `cr_incident = (count<<24) ^ ((pc>>2)*2654435761)
  ^ (uptime_ms & 0xFFFF)`. `WATCHDOG` es el bit 2 de `c->reset = fm1_boot.p3_rst` (el reset del arranque
  de esta corrida; `cr_reset_name` prioriza WDT). No demuestra que el incidente fuese watchdog: el
  incidente tiene `VEC 1` (CPU EXCEPTION) y `CAUSE PC OUT OF RANGE` derivado de `dbg`. La corrida que
  falló comenzó después de un reset por watchdog; el fallo actual es una excepción distinta.
  Además, el ID **no cierra** con la fórmula usando el PC crudo: con `0x0287330C` el residuo es
  `0x02380C1C`, bits 16..23 = `0x38` (deben ser 0); con el normalizado es `0x48D80C1C`, bits 16..23 =
  `0xD8`. Se conserva la transcripción; los 16 bits bajos dan `uptime & 0xFFFF = 0x0C1C = 3100 ms` en
  ambos casos, y con PC crudo `count & 0xFF = 0x02`. Si el ID real fuese `0x438BB1CF` (trasposición
  `8B↔B3` en la transcripción) la fórmula cerraría con `count&0xFF=2` y `uptime&0xFFFF=3100 ms`; es
  **hipótesis**, no se corrige el texto ni se usa como dato. Falta la lectura cruda por 0x14.

## 5. Traza TR y secuencia

En `FULL`, `fm1_fault_tail()` escribe `etm[0..3] = FM1_ETM_PC(0..3)` (traza de ramas del debug unit) y
solo escanea la pila de usuario si `etm[0]` no cae en XIP. Aquí `etm[0]=0x0201450E` cae en XIP
(`< _ecode`), así que **no hubo escaneo de pila**: las cuatro TR son la traza hardware del tail, no el
centinela `STKT` (reemplazado) ni restos de la corrida anterior. Las cuatro caen en `.text` y dentro de
`PC_LIMIT0`; ninguna es dato ni dirección RAM.

- `TR0 = ui_say+0x2C`: retorno de `call str_cpy` en la segunda copia de `ui_say` (`ui.msg + n`).
- `TR1 = fm1_main+0x3E1C`: retorno de `call draw_graph` (justo después de `call draw_columns`) en la
  ruta de dibujo de `ui_draw` inlined en `fm1_main`.
- `TR2/TR3 = cv_begin+0x54/+0x56`: dos instrucciones consecutivas del bucle de llenado 32-bit de
  `cv_buf` (`0x02000736` es el destino del `goto -6`); **no** son direcciones de retorno.

Lectura de secuencia más probable, sin inventar llamadas: la corrida estaba dibujando (ruta
`cv_begin` → `draw_columns`/`draw_graph` → retorno a `ui_draw`/`fm1_main` → `ui_say`/`str_cpy`), y el
código interrumpido estaba en `lcd_sync` → `fm1_lcd_wait`. La página muestra `PAGE 3` (LFO) y
`GR 2 = GR_LFO`, coherentes con esa ruta; el token de `stage` falta. El firmware no documenta si
`etm[0]` es el más reciente o el más antiguo (solo dice "four PCs back" y la página los imprime en el
orden del registro), así que el orden temporal exacto de TR0..TR3 es hipótesis.

Comparación con v3.6.17: allí el registro era `PART` (sin FULL, con `STKT` y `etm`/`icfg` de la corrida
anterior), `PC` era `graph_slicer+0x128`, `RETS` `fm1_alnk0_irq+0x18` y el tail no pudo correr porque
el SFC estaba ocupado (`XIP on + busy`). Aquí el registro es `FULL`: la espera acotada de v3.6.19+
permitió que el tail corriera; `etm` es la traza real, `icfg` es el empaquetado `fm1_dbg_pack`, y
`STKT` ya no está. Mecanismos nuevos desde v3.6.17 (`INISR`, `rete/retx`, `SFC_CON` crudo, espera
acotada) hicieron que esta captura fuera completa; `INISR` no se imprime en la página y `rete/retx`/
`SFC_CON` crudo se pierden en FULL al ser reemplazados por la traza y el paquete de diagnóstico.

## 6. Integridad de la captura

| campo | escritor | ¿de este incidente? | lectura |
|---|---|---|---|
| `magic`, `count`, `vec`, `pc`, `rets`, `emu`, `dbg`, `sp`, `usp`, `psr`, `core`, `reset` | bloque RAM de `fm1_fault_c` (`.ram_text.fault`) | sí | `magic` válido: `cr_boot_show` exige `FM1_CRASH_MAGIC`; `count` no se imprime |
| `nested` | bloque RAM (marcas + INISR) y tail (marks + FULL/USP) | sí | FULL=1; INFLASH=0 (`/XIP` ausente); NESTED=0; USP/USP_SUP=0; INISR no se imprime |
| `icfg` | tail (`fm1_dbg_pack`), reemplaza al `SFC_CON` crudo en FULL | sí | ENG 0, AUD 0, C1 0, PK 0x4E=78 %, in_audio=0; byte `wdt_con` no impreso |
| `etm[0..3]` | tail (`FM1_ETM_PC(0..3)`) | sí | traza hardware; `etm[0]` XIP ⇒ sin escaneo de pila; no hay STKT |
| `stk_used`, `gx`, `page`, `stage`, `early`, `uptime_ms` | tail | sí | `stk_used=1240`; `gx=GR_LFO/H100/L0`; `page=3` (LFO); `stage` ausente en la transcripción |

Sin `PART`, `2ND`, `SP!` ni `SP^`, el registro está completo (`FULL` es el último store antes de
`log_add`/`fm1_fault`) y no hay campos del tail heredados de la corrida anterior. No hay `/XIP`: el
marcador `FM1_CR_INFLASH` no estaba puesto en el registro; no había una ventana de flash abierta en el
momento del tail. La ausencia de `MASCARA` no prueba por sí sola que las interrupciones no estuvieran
enmascaradas en el instante exacto: `cr_family()` devuelve `CR_FAM_UNKNOWN` para cualquier registro con
vector distinto de `0xFFFFFFFF`.

## 7. Mini mejora diagnóstica (sin tocar la página ni budgets)

La página roja no se amplió ni se tocó: `graph (the pages)` en v3.6.30 usa 119 854 B de 120 064 B
(210 B libres) y el cambio de esta fase no consume firmware. La mejora real está en la herramienta de
PC: `tools/fm1_tr.py --capture <transcript>` lee la transcripción literal y, contra el ELF/MAP/DIS
exactos, muestra por dirección símbolo, offset, instrucción, anterior, siguiente, llamador/llamado,
tipo (retorno/instrucción), ventana de guardia, y decodifica DBG/EMU/GR/PAGE/STK/C1/PK/ID. No depende de
explicaciones manuales y no cambia el comportamiento del equipo.

## 8. Reglas, release y línea 3.7.x

No se cambiaron ventanas de guardia, guards, prioridades, watchdog, PC, RETS, campos del registro,
budgets, audio ni ejecución. No se flasheó la unidad. Esta fase solo agrega evidencia, herramientas de
análisis y tests: **no hay cambio de firmware**, por lo que según la política del repositorio no se sube
`FELUCCA_VERSION` (sigue `v3.6.31`) ni se publica una release 3.7.x. La línea **3.7.x** se mantiene como
la línea pedida por el propietario para la primera release con cambio real, coherencia completa y gates
obligatorios verdes; no se inventa una versión ahora.

## 9. Conclusión separada

### HECHOS

1. La captura es v3.6.30; el ELF/MAP/DIS usados son los del build exacto `8a0b4bfb` (tag `db36e455`),
   y el `.fwsc`/`.bin` coinciden con la release publicada.
2. `CAUSE PC OUT OF RANGE` = `DBG 0x00001000`: solo bit 12 de `FM1_DBG_MSG` (PC limit de core 0).
   `VEC 1` = CPU EXCEPTION. No hay bits de write, bus, MMU ni stack.
3. `PC` crudo `0x0287330C` → normalizado `0x0207330C = isr_timer5+0x2`, wrapper asm TIMER5
   (`fm1_isr.S`), instrucción `[--sp] = {r3-r0}`, dentro de `.text` y de `PC_LIMIT0`. `isr_alnk0`
   es otro wrapper en `0x0207331A`; el PC no es ALNK0/audio.
4. `RETS 0x02000388 = lcd_sync+0x16`, retorno de `call fm1_lcd_wait` en `lcd_sync` (driver LCD).
   `SP 0x01C799F8` (usp) está dentro de la pila de usuario; `EMU 0` no marca fallo de pila.
5. Registro **FULL**: sin `PART/2ND/SP!/SP^`, sin `/XIP`, sin `MASCARA`. `STK 1240`, `ENG 0`, `AUD 0`,
   `GR 2 = GR_LFO H100 L0`, `PAGE 3 = LFO`, `C1 00`, `PK 0x4E = 78 %`, `in_audio=0`; todos escritos por
   el tail y de este incidente.
6. Las TR son traza hardware del tail (no escaneo de pila; `etm[0]` XIP): TR0 `ui_say+0x2C` y TR1
   `fm1_main+0x3E1C` son retornos de `call str_cpy` y `call draw_graph`; TR2/TR3 son dos instrucciones
   consecutivas del bucle de `cv_begin`.
7. `ID ... WATCHDOG`: `reset` con bit WDT puesto = reset que inició la corrida; no es la causa de la
   excepción. El ID no invierte limpio con la fórmula (residuo con bits 16..23 ≠ 0); no se corrige la
   transcripción.
8. La página y los budgets no se tocaron; la mejora diagnóstica está en `tools/fm1_tr.py --capture`.

### HIPÓTESIS

- **H1 (más probable)**: la excepción ocurrió en la entrada de la ISR TIMER5 (`isr_timer5+0x2`, tras
  guardar `{psr, rets, reti}`), con el fetch rechazado por el debug unit; el código interrumpido era la
  tarea de dibujo/LCD (`lcd_sync` → `fm1_lcd_wait`). La forma `isr_timer5+2` coincide con el caso
  histórico B (v3.5.5), pero **no** hay prueba de la misma causa: aquí el registro es FULL, sin `/XIP`,
  y el tail pudo correr; no hay evidencia de una ventana de flash abierta ni de una llamada a flash en
  `lcd_sync`/`fm1_lcd_wait`.
- **H2**: el PC del marco es el último PC válido y el fetch rechazado fue otro destino (salto/retorno
  corrupto); no se puede decidir sin `f[17]/f[18]` (`rete/retx`) ni el registro de PC de error del
  debug unit.
- Secuencia probable de traza: `cv_begin` (llenado) → `draw_graph`/`draw_columns` → retorno a
  `ui_draw`/`fm1_main` → `ui_say`/`str_cpy`, con la tarea interrumpida en `lcd_sync`/`fm1_lcd_wait`.
  El orden temporal exacto de `etm[0..3]` no está documentado.
- `stage` ausente podría ser `DRAW` (5) por la ruta de dibujo, pero no está en la foto y no se asume.
- Si el ID real fuese `0x438BB1CF` (trasposición `8B↔B3`), cerraría con `count&0xFF=2` y
  `uptime&0xFFFF=3100 ms`; no se corrige.
- La causa física del fetch rechazado (SFC ocupado/refill, marca de PC, otro) **no está demostrada**.

### DATOS FALTANTES

1. Registro crudo de 96 B por el comando 0x14: `count`, `uptime_ms`, `magic`, `nested` completo
   (incluido `INISR`), `reset` exacto, `stage`, y el `pc` crudo para resolver la inconsistencia del ID.
2. Registro de PC de error del debug unit y `f[17]/f[18]` (`rete/retx`): en FULL fueron reemplazados por
   `FM1_ETM_PC(0..3)`; sin ellos no se puede nombrar la dirección exacta del fetch rechazado.
3. `SFC_CON` crudo en el instante del fallo: en FULL `icfg` es `fm1_dbg_pack()`, no el valor crudo.
4. Foto/confirmación del token de `stage` y del ID (la transcripción omite `stage` y el ID no cierra).
5. Medición física FM-1 **[NO MEDIDO]**: no se flasheó ni se probó la unidad; ninguna afirmación de
   este informe es una medida en hardware.

## 10. Reproducción y tests

- `python3 tools/fm1_tr.py --capture artifacts/forensics/v3.6.30/transcript_raw.txt` reproduce la
  resolución de PC, RETS, TR0..TR3 y la decodificación completa contra el ELF/MAP/DIS archivados.
- `python3 tools/forensics_v3630.py --elf artifacts/forensics/v3.6.30/felucca.elf --dis artifacts/forensics/v3.6.30/felucca.dis`
  regenera los cinco extractos, `symbols.txt` y `elf_symbols.json` (requiere `llvm-nm`).
- `python3 tests/forensics_v3630_test.py` [HOST] verifica transcripción literal, hashes, símbolos,
  extractos, decodificación y ausencia de confusión ALNK0/PART/watchdog; está agregado a
  `tests/run_tests.sh`.
