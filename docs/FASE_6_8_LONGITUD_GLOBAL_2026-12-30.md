# FASE 6/8 — Longitud global `GLOB > LENGTH` y cierre del secuenciador de 64 steps

Fecha: 2026-12-30. Versión que entrega: **v3.6.22**. Clases de evidencia: **HOST** (compilado/ejecutado acá con clang),
**AC791N** (símbolos, secciones, mapa y gates del ELF de destino del run 52809757230, commit `7b83fa1e`), **CÓDIGO**
(lectura de fuente y desensamblado del ELF exacto) y **[NO MEDIDO]** (unidad FM-1). Sin FM-1 no hay medida física,
de CPU ni de under-runs.

## 1. Qué pedía la fase

`GLOB > LENGTH` define la longitud predeterminada global. Los patrones conservan su `P_SLEN` propio; debe haber una
forma clara de aplicar o vincular la longitud global a los patrones existentes, cambiar `GLOB` no debe destruir datos,
la longitud anterior debe poder recuperarse, y la opción global no puede pisar en silencio todas las longitudes
individuales.

## 2. Cómo funciona

| pieza | comportamiento | evidencia |
|---|---|---|
| `G_GLEN` (`core.h:457`, `params.c:263`) | descriptor `PD("LINK", F_STEPS, 0, NSTEP, 0)` en la página `GLOB > LENGTH`; 0 = cada patrón usa su `P_SLEN`; 1..64 = todos siguen esa longitud | HOST `pattern_len_test`, `ui_test`; CÓDIGO |
| longitudes propias | `glen_own[NTRK]` guarda el `P_SLEN` de cada pista al entrar en vínculo; `glen_last` recuerda el último `LINK` aplicado; `glen_sync()` restaura las propias al volver a 0 o aplica el global sin tocar steps | HOST `pattern_len_test` (LINK 0/32/48/0), `ui_test` (LINK 32, 48, 0, PATTERN LEN, DRUM ACC, captura/carga, INIT SYSTEM) |
| edición vinculada | `glen_sync()` sigue el `P_SLEN` de la pista seleccionada (mismo patrón que `scale_link`): KNOB 1 en `PATTERN`, ACC + KNOB 1 en el grid y STRETCH/REPEAT mueven el global y todas las pistas; cambiar `LINK` no se confunde porque compara contra `glen_last` | HOST `pattern_len_test`, `ui_test`; CÓDIGO |
| persistencia | `b[65]` del header packed guarda `G_GLEN` sin agrandar el registro; `project_capture` guarda en cada pista del proyecto su longitud propia mientras hay vínculo; `project_restore_runtime` y `system_init` ponen `glen_last = 0` para que `glen_sync()` capture las propias recién cargadas y aplique el `LINK` | HOST `pattern_len_test` (pack/import/size, proyecto viejo con byte 65 en 0), `project_test`, `backup_test`, `ui_test` |
| compatibilidad | proyectos FUNB anteriores tienen el byte 65 en 0 (reservado, escrito 0): cargan con `LINK 0` y sus longitudes propias; el sello y el tamaño no cambian | HOST `pattern_len_test`; CÓDIGO |

`glen_sync()` vive en `project.c` (no inline): sacarlo de `ui_input.c` recuperó `.text` y dejó el alcance de RAM dentro
de su piso. Los `P_SLEN` se acotan en `param_fit`/carga y la UI acota `G_GLEN`, así que el bucle no repite clamps.

## 3. Memoria medida en AC791N

ELF del run 52809757230 (commit `7b83fa1e`, artefacto `ac791n-7b83fa1e`, target verde):

| ventana | usado | longitud | libre | piso / reserva | estado |
|---|---:|---:|---:|---:|---|
| XIP imagen | 581 568 | 584 306 | **2 738** | piso 2 304 | ok — 434 sobre el piso |
| RAM `.data+.bss` | 88 680 | 98 304 | **9 624** | piso 4 096 | ok (autorizado +32 sobre baseline) |
| POOL | 308 300 | 320 512 | **12 212** | piso 8 192 | ok |
| LOWBUF | 26 844 | 32 768 | **5 924** | piso 1 024 | ok (autorizado +4) |
| RAMTEXT | 3 904 | 4 976 | **1 072** | headroom mínimo 1 024 | ok — 48 sobre el mínimo |
| alcance de llamada RAM | 8 244 | piso 8 192 | **+52** | — | ok |

`.text` cerró en 578 672 B (+28 contra la instantánea anterior). El costo inicial de la fase dejaba el alcance en
8 020 (piso 8 192); el cierre combina:

- `glen_sync()` fuera del inline y compactado (incluye seguir a la pista seleccionada y quitar clamps redundantes);
- menos `% NTRK` redundantes en `sound_put`, `dk_back` y `ui_input` (índices ya acotados a 0..NTRK-1);
- `RAMTEXT` `ORIGIN` 0x01C75470 -> 0x01C75490 y `LENGTH` 0x1390 -> 0x1370 (mismo fin `0x01C76800`): el margen total
  de 100 B se repartió en +52 de alcance y +48 de reserva de código RAM.

Módulos XIP del mismo run: `core + unattributed` 47 342+6, `graph (the pages)` 120 064+12, `graph + sequencer`
71 638+60, `storage + ota` 20 074+122 (cap 20 224, rebasado por la medición en `tests/module_budget.json`),
`ui (the rest)` 133 024-124, `usb + midi` 4 222+62; `margin gate`: 0 fallos, 1 ventana justa, 0 trasvases.

Otros cambios declarados de la fase: `target.yml` autoriza `LOWBUF=4` y `RAM=32` (G_GLEN suma un `int16` a `song.g[]`
y a `project_t.g[]`; el modelo de proyecto sube `QG_SCRATCH_BYTES` de 8 140 a 8 144 B y las pruebas de layout y
cuarentena de seis partes ya esperan 8 144).

## 4. Pruebas

| prueba | resultado | clase |
|---|---|---|
| `tests/pattern_len_test.c` | `pattern length per track: passed` — LINK 0/32/48/0, giro vinculado, pasos y automatización intactos, pack/import con byte 65, proyecto viejo con `LINK 0`, playback 64 steps | HOST |
| `tests/ui_test.c` | suite completa `ui: all passed` (incluye GLOB > LENGTH LINK, PATTERN LEN vinculado, DRUM ACC + KNOB 1, captura/carga con longitud propia, INIT SYSTEM) | HOST |
| `tests/project_test.c`, `tests/backup_test.c` | `project format test passed`, `backup test passed` | HOST |
| `tests/memory_layout_test.py`, `tests/six_parts_quarantine_test.py` | `memory layout: ok`, `six parts: quarantined` | HOST |
| target AC791N run 52809757230 | build, budget, margin gate, resource_map y snapshot XIP verdes (`xip_gate`: +0 B, free 2 738) | AC791N estático |
| unidad FM-1 | audio real, CPU, under-runs, flash física, persistencia real | **[NO MEDIDO]** |

## 5. Pendientes y límites

- Validación en FM-1 (audio, CPU, under-runs, guardado/restauración real en flash): **[NO MEDIDO]**. No se tocó ni
  flasheó ninguna unidad.
- La banda ideal de XIP (4 096 B libres) ya estaba corta antes de esta fase; el snapshot se rebasó con la razón
  escrita (`tests/xip_snapshot.json`, `accepted_below_ideal`). No se movió el piso de 2 304 B.
- Los snapshots de `tests/xip_snapshot.json` corresponden al ELF de `7b83fa1e`; el release se publica con el mismo
  árbol y el gate de CI vuelve a medir sobre el ELF final.
