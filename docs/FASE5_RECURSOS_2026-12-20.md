# FASE 5 — recursos: qué queda libre y por qué no hay más (2026-12-20)

Clases: `[ELF]` el ELF AC791N de CI del commit `2c954c95` (`target build`, run `50640549736`,
artefacto `ac791n-2c954c95`), leído aquí con `tools/budget.py` y su sidecar `llvm-objdump -t`;
`[STATIC]` lectura de `tools/build.py`; `[HOST]` lo que se compiló en este equipo.
**No hay `[UNIT]`**: no se midió ni se flasheó la FM-1.

## 1. Las ventanas, medidas

| Ventana | Usado | Ventana | Libre | Piso | Estado |
|---|---:|---:|---:|---:|---|
| XIP (app area) | 581 816 | 585 728 | 3 912 | 2 304 | ok |
| RAMTEXT (+ reach) | 3 940 | 10 416 | 6 476 | 8 192 (reach 8 728) | ok |
| `.data+.bss` | 88 656 | 98 304 | 9 648 | 4 096 | ok |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | ok |
| POOL | 310 604 | 320 512 | 9 908 | 8 192 | ok |
| NOINIT | 15 696 | 15 696 | **0** | 0 | ok (lleno por diseño) |

La imagen ocupa 579 700 B de 584 306 B del hueco de la aplicación.

## 2. Los caps por módulo, medidos (código XIP)

| Módulo | Usado | Cap | Libre |
|---|---:|---:|---:|
| `ui (the rest)` | 132 772 | 132 800 | **+28** |
| `graph (the pages)` | 116 988 | 117 000 | **+12** |
| `graph + sequencer` | 66 436 | 67 200 | +764 |
| `core + unattributed` | 59 532 | 60 400 | +868 |
| `engines` | 28 254 | 28 300 | **+46** |
| `fx + slicer` | 26 318 | 26 500 | +182 |
| `storage + ota` | 19 444 | 19 600 | +156 |
| `voice + mod` | 15 212 | 15 400 | +188 |
| `usb + midi` | 4 152 | 4 204 | +52 |
| `libc` | 330 | 334 | **+4** |

**El recurso crítico no es el hueco de XIP (3 912 B) sino los caps de `ui` (+28 B), `graph` (+12 B),
`engines` (+46 B) y `libc` (+4 B).** Una página nueva o un motor nuevo choca antes con su cap que con
la ventana.

## 3. Lo que se intentó hoy, con su resultado

- **Funciones sin uso.** `-Wunused-function` sobre `ui.c`, `ui_graph.c`, `ui_tech.c` y `gfx.c` en este
  host: **0** funciones sin uso en los cuatro. El compilador ya no emite ninguna: no hay bytes ahí.
- **Variables sin uso** que el build de CI sí nombra (`ui_graph.c` 2155/2156/2157/2161/3607/3800/5047,
  `engines.c` 337): son restos de fuente, y `-Oz` ya no las emite. Quitarlas es limpieza, **0 B**.
- **Banderas.** `tools/build.py` compila el árbol entero como **una sola TU a `-Oz`** con
  `-inline-threshold=1`, `-ffunction-sections`, `-fdata-sections` y `-fno-builtin`, y cada palanca de
  esa lista tiene su medida anotada al lado (umbral 10: +3 130 B; quitar `-fno-builtin`: +742 B;
  `-flto`: +340 B; `-fmerge-all-constants`, `-fomit-frame-pointer`, `-fno-stack-protector`: 0 B).
  Al ser una TU, una bandera por archivo no existe. **No queda palanca de compilador sin medir.**
- **Duplicados de código.** La auditoría de `docs/ETAPA1_XIP_CPU_2026-12-07.md` contó 234 B en ventanas
  idénticas entre pares de funciones y 192 B en constantes; revisados uno por uno, son prólogos comunes
  o generadores distintos. No es un ahorro disponible.

## 3bis. Segunda auditoría (2026-12-20, sobre el ELF de `b9e6a556`)

Clase `[ELF]`: `target build` run `50660282072`, artefacto `ac791n-b9e6a556…`, leído aquí con
`llvm-readelf -SW`, `llvm-objdump -t` y `tools/resource_map.py --check`.

- **`resource_map.py --check`: verde.** Todas las ventanas sobre su piso. Los márgenes siguen los de la
  tabla de §1.
- **El objeto más grande de `.text` es `LZ4_TAB_BLOB` (29 479 B) y su ahorro es CERO.** Los diez bloques
  son flujos Huffman: `tools/lz4_audit.py` los descomprime y los recodifica con los dos codificadores del
  árbol y obtiene los mismos bytes (medido 2026-12-09 sobre v3.3.40: 27 014 B dentro, 27 014 B fuera).
- **Funciones sin llamada: 61 candidatas, 48 858 B, todas falsas.** Se llaman por tabla de despacho
  (`graph_fx_buses`, `graph_comp`, `graph_arp`, `fm6_render`, `formant_render`, `graph_song`…): buscan el
  nombre en un `call` y no existe. No hay código muerto que quitar.
- **Los buffers grandes de `.pool` están vivos y su sitio es deliberado.** `dly_buf` 131 072,
  `cv_buf` 59 520, `sl_buf` 32 768, `rv_buf` 32 768, y las cuatro imágenes de proyecto de 3 840
  (`undo_st`, `song_keep`, `proj_wire_u`, `mut_anchor`) que `project.c` documenta como puestas en POOL
  porque RAMTEXT era la ventana apretada. Ninguna es un duplicado ocioso.
- **NOINIT sigue exacto (15 696/15 696).** Su piso es 0 por diseño y el registro de seis pistas no entra
  (docs/FASE4_SEIS_PISTAS_BLOQUEO_2026-12-20.md).

**Resultado: con este árbol no hay un byte que liberar sin quitar un dibujo, un motor o un preset.** El
recurso apretado de verdad son los caps (`ui` +28 B, `graph` +12 B, `engines` +46 B, `libc` +4 B) y el
margen de POOL (1 716 B sobre su piso). Rebalancear caps es posible y barato, pero es mover un umbral:
queda propuesto, no hecho.

## 4. Lo que este documento NO puede prometer

- **NOINIT está exacto por diseño** (`tools/budget.py`: piso 0). Un registro de seis pistas no entra y
  no es un umbral: ver `docs/FASE4_SEIS_PISTAS_BLOQUEO_2026-12-20.md`.
- **No se movió ningún cap** y no se movió ningún buffer entre ventanas para mejorar un número.
- **Liberar `ui` o `graph` exige quitar un dibujo**, y eso no se hace sin ver el fotograma y su línea
  base de píxeles: una pantalla por commit, con el ciclo de `tools/ui_baseline.py`.
