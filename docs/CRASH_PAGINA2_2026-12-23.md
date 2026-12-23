# v3.5.47: el informe de fallo vuelve a traer la traza, y las figuras de FX

Fecha: 2026-12-23. Clases de evidencia: `[ELF]` (ELF y `budget.json` del artefacto del build de destino),
`[HOST]` (el barrido de frames y la captura de cada página en este equipo), `[CI]`. **No hubo unidad FM-1.**

## 1. La pantalla de fallo: la segunda página volvió

El 2026-12-13 se quitó la segunda página del informe —la traza de ramas y las migas— porque
`graph (the pages)` tenía 80 B y el módulo era el más caro. La consecuencia quedó escrita en el propio
código: **BUG #113 no se pudo reconstruir**, porque la foto mostraba `pc`, `rets` y `sp` y la traza del
registro nunca llegaba al panel. Una foto de la pantalla de fallo no podía resolver el fallo.

Ahora `crash_page()` dibuja la página 1 y, 2 200 ms después, `crash_page2()` la segunda, dentro de los
3,5 s que el reset ya esperaba (`crash_show()` es la llamada nueva de `main.c`; el reset sigue a 1 300 ms
de la segunda página). La segunda página lleva:

- **TR** los cuatro words de la traza de ramas (`etm[0..3]`), dos por renglón.
- **TR** los cuatro words de la traza de ramas (`etm[0..3]`), uno por renglón.
- **EV** las últimas cuatro migas, leídas de `dbg_evt_past` (la copia que sobrevive al reset), con los nombres de
  `cr_evt_short()`: `PST`, `ENG`, `FX`, `SCR`, `VOI`, `TRA`, y `---` para un código que este build no conoce.

El título de la página dice `TRACE`, en la misma fuente del de la página 1. El `uptime` con `PSR` sigue en la
consola: esa fila no entraba sin pasar el tope.

La página 1 no cambia: mismas once filas, mismo orden, mismo título con `FELUCCA_VERSION`. Por eso el
barrido no mueve un frame y no hay re-base de píxeles por esta parte (el `crash` del barrido dibuja
`crash_page()` sola, y su frame sigue igual).

Visto en este host, con el `crash` del barrido y con `crash_page2()` llamada a continuación a propósito:
`C:/tmp/shots5/QUANTUM_crash.ppm` (página 1) y `C:/tmp/shots6/QUANTUM_crash.ppm` (página 2). En la
página 2 se lee `TR 02058E04 00000000` — la dirección de la captura real de #113 —, la fila `EV`, y
`UP 3721 ms PSR 00040000`. Es una captura HOST de un registro de prueba, no de la unidad.

## 2. Recursos liberados y gastados

| Ventana / módulo | antes | después | tope |
|---|---:|---:|---:|
| `graph (the pages)` | 117 000 | **116 876** | 117 000 (sin tocar) |
| `ui (the rest)` | 132 790 | 132 790 | 132 800 (sin tocar) |

Lo que liberó volumen fueron dos decoraciones de `graph_tech`: la diagonal punteada de unidad de DIST
(decía "in = out" por tercera vez sobre un gráfico que ya tiene los dos ejes, la cruz de 0 dB y la curva)
y las 28 barras de energía bajo la respuesta de MASTER EQ (el espectro del scope, "no es una medición
del EQ" por el comentario de la propia función). `graph_tech` 6 790 → **6 666 (−124 B)**.

Lo que lo gastó: la cresta del CHORUS (`graph_chorus` 1 112 → 1 160, **+48 B**) y ahora la página 2 del
informe. Los seis anillos del túnel de DELAY 3 ya estaban dentro del presupuesto de la página.

## 3. Qué se auditó de las causas de fallo

Se revisaron las dos páginas del informe y su camino de llamada (`fm1_fault`, el registro de un reset
por watchdog y la repetición en el arranque siguiente), la decodificación (`crash_info.h`) y las
protecciones de índice que ya existían (`cr_page_ok`, `cr_eng_ok`, `cr_gx_id`). Lo que se arregló es lo
que faltaba para resolver un fallo: **la traza**. No se encontró un defecto nuevo de memoria en los
caminos revisados, y no se declara ninguno arreglado.

## 4. Pruebas

- `[HOST]` el barrido compila con la definición nueva y el frame de `crash` es el de antes.
- `[HOST]` `python3 tools/coherence_check.py`: **ok** (v3.5.47, paquete, manifiesto, sitio, emulador e
  instalador nombran la misma versión).
- `[CI]` el `build de destino` de este commit y su `host tests` son los que confirman el costo de la
  página 2 contra el tope de 117 000 B.
- FM-1 física: **no verificada**.
