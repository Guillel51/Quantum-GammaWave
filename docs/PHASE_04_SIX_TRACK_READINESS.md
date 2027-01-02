# FASE 4/4 — SIX TRACK READINESS (2027-01-02)

Auditoría e integración completa de seis pistas en firmware, UI, secuenciador, proyectos, editor,
MIDI, Web Studio, emulador y documentación. **v3.7.10** (rama 3.7.x).

Clases de evidencia, sin mezclarlas: **HOST** (x86-64 mingw/`clang`, fuentes reales y
`tests/hostsim.c`), **AC791N** (enlazador pi32v2/ELF de CI, `target build`), **WASM/EMULADOR**
(`emulator.yml`/paquete de CI), **CI** (runs de GitHub Actions), **FÍSICO** (unidad FM-1; **NO
MEDIDO**: no hay unidad en este host). Una función no se marca testeada porque compile.

## 1. Arquitectura: auditoría de símbolos y límites

| símbolo / límite | estado en el árbol | sexta pista | evidencia |
|---|---|---|---|
| `NPART` / `NTRK` | `core.h`: `#ifndef NPART` → `#define NPART 6`; `NTRK = NPART`; `-DNPART=5` sigue siendo el perfil de medición | 6 por defecto; `INFO` publica `NTRK=6` | HOST `six_tracks_phase4_test` A, `six_parts_shipped_test.py`; build 6 en CI |
| `NVOICE` / `VPOOLN` | `NVOICE 12` voces compartidas; `VPOOLN = NVOICE + NPART` = 18; ventana de voces de 18 slots (sin +1 voz) | +1 slot de ventana y +1 arena de slot, no +1 voz | HOST: `NVOICE=12 NTRK=6 VPOOLN=18`, `vpool=1 872 B`, `slot_arena=1 656 B`; 18 y 24 notas densas conservan voz por parte |
| `trk[]` | `track_t trk[NTRK]`, 2 008 B/pista (`trk=12 048 B` con 6) | estado propio de T6 | HOST `sizeof` y test A/F/G; `six_parts_size_test.py` |
| `eng_arena[]` | unión de estado de motor `[NTRK]`, 1 200 B/pista (`7 200 B` con 6) | arena propia de T6; cambio de motor en T6 no corta a nadie | HOST test A/E/F; `six_parts_ready_test` C |
| `slot_arena[]` | `[NTRK]`, 92 B agregados por la sexta parte; total reportado 1 656 B en la ventana | recurso propio de T6 | HOST `sizeof`; test A |
| `snd_ref[]` / `xp_more[]` / `ms_more[]` | dimensionados por `NTRK`/`VPOOLN`; sin constantes 4/5 como límite | T6 referenciable y liberable por nota-off | HOST test A/C/D; revisión de `seq.c`, `voice.c`, `midi_control.c` |
| `vpart_taken[]` / `vpart_denied[]` | `[NTRK]`, 6 entradas | contadores propios de la parte 6 | HOST test A (`sizeof`/entradas=6) y test E |
| máscara de partes | `core.h`/`fx.c`: `(1u << NPART) - 1` = `0x3F`; `MC_PM` no choca con `MC_FX` | bit 5 = T6 | HOST `mc_six6_test`, `six_parts_phase4_test`; `_Static_assert(NPART <= 6)` |
| bucles y tablas | recorridos por `NTRK`/`NPART` en secuenciador, mezcla, MIDI, automatización, UI y persistencia; los `4`/`5` restantes son formatos antiguos (`PROJ_LT 4`), el perfil `-DNPART=5` o textos históricos | sin bucle fijo a 5 en rutas activas | auditoría global + `six_parts_shipped_test.py` (guardas 6 y perfil 5) |
| inicialización de T6 | `TRK_DEF[5]` = `{ENGI_WHEEL, 0, 0}` bajo `#if NPART >= 6`: motor WHEEL, preset 0, LEVEL por defecto | **no** arranca como ANALOG; T4 DRUM, T5 PHASE, T6 WHEEL | HOST test A; `six_parts_shipped_test.py` |
| selección / persistencia / carga | `song.sel` 0..`NTRK-1`; `PROJECT` empaqueta `NTRK` pistas; formatos viejos rellenan T6 con `proj_new_tracks` | T6 se guarda, restaura y carga con motor/preset/params/pasos/motion | HOST test F y G; `project_test -DNPART=6`; fixture FUNC de 5 pistas |
| DRUM-X | motor DRUM por pista, kit compartido, lanes propias; sin índices fijos a 3/5 | T6 puede ser DRUM-X; no se corrompen lanes ni voces | HOST test E (dos combos con DRUM-X); `drumx_*`/fases 2/3 |

