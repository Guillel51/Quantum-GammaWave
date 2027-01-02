# P0 watchdog — captura física v3.7.3 (`LOOP 990622 ms / AUD+3 TOGETHER`)

Fecha: 2027-01-01. Clase de cada evidencia: **FÍSICA** solo la captura transcrita por el propietario; **AC791N** el ELF/MAP/DIS
exacto de v3.7.3 y los builds de CI; **HOST** los tests nativos; **NO MEDIDO** todo lo que exige la FM-1.

## 1. Captura original (sin normalizar)

```text
CRASH v3.7.3
CAUSE WATCHDOG
VEC FFFFFFFF NO VECTOR
CORE 0 PAGE 3
LOOP 990622ms AUD+3 TOGETHER
PC 00000000 N/A
RETS 00000000
SP 00000000
ID 01007BEO WATCHDOG
STK 0 ENG 0 AUD 0
GR 0 H 0 L 0
EMU 00000057 DBG 4BCE4F4D
C1 00 PK 00
```

Segunda pantalla:

```text
TR 000F1D9E
TR 0005541A5
TR 0005541A6
TR 00000000
```

La transcripción literal se conserva. En particular, `TR 0005541A5` y `TR 0005541A6` tienen nueve dígitos hexadecimales,
mientras que el generador de la página imprime siempre ocho (`apx()`, `firmware/src/ui_dxb_crash.c`). No se corrigieron
dígitos para hacer coincidir la aritmética.

## 2. Interpretación exacta de TR y AUD

En `firmware/src/main.c` (bloque del watchdog, idéntico en v3.7.3 y en HEAD):

- `etm[0] = felucca_dbg.loop_ms` (última vuelta del loop antes del reset),
- `etm[1] = felucca_dbg.loop_halves` (mitades de audio en esa última vuelta),
- `etm[2] = felucca_dbg.halves` (mitades encontradas en el reset),
- `etm[3] = felucca_dbg.prev_in_audio` (si el reset vino desde el ISR de audio).

La página 2 (`crash_page2`) imprime `TR` con `c->etm[0..3]` del **mismo registro** `fm1_crash` que usa la página 1. La
página 1 calcula `AUD+n = etm[2] - etm[1]` (`cr_hang_audio_after`). `TOGETHER` se imprime porque la diferencia es menor
que `CR_HANG_AUDIO_TOGETHER` (64 mitades), no porque el audio haya seguido vivo.

Comprobaciones:

- `TR0 = 0x000F1D9E = 990622` coincide exactamente con `LOOP 990622ms = loop_ms`. Confirma que la página 2 es del mismo
  registro que la página 1 y que `loop_ms` se congeló en 990 622 ms.
- `TR3 = 0x00000000` coincide con `prev_in_audio = 0`: el reset no ocurrió dentro del ISR de audio.
- `EMU = 0x57 = 87`: `emu = timer_irqs - loop_t5`; TIMER5 ejecutó 87 ticks (8,7 ms) después de la última vuelta del loop
  y luego se detuvo. Está por debajo del umbral de reloj vivo (`CR_HANG_CLOCK_ALIVE = 1000`), así que el registro no
  clasifica el cuelgue como loop-spin con reloj vivo.
- `DBG = 0x4BCE4F4D` no es cero: `fm1_c1_beat` no quedó en el valor de core 1 parado (el código espera 2 para parado).
  Es un contador de pasadas del mailbox; el valor literal se conserva.
- `AUD+3`: la diferencia que muestra la página 1 sale de `etm[2] - etm[1]`. Para que dé 3, los dos valores de `etm[1]`
  y `etm[2]` deben diferir en 3. Los TR literales, leídos como números (`0x5541A5` y `0x5541A6`), difieren en 1; y como
  cadenas de nueve dígitos no pueden haber salido de `apx()` (ocho dígitos).
