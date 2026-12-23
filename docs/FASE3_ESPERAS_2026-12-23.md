# FASE 3 — esperas sobre un reloj o una bandera (2026-12-23)

Inventario de cada espera del lazo principal, del de audio y del HAL que corre sobre un reloj o una bandera.
Clase de la medición: **lectura de fuente** en este host; ninguna de estas esperas se midió en la unidad.

| Sitio | Qué espera | Cota | Estado |
|---|---|---|---|
| `firmware/src/main.c` (lazo de UI, ~60 fps) | que `fm1_ms` avance | `spins < 1 000 000` | acotado (v3.5.18), etapa 10 STALL |
| `firmware/src/main.c` `crash_hold()` | que `fm1_ticks()` avance | `CRASH_HOLD_SPINS` = 4 000 000 | **acotado hoy** (`crash_hold.h`), prueba `tests/crash_hold_test.c` |
| `firmware/hal/fm1_multicore.h` `fm1_mc_wait()` | que core 1 publique `done` | 8 ms de T4 | acotado; la cota depende de T4 |
| `firmware/hal/fm1_multicore.h` `fm1_mc_start()` | que core 1 diga `alive` | 20 ms de T4 | acotado; igual dependencia |
| `firmware/hal/fm1_flash.h` `fl_spi_wait()` | que `SPI0_CON` marque fin | 50 000 vueltas + `fl_io_err` | acotado |
| `firmware/src/usb.c` (bucle de servicio) | `sx_busy` | `n < 64u` | acotado |
| `firmware/src/ota.c` | la sesión del host | `ota_deadline` = 120 s | acotado |
| `firmware/hal/fm1_input.h` `fm1__wait(us)` | que `fm1_ticks()` avance | `FM1_WAIT_SPINS` = 4 000 000 | **acotado hoy**, devuelve si midió el tiempo |
| `firmware/hal/fm1_time.h` `fm1_delay_us()` / `fm1_delay_ms()` | que `FM1_T4_CNT` avance | `FM1_WAIT_SPINS` = 4 000 000 | **acotado hoy**, devuelven 1 medido / 0 cortado |
| `firmware/hal/fm1_sys.h` `fm1__p33_xfer()` | que `FM1_P33_CON` se libere | 100 000 vueltas + contador | acotado desde antes |

## Lo cerrado hoy

`crash_hold()` era el peor de la lista: esperaba un reloj que, por definición, puede estar muerto, porque corre
después de un fallo. Sin cota, el informe rojo queda en pantalla, el watchdog reinicia y **el reinicio no deja
registro**. Ahora cuenta las vueltas en `firmware/src/crash_hold.h` y corta la espera en la cota. `tests/crash_hold_test.c` prueba los tres casos con un reloj que el test controla: congelado, alcanzado
y demasiado lento.

## Lo que queda abierto

Nada en esta lista. Las dos esperas que estaban abiertas las cerró `firmware/hal/fm1_wait.h` y las prueba `tests/hal_wait_test.c`. La transferencia P33 nunca estuvo abierta: ya tenía su cota y un contador, y esta tabla la marcaba mal.
