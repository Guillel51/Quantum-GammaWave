# FASE ADICIONAL 4 — Los breadcrumbs, puestos a trabajar

Bump incremental sobre `v2.42.3`: **`v2.42.4`**. No se abre la 3.0, no se oculta la pantalla roja y no se
desactiva ninguna protección. Todo lo de aquí son medidas de host x86; nada de esto es una prueba sobre la unidad
(AGENTS.md §4).

## Qué se buscaba

Usar el anillo de ocho códigos que la FASE ADICIONAL 3 añadió para **hallar la causa** de la pantalla roja: armar un
escenario de host que reproduzca las transiciones que el anillo registra (preset `PST`, motor `ENG`, modelo de FX
`FX`, voz robada `VOI`, pantalla `SCR`, transporte `TRA`) bajo carga real de audio, y si el fallo no aparece, decir
qué evidencia falta de la unidad y cómo leerla con `crash`.

## Resultado en una línea

El escenario existe (`tests/crash_trace_test.c`, 14/14 PASS, ASan+UBSan limpio) y **en el camino encontró que los
breadcrumbs no podían servir para lo que se habían añadido**: dos defectos los dejaban vacíos justo cuando hacía
falta leerlos, y un tercero hacía que el rastro no sobreviviera al reinicio. Los tres están corregidos y medidos. El
fallo de la unidad **no se reproduce en el host**: al final está la evidencia que falta y cómo obtenerla.

## Defecto 1 — el FX latía: el anillo era `FX FX FX FX`

En `fx.c` el breadcrumb del modelo de FX quedó **fuera** del `if` que aplica el cambio:

```c
if (fx.ct_fade == 2u)
    fx.ct_ty = ty;
    dbg_evt(DBG_EV_FXTYPE);   /* sin llaves: esto corría en TODOS los bloques */
```

Sin llaves, la llamada no dependía del `if`: se ejecutaba en cada bloque (43 por segundo a 44.1 kHz y 32 muestras).
Con ocho ranuras, en un bloque el anillo ya era `FX FX FX FX FX FX FX FX`: el preset, el motor, la voz robada y la
pantalla a los que siguió el fallo **ya no estaban** cuando la pantalla roja los iba a imprimir. El breadcrumb estaba
grabando el latido del audio, no lo que se había pedido.

Corrección: las llaves, y el código sólo cuando el modelo **cambia de verdad** (`fx.ct_ty != ty`), no cuando el dip
termina sin cambio (una petición cancelada a mitad).

## Defecto 2 — la ráfaga de voces robadas expulsaba el resto

Un acorde que roba doce voces escribe doce `VOI` seguidos y se lleva las ocho ranuras. Medido con el anillo tal como
estaba (sin coalescer), leyendo el rastro después de la secuencia de cierre del escenario:

```
ENG PST SCR VOI VOI VOI VOI TRA        <- el FX y el PST del preset se habían perdido
```

Corrección: `dbg_evt()` **no gasta ranura repitiendo el código que ya tiene el último**. Un rastro es "esto, después
esto"; doce veces lo mismo no añade nada y sí quita sitio. `evt=` cuenta breadcrumbs registrados, no llamadas. Con
la corrección, la misma secuencia:

```
FX PST ENG PST SCR VOI TRA
```

Coste: un `store` de un byte más por evento (los eventos son raros: preset, motor, modelo, pantalla, robo,
transporte).

## Defecto 3 — el rastro no sobrevivía al reset

`dbg_evt_ring` vive en `.bss`, que se borra al arrancar. La pantalla roja lo mostraba durante los 7 s antes de
reiniciar, pero **el registro `fm1_crash` sí sobrevive** (`.noinit`) y su línea `evt=` salía siempre
`evt=0 --- --- ---` después del reinicio; un cuelgue (reset por watchdog) ni siquiera llega a la pantalla roja, así
que ahí no quedaba rastro alguno.

Corrección: los mismos nueve bytes se escriben también en `.noinit` (`dbg_evt_past[8]`, `dbg_evt_past_n`, una magia
`'E'` para no leer como rastro la RAM sin inicializar de una placa nueva). La consola imprime `evtlast=` cuando el
anillo vivo está vacío y hay rastro persistido, para que no se confunda con lo que está pasando ahora. Coste: 9 B de
`.noinit` y dos `store` por breadcrumb.

## Defecto 4 — la pantalla, en un solo sitio

El bucle principal de `main.c` tenía su copia de las tres líneas del cambio de pantalla y el escenario de host habría
tenido otra. Ahora `dbg_evt_page(page, &last)` vive en `core.h` y **los dos llaman al mismo código**: lo que el
anillo guarda tras un cambio de pantalla es el código del firmware, no una reimplementación.

## El escenario

`tests/crash_trace_test.c` (incluye `tests/ui_test.c`, que ya trae `hostsim.c` + `ui.c` + `voice.c` + `fx.c` +
`seq.c`, los mismos fuentes que el firmware). 14 checks:

