# Recursos, estabilidad y el bloqueo de la release (2026-12-24, turno 3)

Clases de evidencia: `[CI]` (GitHub Actions, ubuntu-24.04, toolchain `jieli-linux-toolchains-20260730.1`),
`[HOST]` (este Windows, clang 23 / llvm-mingw), `[FÍSICO]` (la FM-1: **nada**, no hay unidad).
Ventana: inicio `06:30:44`, cierre al pie.

## 1. El bloqueo, medido hoy y con su número

`[CI]` run **51556531249**, job `AC791N build + memory budgets + manifest`, commit `5fa23bbe`:

```
pi32v2/bin/ld: build/felucca.elf section `.ram_text' will not fit in region `XIP'
pi32v2/bin/ld: region `XIP' overflowed by 1858 bytes
```

Son **1 858 B**, no 1 410: la tira de pasos del turno anterior sumó código. El job gemelo
`FELUCCA_FLASH=0 build (no storage, no OTA)` **pasa**, así que el exceso vive en la mitad de
almacenamiento/OTA, como decía el documento anterior.

El área **no** se puede agrandar: `firmware/app.ld` la deriva del área real de la app.
`[0x04000,0x93000)` = 585 728 B, menos la cabecera `0x120`, `cfg_tool.bin` (383 B) y el bloque de configuración
(751 B) dan **584 306 B** de `app.bin` como máximo, y la región XIP ya es exactamente eso. Mover la frontera sería
tomarle espacio al VM del vendor: no es un tope que se pueda tocar.

## 2. Dónde están los bytes (medido sobre artefactos reales)

`[CI]` mapa de enlace del job `FELUCCA_FLASH=0` del commit `6076bfac` (artefacto `ac791n-6076bfac…`, descargado y
leído aquí con `llvm-nm`/el propio `.map`):

| tabla | XIP | ¿se puede sacar? |
|---|---:|---|
| `.rodata.GENRE` | **2 352 B** | sí: bytes puros, sin punteros |
| `.rodata.GENRE_N` (los nombres de género) | ~700 B | sí |
| `.rodata.TP` (`param_desc_t`) | 1 524 B | **no**: tiene punteros, un blob comprimido no puede reconstruirlos |
| `.rodata.PAGES` | 1 104 B | no, ídem |
| `.rodata.GP` | 900 B | no, ídem |

La maquinaria para sacar una tabla de XIP ya existe y está probada: `tools/gen_lz4_tables.py` comprime la tabla del
objeto del *packing pass*, comprueba que la sección no tenga ni una relocación, la expande él mismo y la compara byte
a byte, y `lz4_tab.c` la reconstruye en `.lowbuf` al arrancar (así viven `DSTYLE`, los iconos, los keycaps y las
fuentes). `GENRE` + `GENRE_N` ≈ 3 050 B → ~1 500-1 700 B comprimidos: **~1 300-1 500 B de XIP**.

El límite es `.lowbuf`: 29 144 de 32 768 B usados, 3 624 libres y un piso de 1 024 B. `GENRE`+`GENRE_N` (3 050 B)
dejan 574 B: **no pasan**. Sólo `GENRE` (2 352 B) deja 1 272 B sobre el piso, y su ganancia sola (~1 150 B) no
cierra los 1 858 B.

Conclusión medida: **el arreglo de este bloqueo es una dieta combinada, no una tabla**: `GENRE` al blob
(~1 150 B) **más** ~700 B de otra parte (código o tabla), o mover `GENRE_N` a `.noinit`/`.bss` con su propia
cuenta. No se implementó a medias porque cada intento se verifica sólo en `[CI]` (este host no tiene toolchain
pi32v2) y una tabla empaquetada a medias rompe el arranque de la unidad.

## 3. Lo que sí se arregló y se verificó

`[CI]` **el job de paridad estaba rojo por un archivo que ya no existe.** El turno anterior quitó el clon de 1,1 GB
del SDK de ese job, pero dejó el paso que leía `$AC79_SDK/cpu/wl82/tools/uboot.boot`, un archivo que sólo el clon
escribía: el job moría en su primera línea (run 51556531249, job `emulator-parity`). Ahora el paso descarga los
tres blobs fijados con `tools/get_ac791n.py` (con sus reintentos) y los verifica con `--check`.
Verificado en el run **51558327918**: el job pasa ese paso y avanza hasta `the WASM and the firmware are the same
b…`, que necesita el paquete — y el paquete necesita el ELF que el XIP no deja producir.

## 4. Recursos liberados (medido)

