# SIX PARTS READINESS — FASE 11/12 (2026-12-29)

**Decisión final: seis partes NO se habilitan.** La quinta sigue siendo la configuración de producción
(`NPART` = 5, `tools/build.py` pasa `-DNPART` sólo si `FELUCCA_NPART` lo pide). La arquitectura está preparada
y probada en HOST con `-DNPART=6`; el recurso que falta es **XIP**: el enlazador de destino rechaza la imagen
de seis partes de este árbol.

Clases de medición de este documento (no se mezclan):

| Clase | Qué es | Dónde se usó |
|---|---|---|
| HOST | x86-64, fuentes reales, `sizeof` y tests | coste por parte, las pruebas de §5 |
| AC791N estático | ELF / enlazador pi32v2 de CI | las ventanas de §2 y el enlace de seis partes |
| CI | `target build` de este commit | run 52629449373 (`FELUCCA_NPART=6`) y el build de 5 partes de 86e0bd0a |
| unidad | FM-1 física | **no hay FM-1**: nada de §6 que pida unidad se declara |

## 1. Estado actual (inventario, con la fuente que lo decide)

| pieza | qué hay hoy | qué pide la sexta parte | estado |
|---|---|---|---|
| `NPART` | `core.h`: `#ifndef NPART` / `#define NPART 5`; `NTRK = NPART` | `-DNPART=6` (build flag, no edición) | listo; `six_parts_quarantine_test.py` vigila que el defecto siga en 5 |
| máscaras | `MC_PM = (1u << NPART) - 1` en `fx.c`; `_Static_assert(NPART <= 6)` | `0x3F` con seis | listo; probado en HOST (`mc_six6_test`) |
| pistas | `track_t trk[NTRK]`, todas las pistas son partes | una `track_t` más (+2 008 B) | listo en código; coste medido en §2 |
| mixer | `mix_part` → `mix_part_m`/`mix_part_m0`; `mc_split` recorre `NPART` partes | el reparto y los buffers ya son por parte | listo; dos copias de `mix_part` (flash y RAM): cada byte de esa ruta vale doble |
| secuenciador | `seq.c`: pasos, grabación (`song.rec` es máscara por pista), MIDI-out por pista | una pista más en todas las tablas `[NTRK]` | listo; grabación de la sexta probada en HOST (§5 E) |
| pool de voces | `vpool` de `NVOICE` = 12 compartidas; `VPOOLN = NVOICE + NPART` = 17 slots de ventana | un slot más (18) por las ventanas | listo; 12 voces no cambian |
| arenas de motores | `eng_arena_t eng_arena[NTRK]` = unión de 1 216 B por parte | una arena más | listo; cabe en RAM (§2) |
| FX | buses compartidos (`fx_run`), sin filtros por parte salvo el auxiliar por pista; COMB con **3 rings perezosos compartidos** (`COMB_RINGS 3`) | nada nuevo; con más de 3 partes en COMB la cuarta va seca (ya pasa con cinco) | listo; sin coste de POOL por la sexta |
| MIDI | canal → pista, Learn y mapa por pista; `midi_control.c` con tablas `[NTRK]` | una entrada más en cada tabla | listo; MIDI a las seis probado (§5 A) |
| storage | `st_buf`/`proj_scratch` en LOWBUF; `QG_SCRATCH_BYTES` 9 676 cuando `NPART > 5` | +1 536 B de LOWBUF con seis (scratch de `project_t`, +1 438 B reales) | listo en código; LOWBUF tiene 5 928 libres |
| UI | páginas por pista; MIXER con `T6_W` de 46 px con cinco y 38 px con seis (`#if NPART >= 6`) | columnas más angostas | listo; `ui_test` con seis dibuja y navega (§5) |
| proyectos | formato empaquetado; store de 3 840 B fijo; FUNB antiguo carga pistas faltantes por defecto | nada: el registro no crece con la sexta | listo; `project_test` y `editor_test` con seis pasan (§5) |
| presets | presets por motor, `TRK_DEF` lista las cinco de arranque | la sexta arranca en motor 0, preset 0 (es una de las razones por las que seis es build de medición) | anotado |
| emulador | WASM de la misma fuente; `emulator.yml` construye sin `FELUCCA_NPART` | un WASM de seis sólo de medición | no medido (no hay emsdk aquí) |
| instalador | gates de `docs/VALIDATION_MATRIX.md`; el paquete sale siempre de `build.sh` sin NPART | un paquete de seis no es un paquete de producción | cerrado por diseño (cuarentena) |

