# Fase 10/13 — DSP, DRUM, mezcla, FX y underruns

Fecha: 2026-12-29. Versión que entrega: **ninguna; el firmware queda en v3.6.16**. Esta fase no conservó ningún
cambio de firmware: lo que entrega es la auditoría de integridad del audio, el perfil del DRUM con la clase de cada
número, el intento de optimización medido y descartado, el diseño del control de transientes como candidato y las
puertas corridas en este host.

Clases de medición (AGENTS §4):

| Clase | Qué es |
|---|---|
| **AC791N estático** | instrucciones del desensamblado del build de destino (`build/felucca.dis`, ELF de `0c9c5565`), con la regla del presupuesto (bucle ×4 por nivel, divide ×9) y la frecuencia de la ruta (bloque 1 378 Hz; por muestra 8 269 Hz). Lo da `tools/cpu_profile.py`. **No es tiempo.** |
| **HOST dinámico** | `tools/budget.py` (instrucciones por muestra, x86-64) y los tests de host con reloj simulado. |
| **WAV de host** | los 25 WAV de `drumx_test` por SHA-256. Igualdad de muestras en este host, no en la unidad. |
| **unidad** | **no hay**. Ningún número de este documento es una medida del FM-1. |

## 1. Continuidad: lo que la fase 5/12 dejó y lo que no se repite

La fase 5 midió el candidato de MORPH sin divisiones en los extremos y lo revirtió porque `DRUM_PATH` lo mide como
pérdida (`1104` con presupuesto `1001`): una comparación y una rama **por parámetro dentro del bucle** del kit cuestan
más en el modelo que las divisiones que ahorran. **No se repitió esa forma.**

Lo que sí se midió ahora, sobre el ELF de v3.6.16, cierra la pregunta que la fase 5 dejó abierta. El lazo del kit es
`q[i] = a[i] + ((b[i] - a[i]) * morph) / 127` y el divisor es **constante**, así que el compilador ya lo convierte en
multiplicación y desplazamiento: en la imagen, `dx_run` tiene **1 divide** y `dx_run_sn` **2** — no cinco. Las
"divisiones por parámetro" del documento anterior no existen como divisiones en el código que corre.

Con eso, el candidato que quedaba en la lista ("resolver el kit al cargar, no por bloque") queda medido y **no entra**:

- Lo que se ahorraría por bloque y por carril que suena: 5 multiplicaciones y desplazamientos.
- Lo que costaría: una clave por carril (MORPH del bloque, tres offsets y la generación del kit), su comparación por
  bloque, una tabla resuelta de 5 valores por carril en RAM y el camino de invalidación. Un solo caso de invalidación
  mal puesto suena con el kit viejo, y este host no tiene un test que lo cace si el cambio no toca los WAV.
- En números: 5 operaciones × 8 carriles × 1 378 bloques/s ≈ 55 k por segundo, muy por debajo de lo que cualquier
  medida disponible puede resolver.

Queda escrito, no implementado. Volvería con un `cpu2_job_us` por bloque en la unidad o con un banco de host que
cuente instrucciones de la ruta del golpe con la caché dentro.

## 2. Integridad del audio: qué hay, medido en código y en host

La fase pide separar corrupción de muestras, discontinuidad, clipping, underrun y pérdida de eventos. Esto es el
estado de cada mecanismo, leído en el código de v3.6.16 y con las puertas de host corridas hoy (§6).

