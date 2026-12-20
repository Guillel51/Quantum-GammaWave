# EDIT, recursos y pendientes (2026-12-20)

## Qué se entregó

- **VOICE 2 compartido** (`graph_glide`): las cuatro lecturas (VEL, STRT, RATE, ALLOC) se apoyan en la placa
  hundida de ADDITIVE (`ag_slot`). Sin estado nuevo y sin bucles nuevos.
- **NOISE MOVE 2/7**: el ancho del bloque lo fija CRUSH (`5 + b * 9 / 127`) y su alto tiene tope de 30 px. El
  corte anterior dibujaba una torre de 120 px que tapaba la pantalla. Es un arreglo de geometría, no de audio.
- **NOISE CHAR 3/7**: vuelve a su barra plana; el cuerpo 3D no cabe en el margen de `graph`.
- **WTable PHASE**: el pill genérico `FREE/NOTE` ya no se dibuja en `GR_WTPHASE`; tapaba la palabra del modo
  en la esquina superior derecha (SINE/KNEE/HOLD/X2). LOFI RETRIG conserva su pill.
- **Fondos**: `pg_ground` y el suelo de VOICE cubren el panel de borde a borde (0..240), sin franja de página.

## Recursos

El primer corte de esta fase añadía cuerpos 3D completos, etiquetas, rellenos y partículas. Medido en host
(comparación de símbolos del binario de render, no es una medida AC791N):

| Función | Antes | Primer corte | Final |
|---|---:|---:|---:|
| `graph_glide` | 2 320 B | 4 528 B | 2 368 B |
| `graph_noise_tail` | 1 392 B | 3 104 B | 1 408 B |
| `graph_analog_chr` | 2 560 B | 3 376 B | 2 560 B |
| `graph_wtable` | 6 864 B | 9 904 B | 6 864 B |

El primer corte no cabía: `graph (the pages)` tenía 218 B libres y `ui (the rest)` 168 B al cerrar v3.5.0.
El corte final consume **+64 B** de `graph` y **0 B** de `ui` en host; el margen AC791N se mide en CI.

## Regresión encontrada por el CI y corregida (v3.5.2)

El primer `ship` de v3.5.1 quedó rojo en dos pasos, con causa real:

- `EDIT audit`: WTABLE PHASE/MODE no movía el panel. La página `GR_WTPHASE` **no tenía entrada en la tabla de
gráficos**; el único píxel que cambiaba era el pill `NOTE/FREE` de `tech_retrig`, el mismo que tapaba la palabra
del modo. Al quitarlo quedó el fallo real: MODE solo cambia la forma con WARP > 0, así que la página no respondía.
- `UI pixels`: baseline vieja, esperado en un cambio de dibujo.

v3.5.2 dibuja la página con su propia ley (`tech_wtphase`): nueve puntos por modo (SINE, KNEE, HOLD, X2), eje de
fase y el nombre del modo en la cabecera. Para pagarlo se retiraron las cuatro placas de VOICE 2 (86 B) y el
marcador provisional. Auditoría EDIT: **89 páginas, 295 mandos, 0 sin respuesta** (host).

## Medición AC791N de v3.5.1 (run 50575850360)

- Imagen 579 408 B de 584 306 B (4 898 libres). `graph` 116 868 / 117 000 (132 libres),
  `ui` 132 636 / 132 800 (164 libres). Ningún cap movido; los dos módulos pasaron el gate.

## Pendiente, con su causa

- Los cuerpos 3D de NOISE MOVE/CHAR, las variantes KNEE/HOLD/X2 y las partículas de ANALOG CHAR **no entran**
  en los caps actuales sin liberar antes ~1,5 KB. No se movió ningún cap ni umbral.
- La validación AC791N, el instalador y el emulador salen del build de CI; en este host no hay toolchain JieLi
  (`check_build_env.py --strict` lo declara). La FM-1 física no se tocó.

## Pruebas

- Host: suite `tests/ui_test.c` completa, `ui: all passed`, EXIT 0.
- Render: QUANTUM `voice2`, `noise_move`, `noise_char`, `edit_char` revisados; sin solapamientos nuevos.
