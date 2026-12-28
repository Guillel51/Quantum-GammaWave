# FASE 3/8 — MULTICORE Y SEIS PISTAS (2026-12-28)

Clases: **STATIC** (lectura de fuente en este clon), **HOST** (tests x86 compilados y corridos aquí), **AC791N** (ELF
de la CI). **No hay UNIT**: el FM-1 no está conectado a este host; no se flasheó ni se midió la unidad. Esta fase no
declara ninguna prueba física.

## 1. Qué hace cada core, por bloque

Core 0 lo llama todo desde el bloque de audio (`fx.c mix_block`): eventos MIDI, reloj del secuenciador, macros,
`master_begin`, duck, la capa de FX, `comb_assign`, y después reparte.

| paso | core 0 | core 1 |
|---|---|---|
| eventos, reloj, macros, duck | sí | — |
| rings del COMB (`comb_assign`) | sí, **antes** de repartir | — |
| reparto (`mc_split`) | sí | — |
| render de las pistas que quedan en 0 (`mix_part_m0`) | sí | `mix_part_m` de las que le tocaron |
| buses de FX (`fx_run0` / parte del job) | si no hay job | si el job lleva `MC_FX` |
| espera (`mc_wait`) + `mc_join` | sí, **con plazo** | — |
| retorno de buses, slicer, DAC | sí | — |

Detalle que importa: `comb_assign()` corre en core 0 **antes** de repartir, así que los rings del COMB son de un
solo escritor. El reparto, `mc_split()` (fx.c), cuenta las voces de cada parte en **una pasada por los 18 slots**
(`vown[]`, sin la indirección por parte), agrupa las partes DRUM en una unidad, y da la parte más cara que queda al
core que tiene menos. Con seis pistas el lazo recorre las seis: `cost[NPART + 1]` toma 7 entradas y la máscara
`MC_PM = (1 << NPART) - 1` llega a `0x3F` (verificado en HOST, §3).

## 2. Mailbox, prioridades y estado seguro

- **Un solo trabajo vivo.** `fm1_mc_run(f, a)` publica función, argumento y número de trabajo; `fm1_mc_wait()` espera
  con plazo. No hay cola: no se puede saturar el buzón, no se pueden perder trabajos por desborde, y no hay dos
  escritores sobre los mismos buffers.
- **El trabajo lleva su número.** Core 1 comprueba el número y la función antes de correr el trabajo; si leyó otra
  cosa (el fallo conocido de algunas unidades), lo cuenta en `mb.bad` y core 0 lo da por perdido al primer caso.
- **Prioridad.** Core 1 trabaja **sólo** para la ISR de audio, que lo espera antes de volver: no hay inversión de
  prioridad porque no hay dos clientes. Core 0 apaga el flash sólo con las interrupciones apagadas, y `fl_enter`
  rechaza entrar mientras un trabajo corre.
- **Sincronización.** `csync` (y `FM1_C1_SYNC()` en HOST) ordena lo que cada core publica; no hay locks de SO, ni
  semáforos, ni esperas activas con turno (el "esperando" es el plazo del trabajo).
- **Estado seguro.** Si core 1 falla, lee mal o no vuelve: `mc_lost()` marca la pérdida, el bloque de esas pistas y
  el de los buses se descartan **completos** (no se mezcla medio bloque), `fx_wet/fx_sl/fx_sr` se ponen a cero, y
  desde ahí se toca con un solo core hasta apagar la unidad. `mc_mask_last` y `fm1_mc_job_us()` publican el reparto
  y la duración del último trabajo (GLO > MONITOR).
- **Lo que no puede pasar por diseño**: deadlock (un solo trabajo, plazo, y core 0 nunca espera a core 1 mientras
  tiene las interrupciones apagadas), datos a medio actualizar (`mc_join` lee lo que el trabajo terminó), y
  starvation (core 0 siempre se queda con al menos las partes que core 1 no tomó, y las toma después de repartir).

## 3. Seis pistas: qué lo frenaba de verdad

La medida que faltaba era un **ELF de seis partes**. Hasta esta fase ninguna imagen podía tener seis: `build.sh` no
pasaba `-DNPART`, así que las pruebas de seis partes eran HOST y el paquete salía con cinco.

Ahora el conteo es un dato de compilación (`tools/build.py`, `FELUCCA_NPART`, 5/6; `target.yml` lo toma como entrada
de `workflow_dispatch`), y el build imprime `parts N per image (NPART)`.

