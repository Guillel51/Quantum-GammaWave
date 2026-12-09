# Tipografía Quantum 3D (2026-12-09)

## Qué se cambió

**Un solo punto de paso.** Toda la UI dibuja texto por `cv_text_flags` (`firmware/src/gfx.c`), así que la
profundidad se añade ahí y no en cada pantalla:

- `cv_text_face` es el cuerpo que ya existía (la cara al pen que pide el llamador);
- `cv_text_flags` pinta primero la **sombra** (la misma cadena un paso abajo y a la derecha, mezclada 22 % hacia
  su color de cara) y después la cara;
- la **cresta** (la misma cadena una fila arriba, mezclada 45 % hacia el color de texto de la paleta) se pinta
  solo en la cara L (28 px): los títulos;
- las pasadas de relieve son **silenciosas** (`cv_quiet`): su caja de tinta es la de la cara, así que el lint de
  alineación mide cada palabra una vez y no dos.

No hay atlas nuevo, ni tabla por estilo, ni buffer extra: los tres pases leen los mismos glifos y la misma
caché de rampas `(tinta, fondo)`.

**Jerarquía.**
- valores y nombres en la cara M: sombra (aparecen sólidos, "por encima" del panel);
- títulos L: sombra + cresta;
- etiquetas y unidades en la cara S: **planas**, que es lo que las hace retroceder frente al valor;
- el nombre de la página en el pie conserva su cara de 12 px (una cara mayor rehace todos los anchos de esa
  fila) y sube de rango por la luz: cresta del relieve y una regla encendida de su propio ancho debajo.

**Respuesta del control.** La tarjeta ya encendía etiqueta, valor y gauge en `T_ACCENT` mientras el knob se
movía (`ui.hot_col` / `ui.hot_t`). Ahora además toma una cresta encendida bajo su borde superior mientras dura
ese estado: la respuesta es relieve, no solo color, y se lee igual en un panel gris o a pleno sol. Es una fila
y solo mientras el knob gira.

**ARP.** La fila de GATE/SWING/PROB repetida y la palabra ORDER se retiraron de la página de ARP (sus valores
están en las tarjetas), y el espacio que dejan lleva los chips y el teclado a su sitio: la página no se pisa.

## Medición de coste (HOST x86, `ui_render --cost`, mejor de 30)

| pantalla | antes | después | delta |
|---|---|---|---|
| HOME 1/5 MAIN | 818 µs | 925 µs | +13 % |
| HOME 3/5 OVERVIEW | 642 µs | 864 µs | +35 % |
| MIXER | 678 µs | 850 µs | +25 % |

El primer intento aplicaba sombra **y** cresta a toda cara ≥ 15 px y costaba +22 % / +32 %; la cresta se limitó
a los títulos L y el coste bajó. El relieve se paga en píxeles de texto, no en RAM ni en XIP de datos. La ruta
de audio, el ISR y el repintado por firma de cada página no cambian: una página quieta sigue sin redibujarse.

## Recursos

El código nuevo son dos llamadas y dos comparaciones (≤ ~150 B de XIP). Dentro de la misma fase se retiraron
la fila de medidores de ARP y la línea ORDER (código y cadenas), que devuelven parte de ese coste. El número
neto lo da `target.yml` del commit; se anota cuando el run termina.

## Verificación

- Render HOST antes/después: HOME, MIXER, FX (QUANTUM y ECLIPSE), MONO y PAPER, ARP, DLY.
- `python3 tools/gen_ui_palettes.py --report`: 0 fallos de contraste.
- Lint de alineación y barrido completo (`ui_render build/ui_new build/ui_slot`): ver el resultado anotado
  abajo.
- `target.yml`: XIP, RAM, POOL, LOWBUF, reach.

**No verificado:** el panel físico del FM-1 (sin unidad en esta sesión); todo lo anterior es render HOST.
Las capturas de `assets/screenshots/` y el sitio no se regeneraron en esta sesión.
