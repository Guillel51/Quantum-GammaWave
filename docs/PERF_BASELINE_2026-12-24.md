# Línea base de rendimiento medida hoy (2026-12-24)

Clases: `[HOST]` (`clang 23`, Windows, x86-64). **Ninguna cifra es de la FM-1 ni del AC791N**: los ns de este
documento son de este equipo y sirven para comparar antes/después con las **mismas** herramientas.
`[CI]` sólo aparece para el enlace del build de destino, que hoy está en rojo (ver §4).

Ventana de trabajo: inicio 04:48:58, cierre 06:05 (hora local, `date`). Compilaciones y esperas incluidas.

## 1. Interfaz: `tests/frame_bench.c` (ns de CPU por fotograma)

Comando: `clang -O2 -w -Wl,--stack,67108864 -Ibuild/gen -Ifirmware/src -Itests -o build/host/frame_bench tests/frame_bench.c -lm`

| escena | forzado (la página se repinta entera) | asentado (sólo lo que cambia) | razón |
|---|---:|---:|---:|
| input + leds + draw | 22 391,6 | — | — |
| HOME main | 1 709 123 | 453 485 | ×3,8 |
| visualizador | 1 896 632 | 1 133 300 | ×1,7 |
| OVERVIEW | 1 373 672 | 87 343 | ×15,7 |
| MIXER | 9 773 372 | 108 584 | ×90,0 |
| PERFORMANCE | 10 915 041 | 102 476 | ×106,5 |

Lo que dice esto, y lo que no: el coste **asentado** de las tres pantallas de HOME es de 87 a 145 µs por fotograma,
es decir, la interfaz no ree-pinta cuando nada cambia. El coste forzado (9-11 ms en MIXER/PERFORMANCE) es el
precio de repintar un cuerpo de 228 × 184 px con sus seis filas, sus medidores, sus textos y su banda de master; no
ocurre al girar un knob, porque la firma de la vista sólo cambia cuando cambia un píxel dibujado.

## 2. Mezclas por fotograma: `tests/blend_budget_test.c` (cuenta, no tiempo)

Comando: igual con `-DGFX_MIX_COUNT=1`.

| pantalla | mezclas | tope |
|---|---:|---:|
| visualizador | 1 620 | 6 000 |
| HOME ecosystem | 24 | 200 |
| presets | 22 | 200 |
| MIXER | 14 | 200 |
| OVERVIEW | 14 | 200 |
| DRUM | 24 | 200 |

Todas muy por debajo de su tope: el mezclado de color no es el coste de la interfaz.

## 3. Dónde se va el repintado forzado (dos experimentos, revertidos)

Se apagó una pieza cada vez y se volvió a medir con `frame_bench`:

| experimento | MIXER forzado | diferencia |
|---|---:|---:|
| línea base | 9 773 372 | — |
| sin el campo de brasas (`hv_air`) | 9 707 375 | **−0,7 %** |
| sin el degradado del cuerpo (`ux_ground_rows`) | 9 206 317 | **−5,8 %** |

Es decir: el degradado cuesta 0,56 ms y las brasas 0,07 ms. El resto (≈8,6 ms) son los rellenos de las filas, los
medidores segmentados, las píldoras y los textos: píxeles que el panel tiene que recibir de todos modos. **No hay
una pieza gorda escondida ahí**; reducir ese número exige dejar de repintar la página entera (actualización parcial
por regiones), que es un cambio de arquitectura de la UI, no un ajuste.

## 4. Presets: `tools/preset_audit.py` sobre el volcado del firmware

`build/host/preset_audit_test --dump` → 312 registros. Resultado: **0 presets sin envío de FX, 0 problemas, 0 pares
por debajo de 0,035 de distancia** (el par más cercano es `DRUM 'HEARTH KIT' / 'CYBER DRUM'` a 0,065). El banco no
tiene duplicados ni presets inertes: no hay nada que "optimizar" por esa vía sin cambiar la identidad de un sonido.

## 5. DSP: no medido en este equipo, y por qué

`tests/eng_bench.c` y `tests/fx_bench.c` no enlazan en este host (referencias sin resolver: son piezas del arnés de
tests, no binarios sueltos), y `tests/engine_cpu.py` lee el ELF de destino, que hoy no existe:

```
pi32v2/bin/ld: region `XIP' overflowed by 1410 bytes
```

Sin ELF no hay `budget.json`, ni mapa por módulo, ni coste por motor. **No se declara ninguna mejora de CPU de DSP**
porque no se midió ninguna. Lo primero para poder medirla es cerrar ese desborde.

## 6. Conclusión de la fase

- Interfaz: medida y ya optimizada en fases anteriores (firma de vista, cuantización a píxeles, ANIM OFF fuera del
  hash, mezclas muy por debajo del tope). No se encontró una optimización que sea a la vez segura y medible en esta
  ventana; no se tocó código para no empeorar nada sin número.
- Presets: auditados, sin problemas objetivos.
- DSP y recursos: bloqueados por el enlace (1 410 B de XIP).
- Release: **no**. Un gate obligatorio (target AC791N) está rojo.
