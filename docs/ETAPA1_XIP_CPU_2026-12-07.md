# ETAPA 1 — XIP, recursos críticos y CPU (v3.3.37)

Sesión del 2026-12-07 sobre `main`, HEAD anterior `30491f60` (release v3.3.36), árbol limpio, `AC79: MISSING` /
`jieli: MISSING` (esperado en Windows: `./build.sh --release` y `web/emu/build.sh` necesitan la toolchain pi32v2,
que es un binario Linux). Toda medición de target de este documento sale de un **ELF AC791N real** construido por
CI con el `clang` y el `ld` de JieLi, no de una estimación HOST; donde el número es HOST se dice.

## 1. Punto de partida, medido

ELF del artefacto `ac791n-83ac9e9e6de050e42290899580d634b334475158` (release v3.3.36):

| recurso | usado | límite | libre |
|---|---|---|---|
| imagen | 582 060 B | — | — |
| XIP `.text` | 577 268 B (código 469 012 + constantes 108 256) | 579 514 | **2 246** (piso de gate 2 048) |
| RAM `.data+.bss` | 93 512 B | 98 304 | 4 792 |
| POOL | 311 200 B | 320 512 | spare 9 312 |
| LOWBUF | 31 596 B | 32 768 | 1 172 |
| RAMTEXT (`ram_text`) | 3 940 B | 7 188 | 3 248 |
| NOINIT | — | — | 0 spare |

## 2. Auditoría de XIP: qué se probó y qué costó

1. **Símbolos mayores.** `ui_input_frame` 30 232, `LZ4_TAB_BLOB` 28 658, `fm1_main` 17 920, `draw_columns`
   13 354, `gen_make` 9 668, `ed_handle` 9 446, `draw_gen_page` 8 244, `draw_layer` 7 984, `graph_tech` 7 638,
   `PRESET_BLOB` 7 245. Todo lo demás son funciones por debajo de 7 KiB: no hay un gigante que valga la pena
   partir, y partir una función no reduce el total.
2. **Código muerto.** 3 412 símbolos, 1 647 definiciones, cinco nombres con una sola mención:
   `fm1_cstart`, `fm1_fault`, `fm1_top_stack_size`, `fm1_top_stack_used` (los usan `crt0`/el linker) y
   `fx_dly_flush` (muerto de verdad: solo se declaraba en `core.h`, nadie lo llamaba, y `--gc-sections` ya lo
   descartaba). Se borró: **0 B de ahorro real**, es limpieza de fuente y así se reporta.
3. **Duplicación de código** (desensamblado por ventanas de 14 instrucciones sobre el ELF): ninguna función
   completa está duplicada; los pares más parecidos son `qg_biquad_set_highshelf`↔`qg_biquad_set_lowshelf`
   (el mismo cuerpo, ver §3), `graph_additive`↔`graph_wheel` (3 ventanas comunes: prólogo y accesos) y
   `motion_has`↔`motion_has_id` (2 ventanas).
4. **Compresión LZ4.** El blob de tablas (`LZ4_TAB_BLOB`, 28 658 B: FM6 892, AFL 4 025, AFM 5 645, FM6F 610,
   AI12 3 743, AI16 1 897, KC 1 803, DS 934, DM 621, AFS 8 488) se descomprimió y recomprimió con
   `compress_opt(chain=1024)` (parse óptimo): **0 B** de ganancia sobre las diez tablas, todas con round-trip
   OK. Son datos ya incompresibles; no hay margen ahí.
5. **`PRESET_BLOB`** (7 245 B, el segundo bloque de datos del `.text`) se lee **por offset aleatorio**
   (`PRESET_BLOB + p->nm`, `+ p->bits + i*4`, `+ p->vals`): comprimirlo exigiría descomprimirlo entero en RAM
   al arrancar, y la RAM libre son 4 792 B. Descartado con número, no por opinión.
6. **Plegado de código idéntico (`--icf=all`).** Se activó en `tools/build.py` y el `ld` de JieLi lo rechazó:
   `unrecognized option '--icf=all'`. Medido: no existe en esta toolchain. La línea quedó documentada en
   `tools/build.py` con la respuesta del linker para que nadie la vuelva a intentar.
7. **Flags.** `-Oz`, `-mllvm -inline-threshold=1`, `-ffunction-sections`, `--gc-sections` ya están puestos y son
   el límite documentado; `-flto` se midió en la etapa 7 y sale **+7 144 B** (peor).

## 3. Lo que se cambió: un cuerpo, dos estantes

`qg_biquad_set_lowshelf` y `qg_biquad_set_highshelf` eran la misma función escrita dos veces: iguales hasta el
`ct` y salvo el signo del término cruzado dentro de `b0`, `b2`, `a0`, `a2` y del término `am1` dentro de `b1` y
`a1`. Ahora hay un solo cuerpo,

```c
static void qg_biquad_set_shelf(qg_biquad_t *eq, int32_t freq_idx, int32_t gain_db, int32_t sigma)
```

