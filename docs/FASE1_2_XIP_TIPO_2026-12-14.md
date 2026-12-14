# Fase 1/2 (2026-12-14): XIP medido hasta el fondo, y por qué la tipografía 3D no entró

Esta fase se propuso liberar XIP de forma profunda y renovar la tipografía y los knobs. La búsqueda de XIP se
hizo y está medida; la tipografía y las animaciones **no se implementaron**, y aquí está la razón con números,
no una excusa.

Toda cifra de firmware viene del ELF que produjo `target build` para `47ec29bb` (v3.4.28), run `49243694284`,
descargado como artefacto `ac791n-47ec29bb`. Ninguna cifra es de host.

## 1. El mapa de XIP hoy

| Región | Bytes |
|---|---:|
| `.text` (código + constantes) | 574 428 |
| funciones (1 519) | 468 698 |
| constantes (702) | 84 190 |
| `.ram_text` | 3 792 |
| `.data` | 852 |
| `.bss` | 92 680 |
| `.pool` | 311 200 |
| `.lowbuf` | 29 144 |

Del log del mismo run: imagen **549 412 B de 584 306 B** (34 894 B libres en el hueco de la aplicación),
`.data+.bss` **87 632 B de 98 304 B** (10 672 B libres), LOWBUF dentro de su ventana.

Las cinco funciones más grandes: `ui_input_frame` 20 822, `fm1_main` 18 108, `draw_columns` 12 942, `gen_make`
9 698, `ed_handle` 9 394.

## 2. Qué se buscó y qué se encontró

| Búsqueda | Resultado medido |
|---|---|
| funciones duplicadas (misma secuencia normalizada, ≥16 B) | **0 B** |
| ventanas de 40 instrucciones repetidas entre funciones | **0** |
| ventanas de 15 instrucciones repetidas | 3 candidatas, **1 200 B de tope superior**: `ed_handle`/`gseed` 780 B, `fm1_timer5_irq`/`usb_start` 240 B y 180 B. Todas son secuencias de arranque o de interrupción, con direcciones absolutas dentro: no son un helper compartido y no se pueden fusionar sin cambiar el comportamiento de los dos llamados |
| ventanas de constantes repetidas (≥64 B) entre dos tablas | 1 caso de **64 B**: `N_FM6_PATCH` ↔ `N_BYTE`. Las dos son matrices de punteros a textos distintos, así que el aviso puede ser un falso positivo; **no verificado** |
| literales de texto repetidos | 0 (auditoría de una fase anterior: 1 965 strings, 0 duplicados) |
| `aag_t` (descriptor de glifo) | ya es **una palabra de 32 bits** por glifo y fase: `off` 14 bits, `bx` 3, `by` 5, `bw` 5, `bh` 5. No queda campo que recortar |
| fuentes | 22 330 B en total (S 11 714, M 7 695, L 2 921), ya Huffman y LZ4 empaquetadas |
| `LZ4_TAB_BLOB` 27 014 B | son cinco tablas ya comprimidas y expandidas en `.bss` al arrancar; generarlas en tiempo de ejecución no ahorra, porque lo que guarda es el resultado del compresor |

La herramienta `tools/xip_blocks.py` (nueva, en este commit) hace la búsqueda de bloques repetidos de forma
reproducible sobre el `.dis` del build; antes se hacía a mano.

Conclusión medida: **no quedan bytes recuperables por duplicación**. El código ya está compartido por helpers
(`draw_step_card`, `hint_tag`, `graph_page3`) y las constantes ya están deduplicadas y comprimidas por fases
anteriores. El único ahorro que queda apuntado es el aviso de 64 B, sin verificar.

## 3. Por qué la tipografía 3D y los knobs no se implementaron

Un cambio de tipografía mueve píxeles en todas las pantallas. En este repositorio eso dispara el gate `UI
pixels`, que exige rebasar la lista de 7 505 cuadros **desde el runner de CI** (`tools/ui_baseline.py fetch`),
y ese rebase es un commit más que vuelve a lanzar toda la cadena (§10 de `AGENTS.md`). Son dos ciclos de CI,
unos 30–40 min cada uno, y esta sesión no tiene ese tiempo: se gastó en resolver los pendientes heredados y en
medir el XIP, que era la prioridad declarada de la fase («prioridad absoluta»).

Lo mismo vale para las animaciones de los knobs: cada una cambia el dibujo del anillo en cada cuadro.

Quedan por tanto **abiertas**, con el trabajo de análisis ya hecho:

1. **Tipografía 3D**: la vía barata y sin máscaras nuevas es un `title_3d()` en `gfx.c` que dibuje el título
   dos veces, una en sombra a +1 px y otra con la fila superior iluminada, usado sólo en los encabezados de
   página (`pg_head`) y en los títulos de motor. Coste estimado 60–120 B de XIP; píxeles distintos en las
   páginas con encabezado.
2. **Knobs**: `knob()` y `knob_arc()` (`ui_graph.c` 5 270 y 5 291) ya dibujan arco proporcional al valor. Lo
   que falta son marcas de mínimo y máximo y un segmento iluminado en el valor: otro cambio de píxeles con
   coste en `graph (the pages)`, que tiene 716 B libres.

## 4. Pendiente heredado encontrado

El workflow `pages` de `47ec29bb` (run `49243694232`) falló en el paso «the release this site belongs to». En
ese momento `tag and publish` de ese commit todavía no había corrido, así que el fallo es una carrera con la
Release que aún no existía. Hay que reejecutarlo cuando la Release de v3.4.28 esté publicada. No se tocó el
umbral ni se saltó el paso.

## 5. Lo que esta fase entrega

- `tools/xip_blocks.py`: buscador reproducible de bloques de instrucciones repetidos sobre el `.dis` del
  build (ventana configurable).
- Este documento con el mapa de XIP y el resultado de cada búsqueda.
- Los números de v3.4.28: `.text` 574 428 B, +92 B sobre `b3de6688` por la onda de PHASE y los movimientos de
  etiquetas de WHEEL TONE.

Sin cambio de firmware en esta fase, así que no sube versión (§10, corrección del 2026-12-04).
