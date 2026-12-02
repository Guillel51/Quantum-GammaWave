# FASE 3/8 — Memoria: auditoría, recuperación y márgenes

Fecha: 2026-12-02. Versión: **v2.42.7** (sobre v2.42.6). Clases de medida: **build AC791N** (pi32v2 clang + ld,
el mapa del enlazador) y **arnés de host x86-64** (pila, píxeles, tests). Ninguna de estas cifras es una medida de la
FM-1 física (AGENTS.md §4): la pila de la unidad se mide con `fm1_stk_paint` y la consola `stack`, y eso sigue
pendiente de hardware.

## 1. El mapa real, medido antes de tocar nada

`python3 tools/mem_map.py --top 34` sobre el build de v2.42.6:

| Región | Dirección | Usado / tamaño | Libre | Suelo del proyecto |
|---|---|---|---|---|
| `.data+.bss` (presupuesto SDK) | `0x01C08000` | 89 524 / 98 304 B (91,1 %) | 8 780 B | 4 096 |
| LOWBUF | `0x01C00000` | 25 248 / 32 768 B (77,1 %) | 7 520 B | 1 024 |
| POOL | `0x01C20000` | 309 128 / 327 680 B (94,3 %) | 11 384 B | 8 192 |
| NOINIT | `0x01C7C000` | 15 696 / 15 696 B (100 %) | **0 B** | 0 |
| RAMTEXT | `0x01C735A0` | 12 664 / 12 896 B | 232 B | — |
| XIP (imagen) | `0x02000120` | 582 244 / 584 306 B | 2 062 B | 2 048 |
| Pila de usuario | `0x01C76900..0x01C7A000` | ventana 14 080 B | medidas abajo | — |
| Pila de excepción | `0x01C7A100..0x01C7C000` | ventana 7 936 B | — | — |
| Pilas núcleo 1 (POOL) | — | 7 168 B (6 144 de render + 1 024 de excepción) | — | — |

Las cifras históricas del encargo (94 152 B de RAM y 10 336 B de POOL) no coinciden con éstas: son de otra revisión.
La que manda es la de arriba, medida hoy.

## 2. Auditoría por puntos del encargo

**`.data`, `.bss`, `.noinit`, POOL, LOWBUF, RAMTEXT.** Todo estático, sin `malloc` en las rutas de audio; **0 B de
hueco de alineación** en cada ventana y ningún símbolo compartiendo página con otro de distinto ciclo de vida. No
hay fragmentación que arreglar: el mapa es un conjunto de objetos fijos.

**Pilas de ambos núcleos.** Ventanas del enlazador: usuario 14 080 B, excepción 7 936 B (core 0) y 7 168 B en el
POOL para el núcleo 1. Medida de forma (host x86-64, `tests/stack_watermark.c`): **4 991 B** en la cadena más
profunda (40 tramas de UI), 1 623 B en la mezcla de seis pistas con todos los buses y 0 B de profundidad extra en
captura + empaquetado de proyecto. El presupuesto del test es 24 576 B. La pila del aparato se mide con
`fm1_stk_paint` (patrón `0xA5A5A5A5` al arrancar, consola `stack` y registro de fallo): **no ejecutado aquí**, no hay
unidad.

**Buffers DMA, audio, MIDI, eventos y comunicación entre núcleos.** `abuf` (2 048 B, `.bss`), los buffers de FX
(`dly_buf` 131 072, `cho_buf`, `rv_buf`, `rpre_buf`, `comb_buf`, `sl_buf`) y `cv_buf` (59 520) siguen donde estaban:
son de audio y no se han movido a ninguna región distinta de la que ya usaban. La comunicación entre núcleos
(`fm1_mc_bar`, el buzón) no cambia. `midi_sel_on` ya estaba empaquetado a un nibble por nota (1 024 B para 16
canales × 128 notas): no hay nada que ganar ahí sin perder información.

**Estados de voces, filtros, envelopes y efectos.** `vpool` (1 564 B), `eng_arena[5]` (6 080 B, una arena por pista
con la unión del motor activo), `slot_arena` (1 632 B) y `trk` (10 040 B) están dimensionados por lo que el motor
más grande necesita; reducirlos es reducir voces o motores, y el encargo lo prohíbe. La auditoría no encontró
campos derivados que se guarden por comodidad y puedan recalcularse sin coste en el bloque de audio.

**Tablas temporales y buffers de gráficos.** Las fuentes y las tablas decodificadas se construyen al arranque desde
XIP (exp2, seno, presets, fuentes). Aquí estaba el gasto real: ver §3.

**Memoria duplicada entre motores.** No hay dos motores con la misma tabla grande en RAM a la vez: cada uno usa su
arena y las tablas comunes (`SINE`, `WT_COEF`, `fm6_exp2_tab`) son únicas y compartidas.

**Reservas permanentes que podrían ser temporales.** Revisadas una por una y **ninguna se comparte sin prueba**:
`sec_stage` (7 946 B) lo toma el ISR por la bandera `ready`; `proj_scratch` (8 140 B) vive durante todo un guardado,
una carga o un import; `st_buf` (3 840 B) es el staging de almacenamiento, que puede correr mientras suena;
`undo_st[2]` (7 680 B), `mut_anchor` (3 840 B) y `song_keep` (3 840 B) son imágenes distintas del proyecto (deshacer,
ancla de MUTATE, música previa a PLAY), no copias una de otra. Un `union` entre ellas habría sido un fallo en
cuanto dos operaciones coincidieran.

