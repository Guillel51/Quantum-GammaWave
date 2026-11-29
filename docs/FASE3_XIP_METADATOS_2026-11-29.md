# FASE 3/10 — Metadatos, descriptores y páginas (2026-11-29)

Clases de medición: **build AC791N** (`./build.sh` limpio, toolchain `pi32v2`, `build/felucca.elf` y su `.map`);
**host x86-64** (`NO_PACKAGE=1 tests/run_tests.sh`) y el volcado de descriptores del propio firmware
(`tests/descdump.c` → `build/host/desc.json`, el mismo JSON que consume Web Studio). **WASM** no se ejecutó (§7).

## 1. Auditoría de metadatos: qué cuesta describir un parámetro

`param_desc_t` era, tras la FASE 1, de **16 B**: `label` (4) + `fmt,min,max,def` (4) + `names` (4) + **`unit` (4)**.
Medido en el ELF, no en los fuentes: **TP 2 032 B (127 filas) + GP 1 200 B (75)**, más **152 filas** de
descriptor repartidas por `eng_*.c` (`edit[8]` de 16 motores, `CH[]`, `LOFI_*`, `NOISE_*`, `AD_CH`, `FM7_EDIT`…).

Lo primero que dijo el enlazador: **el campo `unit` está a cero en las 202 filas de TP y GP — todas**. Sólo tres
filas de todo el firmware lo usan, y ninguna está en TP/GP: `NOISE_CLK` ("st"), y los dos `DETUNE` de motor
(ANALOG y PHASE, "ct"). Es decir: **~354 filas pagaban 4 B por una cadena que sólo tres nombraban**.

Otros datos que el inventario midió:

| dato | tamaño | redundancia real |
|---|---|---|
| listas de opciones (`N_*`, 79 arrays) | 3 396 B (676 punteros) | sólo `N_ONOFF` y `N_RT` son idénticas: **8 B** |
| filas de descriptor repetidas | TP 36 + GP 17 extras | **53 filas (636 B a 12 B/row)** con contenido idéntico |
| `PAGES[]` | 1 092 B (91 páginas × 12) | 91 filas todas distintas; 3 B de relleno por fila |
| `.rodata.str1.1` | 23 183 B | 0 duplicados (FASE 2, `tools/str_pack.py`) |
| `P_COUNT` / `G_COUNT` | **127 / 127** y 75 | límite alcanzado, sin ids libres (§4) |

Por qué las 53 filas repetidas **no** se pliegan: dos descriptores con el mismo contenido siguen siendo dos
objetos distintos en un array, y el firmware usa la **identidad de dirección** (`&TP[P_LWAVE]`, `&TP[P_ARATE]`,
`&TP[P_LPHASE]` en `param_format`/`param_icon`) además del índice. Compartirlos exige una tabla de punteros (o un
mapa id→fila) y una carga extra en **cada** lectura de descriptor, en el camino de dibujo y del encoder: 636 B por
una indirección en el camino caliente. **Rechazado**, medido.

## 2. El cambio: el descriptor baja a 12 B

`fmt` nunca sale de **0..15** (16 formatos, verificado sobre las 354 filas), así que los cuatro bits altos de su
byte estaban libres. El id de la unidad pasa ahí y el puntero desaparece:

```c
typedef struct {
    const char *label;
    uint8_t fu;                 /* F_* in the low nibble, the unit's id above it: FMT(d), UNIT(d) */
    int8_t min; uint8_t max; uint8_t def;
    const char *const *names;   /* F_ENUM */
} param_desc_t;                 /* 12 bytes */
#define FMT(d)  ((uint8_t)((d)->fu & 0x0Fu))
#define UNIT(d) ((uint8_t)((d)->fu >> 4))
```

Dos decisiones de seguridad, ambas para que el compilador impida el error silencioso:

1. **El campo se llama `fu`, no `fmt`.** Las 22 lecturas de formato del firmware (`switch`, comparaciones con
   `F_ENUM`/`F_SEMI`/`F_PCTINV`, el byte que manda el protocolo del editor) no compilan hasta pasar por `FMT()`,
   así que ninguna puede quedar comparando el byte entero contra un `F_*`.
2. **La unidad sigue siendo dato**, no una regla sobre la etiqueta: se probó derivarla de `label` y el propio
   `desc.json` lo desmintió — `TP[44]` es un `DETUNE` **sin** unidad, mientras los dos `DETUNE` de motor sí la
   llevan. Un id en la fila distingue lo que el texto no distingue.

