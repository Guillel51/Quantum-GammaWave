<!-- SUPERSEDED: v3.7.8 publicó seis partes por defecto (tests/six_parts_shipped_test.py). Estado actual y
     auditoría de la Fase 4/4 en docs/PHASE_04_SIX_TRACK_READINESS.md. Este documento queda como historia. -->
# SIX PARTS READINESS — preparación para volver a seis pistas (2026-12-30)

**Decisión: seis partes NO se habilitan.** La imagen que se publica sigue siendo de **cinco partes**
(`NPART` = 5; `build.sh` no pasa cuenta de partes y `tools/build.py` solo usa `-DNPART` si
`FELUCCA_NPART` lo pide). La arquitectura soporta la sexta en HOST y compila con `-DNPART=6`, pero el
enlazador de destino la rechaza por **XIP**: 2 050 B de sobrepaso en el árbol de v3.6.20. No se movió
ningún tope, presupuesto ni baseline.

Clases de evidencia usadas (no se mezclan): **HOST** (x86-64, fuentes reales), **AC791N** (enlazador
pi32v2 y ELF de CI), **CI** (runs de GitHub Actions). **Unidad FM-1: no medida** (no hay unidad en este
host).

## 1. Estado actual (inventario)

| componente | estado en el árbol | sexta parte | límite que queda |
|---|---|---|---|
| `NPART` / `NTRK` | `core.h`: `#ifndef NPART` / `#define NPART 5`; `NTRK = NPART` | `-DNPART=6` por build flag; `target.yml` acepta `npart=6` | producción en 5; `six_parts_quarantine_test.py` vigila el defecto |
| `MC_PM` / máscara de partes | `fx.c`: `(1u << NPART) - 1`, `_Static_assert(NPART <= 6)` | `0x3F`, sin choque con `MC_FX` ni con el conteo de muestras | HOST probado en 5 y 6 |
| tracks / secuenciador | `track_t trk[NTRK]`, tablas `[NTRK]`, grabación `song.rec` por bit | séptima estructura no existe; la sexta entra por `NTRK` | HOST: secuencia y grabación en la sexta probadas |
| mixer | `mix_part_m` / `mix_part_m0`, reparto `mc_split` por `NPART`, `MC_PM` hasta la sexta | 6 columnas en el reparto; el MIXER usa `T6_W` de 38 px (`#if NPART >= 6`) | HOST `mix_sum_test -DNPART=6`; píxeles de 6 sin barrido |
| routing / MIDI | canal 1..6 → pista; Learn/CC/mapa por pista `[NTRK]` | canal 6 llega a la parte 6 | HOST `six_parts_ready_test` A; sin prueba de unidad |
| voice pool | 12 voces compartidas (`NVOICE` 12); `VPOOLN = NVOICE + NPART` (17 → 18); sin voces por parte | +1 slot de ventana y +1 arena de slot, no +1 voz | HOST: 18 notas pedidas dejan 7 gated, todas las partes conservan una |
| DRUM | motor DRUM por pista; kit compartido; `drums/drum_gm_kit` | la sexta puede ser DRUM (la prueba A usa DRUM en la parte 6) | sin medición de audio de unidad |
| FX / sends | buses compartidos `fx_run`; COMB con 3 rings perezosos compartidos (`COMB_RINGS 3`) | una parte más en los sends no pide ring ni buffer extra | HOST: send de reverb en la sexta cambia el render y queda finito |
| project storage | registro empaquetado fijo de **3 840 B** por slot (4 slots en `.noinit`); `NTRK` y `parts` viajan en el registro; formatos viejos FUN1..FUN8 se convierten al cargar | el registro no crece por la sexta; un registro de 5 pistas carga en build de 6 y la sexta toma su sonido de arranque (`proj_new_tracks`) | HOST: `project_test -DNPART=6` y round-trip de 6 en `six_parts_ready_test` G |
| scratch del proyecto | `proj_scratch` en LOWBUF; `QG_SCRATCH_BYTES` 8 140 con 5, 9 676 con `NPART > 5` | +1 536 B de LOWBUF solo en build de 6 | LOWBUF de 6 cabe (tabla §3) |
| UI | páginas por pista; MIXER a 38 px con 6 (termina en 236 de 240 px) | entra geométricamente | sin barrido de píxeles de 6; `ui_test` tiene una aserción fija de 5 |
| emulador / paquete | `emulator.yml` y `build.sh` construyen sin `FELUCCA_NPART` | un WASM/paquete de 6 solo sería de medición | no medido (no hay emsdk local) |
| `TRK_DEF` | lista las cinco partes de arranque (`engines.c`) | la sexta arranca en motor 0, preset 0 | decisión de producto pendiente |

