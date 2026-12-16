# FASE 5/7 — VOICE, WTABLE y ADDTV (2026-12-16)

Clase de evidencia: gráficos y capturas en **HOST x86**; cifras de memoria en **AC791N** (CI). No se
flasheó la FM-1. La fase cierra sus márgenes después del trabajo de Fase 6: target verde en el commit
`11e27bc4`, run `49782021437`.

## Auditoría

| Motor | Página | Antes | Brecha |
|---|---|---|---|
| VOICE | VOWL / TONE / CHAR | espectro de cuatro resonadores, VOWEL2 fantasma y TALK | no había mapa F1/F2 ni una lectura espacial de la transición |
| WTABLE | TABLE | curva pequeña de 18 px y tira de 8 frames | el 70 % del panel quedaba vacío; no se veía el frame vecino |
| WTABLE | TONE / CHAR | respuesta de filtro y onda con WARP/FOLD | ya respondían a sus controles |
| ADDTV | PARTIAL / TONE / CHAR | torres 3D, fase y decaimiento por parcial | no se dibujaba la suma de los ocho parciales |

## Cambios

- **WTABLE TABLE:** la curva pasa a una superficie 3D con cuerpo y cresta (`gw_plot` y `wt_chr_samp`, las
  leyes del motor). El frame vecino se dibuja como fantasma y la tira de 8 frames queda debajo. MORPH
  mueve la curva y el fantasma; el encabezado dice en qué frame está.
- **ADDTV PARTIAL:** nueva suma de los ocho parciales en un recuadro a la derecha de las torres. Usa el
  número armónico de cada parcial, la relación de STRETCH, su fase viva y el decaimiento restante. Es una
  suma de senos, no una captura de audio.
- **VOICE:** se auditó el mapa F1/F2. Se implementó y se retiró al medir: no cabía en el cap de
  `ui (the rest)` sin recortar otra página. El espectro de cuatro resonadores, VOWEL2 y TALK quedan como
  estaban. **Esta parte sigue pendiente.**
- No se tocaron DRUM ni FM6, presets, proyectos ni audio.

## Medido en AC791N

Run `49777010791`, commit `c7053b1f`:

| Módulo | Medido | Cap | Estado |
|---|---:|---:|---|
| `graph (the pages)` | 116 996 B | 117 000 B | pasa, 4 B libres |
| `ui (the rest)` | 132 656 B | 132 800 B | pasa, 144 B libres |
| `engines` | 27 940 B | 28 300 B | pasa |
| Imagen | 578 700 B | — | +344 B contra la Fase 4 |
| RAM `.data+.bss` | 89 956 / 98 304 B | — | sin cambio |
| POOL | 307 360 / 320 512 B | — | sin cambio |
| LOWBUF | 31 124 / 32 768 B | — | sin cambio |
| RAMTEXT | 3 940 / 5 988 B | — | sin cambio |

El run **falló** por dos márgenes, no por los caps:

- `RAMTEXT` quedó con 1 536 B libres cuando el piso es 2 048 B, porque se subió su origen 512 B para
  recuperar alcance. Se revirtió el cambio de `app.ld`; no se bajó ningún piso.
- XIP quedó con 4 920 B libres contra 6 248 B de referencia, y el alcance desde RAMTEXT bajó a 7 292 B
  de los 8 192 B pedidos. Falta liberar unos 400 B de código para volver al alcance, sin mover RAMTEXT.

## Pruebas

- `--addtv` en HOST: todos los encoders de PARTIAL, TONE y CHAR cambian el panel; fase y decaimiento
  vivos cambian PARTIAL y TONE. **Verde.**
- Capturas QUANTUM y GREY de las nueve páginas en `docs/FASE5_7_CAPTURAS/`.
- No se ejecutaron el sweep completo, encoders/botones, WASM ni el emulador sobre este commit final.
  El emulador de CI falló por el mismo defecto de alcance del build.
- `coherence` del commit intermedio: verde.

## Cierre

La Fase 6 recuperó el alcance y XIP con la onda real de PHASE y recortes medidos. Target y emulador
verdes en el commit `11e27bc4`, run `49782021437`; `app.ld` quedó en su origen original y ningún piso
se movió.

## Pendientes

Cerrados en v3.4.43: el mapa F1/F2 se terminó en Fase 7 con hueco liberado en `ui (the rest)` y la release
conjunta se publicó el 2026-12-16 (`docs/RELEASE_v3.4.43_2026-12-16.md`).

Queda sin validación en la FM-1 física; la unidad no se tocó.