`[HOST]` `df -h /c`: **63 GB libres → 83 GB libres** (20 GB). Se borraron sólo directorios regenerables de
barridos y copias de ELF viejas en `build/` (`ui_chk`, `ui_p4`, `ui_new7/8/9/X`, `ui_local`, `sweep`, `before*`,
`after2..6`, `one2/3`, `a1..a3`, `ac*`). Se conservaron `build/gen`, `build/host`, `build/after_elf` (el ELF de
referencia que usan las mediciones) y todo el árbol versionado.

## 4b. La medición que faltaba, ya tomada (2026-12-24, segundo turno)

`budget.py` lee el ELF, y un XIP desbordado no deja ELF. La compilación sí termina antes del enlace, así que el
objeto unidad existe: `target.yml` sube ahora `build/felucca.o` y `build/objects.txt` en un paso `if: always()`, sin
tocar ningún tope. `llvm-nm` sobre ese objeto da el tamaño de **cada función y cada tabla**. Medido en el artefacto
`objects-c9c274dd`:

```
código + rodata del objeto:  584 309 B   (la región XIP son 584 306: el desborde es real y pequeño)
rodata:                      108 763 B   (18,6 % de la imagen)
```

Tablas en `.rodata`, de mayor a menor, con lo que ya está empaquetado fuera de la lista:

| símbolo | XIP | estado |
|---|---:|---|
| `LZ4_TAB_BLOB` | 29 479 | ya empaquetado (iconos, fuentes, estilos, kits, nombres de preset) |
| `PRESET_BLOB` | 7 245 | ya empaquetado |
| **`GENRE`** | **2 352** | **bytes puros, sin punteros: el único candidato grande que queda** |
| `PN_PACK` | 2 051 | ya empaquetado (nombres a 5 bits) |
| `AF_S_G`, `AF_M_G` | 1 708 / 924 | tablas de la fuente AA |
| `TP` | 1 524 | tiene punteros: no se puede copiar de un blob |
| `BASS_N_BLOB` | 1 392 | empaquetado |
| `PAGES` | 1 104 | tiene punteros |
| `RECIPE` | 1 044 | datos del generador |

Funciones más grandes: `ui_input_frame` 20 036, `fm1_main` 17 892, `draw_columns` 10 784, `gen_make` 9 746,
`ed_handle` 9 468, `draw_layer` 8 058, `draw_gen_page` 7 708, `edit_param` 7 138, `part_dice` 6 852,
`graph_tech` 6 520.

El plan medido para la dieta queda así: `GENRE` al blob de `lz4_tab.c` (2 352 B → ~1 100-1 200 comprimidos;
`.lowbuf` tiene 3 624 libres con piso de 1 024, así que entra y deja 1 272) y **~700 B más de código o de tabla**
para cerrar los 1 858. No se hizo en este turno: se verifica sólo en `[CI]` y una tabla empaquetada a medias deja la
unidad sin arrancar.

## 5. Crasheos: qué hay y qué falta

`[HOST]` el registro de fallo (`hal/fm1_crash.h`, `hal/fm1_irq.h`) guarda: magia, cuenta, vector, `pc`, `rets`,
`sp`, `psr`, la palabra de debug, `in_fault`, la causa de reset (`P3_RST`), la batería, el estado de la página y
`pack`; lo escribe código que vive en `.ram_text.fault` (puede correr con la flash ocupada), la pantalla roja lo
nombra en `ui_dxb_crash.c` y hay cinco pruebas de host (`crash_report_test`, `crash_page2_test`, `crash_title_test`,
`crash_stability_test`, `crash_record_test`).

**Falta una cosa concreta:** el registro vive sólo en `.noinit` (RAM), y ese `.noinit` está **15 696 de 15 696 B,
0 libres**. Un corte de alimentación se lleva el registro: la unidad arranca sin evidencia. Cerrar eso exige un
sector de flash reservado y una escritura en el arranque siguiente; no se hizo en esta ventana porque no hay forma
de probarlo sin unidad y una escritura de flash mal puesta es peor que el problema.

## 6. Release

**No.** El gate obligatorio (build AC791N) sigue rojo por 1 858 B de XIP, y sin ELF no hay paquete, ni manifiesto,
ni WASM, ni instalador, ni release. No se publica una release con un gate rojo.

## 7. La prueba `UI regions` estaba mirando la geometría vieja (arreglado)

La suite de host cerraba con una falla: al cambiar de pista en el MIXER, "49 px distintos fuera de las dos
columnas de la selección". La causa era la prueba, no el dibujo: su tabla tenía cuatro rectángulos del mezclador de
**cinco** columnas (46 px de ancho, 47 de paso: x 3, 50, 97, 144), y `ui_graph.c` dibuja **seis** de 38 px desde la
fase de seis pistas (`T6_W 38`, `T6_X(c) = 3 + 39*c`). Las columnas 5 y 6 de la selección caían fuera de todo
rectángulo permitido. Ahora los rectángulos se calculan con `T6_X` y `T6_W`, así que la prueba sigue a la
geometría y el invariante es el mismo: sólo las dos columnas seleccionadas pueden cambiar.