**1. El mecanismo.** Ocho ranuras y un contador que sólo crece; las ocho últimas en orden; las cuatro que imprimen
la pantalla roja y `crash` son las últimas cuatro; con menos de cuatro eventos el resto de la línea es `---` y no
bytes de un fallo anterior; `cr_evt_short()` nombra los doce códigos y sólo esos; **el rastro sobrevive a un reset
que borra `.bss`** y una `.noinit` vieja no se lee como rastro.

**2. La tormenta.** 400 rondas × 8 bloques = 3 200 bloques (≈ 2.3 s de audio) con **cinco pistas** y las doce voces
vivas: preset en una pista sonando, motor en otra, los dos modelos de FX (`G_CTYPE`, `G_RTYPE`), cambio de pantalla,
robo de voces (dos ventanas de doce notas) y el transporte parando y arrancando. En cada bloque: ninguna voz sonando
fuera del pozo, el slot inerte (`VDEAD`) nunca suena, ningún índice de motor fuera de rango, la mezcla dentro de 16
bits, `fx_bad` nunca puesto y el lazo del delay bajo su guardia.

**3. El rastro.** Una secuencia de cierre determinista deja `FX PST ENG PST SCR VOI TRA` en las últimas ranuras, y
la tormenta por sí sola alcanza los seis sitios (no sólo el cierre).

### Prueba de regresión

Con el defecto 1 reintroducido, el test **falla**: el rastro leído es `PST ENG PST ENG PST SCR VOI TRA` (sin `FX`) y
la tormenta no alcanza los seis sitios. Con el defecto 2 reintroducido, falla con `ENG PST SCR VOI VOI VOI VOI TRA`.
Los dos fallos se vieron con el binario y la corrección se midió con el mismo binario.

## Dos herramientas que contradecían el release anterior

La suite completa, al correrla para esta fase, estaba **roja por dos motivos que no eran de este cambio**:

- `tests/reverb_test.c` seguía afirmando el comportamiento que la FASE ADICIONAL 3 sustituyó a propósito: "FEEDBK
  120 crece y se sostiene, saturando" y "con TONE en los extremos el lazo autooscila". Desde `v2.42.3` la ganancia del
  lazo está topada en 32 000/32767, así que 100 y 120 comparten techo y la cola **siempre decae** (medido ahora:
  −8.3 dB a los 6 s en 100 y en 120, pico 19 412; los repetidores bajan 14 673 → 10 387 en 2 s). Las tres lecturas
  se reescribieron para afirmar el invariante que existe —0..80 bit a bit igual, 100 una cola larga que no se corta y
  decae, 120 el mismo techo, nunca fuera de escala completa, TONE en los extremos crece pero el guardia lo acota— en
  lugar de afirmar el que se eliminó. No se aflojó una afirmación para tapar un fallo: la afirmación nueva es la que
  el release mide.
- `tests/ui_pixels.txt` cambió en **48 frames, y los 48 son las pantallas que llevan la versión** (`splash`,
  `about`, `about_rec`): el salto `v2.42.3` → `v2.42.4`. Se rebasó y se verificó que quedan **3 465 frames idénticos**
  (`ui_pixels.py`: 0 cambiados, 0 desaparecidos, 0 nuevos). Nada más cambió en píxeles: ni un icono, ni una pantalla
  nueva, ni una alineación.

- `tests/lfo_test.c` medía el coste de `lfo_wave()` con 100 000 llamadas y `clock()`: una llamada cuesta ~0.1 µs y el
  reloj tiene un tick de 1 µs, así que la medida se cuantizaba a **0.0 o 100.0 ns** y la comprobación (`ns1 < ns0 +
  60`) se ponía roja según de qué lado del tick cayera cada ventana. La ventana pasó a **dos millones de llamadas**
  (~0.2 s, cuatro órdenes de magnitud sobre el tick): mide 5 ns por llamada y la diferencia da 0 o −5 ns, estable en
  tres corridas. No se movió el umbral.

### El golden, el nivel de optimización y el UB que queda

`tests/golden.txt` estaba sin tocar desde `v2.42.1`. Con el perfil de la suite (`-O1 -Wall`) **13 de los 320 renders
cambiaron** —los plucks y campanas de ANALOG/PHASE/LOFI, los que llevan el delay en su cadena— y siguen cambiando
respecto de lo que la suite midió entonces: el cambio de sonido es el del tope de ganancia del delay de `v2.42.3`, que
también obligó a reescribir `reverb_test`. Se rebasaron los 13 (una línea cada uno) con `GOLDEN_UPDATE=1` y la
corrida siguiente da 0 cambiados.

Pero al comprobarlo apareció algo que no es de esta fase y no se tapa: **el render no es idéntico entre `-O1` y
`-O2`**. El DSP no usa coma flotante (`voice.c`, `fx.c`, `dsp.c`: cero `float`), así que dos niveles de optimización
que dan bits distintos sobre aritmética entera son **comportamiento indefinido**. `regress` compilado con
`-fsanitize=undefined,bounds` lo nombra, y todo es anterior a esta fase:

- `firmware/src/eng_analog.c:138` y `:26` — `left shift of negative value`;
- `firmware/src/eng_lofi.c:245` — `left shift of negative value`;
- `firmware/src/fm6_core.c:591` — `signed integer overflow` (`251990016 - -2133460104`).

No se corrige aquí: es una fase propia (los cuatro sitios son del motor, no del registro de fallos) y queda anotado
como el siguiente candidato real para la pantalla roja, porque el UB de verdad es justo lo que cambia el sonido según
cómo se compile. El `golden.txt` queda grabado con el perfil de la suite, que es el que la suite compara.

### El presupuesto del IRQ del temporizador, medido en los dos árboles

`tests/target_budget.py` marca `fm1_timer5_irq` **sobre presupuesto**: 1138 instrucciones, 630 en bucles, 2 divisiones,
19 llamadas, coste **1384** contra un presupuesto de **500** (+177 %). Para saber si era de esta fase se compiló el
commit anterior (`2a745399`, v2.42.3) en un worktree aparte y se midió su propio `felucca.dis`:

```
v2.42.3: fm1_timer5_irq  1138 instructions, 630 in loops, cost 1384 (budget 500) OVER BUDGET (+177 %)
v2.42.4: fm1_timer5_irq  1138 instructions, 630 in loops, cost 1384 (budget 500) OVER BUDGET (+177 %)
```

Idéntico hasta la instrucción: **no es de esta fase**. La línea base del presupuesto es de `v2.29.1` y el IRQ creció
2.8× desde entonces. No se toca el presupuesto (moverlo sería tapar el rojo): queda como fase propia.

## Medidas (host x86)

| Medida | Valor |
|---|---|
| `tests/crash_trace_test.c` | **14/14 PASS** |
| ASan + UBSan (mismo test) | limpio |
| Bloques de la tormenta | 3 200 (400 rondas × 8) |
| Pico de mezcla | 23 055 (dentro de 16 bits) |
| Breadcrumbs registrados en la corrida | 521 (`evt=`) |
| `fx_bad` | 0 |
| Voces fuera del pozo / slot inerte sonando | 0 / 0 |
| Coste en RAM | 9 B de `.noinit` |

## Lo que NO se midió — y la evidencia que falta de la unidad

Todo lo de arriba es host. El fallo de la unidad no se reproduce aquí y el escenario no puede decir nada sobre él.
Lo que falta, y cómo leerlo:

1. **Foto de las dos páginas de la pantalla roja** (7 s, antes de que reinicie). Página 1: `CAUSE`, `VEC`, `CORE`,
   `STAGE`, `PAGE`, `PC`, `RETS`, `EMU`, `DBG`, `SP`, `STK s/ss USED %`, `BOOT n`, `UP s`, `EARLY`, `RESET`. Página 2:
   `ETM0..ETM3`, `PC/RETS`, `PAGE/HOME`, `PSR`, `ICFG`, **`EVT n`** y la línea de cuatro códigos.
2. **Después del reinicio, por USB serie**: MENÚ > USB SERIAL ON y el comando `crash`. Imprime `count`, `cause`,
   `core`, `vec`, `pc`, `rets`, `emu`, `dbg`, `sp`, `psr`, `uptime_ms`, `early`, `stage`, `page`, `nested` y — desde
   esta fase — **`evtlast=`** con los cuatro últimos códigos del run que terminó (antes salía `evt=0 --- --- ---`,
   porque el anillo estaba en `.bss`).
3. **Las condiciones del fallo**: qué preset, motor, modelo de FX y pantalla había; si había MIDI conectado; si el
   transporte corría; cuántos segundos después del encendido; y el `RESET` (un `WATCHDOG` es un cuelgue, no una
   excepción: no hay página roja y `crash` con `HANG (WDT)` + `evtlast=` es la única evidencia).
4. **Si `count` sube** entre encendidos (un fallo repetible) o se queda en 1 (uno solo).
5. **Lo que ninguna herramienta de host puede dar**: el `PC`/`RETS`/`SP`/`ETM` reales, el `STK` usado, el core que
   falló y el reloj/tensión con que corría.

Cómo se lee: si `EVT`/`evtlast=` trae `PST`, `ENG` o `FX` inmediatamente antes de `SCR`/`VOI`, el fallo sigue a un
cambio de sonido y la reproducción debe ir por ahí (el escenario de esta fase ya cubre esas transiciones en el host
sin fallar: apunta a algo que sólo la unidad tiene — reentrada del ISR de audio con una carga de preset, pila, o el
core 1). Si trae `TRA` o `VOI` al final, el fallo sigue al secuenciador. Si trae `--- --- ---` a pesar de haber
manipulado el instrumento, el rastro no llegó a escribirse: eso también es información (el fallo ocurrió antes de
cualquier transición, o en el arranque: mirar `EARLY` y `RESET`).

## Pendiente (pasa a la fase siguiente)

- El fallo de la unidad **no está corregido**: no se reprodujo. Lo que hay es un escenario que descarta las
  transiciones en el host y una vía de evidencia que ahora sobrevive al reset.
- Sin unidad, ni ETM ni `STK` se pueden medir aquí.