- El valor `0x5541A5` (5 587 365 mitades) a 344,67 mitades/s (44 117,6 Hz / 128 frames) equivale a ~4 054 s, no a
  990,6 s. `0x000541A5` (344 485) equivale a ~999,5 s, todavía ~8,9 s por encima de `loop_ms`, y también difiere en 1
  con `0x000541A6`. No se normaliza ninguno de los dos: la aritmética de la pantalla no cierra con la transcripción.

Conclusión de la discrepancia: ambas páginas leen el mismo registro y el código garantiza que `AUD+n` es exactamente
`TR2 - TR1`. La diferencia de 1 y los nueve dígitos son una discrepancia de transcripción/foto (o de lectura de la
pantalla) que no se puede resolver sin la fotografía original o una lectura del registro en `0x14`. No hubo carrera
entre copiar `etm[1]` y `etm[2]`: son dos instantes distintos por diseño (antes y después del reset), y la página 1 usa
esos mismos dos words. No hay desbordamiento de 32 bits a 344 485 mitades. El registro es el actual, no el anterior; el
anterior se muestra en la fila `PV`, que esta captura no imprimió.

## 3. Firmware exacto comparado

- Tag `v3.7.3` = `147d1a12200cd3e118666168bb3acba7b864ab46`; firmware = `e032f65ef147e1c74ae243834ee5b077f5103253`.
- Artefactos exactos en `artifacts/forensics/v3.7.3/` (run CI `53132414252`):
  - `felucca.elf` SHA-256 `e5543c8edeaf39e8952294127346e257bdc840ffe64fa6b52a9d4cae2ce3dd13`
  - `felucca.map` SHA-256 `958db4d741211c27ec98375e2bfe50519df08b75fdb168d037cb37b8008ad5b0`
  - `felucca.dis` SHA-256 `c6a1814d8bb9281e5541f4bfa774de1e5555a986d0dc33aa54ae2a1ec32e19cc`
  - `felucca.bin` SHA-256 `972efa84a65a0e1f2c5da66ae5ec37b3502cc85b87f1ac13285af9fbb815fdce`
  - `felucca.fwsc` SHA-256 `abc8b85e5904e4ee51d2b1b188f7bd2db3d7a6b4425ba4ccd5a5fca9c04e6536`
- Símbolos exactos: `t5_key_scan 0x02015D9C` (tamaño `0x666`), `fm1_timer5_irq 0x02016846` (`0x7DA`),
  `fm1_alnk0_irq 0x02014066` (`0x226`), `fm1_mc_wait 0x02003B3C` (`0x8E`), `fm1_mc_start 0x02003BF4` (`0x130`),
  `isr_timer5 0x020733EE` (`0x10`), `isr_alnk0 0x020733FE` (`0x10`).
- Recursos v3.7.3: imagen 580 396 B / XIP libre 3 910; `.data+.bss` 86 724 (`.data` 868, `.bss` 85 856), RAM libre
  11 580; LOWBUF 26 332; POOL 315 200; NOINIT 11 840; RAMTEXT 3 904; reach 8 320.
- Entre v3.7.3 y el HEAD previo a este cambio (`0b178d2d`, v3.7.6) el firmware cambió en `core.h`, `felucca.c`, `fx.c`,
  `rowb.h`, `ui_being.c`, `ui_dx.c`, `ui_graph.c`, `voice.c`; `main.c`, `audio.c`, `fm1_input.h`, `fm1_irq.h`,
  `fm1_multicore.h`, `fm1_flash.h`, `ui_dxb_crash.c` y `crash_info.h` eran idénticos. `FM1_MC_WAIT_TICKS` y
  `FM1_MC_WAIT_SPINS` ya estaban en v3.7.3: no se presentan como novedad.

## 4. Causa raíz demostrada en el ELF exacto de v3.7.3

En `t5_key_scan` (TIMER5, inlined `fm1_input_tick`), el bucle de atenuación LED de `firmware/hal/fm1_input.h` es:

```text
0x0201600e: call fm1_ticks
0x02016012: r6 = r0 - r7
0x02016014: if (r5 != 16) goto ...
0x02016018: if (r6 < r4) goto 0x0201600e
```

