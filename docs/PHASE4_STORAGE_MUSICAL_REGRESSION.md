# FASE 4/6 — integridad de proyectos, storage A/B/C/D, audio y funciones musicales

Publicación: **no**. Esta fase no sube versión ni publica release (lo pidió el encargo). No hay cambio de
firmware en ella: el cambio es del test de cortes, y la release vigente sigue siendo v3.6.9.

Clase de la evidencia: `HOST` (x86-64, clang 23, este host). Nada de lo de abajo es una lectura de la
unidad ni un soak.

## 1. Almacenamiento: qué es A/B/C/D y cómo se protege

- Las cuatro secciones **A/B/C/D de la canción 1 son los cuatro slots de proyecto**: `OBJ_PROJECT0..3`,
  `0x97000 + slot * 2 * ST_SECTOR` (dos copias de 4 KiB por objeto). Las canciones 2..8 tienen cuatro
  objetos cada una (`OBJ_SONG1 + (song - 1) * 4 + sección`, desde `0xA0000`).
- `section_store(s)` (song_main.c:187) empaqueta primero en `proj_wire` y **sólo si el paquete entra**
  copia el slot y marca `live.dirty` con su bit: si no cabe, el slot anterior queda como estaba y avisa
  `SECTION FULL`. Ese orden es la primera protección.
- El commit a flash de cada objeto es de dos copias con registro de commit y CRC, y `st_load` valida el
  registro y el CRC antes de entregar: una copia a medio escribir no puede ganarle a la anterior.

## 2. El test de cortes, ampliado

`tests/storage_cut_test.c` ya recorría los 40 objetos (`OBJ_COUNT`) cortando la corriente en **cada
operación** de borrado y de programación de página (160 cortes). Ahora corta también **dentro** de la
página:

| qué se agregó | cómo | qué exige |
|---|---|---|
| corte parcial de una página | 1 byte, mitad, y todos menos uno, en cada programación | la copia anterior carga byte por byte; el objeto vuelve a guardar; nada fuera de sus dos sectores se movió |
| dos pérdidas seguidas | corte en el guardado, y corte otra vez mientras corre el guardado de recuperación | la copia anterior sigue intacta y el objeto vuelve a guardar |
| CRC / registro | cada carga del test valida el registro y el CRC del header | nunca se acepta un payload partido |

Resultado medido en este host:

```
every object: a cut at every erase/page program keeps the old copy, then saves again ok
objects: 40, cuts: 600
storage cut test passed
```

600 cortes sobre 40 objetos, ninguno pierde la copia anterior. La cantidad de secciones no se tocó y no se
borra nada para que el test pase.

## 3. Regresión de sonido y funciones musicales

Corridos en este host, todos verdes:

| función | test | qué comprueba |
|---|---|---|
| duración y corte de notas | `note_duration_test` | la duración real de una nota, sin alargar GATE |
| duración en el secuenciador | `seq_dur_test` | las duraciones de paso y de secuencia |
| timestamps, microtiming, acordes | `timing_fidelity_test` | llegada de tecla/MIDI con sello de tiempo, microtiming de 1/32 (los valores viejos de 1/16 leídos al mismo tiempo), acordes y pasajes rápidos sin pérdida, duplicado ni reordenamiento, reproducción en el paso y el micro dentro del bloque, ida y vuelta del proyecto |
| voice stealing | `voice_steal_test` | doce a la vez, saturación, robo repetido, releases largas (la cola inaudible primero), el bajo de un acorde, MONO/LEGATO/UNISON conservados, pedal de sustain, MIDI + ARP acotados, el robo en el lugar rampa en vez de saltar, todos los slots libres y cada corte contabilizado |
| integridad de storage | `storage_test` | cada byte de la escritura de un objeto cortado: la copia anterior sobrevive |
| integridad A/B/C/D y songs 2..8 | `storage_cut_test` | ver §2 |
| UI por píxeles | `ui_baseline_test` | 7 601 cuadros idénticos a la línea base (hoy verde aquí) |

En CI del mismo árbol ya corren además `audio_quality` (seis partes y doce voces contra
`tests/audio_quality.txt`), `stress_live_test` (cinco partes y el pool de doce voces durante 4 000 bloques),
`poly_*`, `semi`, `slicer`, `filtros` y los renders dorados de `tests/golden.txt`. **No se re-corrieron en
este host en esta fase**: `regress` necesita `sys/resource.h` y no compila en Windows. Queda dicho como
clase CI, no como medido aquí.

## 4. Timing musical: la cadena, y qué la prueba

`entrada física o MIDI → sello de tiempo → note-on/off → grabación → cola de eventos → scheduler → render →
envolvente → salida`.

El eslabón que se puede probar en host es el del sello de tiempo y la cola: `timing_fidelity_test` mete
notas con su llegada, verifica que no se pierdan, dupliquen ni reordenen, y que el microtiming de 1/32 se
lea igual que los valores viejos de 1/16. `note_duration_test` y `seq_dur_test` sostienen la duración real.
Lo que **no** está medido aquí: el jitter del camino físico (tecla a ISR) y el del UART MIDI en la unidad;
eso necesita hardware y un lazo.

Ninguna corrección de esta fase alarga GATE ni acorta notas: no hubo corrección de timing porque los cinco
tests de la cadena dan verde.

## 5. Performance y UI

- CPU de referencia del árbol (figura de **host**, no del AC791N): mínimo 286, media 1 056, máximo 1 574
  instrucciones por muestra sobre 69 presets, impreso por `tools/budget.py`.
- Ventanas del ELF de v3.6.9: XIP 3 342 B libres (piso 2 304), POOL 16 032, RAM 9 656, LOWBUF 5 928,
  NOINIT 44, RAMTEXT 1 160. Ningún módulo sobre su tope; `margin gate: 0 fallo(s)`.
- UI: la línea base de píxeles es la del corredor y hoy da verde aquí; los visualizadores DSP siguen siendo
  los reales (no se tocó ningún dibujo en esta fase, así que los 7 601 cuadros son la prueba de que no
  cambió nada visible).

No se corrió en esta fase el barrido de una/dos/cuatro/cinco pistas en target ni el escenario de doce voces
en el emulador: son trabajo de CI (`target build`, `emulator`) y no hubo cambio de firmware que los motivara.

## 6. Fallos pendientes de esta fase

Ninguno de los tests corridos falló. Lo que sigue abierto, y con su clase:

1. **Jitter físico de tecla y MIDI**: requiere unidad; no medido.
2. **Soak de storage en la unidad** (cortes reales de alimentación, no simulados): el modelo cubre 600
   cortes en host; el silicio no está probado.
3. **Barrido de pistas y voces en target** para este árbol: cubierto por CI, no re-corrido aquí.
4. Los cinco intentos previos de reducir residentes que fallaron por integridad **no se repitieron**: esta
   fase no movió ningún residente.

## 7. Tests que se corrieron en esta fase

`storage_cut_test` (ampliado, 40 objetos / 600 cortes), `storage_test`, `timing_fidelity_test`,
`voice_steal_test`, `note_duration_test`, `seq_dur_test`, `ui_baseline_test`, más los siete de la fase 3
(`irq_guard`, `irq_pairs`, `irq_priority`, `mc_busy`, `mc_wait_bound`, `audio_supervisor`, `ui_pixels`).
Todos verdes en host. `coherence_check.py` verde sobre el árbol.
