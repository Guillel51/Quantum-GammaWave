# Fase 3 — auditoría de memoria y evaluación para la sexta pista

Clase de todas las cifras: **AC791N, estático** (ELF y mapas del corredor de `30ea6365`, con `tools/budget.py`,
`tools/resource_map.py`, `tools/part_cost.py`, `tools/xip_audit.py`). No hay ninguna cifra de la unidad física: sin
ella no se midió carga por núcleo, ni ciclos, ni FPS, ni picos de stack en ejecución.

## 1. Las ventanas, una por una

| ventana | usado | total | libre | piso |
|---|---|---|---|---|
| XIP (código + constantes) | 580 080 | 584 306 | 4 226 | 2 304 |
| RAM code (`.ramtext`) | 3 948 | 6 012 | 2 064 | — |
| `.data` + `.bss` | 88 656 | 98 304 | 9 648 | 4 096 |
| POOL | 306 508 | 327 680 | 13 984 | 8 192 |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 |
| stacks core 0 (user / exception) | 14 080 / 7 936 | reservados en `app.ld` | — | — |
| stacks core 1 (`.c1_stacks`, dentro del POOL) | 7 168 | — | — | — |

El POOL libre ya descuenta los stacks de core 1: 306 508 usados + 7 168 de stacks + 13 984 libres = el total.

## 2. Qué consume cada cosa

**Por pista** (2 008 B `trk` + 1 216 B `eng_arena` + 1 024 B de estados sueltos) = 4 248 B de RAM, más 1 024 B de
`comb_buf` y 200 B de slot en el POOL: **4 448 B por pista**.

**Por voz**: 104 B de `vpool` + 96 B de `slot_arena` = 200 B. Las 12 voces compartidas no cambian con la sexta pista.

**Constante**: los buses y efectos (delay 131 072 B, reverb 32 768 B, slicer 32 768 B), el lienzo UI `cv_buf` 59 520 B,
los stacks y la tabla LZ4 de arranque (29 479 B de XIP, ya comprimida: es la forma mínima del mismo contenido).

## 3. Lo que la auditoría encontró que NO se puede liberar

`tools/xip_audit.py` sobre el ELF: **`a merge would give back 0 B`** de funciones duplicadas, y **ninguna ventana de
constantes duplicada** de 64 B o más. `LZ4_TAB_BLOB` no es una copia: es el blob LZ4 del que `lz4_tables_init()`
expande fuentes, keycaps, estilos y bancos al arranque. No hay tablas redundantes, ni funciones gemelas, ni buffers con
vidas que no se solapan (lienzo UI y buffers de audio viven a la vez, por diseño).

**Conclusión medida: en cinco pistas no queda recurso "gratis".** Lo que se puede ganar es diseño, no barrido: los rings
del COMB (1 024 B por pista en el POOL) y la tabla de despacho de `ui_input_frame` (19 730 B de XIP).

## 4. Respuestas de la fase, con números

- **¿Cuánta memoria cuesta la sexta pista?** 4 448 B: 4 248 de RAM y 200 de POOL. Con seis partes el modelo da 92 076 B
  de RAM (2 132 B sobre el piso) y 318 816 B de POOL (**672 B sobre el piso**).
- **¿Qué ventana se agota primero?** El POOL, y no por las voces: por los 1 024 B de `comb_buf` de cada pista.
- **¿Cuánto CPU adicional?** No medido, y no se declara: sin la unidad no hay contador de ciclos. Lo que sí se midió en
  el ELF es que una pista en reposo no paga el buffer de mezcla ni el filtro (`mix_part()` la salta); paga el reloj del
  LFO y la matriz.
- **¿Qué margen de stack?** Core 0 tiene 14 080 B de user y 7 936 de exception; core 1 tiene 7 168 B dentro del POOL.
  Los tres son reservas fijas de `app.ld`, no crecen con la pista. **El consumo real no está medido**: hace falta la
  unidad o un contador de stack en el corredor.
- **¿Qué núcleo tiene menos margen?** Core 1: su stack es el más chico (7 168 B) y ya lleva dos pistas. Con seis, la
  frontera tendría que repartir 3 y 3, y ahí el stack de core 1 es el primero que se revisa.
- **¿Qué recurso compartido es cuello de botella?** El POOL (672 B de margen) y, en concurrencia, `MC_PM`: la máscara
  de trabajo de core 1 tiene un bit por pista y **no puede direccionar una sexta**. Lo declara la aserción de `fx.c`.
- **Riesgos abiertos**: (a) `MC_PM` de 5 bits; (b) el MIXER no entra con seis columnas; (c) el POOL con 672 B; (d) sin
  unidad no hay medición de carga, stack ni audio del COMB compartido.
- **Condiciones para probar seis pistas**: máscara de `MC_PM` ensanchada con su handshake probado; MIXER rediseñado y
  revisado en píxeles; rings de COMB con política decidida y audio comparado; y una corrida en la unidad que dé carga
  por núcleo y stack. **Ninguna se cumple hoy**, así que la sexta pista no se enciende y la aserción sigue ahí.
