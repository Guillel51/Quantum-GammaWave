# P0 v3.6.30 — FASE 2/5: causa raíz, retorno inválido y corrupción de contexto

Fecha: 2026-12-31. Base: `main` en `83a63043` (Fase 1, tag `recovery/p0-v3630-forensics-fase1`).
Evidencia de partida: `docs/P0_V3630_FORENSICS.md` y `artifacts/forensics/v3.6.30/` (ELF/MAP/DIS exactos de
v3.6.30, `8a0b4bfb`, artefacto `ac791n-8a0b4bfb`, run `52987442898`). No se volvió a simbolizar desde cero.
Clase de toda la evidencia de este informe: **HOST / lectura del ELF archivado**. No hay unidad física ni
toolchain AC791N en este host: ninguna afirmación de hardware está medida.

## 1. Resultado ejecutivo

**No se declara causa raíz demostrada de la excepción de CPU.** La captura no conserva `rete`/`retx`, ni
`SFC_CON` crudo, ni `INISR`, y no existe en el repositorio documentación del registro de PC rechazado del
debug unit. Sin esos datos, afirmar que el fetch de `isr_timer5+2` fue rechazado por `SFC` ocupado o por un
retorno corrupto sería una correlación de direcciones, no una prueba.

Lo que sí queda demostrado y corregido en esta fase:

1. **La interpretación de Fase 1 de RETS era incorrecta.** `RETS 0x02000388` no demuestra que la tarea se
   interrumpiera dentro de `fm1_lcd_wait`. Es el valor viejo de `RETS` que deja `lcd_sync` tras su
   `call fm1_lcd_wait`: `lcd_sync` guarda `rets` en su prólogo, pero su epílogo restaura `PC` desde la pila
   y no restaura `RETS`. La tarea interrumpida estaba en el bucle de llenado de `cv_buf` de `cv_begin`
   (TR2/TR3 `0x02000736/0x02000738`), justo después de volver de `lcd_sync`.
2. **La ruta de la traza es benigna y acotada.** `draw_graph -> cv_begin -> lcd_sync -> fill cv_buf`.
   `cv_begin` acota `h = CV_MAX / w`, con `CV_MAX = 240*124 = 29760`; el bucle escribe `n>>1` palabras de
   32 bits (más el pixel impar). Con `w=240`: `n=29760`, `bytes=59520`, `cv_buf` en `0x01C2ADE8` termina en
   `0x01C39668`, dentro de `.pool` (fin `0x01C6AC9C`). **No hay overflow ni corrupción de pila en esta ruta.**
3. **Defecto real confirmado en el render y corregido.** El contrato de v3.5.13 (“ningún dibujo alcanza flash
   ni `proj_scratch`”) estaba roto y el test no lo veía por un punto ciego de parseo:
   - `confirm_text()` (`ui_draw.c`) llamaba a `project_name()` -> `proj_import(&proj_scratch, ...)` durante el
     diálogo de sobrescritura.
   - `draw_layer()` (`ui_layer.c`) llamaba a `project_recall_slot()` -> `project_used()` ->
     `proj_import(&proj_scratch, ...)` en la firma del layer; `layer_song()` y `layer_leds()` también usaban
     `project_used()`; `layer_edit()` usaba `edit_recallable()`.
   - `tests/render_flash_test.py` no parseaba definiciones con `__attribute__((noinline))`, así que
     `draw_confirm`/`draw_layer` y muchas `draw_*`/`graph_*` eran invisibles al grafo.
   Corregido: el render usa la caché del banco (`graph_project_used`, `graph_project_name`) y un candidato de
   recall sin `proj_import` (`project_recall_slot_cand`, `edit_recallable_cached`). El test ahora normaliza
   atributos, tiene self-check con `noinline` y pasa.
4. **No se tocó** el vector de excepción, prioridades, masks de IRQ, ventanas de guarda, presupuestos, audio
   ni la disposición del registro de crash. No se flasheó la unidad.

## 2. Las seis direcciones de la captura

