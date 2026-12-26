# P0 — Estabilidad: el fondo de pila de los dos núcleos (2026-12-26)

Fase 2/6 (`ELIMINACIÓN DE CRASHEOS`), punto «Stack de ambos núcleos medido».

## Qué se midió, y de qué clase

Clase: **build AC791N** (el ELF y el `.dis` que produce `target.yml`) más **host** para la herramienta. No hay
lectura de la unidad: el FM-1 sigue sin presentarse al bus USB, así que nada de este documento es una medida
del aparato.

`tools/stack_scan.py` recorre el grafo de llamadas del desensamblado. Para cada raíz (los vectores, el bucle,
el núcleo 1) suma el marco de cada función del camino más profundo: `[--sp] = {rets, r15-r4}` son 48 B y cada
`sp += -N` añade N, contados sólo hasta la primera llamada de la función, que es donde el marco queda fijado.

## Resultado (run `51906011695`, commit `7d489232`, imagen v3.5.83)

```
root                      depth  chain
fm1_cstart               7700 B  fm1_cstart -> fm1_main -> ui_input -> ui_input_frame -> layer_knob -> edit_param
fm1_main                 7696 B  fm1_main -> ui_input -> ui_input_frame -> layer_knob -> edit_param -> preset_step
fm1_alnk0_irq             756 B  fm1_alnk0_irq -> mix_block -> fx_run -> rev_run -> rev_cloud -> rev_room_mod_soft
fm1_timer5_irq            472 B  fm1_timer5_irq -> sysex_byte -> ann_send
fm1_c1_main                 0 B  fm1_c1_main

user 14 080 B [_ustack_lo.._ustack_top], supervisor 7 936 B [_sstack_lo.._sstack_top]
worst user chain:            7 696 B of 14 080 (55 %)
nested supervisor chain:     1 228 B of 7 936 (15 %)
```

Las ventanas salen de `firmware/app.ld` (`0x01C76900–0x01C7A000` y `0x01C7A100–0x01C7C000`). El número es el
mismo en el ELF de v3.5.81 y en el de v3.5.83.

## Qué descarta y qué no

- **Descarta** que #113 y el caso v3.5.5 sean un desbordamiento de pila por una cadena estática: la más
  profunda usa el 55 % de la pila de usuario y la anidada del supervisor el 15 %. Un fallo de pila tendría
  que venir de algo que este método no ve.
- **No ve** las llamadas por puntero. El núcleo 1 (`fm1_c1_main`) resuelve 0 B por eso: su trabajo entra por
  tabla de motores, y esa parte queda **sin medir** y se declara así. Lo mismo vale para los motores dentro
  del ISR de audio: el marco de `fx_run` es el que se mide; el del motor concreto, no.
- **No prueba** estabilidad. Una pila medida es una condición necesaria, no una causa encontrada.

## El gate

`target.yml` corre `python3 tools/stack_scan.py build/felucca.dis build/felucca.elf --gate` antes de subir el
artefacto. Falla si la cadena de usuario pasa el 70 % de su ventana, si la anidada del supervisor pasa el 60 %,
o si un root no resuelve (antes un listado incompleto daba 0 B y pasaba en verde). Es el arreglo que evita el
fallo futuro en vez de detectarlo: un cambio que hunda una cadena se ve en CI, no en la unidad del dueño.

Nombres y tamaños salen de `<elf>.syms` si está; si no, de las etiquetas del propio `.dis` (un cuerpo va hasta
la siguiente etiqueta, sin las `.L`). Un `nm` GNU corre pero no lee el ELF `pi32v2`, así que se descarta por su
propia salida.

## Pendiente que esta medida deja nombrado

`edit_param` solo tiene **3 580 B** de marco y `ed_handle` 2 572 B: son los dos marcos más grandes de la
imagen, y son el 46 % de la cadena más profunda. Partirlos bajaría el fondo de pila de usuario, pero mueve
bytes de XIP y toca los topes por módulo: va en un cambio propio, con la medida antes y después, no dentro
del turno que sólo mide.
