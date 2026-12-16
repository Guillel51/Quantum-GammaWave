# FASE 1/7 — Liberación real de XIP y optimización profunda (2026-12-16)

Clase de evidencia: **[AC791N]** ELF del job `target build` de CI para cada commit; **[HOST]** no se usó
para los números de imagen. No hubo medición en hardware físico.

## 1. Punto de partida y bloqueo heredado

- `v3.4.41` quedó trabado por el lint de UI `'FREE 189ms'` solapado con un bead en `DELAY` y, al corregirlo
  moviendo la leyenda, el build de target falló por **REACH 8 188 B < 8 192 B** (faltaban 4 B de código).
- Punto de partida medido: commit `3e004f88`, run `49689945458`, ELF `ac791n-3e004f88...`:

| Ventana / dato | Antes (`3e004f88`) |
|---|---:|
| Imagen XIP | 578 516 B |
| Código XIP | 470 912 B |
| Constantes XIP | 104 920 B |
| XIP libre (app area 585 728 B) | **7 212 B** |
| REACH | **8 188 B** (falla reserva 8 192) |
| `ui (the rest)` | 132 710 / 132 800 B (+90) |
| `graph (the pages)` | 116 978 / 117 000 B (+22) |

## 2. Diagnóstico de las oportunidades

1. **Leyenda de DELAY**: el `yb = graph_ht >= 100 ? graph_ht + 8 : graph_ht - 12` costaba 12 B de código y
   rompía REACH. La condición no era necesaria: la leyenda se queda en `graph_ht - 12` y el límite de los
   beads pasa de `graph_ht - 6` a `graph_ht - 20` (misma longitud de instrucción, 0 B de coste).
2. **Módulos redundantes en MENÚ**: `menu_vname()` y `menu_put()` repetían `v % N` para cada fila aunque
   `menu_get()`, `menu_put()` y el editor ya entregan el valor dentro de `0..menu_n(row)-1`. Cada `% 3/5/...`
   genera una secuencia multiplicar-desplazar; sustituirlos por índice directo ahorra código real.
3. **Pares `str_cpy` + `fmt_int` en UI**: decenas de sitios construían «prefijo + número» con dos o tres
   llamadas (`str_cpy`, `str_len`, `fmt_int`). Se añadieron dos helpers en `ui.c` (`str_kv`, `str_add_int`)
   con el mismo clamp y los mismos bytes; es la clase que ya había pagado en fases anteriores
   («colapsar dos llamadas en una»).
4. **Descartado con número**: marcar `noinline` los ayudantes de un solo uso de `edit_param` (`comp_knob`,
   `shape_knob`, `step_edit`, `tracks_edit`, `dx_knob`, `ev_knob`) **empeoró** el código en +16 B
   (run `49693269901`, imagen 578 532 B, REACH 8 172 B), así que no se integró.
5. **No se repitieron** las vías ya medidas sin ahorro: `-flto`, `-O2`, flags de alineación/merge, LZ4 del
   blob, fuentes, tablas de punteros y `font_entropy` (ver `docs/XIP_EXPERIMENTOS_2026-12-14.md` y
   `docs/RECURSOS_EDIT_UI_2026-12-15.md`).

## 3. Cambios implementados

| Archivo | Cambio | Efecto |
|---|---|---:|
| `firmware/src/ui_graph.c` | Leyenda de DELAY en su fila original; beads limitados a `graph_ht - 20`; elimina el solapamiento del lint sin mover la leyenda | 0 B de código |
| `firmware/src/menu_items.c` | `menu_vname()` y `menu_put()` indexan directamente los valores ya limitados | −252 B de código |
| `firmware/src/ui.c`, `ui_draw.c`, `ui_graph.c`, `ui_homeviews.c`, `ui_input.c`, `ui_layer.c`, `ui_seqtools.c` | Helpers `str_kv` y `str_add_int`; sitios `str_cpy + fmt_int` y `str_cpy + fmt_int + str_cpy` colapsados a una llamada | −356 B de código |

