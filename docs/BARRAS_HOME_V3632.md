# Barras de HOME (grafica superior) — v3.6.32

## Problema

Las 28 barras (`WF_BANDS=28`) de la parte baja de la bahia superior de HOME en 1/5 se movian
muy poco con audio bajo. La escala lineal de v3.6.31 (`s * 255 / 12000`, con headroom 12000)
dejaba un pico de 600/12000 (5 %) en `12/255`: apenas 1 px sobre el piso de la barra. Un pico
de 9000/12000 (75 %) daba `191/255`.

## Cambio

En `firmware/src/ui_being.c`, `wf_advance()` aplica companding de raiz cuadrada entera:

    u = p255(s * 255 / 12000)
    t = gw_isqrt(u * 255)

- 600/12000 (5 %) -> `u=12` -> `t=55/255` (antes 12).
- 9000/12000 (75 %) -> `u=191` -> `t=220/255` (antes 191), sin pinchar en 255.
- 12000/12000 -> `t=255`.
- Release de 1/2 por frame y llegada exacta se conserva; no se toca audio, prioridades,
  guardas, vectores ni el presupuesto de pixeles.

`gw_isqrt()` usa raiz entera bitwise (8 iteraciones fijas para 16 bits) en vez del bucle
lineal anterior (hasta 255 iteraciones): libera CPU del render en las 28 bandas, sin float
ni tabla. La rama `v <= 0` se resuelve con `x=0` por el mismo bucle.

## Recursos

Cambio adicional: `firmware/src/lcd.c` reduce `lcd_small[64]` a `lcd_small[16]` porque
`LCD_SEQ` usa como maximo 14 bytes de datos y `lcd_window` indices 0..7. Libera 48 B de
`.bss`/RAM sin cambiar pixeles ni secuencia de panel.

Medido en el ELF AC791N del run 53039585363 (commit `3a8c331b`, gates de target verdes)
contra v3.6.31 (run 53006570126 / `d098a8cd`):

| recurso | v3.6.31 | v3.6.32 | delta |
|---|---:|---:|---:|
| RAM `.data+.bss` | 86780 B | 86732 B | **-48 B** |
| RAM libre | 11504 B | 11552 B | **+48 B** |
| `.bss` | 85904 B | 85856 B | -48 B |
| .pool | 308020 B | 308020 B | 0 |
| POOL libre | 12480 B | 12480 B | 0 |
| XIP imagen | 580072 B | 580104 B | +32 B |
| XIP libre (piso 2304, ideal 4096) | 4234 B | 4202 B | -32 B |
| reach RAMTEXT (piso 8192) | 8548 B | 8520 B | -28 B |

Todos los topes por modulo pasan: `ui (the rest)` 133326/133376, `graph (the pages)`
119902/120064, `core + unattributed` 47312/47360, `graph + sequencer` 71336/71680,
`storage + ota` 20062/20224, `usb + midi` 4182/4352. `tests/xip_snapshot.json` se actualizo
con el ELF final. CPU de render: menos iteraciones por banda (cuantificado por algoritmo; no
hay medicion de ciclos en la placa).

## Verificacion

- `tests/ui_test.c` (`test_home_viz`, seccion 1b nueva): pico 5 % (600) ilumina 1 banda con
  nivel >= 50; pico 75 % (9000) queda entre 180 y 249; `UI_ONLY=home_viz` y el `ui_test`
  completo pasan en host.
- `tests/p0_v3630_sequence_test.py`, `tests/render_flash_test.py`,
  `tests/panel_table_test.py`, `tests/memory_layout_test.py`, `tests/pool_lowbuf_test.py`,
  `tests/irq_pairs_test.py`, `tests/irq_guard_test.py`, `tests/xip_off_test.py`,
  `tests/flash_marks_test.py`: verdes.
- Target AC791N: run 53039585363 success (build + caps + margenes + manifest).
- No se flasheo la FM-1; no hay validacion fisica de la respuesta de las barras en la pantalla.
- El traslado de arrays UI a `.pool` se retiro: consumia margen POOL y cambiaba el layout LTO
  (+1.6 KiB XIP, reach 8548 -> 6868); no forma parte de este cambio.
