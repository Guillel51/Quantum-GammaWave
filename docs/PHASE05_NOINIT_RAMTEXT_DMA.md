# Fase 5/16 — NOINIT, RAMTEXT, DMA, buffers y estado persistente

Fecha: 2027-01-01
Base: v3.7.2 en árbol (`1b290ddb`, cierre P0 fase 4/5)
Commit medido: `f0f2bf33` (rama de medición `measure/phase05`; run `53115050930`)
Estado físico FM-1: **[NO MEDIDO]** (no hay unidad conectada; no se flasheó ni se tocó la FM-1).

No se modificó el bootloader, las particiones ni el mecanismo de recuperación. No se movieron caps de módulo,
pisos, reservas, umbrales ni flags `--allow-growth`. No se quitaron voces, motores, presets ni diagnósticos.
Toda cifra de tamaño es **[ELF AC791N]** del run de CI indicado en §5; las pruebas de lógica son **[HOST]**
x86-64 con clang local; el hardware real es **[FÍSICO] [NO MEDIDO]**.

## 1. Auditoría NOINIT

Evidencia **[ELF AC791N]**, símbolos de `build/ac_final/felucca.elf` (run `53115050930`, commit `f0f2bf33`) y
sección `.noinit` de `firmware/app.ld` (`0x01C7C000`, longitud `0x3D50` = 15 696 B).

### 1.1 Mapa y consumidores

| Símbolo | Offset | Bytes | Magic / versión | Escritor | Lector / uso |
|---|---:|---:|---|---|---|
| `fm1_cr_marks` | 0x0000 | 1 | bits `FM1_CR_INFLASH` 0x10, `FM1_CR_IROFF` 0x20, `FM1_CR_STALL` 0x40, `FM1_CR_INISR` 0x80 | entrada/salida de flash en RAM, supervisor, vector | boot (`fm1_cr_marks_boot`), `main.c`, registro de fallo |
| `fm1_irq_depth` | 0x0001 | 1 | — | `irq_save` / `irq_restore` | contador único entre TUs (`tests/irq_cross_tu_test.c`) |
| `fm1_crash` | 0x0004 | 96 | `CRSH` (`0x43525348`), `fm1_crash_t` de 24 palabras | bloque RAM del vector y bloque de arranque de WDT/rail/margen | pantalla de fallo, consola, copia SysEx 0x14 (96 B) |
| `fm1_c1_beat` | 0x0064 | 4 | — | bucle de core 1 | latido de core 1 leído por el registro de WDT |
| `felucca_dbg` | 0x0068 | 96 | `DBG1` (`0x44424731`) | ISR de audio, bucle principal, TIMER5 | consola y registro de fallo; 24 palabras de diagnóstico |
| `bootguard` | 0x00C8 | 12 | `BOOTGUARD_MAGIC` | `fm1_cstart`, `main.c` y bucle de 30 s | `bg_step` / `bg_intentional` (`bootguard.h`) |
| `fm1_fc` | 0x00D4 | 28 | `FFC1` (`0x31434646`) | cola XIP del fallo antes de pisar `icfg`/`etm` | página de fallo y herramientas; copia forense emparejada con `fm1_crash.count` |
| `fm1_crash_log_ord` | 0x00F0 | 4 | — | `fm1_crash_log_add` | ordinal monótono de consola y tests |
| `fm1_crash_in_fault` | 0x00F4 | 4 | — | vector de fallo | guarda de reentradas (`fm1_crash_take` / `release`) |
| `fm1_mc_bar` | 0x00F8 | 8 | `JAR1` (`0x3152414A`) | fallo junto al core 1 | `fm1_mc_barred` (multi-core) |
| `panel` | 0x0100 | 32 | `PAN5` (`0x50414E35`) | calibración / carga de flash | mapeo de botones y encoders |
| `settings` | 0x0120 | 16 | `SET4` (`0x53455434`); antiguo `SET3` | `settings_init` / `settings_import` | estado vivo de palette/lowcut/zoom; exportación a flash `PER5` (`0x50455235`) |
| `proj_slot_hot[2]` | 0x0130 | 7 680 | cada imagen `FUNB`/`FUNA`/`FUN9`/`FUN8`/`FUN7` con suma | cargas/guardados de sesión | caché de trabajo de los slots 0 y 1 |
| `proj_slot_cold2` | 0x1F30 | 3 840 | igual, validado con suma al cargar | `proj_slot_at(2)` | caché fría del slot 2; si falla el hash vuelve de flash |
| `crash_seen` | 0x2E30 | 4 | — | `boot_leds` | evita repetir la página de la misma incidencia |
| `crash_rounds` | 0x2E34 | 4 | — | página de arranque / `felucca_init` | corta bucles de página (máximo dos por arranque) |
| `fm1_cr_prev.0` | 0x2E38 | 4 | — | bloque de arranque de WDT/rail | número de incidencia anterior; `h->count` y consola |
| `fm1_cr_prev.1` | 0x2E3C | 4 | — | mismo bloque | PC del incidente anterior; consola y forense |