Total de código recuperado: **608 B**. No se tocaron pisos, reservas, topes de módulo, audio, DSP,
presets, motores, voces, MIDI ni SysEx.

## 4. Resultado medido (mismo ELF AC791N, commit `97d7b0f1`, run `49698311111`)

| Ventana / dato | Antes (`3e004f88`) | Después (`97d7b0f1`) | Diferencia |
|---|---:|---:|---:|
| Imagen XIP | 578 516 B | **577 908 B** | **−608 B** |
| Código XIP | 470 912 B | **470 304 B** | **−608 B** |
| Constantes XIP | 104 920 B | 104 920 B | 0 B |
| XIP libre (585 728 B) | 7 212 B | **7 820 B** | **+608 B** |
| REACH | 8 188 B | **8 796 B** | **+608 B** |
| `ui (the rest)` | 132 710 / 132 800 (+90) | **132 390 / 132 800 (+410)** | −320 B |
| `graph (the pages)` | 116 978 / 117 000 (+22) | **116 688 / 117 000 (+312)** | −290 B |
| `graph + sequencer` | 66 692 / 67 200 (+508) | 66 692 / 67 200 (+508) | 0 B |
| `core + unattributed` | 60 274 / 60 400 (+126) | 60 274 / 60 400 (+126) | 0 B |
| `engines` | 27 580 / 28 300 (+720) | 27 580 / 28 300 (+720) | 0 B |
| `fx + slicer` | 26 422 / 26 500 (+78) | 26 422 / 26 500 (+78) | 0 B |
| `storage + ota` | 19 508 / 19 600 (+92) | 19 508 / 19 600 (+92) | 0 B |
| `voice + mod` | 15 230 / 15 400 (+170) | 15 230 / 15 400 (+170) | 0 B |
| `usb + midi` | 4 180 / 4 204 (+24) | 4 180 / 4 204 (+24) | 0 B |
| `libc` | 330 / 334 (+4) | 330 / 334 (+4) | 0 B |

RAM, POOL, LOWBUF y NOINIT no cambiaron: `89644 / 98304 B`, `311200 B` (9312 de sobra), `31124 / 32768 B`,
`15696 / 15696 B`. El balance global es neto en XIP y neutro en RAM.

## 5. Pruebas y gates

- `target build` del commit `9363129d` (run `49704778125`): **verde**, con `budget.py --gate` y
  `margin_gate` en verde; el REACH pasó de fallar a 8 796 B. El commit `9363129d` solo corrige la
  capacidad de 12 B que `page_title()` ya usaba y no mueve ninguna de las cifras de arriba (medidas también
  en su ELF).
- `host tests` del commit `97d7b0f1` falló en una comprobación de UI (`'DLY 2/3'`), causada por pasar
  `sizeof ti` (4 B, `ti` es un puntero) al helper nuevo. Corregido en `9363129d` con la capacidad real de 12 B.
- `host tests` y `release package` del commit final: se verifican en la cadena de publicación de
  `v3.4.41`; este documento se actualiza con el resultado y el run cuando termina la cadena.
- No se ejecutó hardware físico ni se escribió la FM-1.
- No hay toolchain AC791N local (`AC79 MISSING`, `jieli MISSING`): la única medición de firmware es CI.

## 6. Pendientes que pasan a la fase siguiente

- Verificar la publicación real de `v3.4.41`: baseline de UI del runner en `ubuntu-24.04`, tag, Release,
  sitio y coherencia. Los cambios de `DELAY`/iconos mueven pixeles; la baseline debe tomarse del runner.
- No quedan optimizaciones de esta ronda pendientes de medir; las siguientes fases pueden atacar los
  modos de código con helpers equivalentes en `editor.c` (`ed_b` consecutivos) solo si se mide primero en
  el ELF AC791N.