| Dato | Dirección | Símbolo / offset | Lectura |
|---|---|---|---|
| PC | `0x0207330C` | `isr_timer5+0x2` (`isr_timer5=0x0207330A`, 16 B) | Wrapper XIP de TIMER5. Instrucción `60 04 [--sp]={r3-r0}`; antes `e9 04 [--sp]={psr,rets,reti}`; después `call fm1_timer5_irq (0x020167BA)`. **No es ALNK0**: `isr_alnk0=0x0207331A`. |
| RETS | `0x02000388` | `lcd_sync+0x16` (`lcd_sync=0x02000372`) | Retorno del `call fm1_lcd_wait` en `0x02000384`. Valor viejo: `lcd_sync` no restaura `RETS` al volver. |
| TR0 | `0x0201450E` | `ui_say+0x2C` (`0x020144E2`) | Retorno del segundo `call str_cpy` en `ui_say`. La última rama grabada es el mensaje de UI, no un puntero. |
| TR1 | `0x0205EF4E` | `fm1_main+0x3E1C` (`0x0205B132`) | Retorno de `call draw_graph` en `0x0205EF4A`, precedido por `call draw_columns`; `ui_draw` inlined. Frame anterior completo. |
| TR2 | `0x02000736` | `cv_begin+0x54` (`0x020006E2`) | `[r5++=4] = r3`: llenado de `cv_buf`; destino de `goto -6` en `0x0200073A`. |
| TR3 | `0x02000738` | `cv_begin+0x56` | `r2 += -1`: contador de palabras del mismo bucle. |

Secuencia reconstruida: `ui_draw -> draw_columns -> draw_graph -> cv_begin -> lcd_sync -> fm1_lcd_wait`
(vuelve; `lcd_sync` deja `RETS=0x02000388`) -> `cv_begin` llena `cv_buf` (TR2/TR3) -> llega TIMER5 ->
el vector entra en `isr_timer5` y el intento de fetch en `isr_timer5+2` produce
`PC OUT OF RANGE` (`DBG=0x1000`, bit 12 del debug unit, solo core 0). `RETS=0x02000388` es consistente con
ese estado y no implica corrupción de retorno.

## 3. Hipótesis, evidencia y descarte

### H1 — Fetch XIP rechazado al entrar en `isr_timer5` (SFC ocupado / ventana XIP)

- **A favor:** PC cae en el wrapper XIP `isr_timer5+2`; `DBG=0x1000` es solo PC-limit de core 0; `FULL`
  indica que el tail XIP pudo ejecutarse; no hay marcas de write/bus/MMU/stack. Histórico: v3.5.5 tuvo el mismo
  PC `isr_timer5+2` con `ota_jedec` sin `irq_save`, corregido en v3.5.6.
- **En contra:** en v3.6.30 las operaciones flash conocidas (`fl_*`, `st_*`, `ota_jedec`, `project_save`) están
  envueltas con `irq_save`/`irq_restore` y las marcas `/XIP` no aparecen; `fl_enter`/`fl_exit` manejan
  `SFC_CON`; no hay `/XIP` en el registro FULL; la ruta interrumpida (`cv_begin` llenando RAM) no toca flash.
- **Test:** `tests/p0_v3630_sequence_test.py` confirma la secuencia y el estado de RETS; `tests/isr_flash_test.py`,
  `tests/xip_off_test.py` y `tests/flash_marks_test.py` verifican que las rutas de flash enmascaran IRQ y que
  las marcas se restauran. **No hay test que reproduzca un `SFC` ocupado exacto en el fetch de entrada** sin
  hardware/emulador del SFC.
- **Resultado:** compatible, **no demostrada**. El bit 12 solo dice “PC fuera de ventana”; no dice si la causa
  fue `SFC` ocupado o un salto mal formado. No se cambia el wrapper ni se abre la ventana de guarda.

### H2 — Retorno inválido / pila / llamada indirecta corrupta

- **A favor:** el síntoma es una excepción de PC; podría venir de un `rets` o `pc` sobrescrito.
- **En contra:** `EMU=0` (sin fallo de pila fuera de `[_ustack_lo,_ustack_top]`), `SP 0x01C799F8` dentro de
  pila de usuario (`0x01C76900..0x01C7A000`), `STK 1240` supervisor de 7808 (6568 libres), sin `SP!`/`SP^`;
  `TR1` muestra que `draw_graph` volvió bien; `TR2/TR3` están en el bucle regular de `cv_begin`; RETS es un
  valor viejo explicable por el ABI y no un puntero salvaje. `cv_buf` no desborda.
- **Test:** `tests/p0_v3630_sequence_test.py` valida la secuencia y el tamaño de `cv_buf`; los tests de pila,
  crash y histograma (`crash_stability_test.py`, `crash_diag_matrix_test.py`, `flash_window_test.c`,
  `crash_v3617_fix_test.c`) no muestran corrupción en las rutas cubiertas.
