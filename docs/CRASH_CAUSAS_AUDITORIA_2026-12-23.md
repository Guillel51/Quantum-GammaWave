# Auditoría de causas de fallo: divisiones, índices restaurados y `t->engine`

Fecha: 2026-12-23. Clase de evidencia: `[HOST]` (compilado y ejecutado en este equipo, con y sin
ASan/UBSan). **No hubo unidad FM-1.**

## Qué se auditó, y qué se encontró

Se buscaron las tres clases que el pedido nombra, en todo `firmware/src`:

### 1. Divisiones y módulos por una variable

| Sitio | Divisor | Estado |
|---|---|---|
| `fx.c` `fx_ratio_q15` | `d` | `if (!d) return 0;` dos veces (antes y después del desplazamiento) |
| `fugue.c` `fg_next` | `len` | `if (len < 2u) return 0;` |
| `fx.c` `dx_mot_block` | `len` | se acota a `>= 64` antes del `pos / len` y del `pos % len` |
| `mod.c` `MS_BAR` | `len` | `if (!len) return 0;` |
| `motion.c` `motion_value` | `len` | `clamp(t->p[P_SLEN], 1, NSTEP)`: nunca 0 |
| `perform.c` `perf_buf_start` | `len` | `if (!len) return;` antes de `(1u << 16) / len` |
| `seq.c` / `song_play.c` | `len` | `% (len ? len : 1u)` |

No se encontró una división por cero sin guarda. La que el fuzz encontró en su día (`vn = 0` en
`voice_alloc`) ya estaba corregida.

### 2. Índices sin cota que vienen de flash o de un proyecto restaurado

- **Motor**: `proj_import` comprueba `e >= NENGINES` antes de aceptar el registro; `eng_live()` acota
  cualquier número a ANALOG, y `eng_idx()` a 0. Los ocho `ENGINES[t->engine]` de `voice.c` y `fx.c`
  dependen de eso y se cumplen.
- **Pistas y páginas**: `song.sel` se acota al aplicarlo (`p->sel < NTRK`) y la página de la UI pasa
  siempre por `page_ok()`.
- **Parámetros**: `proj_bound` pasa cada valor por `param_fit(param_desc_of(...))`, y `song_stage`
  hace lo mismo al escenificar una sección.
- **Presets de usuario**: `up_used()` exige `k < UP_SLOTS` antes de leer un registro y `up_valid()`
  antes de creerlo.
- **Defecto encontrado**: en `project.c` la comprobación del motor estaba **escrita dos veces** —la
  segunda repetía el mismo `e >= NENGINES`—. Se dejó una sola. No cambia el comportamiento: el registro
  se rechaza igual, y el byte siguiente (la bandera de FM6) se lee dentro del mismo límite que ya
  comprobaba `pos + 3u > room`.

### 3. Escrituras a `t->engine`

Cuatro sitios: `main.c` (arranque, acotado con `eng_req < NENGINES`), `voice.c` (`eng_idx`),
`project.c` (pista por defecto, `trk_def_engine`) y `song_main.c` (`eng_live`, acotado). Ninguno escribe
un número fuera de la tabla.

## La prueba, en host

`tests/restore_bounds_test.c` (nuevo, registrado en `run_tests.sh` como ASan/UBSan) declara las
invariantes como aserciones, no como una esperanza del sanitizador:

- **1 024 números de motor** por cada ayudante (`eng_live`, `eng_idx`, `eng_ok`, `eng_vis`, `eng_rank`,
  `eng_step`): el resultado queda siempre dentro de `ENGINES[]`.
- **600 registros de basura** —todo `0x00`, todo `0xFF`, `0x55`, `0xAA`, y barridos aleatorios con
  semilla fija, con y sin checksum válido y con las magias `FUN1..FUN8`—: si `proj_import` los acepta,
  el motor de cada pista y la pista seleccionada están dentro de sus tablas, y cada uno de los
  parámetros dentro del rango de su descriptor; después de `proj_bound` y después de
  `project_restore_runtime` también.
- **200 registros válidos mutados** (bytes llevados a `0x00` o `0xFF`): las mismas invariantes.

Resultado en este equipo: **all passed (0 failed)**, en una compilación normal y en otra con
`-fsanitize=address,undefined -fno-sanitize-recover=all`.

## Por qué hace falta además del fuzz que ya había

`tests/fuzz_proj.c` empuja basura por `proj_import` bajo ASan/UBSan, y eso encuentra una lectura salvaje
cuando cae fuera de un objeto asignado. Un índice que se pasa de su tabla y cae **dentro de otro objeto**
lee sin error y el sanitizador no lo ve; este test lo nombra.

## Pendiente

`gfx.c` divide por el número de franjas (`n`) en `plate_ramp_at`/`cv_plate_rows`; sus llamadas del árbol
pasan constantes mayores que cero, y no se encontró un camino que pase 0. No se añadió guarda: sería
código muerto hasta que aparezca un llamador que pueda pasar 0. Queda nombrado por si aparece.
