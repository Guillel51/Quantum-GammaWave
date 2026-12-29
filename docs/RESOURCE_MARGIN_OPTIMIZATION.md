# Fase 6/10 — Memoria, XIP, RAM y márgenes preventivos (2026-12-29)

Medición sobre el **ELF real** del `target build` de `v3.6.12` (artefacto `ac791n-4451a66b`, commit `4451a66b`),
no sobre cifras históricas. Herramientas: `tools/resource_map.py --elf`, `tools/budget.py <elf>`,
`tools/dup_code.py`, `tools/dupdata.py`, `llvm-readelf`/`llvm-nm` del mismo artefacto.

Clase de cada número: **AC791N (estático, del ELF enlazado por el `target build`)**. No hay lectura de la unidad.

## 1. El mapa de `v3.6.12`

| ventana | usado | tope | libre | piso | estado |
|---|---|---|---|---|---|
| XIP (app) | 580 964 | 584 306 | **3 342** | 2 304 | ok, margen real **1 038 B** |
| RAM `.data+.bss` | 88 648 | 98 304 | 9 656 | 4 096 | ok |
| POOL | 311 648 | 327 680 | 16 032 | 8 192 | ok |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | ok |
| NOINIT | 15 652 | 15 696 | **44** | — | ok, sin margen |
| RAMTEXT (+ reach) | 3 848 | 10 416 (reach 8 688) | 6 568 | 8 192 | ok |

Por subsistema (XIP / RAM):

| subsistema | XIP | RAM |
|---|---|---|
| other | 368 710 | 129 604 |
| ui/gfx | 82 933 | 10 012 |
| generator | 41 156 | 476 |
| project | 21 297 | 32 176 |
| fx | 18 627 | 232 311 |
| fm6 | 11 725 | 7 336 |
| dsp/voice | 7 808 | 14 172 |
| wavetable | 3 738 | 6 248 |
| sdk | 4 100 | 19 709 |

Por módulo, XIP (topes sin tocar):

| módulo | xip | tope | libre |
|---|---|---|---|
| ui (the rest) | 133 236 | 133 376 | +140 |
| graph (the pages) | 120 058 | 120 064 | **+6** |
| graph + sequencer | 71 564 | 71 680 | +116 |
| core + unattributed | 47 334 | 47 360 | **+26** |
| engines | 30 580 | 30 720 | +140 |
| fx + slicer | 26 744 | 26 880 | +136 |
| storage + ota | 19 802 | 19 968 | +166 |
| voice + mod | 17 462 | 17 664 | +202 |
| usb + midi | 4 160 | 4 352 | +192 |
| libc | 330 | 512 | +182 |

Los mayores consumidores, con su tamaño exacto en el ELF:

| símbolo | bytes | región | qué es |
|---|---|---|---|
| `dly_buf` | 131 072 | `.pool` | línea de delay (estéreo, 4 s) |
| `cv_buf` | 59 520 | `.pool` | canvas de la UI |
| `rv_buf` | 32 768 | `.pool` | reverb |
| `sl_buf` | 32 768 | `.pool` | slicer |
| `LZ4_TAB_BLOB` | 29 479 | `.text` | fuentes y bancos FM6 **comprimidos** (6 bits/char) |
| `ui_input_frame` | 19 720 | `.text` | una función |
| `fm1_main` | 17 972 | `.text` | una función |
| `proj_slot[4]` | 15 360 | **`.noinit`** | caché de los cuatro proyectos |
| `proj_slot[0]` | 3 840 | — | `project_store_t` |
| `AF_S_DATA_B` | 10 070 | `.bss` | banco de sonidos |
| `trk` | 10 040 | `.bss` | las pistas |
| `sec_stage` | 7 946 | `.bss` | una sección de canción por `memcpy` |
| `qg_scratch` | 8 140 | `.lowbuf` | scratch |
| `PRESET_BLOB` | 7 245 | `.text` | nombres, defaults, valores, bits de los presets |

## 2. `.noinit`: 44 B libres, y el 98 % es una sola cosa

