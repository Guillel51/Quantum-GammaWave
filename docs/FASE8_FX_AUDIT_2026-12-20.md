# FASE 8/9 — auditoría FX y estado de recursos (2026-12-20)

## Método

Revisión del código real (`ui_graph.c`, `ui_tech.c`, `ui_fxb.c`, `fx.c`) y de los frames del barrido
QUANTUM: DELAY 1/3, 2/3, 3/3; REVERB 1/2 en SPRING y CLOUD; REVERB 2; CHORUS; SLICER; MASTER y MASTER EQ.
Las capturas muestran el estado actual; no son una prueba de la FM-1 física.

## Matriz FX

| Página | Gráfico | Qué representa hoy | Estado | Acción |
|---|---|---|---|---|
| FX (mezcla) | `graph_fx` | Niveles de los buses y el reparto | Completo | No tocar |
| FX BUS | `graph_fx_buses` | Ruteo y niveles por bus | Completo | No tocar |
| DELAY 1/3 | `graph_dly_train` | Eco en perspectiva: sala con raíles, repeticiones como cuentas 3-D, altura = nivel medido, separación = TIME, cantidad = FEEDBK, cabezal real | Excelente | No tocar |
| DELAY 2/3 | `graph_dly_train` (segunda) | Dos carriles L/R, WIDE, PITCH, SPRAY y MOD; el cabezal recorre la ventana del DSP | Excelente | No tocar |
| DELAY 3/3 | `graph_echo` | Vista superior: dos carriles, zig-zag PING-PONG, túnel DIGITAL/ANALOG y nivel por repetición | Completo | Candidato a más anillos de túnel (0 B de código) |
| REVERB 1/2 | `graph_rev` | Cola por bandas, ataque, DAMP, PRE; 3-D por barra | Completo | No tocar |
| REVERB 2 | `graph_rev` (segunda) | MOD y WIDE sobre la cola | Completo | No tocar |
| CHORUS | `graph_chorus` | Tres líneas de fase, RATE/DEPTH/STEREO | Completo | Candidato a relieve de líneas (+bytes) |
| SLICER | `graph_slicer` | Patrón, pasos, actividad y bus | Completo | No tocar |
| DIST | `ui_tech`/curva | Curva de transferencia y DRIVE | Completo | No tocar |
| MASTER | `graph_master` | CLIP, PUNCH, DUCK, REL y medidores L/R | Completo | No tocar |
| PUNCH / DUCK | `graph_master` | Estado ON/REL y su indicador | Completo | No tocar |

## Lo que la fase 8 pide y ya existe

- **Echo Field**: `dly_room` y `graph_dly_train` ya usan TIME para la distancia, FEEDBK para la cantidad y
  caída, MIX para el golpe seco y el nivel medido de cada repetición para la altura. El movimiento del cabezal
  sale de `fx_dly_gen`/`fx_dly_frac`, no de un contador decorativo.
- **Stereo Echo**: DELAY 2 dibuja dos carriles con WIDE/PITCH/SPRAY/MOD; DELAY 3 dibuja el cruce PING-PONG.
- **Profundidad**: las cuentas tienen cara superior, sombra, tamaño en perspectiva y un raíl por repetición.

No hay una mejora de identidad pendiente que justifique rehacerlas. La página más débil del conjunto es el
túnel de DELAY 3, y su mejora (más anillos) no cuesta código nuevo.

## Bloqueo de recursos

| Ventana | Usado | Libre |
|---|---:|---:|
| `graph (the pages)` | 116 968 / 117 000 | **32 B** |
| `ui (the rest)` | 132 636 / 132 800 | 164 B |

Con 32 B no entra ninguna figura nueva de FX. Las candidatas de esta auditoría cuestan 60–160 B. No se movió
ningún cap ni umbral.

## Pruebas

- HOST: suite UI completa `all passed` en el commit de firmware `3d606927`.
- HOST: `ui_render --editaudit`, 89 páginas / 295 mandos / 0 sin respuesta.
- Render: frames QUANTUM revisados para las páginas de la matriz; sin solapamientos nuevos.
- AC791N: target build verde en `3d606927` y `2b945963`.
- Baseline: 365 de 7 537 frames, sellada desde el run 50580730156.
- FM-1 física: **no verificada**.
