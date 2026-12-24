# Estabilidad, tres fases: rescate, diagnóstico físico y primeras correcciones

Este es el checkpoint de la fase 1/3 (2026-12-24). Dos rutas avanzaron en paralelo: A, el dispositivo físico
conectado; B, el repositorio, sus gates y sus crasheos. La A funcionó y sus resultados alimentan a la B.

Nada de esto se probó escribiendo en la FM-1: todo lo que se hizo con la unidad es de lectura.

## 1. Estado real del repositorio al empezar (comprobado, no heredado)

| dato | valor |
|---|---|
| `main` en el origen | `caf034f0`, el build de release de `a513f729` (CI) |
| rama de trabajo | `measure/fase1-div` (contiene `main`; sus commits propios van después) |
| última release publicada | **`v3.5.53`**, publicada el 2026-12-24 16:17 UTC (antes era `v3.5.52`) |
| versión del árbol en `main` | **v3.5.53**, ya empaquetada y publicada |
| versión del árbol en la rama | **v3.5.54**, sin etiquetar |
| issues abiertos | **1**: #113, el reporte de crash del usuario `christianjirefjord` |
| gates de `main` medidos el 24/12 | `host tests` ✅ (`51615066481`), `target build` ✅, `coherence` ✅ |
| `release package` / `tag and publish` | **success**: `v3.5.53` quedó publicada, y el sitio vivo la sirve |
| `pages` | **failure**, y era falsa: el sitio **sí** sirve `v3.5.53` (ver §4bis) |

## 2. RUTA A — el FM-1 está conectado y habla

Se identificó el dispositivo y se estableció comunicación **de lectura** en menos de 15 minutos. No hace falta
UART ni modo de descarga.

| comprobación | resultado |
|---|---|
| dispositivo USB | `USB\VID_1209&PID_0001` — VID 1209 es el rango de pid.codes (hardware abierto) |
| nombre en Windows | **Felucca**, clase MEDIA; una sola interfaz (`MI_00`) que lleva audio y MIDI |
| puertos MIDI (WinMM) | salida 1: `Felucca`; entrada 0: `Felucca` |
| puerto COM / CDC | ninguno: el firmware no expone serie por USB en este modo |
| puerto de consola | ninguno por USB-MIDI: la consola no tiene transporte SysEx (sólo UART) |
| modo | firmware normal (no es el cargador `ota-FM-1_…`) |
| respuesta al protocolo del lector de pantalla | **sí**, ver abajo |

### Lo que la unidad dice de sí misma (leído de la unidad, no del repositorio)

Se envió por USB-MIDI el `HELLO` del *FM-1 Screen Reader protocol* (`F0 7D 53 52 01 01 F7`, sólo lectura) y la
unidad contestó:

- `HELLO v1 from 'Quantum GammaWave v3.5.52'` — **la unidad física corre v3.5.52**, la release publicada.
- `SAY/NOW 'HOME MAIN'` — está en HOME, viva y estable; respondió 4 de 4 veces en 8 s.

Herramienta nueva: **`tools/fm1_watch.py`** (WinMM por `ctypes`, sin paquetes). Manda `HELLO` cada 2 s, `WHERE`
cada segundo y escribe con marca de tiempo cada frame `SAY` en `build/fm1_watch.log`. Es **sólo lectura**: los
únicos frames que puede enviar son `HELLO`, `WHERE` y `BYE`; no manda notas, ni parámetros, ni direcciones de
flash. Sirve exactamente para lo que pide la fase: una unidad que se reinicia o que muestra una página roja deja
sus últimas palabras en ese registro, sin escribirle nada.

Lo que **no** se puede hacer por este canal: leer el registro de crasheo guardado en la unidad (el protocolo del
lector no tiene comando de volcado y no hay consola por USB-MIDI). Para eso haría falta UART o que el firmware
publique un comando; queda como pendiente concreto, no como suposición.

## 3. RUTA B — el crasheo del reporte #113

El reporte (v3.4.64, `christianjirefjord`): al cargar un proyecto guardado, los LED parpadean al azar y la unidad
muestra la página roja:

