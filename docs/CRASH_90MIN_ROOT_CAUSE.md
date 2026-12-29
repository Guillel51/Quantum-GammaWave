# P1 — causa raíz del cuelgue a los ~90 minutos: qué está demostrado y qué no (2026-12-29)

Estado del árbol al empezar: `main` en `b89b547b` (v3.6.12), última release publicada `v3.6.9` (la v3.6.10–v3.6.12 no
llegaron a publicarse: el pipeline las dejó en `host tests`). Firmware que el propietario está probando: v3.6.9, que
mejoró mucho, con un cuelgue que sigue apareciendo pasada la hora y media.

**No hay release en esta fase y no hay cambio de firmware**, porque lo que se corrige acá es una regla y lo que se
demuestra es un defecto cuyo arreglo todavía no se midió contra los topes. Preferí dejarlo escrito antes que empujar
un cambio sin medir (pasó dos veces esta semana y las dos se revirtió).

## 1. Árbol de causas, con lo que la evidencia sostiene

```
cuelgue sin pantalla (v3.6.9, ~90 min)
├── A. reloj: TIMER4 24 MHz en 32 bits, envuelve cada 178.96 s
│   ├── comparaciones con signo o absolutas ............ DESCARTADO en este árbol (test nuevo, 0 sitios)
│   ├── esperas sin techo sobre el reloj ............... DESCARTADO (hal/fm1_wait.h, todo con techo)
│   ├── alimentar el watchdog dentro de una espera ..... DESCARTADO (console.c ya tiene tope; test nuevo)
│   └── marcas de tiempo de 16 bits (editor.c, ms) ..... CORRECTO: se restan y se truncan a 16 (modulo 65.5 s)
├── B. ventana de flash (XIP apagado, IRQ enmascarada)
│   ├── esperas de erase/program ....................... ACOTADO (500 ms / 10 ms + 250 000 lecturas)
│   ├── core 1 en vuelo al abrir la ventana ............ RECHAZADO (-6), no se abre
│   └── captura del 2026-12-26: murió DENTRO de una llamada de flash, sin vector
├── C. core 1 se pierde y NO VUELVE .................... DEMOSTRADO EN CÓDIGO (sección 2)
└── D. estado que se degrada con cada operación ......... no demostrado; sin evidencia que lo sostenga
```

Las dos capturas guardadas son de clases distintas y no se mezclan: la del 26 es un cuelgue dentro del flash
(`gap` 0, XIP apagado); la del 27 es una excepción de CPU con `pc` bajo, fuera de la imagen. La lectura de v3.6.0 que
ataba el `pc` a `draw_graph` no se sostiene en este árbol (medido contra el ELF de v3.6.9, `docs/FASE2_WATCHDOG_113_2026-12-28.md`).
El `pc` de la captura del 27 **no** es un watchdog: no se compara con él.

## 2. Lo que sí está demostrado: perder core 1 es para toda la sesión

`firmware/hal/fm1_multicore.h`:

- `fm1_mc_wait()` espera un trabajo de core 1 con un tope de **8 ms** (`FM1_MC_WAIT_TICKS = 24000*8`). Pasado el
  tope, o ante `bad` o un fault de core 1, llama a `fm1_mc_hold()` y **pone `fm1_mc_on = 0`**.
- `fm1_mc_run()` devuelve 0 cuando `fm1_mc_on == 0`, y el que llama (fx.c) hace el trabajo él mismo: el sonido es el
  mismo.
- **Nadie vuelve a llamar a `fm1_mc_start()`**: ni el lazo principal, ni el ISR de audio, ni el menú. `fm1_mc_on`
  queda en 0 hasta apagar la unidad.

Consecuencia medible con el código en la mano:

1. Un solo bloque cuyo trabajo de core 1 tarde más de 8 ms —una ventana de flash, un autoguardado, un cambio de
   preset que recarga un banco, un `erase` gastado— cuesta **la mitad de la CPU por el resto de la sesión**.
2. A partir de ese momento todo se reparte entre la misma CPU: el DSP, la UI y el refresco. `shed` y `late` suben,
   el DSP empieza a soltar voces y el lazo principal se queda sin tiempo. Eso no es un cuelgue instantáneo: es una
   degradación que el propietario nota como "se pone lento y después se bloquea".
3. El watchdog no lo ve: el lazo principal sigue pasando y lo alimenta (main.c, una vez por cuadro). Un bloqueo por
   inanición no reinicia, **se queda quieto**, que es exactamente el síntoma sin pantalla de crash.

Por qué encaja con "una hora y media" y no con un número exacto: el evento que dispara la pérdida es raro (una
pausa del bus, un autoguardado lento, un bloque pesado), y su probabilidad crece con el tiempo de uso. **No hay una
cuenta que envuelva a los 90 minutos**: eso está descartado en la sección 1. La hora y media es el tiempo que tarda
en tocar el evento raro, no un periodo del firmware.