No se movieron caps, pisos, reservas, umbrales, `--allow-growth`, presets, motores, FX ni las 12
voces. La arquitectura no tiene ningún límite activo de cinco restante; el perfil de cinco partes se
conserva para medición.

## 2. Auditoría de UI (240 × 240)

Se revisaron `ui.c`, `ui_homeviews.c`, `ui_being.c`, `ui_input.c`, `ui_layer.c`, `ui_graph.c`,
`ui_dx.c`, `ui_tools.c`, `ui_mixer.c`/módulos de mezcla, `ui_seq.c`, `ui_edit.c`, `icons.c`,
`menu_items.c`, `params.c`, `song_main.c`, `seq.c` y búsqueda global de textos «five tracks / 5
pistas / CH1-4». Comentarios activos corregidos a seis; los textos históricos de versiones antiguas
se conservan.

| sección | estado seis pistas | TESTEADO (HOST salvo nota) | MEDIDO / PENDIENTE |
|---|---|---|---|
| HOME MAIN (`HOME1`) | selector T1–T6 con ingot por pista, código de pista `1..6` + 2 letras de motor, pulso de selección, rail accent de solo, mute atenuado/barra 0; sin trabajo ISR; ANIM OFF congela el pulso | `six_tracks_phase4_test` B: T6 seleccionado muestra `6WH` (WHEEL), pulso animado, rail de solo, congelado con ANIM OFF | píxeles HOST verificados en regiones; barrido visual del runner pendiente de baseline |
| HOME VISUALS | visualizador orbital no cuenta pistas; sin indicadores de cinco | auditoría estática + render HOST general | sin medición específica de seis; píxeles del runner pendientes |
| HOME OVERVIEW | seis filas T1–T6 con paso de 17 px (`HV_OVERVIEW_ROW_PITCH`, 22 px en perfil de 5); T6 en cuerpo (y 185..190), no en el pie (210..215) | `six_tracks_phase4_test` B: T6 dentro del cuerpo | píxeles HOST; runner pendiente |
| HOME MIX | seis canales/valores por pista; selección y mute/solo por `NTRK` | auditoría estática; selección de pista T6 en test G | píxeles específicos pendientes de runner |
| HOME PERFORM | parámetros en vivo de la pista seleccionada; acceso a T6 | auditoría estática; selección T6 en test G | runner pendiente |
| MIXER | seis columnas de 38 px (termina en 236/240), nivel/mute/solo/selección por pista; `T6_W` bajo `#if NPART >= 6` | `six_tracks_phase4_test` B: cada LEVEL ilumina su propia fila entre las seis; `mix_sum_test -DNPART=6` | píxeles HOST de filas; barrido de 6 del runner pendiente |
| EDIT | selección T1–T6, motor/preset por pista, páginas y memoria de página por familia | `six_tracks_phase4_test` G: cambios de página, selección T6 y memoria de página válidos en las seis | runner pendiente |
| SEQUENCER | seis pistas, pasos, playheads, mutes, longitudes, automatización, locks, grabación y selección por `NTRK` | `six_tracks_phase4_test` D (lock y automatización en T6 sin tocar T5), F; `six_parts_ready_test` D/E (secuencia y grabación en T6) | runner pendiente |
| GLO | globales sin límite de cinco; longitud/enlace por `NTRK` | auditoría estática y compilación 6 | runner pendiente |
| SYSTEM | menú TRACKS 4 ECO / 5 BAL / 6 FULL; información de sistema con `NTRK` real | `six_parts_shipped_test.py`; auditoría estática | runner pendiente |
| MIDI | rutas CH1–6 → T1–T6, canales 7–16 ignorados en modo CH, ROUT SEL al seleccionado, learn/CC/reloj por pista | `six_tracks_phase4_test` C (note-on/off en las seis, canal 10 con ROUT SEL sobre T6); `six_parts_ready_test` A | sin unidad física; runner pendiente |
| FX | sends y rack por pista; bus compartido recibe T6 sin ring extra | `six_tracks_phase4_test` E; `six_parts_ready_test` F | HOST; físico no medido |
| PERFORMANCE | controles en vivo de la pista seleccionada; acceso T6 | auditoría estática + test G | runner pendiente |
| PRESETS | carga/guardado por pista seleccionada; T6 con su motor/preset | test F/G; `project_test`/`preset` HOST | runner pendiente |
| SAVE / LOAD | guardado/carga de proyecto de seis pistas | test F (ida y vuelta con T6 intacta) | runner pendiente |
| PROJECT | 4 slots, FUNC 3 840 B con NTRK=6; nombres/hash/checksum | `project_test -DNPART=6`: FUNC seis, FUNC 5→6, daño/fuzz, SECTION FULL | HOST; físico no medido |
| ABOUT | versión `v3.7.10` y textos de seis; sin «five tracks» | auditoría global + tests de versión HOST | runner pendiente |
| MONITOR | voces activas/libres/pico, carga por pista y estado DRUM-X por `NTRK` | auditoría estática; fase 3 HOST | runner pendiente |

