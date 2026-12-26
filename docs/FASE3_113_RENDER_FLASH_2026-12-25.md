# FASE 3/6 — caso A (#113): el marco es coherente, y la ruta del render al flash seguía abierta

Fecha: 2026-12-25. Versión de trabajo: v3.5.79.
Clases de evidencia: `[ELF]` artefacto de CI de un commit exacto, descargado hoy; `[SRC v3.4.64]` el árbol del tag;
`[HOST]` test ejecutado en este equipo; `[UNIT]` la unidad FM-1, conectada pero sin canal de lectura (ver §6).
**Nada de este documento afirma comportamiento en hardware nuevo.**

## 1. El ELF exacto de v3.4.64, otra vez, y esta vez con la instrucción

El artefacto no había expirado: run `51256910445`, artefacto `17630996740`
(`ac791n-7abe79b274902d2402ca10709ced9ad3a5f506b6`, 3 656 303 B), commit `7abe79b2`. De su `felucca.elf`:

| símbolo | dirección | tamaño |
|---|---:|---:|
| `draw_graph` | `0x02058C04` | `0x156E` (5 486 B) |
| `graph_h` | `0x02041088` | `0x12` (18 B) |
| `large_kind` | `0x02015490` | — |
| `cv_begin` | `0x0200098C` | — |

`0x02858E04 − 0x800000 = 0x02058E04 = draw_graph + 0x200`, y `0x0204108E = graph_h + 0x6`. Las dos direcciones
caen en fronteras de instrucción de **esta** imagen.

### 1.1 Qué hay en cada una

```
 2058dd8:  call  graph_h                     ; el primer sitio de llamada
 2058ddc:  r6 = &graph_pname
 2058de2:  r2 = h[++r6=164]
 2058de6:  r1 = r0
 2058de8:  r0 = 240
 2058dea:  call  cv_begin
 2058dee:  r0 = 1
 2058df0:  r7 = &beat_n
 2058df6:  b[r7+224] = r0                   ; beat_n = 0
 2058dfa:  call  graph_h                     ; el segundo
 2058dfe:  r3 = r0
 2058e00:  r1 = h[r6+2] (u)
 2058e02:  r2 = h[r6+0] (u)
 2058e04:  [sp+8] = r2                      ; <-- PC de la captura (draw_graph+0x200)
 2058e06:  r0 = 5
 2058e08:  d[sp] = r1_r0
```

```
graph_h:
 2041088:  [--sp] = rets
 204108a:  call  large_kind
 204108e:  r1 = r0                          ; <-- RETS de la captura (graph_h+0x6)
 2041090:  r0 = 72
 2041092:  if (r1 != 2) { r0 = 122 }
 2041098:  pc = [sp++]
```

### 1.2 El par (PC, RETS) es coherente, no basura

`graph_h` guarda `rets` en el stack y vuelve con `pc = [sp++]`: al volver, el registro `rets` **no** se restaura y
queda valiendo `graph_h + 6`, el retorno de la llamada que `graph_h` hizo a `large_kind`. Por lo tanto, ejecutando
`draw_graph` en `0x02058E04` justo después del `call graph_h` de `0x02058DFA`, el marco de excepción guarda
exactamente lo que la captura dice: PC en `draw_graph+0x200`, RETS en `graph_h+6`.

Consecuencia: no hubo salto salvaje ni frame corrupto. El PC registrado es una **instrucción válida de draw_graph**
que el núcleo no pudo buscar. El bit 23 que lo saca de rango lo pone el propio registro del fallo (aparece también
en el caso B, `0x02872F24 = isr_timer5+0x2`, y ninguna ruta del árbol escribe `0x800000`): se descarta como dirección.

Esto es la forma de una **búsqueda de instrucción con la ventana XIP cerrada o el flash ocupado**, la misma clase
que el caso B, no una escritura fuera de límites.

### 1.3 La página

En `firmware/src/params.c` de `v3.4.64` la tabla `PAGES[]` tiene 92 entradas; la de índice **68** (0-based) es
`{"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, ...}`. `PAGE 68` = **SAVE > PROJECT** `[SRC v3.4.64]`.

## 2. Lo que la página PROJECT hacía en v3.4.64

`graph_signature()` → `graph_project_used()` → `project_name()` → `proj_import()` sobre el slot: lectura del SPI NOR
con XIP apagado **dentro del frame**, y escritura del `proj_scratch` compartido bajo un guardado en vuelo. Corregido
en v3.5.13 (`graph_bank_refresh()` en el lazo, antes de `ui_draw()`) y endurecido en v3.5.19 (un frame forzado ya no
fuerza la lectura). Con el ELF de hoy, el desplazamiento del PC es `+0x200` (antes circulaba `+0xd8`, de otra imagen).

