# Fase 6/16 — Segunda ronda de XIP y optimización global

Fecha: 2027-01-01
Base de código: Fase 5/16 (`9bb9f833`, v3.7.2 en árbol)
Commit medido **[ELF AC791N]**: `2eee0382` (rama de medición `measure/phase06`; run `53126500974`)
Release: v3.7.3 (esta fase; incluye también los trabajos pendientes de Fase 5/16).
Estado físico FM-1: **[NO MEDIDO]** (sin unidad conectada; no se flasheó ni se tocó ninguna FM-1).

No se movieron caps de módulo, pisos, reservas, umbrales ni `--allow-growth`. No se quitaron voces,
motores, presets, parámetros ni diagnósticos. No se cambió el sonido: los 329 golden renders, el hash
del golden P0 (`246aaa43de1494eb`) y `mix_feedback_test` quedan idénticos. Todas las cifras de tamaño
son **[ELF AC791N]** del run indicado; la lógica es **[HOST]** x86-64; la placa es **[FÍSICO] [NO MEDIDO]**.

## 1. Auditoría contra el baseline de Fase 1/16

Baseline de Fase 1/16 (`ea5d1304`, v3.6.23, `docs/PHASE01_RECOVERY_BASELINE.md`, run `52850371675`) frente
al ELF de esta fase (`2eee0382`, run `53126500974`):

| Magnitud | Fase 1/16 v3.6.23 | Fase 5/16 v3.7.2 (`f0f2bf33`) | Fase 6/16 v3.7.3 (`2eee0382`) | Δ Fase 6 vs Fase 5 | Δ Fase 6 vs Fase 1 |
|---|---:|---:|---:|---:|---:|
| Imagen XIP | 581 432 | 580 428 | **580 396** | **−32** | **−1 036** |
| `.text` (código+constantes) | 578 536 | 577 532 | **577 500** | **−32** | **−1 036** |
| XIP libre (piso 2 304 / ideal 4 096) | 2 874 | 3 878 | **3 910** | **+32** | **+1 036** |
| `reach` RAMTEXT (piso 8 192) | 8 428 | 8 288 | **8 320** | +32 | −108 |
| RAMTEXT usado / 4 976 | 3 904 | 3 904 | 3 904 | 0 | 0 |
| `.data+.bss` / 98 304 | 88 616 | 86 752 | 86 752 | 0 | −1 864 |
| LOWBUF / 32 768 | 26 844 | 26 332 | 26 332 | 0 | −512 |
| POOL `.pool` / ventana | 308 300 | 308 020 | 308 020 | 0 | −280 |
| NOINIT / 15 696 | 11 812 | 11 840 | 11 840 | 0 | +28 |

Módulos XIP (bytes; `budget.py`):

| Módulo | Fase 1/16 | Fase 5/16 | Fase 6/16 | Cap | Libre Fase 6 |
|---|---:|---:|---:|---:|---:|
| `core + unattributed` | 47 222 | 47 356 | **47 318** | 47 360 | 42 |
| `engines` | 30 606 | 30 582 | **30 602** | 30 720 | 118 |
| `fx + slicer` | 26 800 | 26 848 | **26 844** | 26 880 | 36 |
| `graph (the pages)` | 120 060 | 120 022 | **120 042** | 120 064 | 22 |
| `graph + sequencer` | 71 528 | 71 336 | **71 314** | 71 680 | 366 |
| `storage + ota` | 20 074 | 20 062 | **20 062** | 20 224 | 162 |
| `ui (the rest)` | 133 148 | 133 338 | **133 338** | 133 376 | 38 |
| `usb + midi` | 4 222 | 4 182 | **4 172** | 4 352 | 180 |
| `voice + mod` | 17 572 | 17 572 | **17 572** | 17 664 | 92 |
| `libc` | 330 | 330 | **330** | 512 | 182 |

`reach` 8 320 B, RAMTEXT 3 904/4 976, NOINIT 11 840/15 696, LOWBUF 26 332/32 768 y POOL 308 020
(`spare` 12 480 con pilas core 1 de 7 180) quedan sin trasladar el problema a otras ventanas.
`margin_gate` del run `53126500974`: **0 fallos** (XIP libre 3 910 sobre el baseline 2 966, autorizado
3 916; todos los módulos bajo su cap sin tocar `--allow-growth`).

