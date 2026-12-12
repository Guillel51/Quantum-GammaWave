# ETAPA 2 — Tablas y constantes: lo medido en el ELF (2026-12-11)

Clase de la medicion: **build AC791N** (`ac791n-c7fa0ed0`) leido con `tools/ptr_tables.py` y
`tools/gen_pd_pool.py --report`. Todo lo de abajo es bytes contados, no estimaciones.

## 1. Que hay de verdad

`tools/ptr_tables.py` cuenta las palabras de `.text` que caen dentro de la ventana de la imagen: **4 020 palabras =
16 080 B** en 704 simbolos con nombre. Las tablas del pedido, con su tamano real:

| Tabla | Bytes | Punteros |
|---|---:|---:|
| `N_DTIME` | 232 | 58 |
| `N_FM6_PATCH` | 168 | 41 |
| `N_MDST` | 140 | 35 |
| `N_FM6_ALG` | 136 | 33 |
| `N_FLOAT` | 132 | 32 |
| `N_DCY` | 132 | 32 |
| `N_BYTE` | 132 | 32 |
| `MI_NAME` | 116 | 29 |
| `KEY_NAME` | 108 | 27 |

`tools/gen_pd_pool.py --report` sobre este arbol: **71 tablas, 665 nombres (510 distintos)**, pool de 2 360 B;
punteros + texto hoy **5 020 B**, pool + offsets **3 720 B**, es decir **−1 300 B de datos**.

## 2. Por que no se aplica el pool de cadenas con offsets

Ya se llevo hasta el final una vez (3.3.39, commit `bd8d75fb`, revertido al siguiente): 72 tablas, 730 nombres, el
campo cambiado y cada lector envuelto en `PDN()`. La imagen **crecio**: 581 592 → 581 692 B. Los datos bajaron
1 428 B exactos y el codigo subio ~1 528 B, porque un lector ya no carga de una direccion constante: suma un
offset de 16 bits a la base del pool. Neto **+100 B**. Es una tecnica medida y descartada, no una idea pendiente.

## 3. La variante sin decodificador, medida hoy

Empaquetar cada tabla como matriz de caracteres `static const char N_X[][L]` no cambia ni una linea de lector
(`N_X[i]` sigue siendo `const char *`), y ahorra `N x (4 - L)` bytes. Medido con el audit de este turno sobre las
29 tablas de nombres de 8 o mas entradas:

| L (largo + fin) | tablas | ahorro |
|---|---:|---:|
| 2 | 1 (`N_FMALG`) | 16 B |
| 3 | 3 (`N_ITVN`, `N_NOTE`, `N_RATIO`) | 39 B |
| 4 o mas | 25 | 0 B (con L = 4 la fila mide lo mismo que el puntero) |

**Total real: 55 B.** No llega a 1 KiB y no justifica tocar 29 tablas: es la variante que si tiene round-trip
trivial, y su numero es este.

## 4. Conclusion de la etapa

En este arbol **no existe una reduccion neta de ~1 KiB en tablas y constantes** sin volver al decodificador
descartado en 3.3.39: los datos bajan 1 300 B como maximo y el codigo que los lee sube mas. No se aplico ningun
cambio de tablas, no se movio ningun cap, y el ahorro de 55 B queda medido y sin aplicar por no pagar el riesgo
de tocar 4 tablas por 55 B.

Lo que si se cerro en esta etapa: los dos avisos del compilador (`params.c` inicializadores de mas, `ui_graph.c`
`pa`/`pb`), medidos en el ELF `ac791n-a922629e` con el `target build` verde.
