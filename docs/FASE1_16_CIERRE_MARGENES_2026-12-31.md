# FASE 1/16 — Cierre de pendientes y márgenes para futuras actualizaciones

Fecha: 2026-12-31. Base: `v3.6.24` (`69ded0da`, firmware `5ef3e8b9`). Cambio de firmware medido en
`4610f8ae` (branch desechable `measure/margins`, run `52879613804`). Release de cierre: **v3.6.25**
de la línea 3.6.x, publicada con `tools/ship.py`.

Clases de evidencia: **[ELF AC791N]** (artefacto de CI `ac791n-4610f8ae…`), **[CI]**, **[HOST]**,
**[WASM]**, **[FÍSICO]**. No hubo unidad FM-1 conectada: todo lo físico es **[NO MEDIDO]**; no se
flasheó ni se tocó bootloader/particiones.

## 1. Qué se liberó y por qué es seguro

Se quitaron módulos `% NTRK` / `% NPART` (y `% FX_SCN_N`, `% 6u`) redundantes donde el índice ya
está acotado por construcción:

- `t` es un puntero a un elemento de `trk[]`: `xp_kt(t)` / `trk_index(t)` ya son ese índice; se
  reemplazó `(t - trk) % NTRK` y `(t - trk) % NPART` por `trk_index(t)` en `core.h`, `ui_graph.c`,
  `ui_tech.c`, `seq.c` y `voice.c`.
- `song.sel` se asigna siempre en `0..NTRK-1` (bucles de UI, `project.c`, `ui.c`); se quitó
  `song.sel % NTRK` en `ui_graph.c`, `ui_fm6op.c`, `ui_draw.c`.
- `ti` de escalas, `fl_reset`/`fl_pass`, `kb_trk`, `trk_midi_ch`, `fm6_slot`/`fm6_patch`,
  `eng_arena`, `drum_kit_of`, `trk_def_engine` y `fx_scn` reciben índices de bucles `< NTRK`, de
  `trk_index(t)` o del único llamador con `sl = 0u`; se quitó el módulo y el acceso directo.
- `fop_op` se acota a `0..5` en `ui_fm6op.c`; se quitó `% 6u`. `trk_icon(k)` se llama con
  `song.sel`, bucles `< NTRK` o `t = c + trk_base4()` en rango; se quitó `% NTRK`.
- `morph.c` conserva `% NPART` porque `k` puede venir en `0..2*NPART-1` y el módulo elige `trk[k]`;
  `ui_draw.c` conserva los `% NTRK` de los diálogos porque `ui.confirm_trk` puede ser un slot.

No se tocó DSP, audio, motores, formato de proyecto, UI visual, memoria estática ni umbrales.
`xip_audit`: 0 B de funciones duplicadas; constantes de `.text` 88 788 B (721 ventanas), iguales
en v3.6.24 y v3.6.25.

## 2. Medición AC791N antes / después

Fuente: artefacto `ac791n-4610f8ae…` del run `target build` `52879613804` (3 jobs verdes:
AC791N + budgets + manifest, `FELUCCA_FLASH=0`, WASM). **[ELF AC791N]** / **[CI]**

Identidad del ELF medido (`4610f8ae`):

| archivo | SHA-256 | tamaño |
|---|---|---:|
| `felucca.elf` | `7f982d1be6710302df2436afa5f414c1215bc5a6f3e231b3d54ad6981b4c5bc9` | 680 148 B |
| `felucca.bin` | `2a20a2b86b80703baec4164c4a1ed71931bcfac4723919290558be0b0ad1a899` | 581 232 B |
| `felucca.map` | `14b2b191333b876f3296e3702889bf2300bba3d227ea032029fee4804ec9506e` | — |
| `felucca.dis` | `3fecc3bf5b9bd0be818a8711bda5ccea3df22d7d81392ae374a72a7a36b9dbec` | — |
| `felucca.fwsc` | `db528ae875223caedd4b5a075ba1df73bba19d49f4dc92c7f00051ae2129b486` | 610 572 B |