```
CAUSE PC OUT OF RANGE · VEC 00000001 CPU EXCEPTION · CORE 0 STAGE 5 PAGE 68
PC 02858E04 ? · RETS 0204108E · SP 01C7BFFC · STK 1312 · ENG 10
```

Lo que ya estaba investigado y sigue en pie (`docs/FASE1_BUG113_CRASH_2026-12-20.md`):

- `0x02858E04` es **`0x02058E04` con el bit 23 puesto**, y `0x02058E04` cae dentro de `draw_graph`, seis bytes
  después de un `rets`. Es decir: la dirección no es basura de memoria; es una dirección de XIP con un bit de más.
- `RETS 0x0204108E` cae justo después de `call large_kind` dentro de `graph_h`, y no hay ninguna llamada entre ese
  retorno y la tabla de `draw_graph`: **las dos lecturas no encajan**, y ése es el eslabón que falta.
- La ruta de carga ya está instrumentada y fuzzeada: `UI_ONLY=load_fuzz` muta un campo por proyecto válido, lo
  empaqueta, restaura y dibuja. 400 mutaciones, 120 aceptadas, 120 restauradas y dibujadas, **0 errores de
  ASan/UBSan**. No hay escritura fuera de límites demostrada en la restauración.

Lo que agregó esta fase, comprobado en el árbol:

- **Las lecturas de motor con punteros no son el agujero.** `proj_import`, `project_restore_runtime` y
  `project_recall_sound` pasan las tres por `proj_engines_ok(q)` (`project.c:564`), que exige `engine < NENGINES`
  para las seis pistas antes de tocar `ENGINES[]`. `sound_put` (línea 1639) lee `ENGINES[e]` con `e` ya validado.
  La hipótesis "un motor fuera de rango salta a basura" queda **descartada** por el código, no por opinión.
- **El registro ya distingue captura parcial de completa**, que es lo que pedía la fase: `fm1_crash.h` define
  `FM1_CR_NESTED`, `FM1_CR_FULL`, `FM1_CR_USP` y `FM1_CR_USP_SUP`; el bloque de RAM **borra** la palabra de flags
  como primer almacén y el tail pone `FULL` como último, así que una captura cortada se lee parcial por
  construcción. El registro guarda además `usp` (el SP interrumpido, no el del manejador), `etm[4]` (traza de
  ramas), `early`, `stage`, `page`, `core` y `stk_used`. Y desde esta fase el registro también **sobrevive a un
  corte de alimentación** en la pareja A/B de flash (`crash_flash.c`, prueba `crash_flash_test`: 10 comprobaciones).
- **Conclusión honesta**: el #113 **no** está cerrado. Lo que cambia es que la clase "motor fuera de rango" está
  medida y descartada, y que el próximo reporte con esta página dirá si el bit de más viene del `pc` guardado o
  del código que saltó.

### El paso siguiente, concreto

1. Con el registro en flash de esta fase, un reporte nuevo **conserva** el `pc`, el `rets`, el `usp` y la traza `etm`
  aunque la unidad se apague: la próxima captura se puede leer completa.
2. Calcular `pc & ~(1u << 23)` en el decodificador (`crash_info.h`) y, si el resultado cae dentro de XIP, decirlo
  en la página: eso separa "un bit de más en el registro" de "un salto a basura" en la propia foto. Cuesta unos
  40 B de XIP **y por eso no se hizo en esta fase**: la rama está 1 926 B pasada y no se agrega código sin
  recuperar antes esos bytes.

## 4bis. Pages: un rojo que decía lo contrario del sitio

La corrida `51622958369` (deploy del commit de release `caf034f0`) terminó en rojo y el sitio publicaba la
release. Leído el registro, paso por paso:

- primer intento de `deploy-pages`: `Fetching artifact metadata failed. Is githubstatus.com reporting issues...` —
  un error transitorio de la API de GitHub, que el propio mensaje pide reintentar;
