# FASE 5/7 — PATRÓN TEMPORAL Y CAUSA RAÍZ (2026-12-27)

Continúa las Fases 1–4. HEAD al empezar: `36ddc03e`. HEAD al cerrar: `aca53481`.
Esta fase **no declara resuelto** el patrón temporal: la causa no está demostrada y el dato que la decide sigue
faltando. Lo que sí hizo: inventario temporal completo con números, auditoría de wraparound con resultados, y el
intento medido de que entre la instrumentación que falta (§5).

## 1. Inventario de eventos periódicos (CÓDIGO)

| Archivo | Función / variable | Tipo | Frecuencia | Condición | Riesgo de bloqueo |
|---|---|---|---|---|---|
| `firmware/src/main.c` | `timer_irqs++` (ISR TIMER5) | uint32 | 10 kHz | siempre armado | si TIMER5 se detiene, nadie lo nota sin la Fase 4 |
| `firmware/src/audio.c` | `halves++` (ISR de audio) | uint32 | 1 378/s | ALNK0 habilitado | — |
| `firmware/src/main.c` | `loop_ms`, `loop_halves` | uint32 | 1 por frame | loop vivo | — |
| `firmware/src/main.c` | etapa/página del loop | uint32 | 1 por frame | — | — |
| `firmware/src/audio.c` | `t5_audio_sup` (supervisor) | contador | 1 ms (tick) | `armed` tras el arranque | ventanas 0,5 s / 4 s; **nunca dispara a 84–177 s** |
| `firmware/src/project.c` | autosave `as_poll` | uint32 | 250 ms de sondeo | 10 s de inactividad + 60 s de gap | escribe flash: deja `/XIP` y `/IRQ` (ausentes en las 9 capturas) |
| `firmware/src/gen_reel_flash.c` | autosave del reel | uint32 | 10 s idle / 60 s gap | igual | igual |
| `firmware/src/announce.c` | `ANN_GONE_MS` | 5 000 ms | desaparición de un mensaje | — | — |
| `firmware/src/ui.c` | SCREEN OFF | minutos: 5/15/30/60 | inactividad de panel | **NEVER por defecto** | no puede disparar antes de 5 min |
| `hal/fm1_audio_sup.h` | ventanas | 500 / 40 000 ticks | — | — | — |
| `hal/fm1_sys.h` | watchdog | 8 s (0x0D al loop) | alimentado por frame | — | el reset del registro es WATCHDOG: 8 s después del último feed |

**Conclusión medida del inventario:** **ningún temporizador del firmware tiene un periodo entre 84 y 177 s.** Los
periódicos son 1 ms, 10 ms, 250 ms, 5 s, 8 s, 10 s, 60 s y los de pantalla (≥5 min). El valor de `LOOP` en las
nueve capturas (84 479 – 177 000 ms) **no es el periodo de nada del firmware**: es la hora a la que ocurrió el
suceso, y varía. Por eso "esperar a los 177 s" no reproduce nada.

## 2. Auditoría de wraparound y tipos (CÓDIGO)

* **61** restas de tiempo con la forma `fm1_ms - t0` (unsigned, correcta al envolver), **3** con conversión a
  `int32_t` (también correcta para diferencias < 2³¹ ms ≈ 24 días).
* **Ninguna** variable de milisegundos vive en `uint8_t`, `uint16_t` o `int16_t`: no hay truncamiento de tiempo.
* Contadores de 32 bits libres (`halves`, `timer_irqs`, `ui_frames`, `loop_ms`): envuelven a los ~49,7 días
  (`halves` a los 36 días), muy por encima de las capturas.
* Umbrales de mitades (64) comparan diferencia unsigned: correcto al envolver (`cr_hang_audio_after`).

Ninguna de estas cosas se midió como causa: se descartan como mecanismo del patrón observado.

## 3. DRAW: lo que se revisó y lo que no se puede afirmar