### 1.1 Zonas revisadas y oportunidades descartadas

Se revisó el código y el ELF de `ui.c`, `ui_graph.c`, `params.c`, `fx.c`, `eng_drum.c`, `voice.c`,
`seq.c`, `midi_clock.c`, dispatch de parámetros, tablas de presets/parámetros y gráficos EDIT/FX:

- **`params.c`**: `track_desc` y `param_desc_of` repetían la búsqueda de descriptores `P_X0/P_X1/P_MORPH`
  (factorizada). `page_desc`/`param_format` y la tabla `PAGES` se inspeccionaron; no se tocaron para no
  arriesgar el protocolo del editor ni los textos de pantalla.
- **`fx.c` / `seq.c` / `perform.c` / `midi_clock.c`**: llamadas repetidas a `beat_samples()` dentro de una
  misma operación y un `% 24` en la ruta de reloj externo (unificados). El intento de cambiar el módulo/
  división de `dx_mot_block` por resta se midió y **se revirtió**: costaba +20 B en `fx + slicer`.
  `mw_mul15` (18 B, noinline) duplica el cuerpo de `mulq15_wide`; fusionarlo se evaluó y no se aplicó:
  el inline en sus tres llamadas no garantiza ahorro y toca el ancho M/S del máster.
- **Gráficos EDIT/FX y páginas**: no se encontró un cálculo común con ahorro seguro sin mover píxeles o
  etiquetas de alineación; no se tocaron tablas de seno/curva/envolvente ni constantes de presets.
- **Duplicados de datos**: `xip_audit` señala una ventana de 64 B entre `N_FM6_PATCH` y `N_BYTE`
  (`"B1".."B32"` vs `"B01".."B32"`): son nombres distintos; fusionarlos cambiaría textos de pantalla.
- **`voice.c` (corrección de sonido)**: el `continue` añadido en Fase 4/5 tras `e->amp()` saltaba el
  último bloque de voz de LOFI STEP/DRUM-X y cambiaba 17 golden renders (LOFI/DRUM). Se retiró el salto
  y el decremento de `voice_live` se trasladó a `lofi_amp`/`drum_amp`, donde ambas rutas ponen
  `v->active = 0` con la voz todavía activa. El bloque `mix_part_m` vuelve al tamaño de v3.7.1 y los
  golden quedan en **0 cambiados**. Este arreglo cuesta +20 B en `engines` y +16 B de imagen frente al
  primer ELF de la fase (`580380`), y aun así la imagen final queda 32 B por debajo de Fase 5.
- **Intento de reestructurar `page_desc` LFO**: se midió y **se revirtió** porque no reducía el módulo
  `core` de forma estable; se prefirió el cambio mínimo.

## 2. Optimizaciones nuevas (cambios aplicados)

| Cambio | Archivo | Efecto medido |
|---|---|---:|
| `char_desc()` compartido para `P_X0/P_X1/P_MORPH` en `track_desc` y `param_desc_of` | `params.c` | `core + unattributed` 47 356 → 47 318 (**−38 B**) |
| `midi_clock_pulse`: una lectura de `beat_samples()` para transporte/pulso/intervalo; división única y resto `q − d*24` (sin `% 24`) | `midi_clock.c` | incluido en el ahorro de `core`/`fx` |
| `perf_len`: una lectura de `beat_samples()` y una división en `PF_RTRG` | `perform.c` | ruta de reloj más corta |
| `events_block`: una lectura de `beat_samples()` para el cierre de beat | `seq.c` | `graph + sequencer` 71 336 → 71 314 (**−22 B**) |
| `dx_mot_block`: una lectura de `beat_samples()` para el ciclo | `fx.c` | `fx + slicer` 26 848 → 26 844 (**−4 B**) |
| PRESETS: color de categoría en el tag de motor y badge de favorito | `ui_graph.c` | `graph (the pages)` 120 022 → 120 042 (**+20 B**, 22 libres) |
| `voice_live` retirado en `lofi_amp`/`drum_amp`; `track_render` sin salto de cola | `voice.c`, `eng_lofi.c`, `eng_drum.c`, `core.h` | `engines` 30 582 → 30 602 (**+20 B**, 118 libres); golden restaurados |