- segundo intento: **creó el deployment** (`Created deployment for caf034f0…`) y publicó;
- tercer intento: salteado, y el paso que verifica el sitio vivo (`the published origin serves this release`)
  también salteado, porque GitHub antepone `success()` a un `if:` que no llama a una función de estado. Sin ese
  paso, la corrida no dijo **nada** sobre el sitio.

Comprobado en este host con la red: `tools/site_check.py` **todas las comprobaciones ok**, y
`/firmware/versions.json` del sitio vivo publica `3.5.53` con su SHA-256 y su tamaño.

Corrección (`.github/workflows/pages.yml`, sólo CI, sin subir versión): los tres intentos llevan
`continue-on-error: true` —son reintentos, no veredictos— y el veredicto es el paso que lee el origen vivo, que
ahora corre siempre (`!cancelled()`). Un deploy que de verdad no se aplicó sigue terminando en rojo ahí; uno que
sí se aplicó termina en verde, aunque un intento anterior haya fallado por la API.

## 4. Recursos, medidos (no se movió ningún presupuesto)

| medida | valor | clase |
|---|---:|---|
| XIP del build que se publica (`FELUCCA_FLASH=1`), rama | **desborda 1 926 B** | CI AC791N (`51607095671`) |
| XIP sin almacenamiento (`FELUCCA_FLASH=0`) | 554 480 B de 584 306: **29 826 B libres** | CI AC791N |
| `main` (`393a2400`, v3.5.53) | 580 384 B de 584 306: **3 922 B libres** | CI AC791N (`51608381845`) |
| coste del subsistema de almacenamiento y OTA | ≈ **31,7 KB** | diferencia de las dos configuraciones |
| RAM `.data+.bss` | 88 128 B de 98 304: 10 176 B libres | CI AC791N |
| `.noinit` | 15 648 B, sin relleno | CI AC791N |

Sin cambios de presupuesto, sin quitar funciones y sin tocar motores, presets ni polifonía.

## 5. Entregado en esta fase

- `tools/fm1_watch.py`: lector de pantalla del FM-1 por USB-MIDI, sólo lectura, con registro fechado.
- `build/fm1_watch.log`: la prueba física de que la unidad responde (v3.5.52, HOME MAIN).
- Este documento.
- Commits: ver `git log` de `measure/fase1-div` desde `677b5798`.

## 5bis. Fase 2/3 — 2026-12-24, forense y carga física

### El caso A (#113) resuelto contra el ELF exacto de la release que crasheó

El artefacto de `v3.4.64` ya no existía (más de 400 artefactos después). Se reconstruyó **desde la etiqueta** con
`target.yml` (`v3.4.64`, corrida `51624814818`, success, artefacto `ac791n-e2b5f7eb`), así que el desensamblado de
abajo es el del binario que la unidad corría cuando falló, no el del árbol de hoy.

| lo que dice el registro | en el ELF exacto de `v3.4.64` |
|---|---|
| `PC` 0x02858E04 | con el bit 23 quitado, `0x02058E04` = `draw_graph+0xFC` |
| la instrucción en ese PC | `[sp+8] = r2`, justo después de `r1 = h[r6+2]` y `r2 = h[r6+0]` |
| el puntero de esas cargas | `r6 = &graph_pname + 164` = `0x1C09250`, una dirección **fija de RAM**, no un puntero de usuario |
| lo último que se llamó | `call graph_h` en `0x02058DFA` |
| `RETS` 0x0204108E | `graph_h+6`, o sea el retorno **del marco de dentro** |

Las dos cargas de `graph_pname+164` no pueden fallar: la dirección es una constante. El `PC` del registro **no es la
instrucción que falló**: es un punto de reanudación, y el par `(PC, RETS)` está uno y dos marcos por encima del
fallo. Ninguna de las dos palabras es un salto a basura, que era la hipótesis del documento del 20 de diciembre.

Eso cierra la forma del caso A: el fallo ocurrió **dentro de algo que `graph_h` llamó desde el frame de dibujo** —la
lectura de flash que el caso A ya nombró— y el manejador guardó el marco de arriba. La corrección de v3.5.13
(`graph_bank_refresh()`, fuera del frame) es la correcta para esta captura, y `tests/render_flash_test.py` la sostiene
en cada corrida.

