# Recuperación de XIP: auditoría, compactación y reutilización (2026-12-08)

Rama `fx-339`. Todo número de esta página sale del **ELF AC791N real** que produce `target.yml` en CI
(clase AC791N), nunca de estimaciones HOST: la clase se dice en cada medición. Lo que no se midió se dice
que no se midió.

## 1. Dónde está la imagen (medido, run 47965217705, commit `3c96703a`)

| | v3.3.38 (publicado) | árbol actual | delta |
|---|---|---|---|
| `.text` (code + constants) | 576 900 | 577 924 | **+1 024** |
| imagen | 581 692 B | 582 716 B | +1 024 |
| slot de la app | 584 306 B | 584 306 B | — |
| XIP libre | 2 614 B | **1 590 B** | −1 024 |
| piso de `resource_map` | 2 048 B | 2 048 B | **faltan 458 B** |
| RAMTEXT: llamadas más allá del fin del código | — | 8 216 B ✓ | (mínimo 8 192) |

El `xip_audit --diff` por símbolo atribuye el crecimiento de la etapa anterior, con nombre y número:

| símbolo | v3.3.38 | ahora | delta |
|---|---|---|---|
| `draw_layer` | 7 984 | 8 344 | **+360** (capa REC: tarjetas y mapa) |
| `ui_input_frame` | 30 232 | 30 578 | **+346** (manejadores y tablas de salto de REC) |
| `fm1_main` | 17 920 | 18 132 | **+212** (inlining de los callees nuevos) |
| `add_render` / `wheel_render` | 752 / 702 | 802 / 746 | +50 / +44 |
| `plate_base` (nueva) | 0 | 42 | +42 |
| `rng_range` (nueva) | 0 | 32 | +32 |
| `cv_rrect` | 1 864 | 1 892 | +28 |
| `drum_lane_txt` + tabla | 0 | 24 + 64 | +88 |
| `UI_PALETTES` | 352 | 416 | +64 (5 temas) |

Suma nombrada: **+1 363 B** crecidos, **−370 B** ahorrados (los colapsos de `heat_col` y compañía), más los
anónimos: **+1 024 B netos**.

## 2. Intentos de compactación de la capa REC, con su número

| intento | commits | resultado medido |
|---|---|---|
| `rng_range` noinline + `slot_arena_at` inline + `drum_lane_txt` con tabla | `c9415035`, `624afde2` | code 469 788 → 469 744, const 108 200 → 108 228: **−16 B netos** |
| `slot_arena_at` de `static inline` a macro | `3d85a95d` | code 469 744 → 469 724, const 108 228 → 108 248: −20 code, +20 const: **0 B** |
| tarjeta STEPS desde `P_SLEN` en vez de recorrer `NSTEP` | `3c96703a` | code 469 724 → 469 672: **−52 B code**, +4 const |
| `layer_rec` en un cuerpo con `rec_key_cell` + tabla de dos filas, `rec_key` con una sola salida, `rec_clear_motion` sin su array de 20 B, envoltorios `apply_preset`/`set_engine` como macros | `49b269a6` → revertido en `3f35059b` | **+16 B** (code +12, const +4) y el render del mapa REC idéntico píxel a píxel (verificado con `QG_DUMP` en QUANTUM): no convenía, se revirtió |

Los tres que quedan en el árbol suman **−64 B netos**. Los dos que costaron bytes se revirtieron con su
número y su motivo, que es lo que la etapa pide de un intento que no conviene.

### Falsos positivos del auditor, comprobados contra el código

- **`rng_range` (32 B) y `grr` (32 B)**: mismo cuerpo, distinto generador (`rng_state` en `libc.c`, `gq` en
  `gen.c`). Fusionarlos cambiaría la secuencia de los dados y de las variaciones. **No son duplicados.**
- **`gch` (30 B) y `chance` (30 B)**: igual, `gr()` contra `rng()`.
- **`set_engine` / `apply_preset` (28 B cada uno)**: una línea cada uno pero con callees distintos
  (`set_engine_of` y `apply_preset_to`, ambas con la pista como parámetro): no son el mismo cuerpo.
- **`lcd_rule` / `cv_rule`, `tl_take` / `steps_sig`**: distinto destino (LCD directo contra canvas) y
  distinta firma de pasos. No son duplicados.