## 2. Capacidad real

### 2.1 Lo que cuesta una sexta parte (HOST, `sizeof` sobre las fuentes reales)

`tests/six_parts_size.c` compilado dos veces (`-DNPART=5` y `-DNPART=6`) imprime el tamaño de cada arreglo que
cuenta partes o slots en las unidades de `tests/hostsim.c` (core, motores, params, mod, voice, slicer, fx, seq).
Diferencia de las dos tablas (congelada por `tests/six_parts_size_test.py`):

| arreglo | bytes de la sexta parte | ventana |
|---|---|---|
| `trk[]` (`track_t`: parámetros, 64 pasos, matriz, estado de secuenciador) | 2 008 | RAM |
| `eng_arena[]` (estado del motor, unión de 1 216 B) | 1 216 | RAM |
| `motion_base[][]` (anclas de la grabación de movimiento) | 254 | RAM fría |
| `mo_out[][]` (mapa MIDI-out del secuenciador) | 128 | RAM |
| `fl_cnt[][]` (contadores de pista del secuenciador) | 64 | RAM |
| `fm6_patch[][]` (patch FM6 de la parte) | 156 | LOWBUF |
| `fm6_own[][]` | 128 | RAM |
| `vpool[]` (un slot de pool más: `VPOOLN` 17 → 18) | 104 | POOL |
| `slot_arena[]` (su arena) | 96 | POOL |
| `drw_t[]` (WHEEL) | 96 | RAM |
| `ad_t[]` (ADDITIVE) | 36 | RAM |
| `fm6_lfo[]` | 24 | RAM |
| resto (33 arreglos: `tf_side`, `ap_ph`, `mp_lvl`, `xp_more`, …) | 152 | RAM |
| **total medido en estas unidades** | **4 462** | 3 950 RAM + 200 POOL + 156 LOWBUF + 156 RAM fría |

No entran en `hostsim.c` (y por eso no están en la cifra): arreglos por parte de UI, `pfx`, `fugue` y
`midi_control` (unos ~100–150 B en total por fuente: `fx_scn` 20, `vz_nv`, `pl_seen` 12, `pfx_keep` 8, …) y
`QG_SCRATCH_BYTES` (+1 536 B de LOWBUF, ya cubierto). La cifra de 4 462 B es la medida, no la estimación.

### 2.2 Las ventanas con seis partes (AC791N, proyección desde el ELF de 5 de 86e0bd0a)

Números de la imagen de cinco partes del commit actual (log del `target build` de 86e0bd0a):

| ventana | 5 partes | libre | piso | con 6 partes (proyección) | margen sobre el piso |
|---|---|---|---|---|---|
| RAM (`.data+.bss`) | 88 648 / 98 304 | 9 656 | 4 096 | 88 648 + 4 106 + ~150 = **92 904** | **~1 304** |
| POOL | 315 488 / 327 680 | 12 192 | 8 192 | 315 688 | **11 992** |
| LOWBUF | 26 840 / 32 768 | 5 928 | 1 024 | 26 840 + 1 536 = 28 376 | 4 392 |
| NOINIT | 11 812 / 15 696 | 3 884 | — | sin cambio | 3 884 |
| RAMTEXT | 3 848 / 5 008 | 1 160 (piso 1 024) | — | sin cambio | 136 |
| **XIP (slot del packer)** | **581 560 / 584 306** | **2 746 (piso 2 304; utilizables 442)** | 2 304 | **586 020** | **−1 714 (no entra)** |

XIP no es una proyección: es la medida del enlazador. `target build` con `FELUCCA_NPART=6` en este commit
(run **52629449373**, 86e0bd0a):