| ventana / módulo | v3.6.24 (`40d368a9`) | v3.6.25 (`4610f8ae`) | libre v3.6.24 → v3.6.25 | delta |
|---|---:|---:|---:|---:|
| XIP imagen | 581 648 B | **581 232 B** | 2 658 → **3 074 B** | **+416 B libres** |
| `reach` RAMTEXT | 8 220 B | **8 628 B** | +28 → **+436** sobre piso 8 192 | **+408 B** |
| `.text` | 578 752 B | **578 336 B** | — | **−416 B** |
| código (budget) | 471 892 B | **471 484 B** | — | **−408 B** |
| `ui (the rest)` | 133 280 / 133 376 | 133 360 / 133 376 | 96 → **16 B** | +80 B (LTO, dentro del cap) |
| `graph (the pages)` | 120 060 / 120 064 | **119 828 / 120 064** | 4 → **236 B** | **+232 B** |
| `graph + sequencer` | 71 528 / 71 680 | **71 372 / 71 680** | 152 → **308 B** | **+156 B** |
| `core + unattributed` | 47 222 / 47 360 | 47 184 / 47 360 | 138 → **176 B** | +38 B |
| `engines` | 30 606 / 30 720 | 30 570 / 30 720 | 114 → **150 B** | +36 B |
| `fx + slicer` | 26 800 / 26 880 | 26 800 / 26 880 | 80 → **80 B** | 0 |
| `storage + ota` | 20 074 / 20 224 | 20 062 / 20 224 | 150 → **162 B** | +12 B |
| `voice + mod` | 17 572 / 17 664 | 17 572 / 17 664 | 92 → **92 B** | 0 |
| `usb + midi` | 4 222 / 4 352 | 4 210 / 4 352 | 130 → **142 B** | +12 B |
| `libc` | 330 / 512 | 330 / 512 | 182 → **182 B** | 0 |
| RAM `.data+.bss` (mapa) | 88 616 B | 88 616 B | 9 688 B | 0 |
| RAM usada (budget) | 88 636 B | 88 636 B | 9 668 B | 0 |
| RAMTEXT | 3 904 / 4 976 | 3 904 / 4 976 | 1 072 B | 0 |
| POOL | 308 300 B | 308 300 B | 12 212 B | 0 |
| LOWBUF | 26 844 B | 26 844 B | 5 924 B | 0 |
| NOINIT | 11 812 B | 11 812 B | 3 884 B | 0 |

XIP queda a **+770 B sobre el piso** de 2 304 B y a **−1 022 B del ideal** de 4 096 B. El
snapshot `tests/xip_snapshot.json` se actualizó desde el ELF medido con
`--accept-below-ideal` (misma situación que v3.6.24, ahora 416 B mejor). `graph (the pages)` deja
de estar a 4 B de su cap (236 B libres); `reach` pasa de +28 B a +436 B sobre piso. `ui (the rest)`
queda con 16 B libres: el próximo cambio de UI debe pagar sus propios bytes.

## 3. Pruebas y compuertas

| prueba / gate | clase | resultado |
|---|---|---|
| `target build` `4610f8ae` (run `52879613804`) | CI + ELF AC791N + WASM | **verde** (3 jobs: AC791N/budgets/manifest, FLASH=0, WASM) |
| `tests/ui_test.c` (suite completa, clang -O1 local) | HOST | **`ui: all passed`**, rc 0, 0 FAIL |
| `tools/xip_audit.py --save` + `tests/xip_gate.py` | HOST sobre ELF AC791N | snapshot guardado; `.text +0` contra snapshot; XIP 3 074 ≥ piso 2 304 |
| `tools/resource_map.py --check` | HOST sobre ELF AC791N | ok: todas las ventanas sobre su piso |
| `tools/stack_scan.py --gate` | HOST sobre `.dis` AC791N | verde: peor cadena 7 632 B (54 %), ISR 1 228 B (16 %) |
| `tools/margin_gate.py` con los `--allow-growth` de `target.yml` | HOST sobre ELF AC791N | verde en CI (módulos bajo cap, sin crecimiento nuevo no declarado) |
| release v3.6.25 vía `tools/ship.py` + CI | CI | ver `docs/PHASE01_RECOVERY_BASELINE.md` §6/§7 |

## 4. Pendientes reales (no se pueden cerrar con software en esta sesión)

1. **Física FM-1 [NO MEDIDO]**: estabilidad, CPU real, high-water de pilas, JEDEC `0xB36014`,
   flasheo/recuperación y tiempo de cuadro real. No se flasheó ni se tocó bootloader/particiones.
2. **H1/H2 del crash v3.6.17** e issue **#113** (v3.4.64): necesitan captura/unidad o el proyecto
   original; no se cierran por suposición.
3. **Seis pistas (`NPART=6`)**: siguen en cuarentena; el enlace pide ~6,3 KiB más de XIP (faltan
   ~4,2 KiB para el piso de 2 304 B). Con +416 B recuperados sigue sin caber; no se promete.
4. **Workflow `release` atestiguado compartido (`zvenson/fm1-build`)**: falla en su suite propia
   heredada; no se tocó.
5. **Márgenes**: XIP sigue 1 022 B bajo el ideal de 4 096 B y `ui (the rest)` queda con 16 B
   libres; `graph (the pages)` mejora a 236 B libres. Cualquier función nueva de UI/páginas debe
   liberar sus bytes antes de entrar.

## 5. Reproducir

```bash
# desde el artefacto AC791N del run de target build:
python3 tools/xip_audit.py --elf build/felucca.elf --dis build/felucca.dis --save tests/xip_snapshot.json
python3 tests/xip_gate.py --elf build/felucca.elf
python3 tools/resource_map.py --elf build/felucca.elf --check
python3 tools/stack_scan.py build/felucca.dis build/felucca.elf --gate
# HOST local:
clang -O1 -w -Ibuild/gen -Ifirmware/src -o build/localtest/ui_test tests/ui_test.c -lm && build/localtest/ui_test
# release de firmware:
python3 tools/ship.py --note "FASE 1/16 cierre: ... "
```
