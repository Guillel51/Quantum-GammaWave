# P0 v3.6.30 — FASE 3/5: correcciones de causas demostradas, contexto y captura

Fecha: 2027-01-01. Base: `main` en `b2a2c02e` (release v3.7.0). Evidencia de partida:
`docs/P0_V3630_FORENSICS.md` (Fase 1), `docs/P0_V3630_ROOT_CAUSE.md` (Fase 2),
`docs/FORENSICS_REPEATED_PC_0207330C.md` (captura repetida v3.6.31) y los ELF/MAP/DIS exactos de
v3.6.30 (`8a0b4bfb`), v3.6.31 (`d098a8cd`) y v3.7.0 (run `53059482017`).

Clases de evidencia: **[ELF/HOST]** lectura de ELF/MAP/DIS y tests de host; **[CI]** workflow de
AC791N/emulador/WASM; **[NO MEDIDO]** hardware FM-1. **La FM-1 no se flasheó ni se probó.**

## 1. Resultado ejecutivo

**La causa física del PC repetido `0x0207330C` no está demostrada.** Fase 2 no encontró una prueba de
por qué el debug unit rechazó el fetch en la entrada de `isr_timer5`; la captura v3.6.31 tampoco la
demuestra. Por eso esta fase **no** cambia el vector, las prioridades, las guardas, los plazos, los
presupuestos ni el watchdog, y **no** introduce clamps ni reinicios que oculten una dirección inválida.
Los dos caminos de las capturas (`lcd_sync`/`cv_begin` en v3.6.30 y `fm1_alnk0_irq` en v3.6.31)
convergen en la misma entrada de TIMER5, pero la causa del rechazo del fetch sigue siendo una prueba
para el próximo incidente.

Defectos **demostrados y corregidos** (cada uno con test permanente):

| # | Defecto | Estado |
|---|---|---|
| 1 | Render (`confirm_text`, `draw_layer`, `layer_song`, `layer_leds`, `layer_edit`) llamaba a `project_name`/`project_used` -> `proj_import(&proj_scratch)` durante `ui_draw`/`ui_leds`, violando el contrato v3.5.13. | Corregido en Fase 2; **verificado en Fase 3** por `tests/p0_v3630_sequence_test.py` y `tests/render_flash_test.py`. |
| 2 | `tests/render_flash_test.py` no veía funciones `__attribute__((noinline))`. | Corregido en Fase 2 (parser normaliza atributos, self-check). |
| 3 | Captura FULL perdía `SFC_CON` crudo, `rete/retx` y límites de guarda; `PV` mostraba una palabra vieja de `.noinit` como incidente actual. | Corregido en v3.7.0 (`fm1_fc_t` de 28 B, filas `SF/RX/RE/L0/L1`; `PV` documentado como viejo si la rama ambiental no corrió). |
| 4 | `cr_kind()` llamaba `INTERRUPT` a una excepción de CPU (`vec=1`) sin bits de causa, y la página no mostraba `INISR` (contexto de ISR interrumpido) aunque el registro lo guardaba. | **Corregido en Fase 3** (v3.7.1): `CR_K_CPU` -> `CPU EXCEPTION`; fila `C1` muestra `ISR` también con `cr_in_isr(c)`. |
| 5 | `fm1_lcd_wait` en timeout puede dejar una transferencia DMA en curso mientras `lcd_sync` pone `lcd_busy=0`. | **Documentado, no corregido**: afecta datos de display, no hay evidencia de que cause el rechazo de PC, y no se toca el driver sin documentación/medición del peor caso. |

No se añadió instrumentación `.noinit` nueva en Fase 3: la copia forense de 28 B ya está en el registro
de v3.7.0 y la captura sigue funcionando con XIP apagado/SFC ocupado porque el bloque RAM escribe antes
de cualquier llamada a XIP y el tail espera acotado.

## 2. Corrección de clasificación y diagnóstico (v3.7.1)

En `firmware/src/crash_info.h`:

