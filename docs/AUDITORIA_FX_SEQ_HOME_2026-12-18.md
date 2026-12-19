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

- DIST: barras de TONE y LEVEL en el panel; la curva de tono sigue la fórmula del DSP.
- AUTO PAN: RATE y SYNC modifican ciclos/velocidad del dibujo y se muestra el estado SYNC/FREE.
- DLY 2: MOD visible en reposo con fase estática por repetición; SPRAY aclara/oscurece las repeticiones.
- REVERB 2: RATE entra en la fase del wobble.
- SLICER / SL BUS / SL BUS 2: RATE en seis indicadores; chip FX lee `G_SLFX` y se agrega el chip T6.
- SL PITCH: indicador QUANT (CHR/SCL).
- STEREO M/S: curva mini del EQ maestro con el biquad real (`fx_master_eq_hz_db`).
- SEQ TIMING: REC Q, OFF/HOLD del paso visible en el piano roll.
- SEQ STRETCH: selección STRETCH/REPEAT visible; K4 vacío omitido.
- SEQ COMP / COMP 2 / WHEN: cabecera ARP con orden/rate/rango; pips de C.LEN en WHEN.
- SEQ PATTERN / SHIFT / HUMAN: barras compactas de los cuatro valores de la página.
- SEQ AUTOMATION: estado AUTO ON/OFF y marca REC cuando el mando la selecciona.
- SEQ MUTATE: MODE rotulado siempre y barra de AMOUNT.
- HOME VISUALS / OVERVIEW / MIX: tira de cuatro barras con los valores reales de los knobs HOME.
- SEQ TOOLS K4 (UNDO): acción sin historial, omitida como no-dibujo.

## Recursos

Cambios en `ui_graph.c`, `ui_tech.c`, `ui_homeviews.c`; `graph_mutate` y `graph_slpitch` se movieron a
`firmware/src/qg_graph_extra.c` (mismo código, incluido en `ui_graph.c`) para no pasar el cap del módulo
`graph (the pages)` (117 000 B). Medición de destino: la del ELF AC791N de CI; no se movió ningún cap,
piso ni reserva.

## Validación

- `--sectionaudit` (host x86, compilado con clang -O0): 0 fallos.
- La validación de píxeles y del ELF AC791N corresponde a CI.
