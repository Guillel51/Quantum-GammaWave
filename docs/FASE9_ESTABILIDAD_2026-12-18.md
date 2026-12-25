# FASE 9/10 — Estabilidad profunda y eliminación de crasheos (2026-12-18)

Alcance: auditoría del diagnóstico, memoria, audio y pruebas de estrés. Clases de evidencia: lectura de fuente,
compilación y pruebas HOST x86 (Windows/llvm-mingw) y ELF AC791N de CI. No se probó ninguna unidad física FM-1 y
no se reprodujo un fallo aleatorio en la unidad.

## 1. Inventario de mecanismos existentes

| Mecanismo | Archivo | Qué hace | Qué faltaba / hallazgo |
|---|---|---|---|
| Vector fatal y marco | `hal/fm1_vec.S`, `hal/fm1_irq.h` | 128 stubs, guarda r0..r15, PSR/ICFG/SP/RETS/ETM y llama `fm1_fault_c` | Un fallo dentro del reporte caía al cuerpo normal y sobrescribía el primer registro. Corregido. |
| Registro de fallo | `hal/fm1_crash.h`, `.noinit` | `fm1_crash_t` (92 B entonces; hoy 96 B, ver MASTER §27), magic, count, vec/pc/rets/emu/dbg/sp/psr/icfg, uptime, etm, core, nested, stk_used, stage/page/home, reset | `.noinit` está exacto (15 696/15 696 B): no se añaden campos. Se reutiliza `icfg` como palabra empaquetada de diagnóstico. |
| Decodificador | `src/crash_info.h` | Nombres de causa, vector, reset, región de PC, id de incidente, eventos | Se añadió `cr_pack()` y lectores `cr_ic_*`: motor, fallos del núcleo 1, watchdog, mitades de audio perdidas, pico de carga y `in_audio`. |
| Pantalla roja | `src/main.c` | `crash_page()`, título `CRASH <versión>`, 4,5 s y reset | Se añadió una fila `STK / ENG / AUD`; el registro WDT ahora guarda `stk_used` y `wdt_con`. |
| Registro WDT | `src/main.c` | Al arrancar tras WDT escribe un registro `vec=0xFFFFFFFF` con etapa/página/home/frames | Faltaban `stk_used` y diagnóstico de watchdog; añadidos. |
| Guardas de hardware | `hal/fm1_guard.h` | Límite de pila EMU, límites de escritura, bus inválido, límite de PC | Correctas; sin cambios. |
| Pila y marca de agua | `hal/fm1_stack.h` | Pinta las pilas con `0xA5A5A5A5` y reporta uso máximo | La pila de usuario nunca se pintaba: `sp` de `fm1_cstart` cae en la pila de supervisor. Corregido. |
| Watchdog | `hal/fm1_sys.h` | WDT 0x0D (~3 s) siempre armado; `fm1_wdt_feed()` en bucle principal, consola, editor, OTA | Correcto; no se detiene nunca. |
| Breadcrumbs | `src/core.h`, `audio.c`, `ui.c`, `seq.c`, `voice.c`, `fx.c` | Anillo de 8 eventos (BOT/PST/ENG/FX/SCR/VOI/MID/PAT/TRA/SAV/DRM/MEN) con copia `.noinit` | Correcto; sobrevive al reset y la consola lo imprime. |
| Bootguard | `src/main.c` | 2 arranques fallidos seguidos -> UBOOT; fallo contado en primeros 30 s | Correcto; sin cambios. |
| Consola | `src/console.c` | `crash`, `status`, `inp`, `mem`, `stack`, `load` | Sigue leyendo el registro y el anillo; no se añadió XIP. |
| Audio ISR | `src/audio.c`, `voice.c` | Voces compartidas 12, shed de voz, diagnóstico de carga | Revisado: voice stealing y liberación no mostraron una causa nueva; cubierto por churn/poly/stress existentes. |

## 2. Causas corregidas

### 2.1 Fallo dentro del reporte (`in_fault` sobrescribía el primer fallo)
- **Causa**: `fm1_fault_c()` hacía `if (in_fault++) { ... *(volatile uint32_t *)0x10000u |= 1u << 4; }` y
  seguía ejecutando el cuerpo: incrementaba `count`, reescribía `vec/pc/...` y llamaba a `fm1_fault()` otra vez.
  El primer registro ya estaba en `fm1_crash_log[0]`, pero el segundo lo sobrescribía y el fallo se perdía.
- **Evidencia**: lectura de `hal/fm1_irq.h`; el contrato nuevo falla si el bloque vuelve a escribir `fm1_crash.magic`
  o si no termina en reset + bucle.
- **Corrección**: conservar el registro original, marcar `nested = 1`, pedir el reset de núcleo (`PWR_CON` bit 4)
  y detenerse en `for (;;)`. El siguiente arranque conserva `nested=1` y el primer registro.
- **Prueba**: `tests/crash_stability_test.py` (bloque y reset), `tests/crash_report_test.c` (paquete y registro).

### 2.2 La pila de usuario nunca se pintaba
- **Causa**: `fm1_stk_paint(sp)` solo pintaba una pila si `sp` caía dentro de su rango. Al arrancar en modo
  supervisor, `sp` está en `_sstack`; `sp > ulo && sp <= uhi` era falso para `_ustack`, que quedaba sin patrón.
  `fm1_stk_used()` leía la primera palabra aleatoria y reportaba la pila de usuario llena (14 080 B) siempre.
- **Corrección**: la pila de usuario se pinta completa (no se usa en modo supervisor durante el arranque);
  la de supervisor conserva el margen de 512 B. Se añadieron `fm1_stk_paint_hi()` y `fm1_stk_plan()` puros.
