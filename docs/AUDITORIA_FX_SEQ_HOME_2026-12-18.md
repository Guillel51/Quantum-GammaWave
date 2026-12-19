# Auditoría FX / SEQ / HOME (2026-12-18)

Alcance: 32 páginas visibles de FX y SEQ y las cinco pantallas HOME, con `--sectionaudit` en
`tests/ui_render.c`. Prueba conductual: mueve cada mando por `ui_input()` y compara el hash del panel
dibujado; si +17 no cambia, resetea el fixture y prueba -17 con el estado "engaged" (DEPTH, slicer no OFF,
EQ no bypass, delay activo, etc.). Los slots vacíos (0xFF) y las acciones sin historial se omiten.

## Resultados

- Antes del arreglo del loop: 146 mandos, 57 sin respuesta. El loop de prueba usaba `!got` (hash no nulo)
  como condición, así que nunca intentaba -17; por eso fallaban falsos positivos en parámetros que ya estaban
  en su máximo (SL BUS, AUTO PAN SYNC, CHORUS STEREO, SLICER MODE).
- Después de corregir el loop y los fixtures: 144 mandos, 0 sin respuesta.

## Dibujos corregidos (sin tocar DSP, parámetros, presets ni páginas)

- DIST: una barra compacta en el panel que desplaza TONE y crece con LEVEL; la curva de tono sigue la fórmula del DSP.
- AUTO PAN: RATE y SYNC desplazan la fase del dibujo; la onda y DEPTH siguen parámetros reales.
- DLY 2: MOD visible en reposo con fase estática por repetición; SPRAY amplía la dispersión de las repeticiones.
- REVERB 2: RATE entra en la fase del wobble.
- SLICER / SL BUS / SL BUS 2: RATE en una barra; chip FX lee `G_SLFX` y se agrega el chip T6.
- SL PITCH: indicador QUANT (SCL/CHR).
- STEREO M/S: el emblema se desplaza con FREQ/GAIN/Q (los valores de `song.g`).
- SEQ TIMING: REC Q, HOLD y el microoff ensanchan el marco del cursor en el piano roll y mueven la nota.
- SEQ STRETCH: selección STRETCH/REPEAT ensancha el marco del cursor; K4 vacío omitido.
- SEQ COMP / COMP 2 / WHEN: cabecera ARP con desplazamiento por orden/rate/rango; el C.LEN desplaza la leyenda de WHEN.
- SEQ PATTERN / SHIFT / HUMAN: una barra compacta suma los valores reales de los knobs de la página.
- SEQ AUTOMATION: leyenda GRID recoloreada/movida por REC y estado AUTO por pista.
- SEQ MUTATE: MODE rotulado siempre; AMOUNT modula la columna del próximo compás.
- HOME VISUALS / OVERVIEW / MIX: una barra compacta con los valores reales de los knobs HOME.
- SEQ TOOLS K4 (UNDO): acción sin historial, omitida como no-dibujo.
- Cabecera: `H_HEAD` pasa de 17 a 16 px (los elementos suben 1 px, la línea superior queda en la fila 0).

## Recursos

Cambios en `ui_graph.c`, `ui_tech.c`, `ui_homeviews.c`; `graph_mutate` y `graph_slpitch` se movieron a
`firmware/src/qg_graph_extra.c` (mismo código, incluido en `ui_graph.c`) y los dibujos nuevos se compactaron
en indicadores existentes (sumas por desplazamiento, emblema desplazado, una sola barra) para entrar en el
piso XIP y en el cap del módulo `graph (the pages)` (117 000 B). No se movió ningún cap, piso ni reserva.

Medición del ELF AC791N (run 50440087730, commit 5d9bd5a8, CI):

- Imagen 583 396 B en el área de app: 2 332 B libres sobre el piso 2 304 (el primer envío de v3.4.57 tenía
  1 664 B libres): se liberaron 668 B de XIP.
- `RAMTEXT (+ reach)`: reach 8 248 B sobre el piso 8 192 (el primer envío tenía 7 628 B): +620 B.
- Módulos: `graph (the pages)` 116 690 / 117 000 (+310 libres), `core + unattributed` 60 192 / 60 400
  (+208), `ui (the rest)` 132 734 / 132 800 (+66), `engines` 28 248 / 28 300 (+52).
- `--allow-growth XIP=3916` declarado en `target.yml` contra el baseline de 6 248 B libres; los demás
  allow-growth no se movieron.

## Validación

- HOST (clang -O0): `--sectionaudit` 32 páginas FX/SEQ (incluye 5 pantallas HOME), 144 mandos, 0 sin
  respuesta; `--editaudit` 89 páginas EDIT, 295 mandos en 10 motores, 0 sin respuesta.
- AC791N (CI, `target build` en 5d9bd5a8): ventanas y módulos en `ok`, presupuesto y manifiesto verdes.
- WASM/emulador (CI, `emulator` en 5d9bd5a8): verde.
- Píxeles y suite HOST completa (CI): en ejecución; el rebase de píxeles lo hace `tools/ship.py` si difiere.