## 3. El defecto que seguía en v3.5.78 `[HOST]`

La regla de v3.5.13 se comprobaba **por prefijo de nombre** (`draw_*`, `graph_*`, …). `act_ready()` no empieza por
ninguno de ellos, y llegaba al flash:

```
proj_import <- project_used <- act_ready <- oct_leds <- ui_leds
```

`act_ready()` se llama desde `ui_draw()` (la firma del frame, `ui_draw.c` ~1075) y desde `draw_act_column()`, y
desde `oct_leds()` en cada actualización de LEDs. En la página SLOTS (columna `G_LOAD`) y en TOOLS (CLEAR PROJECT:
`project_used(0..3)`, cuatro importaciones por frame) eso era una lectura del SPI NOR con XIP apagado **dentro del
render**, escribiendo `proj_scratch` — literalmente la mitad del caso A que v3.5.13 quiso cerrar.

Medido, no supuesto: `tests/render_flash_test.py` con alcance de grafo de llamadas **falla** sobre v3.5.78 con esa
cadena exacta (dos rutas: `project_used` y `proj_import`).

### 3.1 La corrección

`act_ready()` lee ahora el bit cacheado del banco (`graph_project_used()`, el mismo que ya usaba `foot_rename()` y la
página SLOTS). El único lector del flash sigue siendo `graph_bank_refresh()`, en el lazo. La pista puede quedar hasta
500 ms vieja, que es todo lo que la pista es.

## 4. La regla, ahora como grafo de llamadas `[HOST]`

`tests/render_flash_test.py` suma una segunda comprobación: desde `ui_draw` y `ui_leds` se recorre el grafo de
llamadas de todo `firmware/src` (una sola unidad de traducción) y **ninguna función alcanzable** puede llamar al
driver de flash ni tocar `proj_scratch`; `graph_bank_refresh()` es la raíz compartida y no se atraviesa. El mensaje
nombra la cadena. Los comentarios se descartan antes de buscar (`code_only`), porque varias funciones explican en su
comentario qué llamaban.

Autocomprobación incluida: una muestra `root_draw → slot_name → project_name` (nombre que ninguna regla de prefijo
mira) falla; si el detector se rompe, el test falla en vez de pasar en silencio.

## 5. Restauración transaccional `[HOST]`

`project_restore_runtime()` es el único punto donde un registro restaurado llega a los motores, la canción, los kits
y el `proj_scratch` compartido. Valida primero (`proj_ok` + `proj_engines_ok`) y sólo después aplica.

`tests/restore_bounds_test.c` fija ahora ese contrato como igualdad de estado, no como confianza:

| registro | resultado | estado vivo |
|---|---|---|
| `0xFF` (sin magia ni tamaño ni hash) | rechazado | idéntico (FNV-1a de pistas, canción, kits, macros, motion, nombre) |
| magia dañada | rechazado | idéntico |
| motor `250`, hash recalculado | rechazado | idéntico |
| motor `== NENGINES` (la frontera), hash recalculado | rechazado | idéntico |
| tamaño +4 | rechazado | idéntico |
| el mismo registro intacto | aplicado | cambia (control positivo: el rechazo no es el arnés) |
| un registro malo después del bueno | rechazado | se conserva el estado del bueno |

Corrido bajo ASan+UBSan, 0 fallos. Lo que esto **no** dice: que un proyecto corrupto nunca deje un motor a medio
cambiar por otra vía (una escritura salvaje, un DMA); dice que la puerta de restauración valida antes de escribir.

## 6. Pruebas

`[HOST]`, todos ejecutados hoy y verdes: `render_flash_test.py` (nuevo alcance), `restore_bounds_test.c` bajo
ASan/UBSan, `ui_test` completo, `UI_ONLY=load_draw` (8 páginas, registros válidos y rechazados), `UI_ONLY=load_fuzz`
(120 de 400 registros mutados restaurados y dibujados), `project_test`.

`[UNIT]`: la unidad está conectada, pero el canal de lectura sigue cerrado — `MI_00` sigue ligado a `usbaudio`, el
bind a WinUSB exige administrador y la aprobación no llegó; MIDI abre y no transporta un byte. **No hubo prueba
física de carga/restauración en esta fase**, y #113 no se cierra con esto: falta cargar copias de proyectos en la
unidad, con audio detenido y activo, y recuperar el registro.

## 7. Hipótesis que quedan

1. Que el fallo de #113 fuera un `proj_import` en vuelo (la lectura del flash del §2) y no una escritura corrupta:
   consistente con el marco coherente y con la página, **no** demostrado en hardware.
2. Que `rets` quede con el retorno de la llamada interna de un callejón sea la regla general del núcleo: sostiene la
   lectura del §1.2, se apoya en dos capturas (A y B) y en la ISA, no en documentación del fabricante.