`.noinit` = 15 696 B. `proj_slot[4]` = 15 360 B (cuatro `project_store_t` de 3 840 B). El resto —registro de
crash `fm1_crash` (96), `felucca_dbg` (96), `panel` (32), `settings` (16), `bootguard` (12), heartbeats multicore— suma
292 B. **No hay holgura que recortar sin tocar la caché de proyectos**, y esa caché es lo que evita releer el flash al
cambiar de proyecto y lo que el editor usa como respaldo.

Candidato medido y **no** ejecutado: guardar el formato de hilo (`proj_wire`, 3 584 B) en vez del struct expandido
(3 840 B) liberaría 1 024 B de `.noinit`, a cambio de rehacer import/export de los cuatro slots y del respaldo del
editor. Riesgo alto (persistencia), ganancia 1 KB en la ventana que hoy tiene 44 B. Queda como candidato con su cifra.

## 3. XIP: qué se buscó y qué se encontró

- **Duplicados exactos de código**: `tools/dup_code.py` sobre el ELF y el listado → **0 B pagados dos veces**. No hay
  nada que fusionar; se confirma con la herramienta, no con la memoria.
- **Datos constantes duplicados**: `tools/dupdata.py` → **160 B** compartibles en ventanas de 32 B. Por debajo de
  cualquier umbral útil: moverlo cuesta más código que los bytes que recupera.
- **`LZ4_TAB_BLOB` (29 479 B)**: no es desperdicio, ya está comprimido. Re-empaquetarlo necesita una hipótesis nueva.
- **`PRESET_BLOB` (7 245 B)**: vivo (`engines.c` lo indexa por offsets). No es copia del blob LZ4.
- **Motor DIGITAL retirado**: ya está fuera del binario (sólo queda un símbolo de 16 B `DIGITAL_PRESETS`). 0 B.
- **`--icf=all`**: el enlazador fijo lo rechaza (`unrecognized option`), ya probado en la etapa 1. No se repite.
- **`-Os`**: descartado por el baseline histórico de `pi32v2` (genera divisiones). No se toca.

## 4. El intento de esta fase, y por qué se revirtió

Fase 5 dejó `dx_run_sn` **+152 B** sobre `v3.6.11` (2 044 → 2 196 B) por materializar dos ramas en `kb`/`kn`. Se
reescribió el select dentro del argumento —un solo sitio de llamada, mismos valores— buscando recuperar esos bytes en
la ventana que más aprieta.

- El código compila y `drumx_test` pasa sus comprobaciones, incluida la que exige que cada literal sea lo que
  `dv_kb()` responde (los seis valores coinciden, comprobados además con un programa aparte).
- **Pero 6 de los 25 WAV de `drumx_test` cambian** (kick MORPH 0, snare 0/64/127, clap 0 y el barrido). Los valores
  son iguales, así que el cambio de bytes de audio no está explicado, y **un cambio de sonido sin explicación no se
  publica**.

Se revirtió al árbol de `v3.6.12` (`git checkout 4451a66b -- firmware/src/drumx_voice.c`). Es el primer pendiente de
la fase 7: entender por qué dos expresiones con el mismo valor entero dan WAV distintos —es una pista sobre el
comportamiento del compilador con `snap` y `v->age`, no sobre el DSP— y sólo después recuperar los 152 B.

## 5. Qué margen es razonable, y qué falta para seis pistas

- **XIP** es la ventana que decide: 1 038 B sobre el piso. Una pista más no entra por aquí sin recuperar código.
- **RAM** tiene 9 656 B y **POOL** 16 032 B: ahí hay lugar para estado de dos pistas más (una voz son 104 B; el estado
  de motor por pista ronda el KB), no para buffers nuevos grandes.
- **`.noinit` está lleno** (44 B): cualquier diagnóstico nuevo que tenga que sobrevivir a un reset necesita recortar
  `proj_slot` primero (§2).
- **`graph (the pages)` con 6 B** y **`core` con 26 B** son los topes que ya bloquearon dos intentos. Mientras no se
  entienda el coste fijo de un símbolo nuevo en esas dos ventanas, no entra nada nuevo ahí.