- **`N_CLEN` ↔ `N_FM6_ALG` (128 + 64 B)**: las ventanas coinciden en los literales `"1".."32"`, pero las
  tablas son arrays de punteros: en C no se pueden inicializar por concatenación desde otra unidad, y
  apuntarlas a una tabla compartida las volvería escritura en RAM. Queda anotado, no es un ahorro directo.

### Lo que el linker no da

`--icf=all` (plegado de código idéntico) ya se intentó en la etapa anterior y **el linker de la cadena
pi32v2 lo rechaza** (`unrecognized option`, anotado en `tools/build.py`). No se repite.

## 3. Por qué no alcanza con reescribir REC

La capa REC completa (mapa de tres filas, celdas de acción, tres valores, manejadores, LEDs y las dos
acciones) ocupa del orden de **700-800 B**, repartidos entre `draw_layer` (+360), `ui_input_frame` (+346) y
`fm1_main` (+212, inlining). Las tres reescrituras medidas arriba movieron ese bloque entre −52 y +16 B:
el compilador ya compila a tamaño y el código no tiene grasa evidente, así que **de ahí no salen 458 B**
sin cambiar el alcance de una función, y la etapa prohíbe quitar filas, funciones o información.

Las dos vías que sí pueden cerrar la diferencia, en orden de coste:

1. **Empaquetado por glifo de la fuente S** (§4), que es la única oportunidad documentada de recuperar
   cientos de bytes de datos, y hay que medirla antes de escribirla.
2. **Decisión de alcance sobre lo que 3.3.39 agrega**: la capa REC, los cinco temas y sus rampas son
   ~1 024 B de XIP. Publicar 3.3.39 exige elegir entre ellas o abrir espacio con (1). No se recorta nada
   sin autorización del propietario.

## 4. Fuente S: evaluada, **no implementada, no medida**

`AF_S_DATA` (8 920 B de glifos) viaja como un bloque LZ4 de 1 708 B (`AF_S_G`): 5,2× ya. La propuesta de
la política (bloques LZ4 por glifo + tabla de offsets + caché del último glifo) tendría que ganarle a esa
relación perdiendo las coincidencias entre glifos vecinos y pagando 2 B de offset por glifo, el
decodificador y la caché. **Sin prototipo no hay número**, y esta etapa no la implementó.

## 5. Estado y pendientes

- `main` en `5205b1c8`, sirviendo v3.3.38. `fx-339` con los commits de la etapa; el árbol compila en HOST.
- Verde y medido: `FELUCCA_FLASH=0 build`, `WASM` contra el render nativo, barrido HOST sin hallazgos de
  lint ni desalineaciones, `RAMTEXT` 8 216 B ✓.
- **Rojo**: `resource_map: FAIL XIP free 1590 < floor 2048`. Faltan **458 B** de imagen para el piso y
  970 B para el mínimo de publicación (2 560 B).
- No se publica 3.3.39 y no se toca ningún piso para que pase.

## 6. Lo que sí se recuperó: las barras de batería como datos (2026-12-08, AC791N)

Medido sobre el ELF AC791N del run 47979929392 (`df4d735e`), no sobre HOST.

`DRUM_BAR` en `song_dice.c` era `const char *const[][8]`: **512 B de punteros de 32 bits en XIP** más 128
literales de 17 bytes (~765 B), y se leía carácter por carácter. Una barra son 16 pasos y cada paso es uno
de cuatro símbolos (nada, golpe, acentuado, fantasma), así que entra en **cuatro bytes**; de las 128 barras
sólo **44 son distintas**, y la tabla pasa a ser un índice de un byte por pista: **304 B en lugar de
1 260 B** (`firmware/src/drum_bars.h`), con `bar_ch()` de una línea y `bar_step()` para el valor.

- Se escriben como cuatro bytes y no como una palabra de 32 bits porque el guardián de imagen lee un
  `0x02......` como dirección de registro/ventana fuera de `hal/`: una barra densa se escribe así sola.
- La forma de la tabla es la del compilador: mismo orden de `DS_*` (0..15), `DS_IDM` sigue por su rama de
  euclides y `DS_NONE` nunca llega al lector.
- `tests/drum_bars_test.c` (nuevo, en el bucle ASan de `run_tests.sh`) decodifica las **128 barras, 2 048
  pasos**, contra las cadenas de las que se generaron, que viven en el test: 2 048/2 048 idénticos.

Efecto en la imagen: 582 716 → **581 800 B** (−916 B), XIP libre 1 590 → **2 506 B**.
`resource_map` y `xip_gate` de 2 048 pasan; el piso de publicación de **2 560 B queda a 54 B**.

