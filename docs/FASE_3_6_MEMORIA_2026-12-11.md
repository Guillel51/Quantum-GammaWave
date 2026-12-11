# Fase 3.6 — De dónde sale margen (2026-12-11)

Estado que se mide aquí es el que se publicó como **v3.4.1**. No hay cambio de firmware en este documento: es la
medición que decide si hay una optimización segura o no la hay (§4 y §11 de AGENTS.md).

## Qué se midió y sobre qué

| dato | valor |
|---|---|
| commit del árbol | `67c23c2c8d9e258be52302fd9ba777c58c02112e` (v3.4.1, identidad `FM-1_965`) |
| run de CI | `48810787463` (`target build`) |
| artefacto | `ac791n-67c23c2c…` (ELF, `.dis`, `.map`, `.fwsc`, `loader/`) y `resources-67c23c2c…` (`resources.json`, `budget.json`) |
| `felucca.elf` sha256 | `bfb1037c…` |
| `felucca.fwsc` sha256 | `a82c010db8e1ee6f39f4817b260724a43ff633cf5c2561f7febd962889ceb205` (el paquete publicado) |

Clase de la medición: **build AC791N real**, no una lectura de la unidad.

## Antes (este ELF)

```
XIP      577288 of 584306 B  ( 7018 free, floor 2304)
RAM       94092 of  98304 B  ( 4212 free, floor 4096)
POOL     311200 of 327680 B  ( 9312 free, floor 8192)
LOWBUF    29144 of  32768 B  ( 3624 free, floor 1024)
RAMTEXT    3940 of   5988 B  ( 2048 free, floor -)
NOINIT    15696 of  15696 B  (    0 free, floor -)
```

`margin_gate.py` con las tres `--allow-growth` que CI ya declara: **0 fallos, 2 ventanas justas** (RAM a 116 B de
su reserva de 1 024 y NOINIT a 0). Ese aviso es el motivo de esta fase: la RAM es la ventana apretada, no el XIP.

## Los tres candidatos, medidos por símbolo

`llvm-readelf -sW` + `llvm-nm -S` sobre el ELF del artefacto:

| símbolo | bytes | dónde | qué es | ¿se puede liberar? |
|---|---|---|---|---|
| `hc_tab` | 1 548 | `.bss` | 3 LUTs Huffman de 8 bits (caras M, L y los iconos), una por fuente | **No.** `HC_FONTS 3` y las tres fuentes se usan; `hc_lut` reconstruye el último hueco cuando cambia la fuente. Un caché de "último hueco" ya se midió y se rechazó (+16 B de XIP por un `cmp`, docs/BUILD_AC791N.md 8.2). Bajar a 1 ranura cambiaría el coste por glifo de cada cambio de cara. |
| `dx_core` | 1 320 | `.bss` | estado del kit DX por núcleo, `dx_core[MC_CPU() & 1]` | **No.** Hay dos núcleos de audio y cada uno puede correr el motor DX; quitar una ranura haría que un núcleo escriba el estado del otro. |
| `gen_keep` | 2 176 | `.bss` | copia de los `step` de las dos pistas del generador para UNDO | **No.** Es estado vivo entre `gen_go` y el UNDO del generador; no se recomputa. |
| **total** | **5 044** | | | **0 B liberables sin cambiar comportamiento** |

Los 3,3 kB del pedido no existen en estos tres símbolos: juntos son 5 044 B y ninguno es prescindible. Inventario
completo de `.bss` para que el próximo intento no vuelva a empezar: **102 símbolos ≥ 256 B, 97 650 B**; los mayores
son `trk` 10 040, `AF_S_DATA_B` 8 920 (SDK), `WT_GEN` 6 192, `eng_arena` 6 080, `fm6_exp2_tab` 4 100, `upf` 3 728,
`gen_keep` 2 176, `SINE` 2 050.

## TP y GP: medidos, y no viables

`build/measure_tpgp.py` sobre este ELF, con `tools/lz4blk.py` (`compress_opt`):

| tabla | crudo | LZ4 | ahorro |
|---|---|---|---|
| `TP` | 1 524 B | 600 B | 924 B |
| `GP` | 900 B | 470 B | 430 B |
| total | 2 424 B | 1 070 B | **1 354 B de XIP** |

No son 2 113 B: esa cifra es de v2.42 y el conjunto cambió.

**Por qué no se aplica.** `TP` y `GP` son `const param_desc_t` en `.text` (XIP) y el código las usa **por
dirección**: `d == &TP[P_LWAVE]`, `d >= &GP[G_SLMODE] && d <= &GP[G_SLDEP]`, `return &TP[id]`. Una copia
descomprimida en otro sitio rompe esas comparaciones. Descomprimir en RAM además pide 1 070 B en la ventana que
está a 116 B de su reserva: se cambiaría 1 354 B de XIP por 1 070 B de RAM, que es trasladar el problema, no
resolverlo. Con acceso directo comprimido cada lectura pagaría una decodificación en rutas de UI y de audio.

