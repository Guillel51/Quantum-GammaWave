# FASE MAESTRA 2/3 — Causas corregidas: IRQ, multicore y watchdog

Fecha: 2026-12-29. Base: `1baf8de7` (Fase 1) + este commit. Clases de evidencia:

| afirmación | clase |
|---|---|
| los defectos y sus correcciones en el código | lectura + diff de este commit |
| la regla de `restore` y el defecto del `static` | **HOST**, compilado y ejecutado (`tests/irq_restore_test.c`, `tests/irq_cross_tu_test.py`) |
| el resto de las pruebas de IRQ y multicore | **HOST** (x86-64, llvm-mingw) |
| recursos (XIP por módulo, NOINIT) | **ELF AC791N** del CI |
| la unidad | **no medida**: no se instaló ni se reinició el FM-1 |

## 1. Defecto D1 — `fm1_irq_restore()` devolvía un número, no un nivel

**Evidencia.** `firmware/hal/fm1_irq.h`:

```c
static inline void fm1_irq_restore(uint32_t d)
{
    fm1_irq_depth = (uint8_t)(d > 255u ? 255u : d);   /* asigna el handle guardado */
    if (!fm1_irq_depth) sti;
}
```

**Causa.** Asignar el handle es correcto sólo si el par está balanceado. Con un handle **viejo** (guardado antes de
que se abrieran otras secciones) la asignación baja la profundidad a un valor menor que el real y ejecuta `sti`
dentro de una sección todavía abierta: la ventana de flash o la publicación de una voz quedan a medias y una ISR
entra en el medio. Es exactamente el caso que el dueño listó como "restauración de un valor obsoleto".

**Cambio.** `fm1_irq_restore` libera **un** nivel y nunca asigna:

```c
(void)d;
cli;
if (fm1_irq_depth) fm1_irq_depth--;
if (!fm1_irq_depth) { csync; sti; }
```

Con pares balanceados el estado final es el mismo que antes (el handle guardado). Con un handle viejo la profundidad
queda en "una menos que ahora", nunca por debajo de la sección más interna. Con un handle por encima del tope no
sube la cuenta, así que nada puede quedar enmascarado para siempre. La saturación en `fm1_irq_off`/`fm1_irq_save` y
el pin del handler (`fm1_irq_depth = 255u;`) siguen como estaban.

**Costo.** Menos código: desaparece el clamp y su constante de 255. Ningún byte nuevo en el camino de audio.

**Prueba que lo reproduce y lo corrige.** `tests/irq_restore_test.c` (HOST, se ejecuta): corre los dos modelos, el
viejo y el nuevo, sobre cinco casos — par balanceado, handle viejo, handle por encima del tope, restore sin nada
tomado, y saturación a 255. El caso "handle viejo" **falla** con la regla vieja (`irqs_on` queda en 1 dentro de una
sección abierta) y pasa con la nueva. Verde también con ASan y UBSan.

**Riesgo residual.** Un llamador que use `restore` para *subir* deliberadamente la cuenta ya no puede hacerlo. En el
árbol no hay ninguno: los cuatro usos (`fm1_flash.h` como `irq_save`/`irq_restore`, `motion.c`, `morph.c`) son pares
balanceados.

## 2. Defecto D2 — el campo `fm1_mc_max_ticks` ocultaba justo la espera que falló

**Evidencia.** `firmware/hal/fm1_multicore.h`, `fm1_mc_wait()`: el máximo sólo se actualizaba en el camino de éxito.

**Causa.** MENU > ABOUT muestra el peor tiempo de job de core 1. La única cifra que decide si el segundo core sirve
es la del job que **no** volvió, y era la que no se escribía: una unidad con core 1 colgado mostraba el máximo de los
jobs buenos.

**Cambio.** En la rama de fallo, antes de `fm1_mc_hold()`: `w = FM1_C1_T4() - t0; if (w > fm1_mc_max_ticks)
fm1_mc_max_ticks = w;`. Dos cargas y una comparación en el camino que ya da core 1 por perdido. El camino de audio
no paga nada.

**Prueba.** `tests/mc_wait_bound_test.py` ahora exige la actualización **dentro** de la rama de fallo (entre la
condición de timeout y `fm1_mc_hold()`).

**Lo que no cambió, y por qué está bien:** `job_us` ya se publica antes de `done` y con `csync`, así que un valor
parcial no se lee; `fm1_mc_job_busy()` exige `fm1_mc_on`, así que un job abandonado no deja la voz diferida para
siempre; y `fm1_mc_run()` rechaza trabajo cuando `fm1_core1_fault.count` no es cero.

## 3. Peligros revisados y cerrados con evidencia (sin cambio de código)

| peligro | evidencia | estado |
|---|---|---|
| El watchdog se alimenta desde una ISR y mantiene viva la unidad con el bucle muerto | `grep fm1_wdt_feed` en todo el árbol: 13 llamadas, **ninguna** en `audio.c`, `fm1_timer.h` ni ningún ISR; todas en bucle principal, editor, almacenamiento, consola y pantalla de crash | **cerrado** |
| Un tercer mecanismo de máscara (`fm1_icfg_set` en motion/morph) reactiva lo que una sección tenía apagado | `fm1_icfg_set` sólo se usa en `fm1_irq_enable_all`; `motion.c`/`morph.c` usan `fm1_irq_save/restore` | **cerrado** (el comentario viejo mentía; corregido en Fase 1) |
| El contador se duplica por unidad de compilación | ELF: un solo `fm1_irq_depth` (`01C7C001`, 1 B, `b`) y `tests/irq_cross_tu_test.py` demuestra la regla | **cerrado en Fase 1** |
| Saturación, underflow y read-modify-write fuera del mask | `tests/irq_guard_test.py`, `tests/irq_priority_test.py`, `tests/irq_restore_test.c` (300 tomas → 255; 255 sueltas → 0) | **cerrado** |
| Un job que core 1 nunca termina bloquea el audio | dos cotas (TIMER4 8 ms y conteo de spins), ambas probadas en `tests/mc_wait_bound_test.py`; `fm1_mc_run` rechaza el solapamiento | **cerrado por diseño, probado en host** |

