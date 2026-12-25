# Margen de recursos y cuelgues: lo que está medido hoy (2026-12-25)

Clase de toda cifra de este documento: **build dirigido al AC791N** (salida del linker), run
`a1899235` del workflow `target build`. No es una lectura de la unidad física.

## 1. Por qué esta fase no pudo mover la página de cuelgue

El defecto está diagnosticado y probado en host: el arranque dibuja la página de cuelgue sin comprobar
el `magic` ni el número de incidente, así que un `.noinit` frío (`0xFFFFFFFF`) dibuja un cuelgue que
no ocurrió y un ciclo de arranque redibuja el mismo. La corrección se escribió dos veces y el build
dirigido la rechazó las dos, con estos números del gate:

| intento | `core + unattributed` | `graph (the pages)` |
|---|---|---|
| dos copias de la condición (run `1b1ad288`) | 60 414 / 60 400 (+14) | 117 012 / 117 000 (+12) |
| una función con flag constante (run `af52d259`) | 60 436 / 60 400 (+36) | 117 012 / 117 000 (+12) |

Los dos módulos estaban **exactamente** en su tope: cero bytes libres. Escribir la versión "que ahorra"
costó 22 B más que la primera, así que el problema no es la forma de la condición: es que no hay bytes.

## 2. Los diez módulos, medidos (run `a1899235`)

| módulo | usado | tope | margen |
|---|---|---|---|
| ui (the rest) | 132 790 | 132 800 | +10 |
| graph (the pages) | 116 998 | 117 000 | +2 |
| graph + sequencer | 66 746 | 67 200 | +454 |
| **core + unattributed** | **60 400** | **60 400** | **0** |
| engines | 28 266 | 28 300 | +34 |
| fx + slicer | 26 332 | 26 500 | +168 |
| storage + ota | 19 592 | 19 600 | +8 |
| voice + mod | 15 392 | 15 400 | +8 |
| usb + midi | 4 142 | 4 204 | +62 |
| libc | 330 | 334 | +4 |

Ventanas: XIP libre **3 698 B** de 584 306; POOL libre 16 032 B; RAM libre 9 664 B; `.noinit` 52 B;
LOWBUF 5 928 B libres.

## 3. Dónde están de verdad los bytes: `core + unattributed` no es un módulo

`tools/attr_core.py` sobre el ELF del run dice que ese cajón tiene **277 funciones y 60 400 B**, y que
**116 de ellas (17 302 B) no tienen dueño** en `tools/budget.py`. Por archivo:

| bytes | archivo |
|---|---|
| 22 496 | main.c |
| 4 596 | seq.c |
| 3 920 | perform.c |
| 2 746 | params.c |
| 2 342 | eng_lofi.c |
| 2 106 | fm4_convert.c |
| 2 094 | drumx_voice.c |
| 2 044 | ui_graph.c |
| 1 628 | song_main.c |
| 1 362 | audio.c |
| 1 346 | core.h |
| 1 066 | song_dice.c |

Las funciones más grandes del cajón: `fm1_main` 17 802 B, `seq_step` 4 496, `lofi_float` 2 330,
`dx_run_sn` 2 094, `fm1_timer5_irq` 2 052, `fm4_convert` 1 746, `graph_home_viz` 1 708,
`t5_key_scan` 1 638.

Es decir: el módulo más apretado del firmware es el que paga el código de PERFORMER, PARAMS, seq.c y
cuatro motores, porque el reparto no les da un módulo propio. Ahí está el margen que falta, y liberarlo
no es mover un tope: es darle dueño a lo que ya está medido, o sacarle bytes reales a esas funciones.

## 4. Los dos caminos, con el costo que cada uno tiene

1. **Enseñarle a `tools/budget.py` los archivos que hoy no tienen módulo** (perform.c, params.c,
   song_main.c, song_dice.c, dsp.c, tune.c, morph.c). Cuesta una tabla y ningún byte de firmware, pero
   reparte 12 000 B entre módulos que también están justos: sale una lista de caps nuevos, y un cap
   nuevo sin medición es exactamente lo que las reglas prohíben. Necesita una fase propia con los
   números delante.
2. **Sacarle bytes a las funciones grandes**, con las tres que no cambian sonido ni píxeles:
   `lofi_float` (2 330 B, ruta de coma flotante), `fm4_convert` (1 746 B, conversión de formato) y
   `graph_home_viz` (1 708 B, dibujo). Cada una pide comparar contra los renders dorados antes y
   después, y el arnés ya existe (`tests/run_tests.sh`, `tools/ui_pixels.py`).

## 5. Lo que se agrega en cuanto haya 40 B libres en `core + unattributed`

En orden de valor, todo ya diagnosticado:

1. **La página de cuelgue con `magic` + número de incidente** (+12 B, el código está escrito y probado
   en host; es lo que se revirtió).
2. **El bit de "core bloqueado"** en el registro de cuelgue (bit 6 de `nested`, hoy libre) más su fila
   en la segunda página: unas decenas de bytes en `graph (the pages)`, que tiene 2.
3. **Un byte de captura iniciada / terminada** en `.noinit` (52 B libres) para que un registro cortado
   entre `magic` y `count` no se lea como ya mostrado: 2 stores en el bloque de RAM.

Ninguno de los tres toca el audio, la UI ni los presets.