- **Resultado:** **descartada como explicación de esta traza** para la ruta observada.

### H3 — ISR de audio / ALNK0

- **A favor:** TIMER5 y ALNK0 son wrappers contiguos; un error de offset podría confundirlos.
- **En contra:** `isr_alnk0` empieza en `0x0207331A`, no en `0x0207330C`; `isr_timer5` llama a
  `fm1_timer5_irq`, no a `fm1_alnk0_irq`; `C1 00` (`in_audio=0`), `AUD 0`, `ENG 0`; la página no muestra
  `ISR`. Los wrappers guardan/restauran `{psr,rets,reti}` y `{r3-r0}` y terminan con `csync; rti`.
- **Test:** `tests/p0_v3630_sequence_test.py` verifica direcciones y llamadas; `tests/audio_sup_test.c` y los
  tests de IRQ cubren el reparto de ticks y la exclusión.
- **Resultado:** **descartada**.

### H4 — Gráficos / PAGE 3 (LFO)

- **A favor:** PAGE 3 = LFO (`GR_LFO`), `GR 2 H 100 L 0`; TR1 y TR2/TR3 caen en dibujo (`draw_graph`,
  `cv_begin`).
- **En contra:** PAGE 3 es el índice de la página actual, no la causa; `draw_graph` volvió; `cv_begin` llena
  un buffer acotado; no hay marcas de write/bus/MMU; el fallo aparece en la entrada de TIMER5, no dentro de
  una función gráfica. `graph_lfo` escribe solo dentro del canvas (`PANEL_X0..`, `cv_line_t`/`cv_rect`
  recortan al canvas).
- **Test:** `tests/render_flash_test.py` (corregido) demuestra que el render no alcanza flash ni
  `proj_scratch`; `tests/p0_v3630_sequence_test.py` demuestra que el llenado de `cv_buf` no desborda.
  `tests/ui_test.c`/`ui_render.c` cubren las pantallas y el LFO.
- **Resultado:** **no atribuible a gráficos por PAGE 3**. El defecto de render encontrado (H6) es real pero
  no explica el PC `isr_timer5+2`.

### H5 — Debug unit: bit 12 y PC rechazado

- `DBG 0x1000` = solo `FM1_DBG_C0` (bit 12, límite de PC de core 0). No hay write (13), bus (19..21), MMU (7)
  ni stack. `EMU=0`.
- **No hay registro documentado del PC rechazado en este repositorio** (ni en `fm1_irq.h`, `fm1_crash.h`,
  `fm1_vec.S`, docs ni tests). El SDK AC79 no está instalado en este host (`SDK_MISSING`) y la búsqueda web no
  está disponible; no se inventan direcciones MMIO ni se lee un registro no documentado desde el handler RAM.
  `FM1_ETM_PC(i)=0x1EEF1C4+4*i` es traza de ramas, no el PC de error.
- El registro FULL de 96 B no tiene espacio para `rete`/`retx`/`SFC_CON`/`INISR`; no se cambia el formato ni
  se borran campos. Se documenta como pendiente para una captura con sonda de depuración o extensión
  presupuestada del registro. No se toca el vector de excepción.
- **Resultado:** bit 12 confirmado como PC-limit de core 0; el destino rechazado exacto **no es recuperable**
  con la evidencia y los registros documentados actuales.

### H6 — Defecto confirmado de render (`proj_scratch` durante `ui_draw`)

- **A favor:** el parser corregido encuentra cadenas reales desde `ui_draw`/`ui_leds` a `project_name()` y
  `project_used()` -> `proj_import(&proj_scratch, ...)`; los tests de render no las veían por
  `__attribute__((noinline))`. `project_recall_slot()` se ejecutaba además en la firma del layer.
- **En contra de que sea la causa del crash:** no se encontró corrupción de PC/RETS ni ruta de flash en esas
  funciones; `proj_import` opera sobre la caché RAM de slots (`proj_slot_at`) y `proj_scratch`, no sobre
  XIP. Es un defecto de contrato/estado compartido, no una prueba de fetch rechazado.
- **Corrección:** `confirm_text()` usa `graph_project_name()` tras `graph_project_used()`; `draw_layer()`,
  `layer_song()`, `layer_leds()` y `layer_edit()` usan la máscara cacheada y `project_recall_slot_cand()` /
  `edit_recallable_cached()`; el camino de input conserva `project_recall_slot()` (fuera del render). No
  cambia el comportamiento visible: los valores salen de la misma caché que ya refresca
  `graph_bank_refresh()` antes de `ui_draw()`.
