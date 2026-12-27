# FASE 3/10 — La familia de overflows de audio vuelve al árbol, y lo que pide `engines`

(Fecha 2026-12-27, rama `fase3/audio-ub`, commit de medición `b8fcdb0a`.)

## Qué se restauró

`main` quedó en `ee0ab415` ("main vuelve al árbol publicado de v3.5.94") porque el build AC791N rechazó la
corrección: `engines` 28 404 de 28 300. El trabajo completo estaba en `wip/audio-ub` (`a9015cba`). Esta rama lo
vuelve a poner sobre el `main` de v3.5.95, archivo por archivo, y no trae nada más:

| archivo | qué arregla |
|---|---|
| `firmware/src/dsp.c` | `mulq12_wide` (producto por una rampa Q12 partido), y `soft_knee` fuera de línea: una copia en vez de diez |
| `firmware/src/eng_analog.c` | `svf_mode` fuera de línea con una copia, la rodilla dentro, el estado del SVF acotado (`ic1`, `ic2`), `p[P_E4] * 256` en vez de `<< 8` sobre un valor con signo |
| `firmware/src/eng_lofi.c` | la misma rodilla dentro de `svf_mode`, y `((s + redondeo) >> qs) * (1 << qs)` en vez de `<< qs` sobre un valor negativo |
| `firmware/src/eng_wavetable.c` | el polo del wavetable en 64 bits, el HOLD partido en dos productos, `p[P_E4] * 256` y `p[P_E0] * 256` |
| `firmware/src/fm6_core.c` | la envolvente de pitch y la suma del modulador en 64 bits, con la misma cota de antes |
| `firmware/src/fx.c` | los polos de DIST y la ganancia del tono con `mulq15_wide`, los envíos y fades con `mulq12_wide` |
| `firmware/src/voice.c` | el crossfade de TYPE con `mulq12_wide` |
| `tests/run_tests.sh` | vuelve el bloque de UBSan estricto sobre `stress_live` (la corrida de churn) |

## Medido en este host (x86-64, no es la unidad)

- `tests/audio_quality`: la tabla de las 8 escenas es **idéntica byte a byte** a la de `main` sin el cambio (mismo
  diff vacío sobre las 14 líneas de salida, mismos hashes). El chequeo contra `tests/audio_quality.txt` falla igual
  en las dos ramas porque este host no reproduce la referencia del runner (misma clase de diferencia que
  `UI pixels`); lo que prueba la igualdad es el diff entre las dos salidas de este host.
- `UBSan` estricto (`-fsanitize=undefined,bounds -fno-sanitize-recover=all`) sobre `tests/stress_live_test.c`:
  `live: all passed`, **cero sitios**.

## Medido en el build AC791N (ELF de `b8fcdb0a`, artefacto `ac791n-b8fcdb0a`)

```
  XIP (app area)        581204  584306    3102     2304   ok
    core + unattributed      60704 /  60700 B      -4  FAIL
    engines                  28404 /  28300 B    -104  FAIL
    fx + slicer              26376 /  26500 B    +124  ok
    voice + mod              15372 /  15400 B     +28  ok
```

Por símbolo contra el snapshot de v3.5.95 (`tools/xip_audit.py --diff`), `.text` 578 328 → 578 488 (+160 B):

```
       -10 B  analog_dirty / analog_ext / analog_morph / lofi_* / tf_run  (la rodilla sale de los seis sitios)
        +2 B  tone_run
       +14 B  mix_part_m
       +18 B  mulq12_wide          <- definido en dsp.c => se cobra en "core + unattributed" (+18 explica -4)
       +52 B  wt_render
       +68 B  fm6_render
       +76 B  svf_mode
```

## Cómo entró: los 104 B, medidos en el ELF de `24cd359d`

El candidato 2 de la lista de abajo (el acotado del estado del SVF por muestra) **no recupera bytes**: saca ~48 B de
`svf_mode` y los gasta en acotar en la entrada de los seis bucles, ~8 B por sitio. Su valor es CPU (diez
instrucciones por muestra menos), no tamaño, y esta fase pide tamaño.

Los 104 B salen del candidato 5, con la cuenta hecha: **`analog_dirty` era `analog_morph` con otra pareja de
osciladores dentro del bucle**. Prólogo (siete knobs, los coeficientes del filtro, las escalas de ruido y drive),
ruido, drive, filtro y amplitud de la voz: idénticos, 494 B de copia. Ahora `analog_morph` toma un `const an_dirt_t *`
opcional: NULL es el morph con rampa, cualquier otra cosa el oscilador sucio con el TUBE/FOLD del bloque. El despacho
prepara `an_dirt_set` una vez por bloque como antes, el paso `dq` no se divide cuando hay `dt`, y el corte usa
`p[P_E4] * 256` también en la rama sucia (mismos bits que el `<< 8`, definido).