Ningún cambio toca audio, presets, rangos, tablas de sonido ni almacenamiento. Los ahorros son de
código y lecturas; el único cambio visual es el de PRESETS (§3).

## 3. Mini mejora de UI — PRESETS

En `graph_browse()` (`firmware/src/ui_graph.c`), sin tablas nuevas ni estado/almacenamiento nuevo:

- El tag de 4 letras del motor usa el color de su categoría de fábrica con la rampa **existente**
  `heat_col(40 + cat*22)` (categoría vía `pcat_of`, ya usado por el filtro de PRESETS). Los presets de
  usuario, sin categoría de fábrica, conservan `T_DIM`. La fila seleccionada mantiene su texto `T_INK`
  sobre el bisel `T_THEME`.
- El favorito usa una estrella sobre **badge** `T_ACCENT` con tinta `T_SURF` (en la fila seleccionada
  conserva `T_INK` sobre `T_THEME`). El patrón y el punto `SOUND EDITED` no cambian.
- En la cabecera del popup se lee `pcat_of()` una sola vez para la etiqueta de categoría.

Los 12 colores/tokens salen de la paleta y de `heat_col`; no hay tabla por categoría ni bytes nuevos de
RAM/POOL/NOINIT. Baseline de píxeles rebasado desde el runner `ubuntu-24.04` (run `53123369624`,
commit del código dibujado `682ccfd4`; el cambio visual es idéntico en `2eee0382`):
**90 frames cambiados, 0 desaparecidos, 0 nuevos, 7 601 totales (1.2 %)**, `tests/ui_pixels.meta.json`
sellado y `tools/ui_baseline.py verify` verde.

## 4. Pruebas y compuertas

- **[ELF AC791N]** run `53126500974` sobre `2eee0382` (`target build`, `measure/phase06`): **success**;
  presupuestos, `margin_gate` 0 fallos, `FELUCCA_FLASH=0` y WASM verdes en el mismo run.
- **[HOST]** local (clang x86-64): `ui_test` → `ui: all passed`; `p0_stability_matrix_test` →
  `matrix: all passed` (hash `246aaa43de1494eb`, 12 000 bloques, pico 20 429, RMS 6 793, DC −2, 0 clips,
  12 voces). `mix_feedback_test` verde en el run de host del runner.
- **[CI HOST]** run `53123369624` sobre `682ccfd4`: `ui: all passed`, `mixfb: all passed`, P0 matrix
  normal y ASan/UBSan verdes (hash `246aaa43de1494eb`), **regress 329 golden renders: 0 cambiados,
  0 perdidos**; solo fallaron el baseline de píxeles (rebasado en §3) y el snapshot XIP del ELF
  intermedio (rebasado con el ELF final `2eee0382`, `.text` 577 500, XIP libre 3 910).
- **[FÍSICO] [NO MEDIDO]**: DMA/ISR reales, underruns, watchdog, latencia y cualquier prueba en la FM-1.
  No se flasheó ninguna unidad ni se tocó bootloader, particiones o recuperación.

## 5. Snapshot y release

- `tests/xip_snapshot.json`: actualizado desde el ELF final `2eee0382` (`.text` 577 500, `.data` 868,
  `.bss` 85 856, `.noinit` 11 840, `.pool` 308 020, `.ram_text` 3 732, XIP libre 3 910, `under_ideal`
  186 con motivo escrito; no se movieron pisos ni caps).
- `tests/ui_pixels.txt` y `tests/ui_pixels.meta.json`: rebasados desde el runner (run `53123369624`).
- Release patch **v3.7.3** en la línea 3.7.x: `FELUCCA_VERSION`, `README.md`, `CHANGELOG.md`,
  artefactos del release, sitio y tag se publican desde el mismo commit por el flujo `release package`
  → `tag and publish`. El paquete y el sitio se verifican con `make_release.py --check`,
  `coherence_check.py --release-set require` y `web/test_site.py`. La FM-1 física sigue **[NO MEDIDA]**.

## 6. Pendientes NO MEDIDOS

- Comportamiento físico de DMA/ISR, underruns, overruns y watchdog en la FM-1.
- Consumo eléctrico/estabilidad física con los cambios de firmware de v3.7.3.
- Cualquier verificación que requiera flashear la FM-1 del propietario: no se hizo.