## Búsqueda nueva (sin repetir técnicas descartadas)

| prueba | resultado | lectura |
|---|---|---|
| `tools/dupdata.py` ventanas de 64 B | 0 B | ya estaba en el árbol |
| `tools/dupdata.py` ventanas de 32 B | 224 B en pares de 32 B, en `.text` | sólo se cobra con fusión de datos enlazados (`--icf`/merge), técnica ya excluida; 224 B no pagos |
| `tools/ram_holes.py` | 66 huecos, **246 B** (baseline 287) | el padding de RAM ya está por debajo de su baseline; reordenar estructuras daría < 246 B y toca cabeceras de estado |
| gate de margen contra `margin_baseline.json` | 0 fallos con las `--allow-growth` declaradas | no hay consumo nuevo sin declarar |

## Conclusión

En este commit **no hay un ahorro adicional seguro**: los candidatos son estado vivo, la compresión de `TP`/`GP`
rompe la identidad de dirección y cuesta RAM, y la deduplicación que queda (224 B) depende de una técnica ya
descartada. No se aplica ningún cambio, no se mueve ningún umbral y no se publica versión nueva.

## Candidatos para la próxima fase (con su prueba pendiente)

| candidato | bytes en juego | región | riesgo | prueba necesaria antes de tocar |
|---|---|---|---|---|
| Unión de instantáneas de proyecto: `undo_st` (15 360, `.pool`) contra `song_keep` / `mut_anchor` (3 840 + 3 840, `.bss`) | hasta 7 680 | RAM | alto: UNDO y anclas de mutación a la vez | demostrar que no son vivas a la vez (como se hizo con `qg_scratch`/`st_buf`) y que no cruza regiones |
| `WT_GEN` 6 192 + `fm6_exp2_tab` 4 100: tablas construidas al arranque | 0–2 000 | `.bss` | medio: audio en ISR | medir si hay pasos redundantes (p. ej. simetría) y probar bit a bit contra el render dorado |
| Huecos de padding de RAM | 246 | `.bss`/`.data` | bajo | reordenar sin cambiar accesos; medir con `ram_holes.py` |

## Anexo (2026-12-11): WT_GEN y fm6_exp2_tab, medidos

Sonda en el host que llama al código real del firmware (`build.py` genera las tablas, `lz4_tables_need()`,
`sine_init()`, `fm6_exp2_init()`, `wt_gen_init()`), 3096 y 1025 valores leídos después del arranque. Clase:
HOST, la misma aritmética entera que el objetivo.

### fm6_exp2_tab — 4 100 B (1 025 × uint32)

| comprobación | medida |
|---|---|
| valores repetidos con el anterior | 0 |
| primero / último | 0 / 1 073 741 824 |
| paso mínimo / máximo | 727 064 / 1 453 143 (**21 bits**) |
| simetría | ninguna (2^x no es simétrica en [0,1)) |

Ya se explota su única redundancia real: en XIP vive `FM6_EXP2_D2` (tres bits por punto, 1 662 B menos) y la
copia en RAM existe para que la ruta caliente lea RAM y no XIP. Con pasos de 21 bits no hay empaquetado a 16
que sea exacto, y la búsqueda es aleatoria (`tab[k]`, `tab[k+1]`), así que una suma de prefijos no sirve.
**No hay bytes que sacar sin cambiar la interpolación.**

### WT_GEN — 6 192 B (24 filas × 129 × int16)

| comprobación | medida |
|---|---|
| muestras | 3 096; 48 son cero (los dos extremos de cada fila, w[0] = w[128] = 0) |
| simetría de media onda | 15 de 24 filas son simétricas respecto del índice 64; 9 no (las de tipo seno) |
| filas idénticas | 3 iguales (L0 F0 = L1 F0 = L2 F0) y 2 iguales (L0 F6 = L1 F6): **21 únicas** |
| paso máximo entre muestras | 23 926 → no cabe en 8 bits |

Lo grande ya está tomado: media onda por fila (12 288 → 6 192), `WT_COEF` fuera de `.bss` y `SINE` en
diferencias. Queda un candidato exacto de **774 B** (3 filas duplicadas) y uno de 48 B (los extremos).

**Decisión: no se aplican.** Los 48 B piden un salto por muestra para ahorrar 48 B. Los 774 B piden que
`wt_pts()` resuelva la fila por un índice (una lectura más por muestra en el motor WAVETABLE), y
`tests/target_budget.txt` tiene `fm1_alnk0_irq` en 127/127: no hay holgura declarada. Además el índice tendría
que fijarse en el generador, que hoy no evalúa la normalización: sería una segunda implementación de la misma
aritmética. Queda como candidato con su prueba: mapa de filas, hash del render idéntico y `target_build` verde.