Suma de símbolos: 11 838 B; sección alineada: **11 840 B de 15 696 B**, **3 856 B libres** al final
(`0x01C7EE40..0x01C7FD50`). `fm1_cr_prev[2]` (resto) y `dbg_evt_past*` están declarados en fuente para
consola/telemetría, pero no se materializan en `.noinit` de este ELF (0 B observados); no se borró ningún
diagnóstico ni test que los use.

### 1.2 Duplicaciones revisadas y decisión

- **No se encontró duplicado de almacenamiento NOINIT** que se pueda eliminar sin consumidor. `fm1_crash_log`
  es un alias de `fm1_crash`, no una segunda copia. `fm1_fc` es una copia forense de 28 B de campos que la cola
  XIP sobrescribe en `fm1_crash` (no redundante). `fm1_cr_prev.0/.1` son el incidente anterior, no el actual.
  `felucca_dbg.prev_*` son la foto del arranque anterior usada por el registro de WDT; no sustituyen al estado
  vivo. `panel` y `settings` tienen productores y vidas distintas (calibración viva vs. preferencias exportadas).
  Los slots de proyecto son cuatro cachés distintas con `live.dirty` en `.bss`: un slot NOINIT sucio no se
  restaura tras un reinicio; los slots 2 y 3 se validan con suma al cargar.
- **Compatibilidad SysEx 0x14**: `fm1_crash_t` sigue midiendo 96 B (`_Static_assert`), magic `CRSH`, y
  `tools/fm1_crash.py` mantiene `RECORD_SIZE = 96`. No se cambió el protocolo ni el registro de fallos.
- **Magics/versiones conservados**: `CRSH`, `FFC1`, `DBG1`, `JAR1`, `PAN5`, `SET4`/`SET3`, `PER5`/`PER4`..`PER1`,
  y los formatos de proyecto `FUNB`/`FUNA`/`FUN9`/`FUN8`/`FUN7`..`FUN1` (`PROJ_STORE_SIZE = 3840`).

## 2. RAMTEXT y reach

Evidencia **[ELF AC791N]** del ELF base `build/ac791n/felucca.elf` (run `53105564064`, commit `1b290ddb`):

- `_rt_start = 0x01C75490`, `_hot_end = 0x01C763D0`; `.ram_text` + `.c1_text` = 3 904 B; 3 848 B en
  funciones y 56 B de alineación. `RAMTEXT_END = 0x01C76800`; headroom de ventana = 1 072 B (piso 1 024 B).
- `reach = _rt_start + 0x400000 - _ecode = 8 152 B` (bajo el piso 8 192 B por 40 B; rojo que esta fase cierra).

Funciones en RAM (12 funciones, tamaños en bytes):

