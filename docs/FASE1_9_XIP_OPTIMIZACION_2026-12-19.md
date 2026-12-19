# FASE 1/9 — XIP real y optimización del código (2026-12-19)

Clase de evidencia: **AC791N build** (ELF enlazado por `target.yml` en CI, run **50460242389**, commit
`3f2bb354`). No es una lectura de la FM-1 física. Las pruebas de host se hicieron con `tests/ui_render.c`
compilado por `llvm-mingw` en Windows y se indican como **HOST**.

## Resultado medido en el ELF AC791N

Baseline: `main` `878938df`, `tests/xip_snapshot.json` de v3.4.58 (`.text` 578 580 B, code 470 852 B,
constants 107 728 B). Después: `.text` **577 880 B**, code **470 772 B**, constants **107 108 B**.

| recurso | antes | después | delta |
|---|---:|---:|---:|
| `.text` (code + constants) | 578 580 B | **577 880 B** | **−700 B** |
| XIP code | 470 852 B | **470 772 B** | **−80 B** |
| XIP constants | 107 728 B | **107 108 B** | **−620 B** |
| imagen (resource_map) | 581 280 B | **580 580 B** | **−700 B** |
| XIP libre (slot 584 306, resource_map) | 3 026 B | **3 726 B** | **+700 B** |
| XIP libre (budget app area 585 728) | 2 332 B | **3 032 B** | **+700 B** |
| REACH | 8 248 B | **8 328 B** | **+80 B** |
| `.data+.bss` | 89 376 B | 89 376 B | — |
| POOL libre | 9 888 B | 9 888 B | — |
| LOWBUF libre | 5 928 B | 5 928 B | — |
| RAMTEXT | 3 940 B | 3 940 B | — |
| NOINIT | 15 696 L | 15 696 L | — |

`target build` del run 50460242389: **success** (AC791N build, presupuestos, manifiesto, reproducibilidad,
emulador y sin almacenamiento). Ningún techo, piso ni reserva se movió.

## Ahorro por módulo y por corte

| módulo | antes | después | delta |
|---|---:|---:|---:|
| `graph (the pages)` | 116 690 B | **116 598 B** | **−92 B** |
| `ui (the rest)` | 132 808 B | **132 800 B** | **−8 B** |
| `graph + sequencer` | 66 464 B | 66 482 B | **+18 B** |
| demás módulos | — | — | 0 B |

Cortes aplicados:

1. **`icons.c` — etiquetas de icono sin tabla de offsets.** Se eliminó `ICON_LABEL_OFF[136]` (**−272 B**
   de constantes); `icon_for_label()` recorre el blob NUL-separado y no necesita offsets. `icon_for_label`
   pasa de 66 a **58 B** (−8 B de código). Además `fx_own_icon()` usa el rango contiguo de los siete iconos
   de FX y `page_icon()` agrupa dos pares de casos con el mismo glifo (limpieza de fuente sin cambio de
   píxeles). El coste de tiempo queda fuera del audio: se ejecuta sólo al pedir el icono de una tarjeta.

2. **`gen_tables.c` + `gen.c` — arquetipos de bajo internados.** `BASS_ARCH[64]` pasa de dos punteros de
   32 bits por fila (768 B) a dos offsets `uint16_t` y `bars` (`uint8_t`): **384 B** de tabla (−384 B).
   Las cadenas únicas viven en `BASS_N_BLOB` (1 392 B) y `BASS_F_BLOB` (438 B); el offset 0 conserva el
   significado «sin flags» del puntero nulo. `gen_808`/`gen_bass` calculan la base una vez por llamada;
   `gen_bass` sube +18 B de código, ya contabilizado en `graph + sequencer`.

3. **`ui_tech.c` — una sola evaluación de la curva del EQ maestro.** `eq_y_at()` concentra la respuesta
   `fx_master_eq_hz_db(eq_hz_at(...))` y el `clamp` que antes se repetían en el bucle de relleno y en el
   de trazo. `graph_tech` baja de 6 882 a **6 752 B** (**−130 B**), `graph (the pages)` **−92 B**; el
   signo de `db` se conserva en la `y` acotada (`y < mid_y` / `y > mid_y`). El EQ se evalúa una vez por
   columna en lugar de dos veces por frame (mitad de llamadas a la curva en esa página), sin tocar audio.

## Intento descartado (medido y revertido)

Un primer corte sacó `icon_box()`/`cv_icon_put()` para compartir el trazado de `cv_icon_bands` y
`cv_icon_card`. El ELF AC791N del primer envío (`cd8e74c1`, run 50458506864) midió **code +144 B**,
reach 8 248 → **8 104 B** (bajo el piso 8 192) y `ui (the rest)` +56 B; se revirtió el helper en
`1b2e1d86`. Se conserva la medición como prueba de que partir una función ya optimizada por `-Oz` cuesta
bytes en esta toolchain. El corte final vuelve a la implementación original del trazado y sólo deja las
tablas y la evaluación compartida del EQ.

## Arquitectura preparada para gráficos futuros

- **Curvas y formas:** `qz_curve()` (callback de muestreo) es la vía común para nuevas curvas,
  envolventes, formas de onda y filtros; `eq_y_at()` queda como ejemplo de cálculo compartido entre
  relleno y trazo. No se duplica una curva entre dos bucles.
- **Rellenos y gradientes:** `ux_ground_rows()`, `gw_dither()`, `ground_col()` y `ramp_at()` son las
  primitivas de fondo; `cv_line_t()`/`heat_y()`/`heat_col()` dan el lenguaje térmico y `cv_rrect()`
  conserva los bordes y las placas. Cualquier gráfico nuevo debe componer estas primitivas, no añadir
  otro decodificador de fondo.
- **Iconos:** `ICON_LABEL_BLOB` + `ICON_GLYPH` y `BASS_N_BLOB`/`BASS_F_BLOB` muestran el patrón de
  tablas compactas (NUL-separado + offsets `uint16_t`) que ya no duplica punteros. Para iconos nuevos,
  se añade el glifo/etiqueta a las tablas existentes; no se crean tablas de punteros de 32 bits.
- **Límites vigentes:** REACH queda en **8 328 B** (piso 8 192, +136 B) y XIP libre en **3 726 B**
  (piso 2 304, −370 B del ideal 4 096). Toda mejora futura de gráficos debe entrar con código que
  compense su propio tamaño o con tablas compactadas; los pisos y topes no se tocan.

## Pruebas y pendientes

- **HOST:** `build.generate()` OK; `ui_render --fxicons` OK (icons y chispas); `ui_render --sectionaudit`
  OK (32 páginas FX/SEQ + 5 pantallas HOME, 144 mandos, 0 sin respuesta).
- **AC791N:** `target.yml` run 50460242389 **success**; `xip_audit --save tests/xip_snapshot.json`
  actualizado con este ELF; `budget.py --gate` verde; sin mover caps, pisos ni reservas.
- **Pendiente de la cadena de publicación:** la suite host completa y el gate de píxeles se ejecutan en
  el CI de `tools/ship.py` para v3.4.59; el resultado se informa en el cierre de la fase.
- **Heredados cerrados:** snapshot XIP actualizado al ELF de esta compilación; rama desechable
  `measure/fase1-9` eliminada tras tomar los números; `release_due` queda cubierto por la publicación de
  v3.4.59.