`param_unit()` (params.c, 8 líneas) es el único sitio que convierte el id en texto: `{"", "st", "ct"}`. Lo leen el
protocolo del editor (`ED_DESC`), la tarjeta de HOME y el volcado de descriptores.

Se reescribieron **152 filas** de inicializador (el séptimo campo `, 0` sobraba) más los dos macros `PD`/`PE` y el
macro `FM4_EDIT`; las tres filas con unidad quedan explícitas: `{"CLOCK", F_INT | (U_ST << 4), 0, 127, 0, 0}`.

## 3. Resultado medido

| | FASE 2 | FASE 3 | Δ |
|---|---|---|---|
| `TP` (127 filas) | 2 032 B | **1 524 B** | **−508** |
| `GP` (75 filas) | 1 200 B | **900 B** | **−300** |
| las 152 filas de motor y varias, y la alineación de `.rodata` | — | — | **−740** (medido: −1 548 + 808) |
| la tabla de unidades de `param_unit()` | — | 12 B | +12 |
| **constantes XIP** | 118 240 B | **116 692 B** | **−1 548** |
| código XIP | 452 972 B | 453 092 B | +120 |
| **XIP total** | **571 212 B** | **569 784 B** | **−1 428** |
| **imagen / libre en el slot** | 575 992 / 7 620 B | **574 564 / 9 048 B** | **−1 428 / +1 428** |
| RAM `.data+.bss` | 90 648 B | 90 648 B | 0 |
| POOL / LOWBUF / NOINIT / RAMTEXT | 303 836 / 28 408 / 15 620 / 12 916 | idénticos | 0 |

Los **+120 B de código** son los 22 enmascarados `FMT()`, las dos llamadas a `param_unit()` y la función. De ellos,
**+64 B caen dentro de la región que mide `tests/target_budget.py` como `BLOCK_PATH`** (es un tamaño, no un ciclo):
34 171 B contra un presupuesto de 34 380, y `DRUM_PATH` 1 016/1 153 y `FM6_PATH` 404/404 siguen igual. Nada de esto
está en un bucle de audio: `FMT()` es un `and` de un ciclo sobre una estructura de sólo lectura, y `param_unit()`
sólo corre al dibujar una tarjeta o al responder al editor.

## 4. El límite de parámetros

Comprobado en el HEAD actual, desde el propio firmware (`desc.json`): **`P_COUNT` = 127 y `G_COUNT` = 75**, es decir
el espacio de parámetros por pista sigue **lleno** (127 es el último id que el registro de movimiento de 7 bits
puede nombrar). Esta fase **no añade ni un id nuevo**, no toca el orden de `P_E0..P_E7`, no cambia ningún
significado de parámetro y no toca el almacenamiento guardado: el cambio es de *representación del descriptor*, no
del espacio de ids. Por eso no hace falta migración ninguna.

## 5. Páginas: medido y rechazado por ahora

`PAGES[]` son 91 páginas × 12 B = **1 092 B**, con **0 B de padding** (el puntero de 4 B y los 8 B de campos caen
justos). Llevar el título a un desplazamiento de 2 B dejaría la página en 10 B y la tabla en 910 B: **182 B**.
Pero el desplazamiento **no se puede escribir en el inicializador de la fila** (la posición de un literal dentro de
un blob no es una expresión constante), así que pide un blob generado, las 91 filas reescritas a sus offsets y un
`PG_TITLE()` en los doce sitios que leen el título — **tres de ellos por carácter** (`title[0] == 'X'`,
`title[5]`, `title[6]`, el número de KIT de una página). 182 B es la menor de las oportunidades de tabla y la única
que se paga en indirección: **rechazada y registrada**. El comentario de `params.c` que describía esa conversión
como hecha era falso y ahora dice esto mismo.

## 6. Verificación

La prueba central de esta fase es que **la descripción que ve el resto del firmware y Web Studio no cambia ni un
campo**. `tests/descdump.c` vuelca, desde el firmware real, `P_COUNT`, `G_COUNT`, las 127 filas de TP, las 75 de GP,
cada motor con sus títulos de página, sus descriptores de EDIT y sus presets, los patrones de fábrica y las
constantes del protocolo: **117 472 B de JSON**.