con `sigma` = +1 (estante de graves) o -1 (estante de agudos). El signo se aplica **después** del
desplazamiento, porque `(-x) >> 26` y `-(x >> 26)` no son el mismo número cuando `x` no es múltiplo de 2^26: por
eso `ct` se calcula igual que siempre y se niega después. Con eso cada coeficiente sale bit a bit idéntico al
que salía de la función que reemplaza (los productos son `int64` y negar un `int64` es exacto), y eso es lo que
miden los tests de respuesta, no un comentario:

- `tests/eq_sweep_test.c` — barrido rápido de frecuencia/ganancia/Q, sin desbordes.
- `tests/eq_response_test.c` — la respuesta medida contra la ideal (0 fallos).
- `tests/eq_dc_test.c` — ganancia de continua dentro de 0.5 dB a nivel de audio (0 fallos).
- `tests/eq_state_test.c` — el filtro conserva estado sano al reaplicar los mismos valores (0 fallos).

Los llamadores pasan el signo en el sitio (`qg_biquad_set_shelf(&eq, cut, gain, 1)`), sin envoltorios: un
envoltorio de una línea por estante habría devuelto parte de lo que se ahorra.

## 4. Recursos críticos: la auditoría de RAM

Los mayores consumidores de `.bss` (medidos con `llvm-nm -S --size-sort` sobre el ELF AC791N):

| símbolo | bytes | quién lo usa / por qué no se toca |
|---|---|---|
| `dly_buf` | 131 072 | la línea del delay: prohibido en el pedido de la etapa |
| `cv_buf` | 59 520 | el lienzo de dibujo (240×124): es lo que se ve, se dibuja en él antes de volcar |
| `sl_buf`, `rv_buf` | 32 768 + 32 768 | buffer del slicer/grano y de la reverberación, en el pool del core 1 |
| `proj_slot` | 15 360 | el proyecto vigente, copia de trabajo para el editor |
| `trk` | 10 040 | los 5 tracks + batería del motor de canción |
| `qg_scratch` | 8 140 | ya compartido entre `project.c` y `storage.c`: no hay copia redundante que quitar |
| `sec_stage` | 7 946 | `.lowbuf`: el escenario del sector, compartido entre cores |
| `undo_st` | 7 680 | pila de undo del editor (profundidad de la UX) |
| `AF_*_DATA_B` | 4 948 + 6 316 + 8 920 | las tres caras de fuente, expandidas al arrancar desde LZ4: decodificarlas por glifo sería reescribir el motor de texto para ahorrar RAM que hoy no falta (4 792 B libres, piso 4 096) |
| `WT_GEN`, `up_bank`, `eng_arena`, `comb_buf`, `reel` | 6 192 + 6 160 + 6 080 + 5 120 + 4 992 | tablas y arena de los motores: se llenan en boot y las leen las voces |

Conclusión medida: no hay una segunda copia de nada grande. Lo único que ya estaba compartido (`qg_scratch`,
`sec_stage`) lo está desde antes de esta etapa. Bajar `cv_buf`, `dly_buf`, `sl_buf`/`rv_buf` o las fuentes
cambia lo que se ve o lo que suena, y el pedido lo prohíbe expresamente; las 6 partes y las 12 voces quedan
como estaban (no se tocó `voice.c`, ni el pool, ni los tamaños de `trk`).

## 5. CPU

- Los tres escribidores del biquad (`set_peak`, `set_shelf`, `set_notch`) corren **cuando cambia un parámetro**,
  no por muestra: factorizar su preludio habría ahorrado ~60 B de XIP a costa de dos llamadas en un camino
  frío. No se hizo: el presupuesto de XIP de esta etapa lo gasta el §3 y no conviene cambiar más de lo medido.
- El camino caliente del biquad es `qg_biquad_process`, que ya está en `.ram_text` (1193 instrucciones, sin
  llamadas) y sale gratis de la caché: no se tocó.
- No se agregó ninguna asignación, espera ni división nueva. La fusión de §3 no cambia el número de operaciones
  por cambio de EQ (una comparación de signo más, en un camino que corre al mover una perilla).

## 6. Validación de esta etapa

Local (Windows, HOST): `sh tools/local_session.sh` con la batería que corre en esta máquina —coherencia,
`make_release --check`, `install_test`, `manifest_test`, `resource_map`, `part_cost`, `panel_table_test`,
`preset_categories_test`, `gate_test` y los tres tests web—, más los cuatro tests de EQ compilados a mano y el
barrido de pantalla completo (`ui_pixels.py`) contra la línea base, que se regenera solo por el número de
versión que dibuja la portada.

Target (CI, `target.yml`): los tres jobs AC791N (normal, WASM, `FELUCCA_FLASH=0`). La imagen, el XIP libre y
los pisos de esta versión son los que imprime el job AC791N de este commit; el gate `xip_gate` no deja crecer
el `.text` y `resource_map` exige todos los pisos.

## 7. Resultado, medido

ELF AC791N del job `AC791N build + memory budgets + manifest` de `target.yml` para este commit, comparado con
el del mismo job para v3.3.36 (la misma toolchain, las mismas flags, el mismo `.text` de origen):

