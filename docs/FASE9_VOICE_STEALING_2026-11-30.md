# FASE 1/9 — robo de voces, motor de audio y lo que cambia de sonido

Fecha: 2026-11-30 · Base: `freebuff/1e2c3611dc2abd4a06dd898a`, commit `fb4cd501` (`v2.29.1`), árbol limpio al
empezar.

Clase de cada número de este documento, como exige `AGENTS.md`:

- **host x86-64**: las fuentes reales compiladas con `cc 13.3.0` (`tests/hostsim.c` incluye `voice.c`, `audio.c`,
  `fx.c`, `seq.c`, la matriz y los motores). No hay FM-1 en esta sesión.
- **AC791N**: no medido. Sin `JIELI_TOOLCHAIN` ni `AC79_SDK` no hay objeto, ni `pi32v2`, ni presupuesto estático
  (`tests/target_budget.py`), ni paquete. Queda pendiente y así se declara al final.
- Los renders dorados (`tests/golden.txt`) son host: el sonido de las fuentes, no del DAC de la unidad.

## 1. Qué se encontró en el código (no en la sospecha)

La política de víctimas vivía en dos funciones con criterios distintos (`quiet_tail`, `voice_victim`) y una tercera
puerta, la que un parte usa cuando su propia ventana está llena (`voice_alloc`). Los defectos concretos:

1. **`voice_victim` decidía la cuota justa antes que la audibilidad.** Dentro de la misma clase (release / copia
   UNISON / nota sostenida) comparaba `over` (la parte por encima de su cuota) y solo después la energía. Una parte
   una nota por encima de su cuota podía perder una nota sostenida y fuerte mientras en la parte vecina había una
   nota casi inaudible de la misma clase.
2. **La selección propia de `voice_alloc` no miraba el nivel.** Tomaba el release más viejo, o el sostenido más
   viejo distinto del bajo, sin comparar `env_out`; y su último recurso era el índice 0, fuera lo que fuera que
   sonara allí.
3. **Un release que acaba de empezar pesa menos que un sostenido, y aun así no se prefería.** No había ninguna regla
   de "nota recién pulsada" en el camino propio del allocator: su ataque bajo la volvía la víctima más barata.
4. **El fade de 6 bloques existía, pero el robo en el mismo slot no lo usaba.** Cuando la víctima era del mismo
   parte, `voice_start` reiniciaba la voz conservando envolvente y fase, pero **el pitch saltaba en una muestra**.
   Eso es lo que se oye como corte seco: no hay click de amplitud, hay discontinuidad de frecuencia/timbre.
5. **El guardián de sobrecarga (`shed_voice`, `audio.c`) elegía la nota más quieta, que es la que acaba de empezar.**
   Dos mitades por encima del 80 % podían quitar la tecla recién pulsada en vez de la nota vieja que la rodea.
6. **La protección del bajo solo existía en POLY y solo al robar a otra parte.** MONO/LEGATO/UNISON quedaban
   protegidos por construcción (solo `i > 0` es candidato), lo cual está bien, pero no había ninguna prueba que lo
   fijara junto con el resto de la política.

Nada de esto se dedujo del histograma de una canción: son las ramas del código, y cada una tiene su comprobación
nueva en `tests/voice_steal_test.c`.

## 2. Qué se cambió

### 2.1 Una sola escala de coste (`voice_victim`, `voice.c`)

El comparador, en este orden y documentado en el código:

1. **clase**: release (1) < copia extra de UNISON o voz que dejó un cambio de modo/cap (2) < nota sostenida que no
   es el bajo del acorde (3). El bajo de cada parte y el lead de MONO/LEGATO/UNISON **no son candidatos**;
2. **frescura**: una nota pulsada hace menos de 4 bloques (~2.9 ms) no se toca si hay otra;
3. **audibilidad**, en cubos de `energía >> 10` (`env_out × nivel de pista`): una nota inaudible va siempre antes
   que una audible, diga lo que diga la cuota;
4. **cuota justa** (la parte por encima de su reparto par da primero), que así solo decide entre voces que suenan
   parecido — el objetivo de la regla 3.9 se mantiene y deja de contradecir a la 3;
5. **energía exacta y edad**, para que la respuesta sea determinista.

Los slots en `stage == 4` (fundiéndose) se saltan: volver a matarlos solo alargaba el corte y contaba un robo que
no existe.

