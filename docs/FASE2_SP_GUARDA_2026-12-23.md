# FASE 2 — el SP en el tope del stack de supervisor: que codigo lo recarga o lo pierde

Fecha: 2026-12-23. Version: v3.5.43. Clase de evidencia: **HOST** (tests y lectura de fuentes) y **AC791N**
(build de destino en el corredor). No hay unidad fisica en esta sesion: nada de aqui se afirma sobre el
hardware.

## 1. Los dos casos abiertos

Los informes `#113` y el de `isr_timer5` traian `sp` = `0x01C7BFFC` y `0x01C7BFF0`: cuatro y dieciseis bytes
debajo de `_sstack_top` (`0x01C7C000`). Se leyeron como "el stack del gestor se consumio". No lo es.

## 2. Que codigo puede escribir el SP, leido en el arbol

La busqueda sobre todo `firmware/` responde sin ambiguedad:

| fuente | escritura del SP | cuando |
|---|---|---|
| `hal/fm1_vec.S:14,17` | `[--sp] = {rets}` en los dos stubs fatales | entrada de la excepcion de CPU |
| `hal/fm1_vec.S:24` | `[--sp] = {sp, ssp, usp, icfg, psr, rets, retx, rete, reti}` | el frame del gestor |
| `hal/fm1_vec.S:39` | `{psr, rets, reti} = [sp++]` | salida que nunca corre (el gestor resetea) |
| `hal/fm1_isr.S:10,14` | `[--sp]` / `[sp++]` de una ISR normal | entrada y salida de cada interrupcion |

No hay `alloca`, ni `setjmp`/`longjmp`, ni una sola linea de C que asigne al SP. **Ningun codigo de este arbol
"recarga" el SP por su cuenta.** Lo unico que lo mueve al tope es la entrada de la excepcion, que es del CPU y
ocurre en *toda* captura. Por eso el `sp` de una foto no distingue un caso de otro: siempre vale
`_sstack_top - 4` (o `- 16` si el stub fatal corrio dos veces).

## 3. Que puede perderlo, y como se ve

1. **Desborde por abajo de la ventana de usuario** (`0x01C76900`): el paint de arranque y `stk_used` muestran
   cuanto se uso. Si `usp` cae por debajo de `FM1_USTACK_LO`, es perdida real.
2. **Una escritura salvaje dentro de la banda de stack**: el debug unit la marca (`FM1_DBG_C0/C1`, bit de
   write limit) y `cr_kind()` la nombra `BAD WRITE (GUARD)`.
3. **Un frame corrupto que `rets` vuelve a levantar**: el `pc` de la foto queda fuera de XIP y del codigo en
   RAM, y `cr_kind()` dice `PC OUT OF RANGE`. Ese es el caso de `#113`.
4. **Recursion del dibujo** (`draw_graph`): consume stack de usuario. Si el fallo llega con `usp` dentro de la
   ventana, no hubo perdida: el fallo es otra cosa.

## 4. La guarda nueva (v3.5.43): la clase del SP interrumpido

Bit 4 del campo `nested` (`FM1_CR_USP_SUP`, antes reservado para un marcador de IRQ que nunca se escribio). Se
escribe en el tail de XIP, con dos comparaciones contra numeros que `hal/fm1_irq.h` ya lleva (sin carga en
lazo, sin ventana movida, sin tope ni piso tocado).

| `usp` | bits | la pagina dice | que significa |
|---|---|---|---|
| dentro de `[_ustack_lo, _ustack_top]` | ninguno | (nada) | el fallo interrumpio codigo de tarea en su propio stack |
| dentro de `[_sstack_lo, _sstack_top]` | `USP` + `USP_SUP` | `SP^` | el fallo llego con codigo ya corriendo en el stack de supervisor: una ISR, o un fallo dentro del gestor. **La funcion que la pagina nombra no estaba ejecutando.** |
| en ninguna de las dos | `USP` | `SP!` | perdida real: un `usp` corrupto o un desborde |

Con esto, la proxima foto de los dos casos responde la pregunta que ninguna anterior podia: si `draw_graph`
aparece con `SP^`, el grafico no perdio su stack — el fallo vino de una ISR. Si aparece sin sufijo y con `pc`
fuera de rango, es la escritura salvaje del caso 3. Si aparece `SP!`, es desborde.

## 5. Un defecto que la guarda encontro

La cadena de la pagina decia `(nb & FM1_CR_USP) ? " 2ND SP!"` desde v3.5.39: **afirmaba un segundo fallo
cuando el unico flag era el del SP**, aunque `cr_nested()` fuera falso. Ahora cada flag se lee por separado y
los dos del SP se nombran aparte (`SP^` / `SP!`). El defecto y su arreglo van en el mismo commit.

## 6. Pruebas

- `tests/crash_record_test.c`, bloque 8: las tres clases y la captura completa en cada una.
- `tests/crash_stability_test.py`: el bit existe, el tail lo pone en la ventana de supervisor, `cr_usp_sup()`
  existe, la pagina imprime las dos marcas, y la cadena vieja que decia `2ND SP!` ya no esta.
- Medido en HOST y en el build de destino. El primer intento puso la cadena en la pagina: **`graph (the pages)`
  117 010 / 117 000, 10 B por encima del tope** (run del `target build` sobre `b644c403`). No se movio el tope:
  los textos y sus pruebas se movieron a `main.c` (`core + unattributed`, 140 B libres), que es donde vivian antes
  de la FASE 10, y la pagina paga una llamada. El tail queda en el mismo modulo y su comparacion es la misma.
  La proxima medicion es el `target build` de este commit; sin ese numero la pagina no esta declarada dentro.

## 7. Lo que esta guarda no prueba

No prueba que los reinicios aleatorios terminen. Prueba **que clase de fallo fue** en la proxima captura. Las
dos causas fisicas posibles (un `usp` corrupto y un frame levantado por `rets`) necesitan una unidad que falle
otra vez con esta version grabada.