- `cr_kind()` devuelve `CR_K_CPU` cuando `c->vec == 1u` y no hay bits de `EMU`/`DBG` que nombren stack,
  escritura, PC, bus o MMU. `cr_kind_name(CR_K_CPU)` devuelve `CPU EXCEPTION`.
- Una IRQ adjunta sin causa (`vec != 1`, por ejemplo `vec=24` o `vec=63`) sigue siendo `CR_K_IRQ` /
  `INTERRUPT`. Los bits de causa siguen teniendo prioridad: `STACK LIMIT`, `BAD WRITE (GUARD)`,
  `PC OUT OF RANGE`, `INVALID BUS ACCESS`, `MMU`; un guardado con `PC` y escritura a la vez conserva la
  precedencia actual y la fila cruda `EMU/DBG` sigue mostrando ambos bits.
- La fila `C1` de la página roja muestra `ISR` si el bit de audio empaquetado está puesto **o** si
  `FM1_CR_INISR` está puesto. Esto no añade filas ni campos nuevos; reutiliza el texto `" ISR"` ya
  existente y no toca `.noinit`.

Coste medido en AC791N (run `53073157803`, commit `5d92d381`):

| Módulo | Antes (v3.7.0) | Ahora (v3.7.1) | Tope | Libre |
|---|---:|---:|---:|---:|
| `graph (the pages)` | 120 040 | 120 058 | 120 064 | **6 B** |
| `core + unattributed` | 47 356 | 47 356 | 47 360 | 4 B |
| `ui (the rest)` | 133 326 | 133 326 | 133 376 | 50 B |

No se movió ningún cap, piso, reserva ni baseline. La sección gráfica queda con 6 B libres; una próxima
fila o texto en esa página requiere liberar espacio antes, no tocar el cap.

## 3. Endurecimiento de contextos (verificado, sin cambios especulativos)

- **Región de ejecución:** `isr_timer5` y `isr_alnk0` están en `.text` dentro de `PC_LIMIT0`; el bloque
  de fallo y su vector viven en `.ram_text.fault` dentro de `PC_LIMIT1`. No se abrieron ventanas ni se
  cambió `fm1_guard.h`.
- **ISR y contexto:** los wrappers `fm1_isr.S` guardan `{psr, rets, reti}` y `{r3-r0}`, llaman al cuerpo
  C, restauran, `csync` y `rti`. No se añadieron llamadas a ISR, no hay `malloc` en rutas de audio y no se
  cambiaron prioridades. `FM1_CR_INISR` se escribe en el bloque RAM con `ssp` dentro de la pila de
  supervisor antes de la magia; el primer fallo se conserva con `fm1_crash_take()` y `FM1_CR_NESTED`.
- **Retornos y pila:** `RETS 0x02000388` de v3.6.30 es el valor viejo de `lcd_sync+0x16`; la tarea estaba
  en el bucle de `cv_begin`, acotada por `CV_MAX=240*124=29760` y `cv_buf` termina dentro de `.pool`.
  `RETS 0x02013FE2` de v3.6.31 es el retorno de `call fm1_ticks` en `fm1_alnk0_irq+0x18`; sin ruta de
  retorno corrupta demostrada. El test de secuencia sigue verde.
- **Flash/XIP:** `fl_enter`/`fl_exit` son los únicos que escriben `SFC_CON`; las entradas `fl_*`, `st_*`,
  `ota_jedec` y `persist_boot` enmascaran IRQ y restauran marcas. `xip_off_test.py`, `isr_flash_test.py`,
  `irq_guard_test.py` e `irq_pairs_test.py` verdes en host; el build AC791N verifica el presupuesto.
- **Multicore/DMA/mailbox:** core 1 conserva su pila y su protocolo de mailbox; el fallo de core 1 se
  contabiliza en `C1` y no se confunde con una excepción de core 0. No se encontró una ruta nueva que
  comparta memoria sin ownership ni una carrera demostrada en el código revisado.