### 2.2 La ventana propia también elige por coste (`voice_alloc`)

Cuando la parte no tiene slot libre y el pool está lleno, ahora prueba en este orden: **un slot ya en fade**
(su presupuesto ya está pagado, y tomar ese slot no necesita otro kill — ver 2.4), **el release más silencioso**,
**el sostenido más silencioso que no sea el bajo**, con la frescura y la edad como desempate. Si no hay nada que
tomar (una parte de un solo slot cuyo único sonido es el bajo) **devuelve 0 y la nota se cuenta como denegada**;
antes cortaba a ciegas el índice 0.

### 2.3 El robo en el mismo slot ya no salta de pitch (`voice_start`)

Cuando la víctima es una voz que está sonando y se reinicia con otra nota, en POLY y sin GLIDE, la nota nueva
**arranca en el pitch viejo y llega al nuevo en dos ticks de control** (~1.5 ms a `CTL` 32, 44.1 kHz) usando el
mecanismo de glide que ya existía. Se conservan, como antes, la envolvente y las fases de los osciladores: no hay
paso de amplitud ni reinicio de fase, y la nota está en su altura al terminar su primer bloque. MONO, LEGATO,
UNISON, los motores de golpes (DRUM) y un GLIDE real no pasan por esta rama: su carácter no cambia.

Esto es lo único que cambia los renders dorados: **55 de 320** hashes, todos ellos escenas donde una parte POLY
reutiliza un slot sonando. Se actualizaron con `GOLDEN_UPDATE=1` y se volvió a correr: 0 cambiados, 0 perdidos.

### 2.4 El fade paga, no se duplica

`voice_reuse` vuelve a pedir `voice_room` cuando el slot elegido está en `stage == 4`. La razón se midió: un slot
en fade **no cuenta** en `voices_busy()`, así que revivirlo sí añade una voz al presupuesto; sin esa llamada
`tests/regress.c` leyó **13 voces sobre un presupuesto de 12** (`chk_retrigger_budget`, `chk_budget`). El
comentario del código ahora dice por qué, para que no se vuelva a "arreglar" en la dirección equivocada.

### 2.5 El guardián de CPU no se lleva la nota nueva (`audio.c`)

`shed_voice` salta las notas frescas (`v_fresh`, la misma regla del allocator) y solo las acepta si no queda nada
más. Sigue prefiriendo un release al sostenido, y el sostenido más silencioso, con la edad como desempate. El
gobernador de carga (`load_tight`, 65 %) sigue sin cortar colas: eso ya se había corregido en v1.5.17 y esta fase
no lo revierte.

### 2.6 Lo que **no** se tocó

- `NVOICE` sigue en 12; `VPOOLN = NVOICE + NPART`; `VDEAD` intacto. Ninguna voz, byte de RAM ni estado nuevo:
  `voice_t` mide lo mismo que antes.
- No se añadieron buffers, colas ni tablas. El rediseño es selección y rampas sobre el estado existente.
- El filtro, los motores, el mezclador y los buses no cambiaron: no se encontró un camino caliente que
  justificara tocarlos sin una medición que lo demostrara, y la medición de esta sesión (host, ruidoso) no
  distingue mejoras de microoptimización.

## 3. Mediciones (host x86-64)

`tests/alloc_bench.c`, cinco corridas antes y cinco después, mismo compilador y banderas (`-O2`), 2000 × 12
note-ons:

| medida | antes (mediana de 5) | después (mediana de 5) |
|---|---|---|
| la misma nota otra vez | 79.5 ns | 67.4 ns |
| nota nueva con el pool lleno | 183.3 ns | 170.1 ns |
| nota nueva con slots libres | 186.6 ns | 164.3 ns |

El rango de las corridas fue 156–222 ns antes y 156–176 ns después: este host (VM compartida) varía ±20 % entre
corridas, así que la lectura honesta es **"sin regresión medible"**, no "24 % más rápido". La selección nueva
compara energía y frescura con valores guardados en locales (una lectura por slot, no seis), que es lo que
mantiene el coste donde estaba.

`tests/poly_six_test.c` (escena completa, host): 12 voces con FX, media 10.4 µs/bloque contra el deadline de
725 µs — igual que antes dentro del ruido (la corrida previa dio 10.0).

`tests/audio_stress.c 8` (host): 0 muestras no finitas, 0 saltos > 0.5, 0 pasos por encima del límite.