`d = fm1_ticks() - t1` se recalcula dentro del bucle y la única salida es el propio TIMER4 (`d < T`, con `k == 16`). Si
TIMER4 se detiene con `k == 16`, TIMER5 (prioridad 4) queda en ese bucle para siempre. ALNK0 (prioridad 3) no puede
preemptar, el audio y el loop paran; core 1 sigue latiendo (`DBG 4BCE4F4D`); el watchdog no se alimenta y resetea a
~8 s sin vector (`VEC FFFFFFFF NO VECTOR`). Encaja con `EMU 0x57` (TIMER5 alcanzó a correr 87 ticks más y luego entró en
el bucle), `AUD+3`/`TOGETHER`, `TR3 = 0` y sin `/XIP` ni `MASCARA` en la captura. Esto explica el mecanismo del cuelgue
en el firmware exacto; no demuestra por sí solo qué detuvo TIMER4 en la unidad física.

## 5. Esperas bloqueantes auditadas

El gate estático `tests/wait_audit_test.py` recorre todos los bucles de `firmware/` que esperan hardware o estado y exige
una salida independiente. Estado tras este cambio: 17 esperas detectadas, 9 holds declarados, 0 sin segunda salida.
`tests/wdt_feed_bound_test.py`: 15 puntos de alimentación del watchdog, todos con condición de progreso.

| Función / archivo | Contexto | Reloj | Timeout | Límite independiente | Recuperación | Riesgo | Estado |
|---|---|---|---|---|---|---|---|
| `fm1_input_tick` LED dim, `hal/fm1_input.h` | TIMER5 ISR | TIMER4 | `T` de pulso | `FM1_INPUT_DIM_SPINS = 256` | vuelve al ISR y sigue | TIMER4 congelado colgaba TIMER5/audio | **Corregido** P0 |
| `ota_read`, `src/ota.c` | loop / OTA | `fm1_ms` (TIMER5) | 5 s por intento, 2 min sesión | `OTA_RX_STALL_SPINS = 1 000 000` sin avance de reloj | devuelve -1; 3 intentos | reloj congelado colgaba OTA | **Corregido** P0 |
| `ota_wire_send`, `src/usb.c` | loop / OTA | `fm1_ms` | 200 ms | `OTA_TX_STALL_SPINS = 1 000 000` sin avance de reloj ni `so_r` | devuelve -1 | anillo USB sin drenar colgaba | **Corregido** P0 |
| `ota_idle`, `src/ota_hw.c` | loop / OTA | `fm1_ms` | — | solo alimenta si `fm1_ms != last` | deja de alimentar si el reloj se congela | alimentaba el WDT sin progreso | **Corregido** P0 |
| `ldr_poll`, `loader/loader.c` | loader | TIMER4 | 0,5 ms | solo alimenta/usb si TIMER4 avanzó | WDT actúa si TIMER4 se congela | loader alimentaba con reloj congelado | **Corregido** P0 |
| `fm1_mc_wait`, `hal/fm1_multicore.h` | audio ISR / loop | TIMER4 | `FM1_MC_WAIT_TICKS` | `FM1_MC_WAIT_SPINS = 200 000` | hold de core 1 y retorno -1 | TIMER4 congelado ya acotado en v3.7.3 | Verificado, ya existía |
| `fm1_mc_start`, `hal/fm1_multicore.h` | loop / audio | TIMER4 | `24000*8` ticks | contador de spins | falla y deja `fm1_mc_lost` | arranque de core 1 | Verificado |
| `fm1_mc_revive`, `hal/fm1_multicore.h` | loop | — | — | latch `fm1_mc_barred()` tras fallo | no revive si barred | recuperación de core 1 tras fault | **Corregido** P0 |
| `fm1_fault_c`, `hal/fm1_irq.h` | fault handler | SFC_CON | — | contador `--n` | corta el bucle de espera de SFC | segundo fault | Verificado |
| `fl_cache_idle_to` / `fl_sfc_idle_to`, `hal/fm1_flash.h` | flash | SFC_CON/CACHE_CON | — | `bound` (`FM1_WAIT_SPINS`) | falla la entrada a flash | flash/XIP | Verificado |
| `fl_spi_wait`, `hal/fm1_flash.h` | flash | SPI0_CON | — | `bound` | falla | SPI | Verificado |
| `fl_wait_ready`, `hal/fm1_flash.h` | flash | SFC_CON | — | `bound` | falla | NOR BUSY permanente | Verificado |
| `fm1_main` spin 15 ms, `src/main.c` | loop | `fm1_ms` | 15 ms | `++spins < 1 000 000` | stage 10 y no alimenta WDT | TIMER5 congelado | Verificado |
| `ed_flash_stop`, `src/editor.c` | loop | `fm1_ms` | límite `t0` | contador | sale de la espera | reproducción/flash | Verificado |
| `sie_wr` / `sie_rd`, `src/usb.c` | USB | `fm1_usb_sie_done()` | — | `--n` | falla la transacción | periférico USB | Verificado |
| `ep1_tx`, `src/usb.c` | USB | estado de anillos | — | contador `n` | falla el envío | periférico USB | Verificado |
| `panel_setup`, `src/ui_input.c` | arranque | `fm1_ms` | — | contador de spins | sigue el arranque | botón/perilla ausente | Verificado |
| `lcd_sync` / `fm1_lcd_wait`, `src/lcd.c` | loop/UI | BUSY LCD | — | contador ligado a bytes*160 | falla/aborta espera | LCD BUSY permanente | Verificado |
| `fm1_reset_now`, `fm1_reboot`, `fm1_enter_uboot`, `fm1_core_reset`, `hal/fm1_sys.h` | reset | — | — | holds intencionales con WDT armado | reset/queda en bucle | reset pedido | Hold declarado |
| `fm1_c1_main`, `hal/fm1_multicore.h` | core 1 | — | — | hold; core 0 vigila `alive` | parked | core 1 detenido | Hold declarado |
| `fm1_main` / `fm1_cstart`, `src/main.c` | loop principal | — | — | ciclo y spin de arranque | no retorna | frame loop | Hold declarado |

