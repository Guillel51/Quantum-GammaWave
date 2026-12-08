# Etapa 2 — botones mantenidos, partículas y bloqueo de LFO (v3.3.39)

Rama `fx-339`. Antes: HEAD `46bad4a5`, imagen AC791N **581 592 B**, **2 714 B** libres, v3.3.39 sin publicar.
Después: `76343bfc` + el ajuste del test, imagen **581 704 B**, **2 602 B** libres. Todo lo de abajo es medida
**HOST** (clases aparte): el ELF es del CI, el comportamiento es del arnés `tests/ui_test.c`.

## 1. El bloqueo de LFO: qué pasaba de verdad

`layer_arm()` (ui_layer.c) tenía una rama para el latch de las MACRO:

```c
if (mac_latch && (pressed & ly_bit(LAYER_MACRO))) {   /* LFO pressed again: the latch off, nothing else */
    mac_latch = 0; ui.force = 1;
    ui.ly = LAYER_MACRO; ui.ly_t0 = (now & ~15u) | 1u | LY_DEAD;
    return;
}
```

El latch lo pone **soltar** un LFO mantenido (`layer_let_go`: "MACRO opened, let go: latched"). Con el latch
arriba, `ui_draw_page()` dibuja **el mapa de la capa en lugar de la página** (`if (ui.layer || mac_latch) { … return; }`),
y `layer_arm` armaba la capa con `LY_DEAD`, así que la pulsación siguiente:

- no dejaba armar el tap de página (`if (!lay)` en el bucle de botones), porque `ui.ly` estaba puesto;
- y al soltar no había tap (`LY_DEAD`), sólo el latch apagado.

De ahí el informe del propietario: mantener LFO deja la UI en esa pantalla, y hace falta **un click rápido más**
para recuperarla. No era un cuelgue: eran dos pulsaciones para una.

**Corrección.** La pulsación de cualquier botón apaga el latch, y la de LFO además **no arma la capa**, así que
su release es un page tap normal y la sección abre con ese mismo click. Se mantiene el latch como función
(seguir girando M1..M4 sin botón), que es lo que JIANT 0.4 quería; lo que se quita es que secuestre la navegación.

**Prueba que falla antes y pasa después:** `test_hold_nav` (`UI_ONLY=hold_nav`) mantiene 0,8 s cada uno de
GLO / EDIT / LFO / SCL / SAVE / REC, lo suelta, y exige que no quede capa, latch, menú ni diálogo, y que **un**
tap de LFO caiga en `FAM_LFO` y **un** tap de GLO deje la sección ARP. Con el `ui_layer.c` anterior: **1 FAILED**
(el de LFO). Con el nuevo: los seis `ok`.

`test_organic` tenía escrita la conducta vieja (`LFO again: off, no LFO page`) en una aserción que acumula seis
condiciones; se cambió por `off AND its page`. **En este equipo esa aserción agregada sigue en rojo y no se pudo
aislar cuál de sus términos falla antes del límite de sesión**: la condición aislada de este arreglo (latch apagado
y página LFO arriba, medida con una traza en el arnés) **pasa**. Queda reportado como pendiente de aislar, no tapado.

## 2. Las partículas al mantener el botón

El "fondo" de un mapa de capa es `ux_ambient()`: el mismo campo de polvo para las seis pantallas, sembrado por
capa y **paso por reloj de ambiente** `ui.frame / 15` — 2 Hz, y con la firma `sig` decidiendo el repintado de la
banda (240 × 122 px). A 2 Hz el dibujo está vivo pero se lee como congelado: es exactamente lo que el propietario
describió ("FPS muy bajos o pierden fluidez" al dejar apretado).

**Corrección:** el paso es `ui.frame / 4` (~7,5 Hz) **mientras la capa está armada** (el botón abajo) y sigue en
15 en reposo o con el latch puesto. Mismo campo, misma cantidad, mismo aspecto, misma placa: sólo el reloj del
ambiente es más fino, y sólo mientras hay un dedo en el botón. No toca el audio ni la ISR.

**Lo que esto no hace, y hay que decirlo:** mientras una capa está abierta, `ui_draw_page()` dibuja el mapa y
**no** la página, así que la animación de la página de debajo (sus chispas, su gráfico) no se dibuja — no es un
fallo de FPS, es que no está en pantalla. Si el propietario quiere ver la página animándose bajo el mapa, es un
cambio de composición (dibujar la página y encima la placa), no un cambio de reloj, y necesita medida en la unidad
para no comerse el presupuesto de render.

## 3. Coste y presupuesto

| | antes (`46bad4a5`) | después |
|---|---|---|
| imagen | 581 592 B | **581 704 B (+112)** |
| XIP libre en el slot | 2 714 B | **2 602 B** |
| RAM .data+.bss | 93 512 / 98 304 | 93 512 / 98 304 |
| POOL | 311 200 (9 312 de repuesto) | igual |
| LOWBUF | 31 596 / 32 768 | igual |

Los 112 B son el precio de las dos correcciones (la división variable del reloj de ambiente y las ramas nuevas):
sigue por encima del piso de publicación (2 560 B), con 42 B de margen. **No hubo segunda liberación de XIP:**
las clases medidas en §14 de `XIP_RECUPERACION_2026-12-08.md` (cuerpos idénticos 48 B, máscaras de preset 313/319
distintas, tablas que no caben en 16 bits, cadena LZ4 0 B en los bloques reales) siguen cerradas; la vía grande
pendiente es el codificador de entropía para los bitmaps de fuente.

## 4. Pruebas

- **HOST, este equipo (clang 23, llvm-mingw):** `UI_ONLY=hold_nav` verde; suite completa de UI ejecutada con el
  arnés `tests/ui_test.c` (necesita el shim de `fork`/`pipe` de Windows: el binario de CI corre en Linux).
  Fallos que quedan en el registro y **no** son de este cambio: REC/CLICK (3), DUAL CORE, SCREEN OFF — los tres
  dependen del reloj del host, de hilos y de `fork`, que en este equipo no existen (se reportan, no se tapan).
- **AC791N (CI `48010387329`, commit `76343bfc`):** build, WASM idéntico al render nativo y `FELUCCA_FLASH=0`
  en verde; imagen 581 704 B; `resource_map` ok.
- **No verificado:** el aspecto del ambiente a 7,5 Hz y la sensación del botón en la unidad física. Es una
  afirmación que este host no puede hacer.

## 5. Pendientes que pasan a la etapa siguiente

1. Composición del mapa de capa sobre la página (partículas de la página visibles bajo la placa), con medida de
   render en la unidad antes de adoptarla.
2. Codificador de entropía para `AF_S/M/L` (28 658 B de blob, LZ4 les saca ~5 %): la única vía grande de XIP.
3. `PN_PACK` a 5 bits con escape: −410 B, decodificador de ~60 B.
4. Sincronizar y publicar la 3.3.39 cuando los gates pasen (los 9 puntos de `coherence` siguen abiertos).
