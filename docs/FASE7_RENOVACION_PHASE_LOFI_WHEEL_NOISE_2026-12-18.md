# FASE 7/10 — Renovación de PHASE, LOFI, WHEEL y NOISE (2026-12-18)

Clase de evidencia: **[HOST]** compilación llvm-mingw, `tests/ui_render --selftest fase7`
(9 comprobaciones ok, 0 FAIL) y barrido completo `tests/ui_render` (lint y alineación);
**[AC791N]** build y presupuestos del ELF de CI (run 50225454804, commit `4acd071c`, más el ELF final de la rama de release).
**[WASM]/emulador** quedan a cargo del run de CI de `v3.4.51`; **FM-1 física no se tocó ni se validó**.
No se modificó audio, DSP, polifonía (12 voces), pistas (6), motores (10), presets ni formatos.
No se añadieron estados persistentes nuevos: el borrador `phq` existente reutiliza el campo `w2` para SUB,
y toda animación nueva se deriva de `fm1_ms` o `ui.frame`.

## 1. PHASE — página 1 (PHS)

- La onda usa `pd_wave()` del motor con la deformación DCW real y las dos formas WAVE / WAVE2; ahora
  avanza de fase con `fm1_ms`, con movimiento continuo del trazado.
- Amplitud mayor (32 px en PHS/CHAR, 26 px en LINE) para dar profundidad real sin tocar las tarjetas.
- DCW y ENV tienen respuesta diferenciada: DCW deforma la onda del motor; ENV pinta el fantasma con la
  profundidad `DCW + ENV` (el mismo cálculo que `phase_render_impl`).
- WAVE y WAVE2 se ven en mitades distintas del ciclo (WAVE en la primera, WAVE2 en la segunda), igual que
  el motor alterna `tg0`. Barrido continuo y sin saltos por `fm1_ms`.

## 2. PHASE — página 2 (LINE)

- MIX, RING y PM siguen en píldoras propias; MIX superpone la segunda línea en fantasma desafinada por
  DETUNE, RING muestra el producto y PM usa el camino de modulación de fase del motor.
- SUB (knob 3) entra de verdad en el dibujo: suma la senoide a media frecuencia que `phase_render_impl`
  añade cuando `p[P_E6] != 0`, reutilizando la mitad de fase ya calculada; FB (knob 4) mantiene la
  realimentación de fase.
- El fantasma de MIX usa el mismo desplazamiento por DETUNE que la línea 2 del motor.
- Se recuperan el cabezal de fase y los rieles de PM en la línea.

## 3. LOFI — RETRIG

- Se conserva la lectura NOTE/FREE (cuatro rampas que reinician en cada nota, una rampa continua en FREE)
  mediante `lofi_ramp_lvl`, ahora dibujada con la pila de profundidad `qz_set/qz_curve` de cuatro capas.
- Marcas de nota, marcador de dónde arrancan las notas 2..4, chip NOTE/FREE, cuatro celdas de conteo y
  frase inferior se conservan.
- Se añade un cabezal móvil proporcional al modo (ventana de 500 ms por nota en NOTE y reloj de 2 s en
  FREE) con su línea vertical.
- No se añadió estado: todo sale de `P_LRTRG` y `fm1_ms`.

## 4. WHEEL — BARS, TONE, CHAR

- BARS: drawbars con pozo, cuerpo, luz superior, dígito, footage, percusión y onda de registro se
  conservan y responden a REG/SUB/BODY/TOP; se recupera el barrido de la onda de registro por `fm1_ms`.
- TONE: se corrige la velocidad del rotor. Antes la fase se enmascaraba a 24 bits y avanzaba 90 unidades
  por ms (prácticamente quieta); ahora usa las velocidades reales del motor (0.8/6.7 Hz, fases
  `fm1_ms * 3436000` / `28700000`). ROTOR OFF queda fijo; se retira `wh_live()` porque la firma `GR_NONE`
  ya redibuja la página cada dos cuadros y no hace falta forzar redibujo con el rotor apagado.
