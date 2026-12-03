# FASE 1/3 (2026-12-03) — La tabla de estilos del dado, empaquetada con el LZ4 que ya existía

Versión `v2.42.25`. Evidencia: **build AC791N** (imagen, mapa y ventanas), **host x86** (`tests/ui_test`, el dado
50 veces) y el propio generador del blob, que descomprime su salida y la compara byte a byte con los bytes del
compilador. Ninguna medida es de una unidad FM-1.

## Lo que bloqueaba el empaquetado no era el tamaño: era un puntero que nadie leía

`dstyle_t` tenía 21 entradas de 64 B. 58 B por estilo ya eran `uint8`/`int8` — no había nada que bajar a `int8` —,
y lo único que sobraba era `const char *name`: 84 B de punteros y sus 21 cadenas. Comprobado con el árbol entero:
**ningún `->name` en el firmware**. Era dato muerto, y era además lo que impedía el LZ4: un puntero es una
reubicación, y el generador rechaza cualquier sección que la tenga, con razón — una copia comprimida no se puede
reconstruir con `memcpy`.

Quitado el puntero, la tabla queda en **1 218 B de números puros** (21 × 58) y entra en el mecanismo que ya
empaqueta las caras de las fuentes, los iconos y los bancos de FM6:

- `DSTYLE_SRC` es la tabla del compilador, marcada `used` sólo en el pase de empaquetado (`QG_PRESET_SOURCE`).
- `tools/gen_lz4_tables.py` la comprime: **1 218 → 973 B**, tras probar su propia ida y vuelta contra los bytes del
  objeto.
- `lz4_tab.c` la expande al arranque en **LOWBUF** (`DSTYLE_B`, 1 218 B), junto a las caras de 26 px.
- `song_dice.c` la lee a través de `DSTYLE`, con la misma forma de puntero que todos sus llamadores ya usaban, y
  llama a `lz4_tables_need()` antes de la primera lectura.

## Verificación de que el dado saca lo mismo

1. **Byte a byte**: el bloque decodificado del header es idéntico a los 1 218 B del compilador (`sha256
   2dea5aeebd37a7ed…`, 1 218 B los dos).
2. **El dado, entero**: `ui_test` con `UI_ONLY=dice_all UI_REPEAT_DICE=50` — 50 tiradas seguidas, con sus
   comprobaciones de estilo, motores, FM6 en dos pistas como mucho, un DRUM y la pieza guardable: **all passed**.

## Medido (build AC791N)

| | antes (v2.42.24) | después (v2.42.25) | delta |
|---|---|---|---|
| Imagen en el slot | 581 988 | **581 672** | **−316** |
| Libre | 2 318 | **2 634** | **+316** |
| XIP código | 466 340 | 466 452 | +112 |
| XIP constantes | 110 856 | 110 428 | −428 |
| Alcance de llamadas | 8 204 | **8 220** | +16 |
| RAMTEXT | 0x01C73ED0 / 0x2930 | 0x01C73F50 / 0x28B0 | 128 B arriba |
| LOWBUF libre | 2 572 | **1 356** | −1 216 |
| RAM `.data+.bss` | 94 048 | 94 048 | 0 |

El neto es **−316 B de imagen**: 973 B del bloque comprimido más 112 B de código nuevo (la vista y la llamada)
menos los 1 344 B del arreglo original — de los que 84 eran el puntero y su tabla de cadenas. El alcance había
quedado en 8 092 y `RAMTEXT` subió 128 B con la longitud bajando lo mismo; la banda de guarda en `0x01C76800` no
se movió. LOWBUF queda con **1 356 B** sobre su suelo de 1 024.

## Lo que este cambio NO hace

No libera los ~1 100 B que cuesta una pantalla de FX nueva. Deja **2 634 B** libres: una página de 544 B entra y
deja 2 090, por encima del suelo de 2 048 por 42 B. La siguiente pantalla tendrá que empezar por el código, no por
los datos: ya no queda tabla grande sin empaquetar que no esté ya en LZ4.
