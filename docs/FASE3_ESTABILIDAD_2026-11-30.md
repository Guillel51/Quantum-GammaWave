# FASE 3/9 — Estabilidad, crashes y pantallas rojas (2026-11-30)

Estado: **implementado y probado en host x86-64**. Sin build AC791N, sin unidad física: nada aquí afirma
comportamiento en el FM-1. Base: `60ebc6a6` (FASE 1 + FASE 2 integradas) más los cambios de esta fase.

## 1. Qué se investigó, y qué se encontró

Punto de partida del encargo: crashes aleatorios y pantallas rojas durante el uso normal, con una pantalla
(`vec`, `pc`, `emu`, `dbg`, `rets`) que no permitía nombrar la causa.

Lo que el código y las pruebas mostraron:

- **La pantalla roja no decía nada legible.** Cinco palabras en hexadecimal y un reinicio a los 4 s. El
  registro de crash ya guardaba más de lo que mostraba: `etm[4]` (la traza de saltos), `psr`, `icfg`,
  `uptime_ms`, `early` y la cuenta. Nunca se veían, y no había forma de saber si el fallo fue stack, bus,
  límite de escritura, límite de PC o una interrupción. `console.c` (`crash`) imprimía lo mismo, sin decodificar.
- **Un watchdog reset era invisible.** `P3_RST` bit 2 dice que el último reset lo hizo el WDT (un cuelgue, no una
  excepción), y las migas de pan del bucle principal (`felucca_dbg.stage/page/home`) se conservaban en
  `.noinit`, pero nada las juntaba: quien veía "se reinició solo" no tenía ni la causa ni el punto.
- **Un fallo dentro del reporte borraba el reporte.** `fm1_fault_c` incrementaba `in_fault` y reiniciaba de
  inmediato; el primer registro quedaba escrito pero la pantalla no llegaba a verse y no quedaba marca de que
  el reporte mismo hubiera fallado.
- **El estado por voz cruzaba motores.** En `engine_block` (voice.c) un cambio de motor mataba las voces
  (`active = gate = 0`), pero `voice_t.s[]` — los filtros, el split del tilt, el bloqueador de DC, cada motor
  con su propia escala — sobrevivía y lo heredaba el motor nuevo. `wt_note_on` dice explícitamente "el filtro y
  el tilt se quedan" (`engine_t.keep`), que es correcto para un re-disparo **dentro** del mismo motor y no para
  uno distinto. Con un estado de 10⁷ entrando en un producto Q15, la multiplicación sale de `int32`.
- **Tres overflows con signo más, alcanzables desde los controles.** Los polos del ruido rosa (reales 0.9977)
  llegan a 10⁷ con entrada fuerte y `b0 * 32690` salía de `int32`; el `drv` del wavetable
  (`(s >> 2) * (drive >> 2)`) y el `tilt` podían hacer lo mismo con un estado grande; y el ramp de ganancia del
  aditivo desplazaba a la izquierda un valor negativo (`g0 << 5`), que en C es comportamiento indefinido.
  Ninguno es un acceso inválido: son aritmética indefinida, y en un compilador distinto pueden dar otra cosa.
- **Lo que se revisó y NO mostró un defecto de concurrencia:** el segundo núcleo solo renderiza dentro de su
  trabajo de mailbox y `mix_block` espera (`fm1_mc_wait`) antes de volver, así que la UI (contexto principal,
  fuera del ISR) nunca escribe `trk[]` mientras el núcleo 1 lo lee. `fm1_mc_hold` es definitivo, no una barrera
  temporal, así que "parar el core 1 un momento" no es una primitiva disponible; no se añadió una. El
  watchdog se alimenta en el bucle principal y en las operaciones largas (consola, editor, backup, OTA, UI);
  no se encontró un camino que lo deje sin comer.

## 2. Correcciones