## hc_tab a dos ranuras y gen_keep: lo que se midió (v3.4.4)

**`hc_tab`: 1 548 → 1 032 B, −516 B de `.bss`.** `hc_lut` busca el código en todas las ranuras menos la última, y
esa última es la que se reconstruye, así que tres ranuras eran "2 fijas + 1 de trabajo". Con dos, la sonda de
host (una marca por reconstrucción, compilada aparte) cuenta sobre el barrido: por frame, 3..10 → 4..17
reconstrucciones (peor caso SONG 4 → 14, MENU 10 → 17). Una reconstrucción son ~600 operaciones enteras: el peor
frame paga ~6 000, menos de 0,2 % de su presupuesto. El XIP no cambia: es el tamaño de un array en `.bss`.

**`gen_keep` (2 176 B): no se puede empaquetar donde está.** Es estado vivo (UNDO de GEN), no una tabla. El
firmware sólo tiene descompresor LZ4 (`lz4_boot_expand`); no hay compresor en el objetivo, así que no puede
guardarse comprimido al hacer `gen_go`. Cambiar `step_t` de 17 a 15 B sí libera 256 B ahí, pero ya está medido
(1.3.1.1): ~4,4 KB de XIP y `region XIP overflowed by 3776 bytes`. Leerlo al UNDO pide además un búfer de 2 176 B
para restaurar, que es el que se quería ahorrar.

**El número exacto contra el suelo.** Con v3.4.2 la ventana RAM tenía 4 212 B libres y su suelo es 4 096: 116 B
de aire. Los 516 B de `hc_tab` la dejan en **4 728 B libres, 632 B sobre el suelo**. La reserva preventiva que
`margin_gate.py` avisa (1 024 B) queda **392 B corta**. Para cerrarla hacen falta 908 B, y no hay otro candidato
seguro medido: `gen_keep` no se comprime, `WT_GEN`/`fm6_exp2_tab` ya están recortados, y los candidatos de 774 B
de `WT_GEN` y de unión de búferes están descartados con su medición.

## Anexo 2 (2026-12-11, v3.4.5): la unión de instantáneas de proyecto — la prueba no se sostiene

**El candidato, con sus números reales del ELF de CI (`ac791n-4c3fc056`).** `undo_st` son **7 680 B**
(`2 × project_store_t`, `project.c:1777`), no 15 360. `song_keep` (3 840, `song_main.c:5`) y `mut_anchor`
(3 840, `project.c:1827`) están en **`.pool`**, no en `.bss`: los tres ya se movieron ahí en la fase 3.4, y
`resource_map.py` los cuenta en la ventana POOL (311 200 de 320 512, 9 312 libres). Una unión liberaría **POOL**, no RAM: no
toca los 4 728 B de `.data+.bss` ni la reserva de 392 B que falta.

**Por qué no son excluyentes (código, no nombres).** `undo_st[0]` vive desde el último `undo_mark()`
(`project.c:1970`) hasta el siguiente; nada lo invalida al dar PLAY ni al encender MUTATE. `mut_anchor` vive
desde `mut_keep()` (`project.c:1839`, llamado por `mutate_poll` al arrancar PLAY, `ui_input.c:2572` con OCT+ en
MUTATE, y `gen.c:1810` en cada pieza nueva) hasta el tope siguiente, que lo lee con `proj_import`. La secuencia
alcanzable: PLAY con MUTATE encendido (ancla fijada), y en ese mismo PLAY el usuario recupera una escena de FX
con OCT- (`ui_input.c:2353`, sin guarda de transporte) → `undo_mark()` escribe `undo_st[0]` mientras
`mut_anchor` sigue siendo el ancla. Las dos imágenes hay que tenerlas, y compartir bytes destruye el ancla que
`mutate_poll` importará en el próximo compás.

`song_keep` falla igual: se escribe en `chain_prepare` (`song_main.c:126`) y se lee al terminar la canción
(`song_main.c:426`), mientras un `undo_st[0]` tomado antes de PLAY sigue válido (el UNDO es válido durante la
reproducción: `undo_do` vuelve a arrancar el transporte, `project.c:2000`) y `undo_sound` lee la misma imagen
desde el cancelar del dado (`ui_input.c:1633`).

**Decisión: no se aplica.** La prueba de no-solapamiento —la que sí valió para `qg_scratch`/`st_buf`, donde el
driver de flash y el proyecto no se tocan a la vez— no se sostiene aquí: hay dos pares de imágenes vivas en el
mismo instante. Cualquier unión pediría primero invalidar el UNDO al dar PLAY o apagar MUTATE, que es quitar
función, y además movería el ahorro a POOL, no a la ventana que está corta.
