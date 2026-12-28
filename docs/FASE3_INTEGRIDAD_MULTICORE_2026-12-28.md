# Fase 3/10 — Integridad multicore, DMA, IRQ, pila y memoria

Fecha: 2026-12-28. Base medida: **`4394875f`** (v3.6.10). Todas las cifras de bytes de destino salen del artefacto
`ac791n-4394875f…` del run 52396559656 (`felucca.elf`, `felucca.dis`, `felucca.map`). Lo que se corrió en este host
se marca HOST. Lo que no se pudo medir, se dice.

## 1. Qué se auditó y con qué resultado

| área | estado | con qué se comprueba |
|---|---|---|
| mailbox y trabajos multicore (`fm1_mc_run/wait/hold`, `fm1_mc_job_busy`) | protocolo completo: se rechaza un segundo trabajo en vuelo, la espera tiene plazo **y** conteo, un trabajo perdido retira core 1 para siempre y core 0 hace el trabajo | `tests/mc_box_test.c`, `mc_join_test.c`, `mc_selfest`/`mc_selftest_test.c`, `mc_busy_test.py`, `mc_wait_bound_test.py` |
| líneas de caché del mailbox | `job/arg/fn/check` en una línea, `alive/done/bad/job_us` en otra; `csync` en cada publicación | estructura de 128 B y revisión de `fm1_multicore.h` |
| contador de máscara (`fm1_irq_depth`) | una sola definición (linker), satura en 255, cada escritura detrás de `cli`, `restore` libera un nivel y no repone un número viejo | `irq_cross_tu_test.c`, `irq_priority_test.py`, `irq_pairs_test.py`, `irq_guard_test.py` |
| bucles con interrupciones enmascaradas | **19 secciones, 0 con un bucle sin salida** ni con espera al reloj | `tests/irq_masked_spin_test.py` (fase 2/10) |
| esperas del watchdog | **15 de 15** con salida que no es el reloj | `tests/wdt_feed_bound_test.py` (fase 2/10) |
| mitades del DMA de audio | mitad libre por hardware, `ack` antes de renderizar, guarda de mitad repetida, `late` cuando el DMA avanzó, arranque en `audio_last_half = 2` (sin falso «perdida» en la primera) | `tests/audio_test.c`, `tests/audio_stress.c` |
| supervisión del audio | la ventana de parada se mide sobre el contador de mitades, no sobre el reloj | `audio_sup_test.c`, `audio_supervisor_test.py`, `audio_sup_mutation_test.py` |
| flash/XIP con core 1 | `fl_enter` rechaza abrir la ventana con un trabajo en vuelo; la espera del flash tiene plazo y cuenta | `fl_*` de `fm1_flash.h`, `tests/irq_cross_tu_test.c`, `storage_cut_test.c` |
| stack, medido sobre el ELF de v3.6.10 | ver §2 | `tools/stack_scan.py --gate` (CI) |

Ningún defecto de concurrencia quedó demostrado en el código escrito. Lo que sí apareció es un defecto de
**medición**, en §3.

## 2. Pila, con números del ELF de v3.6.10

```
ventana de usuario       14 080 B  [_ustack_lo .. _ustack_top]
ventana de supervisor     7 808 B  [_sstack_lo .. _sstack_top]
pila de core 1            7 168 B  [_c1_stack_lo .. _c1_stack_hi]
```

| cadena | bytes | % de su ventana | clase |
|---|---|---|---|
| usuario: `fm1_cstart → fm1_main → ui_input → ui_input_frame → layer_knob → edit_param → preset_step → preset_go → up_load → … → lz4_tables_need` | **7 636** | **54 %** | desensamblado AC791N |
| supervisor, ALNK0 con TIMER5 anidado | **1 228** | **16 %** | desensamblado AC791N |
| core 1: `fm1_c1_main` (el trabajo entra por registro) | **no medible estáticamente** | — | el pinto de `fm1_c1_stk_report` en la unidad |
| frame mayor de una sola función: `edit_param` | 3 608 (`[--sp] = {rets,r15-r4}` + `sp += -3556`) | — | desensamblado |