- **Capas de render:** `render_flash_test.py` y `p0_v3630_sequence_test.py` confirman que
  `ui_draw`/`ui_leds` no alcanzan flash ni `proj_scratch`, y que la caché del banco sigue en su sitio.

## 4. Matriz de captura de excepciones (lo que el registro actual sí distingue)

| Situación | Cómo se distingue | Límite conocido |
|---|---|---|
| CPU exception | `vec=1`, `VEC 00000001 CPU EXCEPTION`; con bits de causa, `CAUSE` nombra el tipo; sin bits, `CAUSE CPU EXCEPTION` (nuevo v3.7.1) | El registro no guarda el PC exacto del fetch rechazado del debug unit; el PC es el del marco. |
| PC fuera de rango | `DBG` bit 12 (core 0) / bit 10 (core 1), `CAUSE PC OUT OF RANGE`; `PC ... XIP*` si bit 23 | No distingue SFC ocupado vs SFC apagado; para eso está `SF` crudo en página 2. |
| Write violation | `DBG` bit 13 (core 0) / bit 11 (core 1), `CAUSE BAD WRITE (GUARD)` | Igual que arriba: `DBG` crudo en fila `EMU DBG`. |
| Stack violation | `EMU` bit 3, `CAUSE STACK LIMIT`; `SP!`/`SP^` según `usp`; `STK` con uso de pila de supervisor | `STK` es la pila de supervisor, no la de usuario; `STK` alto no prueba overflow por sí solo. |
| Watchdog / hang | `vec=0xFFFFFFFF`, `NO VECTOR`, `CAUSE WATCHDOG` (o riel), `LOOP/AUD+`, `cr_stop_class()`/`cr_family()` | Reset que inició la corrida vs incidente actual están separados en `ID ... <reset>`; no confundir con el fallo. |
| ISR | `FM1_CR_INISR` guardado en `.noinit`; ahora `ISR` en fila `C1`; `SP^` si `usp` está en pila de supervisor; `AUD`/`PK` y bit `in_audio` | `INISR` no tiene fila propia; comparte `ISR` con el bit de audio. |
| Main loop vs ISR de audio | `stage` (`INPUT/SAVE/SONG/DRAW/FLASH/WAIT/STALL`), `PAGE`, `GR`, `PK`, `AUD`, `ISR` | El orden temporal de `etm[0..3]` no está documentado. |
| XIP/flash | `nested & FM1_CR_INFLASH` -> `/XIP` en fila `ID`; `SF` crudo (`0x00000000` = XIP off; bit 31 = busy) en página 2; `L0/L1` = `PC_LIMIT0` | `PC_LIMIT1` no se copia (cap de `core + unattributed`); no hay registro del PC de fetch rechazado. |
| Fallo multicore | `core`, contador `C1`, bits de core 1 en `DBG`; `fm1_core1_fault_c` sostiene core 1 y core 0 sigue | No hay vector separado en el registro para core 1; se cuenta en `C1`. |

La copia forense de 28 B en `.noinit` (`sfc, rete, retx, lim0l, lim0h, count, magic`) se escribe en el
tail antes de pisar `icfg`/`etm`, con `magic` al final y `count` pareado al registro. En PART no se
actualiza; PART ya conserva `icfg` crudo, `etm[1..2]` y el centinela `STKT`. El formato de 96 B y las
herramientas `tools/fm1_crash.py`/`fm1_tr.py` no cambian.

## 5. Tests de regresión

Ejecutados en este host **[HOST]**:

- `tests/crash_part_ctx_source_test.py`: contrato de PART/FULL, copia de 28 B, filas `SF/RX/RE/L0/L1`,
  `CR_K_CPU` para `vec=1`, y `ISR` por `cr_in_isr(c)`.
- `tests/crash_record_test.c`: `vec=1` sin bits -> `CPU EXCEPTION`; `vec=24` -> `INTERRUPT`; resto de
  clases y precedencias (`STACK`, `WRITE`, `PC`, `BUS`, `MMU`, `HANG`, `NONE`).
