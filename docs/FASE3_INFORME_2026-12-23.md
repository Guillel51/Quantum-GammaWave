# FASE 3 — recursos, estabilidad e informe de fallo (2026-12-23)

Todo lo de este documento se midió en el build de destino (`target.yml`) sobre el `budget.json` que el propio
build escribe. Nada es una estimación, y lo que no entró se dice que no entró.

## 1. Estabilidad: toda espera tiene cota

| Espera | Antes | Ahora | Prueba |
|---|---|---|---|
| `fm1__wait(us)` (`fm1_input.h`) | sin cota | `FM1_WAIT_SPINS` = 4 000 000, devuelve si midió | `tests/hal_wait_test.c` |
| `fm1_delay_us()` / `fm1_delay_ms()` (`fm1_time.h`) | sin cota | igual cota, devuelven 1 medido / 0 cortado | `tests/hal_wait_test.c` |
| `crash_hold()` (`crash_hold.h`) | una sola alimentación al watchdog | `CRASH_HOLD_SPINS`, y `crash_show()` alimenta entre sus 22 tramos | `tests/crash_hold_test.c`, `tests/blocking_waits_test.py` |

El costo medido fue **+6 B** en `core + unattributed`, que quedó en 60 400 / 60 400.

## 2. El informe de fallo, lo que ya trae

Página 1: versión del build, causa, vector, núcleo y etapa, página, PC con su región, `RETS`, `SP` interrumpido,
id del incidente con el reset, pila usada, motor y audio, grafo, `EMU`/`DBG`, contador del otro núcleo, pico de
audio, si interrumpió el ISR y las banderas del registro.
Página 2: las cuatro palabras de la traza de ramas (`etm[0..3]`).

## 3. Las filas que no entraron, y su número

Se implementaron las filas `EV` (las cuatro migas del anillo de `felucca_dbg`, con la misma tabla que usa la
consola) y `UP` (uptime en ms y PSR). Medidas en CI, dos veces:

| Intento | `graph (the pages)` | `voice + mod` | Veredicto |
|---|---|---|---|
| filas + escritores fuera de línea | 117 192 / 117 000 | 15 422 / 15 400 | run 51405537487, rojo |
| filas, escritores en línea | 117 176 / 117 000 | 15 422 / 15 400 | run 51409051308, rojo |

O sea: las dos filas cuestan **204 B** en páginas y **30 B** en `voice + mod`, y la ventana tiene 28 y 8. El
`noinline` de `ap`/`apx`/`api`/`af` **empeoró** la imagen (+220 B): en pi32v2 cada llamada paga la
materialización de argumentos de 32 bits. Se revirtió, y el número está en el commit del revert.

Conclusión honesta: la fila no entra recortando escritores. Necesita un recorte de contenido de ~180 B **dentro**
de `graph (the pages)`, o que el propietario acepte un tope nuevo. No se publica por encima de un tope.

## 4. Estado de las ventanas (build de destino, `e20dd958`)

| Ventana | Usado / tope | Libre |
|---|---|---|
| `core + unattributed` | 60 400 / 60 400 | 0 |
| `libc` | 330 / 334 | 4 |
| `voice + mod` | 15 392 / 15 400 | 8 |
| `ui (the rest)` | 132 790 / 132 800 | 10 |
| `graph (the pages)` | 116 972 / 117 000 | 28 |
| `engines` | 28 266 / 28 300 | 34 |
| `usb + midi` | 4 142 / 4 204 | 62 |
| `storage + ota` | 19 514 / 19 600 | 86 |
| `fx + slicer` | 26 332 / 26 500 | 168 |
| `graph + sequencer` | 66 746 / 67 200 | 454 |

Imagen 580 544 B; XIP libre 3 826 B (suelo 2 304, reserva 2 304).

## 5. Lo que queda para la próxima fase

1. Recortar ~180 B de contenido dentro de `graph (the pages)` y meter `EV` + `UP`.
2. Abrir margen en `core + unattributed` (0 B): ahí viven `fm1_main` (17 768 B) y `util` inlined de los headers
   del HAL; el camino es sacar de línea lo que se repite, medido, no supuesto.
3. Repetir el barrido de código muerto con la herramienta del repo (el barrido por desensamblado de esta sesión
   no terminó dentro del tiempo de la sesión).
