# XIP — ¿un codificador de entropía para los bitmaps de AF_S/M/L? (2026-12-08)

Rama `fx-339`, commit de partida `ddb6919b`. **No se tocó el firmware**: esto es la medición previa que la vía
necesitaba, y su resultado es que la vía no existe. Clase de la evidencia: **HOST** (Python sobre los datos que el
CI genera) más los tamaños del **ELF AC791N** del run `48035559205` para el punto de partida.

## 1. Lo que el árbol ya hace

La premisa —"28 658 B de blob, LZ4 saca ~5 %"— mira el bloque **entero**; los tres bitmaps pesan 18 158 B después
de LZ4 y **no son datos crudos**:

- `gfx.c` `cv_alpha_hc()` lee cada glifo de un **flujo Huffman canónico** cuyos símbolos son `(nivel 0..15,
  corrida 1..16)`: es decir, ya es un codificador de entropía sobre los mapas de bits. `tools/gen_aa_font.py`
  (`huff_pack`) lo genera con un alfabeto por cara (22..26 símbolos, códigos de 4 a 15 bits) y comprueba su
  propio round trip.
- Encima, `tools/gen_lz4_tables.py` comprime ese flujo con LZ4 y `lz4_tab.c` lo expande a `.bss` en el arranque.

Tamaños en el árbol (`build/gen/lz4_tables.h`, generado en CI desde el objeto del compilador):

| cara | crudo | LZ4 (XIP) | ahorro |
|---|---|---|---|
| AF_S | 8 920 B | 8 488 B | 432 B |
| AF_M | 6 316 B | 5 645 B | 671 B |
| AF_L | 4 948 B | 4 025 B | 923 B |
| **total** | **20 184 B** | **18 158 B** | **2 026 B (10 %)** |

## 2. La medición

`tools/font_entropy.py` decodifica los tres flujos **exactamente como el firmware** (tabla canónica de 15
longitudes, `hc[15 + …]`, MSB primero, corridas por glifo con su `off`/`bw`/`bh` del `aag_t`) y comprueba glifo a
glifo que los símbolos coinciden con los que produce el decodificador del propio generador (`huff_unpack` +
`huff_symbols`). Sobre esa secuencia de símbolos calcula lo que costaría cada modelo:

| cara | glifos | símbolos | H0 (bytes) | por nivel (4 tablas) | por nivel (8 tablas) | suelo orden-1 | LZ4 hoy |
|---|---|---|---|---|---|---|---|
| S | 423 | 15 997 | 8 673 | 8 403 | 8 197 | 7 923 | **8 488** |
| M | 188 | 11 366 | 6 178 | 6 005 | 5 850 | 5 655 | **5 645** |
| L | 80 | 8 711 | 4 882 | 4 590 | 4 362 | 4 112 | **4 025** |
| **total** | | **36 074** | 19 733 | 18 998 | 18 409 | 17 690 | **18 158** |

## 3. Por qué no paga

- **Orden-0 Huffman empeora 1 575 B** (19 733 contra 18 158). No es un error de cuenta: el flujo ya es Huffman
  orden-0, y el LZ4 que va encima encuentra la repetición **entre glifos** (la misma columna de una `i` en ocho
  fases, los mismos trazos en dos letras) que un modelo sin contexto no puede ver. Los 19 733 B son, además,
  mayores que el propio flujo crudo (20 184 B con relleno) porque el Huffman gasta códigos enteros.
- **Tablas por contexto**: 4 tablas → 18 998 B (**+840**), 8 tablas → 18 409 B (**+251**) **antes** de pagar las
  tablas (208 entradas de 2 B ≈ 416 B) y antes del decodificador. Ninguno de los dos llega a cero.
- **Suelo orden-1** (una tabla por símbolo anterior, 676 entradas ≈ 1 350 B de tablas y un decodificador de
  varios cientos de bytes): 17 690 B, **468 B menos que el árbol** — y las tablas solas ya cuestan el triple. Es
  un techo teórico, no una opción.
- La única forma de que este suelo fuera real sería una **codificación aritmética adaptativa** (sin tablas
  enviadas): paga en `.text` (el decodificador ya son 300+ B hoy y habría que sumarle el modelo), en CPU de
  arranque y en riesgo, para ~468 B. No entra en el presupuesto de un cambio de dibujo.

**Decisión**: la vía se cierra con número. Los bitmaps de AF_S/M/L no tienen margen de entropía que sacar; si
alguna vez hacen falta sus bytes, se recortan (fases, glifos, resolución), no se recodifican. Queda como
herramienta para repetir la cuenta si los generadores cambian.

## 4. Lo que la medición deja dicho y lo que no

- Sí: tamaños de los tres flujos y su composición (Huffman + LZ4), y el coste de cada modelo alternativo, con la
  secuencia de símbolos verificada contra el decodificador del generador.
- Sí: el estado del árbol que hace de punto de partida (imagen 583 752 B, `.text` 578 960 B, 554 B de XIP libre
  en el ELF AC791N de `ddb6919b`).
- No: no se probó ninguna variante en el ELF porque ninguna variante ahorra; el "neto real" es negativo y está
  desglosado arriba. Nada de esto toca la unidad física.
