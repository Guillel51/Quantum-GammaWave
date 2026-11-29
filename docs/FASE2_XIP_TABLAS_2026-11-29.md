# FASE 2/10 — XIP de tablas, constantes y recursos (2026-11-29)

Clases de medición (AGENTS.md §4): **build AC791N** = `./build.sh` sin caché con el toolchain `pi32v2`
(`build/felucca.elf`, `.map`, `.bin`); **host x86-64** = `NO_PACKAGE=1 tests/run_tests.sh`;
**WASM/emulador** = no ejecutado (§8). Ninguna cifra sale de la FM-1 física, que no se tocó.

## 1. Punto de partida (FASE 1, HEAD `b0e7f8f6`, compilación limpia)

```
XIP: code 452 924 B + constants 118 940 B = 571 864 B from 0x2000120
RAM: .data+.bss 90 648 B of 98 304 B (7 656 B free)
image: 576 644 B of 583 612 B (6 968 B free in the app slot)
```

## 2. Auditoría de datos XIP: qué hay realmente (leído del linker, no de los fuentes)

`tools/xip_audit.py` sobre el ELF: **625 secciones de sólo lectura, 118 906 B, 0 B de padding**, ninguna
muerta. Por categoría: `other` 61 449 B · fuentes 23 812 B · curvas 22 939 B · presets 10 382 B ·
tablas de salto 324 B. Los objetos que cuentan:

| objeto | B | qué es | ¿tocable? |
|---|---|---|---|
| `.rodata.str1.1` | 23 183 | 2 079 literales de texto (11,2 B de media), 3 790 referencias | ver §3.1 |
| `AF_S_DATA` / `AF_M` / `AF_L` | 8 920 / 6 316 / 4 948 | glifos anti-aliaseados, Huffman de 4 bits | no: bajar más es degradar la tipografía |
| `PRESET_BLOB` | 7 680 | biblioteca de fábrica, empaquetada por diferencia + LZ4 | ya hecho (no se repite) |
| `UAC_FIR[80][24]` | 3 840 | FIR polifásico 44,1→48 kHz, Q15 | ver §3.3 |
| `AI12/AI16/AI24_DATA` | 3 855 / 2 178 / 637 | iconos anti-aliaseados | comprimir cambia píxeles |
| `LZ4_TAB_BLOB` | 3 401 | tablas del decodificador LZ4 | ya en uso |
| `GENRE` | 2 548 | 18 estilos de generación | §3.5 |
| `KC_DATA` | 1 982 | keycaps | sin redundancia |
| `TP` / `GP` | 2 032 / 1 200 | `param_desc_t` (127 + 75), ya 16 B sin padding | §3.4 |
| `DSTYLE` / `RECIPE` / `ICON_MAP` | 1 344 / 1 276 / 1 160 | estilos, recetas, iconos por etiqueta | **ICON_MAP: hecho** (§4) |
| `PAGES` | 1 092 | 91 páginas, 12 B cada una | §3.5 |
| `WT_COEF_NZ` / `PITCH_OCT` / `ENV_LIN` / `CH_INC` | 1 120 / 768 / 512 / 512 | tablas de síntesis, 32 bits reales | §3.2 |
| `BASS_ARCH` | 768 | 64 arquetipos de bajo | **hecho** (§4) |
| `PATTERNS` / `TANH_Q15` | 612 / 514 | patrones, tanh Q15 | sin redundancia |

## 3. Estrategias evaluadas (con el número que las descarta o las admite)

### 3.1 Textos: ya están deduplicados; empaquetarlos cuesta RAM o un índice por uso

`tools/str_pack.py` sobre la sección real: **0 literales duplicados** (ld ya fusiona los idénticos) y
**0 B de cola compartible** (ninguna cadena termina otra). Un árbol de prefijos dejaría **15 351 B de texto +
4 158 B de índices = 19 509 B**, es decir **3 674 B** menos, pero exige **un índice en cada uno de los 2 079
usos**: eso no es un cambio de datos, es una transformación de compilador sobre 2 079 sitios. Expandir al
arranque no cabe: **23 183 B** de texto contra **4 128 B libres en RAMTEXT**.

### 3.2 Tablas de 32 bits: los valores son de 32 bits de verdad y se leen por muestra

`PITCH_OCT` (≈6,5·10⁸), `ENV_LIN` (1,2·10⁷), `CH_INC` (≈1·10⁶) y `WT_COEF_NZ` (±2³⁰) son coma fija completa:
ninguna cabe en 16 bits y las cuatro se leen **en la ruta de audio**. Deltas o entropía obligarían a decodificar
por muestra, que la fase prohíbe. No se tocaron.

### 3.3 `UAC_FIR` (3 840 B): ya está a la mitad y generarla cuesta RAM

Los 80 fases guardados son la mitad de las 160 (la fase 159-p es la p invertida, ya explotado) y se leen por
muestra en el remuestreador USB. Regenerarlas al arranque desde la Kaiser pediría **3 840 B de `.bss`**, que
dejaría la RAM libre en **3 816 B**, por debajo del suelo de 4 096 B: **rechazado por presupuesto**, no por
tamaño.