| comprobación | resultado |
|---|---|
| `desc.json` antes vs después | **0 entradas distintas** de 246 + tablas de motor y presets; claves y orden idénticos; incluidos los tres `unit` |
| `tools/sync_editor_mock.py --check` | ok — cada lista de presets por motor y `PATTERNS` de `web/editor.html` son las del firmware |
| `node web/test_web.mjs` | **web tests passed** (la maqueta del editor y el protocolo) |
| protocolo `ED_DESC` | mismos bytes: el campo de unidad sigue emitiendo `""`, `"st"` o `"ct"` en las mismas filas |
| `./build.sh` en limpio, dos veces | mismas cifras (569 784 XIP, 574 564 imagen), reproducible |
| avisos del compilador | **el mismo conjunto que antes** del cambio (sólo se movió un número de línea) |
| `tests/target_budget.py` | rc 0: DRUM 1 016/1 153, BLOCK 34 171/34 380, FM6 404/404 — umbrales intactos |
| `tools/resource_map.py --check` · `tools/mem_map.py` | ok; RAM, POOL, LOWBUF, NOINIT sin cambio |
| `tests/ui_pixels.py` | **3 353 frames idénticos** |
| `tests/regress` | **316 renders dorados, 0 cambiados**; único rojo: el baseline de CPU de este host (§6.1) |
| `tests/editor_test.c`, `param_sweep`, presets, proyectos, SysEx | verde en la suite (§6.2) |

### 6.1 El rojo del host

Igual que en las fases 1 y 2 y por la misma causa: este host no tiene bloque de baseline de CPU
(`the exact key 'Linux x86_64|unknown|…' has no block`) y compara contra otra máquina. Los 316 renders dorados salen
idénticos y no se tocó ningún umbral.

### 6.2 Suite completa

`NO_PACKAGE=1 tests/run_tests.sh` sobre el árbol final: **4 607 comprobaciones `ok` y ningún `error:` ni `FAIL`**
hasta el grupo `regress`. Ese grupo (y sólo él) no llega a terminar dentro de la suite en este entorno —el proceso
se corta dos veces en el mismo punto, a los ~13 min—, así que se ejecutó el binario directamente: **316 renders
dorados, 0 cambiados, 0 perdidos, 0 fallos de salud, 0 de voces/routing, 0 crashes**, con el único rojo del
baseline de CPU (§6.1). Los grupos que la suite no alcanzó a lanzar se compilaron y ejecutaron uno a uno: `preset_swap`
ok (0 failed), `drumx` ok, `noise_test` ok, `wavetable` ok, `additive` ok, `ARENA` ok, `FM6` ok, `FM6 bank` ok.

Y los tres que hablan justo de esta fase: `param_sweep` (**70 parámetros, 0 DEAD**), `engine_param` (**240 knobs ×
3 presets, ninguno sin efecto**) y `editor_test` **passed** — el protocolo del editor sigue diciendo lo mismo
campo a campo.

## 7. Entrega sincronizada

| artefacto | estado |
|---|---|
| firmware AC791N | **hecho** (`./build.sh` rc 0, 574 564 B) |
| paquete `.fwsc` | **hecho** (610 946 B, identidad `FM-1_965`; el contenedor tiene tamaño fijo, el ahorro queda como holgura del slot) |
| manifiesto y checksums | **hecho** (`tests/manifest_test.py` rc 0) |
| Web Studio (`web/editor.html`, maqueta) | **verificado** (`sync_editor_mock --check`, `web/test_web.mjs`) |
| WASM / emulador / instalador / sitio / Firmware Hub | **bloqueado**: no hay `emcc` en este entorno y `build/emu/` no existe; `make_release.py --sync` se niega a inventarlo |
| publicación | **no ejecutada**: no hay artefacto WASM que la respalde y la versión no cambia |

## 8. Oportunidad restante, medida

1. **`names` de las filas F_ENUM** (4 B cada una): un índice de 16 bits a un blob de punteros ahorraría ~2 B por
   fila F_ENUM, pero exige el mismo blob generado que §5 y una carga extra en cada lectura de lista.
2. **`PAGES` 182 B** (§5) y **53 filas repetidas 636 B** (§1): ambas rechazadas con su razón, no con una excusa.
3. **`label`** (4 B × 354 filas = 1 416 B) sigue siendo el mayor premio de metadatos y el más caro: necesita un pool
   generado y un índice por literal, exactamente lo que la FASE 2 midió para `.rodata.str1.1` (0 duplicados).
