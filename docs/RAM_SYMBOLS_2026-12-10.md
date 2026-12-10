# RAM por símbolo: `.bss`, `.data` y POOL (2026-12-10)

Medido sobre el **ELF AC791N más reciente**, `ac791n-d5ca2018421409308aaf834a6cb4e41403c97860` (artefacto de
`target.yml` run 48585260794, commit `d5ca2018`). Herramienta: tabla de símbolos del propio ELF
(`llvm-readelf -sW`) cruzada con el índice de secciones, no el `.map`, que no trae el tamaño por símbolo.

Totales de las tres secciones:

| sección | tamaño | símbolos ≥16 B | lo que queda en <16 B |
|---|---:|---:|---:|
| `.bss` | 93 228 B | 110 símbolos, 92 896 B (99,6 %) | 546 objetos, ~1 725 B brutos (hay alias) |
| `.data` | 852 B | 2 agregados, 780 B (92 %) | — |
| POOL | 311 200 B | 22 símbolos, 311 108 B (99,9 %) | — |

## `.bss` (93 228 B): los 30 mayores

| B | símbolo | qué es | ¿se puede cortar? |
|---:|---|---|---|
| 10 040 | `trk` | las seis pistas | No: es la capacidad |
| 8 920 | `AF_S_DATA_B` | glifos de la cara de 26 px, expandidos del blob LZ4 al arrancar | **sí, ver P1** |
| 6 192 | `WT_GEN` | banco de wavetables: 3 niveles × 8 frames × media onda | No: lo lee el audio por muestra; ya es media onda (v1.5.22) |
| 6 080 | `eng_arena` | estado de los motores por pista | No: 10 motores × 6 pistas |
| 4 100 | `fm6_exp2_tab` | curva exp2 de FM6 | No: lectura por muestra; en XIP cuesta 4 100 B del slot y velocidad |
| 3 728 | `upf` | banco de parches FM6 de usuario | No: capacidad de presets; ya se movió en v3.3.29 |
| 2 176 | `gen_keep` | dos patrones del UNDO de GEN | No: estado (ver `docs/BUILD_AC791N.md`) |
| 2 050 | `SINE` | tabla de seno | No: ruta de audio |
| 2 048 | `abuf` | bloque de audio | No: ISR |
| 1 982 | `KC_DATA_B` | teclas (glifos), expandidas al arrancar | **sí, ver P1** |
| 1 954 | `AI16_DATA_B` | iconos de 16 px, expandidos al arrancar | **sí, ver P1** |
| 1 768 | `vpool` | las voces | No: 12 voces |
| 1 632 | `slot_arena` | arena de motor por slot | No |
| 1 568 | `rc` | estado del receptor de notas | No |
| 1 548 | `hc_tab` | 3 LUT de Huffman (una por cara) | **no**: medido y descartado en v2.5.0 (`docs/FASE_1_MEMORIA_v2.5.0.md`) |
| 1 408 | `FM6_ROMBANK_B` | banco FM6, expandido al arrancar | **sí, ver P1** |
| 1 320 | `song_idx` | índice de canciones | No: capacidad |
| 1 320 | `dx_core` | núcleo del motor DRUM | No |
| 1 270 | `motion_base` | valor de referencia de cada parámetro | No: automatización |
| 1 124 | `dk` | kit de batería | No |
| 1 040 | `fm6_eff` | estado de efectos FM6 | No |
| 1 024 | `FM6_FACTORY_B` | parches de fábrica, expandidos | **sí, ver P1**, pero es estado de arranque que nadie libera |
| 1 016 | `msc_p` | escenas de MORPH | No: son las escenas |
| 928 | `DM_PAT_B` | grillas de batería del generador | **sí, ver P1** |
| 896 | `c1_mix` | mezcla del núcleo 1 | No |
| 640 | `sx_frame` | frame SysEx de USB | No: protocolo |
| 640 | `ota_dec` | buffer de decodificación OTA | No: la OTA llega por el mismo endpoint |
| 640 | `mo_out` | salida de motion | No |
| 640 | `fm6_own` | estado propio de FM6 | No |
| 612 | `persist_saved` | copia de los ajustes guardados | Sí, pero con revisión: tres módulos comparan campo por campo |

Resto (80 símbolos): 22 924 B repartidos en bloques de 16 a 600 B.

## `.data` (852 B)

| B | símbolo | qué es |
|---:|---|---|
| 468 | `.L_MergedGlobals` | agregado del compilador: variables con valor inicial de varios archivos |
| 312 | `.L_MergedGlobals.2368` | igual |
| 72 | (resto, objetos <16 B) | — |

Los `.L_MergedGlobals` los crea LLVM al fusionar objetos de datos de varios archivos: no son un objeto del
programa y no se pueden "recortar" sin cambiar el código que los llena. No hay corte aquí.

