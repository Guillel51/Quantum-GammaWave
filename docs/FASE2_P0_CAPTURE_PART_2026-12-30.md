# FASE 2/3 P0 — Captura PART sin perder diagnóstico (v3.6.17 → v3.6.19)

Continuación de `docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md` (Fase 1, commit `cd59f526`) y de sus artefactos en
`artifacts/forensics/v3.6.17/`. Este documento no repite la auditoría forense: trabaja sobre lo que la Fase 1
demostró y dice con claridad lo que sigue sin demostrar.

Clases de evidencia usadas aquí: **[HOST]** = compilado/ejecutado en este PC con clang; **[ELF AC791N]** = símbolos,
secciones o mapa del build de destino; **[CÓDIGO]** = lectura de fuente y del desensamblado del ELF exacto;
**[NO MEDIDO]** = necesita la unidad FM-1.

## 1. Lo que la Fase 1 demostró y esta fase corrige

El registro físico de v3.6.17 era `PART` (centinela `etm[3] = 0x53544B54` intacto, sin `FULL`). La causa de que no
llegara a `FULL` está en el código y en el propio registro:

| # | defecto demostrado | evidencia | corrección |
|---|---|---|---|
| D1 | El bloque RAM solo llama al tail si `(int32_t)SFC_CON > 0`. Con XIP **encendido** y el bit 31 (SFC ocupado: recarga de línea de caché o la parte ocupada tras la propia búsqueda rechazada) el tail se salta y la captura queda `PART` sin `/XIP`. | Registro sin `/XIP` y sin `FULL`; `fm1_irq.h` `if ((int32_t)FM1_SFC_CON_R > 0) fm1_fault_tail(f);` | Espera acotada (20 000 vueltas) a que el bit 31 se limpie, y después **el mismo test** de siempre. Un SFC que no se libera sigue dando `PART` (no se cambia el presupuesto ni la condición). |
| D2 | La página y la herramienta no podían distinguir "tail saltado por XIP apagado" de "tail saltado por SFC ocupado": `icfg` solo lo escribía el tail. | `icfg = 0xE24F009B` en el registro = palabra del run anterior | El bloque RAM escribe `icfg = FM1_SFC_CON_R` (crudo) antes de la decisión; el tail lo sobreescribe con `fm1_dbg_pack()` como su primer store. En `PART`: `0` = XIP apagado (con `/XIP`), bit 31 = SFC ocupado, positivo = XIP encendido y ocioso. |
| D3 | El marco de excepción guarda `rete` (`f[17]`) y `retx` (`f[18]`) y `fm1_fault_c` los descartaba; por eso H1/H2 (¿el PC rechazado era `0x02871310` o el de la ISR?) no se puede decidir. | `fm1_vec.S`: `[--sp] = {sp, ssp, usp, icfg, psr, rets, retx, rete, reti}` | Bloque RAM: `etm[1] = f[17]` (rete), `etm[2] = f[18]` (retx). En `FULL` el tail sobrescribe los cuatro `etm` con la traza, como siempre. Formato de 96 B intacto. |
| D4 | La página decía `CORE 0` pero no podía decir si la excepción interrumpió una ISR: `USP`/`USP_SUP` son del tail y clasifican `usp`, que una ISR deja en la pila de la tarea interrumpida. | `RETS = 0x0201407A` (dentro de `fm1_alnk0_irq`) y `usp = 0x01C799DC` (pila de usuario) en el registro | Bit 7 (`0x80`) de `nested`, el último que estaba libre: `FM1_CR_INISR`, calculado en RAM desde `ssp` (`f[23]`): `ssp < _sstack_top` ⇒ había un marco de ISR vivo. Se escribe antes del `magic` y el tail lo conserva. |
| D5 | En una captura `PART` la página presentaba como actuales campos que solo escribe el tail (`STK`, `ENG`, `AUD`, `GR`, `C1`, `PK`, `stage`, `PAGE`, y las cuatro `TR`). | `STK 1008568733`, `ENG 11 AUD 79`, `GR 22 H 51 L 2`, `TR E92B6792/8118E040` en la foto: palabras del run anterior | **Página sin tocar en esta fase** (abajo, §2.1): el módulo `graph (the pages)` tenía 12 B libres y §9 condiciona la mejora de UI a no comprometerlo. `tools/fm1_crash.py` dice ahora, en cada registro `PART`, qué palabras son de este incidente y cuáles no; la página sigue marcando `PART`. |

