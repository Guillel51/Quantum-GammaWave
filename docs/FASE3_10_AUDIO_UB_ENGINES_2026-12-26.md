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

## Lo que falta y por qué no entra todavía

Faltan **104 B en `engines`** y **4 B en `core + unattributed`**. El cap no se toca. Los candidatos, con la
medición que ya existe:

1. **`mulq12_wide` cambia de archivo** (18 B): se define en `dsp.c`, que se cobra en `core + unattributed`; sus tres
   llamadores están en `fx.c` (124 B libres) y `voice.c` (28 B libres). Definirlo en `fx.c` con una declaración en
   `dsp.c` mueve esos 18 B a una ventana con margen y cierra los 4 B de `core`. Los archivos van en un solo TU
   (`engines.c`), así que la declaración basta.
2. **El acotado del estado del SVF** (`svf_mode`, +76 B): hoy acota `ic1` e `ic2` **por muestra**. El estado lo
   escribe esta misma función acotado a ±150000 en cada llamada, así que la cota sólo hace falta en la primera
   muestra después de un cambio de motor. Moverla al punto de cambio (`main.c:234`, `t->engine = ...`) ahorra el
   bucle interior y es audio-idéntico en todo caso definido; cuesta bytes en `core`, que es la ventana más apretada.
3. **`wt_render` (+52 B)** y **`fm6_render` (+68 B)**: las sumas en 64 bits. La alternativa medida a probar es
   acotar el estado heredado una vez por bloque y dejar la resta en 32 bits, igual que el punto 2.
4. **Bucles `analog_ext` / `analog_*`**: partir el bucle para compartir la cola del filtro, como pide el plan.

Ninguno está medido todavía: cada uno pide su propio build AC791N. No se integra a `main` hasta que los dos caps
pasen con bytes reales.

## Estado del árbol

- `main` sigue en `08b7a2b5` (v3.5.95 publicada), verde.
- `fase3/audio-ub` = `b8fcdb0a`, con el audio idéntico en host y UBSan en cero, y las dos ventanas 104+4 B sobre
  su cap en el build AC791N.
- `wip/audio-ub` (`a9015cba`) queda como estaba hasta que esta rama entre.