## POOL (311 200 B)

| B | símbolo | qué es | ¿se puede cortar? |
|---:|---|---|---|
| 131 072 | `dly_buf` | delay | No: intacto por encargo |
| 59 520 | `cv_buf` | lienzo 240 × 124 | No sin trocear tres vistas (medido) |
| 32 768 | `rv_buf` | reverb | No: cambia el sonido |
| 32 768 | `sl_buf` | slicer | No: cambia el sonido |
| 7 680 | `undo_st` | 2 imágenes de proyecto | No: el segundo UNDO las usa (medido) |
| 6 316 | `AF_M_DATA_B` | glifos de la cara de 15 px | **sí, ver P1** |
| 6 160 | `up_bank` | banco de presets de usuario | No: capacidad |
| 5 120 | `comb_buf` | comb del chorus | No: sonido |
| 4 992 | `reel` | tomas de GEN | No: capacidad |
| 4 096 | `rpre_buf` | pre-delay | No: sonido |
| 4 096 | `cho_buf` | chorus | No: sonido |
| 3 840 | `proj_wire_u` | escenario de serialización | No: el ancla de MUTATE y el backup lo comparten (medido) |
| 3 840 | `song_keep` | la música antes de PLAY | No |
| 3 840 | `mut_anchor` | proyecto ancla de MUTATE | No (medido, ver `RAM_POOL_CONSUMERS_2026-12-09.md`) |
| 1 368 | `proj_drop_trk` | escenario de "soltar" proyecto | candidato a compartir con `proj_wire_u`, sin prueba |
| 1 088 | `tl_src` | copia de la pista de timeline | sin revisar |
| 960 | `cv_rowh` | hashes de fila del compositor | No: es caché de dibujo verificada |
| 612 | `ed_bk_settings` | ajustes capturados por el backup | No (usado por `ed_bk_capture`) |
| 576 | `now_h` | estados de NOW (historial) | No: son los estados de undo de NOW |
| 160 | `kr` | — | — |
| 156 | `now_t` | toma actual de NOW | — |
| 80 | `nm` | — | — |

## P1 — La propuesta con bytes: expandir las caras y los glifos sólo cuando la página los dibuja

**Hipótesis.** Los blobs empaquetados (LZ4) se expanden **una vez, todos, al arrancar** (`lz4_tables_init()` en
`firmware/src/lz4_tab.c`) y se quedan en RAM para siempre. Son datos **de sólo lectura** que el dibujo consulta
glifo por glifo: `AF_S_DATA_B` (8 920 B), `AF_M_DATA_B` (6 316 B, POOL), `KC_DATA_B` (1 982 B),
`AI16_DATA_B` (1 954 B), `FM6_ROMBANK_B` (1 408 B), `FM6_FACTORY_B` (1 024 B), `DM_PAT_B` (928 B). Hoy no hay
ninguna página que dibuje las siete caras a la vez, pero todas viven en RAM a la vez.

**Corte propuesto.** Un `lz4_tables_need(face)` por cara, con un mapa de "caras que esta página usa" que se fija
al entrar en la página. Al cambiar de página se liberan (sin tocar el blob) las caras que la nueva página no
nombra, y la primera lectura de una cara la expande. El punto de entrada ya existe y es único (`cv_alpha_hc`,
`gfx.c`), así que el coste es un test por glifo, no por píxel.

**Bytes antes y después (aritmética sobre el ELF de `d5ca2018`).**

| ventana | antes usado | antes libre | después usado | después libre |
|---|---:|---:|---:|---:|
| `.bss` (sola) | 93 228 | — | 78 964 (−14 264) | — |
| `.data + .bss` (la ventana) | 94 080 | 4 224 | 79 816 | **18 488** |
| POOL | 311 200 | 9 312 | 304 884 (−6 316, `AF_M`) | **15 628** |
| XIP | 574 508 | 7 114 | igual | igual (el blob ya está en XIP) |
| LOWBUF | 29 144 | 3 624 | igual | igual |

Desglose de la resta: `AF_S_DATA_B` 8 920 + `KC_DATA_B` 1 982 + `AI16_DATA_B` 1 954 + `FM6_ROMBANK_B` 1 408 =
**14 264 B** de `.bss`. Si se suman `FM6_FACTORY_B` (1 024) y `DM_PAT_B` (928), la ventana de RAM queda en
**77 012 B usados, 20 440 B libres**, y el POOL con `AF_M` liberada en **304 884 B usados, 15 628 libres**.

