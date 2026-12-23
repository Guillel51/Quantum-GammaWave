# Las esperas bloqueantes fuera del bucle, una por una, contra el watchdog de 8 s

Fecha: 2026-12-23. Clases de evidencia: `[HOST]` (test ejecutado en este equipo) y lectura del codigo.
**No hubo unidad FM-1.** Nada de aqui afirma tiempos medidos en el aparato: los peores casos son
calculos desde las constantes del fuente y de la HAL.

## El defecto del splash, para comparar

`fm1_cstart` arma el watchdog en modo reset a los 8 s (`fm1_wdt_arm(0x0D)`). El bucle de arranque
pintaba hasta 6.1 s de frames y ademas corria tres etapas de flash, sin alimentar: el total podia pasar
de 8 s y la unidad se reiniciaba dos veces y caia a UBOOT ("se reinicia sin tocar nada"). v3.5.44 le
puso una alimentacion por frame, y con eso el tope sin alimentar paso a ser un frame mas una etapa.

La pregunta de esta fase, para cada espera: **puede durar mas de 8 s sin alimentar?** Y si alimenta,
**puede alimentar sin avanzar?** (eso es peor que reiniciar: el watchdog deja de servir).

| Espera | Donde | Cota | Peor caso | Alimenta | Puede pasar 8 s |
|---|---|---|---|---|---|
| `fm1_lcd_wait()` | `hal/fm1_lcd_hw.h` | cuenta: `200 + bytes*160` iteraciones (~16 ns cada una) | ~393 ms con un barrido de 153 600 B | no | **no**, esta contada |
| `usb_retry()` | `src/usb.c`, llamado desde el bucle | como mucho una vez por segundo; dentro, un solo `fm1_delay_ms(25)` | ~30 ms por llamada | no | **no** |
| `con_putc()`, anillo lleno | `src/console.c` | tiempo: 20 ms **y** cuenta: 400 000 pasadas | ~20 ms | si | **no**, por la cuenta (ver abajo) |
| `fm1_delay_ms` del arranque de audio | `hal/fm1_audio.h` | 5 ms + 25 ms | ~30 ms | no | **no** |
| pantalla FAILED de UPDATE | `src/ota_hw.c` | 15 x 100 ms, con alimentacion en cada paso | ~1 500 ms | si | **no** |

## Lo que estaba mal y esta corregido

### 1. `con_putc()`: alimentaba sin poder avanzar (`src/console.c`)

La espera del anillo lleno salia por `!cdc.dtr || con.stalled || fm1_ms - t0 > 20u`. Los dos primeros
son del host; el tercero es **un reloj**. Con TIMER5 parado o con las interrupciones cerradas sobre la
llamada, `fm1_ms` no avanza, los 20 ms no llegan nunca, y el bucle alimentaba el watchdog en cada
pasada **sin escribir un solo byte**: una unidad colgada que el watchdog no puede ver. Es el unico de
los cinco que alimenta, y era el unico que podia alimentar para siempre.

Correccion: la condicion lleva ademas `n >= 400000u`. Con el tick vivo esa cuenta no se alcanza nunca
(20 ms son decenas de miles de pasadas), asi que la respuesta que hoy entra se escribe igual, byte por
byte; con el tick muerto, la espera termina y la consola marca `stalled`.

### 2. La pantalla FAILED de UPDATE: 1.5 s sin alimentar (`src/ota_hw.c`)

Era un `fm1_delay_ms(1500)` suelto. 1.5 s no llega a los 8 s por si solo, pero es tiempo que no
demuestra nada y se sumaba a todo lo anterior sin una alimentacion en medio, en la unica pantalla que
el dueño esta leyendo cuando actualiza. Ahora son 15 pasos de 100 ms con `fm1_wdt_feed()` en cada uno:
los mismos 1 500 ms, y el tramo sin alimentar mas largo es 100 ms.

## Lo que no se toco, y por que

- `fm1_delay_us()` espera al contador de TIMER4 sin cota de pasadas. No se le puso una: si TIMER4 se
  para, la base de tiempo del firmware esta muerta y el reinicio por watchdog **es** la respuesta
  correcta, con su registro (el informe dice hang, no excepcion inventada). Ponerle una cota
  convertiria un cuelgue en una espera corta y silenciosa, que es peor.
- `fm1_lcd_wait()` no alimenta y no debe: esta contada, y su peor caso son ~0.4 s.

## La prueba

`tests/blocking_waits_test.py` (en `run_tests.sh`):

- exige que las cinco esperas sigan teniendo su cota (y falla si alguien quita la cuenta de
  `fm1_lcd_wait` o el periodo de `usb_retry`);
- exige que **toda** espera que alimenta tenga tambien una cota que no sea el reloj (`con_putc`);
- exige que ningun `fm1_delay_ms(>= 1000)` quede sin alimentacion en ningun fuente del firmware
  (ignora comentarios);
- suma los peores casos y falla si alguno llega a 8 000 ms;
- se autocomprueba con cuatro muestras rotas (sin cuenta en `con_putc`, la pantalla FAILED sin
  alimentar, la espera del panel sin contar, `usb_retry` sin periodo): si alguna no se detecta, el test
  falla.

Resultado en este equipo `[HOST]`: verde, con las cuatro autocomprobaciones detectando su defecto.

## Lo que sigue abierto

- Los peores casos son calculos, no medidas en la unidad: sin FM-1 no hay forma de cronometrar la
  espera del panel ni el arranque de audio en el aparato.
- La espera del anillo de consola sigue dependiendo de `fm1_ms` para el corte "educado" de 20 ms; la
  cuenta es solo la red de seguridad.

## Lo que costo cada correccion, medido en el build de destino

Artefacto `resources-a661f484…` (run 51270019987) contra el build de `d9217c34`:

| Modulo | antes | despues | delta | tope |
|---|---|---|---|---|
| `storage + ota` | 19 506 | 19 514 | **+8** | 19 600 (sin tocar) |
| `usb + midi` (console.c) | 4 142 | 4 142 | **0** | 4 204 |
| `graph (the pages)` | 116 952 | 116 952 | 0 | 117 000 |
| `ui (the rest)` | 132 790 | 132 790 | 0 | 132 800 |
| XIP (imagen) | 580 480 | 580 480 | 0 | 584 306 |

Los 8 B del bucle alimentado se declaran en `target.yml` (`"storage + ota=16"`), y el `target build` de
`0613a4ff` (el commit que lleva esa declaracion) quedo **verde** `[CI]`.
