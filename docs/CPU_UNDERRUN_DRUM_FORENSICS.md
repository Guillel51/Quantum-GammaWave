# CPU real, deadlines de audio, underruns y DRUM — forense (fase 4/10)

Fecha: 2026-12-28. Base: v3.6.10 (`4394875f`). Todas las cifras marcadas **TARGET** salen del artefacto
`ac791n-4394875f…` del run 52396559656 (`felucca.elf`, `felucca.dis`, `felucca.map`). Las marcadas **HOST** se
corrieron en este equipo con clang de llvm-mingw y UBSan. **No hay ninguna medición de la unidad FM-1 en este
documento**: lo que solo la unidad puede decir está en §7.

## 1. El deadline, y por qué una cifra estática no lo prueba

32 muestras a 44,1 kHz son **725 µs** por bloque; a 320 MHz son unos **232 000 ciclos**. Un conteo estático de
instrucciones en bucles no es un ciclo de reloj: mide el trabajo que el compilador emitió, y sirve para ver crecer
una ruta, no para decir que se cumple el plazo. La prueba del plazo es la unidad.

## 2. Medición estática del camino del bloque (TARGET)

`tests/target_budget.py` sobre `felucca.dis` de v3.6.10. Todos dentro de su presupuesto:

| ruta | coste | presupuesto |
|---|---|---|
| `BLOCK_PATH` (el bloque de mezcla y los eventos que corre) | 8 270 | 8 305 |
| `DRUM_PATH` (golpe, salida, IMAGE / SEND, bus) | 997 | 1 001 |
| `dx_run` (DRUM CLASSIC) | 427 | 427 |
| `dx_run_sn` (SNARE / CLAP) | 270 | 275 |
| `drum_mix` | 123 | 123 |
| `drum_out` | 18 | 17 |
| `fm1_alnk0_irq` | 127 | 127 |
| `fm1_timer5_irq` | 212 | 500 |
| `mix_block` | (en `BLOCK_PATH`) | — |

Presupuesto de CPU en host (clase HOST, `tools/budget.py`): **286 instrucciones/muestra mínimo, 1 056 de media,
1 574 máximo** sobre 69 presets. Es una cifra del host x86, no del AC791N.

## 3. Escenarios: qué se pudo correr y con qué

| escenario | clase | resultado |
|---|---|---|
| cinco motores, acordes densos, todos los buses | HOST (`audio_test`, `six_track_live_test`) | sin fallo; el guardia de carga libera una voz por episodio |
| DRUM con patrones densos | HOST (`drumx_test`) | todas las lane suenan, terminan, sin DC, bajo fondo de escala |
| 12 voces con robo | HOST (`audio_test`, `regress`) | sin fallo |
| cambio de preset bajo notas | HOST (`up_*`, `six_track_live_test`) | sin fallo |
| **cambio de motor bajo una nota** | HOST (`drumx_test`, caso nuevo) | ver §4 |
| MIDI entrante intenso | HOST (`midi_*`) | sin fallo |
| RATCH / ARP / automatización | HOST (`seq_*`) | sin fallo |
| FX activos | HOST (`fx_probe`) | sin fallo |
| UI animada durante la carga | HOST (`ui_work`, `ui_pixels`) | 7 601 cuadros idénticos |
| **peor bloque, P95, P99, excedencias en la unidad** | **unidad** | **no medido aquí** (§7) |

## 4. DRUM: lo que se investigó y lo que se encontró

Se revisó `dx_run`, `dx_run_sn`, `dx_layer`, `drum_render`, `drum_out`, `drum_mix`, `drum_side_ramp`,
`drum_side_add`, `drum_add`.

**Un caso que parecía un defecto y no lo es.** `dx_run_sn` divide por `v->gap` para las re-golpes del CLAP, y `gap`
solo lo escribe el disparo: una voz que suena como CLASSIC tiene `gap = 0`, y si el kit cambia a CLAP con esa nota
sonando, el módulo se ejecuta con `gap = 0`. Se probó con UBSan: **no hay división por cero**, porque la guarda
`v->age < 2u * v->gap` es falsa con `gap = 0` y la rama no se entra. Queda como caso permanente
(`tests/drumx_test.c`): una nota CLASSIC sonando, el kit pasa a CLAP, la salida sigue acotada y sin re-golpe.

**No se encontró un defecto de audio demostrable en DRUM.** El coste está en presupuesto y el render es idéntico
en cada corrida (los tests comparan propiedades y los demos se regeneran).

## 5. El contador de racha: dónde vive, y por qué ahí

`felucca_dbg.late` es un total: no distingue una mitad perdida cada tanto (un pico de carga) de una corriente que se
quedó atrás y siguió atrás, que es la que se oye como un ritmo roto. Se agregó el **máximo de mitades tardías
consecutivas**, y el primer intento lo puso como campo de `felucca_dbg` en `.noinit`. El `target build` de `cc3be06e`
lo midió y lo rechazó:

```
FAIL  modulo core + unattributed    xip  47372, cap  47360
FAIL  modulo graph (the pages)      xip 120084, cap 120064
```

Un campo de 4 B al final de una estructura en `.noinit` desplaza todos los símbolos que vienen después, y con ellos
los inmediatos de todo el código que los nombra: `graph` paga 26 B por un word que nadie tocó. Moverlo dentro de la
estructura no cambió un byte.

La versión que entra no crea símbolos nuevos en ventanas compartidas:

- el valor y la racha en curso viven en **`.bss`** (`fm1_audio_late_max`, `audio_late_run`, `audio_late_seen`), que es
  RAM y no cuesta XIP;
- el conteo son tres líneas **dentro de `audio_diag`**, la función que ya corre fuera del ISR una vez por mitad y que
  ya carga `late`: no hay función nueva, no se mueve `.ram_text` (una función ahí cambia el blob de arranque
  empaquetado y `graph` pagó 26 B por eso, medido dos veces) y el cuerpo de `fm1_alnk0_irq` no crece;
- se lee en la consola junto a `audio_late`, como **`audio_late_max`** (`console.c`, módulo `usb + midi`, 192 B libres).

Coste: un compare y dos stores por mitad renderizada; 12 B de `.bss`; 0 B de `.noinit`; el XIP de los módulos lo dice el
`target build` de este commit.

## 6. Tests

| test | qué comprueba | clase |
|---|---|---|
| `tests/drumx_test.c` (caso nuevo) | CLASSIC sonando + kit a CLAP: sin re-golpe, salida acotada, `gap` 0 | HOST, UBSan |

Corridos en este equipo: `drumx: all checks ok` (con su caso nuevo). El caso del contador de racha viajó con el cambio retirado y no está en el árbol.

## 7. Limitaciones, y lo que falta para cerrar el problema del dueño

Sin unidad no se puede decir nada de: peor bloque en el chip, P50/P95/P99, excedencias del deadline, mitades
tardías reales, ni el máximo consecutivo bajo carga. Esas cinco cifras son las que deciden, y el contador de §5
existe para que la próxima captura **las traiga**: `late`, `late_max`, `max_us` y `halves`.

## 8. Pendientes

1. Medir en la unidad los cinco escenarios de carga con `late_max` y `max_us` leídos por consola.
2. Si la unidad muestra rachas (no picos), el siguiente paso es el reparto de trabajo entre núcleos (`mc_split`) y
   no el DSP.
3. Coste por pista y por voz medido en el chip: hoy solo hay la cifra estática y la del host.