**Coste.** Una expansión LZ4 de hasta 8 488 B empaquetados cuando una página necesita una cara que no está: se
mide en µs en el lugar del cambio de página, nunca por muestra ni por cuadro. Alto riesgo de parpadeo si el mapa
de caras de una página está mal: por eso la prueba es el barrido completo de 7 505 frames, idéntico.

**Decisión original.** No aplicado en esa sesión. Abajo está lo que pasó cuando se intentó.

## P1, medido en `target.yml`: se revirtió, con los números

La forma posible de P1 resultó ser otra: liberar una cara no devuelve bytes, porque el arreglo sigue reservado. Para
que la ventana baje, dos o más blobs tienen que **compartir memoria**. Se probaron cuatro variantes sobre los tres
blobs que se leen copiando un registro (FM6_ROMBANK 1 408, FM6_FACTORY 1 024, DM_PAT 928), cada una con su build
AC791N real.

| intento | qué cambió | `.data+.bss` | POOL | XIP libre | módulos |
|---|---|---:|---:|---:|---|
| 1 | los 3 blobs en un arena de 1 408 B, `switch` por blob | 94 092 → **92 144** (−1 948) | 311 200 | 6 938 → 6 826 (−112) | `core` −38 FAIL, `storage + ota` −10 FAIL |
| 2 | igual, pero con tabla de offsets y un solo cuerpo | **92 144** (−1 948) | 311 200 | −76 | `core` +18 ok, `storage + ota` −10 FAIL |
| 3 | el banco de voces vuelve a su arreglo; arena de 1 024 B para los otros dos | **93 168** (−924) | 311 200 | −104 | `core` −8 FAIL, `storage + ota` −6 FAIL |
| 4 | igual, con el test inline y una expansión fría | **93 168** (−924) | 311 200 | −104 | `core` −18 FAIL, `storage + ota` −6 FAIL |

**Lo que sí se midió:** el arena baja `.data+.bss` entre **924 y 1 948 B** y no toca el POOL, el XIP del paquete, el
REACH ni el LOWBUF. La caída es real y reproducible.

**Por qué se revirtió igual.** Los dos módulos que toca el cambio están en su cap exacto antes de empezar:
`core + unattributed` venía con **+8 B** y `storage + ota` con **0 B**. El acceso al arena cuesta entre 76 y 112 B de
XIP repartidos ahí (la lectura de un arreglo pasa a ser una llamada que devuelve el puntero), así que cualquier
variante deja uno o dos caps en rojo. Un cap rojo bloquea el release, y recuperar 924 B de RAM a costa de bloquear
el release es el mismo problema que esta fase vino a cerrar. Se revirtió en `16ce945c`, con el árbol en el estado
anterior y todas las ventanas como estaban.

**Lo que queda para reintentarlo bien:** primero hay que liberar unos 150 B de XIP en `core + unattributed` y en
`storage + ota` (el gate de margen ya avisa que están en el límite), y recién después mover estos blobs. La otra
forma, sin código nuevo en esos módulos, es expandir en el punto de dibujo con un puntero fijo por página; pide el
mapa de caras por página que describe P1 y no se intentó.

## P2 — `persist_saved` (612 B): de copia a huella

`project.c` guarda una copia entera de `persist_t` para saber si hay cambios sin guardar; `editor_preferences.c`
y `editor_menu.c` la comparan **campo por campo**. Cambiarla por una huella (CRC-32 + generación) libera 608 B de
`.bss` (612 → 4) pero cambia los tres comparadores. Necesita revisar que ningún camino dependa de leer un campo
de la copia. No aplicado.

## P3 — Lo que no se toca, y por qué

- `fm6_exp2_tab`, `SINE`, `WT_GEN`: lectura por muestra o por cuadro; moverlas a XIP cuesta el slot y velocidad.
- `undo_st`, `mut_anchor`, `proj_wire_u`, `song_keep`, `gen_keep`, `reel`, `up_bank`: capacidad y estado.
- `hc_tab`: medido y descartado (tres slots, reconstruir cuesta más que ahorra).
- `trk`, `vpool`, `eng_arena`, `slot_arena`, `abuf`, `rc`, `dm_*`: seis pistas, 12 voces, 10 motores, ISR.
- `.L_MergedGlobals`: lo crea el compilador.
- `cv_rowh`, `cv_buf`: caché de dibujo verificada y lienzo máximo.

## Cómo se reprodujo

```bash
export PATH="$HOME/.qg-tools/llvm-mingw-20261202-ucrt-x86_64/bin:$PATH"
llvm-readelf -sW build/t2/felucca.elf   # símbolos con tamaño
llvm-readelf -SW build/t2/felucca.elf   # tamaño de cada sección
```

El ELF es el artefacto `ac791n-d5ca2018…` de `target.yml`. Ninguna cifra de este documento viene del `.map` ni de
una medición de otra fase.
