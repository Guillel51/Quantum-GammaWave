# Fase: el teclado de PUNCH IN FX con luz y profundidad (v3.3.29)

Fecha: 2026-12-07. Línea: 3.3.x. Commit de código: el de v3.3.29.

## Qué pidió el dueño

Renovar visualmente el teclado de PUNCH IN FX con sombras, degradados y profundidad, diferenciando teclas
**presionadas, latcheadas, liberadas y muteadas**, manteniendo las 27 teclas, sus asignaciones y su comportamiento,
y verificarlo con el barrido.

## Estado antes

`layer_fx()` (firmware/src/ui_layer.c) dibujaba las 27 teclas con `fx_key()`: un relleno plano, una fila clara
arriba y una oscura abajo. Las diferencias entre estados eran sólo de color:

- pisada y liberada: mismo relieve, distinto relleno (acento contra `T_KEYW`/`T_KEYB`);
- latcheada: acento + anillo + tapa, pero sin diferencia de relieve;
- muteada (un mute de track encendido): cuerpo de acento, exactamente como una tecla pisada;
- sin función (fuera de alcance por tempo/estado): sólo la tinta más baja, mismo relieve.

## Estado después

`fx_key()` recibe ahora un estado (`FXK_IDLE`, `FXK_PRESS`, `FXK_LATCH`, `FXK_MUTE`, `FXK_OFF`) y dibuja cinco
objetos distintos del mismo teclado, sin inventar colores:

| estado | sombra proyectada | cuerpo | bisel | detalles |
|---|---|---|---|---|
| liberada | sí (derecha + pie) | rampa de 4 bandas, borde iluminado a pie en sombra | fila superior clara, pie oscuro | — |
| pisada | no | rampa del acento en su propia sombra | arriba en sombra, pie iluminado | — |
| latcheada | sí | rampa del acento, más alta | sí | anillo + tapa de acento |
| muteada | sí | rampa oscura de `T_KEYB` | sí | rótulo en acento + barra de acento al pie |
| sin función | no | un solo tono rehundido | no (labio superior en sombra) | tinta baja |

La rampa es `fx_grad()`, 4 bandas sólidas con la última fila de cada una mezclada al 50 % con la siguiente: en 12 px
de ancho se lee como degradado y no como escalera, y cuesta 8 rellenos por tecla (ninguna pasada de dither).

## Lo que no cambió (verificado por lectura del código)

- Las 27 teclas y su geometría: `FX_KEY_X0`, `FX_WHITE_W` (12), `FX_WHITE_GAP` (2), `FX_BLACK_W` (10),
  `FX_KEY_Y` (10), `FX_KEY_H` (108), `FX_BLACK_H` (50), `key_black()` / `key_place()`.
- Las asignaciones: `perf_key()` (seq.c) y `fx_white_name()` / `FX_BLACK` / `FX_BANK2`.
- El comportamiento: `perf_held`, `perf_latched`, `mutes` de `trk[i].p[P_MUTE]`, `perf_avail()`. La fase no agrega
  ninguna rama de entrada: el estado es una decisión de dibujo.

## Verificación

- Barrido HOST completo (`build/host/ui_render`, clang 23, x86): 224 pantallas × 22 paletas + los barridos de página
  y de valor. `ui_render` cierra con **0 hallazgos del lint, 0 tintas sobre su propio color, 0 px GREY/MONO fuera de
  gris y 0 medidas de alineación desalineadas**.
- `perform_held` (la pantalla que ya existía) pasa a poner los cuatro estados en una imagen: REPEAT 1/16 pisada,
  LPF latcheada, M2 muteada (track 2 en mute) y el resto liberadas.
- `tests/ui_pixels.py`: sólo cambian los frames que dibujan la capa FX (`*_perform_peek`, `*_perform_held`,
  `*_perform_wait`, `*_perform_harm`, `*_layer_lock_fx`), más `about`/`about_rec`/`splash` por la versión. Todo lo
  demás queda byte a byte idéntico y el baseline se rebasa con esos frames en el mismo commit.

## Clase de la evidencia

HOST x86 (`ui_render` y `ui_pixels.py`). El tamaño del ELF AC791N se mide en CI sobre el artefacto `ac791n-<sha>`.
No hay unidad física involucrada en esta fase.

## Pendientes que pasan a la siguiente

- Revisión del dueño sobre la pantalla física: contraste de la rampa en PAPER y MONO a la luz del panel.
- El rojo documentado de `text_ref` (215 px en GREY/AF_S) sigue abierto: `docs/PENDIENTE_TEXT_RAMP_2026-12-07.md`.