Lo que **no** se hace: desactivar guards, ampliar ventanas, tocar prioridades de IRQ, mover trabajo de audio, ocultar
`PART`, limpiar registros ni tocar el watchdog.

## 2. Cambios

| archivo | cambio |
|---|---|
| `firmware/hal/fm1_crash.h` | `#define FM1_CR_INISR 0x80u`; `fm1_crash_t` sin cambios (96 B, `_Static_assert` intacto). |
| `firmware/hal/fm1_irq.h` | Bloque RAM: `INISR` desde `f[23]`; `etm[1] = f[17]`, `etm[2] = f[18]`, `etm[3] = 0x53544B54` en **toda** captura (revisión: antes el centinela estaba dentro del test de `usp`, ver §8); `icfg = FM1_SFC_CON_R`; espera acotada al bit 31; test y tail como antes. Tail: conserva `INISR` al reescribir `nested` (`fm1_cr_marks | (nested & INISR)`), porque los marks no lo llevan y una ISR no-audio (TIMER5) con `in_audio=0` no tenía palabra de contexto en `FULL`. |
| `firmware/src/crash_info.h` | `cr_in_isr(c)` (lector de `INISR` para la herramienta y los tests; sin uso en la página ⇒ 0 B en la imagen). |
| `tools/fm1_crash.py` | `layout_warning` describe el `PART` como captura real del bloque RAM (y qué palabras son de este incidente), y con el centinela `STKT` distingue un `PART` de v3.6.19+ (`etm[1]=rete`, `etm[2]=retx`, `etm[3]=STKT`, `etm[0]=*(usp)` si `usp` está en la pila de usuario, `icfg`=SFC crudo, contexto ISR/tarea por `INISR`) de un `PART` viejo o roto (sin `STKT`: palabras del run anterior). `explain()` de un FAULT `PART` dice el contexto. |
| `tests/crash_part_ctx_test.c` | nuevo: decodificación del registro nuevo, contexto ISR/tarea por `ssp`, `rete/retx`, centinela en toda captura, `SFC_CON` crudo, registro v3.6.17 viejo sin el bit, la regla del tail (conserva `INISR`), y **segundo fault en cada uno de los 18 stores del bloque RAM** (el guard conserva el primero, nunca lee `FULL`, el flag `2ND` se ORa; un `FULL` sigue `FULL`). 11 checks. |
| `tests/crash_part_ctx_source_test.py` | nuevo: contrato de orden en las fuentes (INISR antes del magic; `etm[1]/etm[2]`/centinela; `icfg` antes de la espera acotada y de la condición del tail; el bloque RAM no llama a nada más; la página no nombra `INISR`). 8 checks; las comprobaciones de la herramienta son de comportamiento en `tests/crash_tool_layout_test.py`. |
| `tests/run_tests.sh` | entradas de los dos tests nuevos. |

`fm1_fault_c` sigue siendo RAM pura hasta el tail: ningún call nuevo, ningún byte de `.bss`/`.data`/`.noinit` nuevo.

### 2.1 La página del crash no se toca (medido dos veces en el ELF de destino)

§9 pide la mini mejora de UI "solamente si no compromete la memoria ni el módulo de páginas". Se intentó dos
veces y el build de destino midió el coste:

- primera forma (filas `--` con su propio texto y página 2 con `RE/RX/RAW`): `crash_show` +200 B, `fm1_crash_flag_text`
  +14 B, `cr_full` sacado de línea +16 B → `graph (the pages)` 120282 / 120064 (**-218**) y el alcance RAMTEXT 8116
  < 8192;
- segunda forma (un tipo `CR_NA` en el `af()` que las filas ya usan, y una tabla de etiquetas de 4 palabras en página 2):
  `crash_show` +144 B, `af` +10 B, `cr_full` +16 B, `cr_in_isr` +16 B → `graph (the pages)` 120206 / 120064 (**-142**),
  `core + unattributed` 47374 / 47360 (**-14**), alcance 8160.