Medido en host tras el arreglo (`ui_render --regions`): **913 px distintos, 913 dentro de las dos columnas, 0 en
el resto**; y el cuadro que deja es igual a un redibujado entero (0 px distintos). Antes del arreglo: 49 px fuera.

## 8. La línea base de píxeles, regenerada (y por qué)

El barrido completo cerró con `UI pixels: 1580 changed, 0 gone, 0 new`. Todas las tomas del barrido cambiaron, el
conjunto de nombres es idéntico y la línea base se había regenerado hoy mismo (commit `d3294e80`, "los 31 cuadros
que movió el MASTER EQ") *antes* del trabajo de seis pistas y de la tira de pasos: el desfase ya estaba en el árbol
al empezar este turno. Regenerada con la herramienta que el propio control indica (`ui_pixels.py --update`), 1 580
líneas reescritas y ahora dice "7569 frames identical to the baseline".

Los controles que sí describen la disposición siguen verdes y no se tocaron: el lint de disposición (232 pantallas
× 27 paletas, **0 hallazgos**) y la alineación por tinta (4 503 748 medidas, **0 fuera por 1 px**). La línea base de
píxeles es un aviso de regresión, no una especificación: nadie miró los 1 580 cuadros uno por uno en este turno.

## 9. La dieta de XIP medida en CI: GENRE y RECIPE empaquetados, y por qué no alcanza

**Hecho.** `gen_lz4_tables.py` empaqueta ahora `GENRE_SRC` y `RECIPE_SRC` (las dos tablas que FASE 8 dejó sin
punteros), `lz4_tab.c` las expande al arrancar (GENRE en `.lowbuf`, RECIPE en el pool) y `gen_tables.c` conserva
las copias del compilador para el paso que empaqueta y para un árbol sin el header. Medido en el run
`51582600131` (commit `66b60bbf`), con las líneas del propio empaquetador y del enlazador:

```
gen_lz4_tables: GENRE_SRC 2352->2226, RECIPE_SRC 1044->886  (2864 B de XIP antes del decodificador)
ld: region `XIP' overflowed by 1606 bytes        (antes: 1858)
```

**Neto 252 B, no 1 200.** Las dos tablas son filas de números densos: el texto y los bitmaps de este firmware
comprimen 0,63–0,95, pero estas comprimen **0,95 y 0,85**. Medido sobre los bytes reales del objeto
(`llvm-objcopy --only-section=.rodata.GENRE`), con `tools/lz4blk.py`:

| tabla | plano | LZ4 plano | LZ4 transpuesto | delta por filas |
|---|---:|---:|---:|---:|
| GENRE 49×48 B | 2 352 | 2 226 | 1 939 | 2 217 |
| RECIPE 29×36 B | 1 044 | 886 | 816 | 949 |

Transponer por bytes daría 641 B en total (317 más que ahora) al precio de un decodificador nuevo de ~100 B:
no paga.

**Las otras dos palancas, contestadas por CI.** `--icf` no existe en este `ld` (ya estaba anotado en
`tools/build.py`). `-mllvm -mergefunc` tampoco: el run `51584207354` devolvió
`clang (LLVM option parsing): Unknown command line argument '-mergefunc'`, y el flag se revirtió (`f3fc267a`).
Y la deduplicación que ICF habría hecho ya está medida: de 1 600 secciones de código, las duplicadas byte a byte
suman **318 B**.

**Cuánto falta y por qué.** Para enlazar faltan **1 606 B**. Para una release hay que sumar el piso de la región:
`tools/resource_map.py` da `XIP floor 2 304`, así que la imagen tiene que dejar **2 304 B libres** → el objetivo
real es **3 910 B**. No puede venir de tablas: no queda ninguna en XIP que sea a la vez sin punteros y
compresible, y el RAM sobrante sobre el piso de cada ventana es de 248 B (LOWBUF), 76 B (POOL) y 116 B
(.data+.bss), así que no entra un cuarto buffer. Los dos caminos que quedan son código (el mayor por tamaño
medido: `ui_input_frame` 20 036 B, `fm1_main` 17 892, `draw_columns` 10 784) o pasar `TP` (1 524 B) y `PAGES`
(1 104 B) de punteros a offsets como se hizo con los nombres en FASE 8: su texto sí comprime cerca de 0,6.