El primer intento de imagen de seis partes **falló al compilar**, y dijo exactamente lo que faltaba:

| archivo | lo que dijo | qué se hizo |
|---|---|---|
| `src/ui_graph.c:5474` | `_Static_assert(T6_X(NTRK - 1) + T6_W <= 240, "the mixer's columns fit the panel")`: seis columnas de 46 px llegan a 284 | `T6_W` es 38 con `NPART >= 6` (termina en 236); el mixer de cinco conserva 46 |
| `src/project.c:1395` | `sizeof(project_t) <= QG_SCRATCH_BYTES`: el `project_t` sin empaquetar ya no entra en el scratch compartido de LOWBUF | `QG_SCRATCH_BYTES` 8 908 con `NPART > 5` (8 140 + 768); con cinco queda 8 140 exacto |

Con esos dos arreglos la imagen de seis partes compila entera. El registro de proyecto (`proj_slot[4]`, 15 360 B de
`.noinit`) **no** cambia de tamaño: el formato ya se escribe empaquetado y el store es de 3 840 B fijos, igual para
cinco y para seis. El primer valor del scratch (8 908) no alcanzó y lo dijo el propio `_Static_assert`: el
`project_t` sin empaquetar crece **1 438 B** por parte (`proj_trk_t` 1 304 + `FM6_PACKED` 128 + `fugue` 6), no los 768
del registro empaquetado; con 9 676 enlaza.

### El enlazado de seis partes: no entra en XIP

El intento más reciente (run 52303471206, commit `38aa95dd`, `FELUCCA_NPART=6`) compila y **falla en el enlazado**:

```
ld: region `XIP' overflowed by 1574 bytes
```

Es decir: la imagen de seis partes pide unos **6,3 KiB más de XIP** que la de cinco (580 964 B) y la ventana no los
tiene. Seis partes **no entran en el presupuesto real del AC791N** hoy, con la reserva que existe (3 342 B libres).
No es un tope del gate ni un número de esta sesión: es el `ld` del compilador pi32v2 contra `app.ld`.

Lo que eso significa, sin adornos:

- La arquitectura multicore **sí** soporta seis partes: el reparto llega a la sexta (`MC_PM 0x3F`), el mezclador
tiene sus seis columnas, el registro de proyecto y el scratch se dimensionan solos, y las pruebas de HOST de seis
partes pasan.
- El **espacio de código** no. Habilitar la sexta parte como configuración de producción pide ~6,3 KiB de XIP que no
existen (y la fase 2/8 no encontró 64 B en el módulo más ajustado, ver `docs/FASE2_8_XIP_RAM_RELEASE.md`).
- Por eso la imagen que se publica sigue siendo de cinco partes, y `FELUCCA_NPART=6` queda como la forma de medir la
sexta cuando el código baje ese peso.

## 4. Pruebas de seis partes en HOST (corridas aquí)

| prueba | resultado |
|---|---|
| `mc_six_test` con `-DNPART=6` | ok: `MC_PM 0x3F`, la máscara no se cruza con la bandera de buses ni con el número de muestras del job |
| `multitrack_out_test` con `-DNPART=6` | ok: cinco partes de sintetizador y la batería, sin nota colgada |
| `mix_sum_test` con `-DNPART=6` | ok: seis pistas en el campo, una parte muteada es silencio a la muestra, nada suena después de su note-off, un cambio de preset bajo carga no hace clic |

## 5. Lo que NO se midió, y por qué

- **Tiempos máximos en la unidad**: `mc_tk[]`, `mc_fx_tk` y `fm1_mc_job_us()` existen y publican el reparto y la
  duración, pero no hay unidad conectada a este host: no hay cifra de µs, ni de peor bloque, ni de carga por core.
- **Doce voces con seis pistas en la unidad**: sólo HOST (12 voces es `FELUCCA_VOICES=12`, y el pool compartido ya
  se prueba con `VPOOLN`).
- **MIDI, automatización, secuenciador y cambios de sonido en la unidad**: no ejecutados.

Los comandos para tomarlos, cuando la unidad esté en este host, están en `docs/FINAL_FM1_STABILITY_AND_RELEASE_REPORT.md`
§8; la medida de reparto por core que hay que leer es GLO > MONITOR (`mc_mask_last`, `fm1_mc_job_us`).