- `tests/crash_report_test.c`: `CR_K_CPU`/`cr_kind_name`, `REC` de núcleo 0/1, nombres y tablas.
- `tests/crash_stability_test.py`: filas 7..12, ancho, captura, flags, WDT, sin autocopia.
- `tests/render_flash_test.py` y `tests/p0_v3630_sequence_test.py`: defecto #1 de Fase 2 sin regresión.
- `tests/xip_gate.py` con el ELF del run `53073157803` y `tests/xip_snapshot.json` rebasado.

Contextos pedidos y cobertura existente en la suite host (CI): `ui_test`/`ui_render` (pantallas,
cambios de página, motores, FX, carga de presets, audio activo/detenido, 5 pistas, 12 voces, DRUM-X,
secuenciador), `mc_*` (multicore/mailbox), `audio_sup`, `flash_window`, `irq_guard`/`irq_pairs`
(interrupciones anidadas y máscaras), `crash_v3617_*` (recuperación), ASan/UBSan y fuzz de proyecto.
No se debilitó ninguna aserción anterior; los cambios de expectativa son la corrección del nombre de
`vec=1` y el nuevo contrato de `ISR` en la página.

## 6. Recursos antes/después (AC791N)

| Recurso | v3.7.0 (run 53059482017) | v3.7.1 (run 53073157803) | Diferencia |
|---|---:|---:|---:|
| XIP imagen | 580 296 B | 580 308 B | +12 B |
| XIP libre | 4 010 B | 3 998 B | −12 B |
| `.text` | 577 396 B | 577 412 B | +16 B |
| RAM `.data+.bss` | 86 752 B (11 552 libre) | 86 752 B (11 552 libre) | 0 |
| POOL libre | 12 492 B | 12 492 B | 0 |
| LOWBUF libre | 6 436 B | 6 436 B | 0 |
| NOINIT | 11 840 B (3 856 libre) | 11 840 B (3 856 libre) | 0 |
| RAMTEXT (+ reach) | 3 904 B (reach 8 336) | 3 904 B (reach 8 320) | reach −16 B |
| `graph (the pages)` | 120 040 / 120 064 | 120 058 / 120 064 | +18 B, 6 libres |
| `core + unattributed` | 47 356 / 47 360 | 47 356 / 47 360 | 0 |

Pisos y caps sin tocar: XIP sobre piso 2 304 B (98 B bajo el ideal 4 096 B, aceptado con motivo en
`tests/xip_snapshot.json`), RAM sobre 4 096 B, POOL sobre 8 192 B, LOWBUF sobre 1 024 B, `core` con
4 B libres, `graph (the pages)` con 6 B libres. Stacks: usuario 14 080 B, excepción 7 936 B, core 1
7 180 B dentro de POOL.

## 7. Riesgos restantes y decisión

1. **Causa física no demostrada:** no se declara eliminado el PC repetido. El próximo incidente debe
   capturar `SF/RX/RE/L0/L1` y compararse contra el ELF exacto de su build.
2. **Timeout de LCD/DMA:** `fm1_lcd_wait` puede dejar DMA en curso tras un timeout; afecta display, no
   hay evidencia de conexión con el fetch de PC y se mantiene documentado para una medición física.
3. **Tamaño de página gráfica:** `graph (the pages)` queda con 6 B; no hay margen para nuevos textos sin
   liberar antes.
4. **`PV`:** en un arranque no ambiental (p. ej. POWER-ON) la fila `PV` puede mostrar una palabra vieja
   de `.noinit`; se documenta como no actual, no se usa como prueba.
5. **Validación física [NO MEDIDO]:** no se flasheó la FM-1; ninguna afirmación de hardware está medida.

**Release:** patch `v3.7.1` (misma línea 3.7.x, sin abrir línea nueva). El commit de recuperación es
este documento más el snapshot XIP del build `53073157803`; la release se publica solo con host, AC791N,
emulador, WASM, coherencia y tag/publish verdes.