- **Prueba**: `tests/crash_report_test.c` comprueba que `ub == top` y el margen de supervisor; `crash_stability_test.py`
  comprueba el contrato en fuente.
- **Límite**: la marca de agua de la unidad se sigue leyendo en la propia unidad; el test de host x86 mide marcos
  de host, no el bus ni la pila real.

### 2.3 El diagnóstico de hardware no cabía en `.noinit`
- **Causa**: `.noinit` está exacto en 15 696 L (`proj_slot` 15 360 + diagnósticos 336); añadir campos a
  `fm1_crash_t` haría fallar el `ASSERT` del linker.
- **Corrección**: `fm1_crash.icfg` pasa a ser una palabra empaquetada (32 bits): motor 4, fallos de núcleo 1 4,
  watchdog 8, mitades de audio perdidas 8, pico de audio 7, `in_audio` 1. El registro WDT guarda `stk_used` y
  `wdt_con`. La pantalla roja añade `STK <usado> ENG <motor> AUD <mitades>`.
- **Prueba**: `cr_pack`/`cr_ic_*` y `sizeof(fm1_crash_t)==92` en `crash_report_test.c`; contrato en
  `crash_stability_test.py`. La página roja no se puede ver en host; solo se compiló y se prueba el contrato.

## 3. Auditoría de memoria y concurrencia

- Ventanas AC791N (ELF de CI, no host): RAM `.data+.bss` 89 376 / 98 304 (8 928 libres), POOL 310 604 / 320 512
  (9 908 libres, piso 8 192), LOWBUF 26 840 / 32 768, NOINIT 15 696 / 15 696 exacto, RAMTEXT 3 940 / 5 988
  (2 048 libres, piso 2 048).
- Pilas en `firmware/app.ld`: usuario 0x01C76900..0x01C7A000 = 14 080 B; supervisor 0x01C7A100..0x01C7C000 = 7 936 B;
  guardas de 256 B entre ambas (`_guard0`, `_guard1`) y antes del top; núcleo 1: 6 144 B de usuario + 1 024 B de
  excepción en `.c1_stacks`.
- El test `tests/stack_watermark.c` mide cadenas de host x86-64 (no la unidad): mezcla con 6 pistas y todos los buses,
  captura/empaqueta/desempaqueta proyecto y 40 fotogramas de UI. En este host no imprimió la línea final antes del
  corte de sesión; se ejecuta en `host tests` de CI.
- Concurrencia: el anillo de eventos usa bytes alineados y copia `.noinit`; el registro de fallo se escribe con
  interrupciones apagadas; el fallo del núcleo 1 se separa en `fm1_core1_fault_c()` y no pisa el registro de
  núcleo 0. No se encontró una carrera que corrompa memoria; el fallo real encontrado fue el de diagnóstico.

## 4. Pruebas de estrés y regresión

| Área | Prueba | Clase | Resultado |
|---|---|---|---|
| Fallo dentro del reporte, registro, paquete | `tests/crash_stability_test.py`, `tests/crash_report_test.c` | HOST x86 + lectura de fuente | ok |
| Título con versión, `crl` sin auto-llamada | `tests/crash_title_test.py`, `tests/no_self_call_test.py` | Python/source | ok |
| 1000 registros de fallo seguidos | `crash_report_test.c` | HOST x86 | ok |
| Anillo de eventos y tormenta de transiciones (motor/preset/FX/página/voz/transporte) | `tests/crash_trace_test.c` | HOST x86 en CI | existente |
| Churn de motor/preset/modo de voz/FX bajo notas sostenidas, ASan+UBSan | `tests/churn_test.c` | HOST x86 ASan/UBSan en CI | existente |
| Voces compartidas, 12 notas, robo, saturación, 6 pistas | `tests/poly_phase2_test.c`, `tests/poly_stress_test.c`, `tests/stress_live_test.c`, `tests/audio_stress.c` | HOST x86 en CI | existente |
| Proyectos, SAVE/LOAD, robustez | `tests/project_test.c`, `tests/robust_test.c`, `tests/backup_test.c`, `tests/editor_test.c` | HOST x86 en CI | existente |
| Stack y capas | `tests/stack_watermark.c` | HOST x86 en CI | existente |
| FASE 8 (WTABLE/ADDTV/DRUM) | `ui_render --selftest fase8`, `--addtv` | HOST x86 | ok |
| PWM/waves/onda | `ui_render --selftest fase7` | HOST x86 | ok |

Pruebas no ejecutadas o bloqueadas:
- Unidad física FM-1: no se flasheó ni se escribió; no hay captura de un fallo real ni de la pantalla roja física.
- Toolchain AC791N local: no está; los presupuestos y el ELF se miden en CI (`target build`).
- `tests/stack_watermark` no terminó de imprimir en este host antes del corte; queda para CI.
- No hay reproducción de los reinicios aleatorios reportados; las correcciones son de diagnóstico/registro y
  una causa de pila no pintada, no una causa raíz de un fallo aleatorio no reproducido.

## 5. Pendientes que pasan a FASE 10

1. Reproducir un fallo concreto en unidad autorizada (sin flashear) o con captura de pantalla roja de la versión
   publicada; resolver PC con el ELF de esa versión.
2. `.noinit` está exacto: cualquier campo nuevo exige liberar antes 4 B en `proj_slot`/diagnósticos; no se movió
   ninguna ventana ni cap.
3. El registro WDT no conserva el motor ni el estado de audio de la ejecución anterior porque `audio_lost` y
   `load_diag` están en `.bss` (se limpian al arrancar); solo se guardan `wdt_con` y `stk_used`.
4. La página roja muestra `STK` de supervisor; la pila de usuario se consulta por consola `stack`.