El módulo tiene 12 B libres y todo su código es vivo (docs/OPTIMIZATION_XIP_PHASE3.md); mover el exceso a otro módulo
sería mejorar una ventana a costa de otra. Se revirtió `ui_dxb_crash.c` a su estado de v3.6.18 (`git checkout
cd59f526 -- firmware/src/ui_dxb_crash.c`): la página sigue marcando `PART`, `NO VECTOR`, `?` y el `ISR` de `in_audio`,
y los campos `PART` que no son de este incidente quedan nombrados en `tools/fm1_crash.py` y en este documento.
`tests/crash_part_ctx_source_test.py` sostiene que la página no menciona `INISR` ni `cr_in_isr`.

## 3. Causa raíz del `PC OUT OF RANGE`: lo que sigue sin demostrarse

**No se declara causa raíz del fetch rechazado.** La Fase 1 dejó dos lecturas vivas y ninguna se puede cerrar con el
registro v3.6.17:

- **H1**: la excepción llegó dentro de la ISR de audio (`rets = 0x0201407A` vivo en `[0x0201407A, 0x020140EA)` o en
  `fm1_ticks`); el PC rechazado estaría en `f[17]/f[18]`.
- **H2**: la excepción llegó en la tarea en `graph_slicer+0x128` y `rets` quedó con el valor de la ISR.

Lo único que este cambio hace sobre eso es que **el próximo registro lo decide**: `nested.INISR` dice el contexto
(`ssp`), `RE`/`RX` dan los dos registros que el marco ya guardaba y el registro descartaba, `RAW` dice si el SFC
estaba ocupado, y la espera acotada hace que un SFC ocupado momentáneo ya no convierta la captura en `PART`.
`FULL` sigue siendo la única marca de captura completa. Ningún camino de ejecución se ha "arreglado" a ciegas: no hay
evidencia de que el productor de la dirección rechazada sea un salto indirecto, una tabla, un índice ni un retorno, y
no se aplica clamp al PC ni se sustituye ningún retorno.

## 4. Auditoría pedida (§3, §4, §6): estado

- **ISR de audio** (`fm1_audio_sup.h`, `audio.c`, `fm1_audio.h`, `fm1_irq.h`, `fm1_vec.S`, `fm1_multicore.h`,
  `fm1_flash.h`, `fm1_guard.h`): el camino de la Fase 1 §5 se releyó contra el ELF exacto: prólogo/epílogo guardan y
  restauran `{psr, rets, reti}` y `{r15-r4}`; `fm1_alnk0_irq` no tiene saltos indirectos; sus llamadas a XIP exigen
  XIP encendido y las ventanas de flash las abren con `irq_save`/`irq_restore` (tests HOST `xip_off_test.py`,
  `irq_priority_test.py`, `irq_depth_boot_test.py`, `flash_marks_test.py`, `render_flash_test.py` verdes en la
  campaña; límites de IRQ: TIMER5 puede anidar en ALNK0, ALNK0 no en sí misma). No se ha cambiado ninguna prioridad,
  ni movido trabajo de audio, ni tocado las ventanas.
- **Guards** (`fm1_guard.h`): ventana PC core 0 `[0x02000120, _etext]` (todo `.text`), ventana PC RAM
  `[_rt_start, _hot_end - 1]`; durante el arranque de core 1 la ventana PC se abre con `fm1_guard_pc_open()` **antes**
  de soltar core 1 y se vuelve a cerrar con `fm1_guard_enable(FM1_GUARD_PC)` después del handshake (`fm1_mc_start`,
  `fm1_multicore.h`); límites de escritura de las bandas de pila y del top de RAM como estaban. Sin cambios.
  `tests/crash_v3617_symbols_test.py` comprueba contra el ELF de v3.6.17 las dos ventanas PC: XIP `[0x02000120, _etext)`
  (contiene el código XIP del informe) y RAM `[_rt_start, _hot_end - 1]` (contiene el bloque de fallo y el código de
  core 1, con `_rt_end == _c1t_start` y `_c1t_end == _hot_end`), que la ventana RAM no pisa XIP ni la pila de
  supervisor, y que `fm1_guard_pc_open()` (los dos límites a 0..0xFFFFFFFF) corre antes de soltar core 1 y
  `fm1_guard_enable(FM1_GUARD_PC)` después del handshake y antes del selftest (`fm1_multicore.h`).