| Función | Sección | Bytes | Motivo de residencia |
|---|---|---:|---|
| `fm1_core1_fault_c` | `.ram_text.fault` | 118 | vector de fallo del core 1, sin XIP |
| `fm1_fault_c` | `.ram_text.fault` | 294 | captura de fallo con XIP apagado |
| `fm1_cr_marks_boot` | `.ram_text.fault` | 40 | lee marcas antes de restaurar interrupciones |
| `fl_enter`, `fl_exit` | `.ram_text` | 160, 60 | ventana de flash: `SFC_CON = 0`, sin fetch de flash |
| `fl_wel`, `fl_jedec_ram`, `fl_status_ram`, `fl_erase4k_ram`, `fl_prog_ram`, `fl_read_ram` | `.ram_text` | 286, 358, 384, 710, 804, 462 | escritor JEDEC mientras XIP está apagado |
| `fm1_c1_main` | `.c1_text` | 172 | bucle del segundo core (mailbox) |

Se mantienen en XIP todas las rutas de audio, motores, FX, UI, secuenciador y arranque normal: ninguna
llamada desde RAM a XIP (`tests/irq_pairs_test.py`, `tools/build.py`) y el presupuesto estático de
`tests/target_budget.py` no cambian. No se añadió código caliente a RAM ni se movió el inicio de RAMTEXT.

### 2.1 Ajustes de código que recuperan reach y márgenes

Para cerrar los rojos de tamaño sin tocar caps ni thumbs:

- `ui_homeviews.c`: se elimina el helper duplicado `hv_cat()` y las 13 llamadas usan `str_cat()` de `libc.c`;
  `hv_view_sig()` lee `voice_live` en lugar de recorrer la piscina con `hv_voices()`; `hv_voices()` queda
  `always_inline` para su único uso restante; `hv_mix` evalúa `lim_env > FX_LIM_T` una sola vez para la
  etiqueta y el color.
- `fx.c`: `lev_cur` y `lim_env` pasan a globals declarados en `core.h` y se eliminan los dos accesores
  triviales `fx_master_g()` / `fx_lim_env()`; `master_out()` carga `lev_cur >> 4` una vez por pareja estéreo.
  El comportamiento de audio es idéntico; `mix_feedback_test`, `p0_stability_matrix_test` y el golden de
  estabilidad lo comprueban.
- Los ajustes no tocan DSP, motores, voces, presets, buffers ni semántica de UI.

Resultado final **[ELF AC791N]** (run `53115050930`, commit `f0f2bf33`):

- `RAMTEXT`: 3 904 B usados / 4 976 B de ventana (1 072 B libres, piso 1 024).
- `reach`: **8 288 B** (piso 8 192; +136 B de margen), 136 B más que el rojo base de 8 152.
- `XIP image`: **580 428 B** / 584 306 B (**3 878 B libres**, piso 2 304; +912 B contra el baseline de
  `margin_gate`, autorizado 3 916); `.text` 577 532 B (+120 B contra `tests/xip_snapshot.json`, que se rebasa
  desde este ELF con la razón aceptada: 3 878 B libres siguen sobre el objetivo de 3 072 B y el piso de 2 304 B;
  ningún cap ni piso se movió). `code` 471 824 B.
- Módulos: `core + unattributed` 47 356 / 47 360 (+20 autorizado); `engines` 30 582 / 30 720 (−24 vs. baseline);
  `fx + slicer` 26 848 / 26 880 (+52 autorizado); `graph (the pages)` 120 022 / 120 064 (−30 vs. baseline);
  `graph + sequencer` 71 336 / 71 680 (−242); `storage + ota` 20 062 / 20 224 (+110); `ui (the rest)`
  133 338 / 133 376 (+190); `usb + midi` 4 182 / 4 352 (+22); `voice + mod` 17 572 / 17 664 (−2);
  `libc` 330 / 512.
- `.data+.bss`: 86 752 B / 98 304 B (11 552 libres); `LOWBUF` 26 332 / 32 768 (6 436); `POOL` 308 020 /
  320 512 (12 492); `NOINIT` 11 840 / 15 696 (3 856). Stacks: usuario 14 080 B, excepción 7 936 B.