## 7. Siguiente paso medido (no implementado)

Las tablas `const char *const` de nombre de parámetro (`N_CLEN` 260, `N_DTIME` 232, `N_FM6_PATCH` 164,
`N_MDST` 140, `N_FM6_ALG` 132, `N_FLOAT`/`N_DCY`/`N_BYTE` 128 c/u, `MI_NAME` 116, `KEY_NAME` 108,
`eng_abbr.A` 104) son el mismo caso con otro lector: un pool de caracteres compartido, offsets de 16 bits,
`param_desc_t.names` a `const strtab_t *` y los 21 sitios que leen `d->names[i]` a `STRTAB(...)`. Es el
camino para los ~600-1 000 B que faltan para el objetivo de 3 072; no entra en esta etapa sin medirlo.

## 8. Los ahorros chicos, uno por uno, en el ELF de CI (2026-12-08)

Cada uno se midió solo, sobre el AC791N de `target.yml`, y se quedó en el árbol únicamente el que bajó la
imagen. Punto de partida: 581 800 B (XIP libre 2 506).

| cambio | commit | imagen | veredicto |
|---|---|---|---|
| `slot_arena_at` como **una función** en `voice.c` (la macro metía el módulo y la suma dentro de `add_render` y `wheel_render`; WHEEL, ADDITIVE y NOISE la llaman) | `c63203f6` | **581 704** (−96) | **se queda** |
| `drum_lane_txt`: los 16 nombres en un pool + offsets de un byte | `c8ec28b5` | 581 724 (**+20**) | revertido (`512080fc`) |
| `KEY_NAME` (F3..G5): el nombre escrito de un pool de notas y un dígito, en vez de 27 punteros | `eef2a24a` | 581 740 (**+36**) | revertido |

Lo que dicen los dos revertidos: **quitar punteros no es gratis si el lector deja de ser una carga.** La
tabla de punteros es `[base + índice*4]` seguida de la cadena; el pool con offsets es `[base + índice]`, una
suma y una copia o un recorrido, y en `drum_lane_txt` el lector además tiene que devolver una dirección
calculada en vez de una palabra ya cargada. `KEY_NAME` es peor todavía porque el nombre se arma carácter a
carácter (con un `/12` y un `%12` por llamada) en dos sitios que dibujan texto. Los literales, además, ya
compartían bytes entre sí dentro de la unidad. La lección es la contraria a la que sugería el inventario de
`tools/ptr_tables.py`: un pool sólo gana cuando el lector ya tiene un bucle o un buffer (es lo que pasó con
las barras de batería, que se leían carácter por carácter) o cuando la tabla es de decenas de entradas
iguales; en las tablas pequeñas el índice de 32 bits es la forma más barata de decir "aquí está la cadena".

Con el que se queda, la imagen es **581 704 B** y el XIP libre **2 602 B**: pasa el piso de publicación de
2 560 B por 42 B. No se publica nada en esta etapa (no hay cambio visible que lo pida; ver
`docs/UI_EVOLUCION_2026-12-08.md`).

## 9. Round-trip de las barras contra el ELF que las tocaba

`tests/drum_bars_test.c` compara la tabla empaquetada con las cadenas guardadas en el test. Para que la
afirmación sea sobre el firmware y no sobre una copia, `tools/drum_bars_elf.py --elf build/curx/felucca.elf`
lee `DRUM_BAR` del ELF AC791N anterior al cambio (símbolo de 512 B en `.text`, 128 punteros), sigue los 128
punteros, lee las cadenas que el binario realmente tocaba, decodifica `BAR_BITS`/`BAR_IDX` del header y
compara paso a paso. Medido: **128 barras, 2 048 pasos, idénticos**. Se engancha en `run_tests.sh` cuando
ese ELF está en `build/curx/` y, cuando no está, lo dice: un artefacto ausente es una prueba salteada, nunca
un pase.

## 10. La capa REC, atacada con el auditor en la mano (2026-12-08)

El auditor atribuye **+518 B** a `draw_layer` y **+346 B** a `ui_input_frame` desde que existe la capa REC, y
ahí es donde hay que mirar: `draw_layer` mide 8 344 B y `ui_input_frame` 30 578 B en el ELF del tip, con
`layer_rec` y `layer_key`/`layer_knob` inlined dentro. Tres pasos, cada uno medido solo en el AC791N de CI,
partiendo de 581 704 B:

