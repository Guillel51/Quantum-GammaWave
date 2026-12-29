# Fase 11/13 — liberación y redistribución de RAM, NOINIT, POOL y pilas

Fecha: 2026-12-29. Versión que entrega: **v3.6.17**. Un cambio de firmware, medido antes y después: la segunda imagen
fría de proyecto pasa de `.bss` a `.noinit`, que tenía 7 724 B sin usar desde v3.6.15.

Clases de medición (AGENTS §4):

| Clase | Qué es |
|---|---|
| **AC791N (mapa del enlazador)** | `.data`, `.bss`, POOL, LOWBUF, NOINIT, RAMTEXT, XIP y pilas, leídos del ELF y del MAP del build de destino con `tools/resource_map.py` y `tools/stack_depth.py`. **No es una lectura de la unidad.** |
| **HOST** | tests nativos con clang sobre este x86-64; se nombra cada uno. |
| **unidad** | **no hay**. Nada de esto dice cuánta RAM queda en un FM-1 real. |

## 1. El mapa, medido hoy (ELF de v3.6.16, antes de esta fase)

Salida real de `tools/resource_map.py --elf build/felucca.elf`:

| Ventana | Usado | Ventana | Libre | Piso |
|---|---|---|---|---|
| `.data` + `.bss` (RAM) | 92 468 (876 + 91 592) | 98 304 | **5 836** | 4 096 |
| POOL (incluye `.c1_stacks`) | 315 488 (`.pool` 308 300 + pilas 7 188) | 327 680 | 12 192 | 8 192 |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 |
| **NOINIT** | **7 972** | 15 696 | **7 724** | — |
| RAMTEXT | 3 848 | 5 008 | 1 160 | — |
| XIP | 581 168 | 584 306 | 3 138 | 2 304 |

Pilas (`tools/stack_depth.py build/felucca.dis`, cota inferior por el grafo de llamadas): usuario **14 080 B**,
excepción 7 936 B, `.c1_stacks` 7 188 B (dentro de POOL, ya contadas). La cadena más profunda del aparato mide
**7 644 B de los 14 080 (54 %)**: `_start → fm1_cstart → fm1_main → ui_input → ui_input_frame → layer_knob →
edit_param → preset_step → preset_go → up_load → set_engine_of → apply_preset_to → fm4_load_preset → fm4_apply →
fm6_adopt → lz4_arena_get`, 19 marcos. Los marcos más grandes: `edit_param` 3 564 B, `ed_handle` 2 572 B,
`fm1_main` 1 376 B, `ui_input_frame` 1 124 B, `up_load` 800 B.

**La premisa de la fase ya no era cierta.** El enunciado pide atacar NOINIT con `proj_slot[4]` ocupando 15 360 de
15 696 B y 44 B libres: eso era el mapa de v3.6.14. v3.6.15 (fase 6/12) lo resolvió al repartir las cuatro imágenes
en las ventanas que tenían lugar y dejó NOINIT con **7 724 B libres**. La ventana apretada hoy es otra: **`.bss`**, con
5 836 B sobre su piso de 4 096.

## 2. El cambio: la segunda imagen fría va a `.noinit`

`.noinit` tenía 7 724 B sin usar y `.bss` cargaba una imagen de proyecto de 3 840 B. No hay razón para que una ventana
llena siga vacía mientras la apretada sostiene una copia.

| | Antes (v3.6.16) | Después (v3.6.17) |
|---|---|---|
| `proj_slot_hot[0]` | `.noinit` | `.noinit` |
| `proj_slot_hot[1]` | `.noinit` | `.noinit` |
| `proj_slot_cold2` | **`.bss`** | **`.noinit`** |
| `proj_slot_cold3` | `.pool` | `.pool` |
| `.bss` usado | 91 592 | 87 752 (−3 840) |
| RAM libre (piso 4 096) | 5 836 | **9 676** |
| NOINIT libre | 7 724 | 3 884 |

**Medido en el build de destino de v3.6.17** (`target build` de `2e286002`, `tools/resource_map.py`): `.bss` 87 752 B,
`.data` 876 B, RAM **88 628 de 98 304 B (9 676 libres)** en el mapa de símbolos y 88 648 / 9 656 en la cuenta del linker
(20 B de relleno de ventana); NOINIT **11 812 de 15 696 (3 884 libres)**; POOL 315 488 (12 192 libres), LOWBUF 26 840
(5 928), XIP 581 168 (3 138 libres) — XIP no se movió, el cambio no añade código.

**Por qué no cambia lo que el firmware recuerda.** Un slot no es un dato guardado: es un caché validado. Cada lectura
pasa por `proj_import()`, que exige magia, tamaño, hash FNV-1a, `chain_valid()` y `motion_valid()`; una imagen que no
cierra se descarta y se vuelve a leer de flash (`proj_fetch`, `persist_boot`). El indicador de sucio (`live.dirty`)
vive en `.bss` y el arranque lo pone a cero, así que **una imagen sin guardar nunca se escribió de vuelta desde RAM**,
ni en `.bss` ni en `.noinit`. Y las dos imágenes que la sesión usa ya vivían en `.noinit` desde v3.6.15: el riesgo de
una imagen que sobrevive a un corte no es nuevo, es el que el dueño ya aceptó, un slot más ancho nada más.

