# FASE 1/4 — Excepción de CPU espontánea en v3.6.0: qué se demostró, qué no, y qué se corrigió

Fecha: 2026-12-27. Firmware de la unidad: **v3.6.0**. Árbol investigado: `main` en `8855125c` (v3.6.2).
Corrección entregada en **v3.6.3**.

## 1. Identidad exacta del build investigado

| pieza | valor | cómo se comprobó |
|---|---|---|
| tag | `v3.6.0` → `6233bc91` (commit de release de CI) | `git rev-list -n1 v3.6.0` |
| fuentes del firmware | `09a68c31` | mensaje del commit de release |
| `.fwsc` publicado | 610 572 B, SHA-256 `268c3ecceb85f5f74c6e7b301899cc27881cfca754f4373bfc3fd1904224f153` | descargado de la release |
| artefacto local `ac791n-e577c13c…` | `.fwsc` de **610 572 B con el mismo SHA-256** | `sha256sum` de los dos |

O sea: el ELF, MAP, `.dis` y `.bin` del artefacto local **son** el build de v3.6.0. Todas las direcciones de este
documento están resueltas contra ese ELF, no contra `main` ni contra v3.5.100.

## 2. El registro, simbolizado

| palabra | valor | símbolo (ELF de v3.6.0) |
|---|---|---|
| `vec` | 0x00000001 | excepción de CPU (stub 1, `fm1_vec.S`) |
| `pc` = `f[16]` (reti) | 0x020591C0 | **`draw_graph` + 0x208** (función en 0x02058FB8, 21 796 B) |
| `rets` = `f[25]` | 0x0204139A | **`graph_h` + 0x6** (función en 0x02041394, 20 B) |
| `usp` = `f[22]` (la pantalla dice SP) | 0x01C799F8 | dentro de `[_ustack_lo 0x01C76900, _ustack_top 0x01C7A000]` |
| `dbg` | 0x00001000 | bit 12: límite de **PC** de core 0 (`FM1_DBG_C0`) |
| `emu` | 0x00000000 | bit 3 (ventana de stacks) en 0: el `usp` estaba en su stack |
| `nested` | sin FULL | **PART** |

Ventanas de ejecución que el firmware programa (`hal/fm1_guard.h`, `fm1_guard_enable(FM1_GUARD_PC)`):
`[0x02000120, _etext = 0x0208D354]` y `[_rt_start = 0x01C75470, _hot_end-1 = 0x01C7630F]`. `.text` mide
0x08D234 y termina exactamente en `_etext`: **no hay código fuera de la ventana**.

### La instrucción

```
 20591b6:  bf ea ed 40   call -97830 <graph_h : 2041394 >
 20591ba:  03 d6         r3 = r0
 20591bc:  69 61         r1 = h[r6+2]          ; r6 = graph_pname (0x1C09240)
 20591be:  6a 60         r2 = h[r6+0]
 20591c0:  82 22         [sp+8] = r2           <-- pc del registro (reti)
 20591c2:  40 25         r0 = 5
 20591c4:  d0 e9 01 00   d[sp] = r1_r0
 20591d0:  bd ea ac dc   call <cv_rrect>
```

y `graph_h`, entera:

```
 graph_h:
 2041394:  10 04         [--sp] = rets
 2041396:  be ea d6 a0   call <large_kind>
 204139a:  01 16         r1 = r0               <-- rets del registro
 204139c:  50 28         r0 = 72
 204139e:  b1 e8 02 00   if (r1 != 2) { r0 = 122 }
 20413a4:  00 04         pc = [sp++]
```

## 3. Qué dicen y qué no dicen estas palabras

- `pc` está **dentro** de la ventana de código y `rets` apunta a la instrucción que sigue al `call large_kind`
  dentro de `graph_h`. Las dos son direcciones legítimas, y aun así el unit de debug marcó **límite de PC**.
- Esa combinación no puede venir de una ejecución normal en 0x020591C0: la instrucción de `reti` es un store al
  stack, y un store que falla marca el bit 13 (write), no el 12.
- La lectura que sostiene todo: el bit 12 se enciende por un **fetch fuera de ventana**, y `reti`/`rets` son los
  últimos valores válidos que el core tenía, no la dirección que falló. `graph_h` termina en `pc = [sp++]`: si esa
  palabra no era la dirección de retorno, el core salta a donde diga el stack y el fetch de ese destino es el que
  el unit rechaza. Es la única hipótesis que explica las tres piezas juntas (pc válido, rets dentro de un helper de
  20 B que sólo aparece en un camino de retorno, y el bit 12).
- **No está demostrado.** Falta exactamente un dato: el PC que el unit de debug vio fuera de rango (su registro de
  PC de error, que el firmware no lee) y el contenido de `[sp]` en el momento del fault. El árbol no los guarda, y
  la captura es PART.

## 4. Por qué la captura es PART, y el defecto que eso escondía

`fm1_fault_c()` (RAM, `.ram_text.fault`) escribe, antes de la primera llamada: `magic`, `count`, `vec`, `pc`,
`rets`, `emu`, `dbg`, `sp`, `usp`, `psr`, `reset`. **Todo lo demás lo escribe `fm1_fault_tail()`**, que vive en XIP y
sólo se llama si `SFC_CON > 0`. Si una operación de flash tiene XIP apagado (o el chip ocupado), el tail no corre,
`FULL` no se escribe y la página dice **PART**.