Textos públicos actualizados a seis pistas: portal (`web/site/index.html`), paquete
(`web/index_pkg.html`), `README.md`, `web/EDITOR_PROTOCOL.md`, `web/editor.html` (comentario),
comentarios activos de firmware. No quedan referencias UI incorrectas a cinco pistas; «five orbits
and five worlds» del visualizador y los formatos históricos no son conteos de pistas.

## 3. Diseño de la sexta pista

- Identidad: T1..T6 con el código de pista y las dos primeras letras del motor en el ingot de HOME1
  (`1AN`, `2FM`, `3PH`, `4DR`, `5WH`, `6WH`, etc.); color/acento actual de Quantum sin paleta nueva.
- Selección: pulso de relleno del ingot seleccionado usando `ui.frame` (sin ISR); ANIM OFF lo
  congela; rail accent sobre el ingot en solo; mute atenuado con barra 0.
- Estado: motor/preset/nivel/mute/solo/carga salen de `trk[k]` y `NTRK`; sin dibujo adicional en ISR
  ni bloqueo de audio.

## 4. Proyectos y compatibilidad

- `project.c`: `PROJ_MAGIC 0x46554E43` («FUNC»), registro empaquetado fijo de 3 840 B; `b[66] =
  P_COUNT`, `b[67] = NTRK`; guarda `NTRK` pistas con pasos empaquetados, cadena, motion, bloques
  DRUM-X y patch FM6. Checksum FNV-1a y validación de rangos.
- Proyectos nuevos: guardan las seis pistas (probado ida y vuelta en test F).
- Proyectos antiguos: FUN1..FUNB siguen cargando; `proj_new_tracks(q, PROJ_LT)` inicializa las
  pistas que faltan con su sonido de arranque sin reinterpretar el formato; un FUNC de cinco pistas
  (`tests/fixtures/func5_project.bin`, 3 840 B, `b[67]=5`) carga T1..T5 intactas y T6 con
  WHEEL/preset 0/params por defecto/init patch/sin pasos ni motion. 20 000 secciones dañadas con
  hash correcto se rechazan o cargan válidas sin leer fuera.
- Límites: seis pistas llenas que no caben devuelven SECTION FULL, no se empaquetan; tamaño del
  registro sin cambio (3 840 B).
- Presets de usuario, favoritos, chain, backup/restauración usan el mismo registro/NTRK; el backup
  del editor transporta los 3 840 B sin reinterpretarlos.

## 5. Secuenciador, MIDI y automatización

- Canales 1..6 → pistas 1..6; 7..16 ignorados en `CH1-6`; `ROUT SEL` dirige cualquier canal a la
  pista seleccionada (T6 probada con canal 10; al volver a CH1-6 se libera).
- `note-on`/`note-off` por parte con estado y voces propios; 24 notas densas (4 por parte) mantienen
  la pool ≤ 12 y al menos una voz por parte.
- Automatización y locks: 64 registros compartidos con índice de pista hasta 6; un lock y un evento
  en T6 suenan en sus pasos dos pasadas y no tocan el REV propio de T5; `MOTION`/grabación de T6 no
  escriben en otra pista.
