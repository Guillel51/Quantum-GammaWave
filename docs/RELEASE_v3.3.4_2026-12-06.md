# v3.3.4 — el árbol que la etiqueta v3.3.3 no pudo probar

**Fecha:** 2026-12-06. **Clase de la evidencia:** compilación y tests HOST x86-64 (clang del host,
`NO_PACKAGE=1 sh tests/run_tests.sh`); los números de destino son de la compilación **AC791N** de CI
(`target.yml`), no de una unidad física.

## Por qué existe esta versión

El release v3.3.3 se publicó con su paquete, pero su atestación (`release v3.3.3`, despachada por
`tag and publish`) quedó en rojo: el job compila **el árbol de la etiqueta**, y ese árbol
(`32e90418`) todavía tenía los tests rotos por la decodificación de presets bajo demanda. Los tags no
se mueven por diseño (`tag-and-publish.yml`), así que la atestación de v3.3.3 no es regenerable.

Los cinco commits siguientes (`91534a59`, `f0e42441`, `b5305297`, `eec40dea`, `b7820dba`) arreglaron
esos tests en `main`; `python3 tests/release_due.py` los reporta como trabajo sin publicar y confirma
que HEAD seguía diciendo `v3.3.3` sin etiqueta. v3.3.4 publica ese árbol: el firmware es el de v3.3.3
—ningún camino de sonido, página ni tabla cambia— más la cadena de versión, y la atestación se puede
producir sobre un árbol que corre la suite completa.

## Lo que arregla respecto de v3.3.3

- `tests/preset_swap_test.c`: lo que fallaba era su medición, no el firmware. Recorría
  `TP[i]` para **todos** los ids, incluidos `P_E0..P_E7`, cuyos rangos los declara el descriptor del
  motor (`track_desc`), no la tabla común. Ahora toma el descriptor real, y un descriptor sin span
  (`max <= min`, p. ej. el slot CUT de LOFI fuera de BYTE/FLOAT, `LOFI_NONE`) declara que no tiene
  espacio de valor: el chequeo lo salta igual que el firmware (`d->max > d->min`). De 302 fallos a 0,
  con 311 presets sobre 16 motores.
- `tests/descdump.c` llamaba `host_preset(en, pi)` con la firma vieja y leía `DIGITAL_PRESETS[k]`
  como si todavía fuera una tabla de registros: ahora decodifica con `host_rec(en, k)` y
  `preset_take_pk(&pr, 10u, k)` (pack 10 = DIGITAL), que es el camino de la aplicación.
- Los arreglos anteriores de la serie (`host_rec` con anillo de 4, `preset_take_pk` en los tests que
  decodifican, `preset_slots_test.py` desde el `= {` tras el atributo, `settings_test` incluyendo
  `felucca_tables.h` antes de `settings_persist.c`).

## Medición de destino (AC791N, CI)

| Qué | Medido | Presupuesto | Margen |
|---|---|---|---|
| Ventana XIP | **576 400 B** (code 467 488 + constants 108 912) | 584 306 B (`0x02000120` + `0x8ea72`) | **7 906 B** libres, 5 858 sobre el piso de 2 048 |
| RAM `.data+.bss` | **79 728 B** | 98 304 B (96 KiB) | 18 576 B |
| Pool | 311 200 B con spare **9 312 B** | piso 8 192 B | 1 120 B sobre el piso |

El déficit de POOL que arrastraba la fase anterior ya no existe: la biblioteca de presets en XIP y la
decodificación bajo demanda lo liberaron.

## Suite HOST

`NO_PACKAGE=1 sh tests/run_tests.sh` sobre `b7820dba` + estos arreglos. En este checkout Windows la
suite **no termina**: `tests/ui_test.c` usa `pipe()`/`fork()`/`waitpid()` de POSIX y mingw no los
declara, así que ese TU no compila aquí (limitación del host, no del árbol; CI lo compila en Linux).
El resto de los runners se ejecutaron; `preset_swap` y `descdump` se corrieron aparte con el mismo
compilador y flags del script.

## Pendientes que pasan a la fase siguiente

- FASE 2 (motores, secuenciador, capacidad de parámetros, editor de 64 pasos) no empezó como código:
  solo existe la línea base de rendimiento por motor medida en HOST x86 (ver el informe de la fase).
- El sweep de píxeles no puede reproducirse en este host (escribe 6126 frames contra 3279 listados);
  el conjunto de referencia es el que produce el runner.
