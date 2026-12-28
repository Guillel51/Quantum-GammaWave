# FASE 6/10 — AUDIO, MULTIPISTA Y TIMING (2026-12-28)

Estado: `main` = `2dd007cf` al cerrar esta fase. Clases: **HOST** (x86-64), **firmware AC791N** (ELF del CI),
**física** (ninguna: no se escribió el FM-1).

## 1. Bug corregido en el motor FM6 (afecta a cada nota)

`tests/fuzz_proj.c` con ASan+UBSan encontró, en `fm6_note_init()`:

```
firmware/src/fm6_core.c:524:36: runtime error: left shift of negative value -7     (seed 7)
firmware/src/fm6_core.c:524:36: runtime error: left shift of negative value -124   (seed 11)
```

`ol = (ol > 127 ? 127 : ol) << 5;` — el nivel de operador del FM6 (`fm6_scaleout() + fm6_scale_level()`) puede ser
negativo, y desplazar un negativo es UB. Es el motor más usado del instrumento: cada nota de cada preset FM6 pasa por
esta línea. El compilador puede hacer cualquier cosa con ese valor.

**Corrección (`2dd007cf`):** `ol = clamp(ol, 0, 127) << 5;`. La línea siguiente ya recortaba a 0, así que el sonido es
idéntico; desaparece la operación indefinida. Después: `fuzz_proj 20000 7` ok (2 099 importados), `fuzz_proj 60000 11`
ok (6 126 importados). **80 000 iteraciones sin un fallo.**

Ningún motor, preset, voz, pista, FX, secuenciador ni visualizador se tocó: el cambio es un recorte que ya se aplicaba
después.

## 2. Timing: notas que se cortan y acordes "arpegiados"

Se siguió la cadena real, con el código en la mano. Lo que sí está y lo que no:

| Paso de la cadena | Cómo está hoy |
|---|---|
| Tiempo del paso | `div_samples(P_SDIV)` por paso; `t->mic = ST_MICRO(s)` es **un valor por paso**, no por nota (`seq.c:2165`) |
| Notas del paso | `seq_step(t, s, period, skip)` entrega **todas** las notas del paso juntas; el microtiming desplaza el paso entero |
| Nota viva | `trk_note_on()` → `voice_alloc()` (12 voces compartidas) o la pila mono/legato |
| Nota apagada | `trk_note_off()` libera **todas** las voces de la pista con esa nota y `gate` alto |
| Con core 1 renderizando | el note-on/off se **difiere** a la cola del bloque siguiente (`voice_defer`), no se descarta ni se adelanta |
| Duración | `step_dur`/`GATE` del paso; el microtiming positivo lo alarga, el negativo acorta el paso *anterior* (`seq_early`) |

Con esa lectura, **el secuenciador no arpegia un acorde**: las notas de un paso comparten el mismo instante y el mismo
microtiming del paso. Tampoco hay, en el código, un corte que acorte una nota por debajo de su GATE.

No lo reproduje en este host: `chord_voicing_test` (*all passed*) y `audio_test` (*all passed*) pasan, y las pruebas
de carga multipista que corren aquí no muestran notas cortadas. **No declaro la causa.** Para decidirlo hace falta una
toma de la unidad: MIDI de un acorde de 4 notas + salida grabada, y el registro de `audio_lost`, `late` y
`fm1_mc_max_ticks` de esa sesión. Si el acorde se arpegia en la unidad y no en el host, la diferencia está en el
camino de entrada (USB/teclado) o en la carga, no en el scheduler.

## 3. Pruebas ejecutadas (HOST, este turno)

| Prueba | Resultado |
|---|---|
| `chord_voicing_test.c` | *voi: all passed* (SPREAD llega al menos una octava sobre la raíz) |
| `audio_test.c` | *audio: all passed* (la carga de CPU converge sin sesgo de redondeo) |
| `audio_sup_test.c` | 55 628 comprobaciones, 0 fallos |
| `fuzz_proj.c` ASan+UBSan 20 000/7 + 60 000/11 | limpio tras el arreglo (antes abortaba) |
| `fuzz_ed.c` ASan+UBSan 20 000/7 | *18 777 frames, 1 223 raw packets* |

No ejecutados aquí: `audio_stress` y `audio_quality` (necesitan `host_clock.h` y la referencia de CI ubuntu-24.04;
corren en `host tests`), el build AC791N y cualquier soak. **No se re-baselinizó ningún test.**

## 4. Recursos y regresiones

- El arreglo cambia un compare/select por `clamp()`, que ya está en la imagen; el delta exacto lo dice el ELF del CI.
- Sin cambios de algoritmo DSP, de voces, de FX ni de pistas. Los golden de audio no se tocan: el valor por entrada es
  el mismo.
- `core + unattributed` sigue **+78 B** sobre su tope, y `graph (the pages)` en 0 B libres: cualquier trabajo que sume
  código en esos dos módulos sigue bloqueado, como quedó dicho en las fases anteriores.

## 5. Riesgo residual

1. El síntoma del dueño (notas cortas, acordes arpegiados) **no está reproducido**: no hay causa demostrada y no se
   declara corregido.
2. La carga real de 6 pistas + 12 voces con FX simultáneos sólo se puede medir en la unidad o en `host tests` de CI,
   que no se ejecutó en este turno.
3. La validación física y el soak siguen pendientes.

## 6. Commits

- `2dd007cf` — `fm6_note_init`: recorte bajo cero antes del desplazamiento (UB), encontrado por el fuzzer.
- `ec41681e` — (fase 5) `comp_knob`/`shape_knob` con marco propio.