- **Memoria** (§9): no hay evidencia nueva que conecte DRUM-X, voces, FX, proyectos o DMA con esta excepción; los
  tests de esas áreas no cambian. Riesgo abierto y declarado, no cerrado.

## 5. Tests y resultados

- `crash_part_ctx` [HOST]: 11 checks, verdes (decodificación, `ssp`, `rete/retx`, centinela incondicional, `SFC_CON`
  crudo, registro antiguo, tail conserva `INISR`, segundo fault en los 18 stores, `FULL` conservado).
- `crash_part_ctx_source_test.py` [HOST]: 8 checks, verdes.
- `crash_tool_layout_test.py` [HOST]: 4 checks nuevos de `PART` (con/sin `STKT`, con/sin `INISR`), verdes.
- Sin regresiones [HOST]: `crash_report`, `crash_record`, `crash_part`, `crash_v3617`, `crash_boot_states`,
  `crash_trace`, `crash_copy`, `crash_reset`, `crash_stability_test.py`, `crash_tool_layout_test.py`,
  `crash_family_page_test.py`, `fm1_crash_tool_test.py`, `crash_v3617_symbols_test.py` (verdes) y la suite completa
  `NO_PACKAGE=1 tests/run_tests.sh` (salida abajo).

## 6. Recursos (build AC791N del commit `b3d1b0f6`, run `52674532625`, artefacto `ac791n-b3d1b0f6`)

Comparado con el build de `cd59f526` (run `52661801812`): [ELF AC791N], estático.

| ventana | cd59f526 | b3d1b0f6 | cambio | estado |
|---|---|---|---|---|
| XIP (app area) | 581340 / 584306 | 581412 / 584306 | +72 | ok (2894 libres, reserva 2304) |
| RAMTEXT (+ reach) | 3848, reach 8352 | 3904, reach 8344 | +56, -8 | ok (reach ≥ 8192) |
| `.data+.bss` | 88648 / 98304 | 88648 / 98304 | 0 | ok |
| LOWBUF | 26840 / 32768 | 26840 / 32768 | 0 | ok |
| POOL | 308300 / 320512 | 308300 / 320512 | 0 | ok |
| NOINIT | 11812 / 15696 | 11812 / 15696 | 0 | ok |
| stacks user / exception | 14080 / 7936 | 14080 / 7936 | 0 | ok |
| `graph (the pages)` | 120052 / 120064 | 120052 / 120064 | 0 | ok (+12) |
| `core + unattributed` | 47336 / 47360 | 47342 / 47360 | +6 (`fm1_fault_tail`) | ok (+18) |
| resto de módulos | — | — | 0 | ok |
| CPU por bloque | host: min 286, media 1056, máx 1574 | igual | 0 | [HOST x86] |

El +56 B de RAMTEXT es `fm1_fault_c` (0xEE → 0x126): el registro `INISR` y los dos stores `rete/retx`, la
instantánea `SFC_CON` y la espera acotada. Ningún campo de diagnóstico se eliminó; el formato sigue en 96 B.

El ELF AC791N de `7e943f18` (mismo firmware que `b3d1b0f6` más el centinela incondicional, que no cambió tamaños) da
las mismas cifras; el diff de símbolos contra la instantánea anterior es `.ram_text +56` (`fm1_fault_c` 238 → 294),
`.boot_blob +56` (su copia empaquetada), `fm1_fault_tail +6` y `.text 578500 → 578516 (+16)`; imagen 581 412 B,
2 894 libres (590 sobre el piso de 2 304, 1 202 bajo la banda ideal que ya estaba corta). `tests/xip_snapshot.json`
se re-basó desde ese ELF con el motivo escrito (`accepted_below_ideal`): `host tests` de `a85d3608` estaba en rojo
precisamente en `xip_gate` (`.ram_text grew +56 B`, `.text grew +16 B`) y por eso `release package` no publicó
v3.6.19; la instantánea se había quedado en v3.6.18.

Estado CI de `7e943f18`: `target build` verde. `host tests`, `release package`, tag y release v3.6.19 se cierran con
el commit de la instantánea (ver §8).

## 7. Riesgos abiertos

1. La causa del fetch rechazado en v3.6.17 sigue **sin demostrar**; este cambio solo garantiza que el próximo
   registro la nombre (contexto, `rete`/`retx`, `SFC_CON`).