Medido en el build AC791N de `24cd359d` (artefacto `ac791n-24cd359d`, run 52048200829):

```
  ok    modulo core + unattributed    xip  60694+326 autorizado
  ok    modulo engines                xip  28030+622 autorizado     <- 270 B libres, cap 28 300 intacto
  ok    modulo fx + slicer            xip  26376+8 autorizado
  ok    modulo voice + mod            xip  15390+160 autorizado
  ok    modulo graph (the pages)      xip 116972+856 autorizado
```

28 404 -> **28 030**: 374 B recuperados, 238 B por debajo de los 28 268 de v3.5.96. `engines` crece 622 contra su
baseline de 27 408 y así se declara ahora (antes decía 860, que era el número de `main` sin esta fase). Ningún cap,
piso ni reserva se movió. `tests/target_budget.txt` pierde la línea de `analog_dirty` (el símbolo ya no existe) y
`analog_morph` sigue en 89 con la rama nueva dentro del +10 %.

El precio, medido con el mismo instrumento: `analog_morph` pasa de 89 a 105 instrucciones en bucle (la rama que elige
la pareja de osciladores) y la línea de `analog_dirty` (84) desaparece con su símbolo, así que el par **baja de 173 a
105 por bloque**. `tests/target_budget.txt` se re-basa con ese número del runner, con la razón escrita al lado; los
renders dorados y los ocho hashes no se movieron.

Host: la tabla de `audio_quality` es idéntica byte a byte a la de `main` (ocho escenas, mismos hashes), y `stress_live`
con UBSan estricto (`-fsanitize=undefined,bounds -fno-sanitize-recover=all`) pasa entero, cero sitios. El binario host
baja 1 024 B con los arreglos de UB dentro, que es la prueba de que el compilador no duplicó el bucle.

## Lo que faltó y por qué (la medición anterior)

**Medido en el ELF de `f46cb0f5`** (el commit que mueve `mulq12_wide` de `dsp.c` a `voice.c`):

```
  ok    modulo core + unattributed    xip  60686+318 autorizado     <- volvio a 60 686 (v3.5.95), los 18 B se fueron
  ok    modulo voice + mod            xip  15390+160 autorizado     <- 15 390: +18 B, debajo del cap 15 400
  ok    modulo fx + slicer            xip  26376+8 autorizado
  FAIL  modulo engines                xip  28404, cap  28300: por encima de su tope
```

Falta **104 B en `engines`** y nada mas. El cap no se toca. Los candidatos, con la medición que ya existe:

1. **`core + unattributed` cerrado** (hecho): `mulq12_wide` estaba definido en `dsp.c`, que se cobra en
   `core + unattributed`; sus 18 B eran los 4 B que esa ventana tenía de más. Ahora vive en `voice.c` (incluido antes
   que `fx.c`), y la ventana volvió a sus 60 686 B de v3.5.95 con 15 390 en `voice + mod`.
2. **El acotado del estado del SVF** (`svf_mode`, +76 B de los cuales ~48 son las cuatro cotas de `ic1`/`ic2`): hoy
   acota **por muestra**. `ic1`/`ic2` son locales copiados de `v->s[0..1]` antes del bucle y esta misma función los
   vuelve a escribir acotados a ±150000, así que la cota sólo hace falta una vez por bloque: acotar en la entrada de
   los tres renderers de `eng_analog` (y los tres de `eng_lofi`) cuesta ~8 B por sitio (+48) y quita ~48 B de
   `svf_mode`, neto cero en bytes pero **~10 instrucciones por muestra menos**. Medirlo antes de creerlo.
3. **`wt_render` (+52 B)**: el polo (\_s - lp\_) en 64 bits. Acotar `lp` una vez por bloque (es `v->s[2]`) deja la
   resta en 32 bits y debería devolver ~20-30 B; la forma exacta no cambia para un estado dentro de escala.
4. **`fm6_render` (+68 B)**: la envolvente de pitch y la suma del modulador en 64 bits. El mismo patrón: acotar el
   estado heredado una vez y dejar la aritmética en 32 bits, con la cota de `level_in` que ya estaba.
5. **Bucles `analog_ext` / `analog_*`**: partir el bucle para compartir la cola del filtro, como pide el plan.

Ninguno de los puntos 2 a 5 está medido todavía: cada uno pide su propio build AC791N. No se integra a `main` hasta
que `engines` quede en 28 300 o menos con bytes reales.

## Estado del árbol

- `fase3/audio-ub` = `24cd359d` sobre `main` (`039755c6`), con el audio idéntico en host, UBSan en cero, `core +
  unattributed` cerrado y `engines` en 28 030 de 28 300.
- `wip/audio-ub` (`a9015cba`) queda como estaba: esta rama la reemplaza entera.