- `margin_gate`: 0 fallos, 0 ventanas justas, 0 trasvases; ningún cap, piso, reserva o umbral movido.
- `tests/xip_snapshot.json`: rebasado desde el ELF final (`.text` 577 532 B, `.data` 868, `.bss` 85 856,
  `.pool` 308 020, `.lowbuf` 26 332, `.noinit` 11 840, `.ram_text` 3 732, `.c1_text` 172; `xip.free` 3 878,
  `under_ideal` 218 aceptado por el motivo escrito en el snapshot).

## 3. DMA y buffers

Evidencia **[HOST]** por inspección y pruebas; la DMA, ISR y watchdog reales son **[FÍSICO] [NO MEDIDO]**.

- `abuf[2 * HALF_WORDS]` (`int32_t`, `HALF_WORDS = HALF_FRAMES * 2`, `HALF_FRAMES = 128`, 2 048 B totales) está
  alineado a 4 B. Cada mitad contiene 128 frames estéreo (256 `int32_t`); el ISR escribe solo la mitad libre
  devuelta por `fm1_audio_free_half()` (bit 15 de ALNK0) y avanza `ob += 2 * CTL` en el bucle de
  `HALF_FRAMES / CTL` bloques.
- **Ownership y vida**: el productor es el ISR ALNK0 (`fm1_alnk0_irq`); consume DMA ALNK0. `fm1_audio_ack_half()`
  se ejecuta antes del render para que un flip durante un render lento quede pendiente; `audio_last_half`
  detecta una mitad repetida (`audio_lost++`) y `fm1_audio_free_half() != half` al final cuenta `felucca_dbg.late++`.
  `audio_init()` limpia las dos mitades antes de `fm1_audio_init(abuf, HALF_WORDS, ...)`.
- **Límites**: `fm1_audio_init` recibe `half_words` y escribe `FM1_ALNK_LEN`; no se cambió el contrato de HAL.
  `FM1_AUDIO_HALF` (0x80) y ack auxiliar (bits 0..2) se conservan. `uac_tap/uac_render_start` se ejecutan
  dentro del ISR con la misma exclusión que antes; no se añadió bloqueo ni se cambió el ring USB.
  En pi32v2 no hay DMA coherente/caché que invalidar para estas mitades; no se añadieron barreras.
- **Canarios y pruebas nuevas [HOST]** (`tests/audio_test.c`, `dma_buffers()`):
  1. `abuf` tiene tamaño `2 * HALF_WORDS * sizeof(int32_t)` y alineación 4.
  2. Una pasada con centinelas en ambas mitades y `free_half = 0` solo modifica la mitad 0; la mitad 1
     conserva el canario y no cambian `audio_lost` ni `late`.
  3. Otra pasada con `free_half = 1` solo modifica la mitad 1; la mitad 0 conserva el canario.
  4. `audio_init()` deja `abuf` a cero en ambas mitades y `boot_gain = 0` (sin consumir el hold de arranque).
  Las pruebas existentes cubren interrupción auxiliar sin render, carga lenta, `late`, `audio_lost`, ack antes
  del render, TIMER5 anidado y convergencia de carga.
- **Estado tras error**: un render lento se sigue contabilizando (`late`/`audio_lost`), el buffer de la mitad
  libre no se solapa con la otra mitad y las pruebas de integridad anteriores siguen verdes. No se puede medir
  en HOST el comportamiento eléctrico de ALNK0 ni un underrun real.

## 4. Mini mejora de UI (ABOUT)

`firmware/src/ui_menu.c` (`menu_document`, bloque de audio) y `fx.c` (`mc_status`) muestran etiquetas
comprensibles y solo datos reales:

