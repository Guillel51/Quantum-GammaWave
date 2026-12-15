# FASE 4/4 — Recursos críticos y cierre de motores (v3.4.39, 2026-12-15)

Alcance: liberar RAM crítica con medición, cerrar pendientes visuales de motores (DRUM-X KIT 3 / X-MOD,
NOISE SRC) y mantener todos los caps de módulo sin mover. No se tocaron presets, proyectos, audio ni formatos.

## 1. Arena LZ4 compartida (RAM .data+.bss −1 952 B)

Tres tablas LZ4 tenían su propio buffer estático. Ahora comparten una arena de 1 408 B con un byte de tag:

| Tabla | Antes | Ahora |
|---|---|---|
| `LZ4_FM6_BLOB` / `ROMBANK_B` | 1 408 B | arena compartida |
| `LZ4_FM6F_BLOB` / `FACTORY_B` | 1 024 B | arena compartida |
| `LZ4_DM_BLOB` / `DM_PAT_B` | 928 B | arena compartida |

`lz4_arena_get(which)` (noinline) elige banco/factory/drum; `lz4_arena_has` valida el tag. Se liberan
1 408 + 1 024 + 928 − 1 408 − 1 = 1 951 B de `.data+.bss` (1 952 B medidos en `.data+.bss` del ELF de CI).

Costo declarado en `.github/workflows/target.yml` (`--allow-growth`, medido, no supuesto):
`engines=172` (incluye `lz4_arena_get`), `graph + sequencer=16`, `storage + ota=10`. XIP allowance sigue en 980.

## 2. Candidatos rechazados (medidos antes de decidir)

- Recompresión LZ4 de las tablas: 0 B ganados. Rechazado.
- Compartir `proj_drop_trk` / `proj_wire`: riesgo en proyectos. Rechazado.
- Reencodear GENRE / `PRESET_BLOB`: riesgo en presets. Rechazado.
- Mover helpers de dibujo entre `ui_graph.c` y `gfx.c`: traslada el costo a `ui (the rest)` (38 B libres). No
  libera margen. Rechazado.
- `noinline` en `pct_r`, `qz_back_ink`, `pr_split`, `pr_bars`: el compilador ya las dejaba fuera de línea; 0 B.
  Se conserva el atributo, sin efecto medido.

## 3. Recortes sin cambio de dibujo (graph (the pages) bajo el cap)

- `pg_head` noinline (mismo dibujo, menos copias).
- `gw_span_at`: un solo cuerpo para el paso de span de los tres mundos de `ui_being.c` (32 B menos).
- `gw_ring_semi`: usa el cuerpo de `gw_ring` con `half` (1+back); una copia menos del lazo de 24 segmentos.

Resultado: `graph (the pages)` 117 068 → 116 986 / 117 000 B (14 libres). Píxeles sin cambio: el baseline del
runner ubuntu-24.04 sigue válido (ver `tests/ui_pixels.meta.json`, run 49617591115, commit c375b606).

## 4. Pendientes de motores y auditoría

- **DRUM-X KIT 3**: `graph_colony` dibuja la cinta superior con dos medidores BP / FEEDBK (`DX_KIT3`,
  `DX_TONE_BP/FB`).
- **DRUM-X X-MOD**: la misma cinta dibuja la curva del LFO con tabla `XL[5][8]` (SHAPE), amplitud por DEPTH
  y RATE, banda de RAND; sin etiqueta "LFO" para entrar en el cap.
- **NOISE SRC**: `graph_noise` usa tabla `NSRC[5][14]`: MODE dibuja una fuente distinta (ANLG/DST/LFSR/META/RING)
  y DENSE escala la altura de toda la fila.
- **NOISE MOVE TRK**: sin marca visual en la página. El TRK numérico está en la tarjeta superior. Se probó
  texto y barra; ambos pasaban el cap de `graph (the pages)`. Queda documentado como límite.

## 5. Medición (AC791N ELF CI, run 49630381469, commit b0c5d394)

- RAM `.data+.bss`: 89 644 / 98 304 (8 660 libres; +4 448 contra baseline; +1 952 B reales vs 91 596).
  `.data` 852, `.bss` 88 748.
- POOL 311 200 / 320 512 (9 312 libres); LOWBUF 31 128 / 32 768 (1 640); RAMTEXT 3 940 / 5 988 (2 048);
  NOINIT 15 696 / 15 696.
- XIP: image 580 364 / 585 728 (5 364 libres; −884 contra baseline, autorizado 980).
- Módulos: graph (the pages) 116 986 / 117 000 (+14); ui (the rest) 132 762 / 132 800 (+38);
  graph + sequencer 66 692 / 67 200 (+508); core 59 954 / 60 400 (+446); engines 27 580 / 28 300 (+720);
  fx + slicer 26 422 / 26 500 (+78); storage + ota 19 508 / 19 600 (+92); voice + mod 15 230 / 15 400 (+170);
  usb + midi 4 180 / 4 204 (+24); libc 330 / 334 (+4).
- Margin gate: 0 fallos, 2 ventanas justas (LOWBUF, NOINIT), 1 trasvase (RAM/LOWBUF/XIP). Caps sin mover.
- `tests/xip_snapshot.json` actualizado con el ELF de CI (`tests/xip_gate.py --update`).
- Píxeles: baseline del runner ubuntu-24.04 (run 49617591115, commit c375b606), `tests/ui_pixels.txt` 7 537 frames.