2. La espera acotada de 20 000 vueltas es una cota nueva del manejador ante un SFC atascado; si el SFC no se libera,
   el comportamiento es el anterior (PART + petición de reset).
3. Los registros `PART` antiguos (v3.6.17/v3.6.18) no llevan `INISR`, ni `rete/retx` en `etm[1..2]`, ni `SFC_CON`
   en `icfg`.
   **(FASE 3/3, 2026-12-30)** El centinela `STKT` es más débil de lo que decía esta frase: v3.6.17/v3.6.18 lo
   escribían cuando `usp` estaba dentro de la pila de usuario (estaba dentro del test de `usp`), y la captura real
   de v3.6.17 lo llevaba. Un `PART` con `STKT` e `INISR=0` es por tanto ambiguo: tarea de v3.6.19+ **o** un `PART`
   viejo con `usp` en ventana cuyos `etm[1]/etm[2]/icfg` son de la corrida anterior. `INISR=1` sí prueba v3.6.19+
   (el bit no existía antes). `tools/fm1_crash.py` y `tools/fm1_tr.py` ahora lo advierten; el protocolo de Fase 3
   pide confirmar la versión de la unidad (0x15) antes de leer RE/RX de un `PART` con `INISR=0`. La página no se tocó (sigue mostrando esos campos tal cual); la herramienta los
   reconoce por la ausencia de `STKT` y no los presenta como de este incidente. Un `PART` de v3.6.19+ siempre lleva
   `STKT`; `etm[0]` solo es de este incidente si `usp` estaba dentro de la pila de usuario.
4. Sin unidad FM-1: nada de esto está medido en el AC791N (clase [NO MEDIDO]); la validación física es la Fase 3.
5. La espera acotada de 20 000 vueltas no tiene una cota de tiempo medida en el AC791N ([NO MEDIDO]): mantiene el
   CPU con interrupciones enmascaradas mientras el SFC siga ocupado; el orden de magnitud esperable es de unos 0,1 a
   1 ms, pero no se midió. Si core 1 sigue ejecutando desde XIP durante la excepción de core 0, su recarga de línea
   puede volver a poner el bit 31 entre la espera y el test; en ese caso la captura queda `PART` con el SFC crudo
   y el pedido de reset, como antes.
6. Ni la página ni la consola muestran todavía el bit `INISR`: el contexto ISR/tarea de un `PART` solo lo dice
   `tools/fm1_crash.py` (y el bit crudo `nested & 0x80`). La página tiene 12 B libres y no se tocó (§2.1).

## 8. Revisión con ojos nuevos y cierre (2026-12-30)

Revisión del cambio de esta fase sobre `7e943f18` (más el commit de la instantánea de XIP): qué se encontró, qué se
simplificó y qué falta antes de cerrar.

**Encontrado y corregido**

- **El centinela `STKT` estaba dentro del test de `usp`.** Una captura con `usp` fuera de la pila de usuario no llevaba
  `STKT` y sus `etm[1..3]` no se distinguían de la traza del run anterior. Ahora `etm[3] = 0x53544B54` se escribe en
  toda captura del bloque RAM; solo la carga de `etm[0]` queda dentro del test. No cambió el tamaño del ELF.
- **La herramienta no leía `INISR` ni distinguía un `PART` viejo.** `tools/fm1_crash.py` ahora usa `STKT` como marca
  de build: con `STKT` dice contexto (ISR/tarea), `rete/retx` e `icfg` crudo; sin `STKT` avisa que es un `PART` de
  un build anterior o roto y que `etm`/`icfg` son del run anterior. `cr_in_isr()` en `crash_info.h` sigue siendo solo
  para tests (0 B en la imagen); la herramienta decodifica el bit en Python (`CR_INISR = 0x80`).
- **`host tests` de `a85d3608` estaba en rojo** en `xip_gate` (`.ram_text +56 B`, `.text +16 B`): la fase subió
  `.ram_text`/`.boot_blob`/`.text` y no re-basó `tests/xip_snapshot.json`, así que `release package` no publicó
  v3.6.19. La instantánea se escribió desde el ELF AC791N de `7e943f18` con `tools/xip_audit.py --save` y el motivo
  en `accepted_below_ideal`.
