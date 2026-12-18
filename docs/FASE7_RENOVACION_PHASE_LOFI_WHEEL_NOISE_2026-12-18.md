# FASE 7/10 — Renovación de PHASE, LOFI, WHEEL y NOISE (2026-12-18)

Clase de evidencia: **[HOST]** compilación llvm-mingw, `tests/ui_render --selftest fase7`
(9 comprobaciones ok, 0 FAIL) y barrido completo `tests/ui_render` (lint y alineación).
**[AC791N]/[WASM]/emulador** quedan a cargo del run de CI de `v3.4.50`; **FM-1 física no se tocó ni se validó**.
No se modificó audio, DSP, polifonía (12 voces), pistas (6), motores (10), presets ni formatos.
No se añadieron estados persistentes nuevos: el borrador `phq` existente reutiliza el campo `w2` para SUB,
y toda animación nueva se deriva de `fm1_ms` o `ui.frame`.

## 1. PHASE — página 1 (PHS)

- La onda usa `pd_wave()` del motor con la deformación DCW real y las dos formas WAVE / WAVE2; ahora
  avanza de fase con `fm1_ms` y lleva un marcador de fase móvil sobre el eje.
- Amplitud mayor (32 px en PHS/CHAR, 26 px en LINE) para dar profundidad real sin tocar las tarjetas.
- DCW y ENV tienen respuesta diferenciada: DCW deforma la onda del motor; ENV pinta el fantasma con la
  profundidad `DCW + ENV` (el mismo cálculo que `phase_render_impl`).
- WAVE y WAVE2 se ven en mitades distintas del ciclo (WAVE en la primera, WAVE2 en la segunda), igual que
  el motor alterna `tg0`. Barrido continuo y sin saltos por `fm1_ms`.

## 2. PHASE — página 2 (LINE)

- MIX, RING y PM siguen en píldoras propias; MIX superpone la segunda línea en fantasma desafinada por
  DETUNE, RING muestra el producto y PM marca su índice con rieles ACCENT.
- SUB (knob 3) entra de verdad en el dibujo: suma la senoide a media frecuencia que `phase_render_impl`
  añade cuando `p[P_E6] != 0`; FB (knob 4) mantiene la realimentación de fase.
- El fantasma de MIX usa el mismo desplazamiento por DETUNE que la línea 2 del motor.

## 3. LOFI — RETRIG

- Se conserva la lectura NOTE/FREE (cuatro rampas que reinician en cada nota, una rampa continua en FREE)
  mediante `lofi_ramp_lvl`, ahora dibujada con la pila de profundidad `qz_set/qz_curve` de cuatro capas.
- Marcas de nota, marcador de dónde arrancan las notas 2..4, chip NOTE/FREE, cuatro celdas de conteo y
  frase inferior se conservan.
- Se añade un cabezal móvil proporcional al modo: ventana de 500 ms por nota en NOTE y reloj de 2 s en FREE.
- No se añadió estado: todo sale de `P_LRTRG` y `fm1_ms`.

## 4. WHEEL — BARS, TONE, CHAR

- BARS: drawbars con pozo, cuerpo, luz superior, dígito, footage, percusión y onda de registro se
  conservan; con ROTOR activo se dibuja un barrido vertical que sigue la fase del rotor (nada se mueve con
  ROTOR OFF).
- TONE: se corrige la velocidad del rotor. Antes la fase se enmascaraba a 24 bits y avanzaba 90 unidades
  por ms (prácticamente quieta); ahora usa las velocidades reales del motor (0.8/6.7 Hz, fases
  `fm1_ms * 3436000` / `28700000`). ROTOR OFF queda fijo y además `wh_live()` deja de forzar redibujo con el
  rotor apagado.
- CHAR: LEAK, ROTOR+ y P.DCY siguen respondiendo; con ROTOR activo se añade un rotor pequeño que gira a la
  misma velocidad. Se corrige `wh_tau()` para no dividir por cero cuando `P_MORPH=127` lleva `pdec` a 65536.

## 5. NOISE — SRC, MOVE, CHAR

- SRC: deja de leer DENSE (que vive en MOVE) y responde solo a MODE, COLOR, FREQ y PEAK. Las barras de
  fuente son estilizadas y se desplazan con `fm1_ms`: representan el carácter del ruido, no una forma de
  onda literal. El filtro conserva la rodilla y el pico de resonancia.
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

## 7. Recursos, CI y release

- Presupuesto de módulos y XIP: se mide en el ELF AC791N del run de CI de `v3.4.50`; los números se
  actualizan en `CHANGELOG.md` y en esta ficha cuando el run está verde. La línea base de píxeles se toma
  del artefacto `ui-pixels` del runner (ubuntu-24.04), no de este host Windows.
- `ship.py` sube versión a `v3.4.50`, actualiza README/CHANGELOG, empuja a `main`, espera CI y publica
  release, instalador y emulador. Sin toolchain JieLi ni emsdk en este host, AC791N/WASM/emulador no se
  pueden medir localmente.
- **No verificado (FM-1 física)**: pantalla, audio, batería y regresión en hardware.