**Fragmentación y alineación.** Sin fragmentación (no hay asignador) y sin huecos: `mem_map.py` mide 0 B de hueco
en las cuatro ventanas.

**Estructuras con valores derivados.** Las candidatas (`hc_tab`, `cv_rowh`, los hashes de página) son cachés que
existen para no recalcular por fotograma; quitarlas cambia CPU por RAM en la ruta de dibujo, y el encargo pide no
introducir inestabilidad. Se dejan, con el coste medido en su sitio (1 560 B de `hc_tab` ya viven fuera del
presupuesto SDK, en `.ramdata`).

## 3. Lo que se recuperó (y por qué es seguro)

El gasto que sí sobraba era **UI pagando el presupuesto del SDK**:

- `AF_L_DATA_B`, la fuente de 26 px: **4 948 B** en `.bss`. Sólo la lee el código de dibujo (`gfx.c`, bucle
  principal de core 0; el ISR no dibuja). Pasa a **`.lowbuf`**, la ventana de los buffers del bucle principal, que
  tenía 7 520 B sin usar. La decodifica `lz4_tables_init()` desde `voices_boot()`, que corre **después** de que
  `main.c` limpie `_low_start.._low_end`: el orden de arranque no la borra. Es NOLOAD, como el resto de `.lowbuf`, y
  el `ASSERT` del enlazador falla el link si la ventana se llena.
- `proj_drop_trk`, **1 368 B**: el scratch donde se parsea el T6 de un proyecto de seis pistas (formato legado).
  Sólo existe durante el parseo, en el bucle principal. Pasa al **`.pool`**.

Ninguno de los dos lo lee el ISR, ninguno lo lee el núcleo 1 y no se comparte nada entre núcleos. No se movió ni un
byte de audio.

Rechazado por falta de margen o de prueba: llevar tablas a RAMTEXT (**232 B libres**, no caben); llevar `AF_M_DATA_B`
a LOWBUF (6 316 B, no caben); un `union` de `proj_scratch` con `sec_stage` (concurrencia no demostrada); reducir
`proj_slot[4]` (15 360 B de NOINIT): es una decisión de producto —cuántos proyectos persisten—, no de memoria.

## 4. Antes / después, por región

| Región | Antes (v2.42.6) | Después (v2.42.7) | Diferencia |
|---|---|---|---|
| `.data+.bss` usado | 89 524 B (91,1 %) | **83 208 B (84,6 %)** | **−6 316 B** |
| `.data+.bss` libre | 8 780 B | **15 096 B** | **+6 316 B** |
| LOWBUF usado / libre | 25 248 / 7 520 B | 30 196 / 2 572 B | +4 948 (suelo 1 024) |
| POOL usado / libre | 309 128 / 11 384 B | 310 496 / 10 016 B | +1 368 (suelo 8 192) |
| NOINIT | 15 696 / 15 696 B | 15 696 / 15 696 B | sin cambio |
| RAMTEXT | 12 664 / 12 896 B | 12 664 / 12 896 B | sin cambio |
| XIP imagen libre | 2 062 B | 2 066 B | +4 B |
| Código en RAM / alcance de llamadas | 3 940 B / 8 220 B | 3 940 B / 8 220 B | sin cambio |

Márgenes reales tras la fase: RAM **11 000 B por encima del suelo de 4 KiB**, POOL 1 824 B por encima de su suelo
de 8 KiB, LOWBUF 1 548 B por encima del suyo de 1 KiB, NOINIT exacto (0 B, como estaba), RAMTEXT 232 B. Son los
márgenes que la próxima función de motor, voz, UI o animación tiene por delante en el presupuesto del SDK.

## 5. Pruebas que cubren la fase

- Barrido completo de `ui_render`: **3 465 fotogramas idénticos** con la versión de la base; con la versión nueva
  cambian sólo los 48 de ABOUT (imprimen `FELUCCA_VERSION`), que es por lo que se regrabó la base.
- `tests/resources_test.py`: las cinco ventanas por encima de su suelo, con las cifras de la tabla de arriba.
- `tests/stack_watermark.c`: la cadena más profunda, 4 991 B de 24 576 B (host x86-64).
- `tests/ui_sweep_order_test.c`: el invariante de orden del barrido sigue en verde.
- Suite de host `NO_PACKAGE=1` (seis pistas, doce voces, presets, secuenciador y MIDI, persistencia, navegación,
  stress, ASan/UBSan): ejecutada tras los cambios; lo que falle fuera de esta fase se reporta, no se tapa.
- Emulador reconstruido desde el mismo commit; `make_release --check` y `coherence_check` verdes con la versión
  2.42.7 en portal, emulador, instalador y `versions.json`.

## 6. Pendientes que pasan a la siguiente fase

1. **NOINIT con 0 B libres**: `proj_slot[4]` ocupa 15 360 de 15 696. Cualquier campo no-init nuevo rompe el link.
   La decisión es de producto (cuántos slots persisten) y no se toma aquí.
2. **POOL con 1 824 B sobre el suelo**: la siguiente función que pida POOL tiene ese techo. Los candidatos para
   bajarlo (`dly_buf` 131 072, `cv_buf` 59 520) son audio y lienzo, y no se tocan sin medir antes.
3. **Pila y DMA de la unidad**: la ventana está medida por el enlazador y la forma de las cadenas por host; el
   high-water real necesita la FM-1 y no se ha ejecutado. No se presenta como medido.
