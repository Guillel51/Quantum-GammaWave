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
| `firmware/hal/fm1_input.h` `fm1__wait(us)` | que `fm1_ticks()` avance | **ninguna** | **abierto** |
| `firmware/hal/fm1_time.h` `fm1_delay_us()` / `fm1_delay_ms()` | que `FM1_T4_CNT` avance | **ninguna** | **abierto** |
| `firmware/hal/fm1_sys.h` (reset de periférico) | que `FM1_P33_CON` se libere | **ninguna** | **abierto** |

## Lo cerrado hoy

`crash_hold()` era el peor de la lista: esperaba un reloj que, por definición, puede estar muerto, porque corre
después de un fallo. Sin cota, el informe rojo queda en pantalla, el watchdog reinicia y **el reinicio no deja
registro**. Ahora cuenta las vueltas en `firmware/src/crash_hold.h`, corta la espera en la cota y marca la etapa
10 STALL. `tests/crash_hold_test.c` prueba los tres casos con un reloj que el test controla: congelado, alcanzado
y demasiado lento.

## Lo que queda abierto, y por qué no se toca a ciegas

`fm1__wait`, `fm1_delay_us` y el reset de periférico esperan a T4 y a un registro. Las tres devuelven `void`: una
cota que corte antes de tiempo no se puede distinguir de un fallo silencioso, y en `fm1_delay_us` los tiempos son
los de una operación de flash. Acotarlas pide decidir con la unidad delante cuántas vueltas equivalen a cada
microsegundo, o cambiar la firma para devolver «no llegó». Ninguna de las dos cosas se puede medir en este host:
la unidad es §3 del AGENTS.md y no se toca.
