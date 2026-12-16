# FASE 6/7 — PHASE, WHEEL y cierre visual de los ocho motores (2026-12-16)

Clase de evidencia: gráficos y capturas en **HOST x86**; memoria en **AC791N** (CI); emulador en CI.
No se tocó la FM-1 física.

## PHASE

`graph_phase` dibujaba siempre un triángulo plegado. `WAVE` (W) y `WAVE2` cambiaban la cabecera y no un
píxel de la forma. Ahora llama a `pd_setup()` y `pd_wave()` del motor, las mismas funciones del DSP:

- **PHS:** dos ciclos de la onda real con la curvatura de `DCW`. `WAVE2` alterna el segundo ciclo.
- **LINE:** la onda de `WAVE` con `DETUNE`, `FB` y `PM`/`RING`/`MIX` según `LINE`; `SUB` se suma como en
  el motor. La aproximación declarada es que `DETUNE` se aplica como desfase fijo por píxel, no como
  incremento acumulado.
- **CHAR:** `HARM` dobla la onda sobre sí misma y `NOISE` añade el jitter determinista, igual que el
  shaper del motor.
- Cuerpo, cresta y eje central; sin textos encima del dibujo. `ph_lvl`/`ph_sin` (el triángulo viejo) se
  borraron.

## WHEEL

- **BARS:** el diamante de percusión ahora sube con el nivel que `drw_perc()` devuelve. Si `CLICK` está
  activo, el contacto se marca sobre la barra. La cola de `P.DCY` se quitó para no invadir las barras.
- **TONE:** la curva de decaimiento conserva su eje y ahora dibuja el pulso de `CLICK` al principio.
  DRIVE, P.DCY, rotor SLOW/FAST y ROTOR+ siguen ligados al motor.
- **CHAR:** LEAK, P.DCY y ROTOR+ sin cambios; ya respondían.

## Cierre de los ocho motores

Capturas reales de las 24 páginas en `docs/FASE6_7_CAPTURAS/` (QUANTUM y GREY), más la hoja de contacto
`QUANTUM_sheet.png`:

| Motor | Páginas | Estado |
|---|---|---|
| ANALOG | OSC, FLT, CHAR | responde a WAVE, MIX, DETUNE, CUT/RES/DRIVE, KTR+/TONE |
| PHASE | PHS, LINE, CHAR | renovado: onda real de `pd_wave`, W2, DCW, FB y shaper |
| WHEEL | BARS, TONE, CHAR | renovado: nivel de percusión y click; rotor y drawbars reales |
| VOICE | VOWL, TONE, CHAR | cuatro resonadores, VOWEL2 y TALK; mapa F1/F2 **pendiente** |
| LOFI | CHIP, TONE, CHAR | banda de onda real, DUTY, bits y reloj |
| NOISE | SRC, MOVE, CHAR | fuente, densidad, color y deriva |
| WTABLE | TABLE, TONE, CHAR | superficie 3D con frame vecino, filtro y WARP/FOLD |
| ADDTV | PARTIAL, TONE, CHAR | ocho torres, fase, decaimiento y suma de parciales |

No se rediseñaron DRUM ni FM6. No se cambiaron presets, proyectos, audio ni formatos.

## Medición [AC791N]

Target build verde, run `49782021437`, commit `11e27bc4`; emulador verde en el mismo commit.

| Módulo | Medido | Cap | Libre |
|---|---:|---:|---:|
| `graph (the pages)` | 116 808 B | 117 000 B | 192 B |
| `ui (the rest)` | 132 644 B | 132 800 B | 156 B |
| `engines` | 27 940 B | 28 300 B | 360 B |
| Imagen | 578 488 B | — | +132 B contra Fase 4 |
| RAM `.data+.bss` | 89 956 / 98 304 B | — | 8 348 B |
| POOL | 307 360 / 320 512 B | — | 13 152 B |
| LOWBUF | 31 124 / 32 768 B | — | 1 644 B |
| RAMTEXT | 3 940 / 10 416 B | piso 8 192 B de alcance | 0 fallos |

`margin gate`: 0 fallos. No se movió ningún cap ni piso. Para recuperar 168 B de alcance se quitó el
rótulo de la suma de ADDTV (`SUM n/8` sigue en la cabecera), se simplificó el producto de fase de 64 a
32 bits y se recortó la cola de percusión.

## Pruebas

- Target build y emulador del commit: verdes.
- `coherence`: verde.
- `--addtv` HOST: encoders y estado vivo de las tres páginas, verde.
- Capturas de 24 páginas en QUANTUM y GREY. Revisadas a ojo: sin textos tapados ni páginas vacías.
- El barrido completo, encoders/botones, navegación, WASM local y clipping no se ejecutaron en este host;
  el host de CI los corre en la release.

## Pendientes

Cerrados en v3.4.43: el mapa F1/F2 de VOICE se terminó en Fase 7 y la release conjunta de Fases 4 a 7 se
publicó el 2026-12-16; baseline del runner y verificación en `docs/RELEASE_v3.4.43_2026-12-16.md`.

Queda sin validación en la FM-1 física; la unidad no se tocó.

## Cierre mapa F1/F2 de VOICE (Fase 7)

Mapa de vocales en `graph_voice`: `formant_show()` ubica las cinco anclas, el punto sólido es VOWEL, el
punto de acento VOWEL2 y la línea con su punto medio es la transición que mezcla TALK; SHIFT y NASAL
mueven los puntos vivos con los factores del motor. Reutiliza `formant_show`, `cv_rect`, `cv_line_t` y
`ux_mix`; el espectro se angostó a 150 px para dejar el plano a la derecha.

Para el espacio se movió `wt_chr_samp` y su `wchr_t` a `eng_wavetable.c` (junto a `wt_preview`, misma ley
para página y motor) y se quitaron rótulos duplicados por las tarjetas: los grupos SUB/BODY/TOP bajo las
barras de WHEEL y los valores del título de PHASE/LINE/CHAR y de TONE. No se tocaron las páginas de
WTABLE, ni `gw_sum_wave`, ni caps/pisos.

Medición del target verde, run `49803452439`, commit `22c0756f`:

| Módulo | Antes | Ahora | Cap | Libre |
|---|---:|---:|---:|---:|
| `graph (the pages)` | 116 808 B | 116 292 B | 117 000 B | 708 B |
| `ui (the rest)` | 132 644 B | 132 780 B | 132 800 B | 20 B |
| `engines` | 27 940 B | 28 248 B | 28 300 B | 52 B |
| Imagen | 578 488 B | 578 364 B | — | -124 B |
| XIP libre | 5 132 B | 5 256 B | — | +124 B |
| Alcance RAMTEXT | 8 208 B | 8 280 B | piso 8 192 B | +88 B |
| RAM `.data+.bss` | 89 956 / 98 304 B | igual | — | 8 348 B |
| RAMTEXT código | 3 940 / 5 988 B | igual | piso 8 192 B | 2 048 B |

Se liberaron 516 B en `graph` y el mapa ocupó 444 B en `ui`; el neto es -124 B de imagen y +124 B XIP
libre. `engines` declara el crecimiento medido `engines=840` en `target.yml`; el cap sigue en 28 300 B.
`--allow-growth` de módulos y el margen gate: 0 fallos. Se actualizó `tests/xip_snapshot.json` con el ELF
del run verde.