## 6. Familias de fallo

### A. Watchdog sin vector

La ruta demostrada en v3.7.3 es el bucle LED de TIMER5 con TIMER4 detenido (sección 4). Se corrigió con una salida por
cuenta independiente. Además se cerraron las esperas OTA y loader que podían quedar colgadas con el reloj congelado y
la recuperación de core 1 tras un fault. No se afirma que TIMER4 no pueda volver a detenerse: la siguiente captura
debe distinguir la causa con `EMU`, `DBG`, `TR`, `PK`, `PV`, `SF/RX/RE/L0/L1` y las marcas `/XIP` `/IRQ`.

### B. CPU EXCEPTION / PC `0x0207330C`

En el ELF exacto de v3.7.3, `0x0207330C` cae dentro de `ph_samp` (`0x020731EA`, tamaño `0x14A`, `.text`), en el offset
`0x122`; la instrucción en `0x0207330A` es `r5 = [r8+392]` y en `0x0207330E` `if (r5 == 0) goto`. No cae en `isr_timer5`
(`0x020733EE`), que es donde caía en v3.6.30 (`isr_timer5+2`). El PC repetido de la captura física no se declara causa
resuelta; queda abierto con esta corrección de simbolización exacta.

## 7. Correcciones aplicadas

- `firmware/hal/fm1_input.h`: `FM1_INPUT_DIM_SPINS` como salida independiente del bucle LED; `fm1__lock/unlock` pasan a
  `fm1_irq_save/restore` en target (secciones críticas anidadas).
- `firmware/src/ota.c`: contador de estancamiento en `ota_read`, con reset cuando avanza el reloj.
- `firmware/src/usb.c`: contador de estancamiento en `ota_wire_send`, con reset cuando avanza el reloj o el consumidor.
- `firmware/src/ota_hw.c`: `ota_now_ms()` es el único punto de feed y solo llama `fm1_wdt_feed()` si `fm1_ms` cambió;
  `ota_idle()` queda como hook vacío en target y los tests host conservan su reloj simulado. El feed se registra con
  la misma salida `now != last` en `tests/wdt_feed_bound_test.py`.