| paso | commit | imagen | veredicto |
|---|---|---|---|
| el estado de cada fila se pregunta una vez (`chain_busy` abría 4 veces por fotograma, `rec_clearable` 2, `motion_count` 2) | `144ab91a` | **581 640** (−64) | **se queda** |
| icono y rótulo por fila en dos tablas indexadas por la fila, no cuatro tablas tras un ternario; `rl_name` de función a macro | `324b10a4` | **581 592** (−48) | **se queda** |
| `rec_cell()`: la celda de tecla como un cuerpo estático y cinco llamadas | `b41e8f97` | 581 624 (**+32**) | revertido |

Total recuperado de la capa REC: **−112 B**. XIP libre: 2 602 → **2 714 B**.

**Por qué no los ~460 B.** `rec_cell()` lo demostró: la celda no estaba copiada cinco veces, está **dentro
de un bucle**, así que ya era un solo cuerpo y sacarla sólo añadió una llamada. Lo que queda de la capa es
una copia del bucle y 25 celdas dibujadas (5 filas × 5 llamadas: caja, nota, icono, rótulo, valor), a ~15 B
por celda, más las cadenas. Bajar de ahí exige dibujar menos celdas, fundir filas o perder información —
las tres cosas que la etapa prohíbe. Los 460 B no están en la capa REC como duplicación: están en su
tamaño mínimo para decir lo que dice. El presupuesto grande sigue estando en las tablas de nombre de
parámetro (§7), que es duplicación de verdad: 1 000 B de punteros para texto que ya está en flash.

## 11. LZ4 por glifo en la fuente S: prototipo medido, **no gana** (2026-12-08)

Primero, la premisa: **los 1 708 B de `AF_S_G` no son datos comprimidos.** `AF_S_G[427]` es la tabla de
descriptores de glifo (`aag_t { uint32_t w }`, 427 × 4 B, `gfx.c` línea 19), y los bitmaps de la cara ya
viajan como **un bloque LZ4 de 8 488 B** dentro de `LZ4_TAB_BLOB` (`LZ4_AFS_CLEN`; la suma de los diez
bloques da exactamente los 28 658 B del símbolo en el ELF). Así que el objetivo real de la comparación son
8 488 B, no 1 708.

`tools/font_glyph_lz4.py` (nuevo, sin tocar firmware) parte `AF_S_DATA` en sus 423 ranuras de glifo usando
los offsets de `AF_S_G` (`w & 0x3FFF`, como `AG_OFF`) y mide, con el mismo compresor óptimo que usa el
build (`tools/lz4blk.py:compress_opt`), el coste neto de empaquetar por grupos — bytes comprimidos + 2 B de
offset por bloque + 24 B de decodificador de rebanada + 8 B de caché del último glifo:

| grupo | comprimido | offsets | caché+dec. | neto | vs. un bloque |
|---|---|---|---|---|---|
| 1 glifo | 9 650 | 846 | 32 | 10 528 | **+2 040** |
| 4 | 9 049 | 212 | 32 | 9 293 | +805 |
| 8 | 8 943 | 106 | 32 | 9 081 | +593 |
| 16 | 8 877 | 54 | 32 | 8 963 | +475 |
| 32 | 8 833 | 28 | 32 | 8 893 | +405 |
| 64 | 8 681 | 14 | 32 | 8 727 | +239 |
| 128 | 8 634 | 8 | 32 | 8 674 | +186 |

El modelo está validado: comprimir la tabla entera da **8 488 B**, el número exacto que publica el firmware.
Por glifo se pierden 1 162 B de coincidencias y se pagan 846 B de offsets; incluso en bloques de 128 glifos
—donde ya casi no hay caché que ganar— sigue **186 B por encima**. La caché del último glifo no cambia el
XIP: es RAM y tiempo de decodificación, y aquí ni se llega a ella.

## 12. Siguiente vía probada: fundir los tres bloques de fuente en uno

Como el coste por glifo no paga, la vía hermana era dejar que las coincidencias crucen de una cara a otra:
S, M y L viajan como tres bloques LZ4 independientes (8 488 + 5 645 + 4 025 = 18 158 B). Medido con el
mismo compresor sobre los datos reales del header, en los tres órdenes:

- S+M+L en un bloque: **18 146 B (−12)**.
- M+L+S: 18 147 (−11). L+M+S: 18 152 (−6). S+M solo: 14 132 (−1). M+L solo: 9 660 (−10).

