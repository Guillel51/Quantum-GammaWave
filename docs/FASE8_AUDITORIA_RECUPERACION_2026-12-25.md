# FASE 8/10 — qué está realmente abierto: la lista histórica, revisada contra el código

Fecha: 2026-12-25. Base: `main` en `82d1efa9`, ELF del build dirigido `09af8909`.

## 1. Método

La fase pide no fiarse de la lista histórica. Así que cada candidato se buscó **en el código de hoy**, no en el
documento que lo anotó: `grep` de pendientes en `docs/`, marcas de trabajo sin terminar en el firmware
(`TODO`, `FIXME`, `#if 0`, `unused`), accesores sin lector en el target, tablas de páginas y los umbrales de los
tests. Un candidato se marca **cerrado** sólo si la línea que lo cierra se puede citar.

Clase de evidencia: lectura del árbol y del ELF. No hay unidad física.

## 2. Resultado: la lista histórica está casi toda cerrada

| candidato (documento que lo anotó) | estado hoy | prueba |
|---|---|---|
| **Estados A/B de MORPH persistentes** (`AUDIT_UI_2026-11-11`) | **cerrado** en v1.8.5 | `morph.c:56-59`: la escena copia `p[]` y `mx[]` y el proyecto ya guarda cada parámetro |
| **PHASE sin pantalla propia** (`AUDIT_UI_2026-11-11`) | **cerrado** | `ui_graph.c:2952` dibuja la página PHASE/LINE/CHAR; `params.c:845` da `GR_WTPHASE` |
| **Nombres de preset a 5 bits** (`XIP_RECUPERACION_2026-12-08`, "~410 B pendiente") | **cerrado** en v3.3.40 | `tools/gen_lz4_tables.py:77` ya tiene `PN_BITS = 5` con escape; el documento quedó viejo |
| **DICE ALL depende del orden de la suite** (`AUDIT_PR1`) | **cerrado** | `tests/ui_test.c:9016` fija `host_ticks = 0` y el umbral es estricto (`moved * 2 >= 31 * 5`) |
| **Segunda página de crash** (`ESTABILIDAD_2026-12-21`) | **cerrado** en v3.5.47 | `ui_dxb_crash.c:208` |
| **El reloj del bucle congelado** (fases anteriores) | **cerrado** en v3.5.68 | `main.c:377-388` |
| **G_DHPF "almacenado y sin uso"** | **no es un pendiente** | `core.h:449`: la ranura se reusó como `G_CSTER` (el estéreo del CHORUS). Es un control vivo |

Siete de ocho. Los documentos no estaban mintiendo cuando se escribieron: envejecieron.

## 3. Lo que sí sigue abierto, con su costo medido

| pendiente | costo | por qué no entra hoy |
|---|---|---|
| **Las migas de pan del registro en la página 2 del crash** (`ui_dxb_crash.c:250`) | **158 B** en `graph (the pages)` | el módulo tiene **2 B** libres. La tabla `cr_evt_short` existe en `crash_info.h:200` y hoy no tiene lector en el target: el linker la tira entera |
| **Los valores del crash en una columna** (fase 6) | **+7 B** de `.rodata` | mismo módulo, mismos 2 B |

Las dos son la misma decisión: **no hay bytes en `graph`**. Ninguna se puede recuperar con un truco, y una poda a
ciegas para pagarlas es una moneda al aire en el `target build`.

## 4. Lo que esta fase **no** hace, y por qué

No escribí una función nueva ni encendí código viejo. Recuperar las migas de pan sin sus 158 B significaría quitar
otra cosa del mismo módulo, y las candidatas del módulo son diagnóstico vivo del crash: se cambiaría información por
información. La fase pide justamente lo contrario ("no recuperes código antiguo sin revisar su seguridad").

Un apunte que sí sale de esta auditoría y sirve para el siguiente turno: el margen de `graph` no viene de podar
pantallas, viene de **repartir las 116 funciones (17 302 B) que `budget.py` no asigna a ningún módulo**
(`tools/attr_core.py --elf`). Ahí está el margen que paga las migas de pan y el resto de la lista.

## 5. Compatibilidad comprobada con esta sesión en marcha

Lo que la fase pide al recuperar o tocar algo es no perder presets, proyectos ni comportamiento. Estas cuatro
pruebas de host se corrieron hoy sobre el árbol con los cambios de las fases 4 a 7 dentro (crash, audio, UI):

| prueba | resultado |
|---|---|
| `tests/persistence_test.c` | `persistence test passed` |
| `tests/home_roundtrip_test.c` | verde (127 frames escritos) |
| `tests/timing_fidelity_test.c` | `timing fidelity tests passed` (A..G: llegada de la tecla, longitud sostenida, microtiming 1/32, acordes, playback, ida y vuelta del proyecto) |
| `tests/crash_record_test.c` | `crash record: ok` (incluye la ida y vuelta de las migas de pan) |

Clase: HOST, x86-64, sobre las fuentes reales. Nada de esto dice nada de la unidad física.

## 6. Pendientes para la fase 9

1. Reparto de módulos (17 302 B sin dueño) con `margin_gate.py` como juez: eso crea el margen.
2. Con el margen: migas de pan del crash (158 B) y columna de valores (+7 B), las dos con su frame en el barrido.
3. La página 2 del crash **no la camina el barrido de píxeles** (`ui_dxb_crash.c:249` lo dice): cuando haya margen,
   agregarla al barrido, porque hoy es la única pantalla de diagnóstico sin cobertura de píxeles.