## 3. Qué se probó para descartar el reloj

`tests/time_wrap_test.py` es nuevo y queda como regla permanente. Es estático sobre `firmware/src` y `firmware/hal`:

| regla | estado en `b89b547b` |
|---|---|
| ningún valor de TIMER4 se pasa a `int32_t` (una diferencia con signo se rompe pasados 89.5 s) | ok, 0 sitios |
| ningún lazo espera sobre TIMER4 sin techo (`hal/fm1_wait.h` o una cuenta de giros) | ok, 0 sitios |
| ningún `fm1_wdt_feed()` dentro de una espera sobre el reloj (un cuelgue debe reiniciar, no congelarse) | ok, 0 sitios |
| `hal/fm1_time.h` dice el contador, la frecuencia y el envolvimiento de 178.9 s | ok |

El test trae además una prueba de mutación: un archivo sintético con las tres formas juntas tiene que ser detectado.
Si alguien introduce la forma mala, el test falla.

## 4. Lo que falta para cerrar la causa raíz (fase 2/12)

1. **Revivir core 1**: un intento de `fm1_mc_start()` desde el lazo principal, acotado (por ejemplo uno cada 2 s
   mientras `fm1_mc_on == 0` y tras un margen), para que una pausa de 8 ms no cueste el resto de la sesión. Es la
   corrección que ataca lo demostrado en la sección 2. Hay que medirla: entra por `core + unattributed` (26 B libres)
   y ese módulo ya bloqueó dos veces; el primer paso es medir el tamaño en el `target build`, no escribirlo primero.
2. **Captura del próximo incidente, sin pantalla y sin tocar `.noinit`**: `tools/fm1_soak.py` consulta el registro
   por SysEx 0x14 cada N segundos y guarda JSONL; mejorar esa consulta con la marca `/IRQ`, `fm1_c1_beat`,
   `fm1_mc_lost` y `fm1_mc_max_ticks` (los cuatro ya están en la consola y en el registro) para distinguir, en el
   próximo cuelgue, "core 1 perdido y core 0 trabajando" de "nada corriendo". No se pide una captura nueva de la
   unidad: se deja el procedimiento listo.
3. **Comprobar en la unidad** que una sesión larga con `fm1_mc_lost != 0` coincide con la lentitud que reporta el
   propietario. Eso necesita la unidad encendida y una lectura; no se hizo.

Nada de esto se probó en el equipo físico, no se flasheó ni se reinició nada, y no se inventó ninguna lectura.

## 5. Fase 2/12: la vuelta de core 1, ejercida y entregada (v3.6.14)

La sección 2 describía el defecto leyendo el código. Ahora hay una prueba que lo **ejercita**:
`tests/mc_revive_test.c` compila el mailbox con `FM1_MC_HOST` (el mismo struct, la misma espera acotada, el mismo
`fm1_mc_hold`) y:

1. entrega un trabajo que core 1 no devuelve: `fm1_mc_wait` se rinde, `fm1_mc_on` queda en 0 y `fm1_mc_lost` en 2;
2. corre 1000 pasadas de lazo (lo único que hacía v3.6.12 con la marca puesta) y **sigue perdido**;
3. llama a `fm1_mc_revive()` antes de 3 s: no intenta nada; después de 3 s, con el arranque contestando 1, el core
   vuelve (`fm1_mc_on == 1`) y la marca se limpia;
4. un arranque que falla es **un intento**, y el siguiente espera sus 3 s.

Sin el arreglo ese archivo no compila: no existe `fm1_mc_revive`. Ese es el "falla antes".

Clase de la prueba: HOST. No toca registros ni el segundo core; el arranque que la prueba controla ocupa el lugar de
`fm1_mc_start`. Prueba la máquina de estados, no el silicio.

Lo entregado:

- `fm1_mc_revive()` en `firmware/hal/fm1_multicore.h`: reintento acotado, sólo con `fm1_mc_on == 0` y
  `fm1_mc_lost != 0`, cada 3 s de TIMER4 (72 000 000 ticks, resta sin signo, muy por debajo del envolvimiento de
  178.9 s), y limpia la marca sólo si el arranque contesta 1.
- La llamada está en `fx_rev_service()`, que el lazo principal ejecuta cada pasada; nunca en el ISR de audio.
- `tests/mc_revive_test.c` en `tests/run_tests.sh` con UBSan.

Pendiente, y es de la unidad: comprobar que una sesión con `fm1_mc_lost != 0` deja de degradarse después de la
vuelta. Se ve en 0x14 (`fm1_mc_lost`, `fm1_mc_max_ticks`) y en MENÚ > ABOUT (CORES 1 → CORES 2). No se probó en
hardware.