**Lo que la captura no puede decir, y por eso no se declara cerrado del todo**: si el PC guardado es el marco de
arriba por un anidamiento o porque el hardware guarda el retorno del `call`, el registro no lo distingue. La bandera
que lo diría (`FM1_CR_NESTED`) existe, pero la captura de `v3.4.64` es anterior a ella. El registro de hoy sí la
trae: **la próxima captura de la unidad lo dice sola**.

### Carga física real, con la unidad conectada

`tools/fm1_stress.py` (nuevo) toca y escucha **en el mismo proceso**, porque WinMM da un puerto por proceso: medido
hoy, un segundo `midiOutOpen` sobre "Felucca" falla con el lector abierto. Manda acordes por seis canales, CC1, CC74,
CC123 y reloj, y pide `HELLO` cada 2 s mientras toca.

Corrida de 30 s: **829 mensajes**, **15 respuestas `HELLO`**, pantalla en `HOME MAIN`, mensajes `MIDI IN -> T3/T4/T5`
(las pistas reciben), **sin crasheo**. Registro en `build/fm1_stress.log`.

Esto dice que la unidad aguanta 30 s de carga MIDI sin caerse. **No dice que sea estable**: los fallos de los
reportes vienen de cargar proyectos guardados y de horas de uso, y la unidad sigue corriendo v3.5.52.

### XIP: la brecha no era del árbol, era de la rama

La rama estaba 1 926 B por encima de XIP mientras `main` tenía 3 922 B libres. **Fusión de `main` en la rama**: sin
conflictos, 21 archivos, `coherence` en verde. **Y el desborde siguió siendo exactamente 1 926 B** (corrida
`51627420328`, `region 'XIP' overflowed by 1926 bytes`), así que la fusión no era la causa.

Medido después: `git diff up/main -- firmware/src firmware/hal` = **23 archivos, 509 inserciones** que la rama tiene y
`main` no. El desborde es **el trabajo propio de la rama**, no el subsistema de almacenamiento/OTA (la atribución de
la fase 1 era imprecisa). Con 3 922 B de margen en `main` y 509 líneas nuevas encima, la rama pasa por 1 926 B. La
tarea de XIP de la fase 3 tiene nombre: bajar esas 509 líneas (o publicarlas en partes) a 1 926 B de menos, sin
cambiar presupuestos.

### Qué líneas de la rama cuestan esos bytes, medidas una por una

El per-módulo de la rama no existe: sin enlace no hay `felucca.map`. Se midió al revés, con **corridas de sondeo**:
cada rama `probe/*` es la rama con **un solo archivo** devuelto a `main`, y el `target build` dice cuánto baja el
desborde. Los números de acá son de esas corridas, no de una estimación.

| Sondeo | Archivo(s) de vuelta a `main` | Desborde de XIP (AC791N) | Ahorro |
|---|---|---|---|
| base | nada | 1 926 B | — |
| `s1` | `gfx.c` | 1 598 B | **328 B** |
| `g1` | `crash_info.h` + `ui_dxb_crash.c` | 1 670 B | **256 B** |
| `g3` | `gen_tables.c`, `lz4_tab.c`, `drumx_voice.c`, `voice.c`, `mod.c`, `params.c`, `menu_items.c` | 2 206 B | **+280 B** (peor) |
| `g2` | los seis de dibujo | no compila (`static_assert` del mezclador) | — |
| `g4` | `core.h`, `main.c`, `storage.c`, `settings_persist.c`, `ui.c`, `ui_input.c` | no compila (`OBJ_CRASH` sin declarar) | — |

Lectura: el trabajo de la rama **no tiene un dueño único** de 1 926 B. `gfx.c` son 328 B, la página de crasheo 256 B,
y `main` **no** es más chico en el motor: devolver ese grupo **empeora** el desborde en 280 B. No alcanza con devolver
dos archivos: faltan ~1 300 B repartidos en el resto del trabajo propio.