## 6. Estado

Ningún tope, piso, cap, allowance ni límite del linker se tocó. **Esta fase no recuperó bytes**: midió el mapa
completo, descartó con herramienta los tres caminos ya conocidos y dejó dos candidatos con cifra (`proj_slot` 1 024 B
en `.noinit`, `dx_run_sn` 152 B en XIP) y un pendiente que los desbloquea. El árbol queda en `v3.6.12`, sin cambio de
firmware, y por eso no hay versión nueva (§10, corrección del 2026-12-04).

## 7. El contador de racha: una cuarta forma medida, tambien rechazada por el gate

La fase 5 lo había retirado y la 6 dejó anotado por qué: las tres formas de ponerlo no cabían. La cuarta sí, y está
medida por el módulo que la paga:

| forma | dónde paga | resultado |
|---|---|---|
| campo en `felucca_dbg` (`.noinit`) + función en `.ram_text` | `graph` y `core` | 26 B y 22 B: no entra |
| campo en `.bss` + función en `.ram_text` | `graph` | 26 B: no entra |
| en línea dentro de `audio_diag` | `core` (10 B libres) | 58 B: no entra |
| función en `fx.c`, llamada desde `mix_block` | `fx + slicer` (136 B libres) | 64 B, cabe en su tope |

`mix_block` ya lee `load_diag.late` una vez por bloque, así que el contador no añade lectura nueva: añade un compare
y dos stores por bloque, en un módulo con holgura. El valor vive en `.bss` (4 B de RAM, 0 B de XIP) y `.noinit` no se
toca (sigue con 44 B libres, que es la ventana que la fase 6 dejó nombrada como crítica).

### Lo que el gate dijo de la cuarta forma (`388bc6b0`, `target build`)

```
FAIL  modulo core + unattributed    xip  47364, cap  47360
FAIL  modulo graph (the pages)      xip 120084, cap 120064
ok    modulo fx + slicer            xip  26808 (+64) autorizado con --allow-growth
```

`fx + slicer` pagó sus 64 B y quedó con 72 libres: esa parte era la esperada. Lo que no estaba previsto es que
`graph` volviera a 120 084 y que `core` subiera 14 B, **con la fila de la consola ya quitada y sin una sola línea
nueva en ningún archivo de esos dos módulos**. Es la misma cifra que dieron las tres formas anteriores del contador.

### La cifra, comprobada al día siguiente (2026-12-29, `c92db07e`)

La primera explicación escrita acá --que los 26 B eran de la atribución de `tools/budget.py`-- **es falsa, y se
comprobó con el ELF en la mano**: el ELF de `388bc6b0` da **120 084 en `graph`** tanto con el árbol de `388bc6b0`
como con el árbol de `v3.6.12` donde `budget.py` busca las definiciones. Mismo binario, dos árboles, mismo número:
los 26 B **están en la imagen**. La diferencia que había visto entre los dos árboles era yo comparando dos ELF
distintos, no la herramienta.

Lo que queda medido y sin explicar: la función (48 B en `fx`) y su global de 4 B suman 64 B en `fx + slicer`, y a la
vez empujan **26 B en `graph (the pages)`** y 14 a 30 B en `core` -- módulos cuyo código no cambió. La hipótesis que
queda en pie es el **relleno de alineación**: `build.py` enlaza con `--sort-section=alignment`, y 64 B nuevos en una
sección mueven el comienzo de las siguientes hasta el próximo límite, que el conteo le carga al módulo siguiente.
Para probarlo hay que comparar el mapa (`.map`, direcciones símbolo por símbolo) de los dos ELF, que es el trabajo
que abre la fase 8.

La cuarta forma se revirtió con esta nota: `v3.6.13` no se publica, el árbol vuelve al de `v3.6.12` y el pendiente
que abre la fase 8 es el de arriba: la atribución de `budget.py`, con la prueba en la mano (los tres números de este
párrafo).
