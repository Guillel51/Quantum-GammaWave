# FASE 1 — rendimiento y recursos (2026-12-23)

**Base:** `main` = `393a2400` (v3.5.54 en la línea de versión, paquete de v3.5.53 aún sin etiquetar).
**Rama del trabajo:** `measure/fase1-div`.
**Clases de evidencia:** `[HOST]` x86-64 (no disponible en este host para regress: pide `sys/resource.h`),
`[TARGET]` ELF y desensamblado del run `target build` **51451451020** (`measure/fase1-div`), **success**.
No hay FM-1 física ni WASM medidos en esta fase: no se flasheó ni se declaró ninguna medición en la unidad.

## 1. Lo primero: no había un perfil por motor

`tests/target_budget.py` mide el bloque completo (`BLOCK_PATH`), el camino de batería (`DRUM_PATH`) y el
de FM6 (`FM6_PATH`), pero **no** decía qué cuesta cada uno de los diez motores. Sin esa línea, cualquier
"optimización de motores" se aprueba a ciegas.

**Nuevo instrumento:** `tests/engine_cpu.py`. Lee `build/felucca.dis`, arranca en el `render` que declara
`firmware/src/engines.c`, sigue las llamadas por dirección hasta cuatro niveles y suma el coste con **el
modelo de `tests/target_budget.py` importado como módulo** (una instrucción dentro de un bucle pesa 4 por
nivel, un divide pesa 1 + 8). No hay una segunda copia del modelo que pueda separarse del original.

Cifras `[TARGET]`, estáticas, de la imagen v3.5.54 (idénticas antes y después de los cortes de esta fase:
ningún motor cambió):

| motor | entrada | funciones | instrucciones en bucles | divides | coste |
|---|---|---:|---:|---:|---:|
| DRUM | `drum_render` | 18 | 841 | 2 | **881** |
| ANALOG | `analog_dispatch` | 29 | 492 | 0 | **492** |
| FM6 | `fm6_render` | 14 | 372 | 0 | **372** |
| LOFI | `lofi_render` | 20 | 329 | 1 | **337** |
| WAVETABLE | `wt_render` | 14 | 285 | 0 | **285** |
| VOICE | `formant_render` | 9 | 259 | 0 | **259** |
| ADDITIVE | `add_render` | 11 | 157 | 2 | **251** |
| WHEEL | `wheel_render` | 6 | 150 | 0 | **237** |
| NOISE | `noise_render` | 11 | 233 | 0 | **233** |
| PHASE | `phase_render` | 15 | 152 | 0 | **152** |

Lectura: la batería es el motor más caro y el único camino con presupuesto pegado al tope (`DRUM_PATH`
1 000/1 001). Los motores de voz pura (PHASE, NOISE, WHEEL) están por debajo de 250. **Ninguno de los
diez tiene un divide dentro de un bucle**: los bucles de audio ya estaban limpios.

## 2. Lo que sí se encontró: divides donde cabe un desplazamiento

El desensamblado dice que este compilador **no convierte `x / 2u` en un desplazamiento**: emite
`r0 = r0 / r1` y eso es una llamada a una rutina de división. Un detector sobre la imagen encontró **82
sitios** en toda la imagen con el divisor cargado con una potencia de dos.

Se cambiaron a mano, uno por uno, sólo los que son **exactamente el mismo número** porque el operando es
sin signo o no puede ser negativo:

| archivo | qué | por qué es exacto | veces |
|---|---|---|---|
| `ui_being.c` | `(x * 118) / 236` → `x >> 1` (banda, polvo, nebulosas) | 118/236 es un medio; x ≥ 5 | una por columna y por cuadro (115) |
| `seq.c` | `(n + 1u) / 2u`, `len / 2u`, `k / 2u` (medio paso, arp, reverso) | `uint32_t` | 6 sitios |
| `gfx.c` | `a * 100u / 16u` → `>> 4` (cobertura de la esquina redondeada) | producto sin signo | 1 |
| `ui_graph.c` | `(i % 16u) / 4u` → `>> 2`; `cpu_q8 * 100u / 256u` → `>> 8` | sin signo | 3 |
| `ui_draw.c` | `prog * 15u / 256u`, `* 9u`, `* 196u`, `cpu_q8 * 100u / 256u` | sin signo | 4 |
| `ui_dx.c` | `(ix % 6u) / 2u` → `>> 1` | sin signo | 1 |

