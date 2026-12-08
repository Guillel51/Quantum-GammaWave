# XIP: ¿seguir, un cambio estructural, o cerrar y publicar? (2026-12-08)

Rama `fx-339`, HEAD `eccb9c5d`. Números de imagen y secciones: **ELF AC791N de CI** (`ac791n-ddb6919b`,
run `48035559205`, que es el último commit de firmware). Los pisos y el mapa: `tools/budget.py` y
`docs/RELEASE_POLICY.md`. Nada de esto es hardware.

## 1. Dónde está la imagen, exacto

| | bytes |
|---|---|
| área de aplicación (`0x04000..0x93000`) | 585 728 |
| slot (`APP_SLOT = 0x8ea72`) | 584 306 |
| imagen hoy (`ddb6919b`) | **583 752** |
| **libre en el área** | **1 976** |
| libre en el slot | 554 |
| piso de publicación (`budget.py`, área) | 2 560 → **faltan 584** |
| reserva recomendada | 3 072 → faltan 1 096 |
| ideal | 4 096 → faltan 2 120 |

El "2 714 B de margen" que circula es **en el slot** y es de antes de las dos fases de UI: en el área, con el
piso de 2 560, **hoy estamos 584 B por debajo**. Con este número, 3.3.39 no se puede publicar sin un corte.

## 2. La campaña, con su cuenta

Imagen, commit por commit (clase AC791N):

| hito | imagen | libre (área) |
|---|---|---|
| v3.3.38 publicada | 581 692 | 4 036 |
| árbol al empezar la campaña (`3c96703a`) | 582 716 | 3 012 |
| ahorros de la fase (barras −916, `slot_arena` −96, REC −64/−48) | **581 592** | 4 136 |
| fase LFO/ambiente | 581 704 | 4 024 |
| fase visual 1 (CHARACTER, LOFI 2/3, RETRIG) | 583 720 | 2 008 |
| corrección FILTER 6/8 + arreglos de las pantallas | **583 752** | **1 976** |

Neto de **todas** las sesiones de XIP: **−1 124 B** de ahorro real (barras, arena, REC), y **+2 048 B** de las
dos fases de UI que vinieron después (+2 016 la primera, +32 la corrección de FILTER). Lo que la campaña encontró, ya medido y cerrado, clase por clase:
punteros fuera del pool (−1 428 B de datos, **+100 B** de imagen), `KEY_NAME` (+36), `drum_lane_txt` (+20),
LZ4 por glifo (**+2 040**), cadena LZ4 de 4 096 (**0 B** en los bloques reales), máscaras de preset (313/319
distintas), tablas que no caben en u16, cuerpos idénticos (48 B), bloques repetidos (26 B). Y hoy: los tres
bitmaps de fuente son **ya** un Huffman canónico y su suelo de orden-1 queda 468 B por debajo de LZ4 con
tablas gratis — o sea, nada.

**Conclusión de la cuenta**: la campaña como *búsqueda de bytes* está agotada. No porque no se haya buscado
(24 clases medidas), sino porque el bloque grande que quedaba (18 158 B de fuentes) está en su suelo de
entropía, y el resto de la imagen son funciones, no datos comprimibles.

## 3. ¿Hay un cambio estructural que dé mucho más?

Lo único que pasa de 2 KB, con número:

| palanca | tamaño | coste visible / riesgo | clase |
|---|---|---|---|
| una fase de AF_S / AF_M / AF_L (≈20 B por registro) | 1 061 / 706 / 503 B | menos posiciones subpíxel: el texto salta de 1 px en algunas columnas | medido (HOST sobre los flujos, ver `docs/XIP_FUENTES_ENTROPIA_2026-12-08.md`) |
| glifos de una cara (quitar 50 de 423 registros de S) | ~1 000 B | letras que faltan | medido por la misma vía |
| refactor de `ui_input_frame` (30 576 B, 5,3 % de `.text`) | 2–4 KB *estimados* | reescritura de la entrada, todas las páginas | **no medido**, semanas, riesgo alto |
| deduplicar iconos AI12/AI16/KC (7 443 B ya comprimidos) | ≤ 200 B | — | ya comprimidos con el mismo esquema |

No hay, por tanto, un cambio estructural con ganancia grande y riesgo bajo. El único grande y seguro es
recortar fases, y eso es una decisión de diseño, no de compresión.

## 4. Lo que cuesta la etapa visual, para decidir con eso

Medido en las dos fases recientes: **~700 B por pantalla** (2 048 B por tres pantallas + la corrección). Si la
etapa visual toca diez páginas con dibujos nuevos, son del orden de **7 KB**, que no existen ni de lejos en
esta imagen. La etapa visual sólo se puede pagar de dos maneras:

1. **Reemplazando**, como se hizo con LOFI 2/3 y RETRIG: cada pantalla nueva sustituye un dibujo existente y
   paga sólo la diferencia. Aun así costó 700 B por pantalla.
2. **Recortando antes**: cada fase de fuente libera ~0,5–1 KB y es la única fuente repetible.

## 5. Decisión

**Cerrar la campaña de XIP y publicar 3.3.39**, con un único corte acotado y medido para cruzar el piso.

- **No seguir buscando**: 24 clases medidas, la única grande en su suelo de entropía, y las dos últimas
  sesiones netearon 0 B. Seguir es gastar sesiones sin número que las pague.
- **No hacer el refactor de entrada ahora**: 2–4 KB estimados no justifican reescribir la entrada de toda la
  UI antes de una etapa visual; se mide y se decide en su propia fase si el presupuesto lo pide.
- **Un corte, no una campaña**: una fase de AF_M (706 B) o de AF_S (1 061 B) cruza el piso de 2 560 B
  (1 976 + 706 = 2 682 ≥ 2 560). Con AF_S se queda en **3 037 B**, a 35 B de la reserva recomendada. Es una
  decisión visible (posiciones subpíxel del texto) que el propietario tiene que aceptar, no un truco.
- **Antes de publicar**, dos gates que hoy están en rojo por razones **no** de XIP: el job **WASM** del CI
  (run `48035559205`, `exit code 1`, causa sin leer) y `coherence_check` con los 9 puntos de empaquetado de la
  3.3.39. Sin esos dos verdes no hay release, con o sin bytes.
- **Regla para la etapa visual**, desde el primer día: ninguna pantalla nueva se paga con campañas de XIP;
  se paga reemplazando dibujo y, si no alcanza, con una fase de fuente — y cada una se mide en el ELF antes
  de adoptarse.

## 6. Lo que este documento no prueba

- No probé el corte de fases en el ELF (no está implementado): el número por fase sale de dividir el flujo
  medido por su cantidad de registros, y el ahorro real en la imagen depende de cómo quede el LZ4 del flujo
  recortado. Se mide en CI antes de adoptarlo, como el resto.
- No toqué la unidad física.