Como mucho 12 B para reorganizar tres bloques, sus offsets y su expansión en `.bss`. **No se toca**: no es
un ahorro, es ruido. Las caras son bitmaps ya codificados por Huffman y no comparten coincidencias entre sí.

**Lo que esto dice del plan grande.** Las dos últimas vías ya medidas que quitaban punteros
(`drum_lane_txt` +20 B, `KEY_NAME` +36 B) perdieron por la misma razón que ésta: quitar punteros no es
gratis si el lector deja de ser una carga. Las tablas de nombre de parámetro (§7) tienen el mismo riesgo y
son mucho más caras de cambiar, así que **antes de tocar `param_desc_t` hay que prototiparlas con este
mismo método** — datos reales, compresor real, offsets y decodificador incluidos — y quedarse sólo si el
número es negativo. El patrón que sí ha pagado, dos veces, es otro: empaquetar datos que se leen carácter o
paso a paso (barras de batería, −916 B) y quitar cuerpos repetidos en vez de moverlos (`slot_arena_at`, −96 B).

## 13. Las tablas de nombre llevadas hasta el final: −1 428 B de datos, +100 B de imagen

§7 dejó el plan y §12 la condición. Esta vez se hizo el cambio entero y se midió en el ELF AC791N de CI.

**El generador** (`tools/gen_pd_pool.py`) lee del fuente las listas `static const char *const N_*[]` que algún
descriptor toma como `names` (72 tablas, 730 nombres), funde su texto en **un solo pool con dedup** (541 cadenas
distintas, 2 453 B), y emite `uint16_t` por nombre, con el identificador de cada tabla conservado como macro
(`#define N_CLEN N_CLEN_OFF`), de modo que los 320 inicializadores de descriptor y las comparaciones de identidad
de `params.c` (`d->names == N_FM6_PATCH`, `N_DIV`, `N_SLDIV`, `N_DTIME`) se leen igual. `PDN(n, i)` es la lectura
del sitio: `PD_POOL + (n)[i]`. Round-trip cadena por cadena antes de escribir nada, y 0xFFFF como fin sólo en las
listas que tenían terminador 0.

**La contabilidad de datos, del propio generador:** punteros (4 B × 730 = 2 920) + texto (2 453) = **5 373 B**
antes; pool (2 453) + offsets (2 B × 732 = 1 464) = **3 945 B** después ⇒ **−1 428 B de datos**. Es el número más
grande que ha dado la clase "quitar punteros" en todo el día, y no es una estimación: sale del mismo fuente que
compiló CI.

**El resultado en la imagen (run `48000142588`, commit `bd8d75fb`):**

| | antes (`d470c487`) | pool de nombres | neto |
|---|---|---|---|
| code | — | 468 644 B | — |
| constants | — | 108 256 B | — |
| **image** | **581 592 B** | **581 692 B** | **+100 B** |

Es decir: los datos bajaron 1 428 B y el **código subió ~1 528 B**. La razón es la misma que en `drum_lane_txt`
(+20) y `KEY_NAME` (+36), sólo que a escala: un lector que antes hacía *una* carga desde una dirección constante
(`N_RWAVE[a0]`) ahora calcula `PD_POOL + offset` — una carga del offset de 16 bits, una extensión, una suma y
luego la carga del carácter. Con ~100 sitios de lectura (unas 40 por `names[]`, el resto índices directos sobre
las tablas convertidas por el barrido) el peaje se come el pool y 100 B más. La comparación de identidad y el
bucle `while (d->names[k])` no costaron nada; el coste está donde siempre: en dejar de cargar de una dirección.

**Decisión: revertido** (`04ac82a7`), como manda la regla de la clase. La imagen vuelve a 581 592 B y el árbol a
v3.3.39 sin tocar. El generador se queda como herramienta de medida (`--report` da el lado de los datos para
cualquier disposición futura) y no como cambio: la vía que podría pagar es una en la que la lectura no tenga
suma, por ejemplo un pool por motor/tabla con índice de 8 bits cuando el pool de esa tabla quepa en 256 B, o
`[tabla][índice]` en una sola estructura que el compilador pueda plegar a dirección constante. Ambas exigen el
mismo banco de pruebas: medir en el ELF de CI, no en el HOST.