Se recorrieron los bucles de `gfx.c` (elipsis de texto, fila de teclas), `ui_draw.c` (paso retenido) y el
despacho de páginas: **todos tienen condición de corte que se alcanza**. `graph_pop_plate` (§Fase 1) fue sólo la
símbolización de `0x02058E04` con el ELF de v3.5.100; **no hay evidencia de que participe**. Sin el pc del
cuelgue no se puede afirmar ni descartar que el bloqueo ocurra dentro de una de esas funciones.

## 4. Excepciones previas (`early = 1`)

Dos de las nueve capturas traen `early = 1`: el registro anterior era una **excepción de CPU** (`vec = 1`). Su
`pc` no se conservaba: el `memset` del bloque de cuelgue lo borraba. Ese es exactamente el dato que la
instrumentación de la Fase 4 preserva, y por eso su ausencia en la unidad es la limitación principal.

## 5. La instrumentación: segundo intento, medido, otra vez fuera por bytes

Se reimplementó el pack como función en `ui_dxb_crash.c` (valores por parámetro, ningún global nuevo:

```
void fm1_cr_hang_words(fm1_crash_t *h, uint32_t t5_after, uint32_t c1_beat, uint32_t pvpc, uint32_t pvret)
```

Run `52142484388` (AC791N, commit `1a579ec3`):

| Ventana | Antes (`36ddc03e`) | Con el pack por parámetro | Δ |
|---|---|---|---|
| NOINIT | 15 644 (52 libres) | 15 652 (44) | −8 |
| XIP imagen | 580 808 (3 498) | 580 996 (3 310) | +188 |
| `core + unattributed` | 60 648 / 60 700 | **60 814** | **114 B sobre el cap** |
| `graph (the pages)` | 116 984 / 117 020 | 116 998 | 22 B libres |
| resto | — | igual | 0 |

**No hay ninguna ventana con 114 B para moverlo**: `core` está 114 sobre su tope, `graph (the pages)` tiene 22
libres y `ui (the rest)` 2. Se revirtió en `aca53481` y el gate vuelve a verde. El código completo, con su test
de 11 casos, sigue en `8185b75b` y `1a579ec3`.

## 6. Qué dato falta, exacto, y cómo obtenerlo

**Falta:** el pc (o el subpaso) donde el core 0 dejó de ejecutar, y si el tick de TIMER5 seguía. Ninguna captura
de v3.5.100 lo tiene; el registro de cuelgue se rellena a cero.

**Cómo obtenerlo:** liberar 114 B de XIP en `core + unattributed` (o 114 B en cualquier ventana, y mover allí el
pack) y aplicar `1a579ec3`. Con eso, la próxima captura dirá una de cuatro cosas:
`CPU GONE`, `LOOP SPIN`, `AUDIO DEAD` o `CORE 1 ONLY`, más el pc de la excepción anterior. Ese dato es el que
convierte las nueve capturas iguales en una causa.

**Reproducción disponible hoy:** `tools/fm1_soak.py --scenario A` sobre la unidad en reposo, que en 12 minutos
produjo 6 cuelgues (Fase 3). Es determinista en densidad: la unidad se cuelga casi en cada arranque.

## 7. Estados

| Objetivo | Estado |
|---|---|
| Inventario temporal con números | **RESUELTO** (§1, §2) |
| Patrón "177 s" explicado | **NO DEMOSTRADO**: ningún temporizador del firmware tiene ese periodo |
| Causa de las excepciones previas (`vec 1`) | **PENDIENTE DE EVIDENCIA**: su pc se perdía; hay fix medido, sin 114 B |
| Instrumentación en el firmware | **PENDIENTE**: 114 B de XIP |
| Recursos | sin cambio: 580 808 / 3 498, NOINIT 52, POOL 16 032 |
| Corrección aplicada en esta fase | **ninguna**: se midieron dos intentos y los dos rompen un tope |
