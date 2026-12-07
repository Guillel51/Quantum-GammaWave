# Fase: el mensaje de la cabecera y la alineación de funciones (v3.3.32)

Fecha: 2026-12-07. Archivos: `firmware/src/ui_draw.c` (`draw_head()`), `tools/build.py` (CFLAGS).

## El bug, tal como lo encontró el barrido

El barrido de 6 389 frames reporta los textos libres que el layout tiene que cortar. Quedaban **tres**, y los
tres eran el mismo error de diseño:

```
free   GREY/message           ellipsised 'LOADED 07 A VE…'
free   GREY/message_key       ellipsised 'HOLD TO…'
free   GREY/song_named        ellipsised 'MWMWMW…'
```

La cabecera dibuja los mensajes a la derecha del BPM. Ese hueco son **94 px** (`x = max(lx + 9, 142)` hasta 236) y
en 94 px, con la cara de 12 px, entran unos diez caracteres. Todo mensaje más largo salía cortado, y los mensajes
del firmware son más largos: `[SAVE] HOLD TO UNDO`, `STOP TO SAVE`, `CODE: A TYPO (CHECK FAILED)`.

## El arreglo

La función ya tenía dos caminos: el mensaje a la derecha del BPM (`centre = 1`) y el mensaje en su propia banda
(`centre = 0`, que dibujaba el mensaje centrado). El segundo existía para casos que ya no se usan. Ahora un
mensaje que **no entra** en el hueco pone `centre = 0` y se dibuja desde x = 24 con 210 px de ancho: usa la banda
entera, deja el icono de track a su izquierda y la batería a su derecha, y el estado de transporte, el metrónomo y
el BPM vuelven solos cuando el mensaje expira, porque el sello de la cabecera (`ui.head_sig`) incluye el mensaje y
los dos frames —el que toma la banda y el que la devuelve— se pintan completos.

No hay código nuevo de dibujo: se reusa el camino que estaba.

## Lo que no entra, y por qué

`LOADED 07 A VERY LONG PATTERN NAME` mide ~275 px (32 caracteres a ~8,6 px) y la pantalla tiene 240. Ni con la
banda entera entra: pide dos líneas y la banda mide 22 px. Queda reportado como pendiente con su número, no
disimulado. El caso de SONG (`MWMWMW…`) sigue igual: el pie da 69 px al nombre del proyecto entre el sonido y el
título de la página; un intento de quitarle el icono al título y recortar el nombre del motor **empeoró** la
pantalla (cortó `PROJECT` a `PROJE…` y no ensanchó el nombre) y se revirtió en el mismo turno.

## La alineación de funciones

`tools/build.py` compila con `-Oz`, `-ffunction-sections`, `--gc-sections` y `-falign-functions` en su valor por
defecto. Nada en este firmware necesita que una función empiece en múltiplo de 4: el ISA tiene instrucciones de
16 bits y cada llamada es relativa a un símbolo. El relleno delante de cada una de las ~2 800 funciones era XIP
que no hacía nada. `-falign-functions=2` lo recupera; el número exacto lo mide el build AC791N de CI.

**Clase de toda medición de esta fase: HOST x86 (`ui_render`, clang 23) para la cara y el lint; build AC791N de
CI para la memoria.** Ninguna unidad física participó.