```
/home/runner/work/Quantum-GammaWave/jieli/jieli-linux-toolchains-20260730.1/pi32v2/bin/ld: region `XIP' overflowed by 1714 bytes
```

Es decir: la imagen de seis partes pide **4 460 B más de XIP** que la de cinco (586 020 contra 581 560), y la
ventana no los tiene: el sobrepaso es de 1 714 B y, contra el margen utilizable (442 B sobre el piso de
publicación de 2 304), el faltante real para habilitar seis con margen preventivo es **4 018 B**. El experimento
anterior (commit 38aa95dd, run 52303471206) había medido 1 574 B de sobrepaso: el árbol creció desde entonces y
el faltante subió a 1 714. No es un tope del gate ni un número de este host: es el `ld` del compilador pi32v2
contra `app.ld`.

### 2.3 CPU y asignación de voces

- **CPU**: no hay ninguna cifra de la unidad. En HOST no se puede medir el peor bloque en el AC791N. Lo que sí
  se sabe: `mc_split` reparte seis partes con el modelo de coste por voces y por motor (`mc_cost`, `mc_split`),
  y el bloque de audio tiene el mismo presupuesto de 32 muestras (725 µs). Con seis partes el reparto posible
  es 3+3 entre los dos núcleos; la forma del reparto con seis se probó en HOST (`mc_six6_test`), **no su
  duración**. `tests/target_budget.py` no se corrió con seis porque no hay imagen de seis que enlace.
- **Asignación de voces**: las 12 voces compartidas no cambian (`NVOICE` 12; `VPOOLN` sólo cambia de 17 a 18
  slots de ventana). En HOST con seis partes: 6 notas MIDI → 6 voces; 18 notas pedidas → 7 activas (el pool
  roba por parte, cada parte conserva al menos una); nunca más de 12 (§5).

## 3. Arquitectura: lo que ya es eficiente y lo que no

Lo que ya está bien y no hay que duplicar:

- **Un pool global de 12 voces** con ventanas por parte (`vidx[NVOICE]`, `vown[VPOOLN]`): ninguna parte tiene
  voces propias. La sexta no añade voces.
- **Una arena por parte, no una por motor**: `eng_arena[NTRK]` es una unión de 1 216 B; la sexta paga 1 216 B
  sea cual sea el motor.
- **Rings de COMB compartidos y perezosos** (`COMB_RINGS 3` en `.pool`): la sexta parte no pide un ring; si hay
  más de tres partes en COMB a la vez, la cuarta va seca. Ese límite ya existe con cinco partes y está probado
  (`comb_rings_test`). El diseño anterior (un ring por parte, 1 024 B de POOL) ya no existe.
- **Buses de FX compartidos** (`fx_run`); sólo el slicer y el filtro auxiliar tienen estado por parte.
- **Persistencia compatible**: el registro de proyecto es de 3 840 B fijos y empaquetado; un proyecto de cinco
  pistas carga en un build de seis con la sexta en su sonido de arranque (probado en HOST, `project_test` con
  `-DNPART=6`), y al revés las pistas 6 sobrantes se ignoran en el formato.
- **UI incremental**: la página del MIXER ya calcula sus columnas (`T6_W` 38 con `NPART >= 6`, termina en
  236 px de 240); el resto de las páginas recorre `NPART`. `ui_test` compilado con seis pasa todo salvo su
  aserción fija de que `trk_live` es 5 (esperado: con seis el menú ofrece 6).
- **`project_t` y su scratch**: `QG_SCRATCH_BYTES` ya tiene rama para seis (9 676 B, `#if NPART > 5`), y la de
  cinco queda exacta (8 140 B).

Lo que no está resuelto, y es lo que frena:

- **XIP**: cada parte nueva cuesta código en las unidades que recorren `NTRK`/`NPART` (el MIXER de seis
  columnas, `TRK_DEF`, tablas de páginas por pista, la UI del editor, etc.). Medido: 4 460 B sobre la imagen de
  cinco. El experimento anterior ya lo había visto; este árbol lo confirma con un número más grande.
- **La UI del MIXER a 38 px por columna**: entra (236 px), pero no se revisó en píxeles (el barrido de
  `ui_pixels` corre con la imagen de cinco; no hay barrido de seis).