- CHAR: LEAK, ROTOR+ y P.DCY siguen respondiendo y se recupera el rotor pequeño en CHAR; se corrige
  `wh_tau()` para no dividir por cero cuando `P_MORPH=127` lleva `pdec` a 65536.

## 5. NOISE — SRC, MOVE, CHAR

- SRC: deja de leer DENSE (que vive en MOVE) y responde solo a MODE, COLOR, FREQ y PEAK. Las barras de
  fuente son estilizadas y se desplazan con pasos de 64 ms (`fm1_ms >> 6`), con tabla de 16 columnas y
  máscara: representan el carácter del ruido, no una forma de onda literal. El filtro conserva la rodilla
  y el pico de resonancia.
- MOVE: TRK, DENSE, DRIFT y CRUSH responden; los bloques muestran el muestreo retenido con un
  desplazamiento temporal y la línea de DRIFT oscila con el tiempo.
- CHAR: BAND, EVOL y HPF responden; BAND estrecha la banda, HPF corta el extremo bajo y EVOL mueve la
  oscilación de deriva.

## 6. Pruebas transversales

- `tests/ui_render --selftest fase7` (HOST, x86-64): comprueba mínimos, medios y máximos de cada knob de
  las páginas modificadas con renders reales y comparación píxel a píxel; comprueba además que la onda de
  PHASE anima, que el cabezal de RETRIG avanza, que la fuente de NOISE se mueve, que el rotor de WHEEL
  avanza en SLOW y FAST y que con ROTOR OFF la página no se mueve.
- Resultado: 9/9 comprobaciones ok, 0 FAIL.
- Barrido completo `tests/ui_render` (HOST, x86-64): 231 pantallas x 27 paletas más el barrido de
  paginas/valores; **0 lint findings**, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris;
  alineación: **4 503 629 mediciones de 71 lugares, 0 fuera por 1 px o más**.
- No se tocaron umbrales, reducciones de voces/pistas/motores ni presupuestos sin medición.

## 7. Recursos AC791N medidos

Medición `target build` run 50225454804 (commit `4acd071c`) y ELF final con los buffers OTA en `.pool`:

- Imagen 580356 B de 585728 (5372 libres); XIP code 470776 B, constants 104788 B; calls reach 8324 B.
- RAM `.data+.bss` 88240 / 98304 B (10064 libres, +5852 sobre el baseline 4212); POOL 308856 / 320512 B
  (11656 libres, sobre el piso 8192); LOWBUF 27348 / 32768 B (5420 libres, +2992 sobre la FASE 7 previa
  y +1796 sobre el baseline 3624); RAMTEXT 3940 / 5988 B (2048 libres); NOINIT 15696 / 15696 B (0 libres).
- Módulos XIP: `ui (the rest)` 132004 / 132800; `graph (the pages)` 116880 / 117000 (+120 libres);
  `core + unattributed` 60380 / 60400; `engines` 28250 / 28300; `fx + slicer` 26384 / 26500;
  `graph + sequencer` 66608 / 67200; `usb + midi` 4168 / 4204; `voice + mod` 15270 / 15400.
- `margin gate`: sin fallos; `ram_holes`: 311 B en 73 huecos (igual al baseline). Ningún cap ni piso se
  movió; los buffers OTA (`hdr`, `b`, `mine`) y `midi_sel_on` pasan de LOWBUF a `.pool`, y se compactaron
  bucles de REVERB/TECH, el despacho de `draw_graph` y cálculos repetidos de WHEEL.
- Línea base de píxeles: se adopta del artefacto `ui-pixels` del runner (ubuntu-24.04), no de este host
  Windows, con `tests/ui_pixels.meta.json`.

## 8. Release

- `ship.py` sube versión a `v3.4.51` (junto con la renovación tipográfica plana), actualiza README/CHANGELOG y empuja a `main`; el conjunto de
  release, instalador, emulador, WASM y sitio se construyen y publican desde CI sobre el commit final.
  Sin toolchain JieLi ni emsdk en este host, AC791N/WASM/emulador no se pueden medir localmente.
- **No verificado (FM-1 física)**: pantalla, audio, batería y regresión en hardware.
