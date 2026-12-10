# FASE 6 — estabilidad, la captura de `BRANCH TRACE` y el margen preventivo (2026-12-10)

Este documento registra lo que se investigó, lo que se midió y lo que **no** se pudo demostrar con la evidencia
disponible. La regla del repositorio se respeta: ninguna afirmación de hardware, y ninguna causa inventada.

## 1. Qué genera la pantalla de la captura

La pantalla es la segunda página de `fm1_fault()`, en `firmware/src/main.c`:

1. `firmware/hal/fm1_vec.S` guarda el marco de la excepción (r0..r15, `reti`, `rete`, `retx`, stub, `psr`,
   `icfg`, `usp`, `ssp`, `sp`, `rets`) y llama a `fm1_fault_c()` (`firmware/hal/fm1_irq.h`).
2. `fm1_fault_c()` llena `fm1_crash` (tipo en `firmware/hal/fm1_crash.h`, sección `.noinit`), añade una entrada al
   registro persistente y llama a `fm1_fault()`.
3. `fm1_fault()` para el audio, despierta el panel, dibuja la página 1 (`GAMMAWAVE CRASH`: causa, vector, núcleo,
   etapa, `pc`, `rets`, `emu`/`dbg`, `sp`, pila, arranque, reset), espera 3,5 s, dibuja la página 2
   (`BRANCH TRACE`: `etm[0..3]`, `pc`/`rets`, página/`home`, `psr`/`icfg`, eventos) y reinicia.

La captura del propietario es la **página 2**. La página 1, que lleva `CAUSE`, `VEC` y `STK`, no está en la foto:
sin ella no hay causa declarada por el firmware.

## 2. Resolución de las direcciones (hipótesis, no identificación)

No existe el ELF del firmware instalado en la unidad. Se usó el ELF real de CI del commit `6a78363c` (artefacto
`ac791n-6a78363c`, base XIP `0x02000000`) **solo como hipótesis**, como indica el pedido.

| Dato de la captura | Símbolo más cercano en `6a78363c` | Desplazamiento |
|---|---|---|
| `ETM0 02005B92` | `rec_release` (`firmware/src/seq.c`) `0x02005ADE` | +0xB4 |
| `PC 02005B96`   | `rec_release` `0x02005ADE` | +0xB8 |
| `ETM1 02070973` | `graph_diag` (`firmware/src/ui_graph.c`) `0x02070484` | +0x4EF |
| `RETS 0207097E` | `graph_diag` `0x02070484` | +0x4FA |
| `ETM2 02000988` | `cv_begin` (`firmware/src/gfx.c`) `0x0200093E` | +0x4A |
| `ETM3 0200099A` | `cv_begin` `0x0200093E` | +0x5C |

**Por qué esto no es la causa.** En el ELF de `6a78363c` las instrucciones empiezan en direcciones múltiplos de 4
(por ejemplo `2005b94` y `2005b98`), y `PC 02005B96` cae entre las dos: un `pc` de 16 bits de una instrucción de
32. Un `PC` que no cae en el comienzo de una instrucción no puede ser el contador de este binario. Además el salto
que pide la traza (`graph_diag` llamando a `rec_release`, que es una función del secuenciador, y `cv_begin`
apareciendo en la misma traza) no corresponde a ninguna cadena de llamadas real del dibujo. Conclusión honesta:
**el firmware instalado no es el del commit `6a78363c`, y estas direcciones no identifican funciones.** Quedan como
hipótesis de trabajo, no como identificación.

Lo que sí se puede decir, y solo como indicio: las cuatro direcciones caen en código de dibujo y del secuenciador,
nunca en la tabla de vectores ni en `0x0`, y el `psr` de la captura (`00000002`) es un estado de excepción normal,
no un `psr` con el bit de modo usuario. Nada de esto demuestra un desborde de pila.

`EVT 0000000A` es el contador de eventos de `felucca_dbg` (diez desde el arranque) y la línea de códigos muestra
`ENG PST` repetido, es decir el último evento útil fue un cambio de preset de motor. Es consistente con un cambio
de pantalla/preset, pero no es prueba de nada: el anillo guarda los últimos ocho códigos y no lleva tiempo.

El rótulo `CFG` de la captura no es del árbol actual: la línea imprime `PSR ........ ICFG ........` desde
`bce2848d` (antes de v2.30.0) y nunca existió sin la `I`. Se toma como lectura de la foto (la `I` pegada al borde)
y no como diferencia de versión.

## 3. La instrumentación: medida y retirada

Se agregó `fm1_fault_r[8]` en `.bss` (32 B, de los 4 224 libres) con r0..r7 del marco de la excepción, y la página 1
del reporte pasó a mostrar `STACK OUT OF BOUNDS` cuando la marca de agua de la pila supera su tamaño, más una línea
con `R0 .. R3`. `.noinit` no creció: está exactamente en 15 696 B (15 360 de `proj_slot` + 336 de diagnósticos).

**Se retiró, y el motivo está medido.** El build AC791N del commit `d5ca2018` (run `target.yml` 48585260794) falló el
gate por módulo:

```
    core + unattributed      60540 /  60400 B    -140  FAIL
```

El código de las dos líneas cuesta **148 B de XIP** en el módulo `core + unattributed`, que venía con **8 B** de
margen. La ventana de código no puede pagar esa instrumentación sin recuperar bytes en ese mismo módulo, y no se
mueve un cap ni se traslada un costo entre módulos para taparlo. Los tres archivos volvieron al estado de
`d5ca2018^`: el reporte sigue como estaba, con la captura de `.bss` fuera.

**Cómo entra en la próxima ronda, sin crecer:** reemplazar la línea `EVT n` de la página 2 (un contador que ya se
puede leer en `BOOT` de la página 1) por la línea de registros, que reusa su misma llamada de dibujo. Esa versión
se estima en **+40 B** en vez de +148 y entra con el margen que quede; se mide en `target.yml` antes de decir
nada más. La captura en `.bss` (`fm1_fault_r`) es gratis en espacio y vuelve con ella.

Lo que sí queda de esta fase es la investigación de §2 y el desglose de RAM de `docs/RAM_SYMBOLS_2026-12-10.md`.

## 4. Lo que falta, y por qué se dice

- La **segunda captura** del propietario no está. Cuando llegue, se resuelve con el ELF del firmware que estaba
  instalado y, si no coincide, se repite la tabla anterior con ese ELF.
- Sin el ELF instalado, ninguna resolución de dirección es identificación. Lo que cierra esa brecha es que el
  reporte impreso en pantalla diga la versión y el commit: hasta ahora no los dice.
- No se reprodujo el fallo. Ni en host ni en emulador: no hay escenario reproducible, y no se declara reproducido.
- No hay prueba física. Ningún FM-1 fue flasheado.
