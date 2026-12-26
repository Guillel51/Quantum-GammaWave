# FASE 5/6 — margen real: lo que queda, lo que se recuperó y lo que no existe

Fecha: 2026-12-26. Versión de trabajo: v3.5.81.
Clases: `[ELF]` el artefacto de CI `ac791n-*` del build de v3.5.80 (`af098f0e`), `[HOST]` tests de este equipo,
`[CI]` workflows, `[UNIT]` la unidad, conectada y sin canal de lectura.

## 1. Las cifras del ELF actual, no las históricas

Del ELF de `47a252e3` (v3.5.80), medido con `llvm-size`, `llvm-nm` y los gates del build:

| ventana | usado | tope / nota |
|---|---:|---|
| XIP de la app | 580 972 B | 584 306 B → **3 334 B libres** (piso 2 304, reserva 2 304, ideal 4 096) |
| `.text` | 578 240 B | |
| `.data + .bss` | 87 772 + 876 | 98 304 B de presupuesto |
| `.noinit` | 15 644 B | 15 696 → **52 B libres** (de ellos, `proj_slot` son 15 360) |
| `.lowbuf` | 26 840 B | 32 768 → 5 928 libres |
| pool spare | 16 032 B | ≥ 8 192 exigidos |
| `ui (the rest)` | 132 884 B | 132 890 (6 libres) |
| `graph (the pages)` | 117 002 B | 117 020 (18) |
| `graph + sequencer` | 66 746 B | 67 200 (454) |
| `core + unattributed` | 60 664 B | 60 700 (36) |
| `engines` | 28 268 B | 28 300 (32) |
| `voice + mod` | 15 380 B | 15 400 (20) |

Ninguno está fuera de presupuesto. Los tres que ahogan son XIP (3 334), `ui` (6) y NOINIT (52).

## 2. El barrido de deduplicación, medido

1. **Funciones idénticas** (bytes de instrucción idénticos, hasheados del `.dis`): 49 B en total, seis grupos de dos a
   cuatro copias. El compilador y las fases anteriores ya fusionaron lo grande.
2. **Funciones casi idénticas** (mismas instrucciones con otras constantes): 24 grupos, ninguno es una fusión segura
   sin cambiar el generador o el orden de includes que los hace posibles (`clamp`/`tune_clamp` viven en archivos que
   se incluyen en ese orden por otras razones).
3. **Tablas de 16 B repetidas** (`tools/dupdata.py --min 16`): 1 200 B, y todas dentro de los dos blobs empacados
   (`LZ4_TAB_BLOB`, `PRESET_BLOB`) en ventanas de 16 B; no son tablas, son secuencias de bytes del mismo stream.
4. **Empaquetado**: `tools/lz4_audit.py` ya demostró (2026-12-09, y la herramienta sigue en el árbol) que los bloques
   del blob están en su mínimo: 27 014 B in, 27 014 B out con tres encoders.
5. **Build**: `-Oz`, `-inline-threshold=1`, `-tail-dup-size=0`, `-ffunction-sections -fdata-sections` y
   `--gc-sections` ya están puestos. No queda una palanca de flags sin tocar límites.

## 3. Lo que se recuperó hoy (medido en el build, no estimado)

| cambio | qué era |
|---|---|
| `fm1_mc_ticks()` | leía el mismo registro que `fm1_ticks()` con cuerpo propio; ahora llama a la otra |
| motor silencioso | `phys_gone_*` y `fm4_gone_*` eran tres copias del mismo par vacío; ahora una en `core.h` |
| `N_RT` | `{"OFF","ON"}` escrito dos veces en `params.c`; ahora un `#define` a `N_ONOFF` |

**Medido en el ELF del `target build` de `2286b799`: 580 972 → 580 964 B, es decir 8 B, no los ~52 B que sumaban
las tres copias.** La predicción estaba mal y queda escrita como error, no como logro: el linker de pi32v2 ya
plegaba parte de esos cuerpos idénticos (la exploración los veía en el `.dis`, y aun así el enlazador los fusiona por
contenido) y los dos punteros de `N_RT` ya compartían los mismos literales. Los tres cambios se quedan porque quitan
la duplicación en la fuente y no cuestan nada; lo que **no** se ganó es margen: XIP sigue en 3 342 B libres.

## 4. Dónde está el margen que falta (y por qué no se tomó hoy)

- **XIP**: los dos candidatos grandes son estructurales, no de deduplicación: `fm1_main` (18 016 B) y
  `ui_input_frame` (19 730 B) son dos conmutadores monolíticos; partirlos no garantiza bytes y sí toca los caminos
  más calientes. Requiere perfilado en la unidad para no cambiar latencia a ciegas.
- **NOINIT (52 B)**: no es un olvido: 15 360 B son `proj_slot`, el espejo de los cuatro proyectos. Moverlo a `.bss`
  no entra (9 636 libres) y moverlo al pool pide reservarlo ahí, que es una decisión de mapa, no un recorte.
- **`ui` (6 B)**: el siguiente cambio que toque `ui.c` tendrá que liberar bytes en el mismo commit. Está anotado.

## 5. Audio y multipista

`[HOST]` `load_test`, `load_max_test`, `ui_test` completo, `project_test`, `wait_audit_test`, `render_flash_test` y
`crash_stability_test`: verdes después de los tres cambios. Son medidas de host x86: **no** son tiempos del AC791N y
este documento no las presenta como tales.

`[UNIT]`: **no hubo medición de bloque en la unidad**. Sin canal de lectura (FASE 2: `MI_00` en `usbaudio`, bind a
WinUSB pendiente de administrador, MIDI sin bytes) no se puede leer `audio_max_us`, `late`, ni el p99 del render, y no
se escribe la flash del propietario. Queda pendiente: p50/p95/p99/máximo, underruns y CPU por motor **desde la unidad**.

## 6. Pendiente que pasa a la fase 6

1. Confirmar `host tests` de este commit (el de `47a252e3` seguía en curso al cerrar).
2. Con WinUSB aprobado: leer `audio_max_us` / `late` / `cpu_q8` bajo la carga de cinco pistas, doce voces, FM6 y FX, y
   anotar p50/p95/p99 en `docs/`.
3. Recuperar margen de `ui` (6 B) en el próximo cambio que lo toque, y decidir con medida si `proj_slot` sale de
   NOINIT.