**Lo que queda claro del día:** de las cuatro vías de "quitar punteros" medidas (fuente por glifo +2 040,
rec_cell +32, `KEY_NAME` +36, `drum_lane_txt` +20, nombres +100), ninguna pagó; las que pagaron empaquetaron
datos leídos paso a paso (barras −916) o borraron cuerpos repetidos (−96, −64, −48). El repuesto actual es
**2 714 B** en el slot y el piso de publicación son 2 560 B: el margen ya está por encima, pero llegar al
objetivo de 3 072 exige otra clase de cambio, no otra tabla.

## 14. Auditoría de la imagen con números: dónde no queda nada barato (3.3.39)

Antes de tocar nada se midió el ELF del tip (`build/cur2/felucca.elf`, imagen 581 592 B, 2 714 B libres) buscando
clases de ahorro, no corazonadas:

| vía | medida | veredicto |
|---|---|---|
| funciones con cuerpo **idéntico** (candidatas a ICF manual) | 1 493 funciones, **5 grupos, 48 B** en total | `irq_save`/`irq_restore`, `fm1_ticks`, `clamp`, cuatro stubs de 2 B. Nada que ganar. |
| **bloques de código repetidos** (5 líneas o más, idénticos) | **26 bloques**, 11 179 caracteres en copias | el árbol ya está deduplicado por las fases anteriores; los que quedan son cuerpos DSP de 5 líneas que se leen peor como función. |
| **máscaras de preset** (4 B × 319 registros = 1 276 B) | **313 distintas de 319** | ya casi no hay repetición: indexarlas costaría −295 B *más* de lo que ahorra. |
| tablas `uint32_t` que caben en `uint16_t` | una sola (`DRW_FOLD_LIM`, 9 entradas) | **−18 B**. `TIME_MS_X10` llega a 100 000 (10 s × 10), `ENV_LIN`/`CH_INC`/`LFO_INC` a Q24/Q32, `PITCH_OCT` a 2^31. No hay clase "estrechar el elemento". |
| relleno de alineación en `.text` | 20 828 B de huecos, pero casi todos son **una sola** zona de datos y las colas de sección, no 1 493 × 3 B | no es margen recuperable con `-falign-functions=1`. |
| **buscador LZ4** (la única perilla del formato) | cadena 256 → 4 096: 13 546 → 13 106 B en 40 KB de fuente AA (**3.2 %**) | **en el blob real da 0 B**: los bloques son de 1–9 KB y la cadena larga no encuentra nada nuevo (`FM6_ROMBANK 1 408->892, AF_L 4 948->4 025, AF_M 6 316->5 645, …` idénticos con 256 y con 4 096). Revertido: misma imagen, más tiempo de generador. |
| `PRESET_BLOB` (7 245 B) con LZ4 | bloque de 7 245 B y **acceso aleatorio** por offsets (`p->nm`, `p->bits`, `p->vals`) | expandirlo pide 7 245 B de `.bss` y hay 4 792 B libres: no cabe. Sin cambio. |
| `PN_PACK` (nombres de preset, 6 bits/carácter) | alfabeto real de **34 símbolos** (` -`, `.`, `0-9`, `A-Z`) → 6 bits es el mínimo exacto; 5 bits con escape ahorraría ~410 B y cuesta un decodificador nuevo | pendiente, pequeño. |

**Conclusión medida.** La imagen es 81 % código (469 404 B) y 19 % datos; los datos grandes ya están empaquetados
(LZ4 con parse óptimo, presets a máscara+ancho, barras de batería, nombres a 6 bits) y el código no tiene cuerpos
repetidos que borrar. Las vías que quedan son de **formato**, no de limpieza:

1. **Codificador de entropía para los bitmaps de fuente** (AF_S/M/L son 4 bpp y LZ4 les saca sólo 5 %): con un
   decodificador de ~400–600 B de código, 28 658 B de blob podrían bajar 15–25 % ⇒ **+2 500 a 4 500 B netos**.
   Es la única vía grande que queda medida como posible.
2. **`PN_PACK` a 5 bits con escape**: −410 B, decodificador de ~60 B.
3. Las cuatro vías de "quitar punteros" (esta sesión y §7/§11/§12) quedan cerradas con número: **no pagan**.

Rama `fx-339`, HEAD tras revertir el buscador: imagen **581 592 B**, **2 714 B libres** en el slot, RAM 93 512/98 304,
POOL 311 200 con 9 312 de repuesto, LOWBUF 31 596/32 768. Los tres jobs de build del CI en verde; `coherence`
sigue en rojo por los 9 puntos de empaquetado de la 3.3.39, anteriores a este trabajo.