`tests/regress.c`: 320 renders, **0 health failures**, **0 voice/routing checks failed**, 0 crashes. La única
falla es la puerta de CPU por ns de este host (`median 188–199 % de la base`), que **también falla con el árbol
sin tocar**: la calibración de `tests/cpu_ns_baseline.txt` no corresponde a esta VM. Se reporta como no medida,
no como pasada.

## 4. Pruebas añadidas

`tests/voice_steal_test.c` (registrado en `tests/run_tests.sh`, host x86-64), 40 comprobaciones:

- **A** 12 voces simultáneas: 6 partes × 2, sin robos, sin denegaciones.
- **B** saturación: 24 notas en 12 voces, el pool nunca pasa de 12, nada denegado mientras hay algo que robar,
  contadores por parte cuadran con `voice_kills`.
- **C** robo repetido: 60 rondas sobre el pool lleno, presupuesto estable, el lead MONO conserva nota y pitch,
  ninguna parte queda a cero, y después de All-Off todo libre.
- **D** releases largos: con dos colas sonando (una audible, una casi muda) la nota nueva se lleva **la inaudible**
  y las diez notas sostenidas sobreviven.
- **E** acorde y fundamental: el bajo del acorde (además el más flojo, a propósito) sigue sonando tras ocho notas
  más sobre el pool lleno.
- **F** MONO y LEGATO: veinte notas de otras partes no les quitan la voz ni les mueven el pitch.
- **G** UNISON: la nota nueva se lleva una copia extra, no el lead.
- **H** sustain (CC64): con el pedal abajo una tecla soltada sigue retenida y protegida; al subir el pedal entra en
  release.
- **I** MIDI y ARP: 16 notas MIDI y una frase de ARP sobre el pool lleno nunca exceden el presupuesto; All Notes
  Off y All-Off dejan todo limpio.
- **J** sin click: el robo en el mismo slot conserva `env_out` y la fase, arranca en el pitch viejo con rampa y
  llega al nuevo en dos bloques; el bloque del robo no es un salto de nivel contra el anterior.
- **K** conservación: cuarenta rondas y All-Off dejan todos los slots inactivos, sin fades colgados, y cada kill
  está contado por parte.

También se corrieron, verdes, `poly_voices`, `poly_stress`, `poly_six`, `poly_report`, `poly_parts`, `poly_test`,
`voice_defer`, `audio_stress`.

## 5. Regresiones y pendientes

**Regresión de sonido aceptada y documentada:** 55 renders dorados cambian porque un robo POLY en el mismo slot
ahora desliza el pitch ~1.5 ms en vez de saltar. No se cambió ningún dorado para ocultar una diferencia: con la
rama desactivada, los 320 hashes vuelven a coincidir exactamente; con ella, solo esos 55. `tests/golden.txt`
actualizado y verificado dos veces.

**Pendiente, bloqueado por entorno:**

- **AC791N**: sin `JIELI_TOOLCHAIN`/`AC79_SDK` no hay compilación al target, ni presupuesto estático de
  instrucciones (`tests/target_budget.py`), ni medición de RAM/CPU de la unidad. No se afirma nada de la unidad.
- **Paquete y sincronización de artefactos**: sin build de target no hay `.fwsc`, ni manifiesto, ni hashes nuevos;
  el emulador WASM tampoco se puede reconstruir aquí (`emcc` ausente). Por eso **no** se publica release ni se
  toca `site/`/`release/`: los artefactos siguen sirviendo `v2.29.1` y este cambio queda "sin publicar".
- **Presupuesto de voces**: no se toca. Subir `NVOICE` exigiría RAM libre y CPU reales del AC791N; no hay
  evidencia de esta sesión para justificarlo.
- **Releases muy largos**: la cola más larga del instrumento (`P_REL` 127) tarda ~1.5 s en caer 40 dB; el
  allocator la prefiere por energía, pero no hay una prueba de escucha. Queda como validación musical en unidad.
- **Crossfade real**: no se implementó porque exigiría un slot extra sonando durante el fade (RAM y CPU no
  disponibles). La alternativa implementada —rampa de pitch sobre el mismo slot, con envolvente y fase
  conservadas— es la que cabe en el presupuesto actual. Si en el futuro se libera un slot, el punto de extensión
  es `voice_alloc` / `voice_start` y la prueba J ya mide el contrato.