- `firmware/loader/loader.c`: `ldr_poll` solo alimenta y atiende USB cuando TIMER4 avanzó.
- `firmware/hal/fm1_multicore.h`: latch barred en host y target; `fm1_mc_revive` no revive core 1 tras un fallo marcado.
- `firmware/app.ld`: los grupos GlobalMerge de `.bss` van a una salida `.bssmerged` con `SUBALIGN(4)`; el resto de
  `.bss` conserva su alineación y orden (`fm1_mc_box` a 64 y `um_ring` a 16 no se tocan).
- `firmware/src/ota.c` y `firmware/loader/ldr_core.c`: `ota_memeq()` se reemplaza por `memcmp()` de `libc` (ya
  enlazado); mismo resultado, 22 B menos de código en `storage + ota`.
- `firmware/src/project.c`: `project_save_as` comparte la cola de guardado flash/RAM (el escrito y el bit dirty siguen
  bajo `flash_ok`); `project_load` no reimporta dos veces el mismo slot cuando flash ya respondió; `project_recall_sound`
  no repite `proj_ok`/`proj_engines_ok` que ya exige `proj_import`; `proj_import_any` compacta sus pruebas de formato.
- `firmware/src/project.c` (P0 2027-01-02): `proj_unpack_c` y `proj_unpack` comparten en helpers los globals nuevos
  (`proj_gx`), el kit DRUM-X con sus límites (`proj_dx_kit`), el lane/macros (`proj_pfx_load`) y el nombre
  (`proj_name_set`); las cuatro migraciones leen el marcador de versión una vez. Mismos bytes y mismas comprobaciones;
  **−156 B** en `storage + ota` de 5 pistas y **−138 B** en 6 pistas.
- `.github/workflows/target.yml`: la imagen de 6 pistas usa `tests/margin_baseline_npart6.json`, medido de su propio ELF
  (commit `3fa1e6c2`); el baseline de 5 pistas, los caps, pisos, reservas y `--allow-growth` no se mueven.

No se tocaron caps, pisos, reservas, umbrales, presupuestos, `--allow-growth`, motores, voces, presets, FX, pistas ni
calidad de audio. No se flasheó ninguna FM-1.

## 8. Tests

HOST (clang local, `tests/host_clock.h`):

- `tests/input_test.c`: `LED dim wait: frozen TIMER4 exits by the spin bound`; debounce y lecturas ok.
- `tests/midi_uart_test.c`: anillo USB lleno con reloj congelado sale por el límite; parser MIDI ok.
- `tests/ota_test.c` con `release/felucca-v3.7.5.fwsc` (paquete real anterior; el test no necesita el firmware nuevo):
  `0x30 read with a frozen clock exits by the spin bound, no hang`; `ota test passed`.
- `tests/mc_revive_test.c` (UBSan): barred no revive; recuperación posterior ok.
- `tests/wait_audit_test.py`: 17 esperas, 0 sin segunda salida (9 holds).
- `tests/wdt_feed_bound_test.py`: 15 feeds, 0 fallos.
- `tests/project_test.c` y `tests/project_test.c -DNPART=6` (y con `-fsanitize=undefined,bounds`): formatos
  FUN1..FUN8/FUNC, round-trip y seis pistas ok tras unificar los lectores.
- `tests/backup_test.c`, `tests/irq_pairs_test.py` (16 sitios, 7 nombrados), `tests/wait_audit_test.py`,
  `tests/wdt_feed_bound_test.py`: ok tras el cambio de `project.c`.
- `tests/memory_layout_test.py`: ok.
- Gates Python: `time_wrap_test.py`, `irq_masked_spin_test.py`, `mc_wait_bound_test.py`, `blocking_waits_test.py`,
  `irq_priority_test.py`, `irq_pairs_test.py` verdes antes de este commit.

AC791N / CI (clase build, no unidad física):

