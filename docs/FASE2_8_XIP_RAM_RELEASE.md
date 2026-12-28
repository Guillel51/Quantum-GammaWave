# FASE 2/8 — LIBERACIÓN DE RECURSOS Y MÁRGENES (2026-12-28)

Commit del firmware medido: **`a320b694`** (el mismo ELF que `c4f4409f`: ese commit solo toca documentación).
Clases: **HOST** (Windows, clang 23), **AC791N** (ELF de la CI), **física: ninguna** — el FM-1 no está conectado a
este host y no se tocó la unidad.

## 1. Inventario medido (ELF AC791N, no presupuestos)

| Región | Usado | Ventana | Libre | Suelo / reserva |
|---|---|---|---|---|
| XIP (imagen) | 580 964 | 584 306 | **3 342** | suelo 2 304 · reserva preventiva 1 024 |
| `.text` (XIP de código) | 578 124 | — | — | — |
| `.data` | 876 | — | — | — |
| `.bss` | 87 752 | — | — | — |
| `.data`+`.bss` | **88 628** | 98 304 | **9 676** | suelo 4 096 |
| RAMTEXT | 3 848 | 5 008 | 1 160 | — |
| POOL | 311 648 | 327 680 | **16 032** | suelo 8 192 |
| LOWBUF | 26 840 | 32 768 | **5 928** | suelo 1 024 |
| NOINIT | 15 652 | 15 696 | **44** | el más ajustado |
| Stack core 0 (cadena más profunda) | **4 288** | — | — | medido con `tools/stack_worst.py` |
| Stack core 1 (reserva) | 7 188 | — | — | `resources.json` |
| Buffers DMA / audio | `cv_buf` 59 520 + `rv_buf` 32 768 + `sl_buf` 32 768 (POOL) | — | — | — |
| Memoria de voces / motores / secuenciador | dentro de POOL y `.bss`; sin asignación dinámica en audio (`malloc` = 0 en rutas de audio) | — | — | — |

Referencia del propietario (v3.5.100 / fase anterior): XIP 3 498 libres, `.data+.bss` 9 652, POOL 16 032, LOWBUF
5 928, RAMTEXT 1 276, NOINIT 52. **Las decisiones de esta fase se tomaron con la tabla de arriba**, no con esa.

Módulos XIP (tope fijo, sin cambiarlo):

| módulo | XIP | tope | libre |
|---|---|---|---|
| **core + unattributed** | **60 764** | 60 700 | **−64** |
| graph (the pages) | 117 020 | 117 020 | 0 |
| libc | 330 | 334 | 4 |
| ui (the rest) | 132 852 | 132 890 | 38 |
| storage + ota | 19 552 | 19 600 | 48 |
| voice + mod | 15 336 | 15 400 | 64 |
| usb + midi | 4 142 | 4 204 | 62 |
| fx + slicer | 26 390 | 26 500 | 110 |
| engines | 28 026 | 28 300 | 274 |
| graph + sequencer | 66 784 | 67 200 | 416 |

## 2. Lo que se liberó, y la medida

### 2.1 Funciones duplicadas — real, medido

`tools/dup_code.py` (nuevo) hashea los bytes de cada función del `.text` y lista los grupos idénticos. Encontró **un
par**: `fm1_irq_on` y `fm1_irq_restore`, **28 B idénticos**, los dos en `core + unattributed`. Desde la fase 2 el
restore ignora su handle y libera un nivel: era la misma instrucción dos veces. Ahora `fm1_irq_restore` es el alias
de `fm1_irq_on`. Medido en el ELF siguiente: **core 60 778 → 60 764 (−14 B)**, XIP libre 3 326 → 3 342. Menos de 28
porque el `cli` que queda en el llamante y lo que el optimizador ya compartía se comen la diferencia. Se informa la
medida, no la estimación.

`crash_hold()` (42 B, un solo llamante) pasó a `always_inline`: parte del −14 B medido es suya.

### 2.2 Bloques repetidos — medido, y por qué NO se tocan

`tools/dup_blocks.py` (nuevo) desliza una ventana de N bytes por el `.text` y dice cuántas veces aparece y en qué
función. Resultado con 24 B: **394 secuencias repetidas**; el grupo mayor aparece **14 veces** en `an_dirt`,
`master_begin`, `tf_run`, `gw_drum_wave`, `wt_tone_samp`, `analog_morph`, `analog_ext`, `analog_render`,
`lofi_float`, `wt_render`, `add_render`, `fm6_ch_samp`.

No se extrajo a una función, y está desensamblado para probarlo: el bloque es el **kernel de una muestra**

```
r2,r1 = [r4+] ; r0 *= r1 ; r0 >>>= 12 ; r0 += r2 ; r1 = abs(r0) ; r3 = r1 >>> 8 ...
```

Es el lazo interno de los motores. Una llamada ahí cuesta varios ciclos **por muestra**: con 12 voces a 44,1 kHz son
millones de llamadas por segundo. La fase prohíbe agregar latencia al audio, así que el ahorro de ~300 B no se toma.
El resto de los grupos repetidos está en los blobs empaquetados que viven **dentro** de `.text` (no son código).