## 4. Recursos (ELF AC791N del CI de este commit)

| ventana / módulo | antes (`3fa0167e`) | después (`b5a894a0`, ELF de CI) | Δ |
|---|---:|---:|---:|
| `core + unattributed` | 60 778 / 60 700 | 60 778 / 60 700 | 0 |
| `graph + sequencer` | 66 822 / 67 200 | **66 784** | **−38** |
| `ui (the rest)` | 132 886 / 132 890 | **132 852** | **−34** |
| `storage + ota` | 19 590 / 19 600 | **19 552** | **−38** |
| `graph (the pages)` | 117 020 / 117 020 | 117 020 / 117 020 | 0 |
| `noinit` | 15 652 / 15 696 | 15 652 / 15 696 | 0 |
| `.ram_text` usado | 3 848 | 3 848 | 0 |

D1 **quitó 110 B** de XIP en tres módulos (los llamadores de `irq_save/restore` ya no cargan el clamp ni su 255), y
D2 no costó un byte en `core + unattributed` porque sus dos cargas entraron dentro del código que la rama de fallo ya
tenía. El `target build` sigue rojo por el mismo +78 que ya existía antes de la Fase 1: no hay release.

D1 **quita** código (el clamp) y D2 **suma** dos cargas y una comparación en `core + unattributed`, que ya estaba
+78 sobre su cap desde antes de esta fase. La fase no mueve ningún presupuesto, piso ni reserva.

## 5. Lo que esta fase NO resolvió, con causa técnica precisa

- **El cuelgue de v3.6.3 sigue sin familia demostrada.** No hay dato nuevo: la unidad no se tocó. Falta una captura
  con la marca `/IRQ` y la fila de familia, que existe en el árbol desde v3.6.8 y no está instalada.
- **La excepción de CPU de v3.6.0** tiene instrucción (`draw_graph+0x208`, `[sp+8] = r2`) y retorno válido
  (`graph_h+0x6`), pero el registro es PART: sin `STKT` no se puede decir si la palabra devuelta era válida.
- **El stack real de core 1** no se midió en la unidad. En host, `fm1_c1_stk_report()` y la consola lo dan; en la
  unidad sólo con una captura `c1stack`. El intento de pintarlo desde core 0 (v3.6.6) falló cuatro gates y no se
  repitió.
- **XIP: 0 B liberados** en esta fase. La banda ideal sigue con su deuda y `core + unattributed` sigue +78; el gasto
  está en archivos que ningún módulo nombra, no en `main.c` (docs/FASE3_INTEGRAL_STABILITY_AND_PENDING_WORK.md §12).
- **DMA/ALNK0:** no se agregó instrumentación nueva porque la existente (`felucca_dbg.halves`, `timer_irqs`,
  `t5_nested_ticks`, `PK`) ya separa llegada de ISR, mitades y nesting; separar "mitad confirmada por DMA" de
  "contador software" necesita un registro del periférico que no está mapeado en este árbol y no se inventa.

## 6. Tests corridos en esta fase (HOST)

```
tests/irq_restore_test.c        ok  (nuevo, ejecutado; ASan + UBSan limpios)
tests/irq_cross_tu_test.py      ok
tests/irq_guard_test.py         ok
tests/irq_priority_test.py      ok
tests/irq_depth_boot_test.py    ok
tests/mc_box_test.c             ok
tests/mc_selftest_test.c        ok
tests/mc_join_test.c            ok
tests/mc_wait_bound_test.py     ok  (exige ahora el registro de la espera fallida)
tests/mc_busy_test.py           ok
tests/hang_capture_test.c       ok
tests/hang_family_test.c        ok
tests/crash_part_test.c         ok
tests/crash_stability_test.py   ok
tests/crash_family_page_test.py ok
tests/persistence_test.c        ok  (16/16 + reintento)
```

No corridos: `./build.sh` (pi32v2 es un ELF de Linux), `web/emu/build.sh` (sin emsdk), y nada sobre la unidad.

## 7. Para la prueba física (no ejecutada)

1. Candidato: el firmware de este árbol, con su ELF y su MAP del CI del mismo commit (`ac791n-<sha>` y
   `resources-<sha>`).
2. Antes de instalar: backup verificado de las secciones A/B/C/D y de los presets. **No** se escribió flash.
3. Captura que se busca: la misma familia de v3.6.3 (bucle, TIMER5 y audio parados juntos) con la fila SP diciendo
   `MASCARA` o `CHIP DETENIDO`, y `DBG` != 0 si core 1 seguía vivo. Con eso la familia queda separada en la primera
   foto.
4. Si aparece una excepción de CPU: foto de la página 2 (`TR` y `STKT`) además de la 1.
