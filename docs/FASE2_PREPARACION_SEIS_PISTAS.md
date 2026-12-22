# Seis pistas — qué cuesta una más y qué la frena

Clase de todas las cifras: **AC791N, estático**, leídas del artefacto `ac791n-c39c103c…` del corredor (su ELF y su
`resources.json`) con `tools/budget.py` y `tools/part_cost.py`. No hay ninguna cifra de la unidad física: sin ella no
se midió carga por núcleo, ni ciclos, ni stack en ejecución, ni audio.

## Lo que cuesta una pista

| concepto | bytes | ventana |
|---|---|---|
| `trk` | 2 008 | RAM |
| `eng_arena` | 1 216 | RAM |
| estados sueltos de la pista | 196 | RAM |
| `comb_buf` (COMB del filtro auxiliar) | 1 024 | POOL |
| un slot más de `VPOOLN` | 200 | POOL |

**Una parte más: 4 448 B**, de los cuales 3 420 B son RAM (`part_cost.py` los separa porque `vpool` y `slot_arena`
escalan con `VPOOLN = NVOICE + NPART`, no con `NPART`).

Una voz cuesta 200 B: 104 B de `vpool` y 96 B de `slot_arena`. Las 12 voces compartidas no cambian con la sexta pista.

## Las ventanas hoy, y con seis partes

| ventana | hoy / total | libre | piso | con 6 partes | margen sobre el piso |
|---|---|---|---|---|---|
| `.data+.bss` | 88 636 / 98 304 | 9 668 | 4 096 | 92 060 | **2 148** |
| POOL | 313 696 / 327 680 | 14 004 | 8 192 | 314 720 | **4 768** |
| LOWBUF | 26 840 / 32 768 | 5 928 | 1 024 | 26 840 | 4 904 |

XIP no cambia con una pista: el gate del repo deja 4 226 B libres sobre el piso de publicación de 2 304 B.

Dos convenciones que valen para todo el documento: **`used` del POOL es lo que ocupa la ventana** (`.pool` mas los
7 188 B de `.c1_stacks`), y **la ventana de XIP es el slot del packer** (584 306 B) contra el `app.bin` de verdad,
no el area del linker script (585 728 B) contra una suma de secciones. Las dos cosas se dicen igual en
`tools/resource_map.py`, en `tools/budget.py` y en su JSON.

El POOL incluye los 7 188 B de stacks de core 1 (`.c1_stacks`). Los stacks de core 0 son reservas fijas de `app.ld`:
14 080 B de user y 7 936 B de exception.

**Las seis pistas entran en memoria.** El margen más chico es el de RAM, 2 148 B sobre el piso. `comb_buf` sigue siendo
lo que más pesa en el POOL (1 024 B por pista), pero ya no es la condición que decide: el bloqueo es otro.

## Lo que frena la sexta pista: dos aserciones del propio árbol

`core.h` acepta `-DNPART=6`, así que la preparación se mide compilando. Con cinco pistas todo compila y `ui_render`
corre; con seis, el árbol falla en:

```
firmware/src/fx.c:2767        static assertion failed: 6 <= 5                      MC_PM holds one bit per part
firmware/src/ui_graph.c:5464  static assertion failed: (3 + 47 * (6 - 1)) + 46 <= 240  the mixer's columns fit the panel
```

1. **`MC_PM` tiene un bit por pista.** La máscara con la que core 0 le pide a core 1 qué pistas renderizar no puede
   direccionar una sexta: quedaría fuera del reparto entre núcleos sin que nada lo dijera.
2. **El MIXER no entra con seis columnas.** Con cinco mide 237 px de 240; con seis, 284. Necesita un rediseño de la
   página, y eso se revisa en píxeles.

Ninguno de los dos es memoria. Por eso la sexta pista sigue apagada, y las aserciones están ahí para que nadie la
encienda por accidente.

## Lo que no se puede liberar, medido

`tools/xip_audit.py` sobre el ELF: **`a merge would give back 0 B`** de funciones duplicadas y ninguna ventana de
constantes duplicada de 64 B o más. `LZ4_TAB_BLOB` (29 479 B) no es una copia: es el blob comprimido del que
`lz4_tables_init()` expande fuentes, keycaps, estilos y bancos al arranque. El lienzo de la UI (59 520 B) y los buffers
de audio viven a la vez, así que no se solapan.

Lo que queda por hacer es diseño, no barrido: los rings del COMB si alguna vez el POOL aprieta, y `ui_input_frame`
(19 730 B de XIP, la función más grande) por tabla de despacho.

## Cómo se mide, y la trampa que costó una corrección

`tools/part_cost.py` compara contra `build/resources.json`, que escribe `tools/resource_map.py`. Un JSON de tres días
hizo que la primera versión de este documento dijera 672 B de margen de POOL en vez de 4 768 B. Ahora `part_cost`
se niega a comparar si el JSON es más viejo que el ELF, igual que `budget.py` con `felucca.syms`:

```bash
python3 tools/resource_map.py --json build/resources.json   # primero, desde el ELF de este commit
python3 tools/part_cost.py --parts 6
```