Resumen: **el código de tiempo de ejecución soporta seis** (máscaras, arrays, pool, mezcla, MIDI,
secuencia, proyecto y persistencia). Lo que falta es **espacio de código XIP**, la decisión de arranque
de la sexta y toda la validación que no es HOST.

## 2. El intento anterior y la medición actual

- Fase 11/12 (`2bff20ec`, 2026-12-29) dejó la arquitectura y las pruebas, con un enlace de seis que
  falló por `1574 B` (run `52303471206`, commit `38aa95dd`) y luego `1714 B` (run `52629449373`, commit
  `86e0bd0a`) de XIP.
- **Medición de hoy [CI]**: `workflow_dispatch` de `target.yml` con `npart=6` sobre `337737c0`
  (run **`52747006491`**, job AC791N `163254167855`, log con `FELUCCA_NPART: 6`):

```
ld: build/felucca.elf section `.ram_text' will not fit in region `XIP'
ld: region `XIP' overflowed by 2050 bytes
```

No se repitió el cambio de seis en la imagen de producción: el build que se publica sigue siendo el de
cinco partes (`581 540 B` de 584 306 B, 2 766 B libres, en el `target build` de `52738926128`).

### 2.1 Delta de XIP actual [AC791N, CI]

| medida | 5 partes | 6 partes |
|---|---|---|
| imagen / XIP | 581 540 B | 581 540 + **4 816 B** = 586 356 B (el `ld` la rechaza por **2 050 B** sobre la ventana) |
| libre en la ventana (584 306 B) | **2 766 B** | −2 050 B |
| piso preventivo del gate | 2 304 B | 2 304 B |
| margen utilizable | 462 B | **faltan 4 354 B** para entrar con el piso (2 050 de sobrepaso + 2 304 de piso) |

El delta real de la sexta parte hoy es **4 816 B** (creció desde 4 460 B medidos el 29/12: la imagen
de cinco también creció y el árbol de v3.6.20 añadió código compartido). La fase no toca topes ni
baselines para hacerla entrar.

## 3. Coste de memoria (HOST `sizeof` + proyección AC791N)

### 3.1 Coste medido de una parte [HOST, `six_parts_size`]

`tests/six_parts_size.c` compilado con `-DNPART=5` y `-DNPART=6`; `six_parts_size_test.py` exige los
mismos valores (regresión detectada si una nueva estructura por parte no se declara):

| arreglo | bytes de la sexta parte | ventana |
|---|---:|---|
| `trk[]` (`track_t`: parámetros, 64 pasos, matriz, estado de secuencia) | 2 008 | RAM |
| `eng_arena[]` (unión de estado del motor, 1 200 B) | 1 200 | RAM |
| `motion_base[][]` | 254 | RAM fría |
| `fm6_patch[][]` | 156 | LOWBUF |
| `fm6_own[][]` | 128 | RAM |
| `mo_out[][]` | 128 | RAM |
| `vpool[]` (un slot más: `VPOOLN` 17 → 18) | 104 | POOL |
| `slot_arena[]` | 92 | POOL |
| `drw_t[]` / `ad_t[]` / `fm6_lfo[]` | 96 / 36 / 24 | RAM |
| `fl_cnt[][]` | 64 | RAM |
| resto (33 arreglos) | 152 | RAM |
| **total medido** | **4 462 B** | 3 950 RAM + 200 POOL + 156 LOWBUF + 156 RAM fría |

Fuera de `hostsim.c` hay ~100–150 B más por fuentes de UI/FX/fugue/MIDI, y el scratch del proyecto suma
1 536 B de LOWBUF. La cifra de 4 462 B es la medida; la proyección de ventanas es la de §3.2.

### 3.2 Ventanas del AC791N de cinco partes y proyección a seis [CI + HOST]