- **Test:** `tests/render_flash_test.py` corregido (self-check con `noinline` incluido) y
  `tests/p0_v3630_sequence_test.py`.

## 4. Auditoría de rutas PC/RETS/contexto

Revisado sobre `firmware/src` y `firmware/hal` (solo lectura; sin cambios de ejecución):

- **Pilas:** usuario `_ustack_lo.._ustack_top` (`0x01C76900..0x01C7A000`), supervisor
  `_sstack_lo.._sstack_top` (`0x01C7A100..0x01C7BF80`), core 1 `_c1t_start.._c1t_end`. La captura da
  `SP=0x01C799F8` dentro de usuario y `STK 1240/7808`; sin `SP!`/`SP^`; `EMU=0` no marca pila fuera de rango.
- **Guardas PC/write:** `fm1_guard.h` mantiene `PC_LIMIT0`/`PC_LIMIT1` y las write limits; `isr_timer5` está
  en `.text` dentro de `PC_LIMIT0`; el handler de excepción corre en `.ram_text.fault*` dentro de
  `PC_LIMIT1`. No se abrieron ventanas ni se desactivaron guardas.
- **ISR/vectores:** `fm1_vec.S`/`fm1_isr.S`; wrapper TIMER5 guarda `psr,rets,reti` y `r3-r0`, llama a
  `fm1_timer5_irq`, restaura y termina `csync; rti`. ALNK0 es un wrapper distinto en `0x0207331A`.
  `fm1_timer5_irq` no realiza operaciones de flash ni de storage en la ruta revisada; `fm1_irq_depth` y
  `irq_save`/`irq_restore` están balanceados en los sitios auditados (`irq_pairs_test.py`, 16 sitios).
- **Flash/XIP/storage:** `fl_enter`/`fl_exit` son los únicos que escriben `SFC_CON`; los wrappers
  `fl_read/write/erase/jedec`, `st_*`, `ota_jedec` enmascaran IRQ. `fm1_flash` guarda `s->sfc_con` antes de
  esperar busy y lo restaura al salir; el bit 31 es busy. `flash_identify` corre antes de TIMER5.
  `xip_off_test.py`, `isr_flash_test.py`, `flash_marks_test.py` verdes en este host.
- **Multicore/mailbox:** core 1 usa su propia pila y mailbox; `fm1_mc_revive` se llama desde
  `fx_rev_service` en el main loop con IRQs activas; durante el selftest se mantiene el protocolo de
  mailbox y `mc_box_test.c`/`mc_revive_test.c` cubren el caso. No hay captura de fallo de core 1 en esta
  traza (`DBG` solo bit 12 de core 0).
- **DMA/LCD:** `fm1_lcd_wait` espera con timeout; al timeout limpia pending y `lcd_sync` marca `lcd_busy=0`.
  Un timeout podría dejar una transferencia DMA en curso y producir datos viejos en pantalla (defecto de
  display, no de fetch de PC). `cv_buf` no se solapa con `lcd_fillbuf` ni con pilas.
- **Gráficos/EDIT/FX/motores/DRUM-X/secuenciador/voice:** los gráficos recortan al canvas; el render ya no
  toca `proj_scratch` ni flash tras la corrección. Las tablas `GR_*` y `PAGES` tienen índices acotados
  (`page_ok`, `eng_idx`); los callbacks de EDIT/FX/motores no se encontraron fuera de rango en las rutas
  cubiertas por los tests existentes (`ui_test`, `ui_render`, `crash_stability_test`, `mc_*`, `audio_sup`).
- **Reentrada/context switch:** `fm1_timer5_irq` y ALNK0 no llaman a `ui_draw` ni a storage; las ventanas
  con IRQ deshabilitadas no hacen llamadas XIP fuera de los wrappers existentes. No se encontró una ruta
  concreta que explique el PC `isr_timer5+2`.

## 5. Defectos confirmados y correcciones

