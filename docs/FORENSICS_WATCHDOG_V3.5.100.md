# FORENSE — WATCHDOG RECURRENTE EN v3.5.100 (prefase P0)

Fecha de la captura: 2026-12-27, 15:00–15:25 UTC (lecturas 0x14 sobre la unidad encendida).
Firmware instalado: **v3.5.100** (tag `v3.5.100` = `7a6e804ad4f3ce7d3f6b91c8b7de112eb9a197ab`, release del
2026-12-27T09:59:34Z).
Canal de lectura: SysEx `0x14` por MIDI (sólo lectura; ver §3). Ningún firmware se escribió, ningún registro se
borró y la unidad no se reinició a pedido.

---

## 1. Qué se recuperó

| Artefacto | Archivo | SHA-256 |
|---|---|---|
| Registro 0x14, primera lectura | `artifacts/forensics/v3.5.100-watchdog/fm1_crash_after_watchdog.json` | `9d05f5b7…2a3525` |
| Registro 0x14, segunda lectura | `…/fm1_crash_read_b.json` | `f94900aa…8aabb6` |
| Registro 0x14, tercera lectura | `…/fm1_crash_read_c.json` | `f6eef24c…022188` |
| ELF exacto | `…/felucca-v3.5.100.elf` | `2d6ab820…27a8b7` |
| MAP exacto | `…/felucca-v3.5.100.map` | `10e1c3df…38d2b9` |
| Desensamblado | build del release, `felucca.dis` (no se copia: 9 MB, mismo build que el ELF) | — |

**Prueba de identidad de los artefactos**: el paquete `felucca-v3.5.100.fwsc` del build local tiene SHA-256
`4d59a270d3ff56f0fd0fe8164c3a4658a8c1ad8ec1ea27233b1369c108724841`, que es exactamente el que publica el
release v3.5.100 en su `SHA256SUMS`. El ELF y el MAP salen de ese mismo build (marco local `felucca.bin`
580 804 B = el `.bin` que cubre el XIP del release). No se usó el ELF de `main` ni el de v3.5.103.

## 2. Transcripciones literales de la pantalla (sin corregir)

Primera pantalla, como la pasó el propietario:

```text
CRASHv3.5.100
CAUSEWATCHDOG VECFFFFFFFFNO VECTOR COREO PAGE3 LOOP 181360ms AUD+O TOGETHER PC C00000CON/A RETC0000000 SP IQA0001CC WATCHDDO STKOENGOAUDO
GA 16HOLO EMUCOOOOCODEGOOCOOOOO C100PK00
```

Segunda pantalla:

```text
TR0002C470 TR000757BB TR000757BB TROOOOOODO PV902005B70
```

Tabla de campos: **confirmado / dudoso / ilegible**.

| Campo | Lo que muestra | Estado | Qué es (código de v3.5.100) |
|---|---|---|---|
| CAUSE | WATCHDOG | confirmado | `reset = 4`, bit de `P3_RST` |
| VEC | FFFFFFFF | confirmado | hang: no se tomó vector (`main.c`, `h->vec = 0xFFFFFFFF`) |
| CORE | 0 | confirmado | `core` |
| PAGE | 3 | dudoso (OCR "PAGE3") | `page` del registro (en las lecturas reales vale 0) |
| LOOP | 181360 ms | confirmado por aritmética | `etm[0]` = `felucca_dbg.loop_ms` |
| AUD | +0 TOGETHER | confirmado | `etm[2]-etm[1] = 0` (< 64) → el audio se paró con el loop |
| PC | C00000CON/A | **ilegible** | el registro de hang lleva `pc = 0` y la página imprime `N/A` (`cr_pc_region(0)`) |
| RET | C0000000 | **ilegible** | `rets = 0`: el hang no escribe `rets` |
| SP | IQA0001CC | **ilegible** | `usp = 0`: el hang no escribe `usp` |
| STK | 0 | confirmado | `stk_used = fm1_top_stack_used()` → 0 en un registro de hang (ver §6.4) |
| ENG/AUD | 0/0 | dudoso | de `icfg`: `cr_ic_eng` / `cr_ic_lost` |
| TR 1..4 | 0002C470, 000757BB, 000757BB, 00000000 | confirmado | `etm[0..3]` **crudos**, ver §5 |
| PV | 902005B70 | dudoso, se lee `9 02005B70` | `PV <count decimal> <pc hex>` |