Base de cinco partes: `target build` de `c2aa93f2` (run `52738926128`): RAM 88 648/98 304, POOL
315 488/327 680, LOWBUF 26 840/32 768, NOINIT 11 812/15 696, RAMTEXT 3 904/5 008, XIP 581 540/584 306.

| ventana | 5 partes usado / total | libre 5 | piso | proyección 6 | libre 6 / margen sobre piso | ¿entra? |
|---|---:|---:|---:|---:|---:|---|
| RAM `.data+.bss` | 88 648 / 98 304 | 9 656 | 4 096 | 88 648 + 4 106 + ~150 = **92 904** | 5 400 / **+1 304** | sí (proyección) |
| POOL (incluye stacks core 1) | 315 488 / 327 680 | 12 192 | 8 192 | **315 688** | 11 992 / **+3 800** | sí |
| LOWBUF | 26 840 / 32 768 | 5 928 | 1 024 | **28 376** | 4 392 / **+3 368** | sí |
| NOINIT | 11 812 / 15 696 | 3 884 | — | sin cambio | 3 884 | sí |
| RAMTEXT | 3 904 / 5 008 | 1 104 | — | sin cambio | 1 104 | sí |
| **XIP** | **581 540 / 584 306** | **2 766** | **2 304** | **584 356** | **−2 050** | **NO (ld)** |

Stacks: el stack de core 1 son 7 188 B dentro de POOL y no crece por partes; el stack de core 0 y los
picos de uso **no se midieron en la unidad** (`[NO MEDIDO]`).

## 4. Arquitectura de seis partes (lo que ya está resuelto y lo que no)

Ya es compartido y no se duplica:

- **Pool global de 12 voces**: ninguna parte tiene voces propias; la sexta solo suma una ventana de
  pool (104 B) y una arena de slot (96 B). La asignación sigue siendo determinista, sin `malloc` en el
  ISR de audio.
- **Una arena por parte, no por motor**: `eng_arena[NTRK]` es una unión de 1 216 B.
- **Buses FX compartidos**: `fx_run` y los tres rings perezosos de COMB (`COMB_RINGS 3`); con más de
  tres partes en COMB la cuarta ya va seca con cinco, comportamiento existente y probado.
- **Persistencia sin estructura duplicada**: el registro empaquetado es de 3 840 B fijos (un sector de
  flash) para 5 y para 6; guarda `parts` y `NTRK` en su cabecera, empaqueta solo los campos no
  defectuosos y al cargar un registro con menos pistas rellena las faltantes con `proj_new_tracks`.
  Los formatos viejos (FUN1..FUN8, 4 pistas) se convierten igual en un build de 6.
- **Scratch solo cuando hay seis**: `QG_SCRATCH_BYTES` 8 140 con cinco (exacto) y 9 676 con
  `NPART > 5`; la rama está bajo `#if NPART > 5`.
- **UI**: el MIXER calcula `T6_W` 38 con `NPART >= 6` (236/240 px); el resto recorre `NPART`.

Lo que no está resuelto:

- **XIP**: faltan 4 354 B para el piso preventivo (o 2 050 B solo para enlazar). El área de la app está
  al tope en varias ventanas a la vez (`graph`, `fx + slicer`, XIP total); cualquier solución debe
  salir de código/constantes reales, no de un tope.
- **Arranque de la sexta**: `TRK_DEF` no define motor/preset de la parte 6; hoy arranca en motor 0,
  preset 0. Es una decisión de producto.
- **UI de seis sin barrido de píxeles**: `ui_pixels` corre con la imagen de cinco.
- **Emulador y paquete de seis**: no se construyen; el paquete de producción siempre es de cinco.

## 5. Cambios implementados en esta fase

Solo tests y documentación (no se tocó `firmware/src`, no hay bump ni release):

- `tests/six_parts_ready_test.c`:
  - **F**: send de reverb en la parte 6 (motor ANALOG) cambia el render y queda finito dentro de
    16 bits (hash seco `671AEA8B`, con send 100 `5D037843`).
  - **G**: un proyecto de seis partes (capturado en memoria con `project_t`) pasa `proj_pack` →
    `proj_import` conservando motor, preset, parámetros, pasos, matriz y parche FM6 de la pista 6, sin
    tocar las cinco inferiores, y el registro sigue midiendo **3 840 B**.