### 2.3 Lo que NO se hizo, con su razón

- **Mover código de un módulo a otro** (`master.c` 60 B a voice+mod, `preset_level.c` 150 B a engines): libera la
  ventana que está roja, pero el propio `margin_gate` lo llama *trasvase* — «mover el costo no es recuperar margen» —
  y deja esas ventanas con 4 y 124 B. No se hizo.
- **Cambiar topes o suelos**: prohibido por la fase y por la política del repositorio.
- **Recortar el registro de cuelgue** (96 B, ancho del protocolo 0x14) o quitar `icfg`: libera bytes, pierde
  diagnóstico. No se hizo.
- **Recortar buffers de audio, POOL o voces**: prohibido y además innecesario: POOL tiene 16 032 B libres.

## 3. Stack

| Medida | Valor |
|---|---|
| Cadena más profunda (core 0) | **4 288 B** — `fm1_cstart → fm1_main → ui_input → ui_input_frame → up_load → set_engine_of → apply_preset_to → fm4_load_preset → fm4_apply → fm4_convert` |
| Marco más grande | `edit_param` 3 608 B (una sola llamada) |
| Siguientes | `ed_handle` 2 616, `fm1_main` 1 368, `ui_input_frame` 1 168, `up_load` 832, `settings_poll` 632 |
| Reserva de pilas de core 1 | 7 188 B |

No se cambió ningún tamaño de pila: no hay evidencia nueva que lo justifique, y la fase prohíbe reducir sin
evidencia. La cadena más profunda (4 288 B) está por debajo de la reserva de core 0.

## 4. Objetivos cuantificados y por qué son seguros

1. **`core + unattributed` ≤ 60 700.** Hoy 60 764. Faltan **64 B**. Seguro cuando se logre: el módulo vuelve
   exactamente a su tope, sin tocar los demás.
2. **XIP libre ≥ 3 342 B** (hoy). El suelo del proyecto es 2 304 B y la reserva preventiva 1 024 B: hay **1 022 B**
   sobre esa reserva, o sea que la ventana global está justa y no holgada. No se propone bajarla.
3. **NOINIT libre ≥ 44 B** (hoy). Es la región que más se acerca a cero: no se agregó un solo campo en esta fase.
4. **POOL / LOWBUF / RAM**: 16 032 / 5 928 / 9 676 B libres. Aquí sí hay margen para las mejoras de audio y
   multipista que la fase busca; no hace falta liberar nada en esas tres.
5. **Stack**: mantener la cadena más profunda por debajo de 4 300 B; cualquier cambio que suba `edit_param` (3 608 B)
   o `ui_input_frame` (1 168 B) necesita su medida.

## 5. Archivos y funciones modificados

| archivo | cambio |
|---|---|
| `firmware/hal/fm1_irq.h` | `fm1_irq_restore(d)` es alias de `fm1_irq_on()`; un solo cuerpo de 28 B |
| `firmware/src/main.c` | `crash_hold()` `always_inline` (un llamante) |
| `firmware/src/core.h` | comentario: el encabezado es freestanding, `memset` lo trae `libc.c` |
| `tests/irq_guard_test.py` | resuelve el alias y exige la liberación de un nivel en `fm1_irq_on` |
| `tests/fx_meter_test.c` | incluye `<string.h>` (el programa de host, no el firmware) |
| `tools/dup_code.py`, `tools/dup_blocks.py` | nuevos detectores de código repetido |

Efecto sobre el tiempo de audio: **ninguno**. Los dos cambios están en rutas frías (captura de cuelgue) o son
equivalentes instrucción por instrucción en el camino de la máscara (mismas instrucciones, una sola copia).

## 6. Pruebas

HOST, contra este árbol: `irq_guard` ok, `irq_pairs` 16/16, `irq_restore` ok, `irq_cross_tu` ok, `xip_off` ok,
`irq_depth_boot` ok, `crash_boot_states` passed, `crash_stability` ok, `hang_family` ok, `mc_box`/`mc_selftest` ok,
`persistence` passed, `storage_cut` passed, `fx_meter` passed.

AC791N: el target build de `a320b694` compiló, enlazó, pasó `resource map`, `image layout: ok` y `margin gate` con
**un fallo**, el del módulo de 64 B. `host tests` de ese commit se canceló por un push posterior.

## 7. Pruebas físicas

**Ninguna ejecutada.** El FM-1 no está conectado a este host: no hay puerto MIDI/serial disponible, y la regla del
propietario prohíbe escribir en la unidad. Lo que queda listo es el procedimiento (`docs/FINAL_FM1_STABILITY_AND_RELEASE_REPORT.md`
§8) y el soak con conteo modular. **No se declara ninguna prueba física.**

## 8. Riesgos restantes

1. `core + unattributed` **+64 B**: el único motivo por el que el target build sigue rojo.
2. El ahorro de bloques repetidos en los motores es de ~300 B y **no se puede tomar** sin agregar latencia por
   muestra. Queda medido y descartado, no pendiente.
3. NOINIT con 44 B: ahí no cabe nada más.
4. Sin lectura física no hay causa raíz del watchdog ni declaración de estabilidad.