Lo que **no** se hizo, y por qué: el candidato de **tres residentes más caché de desalojo** (§2 del enunciado). Liberaría
otros 3 840 B, pero exige migrar a la vez `project.c`, `song_main.c`, `editor_backup.c`, la importación/exportación, el
undo, el autosave y la restauración a una API de "slot que puede no estar": unos 500 B de código nuevo, y los módulos
`ui (the rest)` (133 236 con cap 133 376) y `storage + ota` (19 802 con cap 19 968) están casi en su tope. Con este
cambio RAM pasa a 9 676 B libres, por encima del piso con holgura, y el mes siguiente no necesita el riesgo.

## 3. POOL y LOWBUF: revisados, sin unir nada que coexista

Los buffers grandes, y por qué se quedan como están:

| Buffer | Bytes | Ventana | Vida |
|---|---|---|---|
| `dly_buf` | 131 072 | `.pool` | la línea de eco, siempre viva |
| `cv_buf` | 59 520 | `.pool` | el canvas de la UI, siempre vivo |
| `rv_buf` | 32 768 | `.pool` | la cola de reverberación, siempre viva |
| `sl_buf` | 32 768 | `.pool` | la línea del slicer, siempre viva |
| `sec_stage` | 7 946 | `.bss` | una escritura de sector de flash |
| `proj_wire_u` | 3 840 | `.bss` | el proyecto en el cable (import/export) |
| `undo_st` | 3 840 | `.bss` | el undo del editor |
| `song_keep` | 3 840 | `.bss` | la canción que suena mientras se edita |
| `mut_anchor` | 3 840 | `.bss` | el ancla de la mutación en curso |
| `upf` | 3 728 | `.bss` | el store de preset de FM6 |
| `qg_scratch` | 8 140 | LOWBUF | ya compartido con el staging de storage desde la fase 3/12 |

`sec_stage`, `proj_wire_u`, `undo_st`, `song_keep`, `mut_anchor` y `upf` **coexisten**: el undo se toma mientras la
canción suena, el cable se llena mientras el undo existe, y la mutación ancla contra el estado vivo. Unirlas cambia lo
que se guarda o cuándo se pierde, y esta fase no puede probar esa equivalencia. `qg_scratch` ya es una unión probada
(una sola, con `_Static_assert` de tamaño y dos dueños que nunca se pisan); no hay una segunda unión que este host
pueda demostrar. Ningún buffer de audio se tocó.

## 4. Pilas: medidas, no recortadas

Los 7 644 B de la peor cadena son una **cota inferior** del modelo del grafo de llamadas, no una lectura del registro
de pila: las llamadas indirectas y el anidamiento del ISR pueden subirlo, y así se reporta. Con 54 % de la ventana de
usuario y 16 % de la de supervisor, no hay presión para recortar, y recortar márgenes de seguridad para "hacer sitio" es
exactamente lo que la fase prohíbe. Lo que sí queda anotado: `edit_param` (3 564 B) y `ed_handle` (2 572 B) son los
marcos que deciden la cota; cualquier fase futura que los reduzca gana margen de pila gratis, y ninguna lo necesita hoy.

## 5. Duplicación de estado: revisada

El enunciado pide mirar si dos estructuras guardan el mismo dato de selección. La única selección de pista es
`song.sel` (`core.h`), y el resto de los "seleccionados" son estado de página (`fg_ui`, `ui.cursor`, `ed_page`), con
vidas distintas: uno es del proyecto, el otro de la pantalla en la que se está. **No hay par que se pueda fundir sin
mezclar una cosa que se guarda con otra que no.** Lo que sí duplicaba memoria era la copia del proyecto en `.bss`, y eso
es lo que esta fase movió.

## 6. Persistencia: lo que se corrió en este host

| Prueba | Estado |
|---|---|
| `tests/memory_layout_test.py` (las cuatro imágenes, sus ventanas y las ventanas del linker) | verde con el reparto nuevo |
| `tests/drum_wav_test.py`, `drumx_test`, `audio_test` (audio sin cambios) | verdes en la fase anterior, mismo código de audio |
| `tests/run_tests.sh` (suites de proyecto, persistencia, corte de energía) | **no corrida completa en este turno**: la corre el CI (`host tests`) |
| Corte de energía simulado, autosave, backup, import/export, undo | **sólo CI**; en este host no se corrieron |
| Unidad: cuánta RAM queda, cuánto tarda un arranque tras un corte | **bloqueado sin unidad** |

## 7. Pendientes que pasan a la fase 12

1. **Tres residentes con desalojo** (§2): los 3 840 B siguen ahí, pero necesitan la API de slot ausente y hueco en
   `ui (the rest)` / `storage + ota`. Condición: siete pruebas de persistencia verdes y prueba de corte de energía.
2. **Marcos de `edit_param` y `ed_handle`**: son el 44 % de la cota de pila; reducirlos sube el margen de usuario sin
   tocar su tamaño declarado.
3. **`.noinit` con 3 884 B libres**: si una fase futura necesita RAM persistente, ahí hay sitio; si no, sigue siendo
   espacio para el próximo `proj_slot` o para el diagnóstico.
4. **Medir en la unidad**: `audio_lost`, `late`, `audio_max_us` y el uso real de pila bajo carga simultánea.