Lo que la rama no puede hacer es mezclarse de a mitades: `g2` y `g4` no compilan porque las dos mitades se llaman entre
sí. Por eso la rama se recorta **por archivo completo**, no por bloque.

Estado: el recorte de `gfx.c` **no alcanza** para verde. `aa6d04d5` deja el `AC791N build + memory budget` en
`overflowed by 1598 bytes`, y la rama sigue roja. Ojo con leer un run: el `success` de un sondeo era del job de
`coherence`, no del target.

Lo pendiente es decidir cuáles de las 509 líneas se parten a un release aparte; con estos números hace falta sacar
~1 600 B más de dibujo/UI, que es donde está el resto del trabajo.

### Los 300 B de la v3.5.54: no existían, los puso la herramienta

Comparando dos herramientas, no dos builds. Para el **mismo** commit `caf034f0` (v3.5.53):

- la compuerta de `target.yml` mide `XIP 580 384 of 584 306 B (3 922 free)`;
- `resources.json` del mismo run mide `used 580 080, free 4 226`.

Diferencia fija: **304 B** que una cuenta y la otra no. La comparación que hice (4 226 de `resources.json` de v3.5.53
contra 3 926 de `resources.json` de v3.5.54) mezclaba commits distintos con la misma herramienta y estaba bien
medida; lo que no vi entonces es que el número de la compuerta dice otra cosa. Con la compuerta, la serie real es:

| Versión | commit | XIP image | libre | XIP code |
|---|---|---|---|---|
| v3.5.53 | `caf034f0` | 580 384 | 3 922 | 470 924 |
| v3.5.54 | `c520bb63` | 580 380 | 3 926 | — |
| v3.5.55 | `3765babb` | 580 432 | 3 874 | 470 936 |

Así que la v3.5.54 **no costó 300 B: costó −4 B** (más chica que la .53). La v3.5.55 costó **+48 B**, y el ELF lo
dice símbolo por símbolo: `.text` +36 B, `.boot_blob` +12 B, `.ram_text` −8 B. Dentro de `.text`, `crash_show`
**+28 B** (el `case 0xFFFFFFFFu` que devuelve `"NO VECTOR"`: la cadena y la comparación) y el resto es el
renombrado que hace LTO (`page_desc`, `gw_wraith_glyph`, ±16 B que se cancelan). Del otro lado, `fl_write` −6,
`ota_erase` −6, `st_erase` −6, `fl_prog_ram` −4, `fl_erase4k_ram` −2: las 30 B que dejó libre sacar `took_us`.

Conclusión: **no hay 300 B que recuperar**. Hay 48 B gastados a propósito en v3.5.55 para que el reporte dejara de
mentir, y un desfasaje de 304 B entre dos instrumentos del mismo run, que conviene unificar (el número de la
compuerta es el que el enlazador usa).

## 6. Pendientes que pasan a la fase 3

1. **XIP**: el desborde de 1 926 B lo pone el trabajo propio de la rama (23 archivos, 509 líneas sobre `main`), no el
   almacenamiento/OTA. Nombrado por sondeos: `gfx.c`, `ui_draw.c` y `drumx_voice.c` (cada uno > 1 926 B). `gfx.c` ya
   Medido: cada sondeo ahorra 328 B (`gfx.c`), 256 B (página + `crash_info.h`) y el motor no ahorra nada. Falta
   sacar ~1 600 B de dibujo/UI y decidir qué se parte a un release aparte.
2. **#113**: conseguir una captura nueva con el registro en flash y aplicar el paso 1 de arriba.
3. **Consola por USB-MIDI**: sin ella no se puede volcar el registro desde una unidad que arranca pero no dibuja.
   Es la instrumentación que más falta para diagnosticar sin desarmar nada.
4. `release package` de `main` (`a513f729`): verificar su resultado antes de cualquier release.
5. Etiquetas: `v3.5.52`, `.53` y `.54` siguen sin etiqueta; `release_due.py` lo dice en cada corrida.