- Grabación armada solo en T6 escribe solo T6 (fase 3 HOST).

## 6. Web Studio, protocolo, emulador

- `web/editor.html`: `NTRK=6`; `TRACK`/`TRACK_MIX`/`TRACK_STEP`/`STEP_GET/STEP_SET` aceptan índice 6;
  tests web cubren selección T5/T6, paso y mezcla, y T6 después de cargar proyecto. Clientes
  anteriores siguen funcionando porque `INFO` publica `NTRK` y el editor antiguo no pide lo que no
  conoce.
- `web/EDITOR_PROTOCOL.md`: NTRK=6, proyectos FUNC de seis pistas, cadenas/motion/locks de seis,
  MIDI CH1–6; layouts FUN7.. históricos conservados.
- Backup: objetos de proyecto de 3 840 B; `PUT` acepta los tamaños antiguos; validación de CRC y
  tamaño intacta.
- Emulador/WASM: se construye desde el mismo commit en CI (`target build`, `release package`,
  `emulator.yml`); no hay emsdk local en este host → compilación/medición WASM **PENDIENTE de CI**.
  No se editó ningún artefacto generado a mano.

## 7. Pruebas de seis pistas

- `tests/six_tracks_phase4_test.c` (nuevo, build `-DNPART=6`): A) layout/memoria/defaults de T6;
  B) UI OVERVIEW, MIXER y HOME1 T1–T6; C) MIDI CH1–6 y ROUT SEL; D) automatización/locks T6; E) dos
  combos de seis motores con DRUM-X + todos los diez motores visibles, audio de 600 bloques y 24
  notas densas; F) guardado/carga de seis pistas; G) páginas y selección.
- `tests/project_test.c -DNPART=6`: formatos, FUNC seis, fixture FUNC 5→6, 20 000 secciones
  dañadas, hash, SECTION FULL, matriz.
- `web/test_web.mjs`, `web/test_mid.mjs`, `web/test_site.py`, `tests/six_parts_shipped_test.py`:
  verdes en HOST.
- Regresiones existentes de fases 1–3 (`six_parts_ready_test`, `mc_six6_test`,
  `six_parts_size_test.py`, tests de DRUM-X, mezcla y proyectos) siguen formando parte de
  `tests/run_tests.sh`.

### 7.1 Mediciones HOST (x86-64, este árbol)

Memoria (`six_tracks_phase4_test` A): `NVOICE=12 NTRK=6 VPOOLN=18`; `trk=12 048 B (2 008 B/pista)`;
`vpool=1 872 B`; `eng_arena=7 200 B`; `slot_arena=1 656 B`; `project_t=9 644 B`;
`project_store=3 840 B`; `motion_store=260 B`.

Audio y CPU HOST (600 bloques = 0.44 s de audio, `clock()`, no es tiempo real AC791N):

| combo | motores | wall HOST | % tiempo real HOST | peak | mayor salto | NaN | clips | partes oídas | pool máx |
|---|---|---:|---:|---:|---:|---:|---:|---|---:|
| 1 | DRUM-X + ANALOG, FM6, PHASE, LOFI, FORMANT | 26–34 ms | 6–8 % | 17 965 | 16 967 | 0 | 0 | `0x3F` | ≤ 12 |
| 2 | DRUM-X + WHEEL, WAVETABLE, ADDITIVE, NOISE, PHASE | 112–153 ms | 26–35 % | 18 491 | 16 061 | 0 | 0 | `0x3F` | ≤ 12 |

Dos pasadas del test dan los rangos (34.0 ms / 7.81 % y 118.0 ms / 27.10 % en la última corrida
local). Las seis partes suenan simultáneamente, sin NaN, sin clip y con DRUM-X válido. La CPU HOST
no es la CPU AC791N: no se extrapola a tiempo real de la unidad.

### 7.2 Medición AC791N / XIP / RAM / LOWBUF / POOL / RAMTEXT