Antes / después, `[TARGET]` del mismo entorno (ELF del run `51451451020` contra el ELF de `393a2400`):

| métrica | antes | después | delta |
|---|---:|---:|---:|
| divides por potencia de dos en la imagen | 82 | **79** | **−3** |
| instrucciones totales de `.text` (suma del desensamblado) | 167 989 | **167 928** | **−61** |
| `gw_viz_milky` (bucle de la banda) | 408 | **403** | −5 (y 2 divides menos) |
| `graph_tech` (recibe `cv_rrect` en línea) | 2 201 | **2 154** | **−47** (y 1 divide menos) |
| imagen (`felucca.bin`) | 580 544 B | **580 368 B** | **−176 B** |
| `BLOCK_PATH` | 8 246 | 8 246 | — |
| `DRUM_PATH` | 1 000 | 1 000 | — |
| `FM6_PATH` | 400 | 400 | — |

Es un ahorro real pero **pequeño**: 176 B de imagen y 61 instrucciones de 167 928. Se dice tal cual. Lo
que vale de esta fase no es el tamaño del corte, es que quedó **un instrumento por motor** y una **prueba
que impide volver atrás**.

## 3. Medido y descartado

| intento | resultado | decisión |
|---|---|---|
| Un divide de 8 bits por pixel en la tabla de la pantalla | el emulador ya comprueba `565` con tablas precalculadas (`emu: the screen expands 565 through precomputed bytes`) | nada que hacer |
| Dividir por 236 en otros tres sitios del cielo | son cuentas de un solo píxel por cuadro | sólo se cambió el bucle de la banda |
| Convertir `/ 2` con signo en `>> 1` | no es el mismo número con negativos (`-3/2` es `-1`, `-3>>1` es `-2`) | descartado |
| Reemplazar divides por recíproco en los gráficos (`graph_tech`, 82 divides en bucles) | cambia redondeos: mueve píxeles | descartado: la regla es no mover un píxel sin justificarlo |
| Comprimir `GENRE`, `RECIPE`, `TP` con LZ4 | llevan punteros; el empaquetador los rechaza (`gen_lz4_tables.py:182`) | descartado, documentado en el CHANGELOG de v3.5.53 |

## 4. Pruebas

- **`tests/engine_cpu.py`** (nuevo): tabla de los diez motores; `--record` guardó
  `tests/engine_cpu_baseline.json`; `--compare` falla si el camino de un motor crece más del 10 %.
- **`tests/pow2_div.py`** (nuevo): cuenta los divides por potencia de dos y falla si aparece uno más.
  Línea base `tests/pow2_div_baseline.txt`: **79**.
- **`target build`** run `51451451020`: success (compila, presupuestos, manifiesto, reproducibilidad).
- **HOST**: `host tests` del mismo commit en la rama; el barrido de píxeles se re-estampa porque el
  cuerpo de MASTER EQ de v3.5.53 ya había movido 31 cuadros antes de esta fase.
- **No probado:** FM-1 física, WASM y ciclos reales. La tabla por motor es un conteo estático de
  instrucciones, no una medición de tiempo.

## 5. `voice + mod`: 22 B de vuelta, medidos en el build de destino

El gate de módulos de `v3.5.54` estaba rojo con `voice + mod` en **15 422 / 15 400** (la fila EV de la pantalla
de crash entró ahí por una copia que dejó el inliner). El tope no se movió y los bytes no se pasaron a otra
ventana: se quitaron tres divides que la imagen pagaba por cada llamada.

| cambio | función | antes | después |
|---|---|---|---|
| `VSLOT()` divide por `sizeof(voice_t)` = 104 → `(off * 316) >> 15` | `voice_start`, `trk_note_on`, `voice_defer` | 750 / 1 598 / 66 | 736 / 1 588 / 56 |
| `trk_index()` y siete `(t - trk)` divididos por `sizeof(track_t)` = 2 008 → `trk_index(t) = (off * 17) >> 15` | `voice_window_grow`, `mod_tsrc`, `track_lfo_tick`, `trk_index` | 268 / 322 / 334 / 18 | 260 / 314 / 326 / 16 |
| `vindex()` compara la dirección de la entrada, no el slot | — | — | −2 B (en `voice_start`, incluido arriba) |
| `tf_run()` carga `V(t, i)` una vez, no seis | — | — | 0 B (el compilador ya lo hacía) |