- Título **AUDIO + BUFFERS**.
- Fila viva: **`RENDER n% OK`** / **`RENDER n% HIGH`** (aviso y barra al 85 %) / **`RENDER -- WAIT`** sin medición.
- Fila acumulada desde el encendido: **`MAX m%  DMA LATE l  VOICES CUT v`**; solo se dibuja si
  `load_diag.valid` es válido. Si no hay medición se muestra `MAX --  DMA LATE --  VOICES CUT --`, nunca ceros
  ni valores de una captura anterior. La fila pasa a acento si `MAX >= 85`, `DMA LATE > 0` o `VOICES CUT > 0`.
- Estado de núcleos: **`DSP CORES 2 (RUNNING)`** / **`DSP CORE 1 (...)`** con motivo legible.
- El significado de `load_diag` no cambia: `peak` es el máximo de carga de render, `late` las mitades DMA
  tardías y `shed` las voces retiradas por sobrecarga. No se inventan datos ni se añade telemetría.
- Prueba **[HOST]** `tests/ui_test.c` `qg_about_load()`: añade un chequeo de que, con `load_diag.valid = 0`,
  cambiar `peak/late/shed/cpu_q8` no altera un solo píxel de la banda (no hay fuga de valores viejos).

## 5. Medición final y validación

Clases de evidencia separadas:

- **[ELF AC791N]** run `53115050930` (commit `f0f2bf33`, `target build` en `measure/phase05`), artefactos
  `ac791n-f0f2bf33...` y `resources-f0f2bf33...`: todos los números de §1, §2 y §5.2.
- **[HOST]** local (clang x86-64, commit final de código): `ui_test` → `ui: all passed`;
  `mix_feedback_test` → `mixfb: all passed`. Sobre el commit `9e28461d` también pasaron `audio_test`
  (`audio: all passed`, con los 3 checks DMA) y `p0_stability_matrix_test` (`matrix: all passed`, hash
  `246aaa43de1494eb`, 12 000 bloques, pico 20 474, RMS 6 792, DC −2, 0 clips, 12 voces).
- **[CI HOST/WASM/emulador]** `coherence` (`53113346698` sobre `a0eca3af`) y `target build` (`53115050930`
  sobre `f0f2bf33`) verdes; `FELUCCA_FLASH=0` y WASM verdes dentro del mismo run de target. El baseline de
  píxeles se rebasa desde el runner `ubuntu-24.04` porque los textos de ABOUT movieron frames.
- **[FÍSICO] [NO MEDIDO]**: DMA/ISR reales de ALNK0, underruns/overruns, latencia eléctrica, watchdog físico,
  relojes y cualquier comportamiento en la placa FM-1. No se flasheó ninguna unidad.

### 5.1 Pruebas y robustez

- `audio_test.c` (`dma_buffers`) cubre alineación, tamaño, canarios por mitad, no solapamiento, contadores y
  limpieza de `audio_init()`. `ui_test.c` (`qg_about_load`) cubre ausencia de telemetría vieja con `valid=0`.
- El golden P0 y `mix_feedback_test` siguen verdes; el cambio de `master_out` (una carga de `lev_cur` por
  pareja) conserva la salida y el hash de estabilidad.
- No se añadieron tests que requieran hardware; no se debilitó ningún test existente.

### 5.2 Resumen de ventanas (ELF AC791N, run `53115050930`)

| Ventana | Usado | Tope | Libre |
|---|---:|---:|---:|
| XIP (app area) | 580 428 | 584 306 | 3 878 |
| RAMTEXT (+ reach) | 3 904 | 10 416 | 6 512 (reach 8 288) |
| `.data+.bss` | 86 752 | 98 304 | 11 552 |
| LOWBUF | 26 332 | 32 768 | 6 436 |
| POOL | 308 020 | 320 512 | 12 492 |
| NOINIT | 11 840 | 15 696 | 3 856 |

## 6. Pendientes NO MEDIDOS

- Comportamiento real de DMA/ISR de ALNK0, underruns, overruns y watchdog en la FM-1.
- Consumo eléctrico/estabilidad física con la nueva fila ABOUT en la placa.
- Cualquier verificación que requiera flashear la FM-1 del propietario: no se hizo.