## 3. Verificación del lector 0x14 y prueba de que no escribe

`tools/fm1_crash.py` (`--help`: `--save`, `--port`, `--timeout`, `--hex`). Envía el SysEx `0x14` con un nonce
nuevo, comprueba versión, nonce, CRC16 propio de la unidad y longitud exacta del registro (96 B), y escribe el
JSON. El firmware responde copiando `fm1_crash` de `.noinit` y nada más: no hay camino de escritura en el
comando. **Prueba empírica**: el `count` del registro subió entre lecturas (15 → 18 → 20) y **nunca fue alterado
por leerlo**; los tres JSON conservan el nonce y el CRC de cada respuesta. La segunda y la tercera lectura
muestran además que el registro se reescribió por resets nuevos, no por el lector.

Integridad de las tres capturas: `FM1_CR_FULL` presente (`nested = 0x2` → bit 2), CRC ok, nonce ok, 96 B.

## 4. Los tres registros reales (el dato central)

| Lectura | count | vec | stage | page | reset | nested | icfg | early | uptime_ms (frames) | etm[0] ms | etm[1] | etm[2] | etm[3] |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| A 15:0x | 15 | FFFFFFFF | 5 | 0 | 4 WDT | 2 | 0x00000C00 | FFFFFFFF | 8 276 | 176 984 | 655 306 | 655 307 | 0 |
| B | 18 | FFFFFFFF | 5 | 0 | 4 WDT | 2 | 0x00080C00 | 00000001 | 8 256 | 176 565 | 775 690 | 775 690 | 0 |
| C | 20 | FFFFFFFF | 5 | 0 | 4 WDT | 2 | 0x00080C00 | 00000001 | 7 898 | 169 165 | 832 430 | 832 431 | 0 |

Lo que dicen estos números, y su clase de evidencia (**código + registro físico**):

1. **Tres cuelgues en ~20 minutos con la unidad quieta**, sin interacción: `count` 15 → 18 → 20. El fallo es
   frecuente y **espontáneo**, como en el reporte del propietario.
2. `stage = 5` = **DRAW** (`main.c`, "5 DRAW: la página, su graph y el blit") en los tres. El loop murió
   dibujando, no en un menú ni en audio.
3. `nested = 2` = FULL y **nada más**: no hay marca `/XIP` (ventana de flash), ni `/IRQ` (interrupciones
   enmascaradas por el camino de flash), ni `STALL` (reloj congelado). Es decir: en el instante del reset no
   estaba abierta la ventana de flash ni la marca de IRQ apagada, y el detector de stall no lo vio.
4. `etm[3] = 0` → **no** estaba dentro de la ISR de audio.
5. `etm[2] - etm[1]` = +1, 0, +1 → `AUD+1`, `AUD+0`, `AUD+1`, siempre **TOGETHER**: el audio no sobrevivió al
   loop, se paró con él. Es un **paro del chip**, no un bloqueo lento del loop.
6. **`loop_ms` = 169–177 s en los tres**, y `uptime_ms` (frames dibujados de la corrida) = 7 898–8 276 ≈ 8 192
   = 2^13. A ~46.5 fps, 8 200 frames son 176 s: **el loop latió hasta ~3 minutos y ahí se paró**, en las tres
   corridas, con el mismo valor. No es aleatorio: es un plazo.
7. `early = 1` en B y C → el registro **anterior** que esta captura reemplazó tenía `vec = 1`, o sea un
   **CPU EXCEPTION** (`VEC 00000001`), no un hang. Ese fallo ocurrió y después un hang lo reemplazó: hay dos
   familias mezcladas (excepción y cuelgue), como ya separaba `docs/INCIDENTE_V3595_2026-12-27.md`.
8. `icfg` byte 8..15 (`wdt_con`) = **0x0C** en las tres. **Abierto**: `fm1_wdt_arm(t)` escribe `(t|0x50)` en
   `P3_WDT_CON`; el valor archivado no se decodifica con esa codificación, así que falta medir qué devuelve una
   lectura de `P3_WDT_CON` (no se asume).

## 5. TR y PV: qué son de verdad

En `firmware/src/ui_dxb_crash.c`, `crash_page2()` imprime `af(b, "TR ", c->etm[i], CR_HEX)` para `i = 0..3` y,
si `fm1_cr_prev[0] != 0`, `PV <fm1_cr_prev[0] decimal> <fm1_cr_prev[1] hex>`.