- `tests/run_tests.sh`:
  - `mix_sum_test` ahora se compila con `-DNPART=6`: la prueba recorre `scene(6)` y con el build de
    cinco leía `trk[5]` fuera de límites. Sigue afirmando la mezcla de seis pistas.
  - Nueva variante `project_test -DNPART=6` (`project6_test`) en la suite: formatos viejos FUN1..FUN8
    cargados en un build de seis, rechazo de archivos dañados y round-trip de matriz.
  - Descripción de `six_parts_ready_test` ampliada con F y G.
- `tests/six_parts_quarantine_test.py` sigue verde: `NPART` por defecto 5, `FELUCCA_NPART` solo 5/6,
  ramas de seis bajo guarda, `QG_SCRATCH_BYTES` de cinco en 8 140.

## 6. Pruebas

HOST x86-64, clang 23, fuentes de este árbol (corridas el 2026-12-30):

| prueba | compilación | resultado |
|---|---|---|
| `six_parts_ready_test` | `-DNPART=6` | **ok**: A MIDI a las seis (6 gated, pool ≤12, sin clic, 0 no finitos); B 18 notas → 7 gated y cada parte conserva voz; C cambio de motor en la 6 no corta las 5; D secuencia llega a las 6 (`0x00` restante de `0x3F`); E grabación armada en la 6 escribe solo la 6; F send FX de la 6; G persistencia de la 6 y registro de 3 840 B |
| `mc_six_test` | 5 y `-DNPART=6` | **ok**: `MC_PM 0x1F` / `0x3F`, sin solapamiento con `MC_FX` ni con 32 muestras |
| `mix_sum_test` | `-DNPART=6` | **ok**: 1..6 pistas en el campo de 16 bits, DC bajo 0.02, sin nota colgada, sin clic en cambio de preset bajo carga |
| `project_test` | 5 y `-DNPART=6` | **ok**: FUN1..FUN8, checksums, drums antiguos, matriz, store de 3 840 B; en 6 las pistas faltantes se rellenan |
| `six_parts_size_test` | 5 vs 6 | **ok**: sexta parte = 4 462 B en 53 arreglos (tabla §3.1) |
| `six_parts_quarantine_test.py` | — | **ok**: seis sigue en cuarentena, quinta es producción |
| `multitrack_out_test` | `-DNPART=6` | ok en la suite de CI (seis partes en seis motores, sin nota colgada) |
| `target build npart=6` | CI | **falla en enlace** por XIP (`52747006491`, −2 050 B) |

`[CI]` run `52751018465` (push de `92000cd9`): `host tests` **success** con estas pruebas en la suite
(`MIX SUM ... -DNPART=6`, `SIX PARTS READY` con F y G, `PROJECT FORMATS in a -DNPART=6 build`, `SIX PARTS
COST`, `six parts: quarantined`, golden 0 cambiados); `target build` `52751018537`, `release package`
`52751018759` y `coherence` `52751018558` verdes.

No medido o no ejecutado: peor bloque de CPU en AC791N, underruns, soak de seis en la unidad, pilas
en ejecución, barrido de píxeles de la UI de seis, WASM/paquete de seis, `target_budget.py` de seis
(no hay ELF de seis que enlace), ni nada físico (`[NO MEDIDO]`).

## 7. Riesgos

- **XIP**: el árbol de cinco ya está a 2 766 B libres (462 B sobre el piso). Meter seis sin liberar
  ~4,4 KiB rompe el enlace; bajar topes o el piso sería debilitar el gate y no se hace.
- **CPU/underruns**: `mc_split` reparte seis partes con el modelo de coste, pero no hay medición de
  duración del bloque en el AC791N ni de la unidad; seis en el peor caso podría acercarse al límite de
  725 µs por bloque. No se declara seguro.
- **Persistencia**: el formato empaquetado está probado en HOST; la compatibilidad 5↔6 depende de
  `parts`/`NTRK` y `proj_new_tracks`, y no se probó un ciclo real de flash con seis.
- **UI**: el MIXER de seis no se revisó en píxeles; `ui_test` con seis tiene una aserción fija de cinco.
- **Arranque**: la sexta parte no tiene sonido de fábrica definido en `TRK_DEF`.
- **Cobertura de audio**: `audio_quality` y `audio_stress` siguen siendo referencias de la imagen de
  cinco; no hay golden de seis.