### 3.4 `param_desc_t` (TP 2 032 + GP 1 200): no queda padding que quitar

El commit anterior ya lo llevó de 20 a 16 B (fmt/min/max/def a un byte cada uno). Hoy son
`ptr + 4 + ptr + ptr` = 16 B exactos, **0 B de relleno**. Bajar `label`/`unit`/`names` a desplazamientos de
16 bits ahorraría 4 B por entrada (**808 B** en TP+GP), pero exige un **pool de cadenas generado** y toca
inicializadores de 202 descriptores: queda como la mayor oportunidad pendiente, medida (§7).

### 3.5 `PAGES`, `RECIPE`, `GENRE`, `DSTYLE`: relleno real, pero pequeño por fila

`page_t` es 11 B alineados a 12 (**91 B** de relleno en 91 páginas) y además `pg->title` es un puntero;
llevarlo a desplazamiento pide un pool de títulos y toca 10 sitios, varios de ellos leyendo
`title[0]`, `title[5]`, `title[6]`. `RECIPE` (29 filas, 1 B de relleno + tres punteros por fila) daría **116 B**;
`GENRE`/`DSTYLE`, unas decenas. Se dejan medidos para una fase que pueda pagar el pool compartido de una vez
junto con §3.4, en lugar de tres pools distintos.

### 3.6 Tablas duplicadas entre el firmware y las herramientas web: ninguna

Las herramientas web no llevan copia de estas tablas: lo que comparten es el **generador** (`tools/gen_ui_palettes.py`
escribe sólo el `.h` del firmware; `ui_palettes.h`, `ui_icons.h` y `preset_cats.h` viven en `build/gen/`) y los
JSON que el propio build produce. Buscar `BA_OFFBEAT`, `ICON_LEVEL` o `GAMMAWAVE` en `web/` sólo encuentra la
marca en el HTML. No hay un byte de flash pagado dos veces por ese lado.

### 3.7 Empaquetar tablas con punteros: imposible por relocaciones (y ahora menos)

`firmware/src/lz4_tab.c` ya documenta que `DSTYLE`, `RECIPE` e `ICON_MAP` suman 21, 87 y 145 punteros y **no
se pueden empaquetar así**: los bytes del objeto tendrían la dirección enlazada y ningún `memcpy` la
reconstruye. Esta fase **quita la relocación de ICON_MAP** (§4), así que esa tabla queda como candidata a LZ4
en una fase posterior — junto con su pool de etiquetas.

## 4. Lo que se cambió: el relleno de dos tablas, que no es dato

Dos tablas de sólo lectura pagaban la alineación del puntero con bytes que no contienen nada.

### 4.1 Iconos por etiqueta → dos arrays paralelos (`firmware/src/icons.c`)

`icon_map_t` era `{ const char *label; uint8_t icon; }`: 5 B alineados a 4, es decir **8 B por fila con 3 de
relleno**. Las tres tablas que lo usaban pasan a `const char *const *_LBL[]` + `const uint8_t *_ICO[]`, en el
mismo orden y con la misma búsqueda lineal (`str_eq` sobre la etiqueta, devuelve el icono del mismo índice).
Un `_Static_assert` por tabla impide que una etiqueta quede sin su icono.

| tabla | filas | antes | después | Δ |
|---|---|---|---|---|
| `ICON_MAP` | 145 | 1 160 B | 725 B | **−435** |
| `WAVE_ICON` | 13 | 104 B | 65 B | **−39** |
| `engine_icon` (`M[]`) | 14 | 112 B | 70 B | **−42** |

### 4.2 Arquetipos de bajo → tres arrays (`firmware/src/gen_tables.c`, `gen.c`)

`barch_t` era `{ const char *n, *f; uint8_t bars; }`: 9 B alineados a 4 = **12 B por fila con 3 de relleno**.
Ahora `BASS_PAT[]`, `BASS_FEEL[]` (sólo las filas que tienen feel) y `BASS_BARS[]`, con las mismas `BA_*` y el
mismo orden. `gen_808()` y `gen_bass()` leen las tres a través de `gs.ba`, como antes leían la fila.

| tabla | filas | antes | después | Δ |
|---|---|---|---|---|
| `BASS_ARCH` | 64 | 768 B | 576 B | **−192** |

### 4.3 Coste en código

Las tres búsquedas de icono y los dos generadores indexan dos arrays en vez de una fila de struct:
**+48 B de código XIP** (452 924 → 452 972). No hay trabajo nuevo en el arranque (no se descomprime nada) ni
en la lectura: el mismo número de comparaciones de cadena, una carga más por acierto.

## 5. Resultado medido