- `target build` de 5 pistas del commit `3fa1e6c2` (run `53225061922`): `success`; `WASM builds and matches the native
  render` y `FELUCCA_FLASH=0` también verdes.
- `target build` de 6 pistas del mismo commit (dispatch run `53225071175`): `success`; compila, enlaza y pasa
  `resource_map`, `budget.py --gate`, `margin_gate` con `tests/margin_baseline_npart6.json` y `ram_holes`.
- `host tests`, `release package`, `coherence` y `emulator`: `release package`, `coherence` y `emulator` verdes en
  `3fa1e6c2`; `host tests` se comprueba en el commit de release `v3.7.7`.

## 9. Recursos antes / después

Medido en ELF AC791N exacto; se actualiza con los números del build de este commit:

- v3.7.3: imagen 580 396 B, XIP libre 3 910; `.data+.bss` 86 724, RAM libre 11 580; LOWBUF 26 332; POOL 315 200;
  NOINIT 11 840; RAMTEXT 3 904; reach 8 320.
- v3.7.6 previo al P0 (`0b178d2d`): 5 pistas con XIP libre 6 734 pero `ram_holes` 407 B (baseline 315, +92); 6 pistas
  con XIP libre 6 522, `storage + ota` -54 B y `ram_holes` 479 B (+164). No se publicó release de ese estado.
Medido en el ELF AC791N de `3fa1e6c2` (run `53225061922` target build 5 pistas; run `53225071175` dispatch 6 pistas);
clase build, no lectura de la FM-1:

| ventana / módulo | 5 pistas | 6 pistas | piso / cap |
|---|---|---|---|
| imagen XIP | 577 268 B, libre 7 038 | 577 496 B, libre 6 810 | piso 2 304; ideal 4 096 |
| `.data+.bss` (RAM) | 86 712 B, libre 11 592 | 91 476 B, libre 6 828 | piso 4 096 |
| LOWBUF | 26 332 B, libre 6 436 | 29 524 B, libre 3 244 | piso 1 024 |
| POOL | usado 308 020, libre 12 492 | usado 308 020, libre 12 492 | piso 8 192 |
| NOINIT | 11 840 B, libre 3 856 | 11 840 B, libre 3 856 | piso 0 |
| RAMTEXT | 3 900 B de 4 976, libre 1 076 | 3 900 B de 4 976, libre 1 076 | reach 11 448 (> 8 192) |
| `storage + ota` | 19 852 / 20 224 (+372) | 20 070 / 20 224 (+154) | baseline 19 952; 5 pistas −100 |
| `usb + midi` | 4 012 / 4 352 (+340) | 4 010 / 4 352 (+342) | baseline 4 160 |
| `ram_holes` | 199 B | 211 B | baseline 315 |

Las demás ventanas y módulos quedan dentro de su baseline con los `--allow-growth` vigentes (5 pistas: 0 fallos;
6 pistas: 0 fallos contra `tests/margin_baseline_npart6.json`, 0 ventanas justas, 0 trasvases). La imagen de 6 pistas
no existía como build válido antes de este P0: hoy compila, enlaza y deja 6 810 B libres de XIP, 6 828 B de RAM y
3 244 B de LOWBUF sobre sus pisos. El `storage + ota` de 6 pistas queda con 154 B bajo su cap; es el siguiente
candidato de recorte si se pide más margen. `CHANGELOG.md` v3.7.7 registra el release.

## 10. Pendiente que requiere la FM-1 física (NO MEDIDO)

Todo lo siguiente queda **NO MEDIDO**: no hay unidad conectada ni autorización de flasheo, y no se flasheó ninguna FM-1.
La validación física debe cubrir: idle prolongado; actividad continua; audio; varias pistas; DRUM-X; FX; cambios de motor;
UI y animaciones; grabación y reproducción; operaciones de almacenamiento; y varios ciclos de apagado y encendido. Si se
repite un watchdog, la captura debe conservar página 1, página 2 y `crash` en consola o `0x14` para resolver la
discrepancia de TR/AUD y confirmar si TIMER4 volvió a detenerse.