Los dos factores son exactos, no aproximaciones: la diferencia de punteros es siempre un múltiplo del tamaño
del elemento, y un script comprobó cada múltiplo — `(off * 316) >> 15 == off / 104` para 0..63 slots,
`(off * 17) >> 15 == off / 2 008` para 0..15 pistas. El índice que lee el llamador es el mismo número que leía
antes, y ninguna de estas funciones corre por muestra.

Medición (run `51476561230`, `target build`, ELF AC791N del artefacto):

```
voice + mod              15364 / 15400 B    +36  ok
core + unattributed      60226 /  60400 B   +174  ok
graph (the pages)       116994 / 117000 B     +6  ok
XIP   image  580456 B de 584306 (3850 free)
```

La imagen baja de 580 520 a 580 456 B. `pow2_div` verde en las dos comprobaciones: 76 divides por potencia
de dos y 14 divides dentro de bucles de los caminos de audio (los mismos 14, ninguno nuevo).

**No probado aquí:** el audio no se escuchó ni se renderizó en este host. Lo que sostiene "el sonido no
cambia" es que los índices son idénticos por enumeración exhaustiva y que no se tocó ninguna ruta por muestra;
la prueba de los renders dorados es `host tests`, despachada para este commit.

## 6. Página 2 del crash: una fila, no dos

