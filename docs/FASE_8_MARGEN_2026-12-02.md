# FASE 8 — Margen real en el área de aplicación (v2.42.13, 2026-12-02)

La fase anterior cerró con **2 506 B libres** en el slot de aplicación contra el suelo de **2 048 B** de
`tests/resources_test.py`. Esta fase devuelve margen moviendo tablas frías a `.bss`, y mide lo que sobra.

## 1. Lo que se movió

`gen_aa_icons.py` y `gen_aa_keycaps.py` emiten ahora sus bloques de bits con el mismo contrato que ya tenían las
caras de la fuente (`PACKED = {"L","M"}` en `gen_aa_font.py`):

```
#ifdef QG_PRESET_SOURCE          /* el pase que empaqueta compila los bytes */
const uint8_t AI12_DATA[...] = { ... };
#else
extern uint8_t AI12_DATA_B[];    /* lz4_tab.c los reconstruye en .bss */
#define AI12_DATA ((const uint8_t *)AI12_DATA_B)
#endif
```

`tools/gen_lz4_tables.py` suma tres tablas al blob (`AI12_DATA`, `AI16_DATA`, `KC_DATA`, **al final**, para no mover
los offsets que el firmware ya usa), comprueba que ninguna lleva relocación, descomprime su propia salida y compara
byte a byte con la del compilador. `firmware/src/lz4_tab.c` declara las tres copias en `.bss` y las expande en
`lz4_tables_init()`, en el mismo orden en que el generador las concatena. El único lector de celdas
(`gfx.c cv_alpha_hc`) ya llamaba a `lz4_tables_need()` desde la FASE 7, así que iconos y keycaps lo heredan sin un
sitio nuevo.

| tabla | XIP antes | XIP ahora | devuelve | RAM |
| --- | --- | --- | --- | --- |
| `AI12_DATA` | 4 024 | 3 746 | 278 | 4 024 |
| `AI16_DATA` | 1 954 | 1 897 | 57 | 1 954 |
| `KC_DATA` | 1 982 | 1 813 | 169 | 1 982 |
| **total** | 7 960 | 7 456 | **456** | **7 956** |

## 2. Lo que sobra, medido

| ventana | usado | libre | suelo | margen sobre el suelo |
| --- | --- | --- | --- | --- |
| **XIP (slot de aplicación)** | **581 344 de 584 306** | **2 962 B** | 2 048 | **914 B (1,45×)** |
| RAM (`.data+.bss`) | 92 976 de 98 304 | 5 284 B | 4 096 | 1 188 B |
| POOL | — | 10 016 B | 8 192 | 1 824 B |
| LOWBUF | — | 2 572 B | 1 024 | 1 548 B |

Antes de esta fase: 2 506 B libres de XIP, 13 244 de RAM. El intercambio es 7 956 B de RAM por **456 B** de XIP.

## 3. Lo que queda, con su precio medido

| palanca | XIP | RAM | por qué no ahora |
| --- | --- | --- | --- |
| `AF_S_DATA` | 412 B | 8 920 B | dejaría la RAM en 4 324 B (228 sobre el suelo) y sin margen para la fase siguiente |
| `AI24_DATA` | 3 B | 220 B | no compensa un mecanismo |
| `str1.1` (2 670 cadenas) | 14 115 B con zlib | 25 600 B | no hay ventana de 25 KB; a 6 bits rompería los `const char *` |
| `GENRE`/`DSTYLE`/`RECIPE`/`GP` | ~1,8 KB | ~4,5 KB | llevan `const char *`: hay que cambiar el campo de nombre a offset antes de empaquetar |
| código | — | — | 1 475 funciones, 2 B de relleno de alineación, 110 B de duplicados exactos, `-Oz` + `-inline-threshold=1`; `-flto` medido peor |

**Conclusión medida:** el área ya no se cierra con tablas. La siguiente palanca con tamaño de verdad es la de las
cadenas (14 KB) y no es de empaquetado, es de **acceso**: convertir `const char *` en desplazamiento sobre un blob
comprimido. Eso es una fase entera; queda declarado, no empezado.

## 4. Comprobaciones

- `./build.sh --release 2.42.13`: verde, imagen **581 344 B**, `resources_test` 13/13 (XIP 2 962, RAM 5 284).
- `ui_render` (2 170 pantallas × 22 paletas): 0 hallazgos de lint, 0 alineaciones fuera; `ui_pixels` regrabado sólo
  por la versión y luego **3 465 fotogramas idénticos**.
- `text_ref_test`: 6 732 cadenas × caras × paletas, **0 píxeles distintos** del renderizador de referencia.
- `theme_test` y `ui_nav_test`: verdes (14 estados, 0 diferencias contra redibujo completo).
- `make_release --sync/--check` y `coherence_check.py`: verdes.

**No comprobado:** no hay unidad FM-1 en este host (todo es x86-64 y build AC791N); la suite completa no se corrió
en esta pasada, sólo las puertas que tocan lo cambiado.