- **`TRK_DEF`**: la sexta parte de arranque no está definida (motor 0, preset 0). Es una decisión de producto,
  no un bug.
- **Cualquier arreglo de XIP para seis tiene que salir de otro sitio**: el área de la app está al tope en varias
  ventanas a la vez (`graph (the pages)` a 6 B de su cap, `fx + slicer` a 84 B, XIP total a 442 B sobre su
  piso). Ver también `docs/GLOBAL_COLOR_DESIGN.md`, donde un control global de ~250 B no entró por eso.

## 4. Cuarentena

- **Producción: cinco partes.** `NPART` sigue en 5 en `core.h`, `build.sh` no pasa cuenta de partes y
  `tools/build.py` sólo acepta `FELUCCA_NPART` 5 o 6 (y lo pasa como `-DNPART`).
- **`tests/six_parts_quarantine_test.py`** fija por código: el defecto 5, el flag, que los scripts de
  publicación no lo pasen, que las ramas de seis estén bajo `#if NPART > 5` / `#if NPART >= 6`, y el
  `QG_SCRATCH_BYTES` de cinco (8 140). Pasa.
- **Los tests de seis se compilan con `-DNPART=6`** en `tests/run_tests.sh` y no tocan la imagen distribuida:
  `mc_six6_test`, `multitrack_out_test`, `six_parts_ready_test`, `six_parts_sz5`/`sz6`. Ninguno pide cambios
  en `firmware/src`.

## 5. Pruebas (HOST, esta PC; x86-64, clang 23, fuentes de 86e0bd0a)

| prueba (`-DNPART=6` salvo donde dice) | resultado |
|---|---|
| `six_parts_ready_test` (nueva, §5.1) | **ok**, 15 comprobaciones |
| `six_parts_size_test` (nueva, 5 vs 6) | **ok**: tabla de §2.1 |
| `multitrack_out_test` | ok: seis partes en seis motores, cada tono en la mezcla, pool al límite, cambio de preset sin cortar a las demás, sin NaN / pico / clic / nota colgada |
| `mix_sum_test` | ok: seis pistas en el campo, mute a la muestra, note-off sin cola, cambio de preset sin clic |
| `mc_six6_test` | ok: `MC_PM 0x3F`, la máscara no pisa la bandera de buses ni las muestras del job |
| `project_test` | ok: round-trip de proyecto de seis pistas y carga de formatos antiguos (FUN1..FUN5) |
| `editor_test` | ok: el editor sobre seis pistas |
| `ui_test` | 1 fallo de 1 835 comprobaciones: `TRACKS 5: trk_live is 5` (la aserción fija de la imagen de cinco; esperado con seis). El resto de UI (páginas, MIXER de seis columnas, navegación) ok |
| `six_parts_quarantine_test` (compilación normal, 5 partes) | ok: seis sigue en cuarentena |
| `target build` con `FELUCCA_NPART=6` (CI, run 52629449373) | **falla en el enlazado**: `region XIP overflowed by 1714 bytes` |
| `target build`, `coherence`, `emulator`, `release package` de 5 partes (CI, 86e0bd0a) | verdes |

### 5.1 Qué añade `six_parts_ready_test`

Seis partes en seis motores (ANALOG, FM6, PHASE, WAVETABLE, ADDITIVE, DRUM en la sexta):

- **A** — un note-on MIDI por canal (CH1..CH6): las seis partes tienen voz gated, el pool nunca pasa de 12,
  ninguna muestra no finita, pico bajo el techo, mayor salto por muestra < 0,9 de fondo de escala (el umbral de
  `multitrack_out_test`: hubo un salto de 16 432 en la muestra 160, una parte de batería al ataque; no es un
  clic), y tras los seis note-off ninguna voz queda gated.
- **B** — acordes densos: tres notas en cada una de las seis partes (18 pedidos): como mucho 12 voces activas y
  **cada una de las seis partes conserva una voz gated** (7 activas al medir).