| | v3.3.36 | v3.3.37 | diferencia |
|---|---|---|---|
| imagen | 582 060 B | **581 660 B** | **−400 B** |
| XIP `.text` (código + constantes) | 577 268 B (469 012 + 108 256) | **576 868 B** (468 624 + 108 244) | **−400 B** |
| XIP libre del slot de 584 306 B | 2 246 B | **2 646 B** | **+400 B** |

`xip_gate` sobre ese ELF: `XIP 581660 of 584306 B, free 2646 B; floor 2560, reserve 2548 (+98 B), ideal 4096
(-1450 B); .text growth this build +0 B -- ok`, y `resource_map: ok -- every window (XIP, RAM, POOL, LOWBUF,
NOINIT) above its floor`. RAM, POOL, LOWBUF y NOINIT no se movieron: 93 512 B de 98 304, spare 9 312, 31 596
de 32 768, y el mismo NOINIT.

Los 400 B son el cuerpo duplicado del estante que se fue, no una estimación. Para la próxima etapa queda
medido, y anotado acá, lo que este ELF todavía tiene repetido: el auditor cuenta 234 B en ventanas idénticas
entre pares de funciones (`mut_rr`/`dk_rr` 32 B, `gch`/`chance` 30 B, `set_engine`/`apply_preset` 28 B,
`gw_ring_tab`/`gw_ring_clip` 28 B, `drw_slot`/`ad_slot` 26 B, `lcd_rule`/`cv_rule` 24 B, `tl_take`/`steps_sig`
18 B, `drum_lane_name`/`drum_lane_abbr` 16 B) y 192 B en constantes (`N_CLEN`↔`N_FM6_ALG`). Revisados uno por
uno: casi todos son prólogo común o usan generadores distintos (`gr()` contra `rng()`), así que no son un
cuerpo que sobre — el número del auditor es un techo, no un ahorro disponible.

## Los tres pares que quedaban abiertos: medidos, fundidos, y lo que dieron

Los tres pares que el párrafo de arriba dejó sin tocar se revisaron de nuevo uno por uno. En los tres el
cuerpo es el mismo y el comportamiento es idéntico por construcción, no por parecido:

| par | qué era | por qué idéntico | cambio |
|---|---|---|---|
| `mut_rr` / `dk_rr` | las mismas tres líneas (`hi <= lo ? lo : lo + rng() % (hi-lo+1)`) en `project.c` y en `ui_input.c` | los dos llaman al **mismo** `rng()` de `libc.c` (es el par que el informe anterior marcaba como distinto: `gr()` es de `gen.c`, y ninguno de estos dos lo usa), y el orden de llamadas por acción no cambia | un solo `rng_range()` en `libc.c`, **`noinline` a propósito**: en la etapa anterior fundirlos costó +100 B porque el compilador copió el cuerpo en los seis sitios |
| `drw_slot` / `ad_slot` | la misma aritmética de dirección, `slot_arena[vi % VPOOLN].b`, con dos tipos de retorno | es la misma dirección; el tipo es un cast, que no existe en el binario | un `slot_arena_at()` `static inline` en `core.h`; `drw_slot`/`ad_slot` quedan como envoltorios inline, así que los llamadores y `engine_arena_test` no cambian |
| `drum_lane_name` / `drum_lane_abbr` | un cuerpo con **dos tablas** (el nombre de cinco letras y la abreviatura de dos) | los textos son distintos, el cuerpo no: mismo índice `l & (NLANE-1)` sobre `N[NLANE]` | un solo `drum_lane_txt(t, l, abbr)` y una tabla `N[2][NLANE]`; los siete llamadores pasan la fila |

Medido en el ELF AC791N de CI (run `47959285279`, `fx-339`, mismo commit que el build fallido anterior):
**XIP code 469 788 → 469 744 B (−44 B)**, **constantes 108 200 → 108 228 B (+28 B)**, neto **−16 B**. El
ahorro es real y chico: el auditor contaba 74 B de ventanas idénticas entre los tres pares, y el cuerpo
fundido paga sus llamadas y el redondeo de sección. No alcanza para el gate: el chequeo de colocación sigue
en rojo (**RAM code reaches only 8 156 B past the XIP code's end, < 8 KiB**, 36 B corto), y el piso de XIP
sigue lejos.

Verificación de comportamiento: `engine_arena_test` verde (los dos slots siguen siendo direcciones distintas),
barrido completo **223 pantallas × 26 paletas: 0 lint, 0 desalineaciones, 0 tintas sobre su propio color**, y
**7 950 frames de píxeles idénticos a la línea base** — los nombres de lane, las abreviaturas de la grilla y
las pantallas de dice/mutate se dibujan exactamente igual que antes.

Quedan, para quien siga: `gch`/`chance` (30 B), `set_engine`/`apply_preset` (28 B), `gw_ring_tab`/`gw_ring_clip`
(28 B), `lcd_rule`/`cv_rule` (24 B), `tl_take`/`steps_sig` (18 B) y las constantes `N_CLEN`↔`N_FM6_ALG`.
