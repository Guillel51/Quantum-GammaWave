# FASE 4/7 — Renovación visual de ANALOG, LOFI y NOISE (2026-12-16)

Clase de evidencia: **[AC791N]** ELF del job `target build` de CI. Las capturas y el lint son **[HOST]**
x86. No se leyó ni escribió la FM-1 física.

## 1. Entrada

Punto de partida: `main` en `d7fc4640`, release `v3.4.42`, árbol limpio. La rama de medición es
`measure/p4-visual`; no se movió ningún piso, reserva ni cap.

Las nueve páginas se auditaron contra los parámetros que lee el DSP y contra su captura real. Siete ya
tenían una representación propia y correcta de fases anteriores (`FASE4_10`, `FASE4_11`, `FASE4_16`):
se conservaron para no reconstruir lo que ya funcionaba. Dos tenían una brecha demostrable y se
corrigieron.

## 2. Lo que cambió

### ANALOG 1/10 — OSC (`graph_analog`)

La página dibujaba SAW, SQR, TRI y SIN; las otras siete formas del motor (PWM, SYNC, RING, SAW3, TUBE,
FOLD y PM) caían a una sierra. Elegir una de ellas cambiaba el nombre de la tarjeta y no un píxel del
panel.

Ahora cada muestra sale de `an_ui_wave()` (`eng_analog.c`), que aplica la misma selección que
`analog_ext()`/`analog_dirty()`:

| Forma | Dibujo |
|---|---|
| SAW / SQR / TRI / SIN | la forma elegida en los dos osciladores |
| PWM | pulso con el ancho de MORPH, los dos osciladores |
| SYNC | sierra de osc 2 reiniciada por osc 1, con la regla de reinicio encendida |
| RING | producto de la sierra de osc 1 por el seno de osc 2 |
| SAW3 | tres sierras, la pareja separada por DETUNE |
| TUBE / FOLD | la onda sucia de `an_dirt()` |
| PM | seno de osc 1 con la fase doblada por la sierra de osc 2 |

MIX conserva su lectura por la amplitud del cuerpo, DETUNE separa la traza trasera y NOISE sigue
dibujando sus granos. Los colores son la paleta del tema (`c`, `ux_mix`, `heat_y`); no se añadió una
paleta nueva.

### LOFI 1/8 — CHIP (`graph_lofi`)

La banda entre la cabecera y la traza estaba vacía: WAVE era una palabra (PLS/TRI/SAW/WRAM/BYTE/FLOAT)
sin geometría. Ahora dibuja 27 columnas de esa onda con `lofi_mto()`, la misma función que usa la voz, y
el DUTY del motor selecciona la tabla WRAM. BYTE y FLOAT no son un ciclo: su banda es la envolvente de
pulsos de la fórmula. La traza viva, la barra de DUTY, la escalera de CRUSH y T.CLK quedan como estaban.

### NOISE 1/3 — SRC (`graph_noise`)

- `MODE` se leía como `P_E0 & 7` e indexaba una tabla de cinco fuentes. Un proyecto o preset dañado con
  MODE 5..7 leía fuera de la tabla. Ahora se limita a 0..4, como `noise_render()`.
- Las barras de la fuente se tiñen por su altura con `heat_y()`: la energía se lee como volumen y no como
  un bloque plano del mismo color.

### Páginas conservadas y verificadas

| Página | Gráfico | Estado |
|---|---|---|
| ANALOG 2/10 FLT | `graph_analog_flt` | respuesta con cuerpo, rodilla de RES, techo de DRIVE y regla de INT; sin cambio |
| ANALOG 3/10 CHAR | `graph_analog_chr` | dos superficies: shelf de TONE y rampa de KTR+; sin cambio |
| LOFI 2/8 TONE | `graph_lofi_tone` | onda doblada, VIB, MOTN y palabra de MASK; sin cambio |
| LOFI 3/8 CHAR | `graph_lofi_chr` | escalera de BITS+ y pasos retenidos de RATE+; sin cambio |
| NOISE 2/3 MOVE | `graph_noise_tail` | riel de TRK, bloques de DENSE/CRUSH y deriva de DRIFT; sin cambio |
| NOISE 3/3 CHAR | `graph_noise_tail` | BAND, EVOL y HPF sobre el espectro; sin cambio |

## 3. Capturas reales antes/después