`etm[0..3]` **no significan siempre lo mismo**:

* **Fallo**: los escribe el tail de `fm1_irq.h` → **traza de ramas** (direcciones de retorno).
* **Hang**: los escribe `main.c` en el bloque del watchdog → **quién se paró**:
  `etm[0] = loop_ms`, `etm[1] = loop_halves`, `etm[2] = halves` al reset, `etm[3] = prev_in_audio`.

**Demostración con la captura del propietario**: `TR 0002C470` = 181 360 decimal = **exactamente el `LOOP
181360ms` de la página 1**. `TR 000757BB` = 481 211 = las mitades de audio (`etm[1] = etm[2]` → `AUD+0`, que es
lo que muestra la pantalla). `TR 00000000` = `etm[3] = 0`, no estaba en la ISR. Por tanto **los TR de esta
captura son contadores y no se simbolizan**; cualquier simbolización sería inventada.

`PV`: el texto real de la fila es `<count> <pc>` separados por un espacio; el OCR perdió el espacio y leyó mal
una B (`902005B70` → **`9 02005B70`**), que da count 9 y pc 0x02005B70. Con la herramienta:
`PV: previous incident count 9, its pc 0x02005B70`. Nivel de confianza: **medio** (depende de un carácter del
OCR); el `count` 9 es coherente con que después vinieran 15, 18 y 20.

PC, RET y SP no son direcciones utilizables **por construcción**: en un hang, `main.c` hace `memset(h, 0, …)` y
sólo escribe `magic, vec, count, stage, page, reset, uptime_ms, stk_used, icfg, early, gx, etm[0..3]` y
`nested`. La página imprime ceros y `N/A`. No hay PC del hang; es una limitación del registro, no un dato
corrupto.

## 6. Preguntas abiertas, con lo que falta exacto

1. **STK = 0.** `h->stk_used = fm1_top_stack_used()` → `fm1_stk_report(&u,&us,&s,&ss); return s;` (stack del
   supervisor). En un registro de fallo ese campo midió 1 080–1 312. En los tres registros de hang es 0, igual
   que en las capturas de v3.5.94/95: falta comprobar si el paint del arranque (`fm1_irq.h:342`) es el único que
   lo llena y el bloque de hang lo llama antes. **Dato que falta**: el valor de `fm1_stk_report` en el arranque;
   se obtiene en host con `tests/` o leyendo el campo en un registro de fallo del mismo build.
2. **Qué es exactamente `wdt_con = 0x0C`** en el registro (§4.8).
3. **Por qué a los ~177 s**: el plazo se repite en tres corridas y en la captura del propietario (181 s). Falta
   correlacionar con lo periódico del firmware a ese plazo (autosave, escritura de flash diferida, contadores de
   2^13 frames) — **no** se afirma ninguna causa sin medida.
4. **La excepción previa (`early = 1`)**: hubo un `vec = 1` antes de B y C. Falta su PC (el registro la pisó;
   `fm1_cr_prev` sólo guarda count y pc, y el pc se perdió porque el hang escribe su propio registro).
5. **`page = 0`** en las tres lecturas frente a PAGE 3 en la foto: el campo es el `prev_page` del arranque
   anterior; hay que ver si el dibujo de la página de cuelgue lo reescribe. Abierto, no concluyente.

## 7. Hipótesis descartadas por esta evidencia

* **"Es la ventana de flash / XIP apagado"**: descartado para estos tres cuelgues; `nested` no tiene `0x10`.
* **"Es el detector de stall del reloj"**: descartado; `nested` no tiene `0x40`, y `stage` es 5, no 10.
* **"El cuelgue está dentro de la ISR de audio"**: descartado; `etm[3] = 0`.
* **"El audio siguió y sólo se paró el loop"**: descartado; `AUD+0/+1` < 64 en los cuatro registros.
* **"Los TR de la foto son direcciones de código y hay que simbolizarlas"**: descartado por aritmética (§5);
  `TR 0002C470` es 181 360, el `LOOP` de la misma pantalla.

## 8. Hipótesis vivas (con nivel de confianza)