## 8. Criterios que todavía impiden habilitar seis partes

| criterio | estado | evidencia |
|---|---|---|
| Margen real de XIP | **NO** | `ld` de `52747006491`: −2 050 B; faltan 4 354 B para el piso de 2 304 B |
| RAM con margen | sí (proyección) | 92 904 / 98 304 → 5 400 libres, +1 304 sobre piso (sin verificar en ELF de seis porque no enlaza) |
| POOL / LOWBUF | sí (proyección) | POOL +3 800 sobre piso; LOWBUF +3 368 sobre piso |
| Stacks | **no medido** | 7 188 B de core 1 en POOL, sin pico en unidad |
| CPU en peor caso | **no medido** | solo HOST funcional; sin µs del AC791N |
| Ausencia de underruns | **no medido** | sin unidad |
| Sin corrupción | parcial | pruebas HOST de seis verdes; sin soak/UBSan de seis en la suite completa |
| Estabilidad prolongada | **no** | soak de la matriz es de cinco |
| Compatibilidad de proyectos | sí en HOST | `project6_test`, round-trip G, formatos viejos; sin prueba de flash real |
| UI funcional | parcial | geometría 236/240 y navegación HOST; sin barrido de píxeles de seis |
| Tests verdes | HOST sí | §6; XIP de seis rojo por diseño de cuarentena |
| Validación física | **NO** | no hay FM-1 en este host |

Para abrir la sexta, primero una fase de **espacio de código** que libere al menos 4 354 B de XIP
(idealmente más, para no dejar la imagen de seis contra el piso), defina `TRK_DEF` de la sexta y
agregue la validación de CPU/soak/unidad. Hasta entonces la quinta parte sigue siendo la producción.

## 9. Actualización FASE 1/4 (2026-01-01, v3.7.4)

Medición nueva sobre el ELF de cinco partes `76fe4fb3` (run `target build` `53140710651`):
imagen **580 264 B** de 584 306 (XIP libre **4 042 B**, +132 B vs v3.7.3), reach **8 456 B**
(+136 B), RAM/POOL/LOWBUF/NOINIT/RAMTEXT sin cambio. Módulos: `graph (the pages)` 119 918
(−124), `voice + mod` 17 548 (−24), resto igual salvo atribución LTO; ningún cap/piso movido.

El enlace de seis con `npart=6` sobre el mismo commit (run **`53140063373`**, job AC791N
`164555604547`, `FELUCCA_NPART: 6`) falla ahora por:

```
ld: build/felucca.elf section `.data' will not fit in region `XIP'
ld: region `XIP' overflowed by 686 bytes
```

El sobrepaso baja de **886 B** a **686 B**; el delta proyectado de la sexta es **4 728 B** y
faltan **2 990 B** para enlazar con el piso de 2 304 B. La arquitectura de seis (formato `FUNC`,
pool compartida, `MC_PM`, proyecto de 3 840 B) no cambió y sigue en cuarentena: `NPART` por
defecto continúa en 5. Detalle de la fase en `docs/PHASE_01_RESOURCE_MARGIN.md`.

## 10. Seis pistas publicadas (v3.7.8, 2026-01-02)

La sexta pista deja de ser cuarentena: `NPART` por defecto es 6, `TRACKS` vuelve a tener 4 ECO / 5 BAL /
6 FULL (con `PREF_TRK6`), `TRK_DEF` arranca T6 en WHEEL y el reparto multicore usa la máscara de seis
(`MC_PM` 0x3F). El perfil de cinco sigue existiendo como `-DNPART=5` (y su baseline
`tests/margin_baseline.json` intacto); el baseline de márgenes de seis es
`tests/margin_baseline_npart6.json`. `tests/six_parts_shipped_test.py` verifica que el default no vuelva
a cinco. No se movió ningún cap, piso, reserva ni umbral.

