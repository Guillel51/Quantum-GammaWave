# FASE 4/10 2026-12-27 — la pila del segundo core deja de leerse como 0 B

## 1. Lo que el escáner decía, y lo que era verdad

`tools/stack_scan.py` camina el grafo de llamadas del desensamblado y suma el marco de cada función. Su regex de
llamada sólo aceptaba `call -N <nombre : dirección>`. Las llamadas **por registro** (`call rN`, 34 sitios en la imagen
del 2026-12-27: el despacho de gráficos `GR_TAB`, los hooks de motor, los cargadores de preset) no tenían borde: se
perdían sin aviso. Consecuencia medida en el ELF `694122fe`:

| raíz | antes | ahora |
|---|---|---|
| `fm1_main` | 7608 B | 7608 B **~** (cota inferior) |
| `fm1_cstart` | 7612 B | 7612 B **~** |
| `fm1_alnk0_irq` | 756 B | 756 B (resuelto) |
| `fm1_timer5_irq` | 472 B | 472 B (resuelto) |
| `fm1_c1_main` (core 1) | **0 B** | **unknown** |

`fm1_c1_main` es el caso que el pedido nombra: no tiene marco propio y ejecuta su trabajo con `fn(arg)`, una llamada
por registro, así que la cadena del segundo core **no se mide estáticamente**. Decir `0 B` era afirmar que no usa pila.

## 2. Qué cambió

- `tools/stack_scan.py`: cuenta cada `call rN` / `call [rN]`, propaga la marca por la cadena, imprime `~` en la raíz,
  dice cuántas llamadas por registro vio en la lista y cuántas cadenas son cota inferior, y escribe **`unknown`** en
  vez de `0 B` cuando no hay marco ni llamada resoluble. `--gate` **no falla** por esto: lo que no se puede resolver
  no se convierte en un número inventado; se avisa.
- `tests/stack_scan_test.py` (nuevo, en `tests/run_tests.sh`): 8 comprobaciones sobre una lista sintética — el marco
  se conserva, la llamada por registro se cuenta y no se pierde, la llamada directa se sigue, la raíz sin marco dice
  `unknown`, el aviso no rompe el gate.

## 3. Límites que quedan, dichos

- La cota inferior de `fm1_main` (7608 B de 14080, 54 %) **no incluye** lo que haya detrás de una llamada por
  registro. El número de hardware que la cierra es el *high-water* del pintado (`hal/fm1_stack.h`,
  `fm1_top_stack_used`), y hoy ese pintado cubre las dos pilas de core 0, **no** la de core 1
  (`_c1_stack_lo.._c1_stack_hi`, 7168 B). Medir la de core 1 en el FM-1 requiere leer ese estado desde el firmware y
  no hay aún un camino de lectura que lo exponga.
- Nada de esto es una medición del AC791N ni de la unidad: es análisis estático del ELF, en el host.