Consecuencia: en el registro de la unidad, `core`, `stage`, `page`, `icfg`, `etm`, `stk_used` y las marcas
`/XIP` y `/IRQ` **no son de este incidente**. La foto dice `CORE 0`, `PAGE ?`, `STK 1240931704?` y no muestra
marcas: son residuos del run anterior, no medidas. `cr_boot_show` y la página ya lo avisan, pero el dato que más
importa —¿la excepción ocurrió dentro de una ventana de flash o con las interrupciones enmascaradas?— **no se podía
saber**, porque `nested` se guardaba en 0 y las marcas se OR-ean en el tail.

**Eso se corrigió** (ver §6). Es la pieza que faltaba para leer la próxima captura.

## 5. `EMU` y `DBG`

- `emu = 0`: bit 3 (sp fuera de las ventanas de stack) en 0, consistente con `usp` dentro de `[_ustack_lo,
  _ustack_top]`. La excepción no fue una pila perdida.
- `dbg = 0x1000`: bit 12 únicamente. Ni write (13), ni bus (19-21), ni MMU (7): el acceso era un **fetch**.

## 6. La corrección

`firmware/hal/fm1_irq.h`, bloque RAM del fault (dos stores, sin llamada nueva):

```c
fm1_crash.nested = (uint8_t)(fm1_cr_marks & (uint8_t)~FM1_CR_FULL);   /* antes: 0, y antes del magic */
{ uint32_t cn; __asm__ volatile("%0 = cnum" : "=r"(cn)); fm1_crash.core = cn & 1u; }
```

y en el tail, `fm1_crash.nested = 0u;` pasa a `fm1_crash.nested = fm1_cr_marks;` para no borrar lo que el bloque RAM
ya capturó. El store va **antes** del magic, y con FULL quitado: la regla de v3.5.11 (una captura cortada no se
puede leer como completa) se conserva, y `tests/crash_stability_test.py` la vigila con la forma nueva — un `0` pelado
o un store después del magic fallan ahí.

Efecto: una captura **PART** ahora dice si el fault ocurrió dentro de una ventana de flash (`/XIP`), con las
interrupciones enmascaradas (`/IRQ`) y en qué core — sin depender del tail, que es justo lo que no corrió.

## 7. Pruebas

- `tests/crash_stability_test.py`, `ram_fault_test.py`, `flash_marks_test.py` y `crash_tool_layout_test.py`: verdes en
  host tras el cambio (la regla del orden se actualizó a la forma nueva, no se debilitó).
- `tests/crash_part_test.c` (nuevo, en `tests/run_tests.sh`): **10 comprobaciones verdes en host** sobre el registro
  real de la unidad (pc 0x020591C0, rets 0x0204139A, dbg 0x1000, usp 0x01C799F8): PART no es FULL, la familia es
  `PC OUT OF RANGE`, el PC está en XIP, `EMU=0` es coherente, y las marcas INFLASH/IROFF se leen en una captura que
  nunca llegó al tail.
- **Antes del cambio, la comprobación de las marcas no existía**: el bloque RAM guardaba 0, así que la página no
  podía mostrar ninguna.
- Build de destino **verde en CI** (`target build`, `c32a1e12`): las tres ramas (`AC791N + memory budgets`,
  `WASM`, `FELUCCA_FLASH=0`) pasan, con la regla de "el código RAM no hace llamadas" intacta (`cnum` es una
  instrucción, no una llamada).

## 8. Recursos

| ventana | antes | después | clase |
|---|---|---|---|
| NOINIT | 15 648 / 15 696 | igual | fuente (sin cambios) |
| `.text` (XIP) | 578 100 B (`0x08D234`, `_etext` = 0x0208D354) | **idéntico** | ELF de CI |
| `.ram_text` | 3 584 B (`0x0E00`) | 3 604 B (`0x0E14`), **+20 B** | ELF de CI |
| `.fwsc` | 610 572 B | 610 572 B | artefacto de CI |
| stacks (excepción / usuario) | 7 936 / 14 080 B | iguales | `budget.json` de CI |

No se movió ningún budget, piso, reserva ni flag. `tests/xip_snapshot.json` se reescribió con
`tools/xip_audit.py --save` desde el ELF de CI de `39a3a6bc` (es el paso que pide el audit cuando una sección
crece), y el guardián de la banda ideal quedó **aceptado con su razón escrita dentro del JSON**: la ventana XIP
ya estaba 314 B por debajo del ideal (4 096 B) antes de este cambio, y este suma 20 B a `.ram_text` y 16 B a
`.boot_blob` (la copia comprimida del mismo bloque que arma el boot). `.text` creció **0 B**. Los 334 B que
faltan para el ideal pasan nombrados a la fase siguiente: la ventana libre quedó en 3 762 B, muy por encima del
suelo de 2 304 B y de la reserva. El `+20 B` de `.ram_text` (dos stores y el `cnum`, que el
compilador no pudo dejar en una sola instrucción para los dos casos) se tomó del suelo de 1 024 B de esa ventana,
no de otra.

## 9. Lo que falta para cerrar la causa raíz

1. **El PC de error del unit de debug** (su registro, distinto de `reti`), leído en el bloque RAM. Un load de un
   registro de I/O y un store: es el dato decisivo y no necesita el tail.
2. **El contenido de `[usp]` y `[usp+4]`** al momento del fault, que dicen si el stack tenía una dirección de retorno
   corrupta. Dos loads.
3. Con esos dos, la hipótesis de §3 se confirma o se descarta sin ambigüedad en la próxima captura.

## 10. Riesgos no resueltos

- La causa raíz **no está demostrada**. Se corrigió la ceguera de la captura, no el defecto de origen.
- El roll tenía un cuelgue real, arreglado en v3.6.2 (lectura doble de `lock_held()`); es de otra familia (stage 5
  DRAW sin excepción), no de esta.
- Ninguna validación física en este turno: la unidad no se toca (§3 de AGENTS.md).