Números del ELF AC791N de seis de v3.7.7 (commit `3fa1e6c2`, base de este cambio; el ELF de v3.7.8 lo
mide el `target build` del commit de release): XIP 577 496 usados / 6 810 libres; RAM 91 476 / 6 828
libres; LOWBUF 29 524 / 3 244 libres; POOL libre 12 492; NOINIT 11 840 usados / 3 856 libres; RAMTEXT
3 900 usados / 1 076 libres; `storage + ota` 20 070 / 20 224; `usb + midi` 4 010 / 4 352. El perfil de
cinco del mismo día mide 7 038 libres de XIP, 11 592 de RAM, 6 436 de LOWBUF.

Pendientes cerrados en este cambio:

- UI de seis: el MIXER de HOME usa paso 17 px con seis filas (T6 en y 130, fuera de la banda MASTER) y el
  bus del SLICER dibuja T1..T6 + FX (`NTRK + 1` chips; antes el bucle `NTRK + 2` dibujaba un chip "7"
  fuera de la pantalla). El barrido `ui_render` local queda con 0 hallazgos de lint en `home_mix`,
  `slicer` y `slbus`. Los píxeles de `home_mix` y del bus cambian y la baseline se adopta del runner.
- Persistencia: se quitó el scratch legacy de `project.c`; con `NPART` 6 los proyectos de seis entran
  directos, sin asignar de más.
- Estabilidad: los tests de seis y doce voces corren con el perfil publicado (`load`, `stress`,
  `poly_stress`, `poly_parts`, `voice_steal`, `voice_defer`, `poly_voices`, `project`, `mix_sum`,
  `multitrack_out`, `mc_six`, `soak` de 13 minutos con seis pistas y 0 over/NaN, `ui_test` completo).
  Clase: HOST x86-64. El soak y la CPU en la FM-1 física siguen **NO MEDIDOS** (no hay unidad en este
  host y no se flashea).

### 10.1 Medición v3.7.8 (commit `83de2c8f`, `target build` 53256362023)

ELF AC791N de seis partes: XIP 577 864 B de 584 306 (6 442 libres; v3.7.7 dejó 6 810, la sexta
pista y sus gestos cuestan 368 B), RAM `.data+.bss` 91 348 B de 98 304 (6 956 libres; +128 B
respecto de 6 828), LOWBUF 29 524 (3 244 libres), POOL 308 020 (12 492 libres), NOINIT 11 840
(3 856 libres), RAMTEXT 3 900 (1 076 libres). `margin gate`: 0 fallos, 0 ventanas justas, 0 trasvases.
`tests/xip_snapshot.json` se rehízo en el runner con el `.text` de 574 976 B; `tests/golden.txt`
rebasó 33 renders por la sexta pista; la referencia de `audio_quality` pasa a la mezcla real de
seis; `memory_layout_test` fija `qg_scratch` en 9 680 B y `tools/xip_audit.py` acepta el tamaño
hexadecimal que imprime GNU readelf.

Gestos nuevos: ACC+KNOB 1 en SEQ > STEP (primera página) ajusta `P_SLEN` con `seq_len_turn` y
`GLOB > LENGTH` lo replica en todas las pistas cuando está enlazado; ACC+PRESETS salta al motor
siguiente/anterior desde el HUD temporal y desde Save/PRESETS (`eng_step` + `select_engine`).

### 10.2 Medición v3.7.9 (commit `f7f4e8f8`, `target build` 53271963031)

XIP recuperado sin tocar topes ni pisos: `BASS_N_BLOB` (1 392 B) pasa al arena LZ4 compartido como
cuarto blob (663 B; se expande al generar el bajo y no ocupa RAM permanente) y `BASS_F_BLOB`
(438 B) se empaqueta a tres bits en 165 B con el mismo offset de carácter. Imagen AC791N de seis:
**576 916 B**, XIP libre **7 390 B** (v3.7.8 6 442; v3.7.7 6 810 → **+580 B** sobre v3.7.7).
`.text` 574 028 B (código 469 248 + constantes 104 780); reach 10 864 B (piso 8 192).
RAM `.data+.bss` 91 348 B (6 956 libres, +128 sobre v3.7.7), LOWBUF 29 524 (3 244), POOL 308 020
(12 492), NOINIT 11 840 (3 856), RAMTEXT 3 900 (1 076); `margin gate`: 0 fallos, 0 trasvases.
`tests/xip_snapshot.json` rehecho del ELF de `f7f4e8f8`; `xip_gate` verde; la compilación WASM
coincidió con el render nativo.