1. **Alto**: el chip deja de ejecutar instrucciones ~3 min después del arranque, con interrupciones no marcadas
   como apagadas y con ambas mitades del sistema paradas (loop y audio). Encaja con un **spin con IRQ
   enmascaradas fuera del camino que pone `FM1_CR_IROFF`**, con un **halt/cuelgue del core** o con una **falla de
   fetch XIP** que no llega a tomar vector. Lo que falta para separarlas: saber si `P3_WDT_CON` leído al reset
   dice que el contador siguió corriendo (lo dice un cuelgue de chip) y ver el valor de `FM1_CR_IROFF` en el
   instante exacto, hoy sólo se puede inferir del byte archivado.
2. **Medio**: hay **dos familias** (la excepción `vec = 1` que sobrevive como `early = 1` y el hang posterior).
   La corrección de Fase 1 tiene que atacar la excepción también, no sólo el watchdog.
3. **Medio**: el plazo de ~177 s es una operación periódica. Se demuestra o se descarta con un contador de
   eventos de arranque, no con una auditoría.

## 9. Herramienta reproducible

`tools/fm1_tr.py`:

```bash
# el registro real, con su verdict de hang y las palabras decodificadas
python3 tools/fm1_tr.py --record artifacts/forensics/v3.5.100-watchdog/fm1_crash_after_watchdog.json \
    --elf artifacts/forensics/v3.5.100-watchdog/felucca-v3.5.100.elf \
    --map artifacts/forensics/v3.5.100-watchdog/felucca-v3.5.100.map --pv "9 02005B70"

# palabras sueltas: valida, normaliza (offset + 0x02000000), resuelve símbolo+offset y muestra contexto
python3 tools/fm1_tr.py --words 058E04,04108E --map artifacts/forensics/v3.5.100-watchdog/felucca-v3.5.100.map \
    --dis build/felucca.dis
```

Qué hace: (1) acepta las TR y PV; (2) valida el formato; (3) decide **contador vs dirección** a partir de
`vec`; (4) para un fallo suma la base `0x02000000` sólo si la palabra cae dentro del span del `.text` del MAP;
(5) resuelve símbolo y offset en el MAP de ese build; (6) imprime el contexto de instrucciones del `.dis` del
mismo build; (7) marca las palabras repetidas. No inventa símbolos: fuera de todo símbolo imprime `???`.

**Comprobación de que la simbolización vieja no vale**: `0x02058E04`, que en v3.4.64 se leyó como
`isr_timer5+2`, en el ELF de v3.5.100 es **`graph_pop_plate+0x270`**. Y `0x0204108E` (el `rets` de v3.4.64) hoy
es `draw_confirm+0x108`. Por eso el mismo número no se puede reutilizar entre versiones.

## 10. Limitaciones de esta prefase

* La unidad corre v3.5.100, que sí incluye la instrumentación de P0 (`early`, `gx`, `icfg[16..23]`): es la
  que hace visible el `vec = 1` previo en B y C. Lo que v3.5.100 no trae es el contexto de una excepción que
  no llegó a su tail: de esa sólo queda el `vec`, no el `pc`.
* No se obtuvo un volcado binario crudo: `fm1_crash.py` sólo escribe JSON (no guarda la respuesta SysEx como
  bytes). Los 96 B se pueden reconstruir del JSON campo a campo; si se quiere el frame original, hace falta
  agregar `--raw` al lector (cambio de tools, sin subir versión).
* No se vio el `.dis` de `main` ni de otra versión: todo se simbolizó con el build del release v3.5.100.
* No se provocó ningún cuelgue ni se reinició la unidad: las tres lecturas son pasivas.

## 11. Qué dato falta para cerrar la causa raíz

1. **El byte de `FM1_CR_IROFF` en el instante del reset**, no sólo el archivado: hoy `nested` dice que no estaba
   puesto. Si el cuelgue ocurre con IRQ apagadas *fuera* de `fl_enter`, esa marca no se escribe nunca.
2. **Un latido que se escriba desde la ISR de TIMER5** y otro desde el loop: los dos juntos separan "el core 0
   dejó de dibujar" de "el core 0 dejó de ejecutar".
3. **La excepción previa**: su `pc` y su `vec`. Con el registro actual se pierde; haría falta guardar los dos en
   `fm1_cr_prev[2..3]` (8 B de `.noinit` ya reservados para el par) o un segundo slot.
4. **Qué corre a los ~177 s**: instrumentación de eventos, no una auditoría.