| | FASE 1 | FASE 2 | Δ |
|---|---|---|---|
| código XIP | 452 924 B | 452 972 B | +48 B |
| constantes XIP | 118 940 B | **118 240 B** | **−700 B** |
| **XIP total** | **571 864 B** | **571 212 B** | **−652 B** |
| **imagen / libre** | 576 644 / 6 968 B | **575 992 / 7 620 B** | **−652 / +652 B** |
| RAM `.data+.bss` | 90 648 B | 90 648 B | **0** |
| POOL / spare | 303 836 / 16 672 | 303 836 / 16 672 | 0 |
| LOWBUF / NOINIT | 28 408 / 15 620 | 28 408 / 15 620 | 0 |
| RAMTEXT | 12 916 / 4 492 libre | 12 916 / 4 492 libre | 0 |

Ningún dato se movió a `.bss`: **no se gastó un byte de RAM** ni se tocó la ruta de audio.

## 6. Exactitud y pruebas ejecutadas

**Reconstrucción byte a byte** (comparación de las tablas nuevas contra la definición anterior leída de
`git show HEAD:`): `ICON_MAP` **145/145 pares idénticos**, `WAVE_ICON` **13/13**, `M[]` **14/14**,
`BASS_ARCH` **64/64 filas idénticas** en (patrón, feel, compases), **0 discrepancias**.

| comprobación | resultado |
|---|---|
| `./build.sh` en limpio, **dos veces** | mismas cifras las dos veces (571 212 XIP, 575 992 imagen, `.fwsc` 610 946 B): reproducible |
| `./build.sh` en limpio | rc 0; `build/felucca.bin` 575 992 B; `.fwsc` 610 946 B (sin cambio: el empaquetador rellena el slot del app), identidad `FM-1_965` |
| `tests/target_budget.py` | rc 0: `DRUM_PATH` 1 016/1 153, `BLOCK_PATH` 34 107/34 380, `FM6_PATH` 404/404 — umbrales sin tocar |
| `tools/resource_map.py --check` | ok: XIP, RAM, POOL, LOWBUF, NOINIT sobre su suelo |
| `tools/mem_map.py` | `.data+.bss` 90 648/98 304; LOWBUF 28 408/32 768; POOL 303 836 (spare 16 676); NOINIT 15 620/15 696 |
| `tests/manifest_test.py` | rc 0: el manifiesto nombra este commit y verifica |
| `NO_PACKAGE=1 tests/run_tests.sh` (host x86-64) | ver §6.2 |
| barrido de UI (`tests/ui_render`) | 220 pantallas × 22 paletas: **0 hallazgos de lint**, 0 tintas sobre su color |
| `tests/ui_pixels.py` | **3 353 frames idénticos**: ningún icono se movió de su tarjeta |
| renders dorados de audio (`tests/regress`) | **316 renders, 0 cambiados** |
| determinismo | la suite incluye generación/proyectos; nada aleatorio se añadió (las tablas son `const`) |
| presets y proyectos antiguos | cubierto por la suite (persistencia, carga de proyectos, upgrade) |

### 6.2 El rojo del host, igual que en la FASE 1 y por la misma razón

`tests/regress` cierra con `1 CPU budget failures` porque **este host no tiene bloque de baseline de CPU** y
mide contra otra máquina (`the exact key 'Linux x86_64|unknown|13.3.0' has no block`). En la FASE 1 se probó con
un control desde HEAD limpio que el rojo existe **sin** los cambios, y los 316 renders dorados salen idénticos.
No se tocó ningún umbral.

## 7. Oportunidad restante, ya medida (para las fases siguientes)

1. **Pool de cadenas para `param_desc_t`**: 202 descriptores × 4 B = **808 B** (TP+GP), más los títulos de
   `PAGES` (**182 B** con el pool) y las etiquetas de `ICON_LBL` (ahora `580 B` de punteros, que el pool
   dejaría en ~290). El pool tiene que ser **generado desde una fuente común** para no mantener dos copias.
2. **`RECIPE` 116 B**, `GENRE`/`DSTYLE` unas decenas, por el mismo patrón de arrays paralelos.
3. **`ICON_MAP` ya sin relocaciones**: candidata real a empaquetado LZ4 + `.bss` si una fase acepta gastar
   ~725 B de RAM (hoy hay 7 656 B libres y el suelo es 4 096).

## 8. Entrega sincronizada: hasta dónde llega este entorno

| paso | estado |
|---|---|
| firmware AC791N | **hecho** (`./build.sh` rc 0) |
| paquete `.fwsc` | **hecho** (610 946 B, `FM-1_965`; el contenedor tiene tamaño fijo, el ahorro queda como holgura del slot) |
| manifiesto del build / checksums | **hecho** (`tests/manifest_test.py` rc 0) |
| WASM / emulador / Web Studio | **bloqueado**: no hay `emcc` (Emscripten v6.0.11) en este entorno; `build/emu/` no existe |
| instalador / sitio / Firmware Hub / publicación | **no ejecutado**: `tools/make_release.py --sync` exige `build/emu/` y se niega a inventarlo |

El árbol publicado sigue coherente y sin tocar (`tools/make_release.py --check` → ok, v2.27.0): esta entrega no
reescribe esa release ni su versión, porque no hay artefacto WASM que la respalde.