| Mecanismo | Estado en el código | Clase de la comprobación |
|---|---|---|
| Doble buffer `abuf` | `abuf[2 * HALF_WORDS]`, `aligned(4)`; el ISR escribe la mitad libre y la confirma **antes** de renderizar (1.2.1-GW) | lectura de código |
| Orden de mitades | `fm1_audio_free_half()` + `audio_last_half`: la misma mitad dos veces seguidas cuenta `audio_lost` y no repite 2.9 ms rancios | `tests/audio_test.c` (host) |
| Bloque tardío | `felucca_dbg.late` cuando el DMA avanzó durante el render | `tests/audio_test.c` (host) |
| Underrun / sobrecarga | dos mitades lentas seguidas → `shed_req` → `shed_voice()`; un pico suelto no descarta voz (0.6.19) | `tests/audio_test.c` (host) |
| Alineación | `abuf` 4 B; el DAC toma palabras de 32 bits | lectura de código |
| Caché / coherencia | no aplica a `abuf`: lo escribe el ISR y lo lee el DMA sin pasar por caché de datos en este SoC | lectura de código |
| Saturación | `dx_run_sn` remata en un clipper cúbico a 2× la tasa; el mix pasa por la rodilla y el limitador | `drumx_test` (host, CLIP 100 nunca pasa de fondo de escala) |
| Clamps de los filtros | cuatro estados de `tsvf` más dos del filtro superior, por muestra: impiden que un filtro inestable sature el bus | `drumx_test` (host) |
| Voice stealing | el desalojado se desvanece en ~4 ms; el guardia cuenta una vez por petición | `tests/audio_test.c` (host) |
| Mezcla de buses | `mix_block` limpia 7 buffers y suma por etapas (buses de un bloque atrás, partes, vueltas, master) | lectura de código; fusionar cambia el redondeo entero |
| Escrituras concurrentes | el render corre en el ISR de ALNK0 con TIMER5 anidando desde su primera línea; `st_erase` silencia ambas mitades con las IRQ cerradas | lectura de código |
| Cambio de preset mientras suena | `trk_preset_changed` (59 ponderadas AC791N por cambio); el golpe que ya suena sigue con los valores que copió | **no verificado**: hace falta oírlo o un banco que lo compare |
| Eventos fuera de bloque | secuenciador y MIDI entran por `events_block`; el USB/UART corre a 2 kHz desde el tick | lectura de código |

Lo que **no** se puede decir con esto: si en la unidad hay un click, un bloque tardío o un underrun. Los contadores
para verlo ya están en el firmware (`audio_lost`, `late`, `audio_max_us`, `shed_count`, y `fx`/`cpu2` en ABOUT); lo
que falta es la unidad.

## 3. DRUM: el perfil, por función y por clase

AC791N estático sobre el ELF de v3.6.16 (`tools/cpu_profile.py`, `--top 300`):

| Función | instrucciones | en bucles | divides | coste | por | reparto del modelo |
|---|---|---|---|---|---|---|
| `dx_run` (CLÁSICO, media tasa) | 1 080 | 396 | **1** | 428 | golpe y bloque | 0.8 % |
| `dx_run_sn` (SNARE / CLAP, tasa completa) | 777 | 322 | **2** | 371 | golpe y bloque | 0.7 % |
| `drum_mix` | 162 | 90 | 0 | 123 | bloque | 1.4 % |
| `drum_render` | 238 | 10 | 0 | 10 | bloque | 0.1 % |
| `mix_block` | 269 | 113 | 0 | 113 | bloque | 0.2 % |
| `fx_run` | 1 146 | 674 | 2 | 861 | bloque | 1.6 % |

`drum_add`, `drum_out`, `drum_side_ramp` y `drum_side_add` **no tienen símbolo propio en la imagen**: son estáticas
inlineadas en `drum_render` / `drum_mix`, así que su coste ya está contado allí. Por carril: 8 carriles × 1 378 Hz =
11 k golpes/bloque potenciales, cada uno con su `dx_run` o `dx_run_sn` (uno de los dos, nunca los dos: los elige
`DXX_MODEL`). El golpe de SNARE/CLAP cuesta el 87 % de un CLÁSICO en el modelo y ninguno de los dos lleva división por
muestra.

Con esto, el camino más caro que queda en el DRUM no es la aritmética por muestra sino `drum_mix` (162 instrucciones,
90 en bucle, 123 ponderadas por bloque) y las dos divisiones **por bloque** de `dx_run_sn` (`hold` y `depth`/`gap`).
Una tabla de 128 entradas las quitaría, y no cabe: `graph (the pages)` está en su tope desde v3.6.14.

## 4. Mezcla y DSP: lo que se miró y no se tocó

- **`clamp()` de los filtros por muestra** (`dx_run_sn`, seis estados por muestra): es lo que impide que un filtro
  inestable sature el bus. Quitarlos cambia el comportamiento exactamente en el caso para el que están.
- **`dv_kb()` con argumento variable** (SNARE/CLAP y el release del DUCK): tabularlo son 128 entradas de XIP y
  `graph (the pages)` no tiene un byte libre.
- **Bajar la tasa de `dx_run`** (hoy media tasa desde 0.6.17): es identidad sonora.
- **`dx_run` a `.ram_text`, `-Os`, inline forzado**: prohibido sin medida, y `-Os` además mete divisiones.
- **Fusionar los recorridos de `mix_block`**: cambia el orden de las sumas y con enteros cambia el redondeo; no entra
  sin igualdad byte a byte y no la hay.
