# Fase 2 — RAM, POOL, LOWBUF y rendimiento (2026-12-11)

Esta etapa buscó liberar RAM, POOL y LOWBUF **sin** mover consumo de una ventana a otra. El resultado medido es
que **no hay ahorro seguro disponible** en el árbol de `240d9c4f`/`03d61f10`, y que el espacio que queda sin
dueño está en el padding anónimo del `.bss`. Se agregó la guarda que lo mide.

## 1. Auditoría de memoria: lo que se midió

Imagen de referencia: `.bss` **92 124 B en 963 objetos**; `.data` 852 B; LOWBUF 29 144 de 32 768;
POOL 318 368 de 327 680.

| Comprobación | Medida | Veredicto |
|---|---|---|
| Huecos anónimos entre símbolos de `.bss`/`.pool` | **258 B en 66 huecos** (3.4.0); 262 B en 3.3.45 | lo único sin dueño; 4–12 B por hueco |
| Hueco grande `_low_end` → `_data_start` | 3 624 B | no es padding: es el libre de LOWBUF |
| Cuerpos de función idénticos | **0 grupos** | el código no está duplicado |
| Datos constantes duplicados ≥ 64 B | **0 B** | ya cubierto por `tools/dupdata.py` |
| Objetos que el desensamblado no nombra | 45 objetos, 21 111 B | **falsos positivos**: `AF_S_DATA_B`, `AF_M_DATA_B`, `AF_L_DATA_B` (17 731 B) se leen por puntero, no por nombre |
| `eng_arena` (6 080) y `slot_arena` (1 632) | uniones por pista y por ranura | ya son la compactación que esta fase buscaría |
| `vpool` (1 768) + `slot_arena` (1 632) | conviven por voz | unirlos rompe el motor: están vivos a la vez |

Los 258 B de padding no se pueden "liberar" sin tocar alineaciones de buffers que el DMA y la ISR usan, y el
beneficio máximo es ~250 B contra un costo de riesgo en el camino de audio. **No se tocaron.**

## 2. POOL

POOL tiene 9 312 B libres sobre un piso de 8 192: no necesita liberación. Los cuatro grandes
(`dly_buf` 131 072, `cv_buf` 59 520, `rv_buf` 32 768, `sl_buf` 32 768) están todos vivos a la vez: `dly_buf` es
la línea de delay (protegida por pedido), `cv_buf` es el lienzo de la UI, y reverberación y slicer suenan
juntos.

## 3. LOWBUF

29 144 de 32 768. `abuf` (2 048 B) vive en `.bss` y cabría en los 3 624 B libres de LOWBUF, pero eso es
exactamente el traslado que la fase prohíbe: RAM bajaría 2 048 B y LOWBUF quedaría con 1 576 B, sin margen real
sobre su piso. Descartado.

## 4. Rendimiento

El único cambio de CPU de la línea 3.4.x (`mw_prep`) ya está medido y su gasto de 64 B de XIP está declarado en
`.github/workflows/target.yml`. No se agregó trabajo por frame ni por bloque en esta etapa.

## 5. Herramienta nueva: `tools/ram_holes.py`

`budget.py` dice cuánto queda libre en cada ventana. No dice si **dentro** de la ventana hay bytes que no son de
nadie. El gate ordena los símbolos de `.bss`/`.pool`, suma los huecos entre uno y el siguiente, descarta los que
tocan un marcador de ventana (`_low_end`, `_data_start`, `_bss_end`, …) y compara el total con
`tests/ram_holes_baseline.json` (**258 B**).

- Corre en `target build`, después del gate de margen, y escribe `build/ram_holes.json`.
- `tests/ram_holes_test.py` lo prueba con las dos imágenes AC791N reales de `tests/data/`: exige **262 B** en
  3.3.45 y **258 B** en 3.4.0. Que difieran prueba que mide la imagen y no una constante.

## 6. Estado

Sin cambios de firmware en esta etapa: ninguna estructura, buffer ni reserva se movió. El margen de RAM sigue en
**4 212 B libres** (piso 4 096), POOL 9 312, LOWBUF 3 624, REACH sin cambios.