| # | Defecto | Estado |
|---|---|---|
| 1 | Render (`confirm_text`, `draw_layer`, `layer_song`, `layer_leds`, `layer_edit`) usaba `project_name`/`project_used` -> `proj_import(&proj_scratch)` durante `ui_draw`/`ui_leds`, violando el contrato v3.5.13. | **Corregido** con caché `graph_project_used`/`graph_project_name` y `project_recall_slot_cand`/`edit_recallable_cached`. |
| 2 | `tests/render_flash_test.py` no veía funciones con `__attribute__((noinline))`, dejando pasar el defecto 1. | **Corregido**: parser normaliza atributos + self-check con `noinline`. |
| 3 | La lectura de Fase 1 atribuía RETS a una interrupción dentro de `fm1_lcd_wait`; es un valor viejo de `lcd_sync` y la tarea estaba en el bucle de `cv_begin`. | **Corregido** en este informe y fijado con test. |
| 4 | `fm1_lcd_wait` en timeout puede dejar DMA en curso mientras `lcd_sync` marca `lcd_busy=0`. | **Documentado, no corregido**: afecta datos de display, no fetch de PC; no hay evidencia de que cause la excepción y cambiarlo exige medir el peor caso de `fm1_lcd_wait`. |
| 5 | No hay registro de PC rechazado del debug unit ni campos en el registro FULL para `rete`/`retx`/`SFC_CON`/`INISR`. | **Pendiente** de documentación del SoC o de una extensión presupuestada del registro; no se inventa MMIO ni se toca el vector. |

## 6. Tests reproducibles

Ejecutados en este host (HOST / Python + C de host; no target build):

- `python3 tests/p0_v3630_sequence_test.py` — nuevo: cruza las seis direcciones, demuestra que RETS es valor
  viejo de `lcd_sync`, que la tarea está en el bucle `cv_begin` y que `cv_buf` no desborda; verifica la
  corrección de render y su contrato.
- `python3 tests/render_flash_test.py` — corregido; self-check con `__attribute__((noinline))`.
- `python3 tests/forensics_v3630_test.py`, `crash_diag_matrix_test.py`, `crash_v3617_symbols_test.py`.
- `tests/xip_off_test.py`, `tests/isr_flash_test.py`, `tests/flash_marks_test.py`, `tests/irq_guard_test.py`,
  `tests/irq_pairs_test.py`, `tests/host_suite_gate_test.py`.
- Tests host existentes que cubren las familias pedidas: `ui_test` (pantallas, LFO, EDIT, capas, guardado),
  `ui_render` (render de todas las pantallas/paletas), `crash_stability_test.py`, `flash_window_test.c`,
  `crash_v3617_fix_test.c`, `mc_box_test.c`, `mc_revive_test.c`, `audio_sup_test.c`, `persist`/`backup_test`,
  `editor_test`, `fuzz_proj`, y los tests de IRQ/DMA/mailbox de `tests/run_tests.sh`.

No ejecutado en este host:

- Target AC791N: **cumplido en CI** (run 53039585363, commit `3a8c331b`): build, topes por modulo,
  margenes y manifest verdes; `tests/xip_snapshot.json` actualizado con ese ELF. En este host no hay
  toolchain/SDK para repetirlo localmente (`SDK_MISSING`).
- `web/emu/build.sh`: emulador verde en CI; `emcc` no esta instalado en este host.
- Validación física de la unidad: **[NO MEDIDO]** (regla permanente: nunca flashear la FM-1 del propietario).

## 7. Pendientes para la siguiente fase

1. **Cumplido**: cambio de render y barras medidos en el build AC791N de CI (run 53039585363,
   `3a8c331b`); `target_budget.py`, margenes y manifest verdes; `tests/xip_snapshot.json` actualizado.
2. Obtener documentación del debug unit AC791N sobre bit 12 y registro de PC rechazado; si existe, leerlo en
   el handler RAM sin llamadas XIP ni bloqueo, y añadirlo al registro solo con presupuesto y formato
   aprobados (no borrar campos).
3. Si se autoriza una extensión del registro FULL (hoy 96 B, sin espacio para `rete`/`retx`/`SFC_CON`/`INISR`),
   conservar esos valores en RAM para la próxima captura física y poder distinguir H1 de H2.
4. Revisar el timeout de `fm1_lcd_wait`/DMA si se quiere cerrar el defecto de display (fuera del alcance de
   esta causa raíz).
5. Con los gates de target verdes, la release v3.6.32 se publica con `tools/ship.py` (versión, changelog,
   push, CI, paquete y sitio); los pendientes 2-4 siguen requiriendo documentación del SoC, presupuesto
   de registro o decisión sobre el timeout de LCD.
