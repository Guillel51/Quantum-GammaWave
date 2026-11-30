# FASE 1/3 — optimización medida: el ISR de audio y su bucle de bloques (2026-11-30)

Estado de partida: `main` @ `8ea2ce8b`, `v2.30.0`, árbol limpio, imagen 584 148 B de 584 306 B.
Nada de esto se midió en una FM-1 física (`AGENTS.md` §3); las cifras son del **build AC791N**
(desensamblado pi32v2, `tests/target_budget.py`) y del **host x86-64** donde se dice.

## 1. Lo que se midió antes de tocar nada

`python3 tests/target_budget.py build/felucca.dis tests/target_budget.txt`:

| fila | coste | presupuesto | estado |
| --- | --- | --- | --- |
| `fm1_alnk0_irq` (el ISR del DMA de audio) | 109 | 94 | **+16 %, sobre** |
| `noise_render` (el motor NOISE) | 245 | 218 | **+12 %, sobre** |
| `fm1_timer5_irq` | 17 598 | 17 664 | ok |
| `BLOCK_PATH` (el bloque de mezcla) | 30 262 | 34 380 | −12 %, con margen |
| `uac_tap48` (remuestreador USB) | 465 | 504 | −8 % |

El coste de la herramienta es **estático**: instrucciones dentro de bucles ponderadas por anidamiento, más
una extra por división. No es un ciclo de reloj: cambia solo cuando cambia el código compilado, y por eso
sirve de puerta. El reloj del host (`getrusage`, 10 ms de grano) no puede resolver una ventana de 2,9 ms, así
que **no hay cifra de CPU de host en este documento**: sería inventarla.

## 2. Optimización aplicada: el bucle de bloques del ISR

El ISR renderizaba la media trama con

```c
for (b = 0; b < HALF_FRAMES; b += CTL) {
    kb_out_tick = t0 + (HALF_FRAMES + b) * DAC_TICKS;   /* una multiplicación por bloque */
    audio_block(o + 2u * b, CTL);                       /* y otra escala por bloque */
}
```

Las dos expresiones son afines en `b`, y el ISA pi32v2 no tiene *scaled add*: cada iteración pagaba una
multiplicación real para la marca de tiempo y un desplazamiento para el puntero. Ahora las dos se llevan en
un registro (`tk += CTL * DAC_TICKS`, `ob += 2u * CTL`). Mismos bloques, mismas muestras, mismos valores de
`kb_out_tick`.

**Medido:** instrucciones del ISR 177 → 171, instrucciones en bucles 70 → 64, coste 109 → **106**.

## 3. Optimización aplicada: la contabilidad de la media trama, fuera de línea

Al final de cada media, el ISR publicaba ocho números de diagnóstico (`load_diag.peak/valid/late/shed`,
`felucca_dbg.halves/last_us/max_us/cpu_q8`) con una división y tres comparaciones. En línea, la puerta las
cobra todas al ISR. Ahora las escribe `audio_diag()`, `noinline`, una vez por media: la misma división, los
mismos ocho stores, en el mismo orden, y el coste del ISR es una llamada. Es la misma forma que el proyecto ya
usa con `shed_voice()` y `click_render()`.

**Medido:** instrucciones del ISR 171 → **154** (−10 % respecto de las 177 de partida), coste 106 → 106 (el
coste vive en las 64 instrucciones del bucle, no en el cuerpo).

## 4. Resultado y lo que NO se toca

- Imagen: **584 148 B** de 584 306 B (158 B libres, sin cambio neto: el helper `noinline` devuelve lo que el
  bucle ahorró).
- `regress`: **320 goldens idénticos, 0 cambiados, 0 fallas de salud, 0 de voces/ruteo, 0 notas colgadas**.
  La optimización no cambia una muestra.
- `fm1_alnk0_irq` sigue **+13 % sobre su presupuesto** (106 contra 94). No es un umbral que se baje: el
  presupuesto lo fijó una versión anterior del ISR y desde entonces la función ganó `load_diag`, el tope de
  `max_us`, el gancho de UAC y el propio arranque de UAC. Lo que queda en el coste son las 64 instrucciones
  del bucle, y ese bucle **es** el render: sacarlo de ahí no es una optimización, es cambiar la arquitectura
  del audio (bloques de media trama en vez de 32 muestras) y con ella la resolución del control por bloque.
- `noise_render` sigue +12 % (245 contra 218). Es un motor completo (cuatro modos, deriva, crush, banda y
  EVOL) y bajarlo pide rediseñar su núcleo con los goldens recortados a propósito; no se hizo.

## 5. Pendientes de la fase, con su razón

1. **`fm1_alnk0_irq`**: decidir entre subir el presupuesto con evidencia (la función cambió de trabajo) o
   mover el render a bloques de media trama. La segunda toca el control por bloque y necesita una tanda nueva
   de goldens y una escucha.
2. **`noise_render`**: perfilarlo por dentro (qué parte del coste es la tabla, cuál la deriva) y recién
   entonces cortar.
3. **UI**: la fase pide también redibujado, cachés geométricas y animaciones. No se tocó nada de `gfx.c` /
   `ui_*.c` en este cambio: sin una medición por pantalla (el barrido existe, el coste por frame no) cualquier
   corte sería especulativo, que es justo lo que el encargo prohíbe.