`EV` y `UP` dicen una sola frase ("qué preset, motor, modelo de FX y pantalla se pidieron, y cuánto duró el
run") y la pagaban con dos filas en `graph (the pages)`, un módulo que empezó la fase a 6 B de su tope. Se
midió si convenía:

- la fila `UP` sola costaba ~30 B en `graph (the pages)`;
- el lector de la fila `EV` estaba marcado `always_inline`, que es lo que esparcía su copia por módulo.

Decisión aplicada: **una sola fila**, `EV <cuatro palabras> <uptime> ms` (peor caso 32 caracteres = 224 px de
240), y `cr_evt_short` dejó de ser `always_inline` (un cuerpo y una llamada por lector). La información no
cambia: las cuatro palabras y el uptime siguen en la foto, y PSR sigue en el registro para la consola.

Medido en el build de destino (runs `51479983386` contra `51476561230`): `graph (the pages)` **116 994 →
116 986 B** (−8), el resto de los módulos idéntico y `voice + mod` **igual en 15 364**. La imagen no se movió
(580 456 B en los dos): los 8 B cayeron en el relleno de la sección.

Lo que **no** se reprodujo: quitar el `always_inline` no cambió `voice + mod`. Los 30 B que en v3.5.53 se
cargaron a esa ventana no vienen del lector de la fila EV; hoy `voice + mod` está 36 B bajo su tope y no paga
nada de esta página.

## 7. La página 2 del crash ahora se dibuja y se mide

Hasta hoy la página 2 no pasaba por ningún barrido: `ui_render` dibujaba la página 1 sola. Por eso pudo perder
una fila y ganar otra sin que nada lo dijera.

Nuevo modo `ui_render --crash2` (host x86-64, panel simulado de 240x240): dibuja la página 2 con un registro
**completo**, uno **vacío** y uno **parcial**, y corre sobre cada uno el lint de siempre — una fila fuera del
panel, dos filas que comparten un píxel o un texto que no entra son un hallazgo — e imprime cada fila con su
caja. `tests/run_tests.sh` lo corre, y `tests/crash_page2_test.py` falla si el paso desaparece.

Salida real (con el registro completo y el uptime más ancho que el campo admite):

```
crash2:   TR 02858E00            x   0.. 71  y  31.. 41  inside
crash2:   TR 02858E01            x   0.. 70  y  49.. 59  inside
crash2:   TR 02858E02            x   0.. 71  y  67.. 77  inside
crash2:   TR 02858E03            x   0.. 71  y  85.. 95  inside
crash2:   EV SCR VOI --- --- FFFFFFFF x   0..159  y 103..113  inside
crash2:   EV --- --- --- --- 0 ms x   0..109  y 103..113  inside
crash2:   EV PST SCR ENG FX 999 ms x   0..141  y 103..113  inside
crash2: ok -- every row inside the panel and none on top of another
```

La prueba encontró un defecto real y está arreglado: la fila EV escribía el uptime por un `int32`, así que un
run de 2^31 ms o más salía **negativo** (`-1 ms`). Ahora, por encima de `0x7FFFFFFF`, la misma palabra se
imprime en hex (`FFFFFFFF`), que es lo que también dice la consola. Costó 2 B en `graph (the pages)`.

Medición en el build de destino (run `51485614660`): `graph (the pages)` **116 996 / 117 000** (+4),
`voice + mod` 15 364 / 15 400 (+36), imagen 580 456 B. Gate de módulos verde.

## 8. Página 2 completa: PSR de vuelta y las palabras no capturadas

Lo que la prueba `--crash2` encontró y lo que se hizo con eso:

- **una palabra de traza que la captura no escribió** imprimía `00000000`, o sea afirmaba una captura que no
  ocurrió. Ahora imprime `---`, igual que la página 1. Una instrucción no corre en la dirección 0, así que un
  cero solo puede significar "no se capturó".
- **PSR volvió a la foto** como fila propia (`PS xxxxxxxx`): son las banderas que empujó la excepción
  (interrupciones, modo, caché) y se había quitado por 14 B el 23-12.
- Para pagarlo se quitó código, no aire: cuatro `ap(d, " ")` son ahora un store de un carácter, el caso vacío
  usa una sola cadena (`"TR ---"`), `eq_db_txt` divide por 256 con un desplazamiento y una máscara (el operando
  no es negativo), y `eq_hz_txt` pide los kilohercios una vez en lugar de dividir y sacar módulo.
- La unidad `" ms"` de la fila EV se fue con los bytes: el número son milisegundos por el nombre del campo
  (`uptime_ms`) y la consola imprime la misma palabra.

Medido en el build de destino (run `51497916404`): `graph (the pages)` **116 998 / 117 000** (+2),
imagen 580 480 B, y los dos guards de divides en verde. Las seis filas de la página 2 quedan dentro del panel
y sin pisarse en los tres registros que dibuja `--crash2`.

## 9. DRUM_PATH: 1 000 -> 973 instrucciones ponderadas (2026-12-24)

El lazo por muestra del camino de batería tenía trabajo repetido, no un divide de más.

- **FOLD plegaba tres veces y la tercera no servía.** La función `f(v) = v > 16384 ? 32768 - v : v < -16384 ?
  -32768 - v : v` es impar, es la identidad dentro de ±16384, y `f(f(v))` siempre cae dentro de esa banda. Por
  eso `f(f(f(v))) == f(f(v))`: el tercer paso era trabajo muerto dentro de un lazo anidado dentro del lazo por
  muestra, que el medidor pesa doble.
- **`f(f(v))` es un triángulo de período 65 536**, así que se calcula sin lazo: se toma `|v|`, se enmascara al
  período y se refleja una vez.
- **El paso a frecuencia completa ya no pregunta por muestra.** `i ? y[i - 1] : v->hl` tenía la misma
  respuesta para n − 1 muestras; la muestra 0 se saca del lazo. Se saca **después**, no antes: sacarla primero
  cambiaba el sonido (el test de PITCH leyó 26 donde el lazo lee 24) porque esa línea pisa `y[0]`, que el lazo
  todavía lee como muestra anterior de i = 1. Está anotado en el código.

Medición, clase AC791N estática sobre el ELF de `10df92e7` (run `51503898502`):

| línea | antes | después |
|---|---|---|
| `dx_run` | 427 | **400** |
| `DRUM_PATH` | 1 001 | **973** |
| instrucciones de `dx_run` | 1 104 | 1 103 |
| instrucciones en lazos | 395 | 392 |

Lo que se comprobó, y con qué clase:

- la forma cerrada es igual al lazo para los 163 841 valores que el `clamp` puede producir y 200 000 al azar
  (**aritmética en host**);
- las ocho comprobaciones de `tests/drumx_test` pasan en host x86-64, incluida **FOLD: cada sonido otro, nunca
  a fondo de escala**;
- **25 renders de demostración (5,5 MB) son idénticos byte a byte antes y después**, con FOLD 0 y con FOLD 127
  (**audio renderizado en host x86-64**, no la unidad).

## 10. Pendientes

- Los diez motores ya no tienen divides en bucles; el siguiente paso con sentido es **contar ciclos en la
  unidad** (no disponible aquí) y no seguir recortando instrucciones a ciegas.
- `DRUM_PATH` sigue en 1 000/1 001 y `FM6_PATH` en 400/400: cualquier trabajo nuevo en la batería o en FM6
  necesita un recorte previo en el mismo camino.
- Los divides restantes con potencia de dos (79) están en rutas de un píxel o de una vez por cuadro; no se
  tocan sin una medición que lo pida.
