# FASE ADICIONAL 1 — cinco pistas, memoria y carga (v2.42.1)

Base: `d21aaee3` (v2.42.0). Entrega: `FELUCCA_VERSION` = `v2.42.1`, firmware, tests, golden renders y este informe,
del mismo commit. Los números de tamaño son de una **build AC791N** (`./build.sh --release 2.42.1`): no son una
medida del FM-1 y no se presentan como tal.

## 1. Qué se cambió

`NPART` 6 → 5 (`firmware/src/core.h`); `NTRK` sigue a `NPART`. Qué se tocó:

| sitio | antes | ahora |
|---|---|---|
| `core.h` | `NPART 6`, seis mutes implícitos | `NPART 5`, `FX_KEY0 6u` |
| `ui.c` | `PREF_SIX`, `ui_trks` 0/1 → 4/5/6 | `PREF_TRK6` (legacy), 4/5 y nada más |
| `menu_items.c`, `params.c` | `TRACKS_N[3]`, `N_TRKS[3]` | `[2]`, `[2]`, `MI_TRACKS` con dos valores |
| `ui_input.c` | mensajes de 6 | `4 TRACKS: T5 ASLEEP` / `5 TRACKS: FULL` |
| `ui_graph.c` | `T6_W 38`, 6 columnas | `T6_W 46`, `T6_X(c) = 3 + 47c`, `track_colj` |
| `ui_layer.c` | mutes 1..6, grupos DRUM en 6..9 | mutes 1..5, grupos DRUM siguen en `FX_KEY0` 6..9 |
| `project.c` | `nt` 5..6 aceptado sin decodificar el 6 | `PROJ_LEGACY_T 6u`, sexta pista a scratch y descartada |
| `web/editor.html` | `NTRK 6`, «6 BAL» | `NTRK 5`, «5 BAL» |

Los mapas físicos que el usuario ya conoce no se mueven: los cinco accidentales de FX y las cuatro teclas negras de
los grupos de DRUM siguen en su posición. La tecla negra que sobra (la sexta de la fila de mutes) queda sin
asignar en vez de correr todo lo demás.

## 2. Lo que costaba la sexta pista (medido)

| | v2.42.0 | v2.42.1 | Δ |
|---|---|---|---|
| imagen | 579 228 B / 584 306 (5 078 libres) | 580 616 B / 584 306 (3 690 libres) | +1 388 B |
| RAM `.data+.bss` | 92 528 B (5 776 libres) | 89 492 B (8 812 libres) | **−3 036 B** |
| pool spare | 10 336 B | 11 360 B | +1 024 B |
| LOWBUF | 25 248 B de 32 768 | 25 248 B de 32 768 | 0 |
| XIP código | 461 232 B | 462 688 B | +1 456 B |
| XIP constantes | 113 200 B | 113 136 B | −64 B |

De dónde sale la RAM, por estructura (una parte menos en cada una):

- `track_t trk[NPART]` y lo que cuelga de cada pista en `core.h`;
- `comb_buf[NPART][COMB_LEN]` (el peine por parte de `voice.c`, en `.pool`);
- las arenas por parte del pool de voces (`VPOOLN` reparte entre partes);
- los espejos por pista de `fx.c` (`mp_seen`, `pf`), `midi_control.c` (`midi_bend_target`, `midi_owners`) y
  `motion.c` (`motion.rsv`);
- `chain.c`/`song_chain.c`: `sec_trk_t t[NTRK]` de la instantánea de sección.

El pool **sube** porque las ventanas de voz por parte reparten el mismo pool entre cinco en vez de entre seis: cada
parte tiene un poco más de sitio, y el spare global también.

El XIP sube por el código de compatibilidad, y se documenta en vez de esconderse: aceptar un FUNC de seis pistas,
parsear la sexta a un scratch y descartarla cuesta más bytes que ignorar el caso, y evita que un proyecto viejo
abra corrupto. Con 3 690 B libres en la ranura de la app, el margen se mantiene por encima de lo que la política
deja.

## 3. Compatibilidad

- Un FUNC de seis pistas (`nt == 6`) se decodifica entero; las pistas 1..5 cargan y la 6 se parsea a un
  `proj_trk_t` de scratch (`proj_drop_trk`, `proj_drop_fm6`) que no toca `trk[5]`. Probado en `tests/project_test`.
- El `TRACKS 6` guardado en preferencias se lee como cinco y el bit legacy (`PREF_TRK6`) se limpia al aplicarse.
- Los presets no llevan índice de pista: no se remapea nada.

## 4. Fallos reales encontrados y corregidos

1. `RWAVE_ORDER` (7 entradas) indexado con los 8 valores de LOFI WAVE → lectura fuera de rango. Ahora tiene 8.
2. La firma de mutes de `ui_layer.c` indexaba `trk[5]` con seis pistas: fuera de rango en cada comprobación de
   cambio. Ahora recorre `NTRK` por una función (`layer_mute_sig`).
