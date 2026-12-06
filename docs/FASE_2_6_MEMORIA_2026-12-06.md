# Fase 2/6 — memoria, buffers y márgenes reales (v3.3.19)

Todas las cifras son del **ELF AC791N del CI** (`target build` sobre `5659f076`, artefacto `ac791n-5659f076`),
leídas de `build/felucca.map`, `.dis` y `tools/resource_map.py`. Nada se midió en la FM-1 física. El "antes" es el
ELF de `b9b256df` (v3.3.18), el mismo enlazador el mismo día.

## 1. El mapa, antes y después

| sección | v3.3.18 | v3.3.19 | neto | ventana / techo | libre |
| --- | --- | --- | --- | --- | --- |
| `.text` (XIP) | 576 392 | **576 388** | **−4** | 584 306 | 3 122 B (piso 2 560 → +574) |
| `.pool` | 311 200 | 311 200 | 0 | 327 680 | 16 480 B (reserva 8 192) |
| `.lowbuf` | 31 596 | 31 596 | 0 | 32 768 | 1 172 B (piso 1 024) |
| `.bss` | 78 816 | 78 816 | 0 | — | — |
| `.data` | 852 | 852 | 0 | — | — |
| `.bss` + `.data` | 79 668 | 79 668 | 0 | 98 304 | 18 636 B (piso 4 096) |
| `.noinit` | 15 696 | 15 696 | 0 | 15 696 | 0 (ventana exacta, por diseño) |
| `.ram_text` | 3 792 | 3 792 | 0 | — | — |
| `.c1_stacks` | 7 168 | 7 168 | 0 | — | — |
| `.ramdata` | 3 728 | 3 728 | 0 | — | — |

XIP es la única región que se movió, y por 4 bytes. RAM, POOL y LOWBUF no cambian porque **este cambio no toca
datos**. El margen sobre cada piso queda: XIP **+574 B**, RAM **+14 540 B**, POOL **+8 288 B**, LOWBUF **+148 B**.

## 2. Los buffers grandes, por sección y tamaño

| bytes | objeto | sección |
| --- | --- | --- |
| 131072 | `dly_buf` | .pool |
| 59520 | `cv_buf` | .pool |
| 32768 | `rv_buf` | .pool |
| 32768 | `sl_buf` | .pool |
| 10040 | `trk` | .bss |

`dly_buf` (128 KiB) es el techo del POOL y no es un candidato: es el delay de 2 s estéreo a 48 kHz, vivo todo el
tiempo en la ruta de audio. `cv_buf` (58 KiB) y `sl_buf` (32 KiB) se reparten por vida útil y no por tamaño — ver
§4.

## 3. Lo que se hizo: las etiquetas de íconos, sin punteros

`ICON_MAP` era `{const char *label; uint8_t icon;}` × 136 = **1 088 B** de constantes (8 B por entrada, alineadas
a 4). Ahora son tres tablas paralelas: un blob de etiquetas NUL-separadas (`ICON_LABEL_BLOB`, 675 B), sus offsets
(`uint16_t`, 272 B) y los glifos (`uint8_t`, 136 B) = **1 083 B**, con dos `_Static_assert` que mantienen las tres
en paso. La búsqueda es el mismo barrido lineal de antes, un `add` por comparación.

**Lo que la medición corrigió:** la cuenta de punteros prometía 680 B (136 × 8 → 408). El ELF dice **−4 B**.
La razón es que las 136 etiquetas (`"LEVEL"`, `"AMP"`, `"FILTER"`…) ya estaban en el pool como literales
compartidos con las tablas de descriptores de parámetros: mi blob las **duplica**, y los 674 B que gana la tabla
se los come el texto repetido. El cambio se queda porque el neto sigue siendo negativo (y el blob vive en XIP,
donde el byte es escaso, mientras las copias viejas están en `.pool`, donde sobran 16 KiB), pero **no** es el
ahorro que la estructura sugería, y así queda escrito en `tests/xip_snapshot.json`.

Consecuencia para el resto de la fase: cualquier tabla de punteros a cadenas que **comparta** sus cadenas con
otra tabla (ICON_MAP, RECIPE, DSTYLE) ahorra poco o nada por esta vía; sólo gana si el texto es exclusivo de la
tabla. `LZ4_TAB_BLOB` ya se empaquetó por eso.

## 4. Buffers y arenas: lo que se auditó y lo que no

Auditado en este pase (tamaño, sección y dueño en el mapa): `dly_buf`, `cv_buf`, `rv_buf`, `sl_buf`, `trk`,
`AF_S_DATA`, `AI12_DATA_B` (en LOWBUF), `LZ4_TAB_BLOB`, y las tablas de motores.

**No auditado, y por eso no se toca:** los ciclos de vida de `eng_arena`, `vpool`, `slot_arena`, `comb_buf`,
`proj_scratch`, `sec_stage`, `st_buf`, `gen_keep`, `abuf`; los buffers de MIDI, USB, SysEx, scope y OTA; la
propiedad entre core 0 y core 1; y las oportunidades de solapar arenas. Cada una de esas exige demostrar cada
lectura y cada transición antes de mover un byte, y esta sesión no llegó. No se unió ningún buffer, no se movió
ninguna estructura y no se añadió ninguna assertion de solapamiento, porque hacerlo sin la prueba que el encargo
pide sería exactamente lo que el encargo prohíbe.

Tampoco se evaluaron de nuevo `DSTYLE`/`RECIPE` (la lección de §3 dice que su ahorro depende de si sus cadenas son
exclusivas), ni la compresión de `RAMTEXT` en dos pasadas, ni `NOINIT` (ventana exacta, sigue completo por diseño).

## 5. Pruebas

- Barrido HOST completo: **6 182 frames**, `0 lint findings`, `0` desalineaciones de 73 lugares.
- Baseline `ui_pixels.txt` rebasado en `# v3.3.19` **sólo** por los 84 frames de About y splash, que llevan la
  cadena de versión; el resto (6 098 frames) idéntico byte a byte.
- `xip_gate`: exit 0, `.text` no crece, reserva XIP en pie.
- `coherence_check.py` y `site_check.py`: verdes tras publicar.