El gate de CI (`stack_scan --gate`) falla por encima del **70 %** de la ventana de usuario y del **60 %** del
supervisor anidado: hoy está en 54 % y 16 %, con margen. `edit_param` es el frame grande que el pedido manda
investigar: **no se le puso `noinline` a ciegas**; su coste es 3 608 B de pila en un solo cuadro, y su cadena peor
(7 636 B) sigue por debajo del gate.

## 3. Defecto encontrado: tres herramientas, dos respuestas

Sobre **la misma** `felucca.dis`:

| herramienta | cadena más profunda |
|---|---|
| `tools/stack_worst.py` | **4 288 B** |
| `tools/stack_depth.py` | 7 548 B |
| `tools/stack_scan.py --gate` (la que decide en CI) | 7 632 B |

Una diferencia del 45 % sobre el número que existe para decir si la pila entra. No es cosmético: el que subestima
dice «4 288 de 14 080» y el que decide dice «7 632 de 14 080».

Causa que la evidencia sostiene: el desensamblado parte funciones en fragmentos. El bloque de `edit_param` entre su
etiqueta y la siguiente tiene **20 líneas**, y en toda la imagen solo hay dos `call … <preset_step>`; el resto de sus
llamadas no tiene destino simbólico resoluble (`call` por registro) o quedó partida por una etiqueta interna. Un
recorrido que corta el memo con ciclos y suma solo destinos por nombre subestima justo esas cadenas.

**No se corrigió, y por eso no se declara corregido.** Un intento de arreglo (no memorizar los valores que salen de
un corte) se escribió, se midió y **no cambió el número**, así que se revirtió: un cambio en el instrumento que no
mueve la cifra no es un arreglo. La tarea que queda es una sola y está acotada: hacer que las tres herramientas usen
el mismo parser y que su peor cadena coincida, con el número de `stack_scan` como referencia.

Mientras tanto la decisión no está tomada por el número equivocado: el gate de CI usa `stack_scan`, que da el
conservador, y ese es el que se compara con la ventana.

## 4. Lo que no se pudo medir

- Pila real de core 1: su trabajo entra por registro; el número estático no lo alcanza y el pinto de
  `fm1_c1_stk_report` solo se lee en la unidad (`stack` por consola).
- Alto de marca real de todas las ventanas: `FM1_STK_PATTERN` se lee en la unidad, no aquí.
- Cualquier afirmación de que el DMA entrega los bloques a tiempo: eso es de la unidad.

## 5. Entrega

- Documento: este archivo.
- Código de firmware: **no cambió**. Por eso **no hay release de esta fase**: un número nuevo con el mismo binario
  no significa nada (§10 de `AGENTS.md`, corrección del 2026-12-04). v3.6.10 quedó publicada con el aviso
  `SAFE BOOT` restaurado.
- Tests: los de la tabla ya estaban enganchados a la suite; los dos de la fase 2/10 siguen verdes en este host
  (`wdt_feed_bound` 15/15, `irq_masked_spin` 19 secciones, 0 bucles sin salida).

## 6. Pendientes que pasan a la fase siguiente

1. ~~Unificar el parser de las tres herramientas de pila~~ **hecho el 2026-12-28**: `tools/stack_parse.py` es el único
   modelo (fronteras por tabla de símbolos, marco = prólogo hasta la primera llamada, aristas resueltas por dirección)
   y las tres dicen **7 636 B** sobre el `felucca.dis` de v3.6.10; `tests/stack_tools_agree_test.py` falla si vuelven
   a discrepar. La causa fue la tabla de salto de `edit_param` (`.GJTIL…`, `.GJTIE…`), que `stack_worst` tomaba por
   el fin de la función y que cortaba una función de 7 040 B en 20 líneas.
2. Medir con el pinto de la unidad la pila de core 1 y el alto de marca de las tres ventanas.
3. Captura del watchdog #113 con el firmware actual: `/IRQ`, `fm1_irq_depth`, `fm1_c1_beat` y la versión por `0x15`.