- **C** — cambio de motor en la sexta (DRUM → ANALOG, `eng_req` + `panic_req` de esa pista) mientras las otras
  cinco tienen nota: las cinco siguen gated, sin muestras no finitas, y la sexta suena en su motor nuevo.
- **D** — secuenciador: un paso `ST_NOTE` en cada parte con el transporte andando: las seis partes reciben su
  nota.
- **E** — grabación: `song.rec` armado sólo en la sexta; una nota MIDI por CH6 durante la reproducción escribe
  un paso en la sexta y **ninguno** en las otras cinco.

### 5.2 Lo que NO se probó

- La suite completa con `-DNPART=6` (sólo las ocho de la tabla) y ASan/UBSan con seis.
- WASM/emulador e instalador con seis: no hay emsdk en este host y un paquete de seis no es de producción.
- `target_budget.py` con seis: no hay ELF de seis que enlace.
- Nada de la unidad física: ni audio, ni carga por núcleo, ni pilas en ejecución, ni soak.

## 6. Criterios para habilitar seis partes

| criterio | estado | evidencia |
|---|---|---|
| XIP con margen preventivo | **NO** | `ld`: 1 714 B de sobrepaso; faltan 4 460 B contra la imagen de cinco y 4 018 B contra el margen utilizable (442 B sobre el piso). Run 52629449373 |
| RAM suficiente | sí (proyección) | 92 904 / 98 304 → ~1 304 sobre el piso de 4 096 (§2.2) |
| POOL suficiente | sí (proyección) | 315 688 / 327 680 → 11 992 libres, piso 8 192 |
| LOWBUF suficiente | sí (proyección) | 28 376 / 32 768 → 4 392 libres, piso 1 024 |
| Stacks seguros | no medido en unidad | sin cambio por partes (stacks fijos de core 0; 7 188 B de core 1 en POOL) |
| CPU suficiente en peor caso | **no medido** | sólo HOST funcional; sin µs ni peor bloque del AC791N |
| Cero underruns reproducibles | **no medido** | sin unidad |
| Sin corrupción | parcial (HOST) | tests de §5 verdes con seis; `ui_test` con una aserción de cinco; sin ASan/UBSan de seis |
| Sin regresiones de cinco partes | sí (CI) | las ramas de seis están bajo guarda; build de 5 de 86e0bd0a verde en target, coherence, emulator y release package |
| Soak prolongado | **no** | la matriz de soak es de la imagen de cinco |
| Validación física | **no** | no hay FM-1 en este host |

**Decisión: NO habilitar seis partes.** Falta XIP (4 460 B) y falta toda la validación física. Se queda la
arquitectura preparada, los tests de seis corriendo en la suite con `-DNPART=6`, y la quinta parte como
producción. Para abrir la sexta, primero una fase de **espacio de código** (no de umbrales ni de topes): el
área de la app está al tope en `graph (the pages)`, `fx + slicer` y XIP a la vez, y las dos tentativas del árbol
para meter código nuevo (`docs/GLOBAL_COLOR_DESIGN.md` y esta) chocaron con lo mismo.

## 7. Entrega

Archivos nuevos (sin cambio de firmware, sin bump ni release: el cambio no toca `firmware/src`):

- `tests/six_parts_ready_test.c` — el test de seis partes (§5.1), compilado con `-DNPART=6`.
- `tests/six_parts_size.c` y `tests/six_parts_size_test.py` — la medida del coste por parte (§2.1).
- `tests/run_tests.sh` — registra los tres.
- este documento.

Comandos para repetir la medida:

```bash
python3 tests/six_parts_quarantine_test.py                      # la quinta sigue siendo producción
$CC -O1 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o six tests/six_parts_ready_test.c -lm && ./six
$CC -O1 -w -DNPART=5 -Ibuild/gen -Ifirmware/src -Itests -o sz5 tests/six_parts_size.c -lm && ./sz5 > a5.txt
$CC -O1 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Itests -o sz6 tests/six_parts_size.c -lm && ./sz6 > a6.txt
python3 tests/six_parts_size_test.py a5.txt a6.txt
```

El enlace de seis en CI pide un `workflow_dispatch` de `target build` con `npart=6` (el input ya existe en
`.github/workflows/target.yml`).
