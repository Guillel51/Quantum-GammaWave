# FASE 4/4 — CRASHES, MÁRGENES, REGRESIONES Y RELEASE 3.6.x (2026-12-28)

Commit medido: **`7f0be4ba`** (este documento se suma encima). Línea: **3.6.x**. Clases: **HOST** (Windows, clang 23),
**CI** (ubuntu-24.04), **AC791N** (enlace de la CI), **física** (ninguna: no se tocó la unidad).

## 1. Revisión del repositorio

| Qué | Resultado |
|---|---|
| Issues abiertas | **1** (`#113`, la plantilla de reporte de bugs). Nada reproducible pendiente. |
| Pull requests abiertas | 0 |
| `TODO` / `FIXME` / `XXX` en `firmware/` | **0** |
| Workflows | 8; `coherence` verde en este commit; `host tests` y `target build` tienen un problema de infraestructura (§6) |
| Manifiestos y sitio | `v3.6.3` es la publicada y su hash coincide con `versions.json` y con `SHA256SUMS` |
| Documentación | informe final de la campaña anterior (`docs/FINAL_FM1_STABILITY_AND_RELEASE_REPORT.md`) y este |

## 2. Pendientes que se resolvieron en esta fase

1. **Código repetido pagado dos veces.** `fm1_irq_restore()` y `fm1_irq_on()` eran **las mismas 28 B de
   instrucciones**: desde la fase 2, restore ignora su handle y libera un nivel. El ELF llevaba las dos copias en
   `core + unattributed`, el módulo que está sobre su tope. Ahora `fm1_irq_restore` es un alias de `fm1_irq_on`.
   Lo encontró **`tools/dup_code.py`**, herramienta nueva: hashea los bytes de cada función del `.text` y lista los
   grupos idénticos, con el archivo dueño de cada nombre.
2. **`crash_hold()` tenía un solo llamante y su propio marco.** 42 B de prologue/argumento/retorno en el camino de
   fallo. Inlinado: esos 42 B desaparecen y el camino paga solo el bucle que ya corría.
3. **`memset` sin declarar, y dónde estaba el error.** `core.h` llama a `memset()` y no incluye `<string.h>`:
   **no puede**, porque pi32v2 no tiene cabeceras de libc (`firmware/src/libc.c` trae su propio `memset` de 22 B). El
   primer intento —incluir `<string.h>` en `core.h`— lo rechazó el compilador del target con
   `fatal error: 'string.h' file not found`, y tenía razón. El defecto real era del programa de HOST:
   `tests/fx_meter_test.c` incluía `core.h` antes que cualquier cabecera de libc. Ahora ese test incluye
   `<string.h>`; **compila y pasa**, y `core.h` sigue sin depender de libc.
4. **La guarda `irq_guard` sigue mordiendo con el alias.** Aprende a resolver `fm1_irq_restore` a `fm1_irq_on` y
   exige en el cuerpo la liberación de un nivel y la ausencia de asignación desde el handle. No se debilitó: se
   fijó una forma más del mismo invariante.

## 3. Pruebas (todas contra este commit)

HOST, ejecutadas aquí:

| suite | resultado |
|---|---|
| `irq_guard` | ok (uno de los dos FAIL que tenía antes: el alias; el otro era la guarda del pin, ya verde) |
| `irq_pairs` | 16 sitios, todos cierran la máscara |
| `irq_restore` (C) | ok: pares intactos, handle viejo no abre, saturación a 255 |
| `irq_cross_tu` | ok: encabezado `static` = una copia por objeto; `extern` + una definición |
| `xip_off` | ok |
| `irq_depth_boot` | ok |
| `crash_boot_states` | passed |
| `crash_stability` | ok |
| `hang_family` | ok |
| `mc_box` / `mc_selftest` | ok |
| `persistence` | passed |
| `storage_cut` | passed (40 objetos, 160 cortes) |
| `fx_meter` | passed |

CI de este commit: **`coherence` verde**. `host tests` y `target build` fallaron por el toolchain (§6) y están
re-lanzados.

## 4. Recursos: antes y después

Ventanas del ELF de `feedd094` (última medida completa; el número de este commit está en §6):

| región | usado / ventana | libre | nota |
|---|---|---|---|
| XIP | 580 980 / 584 306 | 3 326 | suelo 2 304 · reserva 1 024 |
| `.data`+`.bss` | 88 648 / 98 304 | 9 656 | suelo 4 096 |
| POOL | 311 648 / 327 680 | 16 032 | suelo 8 192 |
| LOWBUF | 26 840 / 32 768 | 5 928 | suelo 1 024 |
| NOINIT | 15 652 / 15 696 | **44** | la más ajustada |
| RAMTEXT | 3 848 / 5 008 | 1 160 | |

Módulos: `core + unattributed` **60 778 / 60 700 (−78)**; `graph (the pages)` 117 020 / 117 020 (**0**); `libc` 330 /
334; el resto con 38 B o más.

Ahorro medido en el ELF de este commit (`a320b694`): **`core + unattributed` 60 778 → 60 764 (−14 B)** y XIP
580 980 → 580 964 (libre 3 326 → **3 342**). Menos de lo que prometían los 28 B de la copia idéntica y los 42 B del
marco de `crash_hold`: el alias deja el `cli` en el llamante y el compilador ya tenía el camino de fallo a mano, así
que la mitad del ahorro se la queda el optimizador. **Quedan +64 B sobre el tope.**

## 5. Crashes y estabilidad

- Causa raíz del watchdog: **no demostrada**, igual que en el informe anterior. Sin lecturas físicas no hay forma de
  demostrarla.
- Corregido y probado en esta fase: nada nuevo del watchdog; se mantiene lo de las fases anteriores (máscara única,
  release por niveles, frontera multicore, UB de FM6, clase de cuelgue con magic).
- **No se declara el instrumento libre de cuelgues.** No hay una sola lectura de la unidad.

## 6. Estado de la CI en este commit, y el bloqueo real

Los dos jobs que construyen fallaron antes de enlazar con `build: pi32v2/bin/clang failed`. El motivo era mío y
está en §2.3: `core.h` incluía `<string.h>` y pi32v2 no la tiene. Corregido en `a320b694`, el target build vuelve a
compilar y enlazar, y **estos son sus números reales**:

```
XIP      usado  580964 / 584306   libre   3342
FAIL  modulo core + unattributed    xip  60764, cap  60700: por encima de su tope
margin gate: 1 fallo(s), 1 ventana(s) justa(s), 1 trasvase(s)
image layout: ok -- the image is its four sections, end to end, with no air
```

Consecuencia: **no hay release de este commit**. Falta liberar **64 B** en `core + unattributed`. Las tres salidas
siguen siendo las del informe final (§7); ninguna es un cambio de tope que yo pueda tomar solo. La versión del árbol
sigue en 3.6.8 y **no se creó ningún tag**.

## 7. Validación física (pendiente)

Ninguna prueba física se ejecutó. La matriz completa, con los comandos y el criterio, está en
`docs/FINAL_FM1_STABILITY_AND_RELEASE_REPORT.md` §8. Lo que falta, en orden:

1. Una lectura `0x14` en reposo, y otra después de un cuelgue (es la que puede dar causa raíz).
2. Soak de 1 h y de 3 h con sondeo por minuto (`tools/fm1_soak.py`), alternando reposo y actividad.
3. Power cycles: 10 encendidos con estado guardado y 10 en frío.
4. Seis pistas con FX, 12 voces, MIDI IN, secuenciador y grabación, cada uno con su registro.
5. Backup completo de 1 MiB, dos pasadas (`tools/fm1_backup.py`).
