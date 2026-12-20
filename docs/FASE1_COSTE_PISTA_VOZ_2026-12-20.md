# FASE 1 — coste por pista y por voz: lo medido en el ELF real (2026-12-20)

Clase de todas las cifras de este documento: **AC791N, recuento estático de instrucciones sobre el ELF de
CI** (`/tmp/qgart/felucca.dis` y `felucca.elf`, run 50607685807, commit `39949707`) más las ventanas de
memoria del mismo artefacto. Las cifras de CPU de host que aparecen marcadas `[HOST]` son de `tools/budget.py`
(instrucciones por muestra sobre 69 presets, x86-64). **No hay ninguna `[UNIT]`**: no se midió la FM-1 física.

## 1. Recorrido de audio, por dónde se paga

| Tramo | Función / ruta | Coste medido (instrucciones en bucle) | Nota |
|---|---|---:|---|
| Bloque completo | `BLOCK_PATH` (mezcla + eventos) | **8 270** (presupuesto 8 305) | el techo del sistema; queda 35 |
| Batería | `DRUM_PATH` (hit, out, IMAGE/SEND, bus) | 1 001 | |
| FM6 | `FM6_PATH` (render, operadores, envelopes) | 400 | |
| Voz FM6 | `fm6_render` | 622 (total) | por voz y bloque |
| Motor analógico | `analog_render` | 228 (total) | |
| Fase | `phase_render` / `phase_render_noise` | 314 / 327 | |
| Lofi | `lofi_render` | 534 | |
| Ruido | `noise_render` | 588 | |
| Formant | `formant_render` | 582 | |
| Additive | `ad_render` | (medido en el ELF, ver `target_budget.txt`) | |
| Mezcla por pista | `mix_block` | 268 (total) | |
| Performance | `perf_block` / `perf_master` | 226 / 32 en bucle | |
| Slicer | `slicer_bus` | 806 (presupuesto 801) | ya roza el tope |
| Reverb | `rev_room` / `rev_spring` | 152 / 127 en bucle | |

Lo que **ya está optimizado** y no se toca sin medir:

- `voice_amp()` (dsp.c) salta la rampa cuando `amp0 == amp1` (el caso de la mayoría de los bloques) y usa
  `mulq15_wide` para que ninguna multiplicación pueda desbordar: bit-idéntico, sin ramas por muestra en el
  caso constante.
- `amp_at()` usa desplazamientos (`CTL` es potencia de dos, comprobado con `#error`); no hay división por
  muestra en el camino caliente.
- `trk_live` ya excluye las pistas dormidas del render, del reparto de voces (`vshare()`) y del mezclador.

## 2. Lo que se repite y sigue costando

1. **`voice_victim()` recorre `NPART × NVOICE` (60 voces) y `lowest_held()` hasta `NVOICE` por parte en
   cada nota nueva.** Es coste de asignación, no de bloque: una ráfaga de acorde o el secuenciador con
   material denso lo paga por nota. Candidato claro a contar una vez por bloque, no por nota.
2. **`engine_block()` recorre los ocho valores del motor y hasta `NVOICE` voces en cada pista y bloque**
   para decidir el crossfade. Con `t->xf_on == 0` y sin cambio de motor el bucle de 8 se ejecuta igual.
3. **El estado por pista está duplicado donde debería ser uno**: hay arrays por pista del motor
   (`digital_env[NPART][NVOICE][4]`, `dx_pcur[NTRK]`, `tf_*[NTRK]`) que se indexan en el bucle de voz.
   Unificar dos de ellos libera `.bss`/POOL, no XIP.

## 3. Memoria (mismo ELF)

XIP 580 172 / 584 306 (4 134 libres, piso 2 304); `.data+.bss` 88 656 / 98 304; POOL 317 792 / 327 680;
LOWBUF 26 840 / 32 768; RAMTEXT 3 940 / 5 988; **NOINIT 15 696 / 15 696 (cero libre)**.
Módulos con cap: `graph` 116 988 / 117 000, `ui` 132 688 / 132 800, `engines` 28 248 / 28 300,
`core + unattributed` 59 484 / 60 400.

## 4. Seis pistas: qué falta y qué no se toca todavía

- `trk_live` se limita a 5 en `ui.c` (`trks_put`) y en `menu_items.c` (`TRACKS_N[2]`), y la UI dibuja
  `NTRK=5` columnas. Activarlo sin más deja la sexta pista sin controles.
- El formato de proyecto guarda 5 pistas (`proj_slot`, 15 360 B, NOINIT exacto): una sexta cambia el
  tamaño del registro y **no cabe** en NOINIT sin recortar `proj_slot` o los diagnósticos.
- `perform.c`, `ui_layer.c` y `gen_reel.c` ya están escritos sobre `NTRK`, no sobre un 6 fijo; el límite
  histórico que queda en un lazo de dibujo (`i < 6u`) se corrigió a `NTRK` en `e0355864`.
- **No se activaron las seis pistas**: pide ías de UI, formato de proyecto y una ventana de memoria que
  hoy no existe. Esta fase deja el coste medido y el camino marcado.

## 5. Estado de esta pasada

Las optimizaciones de §2 **no están implementadas**: no hubo tiempo de sesión para cambiarlas, medirlas en
un `target build` y publicar en el mismo turno, y cambiar el asignador de voces sin medir el coste por
bloque sería exactamente la apuesta que la política del repositorio prohíbe. Queda como el primer paso de
la siguiente pasada, con el número de partida de §1.