3. `Proj_sl_migrate` dejaba el flag de la sexta vía del bus SLICER con el valor que hubiera en memoria. Ahora lo
   pone a 0 al migrar (la vía sigue en el layout del proyecto: moverla rompería los ficheros).

## 5. Audio bajo carga

`tests/audio_stress 8` (host x86-64, el peor caso que el test construye: cinco partes en motores distintos, diez
voces simultáneas, coro + delay + reverb + DIST, MIDI y cambios de preset bajo las notas):

    peak L 0.302 R 0.302 (0 frames past full scale)
    dc   L −0.0001 R −0.0001
    jump 0.151 en un sample, 0 pasos > 0.5
    nonfinite 0

Conclusión medida: **no hay recorte en el maestro** con las cinco partes sonando; quedan ~10 dB de margen. La
pérdida de pegada/«8 bits» que se reportaba con seis pistas venía de la suma: una parte más empuja el mix al
limitador del maestro (umbral `LIM_T 18000`, ataque ~0,1 ms), que hunde el mix entero en cada transitorio de
batería; el `CLIP` del maestro (saturación intencionada, drive ×1..×4) está a 0 por defecto y no participa. Al
quitar una parte la suma baja y el limitador trabaja más lejos del umbral. Lo que falta por medir es el aparato:
esta es una medida de host y así se declara.

No se ha bajado ningún volumen ni se ha tocado la resolución de las muestras para conseguir esto.

## 6. Tests que se corrieron

- `NO_PACKAGE=1 tests/run_tests.sh` completo (runners nativos, ASan/UBSan, lint, golden renders, `ui_pixels.py`,
  `ui_render --regions/--idle/--bands/--headers/--announce/--fxanim/--fxicons`).
- Convertidos de seis a cinco (no borrados): `poly_five_test`, `five_track_test`, `five_track_live_test`,
  `morph_five_test`; `ui_test`, `project_test`, `load_test`, `poly_parts_test`, `poly_phase2_test`,
  `voice_steal_test`, `audio_stress`, `ui_render.c`.
- `tests/five_live_golden.txt` regenerado con la escena de cinco pistas (3+2+3+1+1 = 10 voces).
- `tests/ui_pixels.txt` rebasado: 3 449 frames; el MIXER tiene cinco columnas y la portada dice v2.42.1.
- `tests/golden.txt` rebasado: 32 de 320 renders de audio cambian. Causa medida: `voice_boot` reparte el pool como
  `share = VDEAD / NPART`, 16/6 = 2 slots por parte con seis y 16/5 = 3 con cinco; el acorde de tres notas de cada
  render cabía en la ventana propia con cinco y con seis pedía prestado un slot, así que las notas caen en slots
  distintos y los motores con estado por slot (WHEEL, ADDTV, NOISE) arrancan de otro estado. Es más polifonía por
  parte, no menos: los health checks del test (pico, DC, saturación, voces libres, silencio final) pasan en los 320.

## 6.b La una fila roja de la suite

`tests/target_budget.py` marca `fm1_timer5_irq` en 1 389 (presupuesto 500). En `d21aaee3`, compilado en esta misma
máquina con el mismo toolchain, esa fila daba 500. No se ha rebasado el presupuesto. La función tiene las mismas
instrucciones (1 147 contra 1 151) y las mismas 65 llamadas que antes; lo que cambia es la dirección de la cabecera
del bucle de entrada MIDI, que pasa a cubrir 361 instrucciones de código recto que el compilador colocó entre la
cabecera y la rama de vuelta. El modelo mide spans por dirección: el número sube por colocación de bloques, no por
trabajo por iteración. Clase de la medida: estimación estática sobre el desensamblado del AC791N, no una medida del
FM-1. Pendiente: afinar el modelo (no contar el código que la rama de entrada salta) o reordenar el bloque.

## 7. Inventario

Existe y funciona: cinco pistas con 4/5 seleccionables en MENU > AUDIO, GLO > SYSTEM y el menú de pistas;
sequenciador, MIXER, MIDI, ARP, grabación, persistencia, asignación de voces y automatizaciones recorren `NTRK`;
proyectos FUNC de cinco y de seis pistas abren; el generador reparte roles entre cinco partes.

Se va, con motivo: el rol TEX (vivía en la sexta), el sexto mute de pista (la sexta tecla negra queda libre),
la sexta columna del MIXER en HOME.

Existe: el emulador WASM de esta versión (`sh web/emu/build.sh`, `emcc` 6.0.11 desde `$HOME/emsdk`), 1 385 673 B,
build `ffe482e95f93`; el sitio y el Firmware Hub se escriben desde el paquete con `tools/make_release.py --sync`.

Pendiente: la medición en la unidad física (no autorizada aquí: nunca se escribe el FM-1).
