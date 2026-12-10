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

## 3. Lo que se instrumentó en esta fase

`.noinit` está **exactamente** en su límite (15 696 B = `proj_slot` 15 360 + diagnósticos 336), así que el registro
`fm1_crash_t` no puede crecer: los campos nuevos habrían roto una ventana sin margen. Se agregó, en `.bss` (que
tiene 4 224 B libres), `fm1_fault_r[8]` con r0..r7 del marco de la excepción, y la página 1 del reporte ahora
muestra:

- `STACK OUT OF BOUNDS` cuando la marca de agua de la pila supera su propio tamaño (la firma de un desborde).
- `R0 .. R3` del contexto que falló, en hexadecimal.

No se eliminó ninguna línea existente, no se cambió el mecanismo de detección y el reporte sigue terminando en
reset. Coste: 32 B de `.bss` y el código de dos líneas en `main.c`.

## 4. Lo que falta, y por qué se dice

- La **segunda captura** del propietario no está. Cuando llegue, se resuelve con el ELF del firmware que estaba
  instalado y, si no coincide, se repite la tabla anterior con ese ELF.
- Sin el ELF instalado, ninguna resolución de dirección es identificación. Lo que cierra esa brecha es que el
  reporte impreso en pantalla diga la versión y el commit: hasta ahora no los dice.
- No se reprodujo el fallo. Ni en host ni en emulador: no hay escenario reproducible, y no se declara reproducido.
- No hay prueba física. Ningún FM-1 fue flasheado.