| # | Archivo | Cambio |
|---|---------|--------|
| 1 | `firmware/src/voice.c` | Al cambiar de motor, el estado `v->s[]` de las voces que se matan se limpia con ellas: ningún motor hereda la escala numérica de otro. |
| 2 | `firmware/src/dsp.c` | `mulq15_wide(a, b)`: el mismo `(a*b)>>15` partido por 32768, exacto y sin salir de `int32` cuando `a` no es Q15 (el factor acotado va en `b`). |
| 3 | `firmware/src/eng_noise.c` | Los tres polos rosa usan `mulq15_wide`. |
| 4 | `firmware/src/eng_wavetable.c` | El tilt multiplica con el factor acotado y la diferencia limitada; `s` se acota a cuatro escalas completas antes del `drv` y del SVF, que asumen una muestra y no un estado. |
| 5 | `firmware/src/eng_additive.c` | `g0 * 32` en vez de `g0 << 5` (desplazamiento de un negativo). |

`tests/golden.txt`: **3 de 320 renders cambian, y solo los de NOISE** (`05_REACTOR`, `19_BIT_SWARM`,
`20_META_DUST`). Es el cambio 3: su aritmética anterior era overflow con signo, es decir indefinida. Medido con
una sonda temporal sobre los tres presets antes y después: **RMS y pico idénticos** (0.04843 / 0.1200,
0.02577 / 0.0817, 0.04088 / 0.1303), y las comprobaciones de salud de `regress` pasan (0 fallos de salud,
0 notas fuera de +40 %). El timbre de esos tres ruidos debería escucharse en una unidad; aquí solo se afirma
que el nivel y la salud no cambiaron y que la aritmética dejó de ser indefinida.

## 3. Diagnóstico nuevo

- `firmware/hal/fm1_crash.h`: el registro (`fm1_crash_t`) vive aparte del controlador de interrupciones, con
  campos nuevos `core`, `nested`, `stk_used`, `stage`, `page`, `home`, `reset`, y un anillo de 4 registros
  (`fm1_crash_log`) que sobrevive al reinicio.
- `firmware/src/crash_info.h`: decodificador puro (probado en host). Prioridad de causa: límite de stack
  (EMU bit 3) > límite de escritura > límite de PC > bus inválido > MMU > interrupción > sin bits. Nombres de
  vector (`CPU EXCEPTION`, `ALNK0 (AUDIO)`, `TIMER5 (SCAN)`, …) y del reset (`WATCHDOG`, `SOFT`, `POWER-ON`, …).
- `firmware/hal/fm1_stack.h` + `main.c` (en `cstart`): las dos pilas se pintan una vez al arrancar hasta el `sp`
  de ese momento. Lo que queda del patrón es el margen libre; lo usado se guarda en el registro de crash
  (`stk_used`) y se consulta con el comando `stack` de la consola. Una pantalla roja con stack ahora dice
  cuánto se había usado *antes* del fallo, no solo que se salió.
- Pantalla roja en dos páginas (3.5 s cada una, después reinicia como siempre): causa en palabras, vector, core,
  `stage`/`page`, `pc`, `rets`, `emu`/`dbg`, `sp`, stack usado/total con porcentaje, `boot`/uptime/`early`,
  reset; la segunda página, `etm0..3`, `pc/rets`, `page/home`, `psr`/`icfg`, y "NOT A NORMAL SCREEN".
  Si el reporte mismo falló, la primera página lo dice (`REPORT FAULTED n`).
- Consola: `crash` imprime la causa decodificada, los seis campos, la traza, las migas y los últimos cuatro
  registros (`FAULT`/`HANG`); `stack` imprime usado/total de cada pila con aviso al 90 %.
- Un reset por watchdog se registra como `HANG (WDT)` con `vec = 0xFFFFFFFF`, la etapa y la página donde estaba
  el bucle principal, así que tras el reinicio `crash` contesta "se colgó aquí", que antes no existía.

## 4. Pruebas

