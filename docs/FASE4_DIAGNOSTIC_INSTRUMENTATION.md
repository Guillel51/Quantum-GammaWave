# FASE 4/7 — INSTRUMENTACIÓN DEL CUELGUE: DISEÑO, COSTE MEDIDO Y REVERT (2026-12-27)

HEAD al empezar: `3db6e3af`. HEAD al cerrar: `70475eff`. La instrumentación **se implementó, compiló, pasó su
test en host y se midió en el build AC791N**; el gate de módulos la rechazó por 128 B y por eso se revirtió. Su
diff completo sigue en el árbol de git: commit **`8185b75b`**, que se puede volver a aplicar en cuanto existan
esos bytes.

## 1. Qué se construyó (commit `8185b75b`)

La pregunta que la captura de v3.5.100 no responde es *qué dejó de ejecutar*. El diseño responde con tres
contadores que ya existían o que cuestan 4 B cada uno, sin tocar el tamaño del registro (96 B) ni el protocolo
0x14.

| Marca | Dónde | Qué pregunta responde |
|---|---|---|
| `felucca_dbg.loop_t5` (4 B) | escrito por el loop, una vez por vuelta | el valor de `timer_irqs` (TIMER5) en la última vuelta |
| `emu` del registro de hang | escrito al arrancar | `timer_irqs - loop_t5`: ticks de TIMER5 que corrieron **después** de que el loop se parara |
| `fm1_c1_beat` (4 B) | escrito **solo por core 1** en su bucle | si core 1 seguía ejecutando |
| `dbg` del registro de hang | al arrancar | ese contador |
| `psr` / `rets` del registro de hang | al arrancar | el **pc y el ret de la excepción anterior**, que el `memset` borraba |
| `cr_stop_class()` (`crash_info.h`) | puro, sin MMIO | la clase: CPU GONE · LOOP SPIN · AUDIO DEAD · CORE 1 ONLY · AFTER FAULT |

Por qué en `emu`/`dbg`/`psr`/`rets`: **un registro de cuelgue nunca escribe esas cuatro palabras** (siempre
valen 0). Ocuparlas no cambia ningún significado de un registro de fallo, no cambia el tamaño y no cambia lo que
manda 0x14. El decoder (`tools/fm1_crash.py`) gana `stop_class()` y, en un registro viejo, responde
**`STOP CLASS: NOT DETERMINED`** en vez de inventar una clase a partir de ceros — comprobado contra la captura
real de v3.5.100.

## 2. Tests ejecutados y su resultado

| Test | Clase | Resultado |
|---|---|---|
| `tests/diag_class_test.c` (nuevo en el commit revertido): 11 casos | HOST x86-64 | **11 checks, 0 failed** |
| `tests/ui_test.c` con el cambio aplicado | HOST x86-64 | **all passed** |
| decoder con el registro real de v3.5.100 | HOST | `LOOP AND AUDIO TOGETHER` + `NOT DETERMINED` (correcto: ese build no escribía las palabras) |

Los 11 casos cubren: tick parado con el loop, tick vivo con el loop parado, audio muerto con tick vivo,
solo core 1, excepción previa (`vec 1`) en dos variantes, registro anterior de cuelgue, umbral exacto de
mitades (64/63) y un contador envuelto.

## 3. Coste medido en el build AC791N (run `52140132227`)

| Ventana | Antes (`3db6e3af`) | Con la instrumentación | Δ |
|---|---|---|---|
| NOINIT | 15 644 / 15 696 (52 libres) | **15 652** (44 libres) | −8 B |
| XIP imagen | 580 808 (3 498) | **580 996** (3 310) | +188 B |
| `core + unattributed` | 60 648 (cap 60 700) | **60 828** | **+180 → 128 B sobre el cap** |
| resto de módulos | — | iguales | 0 |

**El gate falla y no se mueve ningún tope.** El estado se revirtió en `70475eff` y el árbol vuelve a verde.

El primer intento había puesto el empaquetado en `main.c`; el segundo lo movió a `ui_dxb_crash.c`
(`graph (the pages)`, que tiene 868 B de margen declarado), pero esa unidad no ve `felucca_dbg` ni `fm1_c1_beat`
en el build de host (`tests/ui_test.c` trae su propio mock) y además el gasto real estaba en `main.c`. El
código que queda en `8185b75b` es el segundo intento; para volver hay que pasar los dos valores por parámetro
y pagar los bytes en el módulo correcto.

## 4. Qué falta exactamente para que entre

1. **128 B libres en `core + unattributed`** (o mover el empaquetado a un módulo con margen, recibiendo los
   tres valores como parámetros).
2. Nada de NOINIT: los 8 B que pide ya caben (quedan 44).
3. 188 B de XIP: caben (quedan 3 310).

Con esos 128 B, el registro de la próxima captura dirá, sin ambigüedad, si el CPU se detuvo entero, si el tick
de TIMER5 siguió sobre un loop trabado, si sólo murió el audio o si core 1 fue el único vivo — y traerá el pc de
la excepción anterior, que hoy se pierde.

## 5. Lo que NO se hizo y por qué

* **Subpaso del DRAW.** Cada punto de instrumentación dentro de `ui_draw.c`/`ui_graph.c` cae en
  `graph (the pages)` y en `ui (the rest)` (2 B libres). No se agregó: sin bytes no se instrumenta, y ya existe
  `felucca_dbg.gx` (el despacho del graph que `draw_graph` escribe) que dice la página y el alto.
* **Marca de IRQ fuera de las rutas de flash.** `fm1_cr_marks` tiene bits libres (0x01, 0x02, 0x04, 0x08), pero
  escribirlos desde `morph.c`/`motion.c` suma stores en dos módulos con margen cero. Queda para cuando el
  presupuesto exista.
* **Candidato de firmware publicado.** No hay: la fase no dejó un binario con la instrumentación porque el
  enlace no pasa su propio gate. El commit `8185b75b` es el candidato en fuente, identificable y recuperable.

## 6. Estados

| Objetivo | Estado |
|---|---|
| Diseño de instrumentación que separa CPU / TIMER5 / audio / core 1 / excepción previa | **RESUELTO Y TESTEADO** en host (`8185b75b`) |
| Que entre en el firmware | **PENDIENTE DE EVIDENCIA**: 128 B en `core + unattributed` |
| Preservar pc/ret de la excepción anterior | implementado y medido en el mismo commit; misma dependencia de bytes |
| Decoder compatible con registros viejos | **RESUELTO Y TESTEADO** (`NOT DETERMINED` para v3.5.100) |
| Causa raíz del cuelgue | **PENDIENTE DE EVIDENCIA** (Fases 1–3: 9 capturas idénticas) |

## 7. Riesgos restantes

* El cuelgue sigue sin diagnóstico en la unidad: v3.5.100 no escribe las palabras nuevas.
* Reaplicar `8185b75b` sin medir volvería a romper `core + unattributed`.
* `felucca_dbg.loop_t5` y `fm1_c1_beat` viven en `.noinit`: sobreviven a un watchdog, no a un apagado; su
  lectura como "delta" sólo tiene sentido dentro de un mismo arranque, que es exactamente el caso del registro.