Referencia v3.7.9 (CI): imagen 576 916 B, XIP libre 7 390 B, RAM libre 6 956 B, LOWBUF 29 524,
POOL 308 020, NOINIT 11 840, RAMTEXT 3 900, reach 10 864, margin gate 0 fallos; baseline de seis
`tests/margin_baseline_npart6.json` (XIP 6 810 / RAM 6 828 / LOWBUF 3 244 libres, POOL 12 492
libres, NOINIT 3 856 libres, RAMTEXT 1 076 libres, todos sobre sus pisos). Caps de módulos: `ui`
133 376, `graph` 120 064, `graph+seq` 71 680, `engines` 30 720, `fx+slicer` 26 880, `storage+ota`
20 224, `voice+mod` 17 664, `usb` 4 352, `libc` 512.

v3.7.10: el `target build` de CI sobre el commit de código mide la imagen real con seis por defecto
y el gate de márgenes; el resultado y el margen final se registran en `CHANGELOG.md` y en el
`target build` del commit de release. **PENDIENTE de CI al redactar esta sección.** Ningún tope se
movió para hacerla entrar. Toda evidencia de audio/tiempo real en FM-1 física es **NO MEDIDA**.

## 8. Criterio de aceptación — matriz IMPLEMENTADO / TESTEADO / MEDIDO / PENDIENTE

| criterio | IMPLEMENTADO | TESTEADO | MEDIDO | PENDIENTE |
|---|---|---|---|---|
| Sin referencias UI incorrectas a cinco pistas | sí (portal, paquete, README, protocolo, comentarios) | sí, búsqueda global + `six_parts_shipped_test.py` | búsqueda HOST | barrido visual de todas las pantallas (runner) |
| Arrays, arenas, ventana y máscaras a seis | sí | sí, HOST A/E + `six_parts_size_test` | sí, `sizeof` HOST | — |
| Sexta parte inicializada correctamente | sí, WHEEL/preset 0 vía `TRK_DEF[5]` | sí, HOST A | sí, HOST | — |
| Proyectos antiguos compatibles | sí, FUNC 5→6 y FUN1..FUNB | sí, `project_test -DNPART=6` con fixture | HOST 3 840 B, 20 000 dañados | físico |
| Proyectos nuevos guardan seis | sí, FUNC NTRK=6 | sí, test F + `project_test` | HOST 3 840 B | físico |
| MIDI y automatización por T6 | sí, CH1–6 / ROUT SEL / locks | sí, HOST C/D + fase 3 | HOST | unidad FM-1 |
| DRUM-X sin corrupción con seis | sí, lanes por voz | sí, HOST E + tests DRUM-X | HOST | unidad FM-1 |
| Seis pistas suenan simultáneamente | sí | sí, HOST E (dos combos) | HOST: `0x3F`, 600 bloques | AC791N/RT y físico |
| DRUM-X + diez motores en combinaciones | sí | sí, HOST E1/E2 | HOST | físico |
| Margen preventivo de recursos | sin tocar caps/pisos | sí, tests de recursos | v3.7.9 CI; v3.7.10 en CI | confirmación CI v3.7.10 |
| Audio y timing | sí | sí, HOST (audio, NaN, clip, salto, CPU wall) | HOST solamente | timing AC791N y físico NO MEDIDO |
| UI T1–T6 (selección, motor, solo/mute, animación) | sí | sí, HOST B (OVERVIEW/MIXER/HOME1) | píxeles HOST; baseline runner | revisión visual runner/FM-1 |
| Web Studio/protocolo/backup | sí | sí, `test_web`, `test_mid`, `test_site` | HOST | WASM/emulador CI |
| Emulador/WASM/paquete/manifiesto/checksums | sí (fuentes; generados por CI) | — | — | CI `target build`/`release package` |
| Release 3.7.10 y sincronización | sí (fuente y doc) | procedural CI | — | `tag and publish`, `coherence_check`, `site_check`, `release_due`, `versions.json` |

## 9. Release y sincronización

v3.7.10 en `firmware/src/felucca.c`, `README.md`, `CHANGELOG.md`, este documento y textos web. El
paquete, manifiesto, checksums, portal, descargas, installer, emulador, WASM, Web Studio y Firmware
Hub se regeneran desde este mismo commit en `release package`/`tag and publish`; no se editan a
mano. La release solo se publica si pasan `host tests`, `UI pixels` (baseline del runner si el
dibujo cambió), `target build` con márgenes, `coherence_check --release-set require`,
`site_check`, `release_due --strict` y la aprobación de release 3.x ya existente en el repositorio.
