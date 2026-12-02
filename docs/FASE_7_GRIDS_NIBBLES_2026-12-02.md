# FASE 7 (2026-12-02) — Los grids de batería, a nibbles

Versión `v2.42.19`. Evidencia: **build AC791N** (ELF, mapa y checks) y comparación programática de las tablas antes y
después; ninguna medida es de una unidad FM-1.

## El problema

El suelo de XIP es 2 048 B libres. `v2.42.18` lo dejaba en **1 334** (714 B por debajo), y cada gráfico nuevo se
pagaba de ese margen. La palanca que el usuario pidió (GENRE/DSTYLE/RECIPE/GP indexados) valía ~250 B: no alcanzaba.

## Lo que se hizo

`DM_PAT` (116 líneas) y los cinco pools de percusión (`HAT`, `OH`, `RS`, `CB`, `TM`, 28 líneas) eran **144 cadenas de
17 B**: dieciséis pasos de texto más el NUL. Ahora son `uint8_t[144][8]`, **un dieciseisavo por nibble**:

- `'.'` → 0, el dígito → su valor, `'X'` (acento, 255 de nivel) → 10;
- un grid vacío marca su primer nibble a **15**, que es como `GP_USED()` distingue "esta línea no existe" de "esta
  línea empieza en silencio" — el `map[l][0]` de antes era el carácter, así que `'.'` también contaba como verdadero.

Los únicos lectores estaban en `gen_drums` (`gen.c`): `GP_NB()` saca el paso y `glevel_n()` da el nivel directamente
del nibble, sin pasar por carácter. **No hay otro lector en el árbol.**

## Antes / después

| | antes (v2.42.18) | después (v2.42.19) |
| --- | --- | --- |
| constantes en XIP | 112 424 B | **110 852 B** (−1 572) |
| código en XIP | 465 756 B | 465 816 B (+60: los dos helpers) |
| **libre en la ranura** | **1 334 B** | **2 846 B (+1 512)** |
| suelo de XIP | 2 048 B — **fallaba por 714** | 2 048 B — **cumple, sobran 798** |
| `.data+.bss` | 93 020 B | 93 328 B (+308) |
| libre de RAM | 5 284 B | **4 976 B** (suelo 4 096) |

Lo último no es crecimiento: es el intercambio que hizo falta para que el alcance de llamadas volviera a pasar.

El código nuevo dejó el alcance en 8 136 B (suelo 8 192), así que `RAMTEXT` tenía que subir **64 B**, y para eso la
ventana necesitaba 38 B libres que no tenía. Se movieron dos arrays fríos, uno en cada sentido:

- `motion_base` (`motion.c`, 1 270 B de valores base del patch) **salió** de `.bss.ramdata`: sólo se escribe al cargar
  un patch y lo lee el editor, no necesita la ventana rápida;
- `cv_rowh` (`gfx.c`, 960 B de hashes de fila del compositor) **entró** en ella: son bytes que la RAM principal le
  devuelve a la ventana.

Con eso `RAMTEXT` sube a `0x01C73CC0`, largo `0x2B40`, y el alcance queda en **8 200 B de 8 192**. La RAM principal
paga 310 B netos y sigue **312 B por encima de su suelo**.

## Verificación

- Las **144** tablas se decodificaron desde el fichero nuevo y se compararon carácter a carácter con las cadenas del
  commit anterior: **0 discrepancias**, incluidos los grids vacíos.
- `build.sh --release 2.42.19` con todos los checks en verde: imagen **581 460 de 584 306**, RAM `.data+.bss`
  **93 328 de 98 304**, pool (10 016 de spare), LOWBUF (30 196 de 32 768) y alcance de llamadas **8 200 B de 8 192**.
- `resources_test`: XIP **2 846 B libres** (suelo 2 048) y RAM **4 976 B libres** (suelo 4 096), los dos en verde.
- `resources_test`: el suelo que fallaba ya cumple.

## Lo que queda

El alcance de llamadas desde RAM queda con **8 B de margen**: es el siguiente número que se rompe con cualquier
gráfico nuevo, y esta vez resolverlo ya no es mover la ventana (le quedan 272 B) sino mover otro array frío a su
sitio. El suelo de XIP, el que bloqueaba los gráficos, tiene ahora **798 B de aire**. Para los gráficos que vienen (Voice Monitor, Modulation Flow,
Spectral Motion, Track Activity, Parameter Motion) hay margen de imagen por primera vez en varias versiones: 798 B
sobre el suelo.