- **Precomputar coeficientes de envolvente fuera del ISR**: las envolventes del DRUM ya se calculan **por bloque** y se
  rampan dentro; lo de `fx` (`pfx_block`, 20 181 ponderadas) es un modelo del anidamiento, no un número de reloj, y
  mover esa preparación fuera del ISR cambia cuándo se lee el parámetro.

## 5. Control de transientes del bus DRUM: diseñado, medido y **no** implementado

Diseño: un ajuste global de ataque para el bus DRUM (0 = neutro), aplicado sobre la rampa de amplitud que
`drum_mix` ya recorre por bloque — sin buffer nuevo y sin trabajo por muestra (dos operaciones en la rampa existente,
~6 ponderadas AC791N por bloque, un 5 % de `drum_mix`).

No entra por dos motivos, y ninguno es el coste:

1. **Es un parámetro nuevo.** El formato de preset es fijo por longitud y hay un rango asignado por parámetro; un
   ajuste global del bus DRUM necesita un hueco que el formato no tiene, y eso cambia el preset guardado. La fase
   prohíbe tocar presets sin autorización. Con valor neutro por defecto los 25 WAV no cambiarían, pero el byte de
   preset sí.
2. **Medirlo pide oído.** El efecto es un ataque más o menos duro; este host puede medir RMS y pico, no si un golpe
   suena mejor.

Queda como candidato con su diseño, su coste y su condición: cuando haya una ranura de parámetro autorizada y unidad
para escucharlo.

## 6. Calidad: lo corrido hoy en este host

| Puerta | Resultado |
|---|---|
| `tests/drum_wav_test.py` (los 25 WAV de DRUM por SHA-256) | **25 de 25 idénticos** |
| `tests/drumx_test` (carriles, MORPH, PITCH, choke, mutes, PNCH/DUCK/CLIP, demos) | **0 FAIL**, exit 0 |
| `tests/audio_test` (ISR real con DMA simulado: sobrecarga, late, lost, shed, arranque) | **0 FAIL**, exit 0 |
| renders dorados de todos los motores (`tests/regress`) | no compila en este host (`sys/resource.h`); **sólo CI** |

RMS, pico, DC y clipping por carril ya están dentro de `drumx_test` (pico arriba de −30 dBFS, nunca a fondo de
escala, DC bajo el 2 % del pico, fin de la voz dentro de 3 s); el ataque y el release con el choke y con FADE. Lo que
no hay es una comparación de **continuidad entre bloques** con carga simultánea: es el hueco más grande que deja esta
fase, y con el código sin tocar no hay nada que esa prueba pudiera reprobar.

## 7. Carga simultánea

| Escenario | Lo que hay | Clase |
|---|---|---|
| Cinco partes, doce voces | `tools/budget.py`: media 1 056 instrucciones/muestra sobre 69 presets | HOST dinámico |
| DRUM a ocho carriles con golpes | `dx_run` 428 / `dx_run_sn` 371 ponderadas por golpe y bloque; `drum_mix` 123 por bloque | AC791N estático |
| FX completos | `fx_run` 861 ponderadas por bloque; `pfx_block` 20 181 (modelo del anidamiento) | AC791N estático |
| MIDI, secuenciador, UI | `events_block` 7 946; la UI corre fuera del ISR | AC791N estático |
| Underruns, bloques tardíos, P99, latencia de controles | **no medible sin unidad**; el emulador tiene su propio reloj | — |

No se declara mejora: no hay cambio de firmware, así que no hay nada que haya mejorado. Y una prueba aislada no
sería prueba.

## 8. Lo que queda, nombrado

1. **Unidad**: peor bloque, P99, bloques tardíos, underruns, clicks al cambiar preset sonando, latencia del mailbox.
   Los contadores ya están (`audio_lost`, `late`, `audio_max_us`, `shed_count`, `cpu2_revives`).
2. **Banco de continuidad** en host: un render con carga simultánea que compare la junta de bloque contra el interior
   del bloque. Necesita un criterio que no confunda un ataque de DRUM con un click; queda diseñado, no escrito.
3. **Tabla de `dx_run_sn`** para las dos divisiones por bloque: 128 entradas, sin hueco en `graph (the pages)`.
4. **Ataque global del bus DRUM**: ranura de parámetro autorizada + unidad para escucharlo (§5).