- `tests/crash_report_test.c` (nuevo, host): prioridad de causas por bit y por core (el bit 13 es límite de
  escritura en el core 0 y no lo es en el core 1), nombres, los seis campos en orden, el anillo de 4 registros y
  el escaneo del patrón de pila. Pasa.
- `tests/churn_test.c` (nuevo, host, emulador, **ASan + UBSan estrictos**): 150 iteraciones en la suite (300 en
  la corrida de desarrollo, con **132 cambios de motor efectivos**) de nota sonando + cambio de motor + preset +
  modo de voz + modelo de FX + bend/sustain/CC + cambio de programa, 32 muestras por iteración y 512 cada 8 para
  que el fade llegue al cambio. Comprueba estructura (motor pedido/renderizado, preset dentro de la biblioteca,
  modo y pan) y muestras (finitas, bajo el techo). Pasa limpio.
- `regress`: 320 renders, 3 cambiados (los NOISE de arriba, intencionados), 0 fallos de salud, 0 de voces/rufado,
  1 fallo de presupuesto de CPU — el mismo que ya fallaba en `f8d4551e` (gate de mediana del host, no de esta fase).
- `audio_stress 1` con ASan/UBSan: pasa (todas las comprobaciones).
- `tests/tilt_test.c` medía el coste del tilt con `clock()`, que en este contenedor avanza de 10 ms en 10 ms:
  un solo paso impreso como 1 562.5 ns por muestra hacía fallar una puerta de 60 ns al azar (falló en la corrida
  completa). Ahora mide `CLOCK_MONOTONIC` sobre la mejor de tres ventanas de 1 000 bloques, con la misma puerta:
  8 de 8 corridas dentro de ±37 ns. La puerta no se relajó.
- `console.c` no se compila en el emulador; se comprobó con `-fsyntax-only` sobre el TU del emulador y los únicos
  errores son símbolos HAL que ese TU no tiene (`fm1_lcd_timeouts`, `fm1_in_stat`, `FM1_GAP_BINS`, …): **ninguna**
  de las funciones nuevas (decodificación, `stack`, los cuatro registros) aparece en un error.

## 5. Lo que NO se probó, y lo que está bloqueado

- **La pantalla roja nueva no se vio dibujada.** Ni en la unidad ni en el emulador (el emulador no tiene ruta de
  fallo): el texto largo, el ancho de las líneas y el contraste están sin comprobar visualmente. Es lo primero a
  revisar en la unidad.
- **El camino de fallo real** (`fm1_vec.S` → `fm1_fault_c` → `fm1_fault`) no se ejecutó: no hay forma de lanzar
  una excepción del EMU/DBG en host. Lo probado es el decodificador, el registro y el anillo, no la captura.
- **El watermark de pila** se probó como función (patrón y escaneo); los límites reales (`_ustack_lo/_sstack_lo`)
  solo existen en el link del AC791N, así que "cuánta pila usa el firmware" sigue sin número.
- **Build AC791N ausente**: sin `JIELI_TOOLCHAIN` ni `AC79_SDK` en esta VM no hay `.fwsc`, ni mapa de link, ni
  `target_budget.py` ejecutable, ni RAM/estática medidas. **No hay paquete que firmar ni release que publicar**:
  publicar un sustituto sería exactamente lo que estas fases no hacen.
- **Unidad física**: no hay FM-1. Ninguna afirmación de comportamiento en hardware en este documento.

## 6. Pendientes que deja esta fase

1. Oír los tres presets NOISE en la unidad y decidir si el timbre nuevo es el que se quiere (la aritmética es
   ahora correcta; el sonido anterior era indefinido).
2. Cuando haya build, medir pila y `POOL_END - pool_top` y comprobar que el primer `stack` en reposo y bajo carga
   deja margen suficiente; si no, ajustar el tamaño en `app.ld` con el número delante.
3. Ver en la unidad la pantalla roja (dos páginas) y el `HANG (WDT)` tras un cuelgue provocado con el WDT armado.
