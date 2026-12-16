# Release v3.4.43 — Fases 4 a 7 (2026-12-16)

Estado: **publicada**. Reúne Fase 4 (ANALOG/LOFI/NOISE), Fase 5 (WTABLE/ADDTV), Fase 6 (PHASE/WHEEL y cierre
visual de los ocho motores) y Fase 7 (mapa F1/F2 de VOICE y su transición).

## Evidencia por clase

| Clase | Evidencia |
|---|---|
| AC791N build | `a68f4355`: target build verde (`49814429529`). Medición del mapa en `22c0756f`, run `49803452439`. |
| HOST | `a68f4355`: host tests verde (`49814429485`). Baseline de UI del runner en `26da5088`, run `49806579195`, 7 537 frames, 250 cambiados, 0 perdidos, 0 nuevos. |
| Emulador / WASM | Emulador verde en `a68f4355` y record del emulador en el paquete v3.4.43. |
| Sitio e instalador | `pages` verde (`49822483353`) y `site_check.py` verde; el sitio público responde `3.4.43`. |
| Paquete | `release package` verde (`49814429464`); commit de release `c2b9f6e4`; `coherence_check.py` y `make_release.py --check` verdes. |
| Tag y GitHub Release | Tag `v3.4.43`; `tag-and-publish` verde (`49822494953`); 5 assets: `.fwsc`, manifiestos, emulador `.zip` y `SHA256SUMS`. |
| Build atestiguado | Workflow `release v3.4.43` verde (`49822689378`). |
| Unidad física | No se tocó ni se midió la FM-1 del propietario. |

`tests/release_due.py --strict`: up to date. `tests/xip_snapshot.json` actualizado con el ELF del target verde.

## Medición AC791N (run `49803452439`, commit `22c0756f`)

- Imagen: 578 364 B; XIP libre: 5 256 B; alcance RAMTEXT: 8 280 B sobre piso 8 192 B.
- `graph`: 116 292 / 117 000 B (708 libres).
- `ui`: 132 780 / 132 800 B (20 libres).
- `engines`: 28 248 / 28 300 B (52 libres; crecimiento medido `engines=840` declarado en `target.yml`).
- RAM `.data+.bss`: 89 956 / 98 304 B; POOL: 307 360 / 320 512 B; LOWBUF: 31 124 / 32 768 B.
- RAMTEXT usado: 3 940 / 5 988 B, sin mover el origen ni bajar el piso.

## Pendientes de la release

1. **FM-1 física:** sin validación de hardware, audio, panel, rendimiento real ni flasheo. El propietario
   mantiene prohibido escribir la unidad física. La fila de unidad física sigue `N/A`; las puertas de
   instalación física quedan en su estado de la matriz (`docs/VALIDATION_MATRIX.md`) y no se activó nada.
2. **Flujo local de release:** este host Windows no tiene toolchain AC791N ni `emsdk`; el build, el emulador,
   el paquete y la atestación se produjeron en CI. Reproducir el paquete localmente sigue bloqueado aquí.
3. **Próxima fase:** no hay trabajo de firmware posterior a v3.4.43 en la línea. Cualquier cambio nuevo
   debe subir un patch nuevo y pasar por `tools/ship.py` para dejar margen en el área de aplicación.