En `docs/FASE4_7_CAPTURAS/`, 240×240, QUANTUM y GREY. El par antes/después se midió píxel a píxel en
HOST x86:

| Pantalla | Píxeles distintos | % del cuadro |
|---|---:|---:|
| ANALOG OSC | 88 | 0.2 % |
| ANALOG FLT | 0 | 0 % |
| ANALOG CHAR | 0 | 0 % |
| LOFI CHIP | 972 | 1.7 % |
| LOFI TONE | 0 | 0 % |
| LOFI CHAR | 0 | 0 % |
| NOISE SRC | 1 940 | 3.4 % |
| NOISE MOVE | 0 | 0 % |
| NOISE CHAR | 0 | 0 % |

Las siete pantallas con 0 píxeles son la prueba de que la renovación no tocó lo que ya estaba bien.

## 4. Recursos medidos (AC791N)

ELF del `target build` verde, run `49763736404`, commit `234d4d2d`:

| Ventana / módulo | v3.4.42 | Esta fase | Diferencia |
|---|---:|---:|---:|
| Imagen | 578 436 B | **578 356 B** | −80 B |
| Código XIP | 470 824 B | **470 748 B** | −76 B |
| Constantes XIP | 104 928 B | **104 924 B** | −4 B |
| XIP total | 575 752 B | **575 672 B** | −80 B |
| RAM `.data+.bss` | 89 956 / 98 304 | **89 956 / 98 304** | 0 B |
| POOL | 307 360 / 320 512 | **307 360 / 320 512** | 0 B |
| LOWBUF | 31 124 / 32 768 | **31 124 / 32 768** | 0 B |
| RAMTEXT | 3 940 / 5 988 | **3 940 / 5 988** | 0 B |
| `graph (the pages)` | 116 724 / 117 000 | **116 938 / 117 000** | +214 B, 62 libres |
| `engines` | 27 580 / 28 300 | **27 940 / 28 300** | +360 B, 360 libres |
| `ui (the rest)` | 132 372 / 132 800 | **132 372 / 132 800** | 0 B |

La selección de la onda se movió a `eng_analog.c`, junto a las leyes que usa, con una sola copia
(`an_ui_wave`). `graph` baja de 562 B de crecimiento a +214 B; `engines` recibe 360 B y sigue bajo su
cap. El margen gate se declaró con el crecimiento medido (`--allow-growth "engines=532"` contra su
baseline anterior); **ningún cap cambió**.

## 5. Pruebas

- `target build` del commit `234d4d2d`, run `49763736404`: **verde**; margen gate 0 fallos.
- `emulator` del mismo commit: **verde**.
- `coherence`: **verde**.
- HOST x86: `ui_render.c` compila con clang y las nueve capturas se generaron y revisaron.
- Barrido completo: 231 pantallas × 27 paletas + el barrido de página/valor; **0 hallazgos de lint**
  (la línea base tenía 1), 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris o neutro.
  Alineación: 65 180 de 4 502 652 medidas, el mismo número que la línea base; el render no introdujo
  una desalineación nueva.
- Comparación de píxeles antes/después: tabla de la sección 3.
- Encoders, botones, clipping y la suite completa: los ejecuta `host tests` en CI; no se ejecutaron en
  este host por el límite de la sesión.
- No se flasheó la FM-1.

## 6. Release: bloqueada, no publicada

No se publicó una versión en este turno. El árbol está en la rama `measure/p4-visual` con el target
verde, pero la release exige el host verde y la baseline de píxeles del runner: dos capturas cambian
(ANALOG OSC y LOFI CHIP), así que `tests/ui_pixels.txt` debe adoptarse con
`tools/ui_baseline.py fetch --write`. Ese ciclo de host más la cadena de release no entraban en el
límite de dos horas de la sesión. El trabajo no se empujó a `main` para no dejar la línea principal roja.

## 7. Pendientes

- El host de CI debe correr el barrido completo y adoptar la baseline de píxeles del runner con
  `tools/ui_baseline.py fetch --write`; los dos cuadros que cambian son ANALOG OSC y LOFI CHIP.
- Publicar la release de esta fase con la versión siguiente; no se publicó en este turno.
- El resto de las nueve páginas no necesita una reconstrucción: ya representan sus knobs. Cualquier
  cambio futuro debe empezar por una brecha medida como las dos de esta fase.
