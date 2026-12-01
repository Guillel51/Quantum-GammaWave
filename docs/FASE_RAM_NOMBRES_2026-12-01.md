# Los nombres de los presets, fuera de `.bss` (v2.40.0, 2026-12-01)

## El rojo que había

`python3 tools/mem_budget.py --show` cerraba v2.39.1 con la ventana de RAM en **2 736 B libres** contra un piso de
**4 096 B**: faltaban 1 360 B. El mapa no dejaba dudas sobre el candidato: `PRESET_NAMES_BUF` ocupaba **3 183 B** de
`.data+.bss` con el texto de los 295 nombres de fábrica, y ese texto es puro byte que nada escribe.

## Por qué estaba en RAM

Desde FASE 5c el texto viajaba LZ4-comprimido (2 478 B de XIP) y `lz4_tables_init()` lo expandía una vez al
arranque, porque `PR_NAME()` devolvía un puntero al interior del bloque y el bloque tenía que estar entero. Un
frame enseña una docena de nombres; los demás se pagaban siempre.

## Qué se hizo

- **Empaquetado a seis bits por carácter** (`tools/gen_lz4_tables.py` → `build/gen/preset_names.h`). El texto usa
  34 símbolos distintos (espacio, `-`, `.`, dígitos y mayúsculas) más el NUL como terminador, así que 6 bits lo
  cubren sin escapes. Resultado: **2 388 B de XIP** y un alfabeto de 64 B, con la prueba de ida y vuelta byte a
  byte que el generador ya hacía para los bloques LZ4.
- **Posicional**: el carácter *i* del texto es el código *i*, de modo que los offsets absolutos que guardan los
  `preset_t` (y los proyectos y presets de usuario) siguen apuntando al mismo carácter. Cero cambios de formato,
  cero migración.
- **`pn_name()`** (`firmware/src/lz4_tab.c`) lee los seis bits de un nombre y para en el NUL, en un anillo de seis
  ranuras de `PN_SLOT` bytes (`PN_SLOT` = nombre más largo + 2 = 18, 108 B de `.bss` en total). Un puntero
  devuelto vale seis llamadas después: cubre el `strcmp` y el `printf` de dos nombres a la vez. Todos los lectores
  del firmware consumen el nombre en el acto o lo copian.
- `PRESET_NAMES` LZ4 ya no existe en el blob; los demás bloques (FM6_ROMBANK, AF_L_DATA, AF_M_DATA, FM6_FACTORY)
  conservan su orden y sus offsets relativos.

## Medido

Clase de la medición: **build AC791N** (`./build.sh --release 2.40.0`, `build/felucca.map`, `tools/ram_report.py`,
`tools/mem_budget.py`). No es una medición de una unidad FM-1.

| | v2.39.1 | v2.40.0 |
|---|---|---|
| `.data+.bss` usado | 95 568 B | 92 528 B |
| RAM libre (piso 4 096) | 2 736 B — FAIL | **5 776 B — ok** |
| imagen | 581 208 B | 579 228 B |
| XIP libre (piso 2 048) | 3 098 B | 5 078 B |
| POOL libre | 10 336 B | 10 336 B (sin tocar) |

## Verificado en host x86-64

- **320 goldens de audio**: idénticos. El cambio es texto en la LCD; no hay señal involucrada.
- `tests/ui_render`: 0 findings de lint, alineación 4 261 800 / 73 lugares / 0 fuera de 1 px.
- `tests/ui_pixels.txt`: 3 449 frames; 48 rebasados y los 48 son el splash y ABOUT (llevan la versión).
- Los tests que comparan el texto contra `params.c` (`preset_library_test`, `preset_slots_test`, los JSON de
  `descdump`) pasan sin cambios: el decodificador devuelve los mismos bytes.

## Lo que no se midió

- **Nada de una FM-1 física**: no hay unidad. El coste de la decodificación (35 lecturas de 6 bits por nombre
  dibujado) es trabajo de CPU y por tanto sigue en `NOT MEASURED` como todo el resto del perfil de CPU: no existe
  contador de ciclos del target en este repo. Lo único que se afirma es que ocurre en el camino de la UI, no en el
  de audio.
- `fm6_exp2_tab` (4 100 B) queda donde está: no hizo falta.