- **Solapamientos en los tests nuevos:** `crash_part_ctx_source_test.py` tenía 18 checks, varios duplicados de
  `crash_stability_test.py` (`FULL` último store, `" PART"` en la página, orden de la llamada al tail) o ya garantizados
  por el compilador (`_Static_assert` de 96 B) o por el test C (`cr_in_isr`); las comprobaciones de texto de la
  herramienta pasaron a ser de comportamiento (`crash_tool_layout_test.py`). Quedó en 8 checks. El test C tenía
  checks tautológicos (`(int32_t)icfg < 0` tras igualdad, marcas en cero con `marks = 0`), duplicaba el primer check y
  reimplementaba las constantes de las pilas a mano; quedó en 11 checks, con las ventanas de `app.ld` en macros
  (su igualdad con `fm1_irq.h` la sostiene `crash_stability_test.py`) y con la regla del tail ejercitada.

**Lo que falta antes de dar la fase por cerrada**

1. CI de este commit: `host tests` verde (con la instantánea nueva), `release package` verde, tag `v3.6.19`,
   GitHub Release publicado y `site_check.py`/`coherence_check.py` nombrando v3.6.19.
2. Fase 3 en la unidad FM-1 ([NO MEDIDO]): confirmar que una excepción con SFC ocupado en un instante ya no queda
   `PART`, y que el primer registro `PART`/`FULL` nuevo trae `STKT`, `INISR`, `rete/retx` y `SFC_CON` crudo.
3. La causa raíz del fetch rechazado de v3.6.17 sigue sin demostrar (H1/H2, §3). Nada de esta fase la afirma.
4. Riesgos abiertos 5 y 6 de arriba (cota de tiempo de la espera, `INISR` sin mostrar en página/consola).

## 9. Rutas de memoria: revisión con tests existentes (2026-12-30)

Pedido: revisar con tests existentes las rutas de memoria de DRUM-X, voces, FX, proyectos y DMA **sin asumir** que
causan la excepción de v3.6.17. Todos los resultados de esta tabla son **[HOST]**: compilan y corren en este PC con
clang y el código fuente; ninguno lee la unidad. Ninguno cambia esos subsistemas y ninguno demuestra la causa de la
excepción: miran límites de buffers, presupuestos de voces/pool, ventanas de memoria y comportamiento bajo
simulación, que es lo que ya cubrían.

| área | test existente | resultado [HOST] |
|---|---|---|
| DRUM-X | `tests/drumx_test.c` | verde (`drumx: all checks ok`) |
| voces | `poly_voices_test`, `poly_stress_test`, `poly_five_test`, `voice_steal_test`, `voice_defer_test` | verdes |
| voces/FX/memoria bajo churn | `tests/churn_test.c 150` con ASan+UBSan | verde (150 iteraciones, 65 cambios de motor) |
| FX | `dly_echo_test`, `reverb_test`, `fx_meter_test` | verdes |
| proyectos | `project_test`, `backup_test`, `proj_cache_sim_test` | verdes |
| DMA / bloque de audio | `audio_test` (DMA simulado), `audio_sup_test` (DMA congelado, 55 628 checks) | verdes |
| ventanas de memoria/proyecto en render | `render_flash_test.py` | verde (ni el render ni `ui_leds` alcanzan flash ni `proj_scratch`) |
| mapa y layout de memoria | `memory_layout_test.py`, `memmap_test.py` | verdes (`memmap: 38 checks`) |
| espera y ventanas de flash / ISR | `flash_wait_bound_test.py`, `flash_marks_test.py`, `isr_flash_test.py` | verdes |
| mapa de memoria desde el ELF | `memory_map_test.py` | **salteado en este host** (pide el `objdump` del toolchain JieLi, `JIELI_TOOLCHAIN`); en CI (`host tests` de `14626f48`) corrió verde |

Lectura: estas pruebas dicen que, en el host, los buffers y contadores de esas rutas respetan sus límites y que el
camino de render no toca flash ni el scratch de proyectos. No dicen que DRUM-X, voces, FX, proyectos o DMA no
puedan participar en la excepción de v3.6.17: no hay registro de la unidad que los relacione (el `PART` no trae
stage, page ni gx de ese incidente) ni medición física en la unidad. La causa raíz sigue abierta (H1/H2, §3).
