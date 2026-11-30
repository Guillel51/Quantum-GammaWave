# FASE 6/9 — El release: hasta dónde llega el pipeline, y el muro exacto

Fecha: 2026-11-30 · Rama: `main` · Base: FASE 5/9 (`edf29923`)

Esta fase pedía arreglar el release al 100 % y después renovar los motores restantes. El trabajo del release
**está hecho hasta el último paso que el árbol permite**, y ese último paso ya no es una credencial que falte:
es el **presupuesto de flash del firmware**, que hoy se pasa por **6 804 B**. Abajo está cada número, medido, con
su clase de medición dicha. **No se publicó ninguna release**, y no hay paquete sustituto.

## 1. Lo que sí quedó resuelto: el pipeline corre entero en este entorno

Antes no había nada de esto, y por eso las fases anteriores cerraban con "sin release":

| pieza | estado | evidencia |
|---|---|---|
| toolchain JieLi (`pi32v2`) | **instalado** | `tools/get_toolchain.sh` → `jieli-linux-toolchains-20260730.1`, archivo con sha256 `a1545cdd…47bd` **igual al pin** de `tools/toolchain.sha256`; `clang version 4.0.1` compila y enlaza |
| SDK AC79 (`AC79_SDK`) | **clonado** | `gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK` @ `AC79NN_SDK_V1.2.1_2023-12-13`, `cpu/wl82/tools/uboot.boot` presente, 1,1 GB |
| dependencias de assets | **instaladas** | Pillow 13.0.0, fontTools 4.69.1, numpy; `tools/check_build_env.py` sin `MISSING` salvo emscripten (abajo) |
| build AC791N del árbol anterior | **reproduce** | `git worktree add /tmp/qgt/wt v2.29.1` + `./build.sh` → `image 580640 B of 583612`, `RAM 90808 B of 98304`, `package 610946 B` — **la misma imagen y el mismo tamaño de paquete que el registro de v2.29.1** |
| emscripten (emulador WASM) | **en descarga, no usado** | emsdk 6.0.11 bajando en el entorno; no hizo falta para el firmware y no se declaró nada sobre él |

## 2. La reproducción byte a byte: no lo era, y ahora lo es

`AGENTS.md` §5 pide "misma fuente y toolchain, mismos bytes". **No se cumplía**: `ui_menu.c` imprimía `__DATE__`
en ABOUT, así que el mismo árbol compilado otro día daba otro paquete. `tools/package_emu.py` ya respetaba
`SOURCE_DATE_EPOCH`; el firmware no.

Corregido: `tools/build.py` pasa `-DFELUCCA_BUILD_DATE="…"` desde `SOURCE_DATE_EPOCH` (unset: queda el
`__DATE__` del compilador, que es lo que el banco de pruebas fija en `tests/ui_render.c` para que la base de
píxeles no dependa del día) y `ui_menu.c` lo usa.

Medido, en el árbol de v2.29.1 (que enlaza):

```
SOURCE_DATE_EPOCH=1700000000  ./build.sh   → 51a9c69327f5d377…b97e11b
SOURCE_DATE_EPOCH=1700000000  ./build.sh   → 51a9c69327f5d377…b97e11b   (idéntico)
SOURCE_DATE_EPOCH=1800000000  ./build.sh   → 39743695df6ad7ec…dfb4fa0   (la fecha es una entrada real)
```

Nota de trazabilidad: el `release/felucca-v2.29.1.fwsc` del repositorio **no** sale del árbol del tag `v2.29.1`
sino del commit `88c9784e` (lo dice el mensaje de `fb4cd501`), por eso su sha256 no coincide con el de compilar
el tag aunque el tamaño sea el mismo (610 946 B).

## 3. El muro: el árbol de `main` no entra en el slot de la app

`./build.sh` sobre `main` **falla en el enlace**, no compila mal:

```
pi32v2/bin/ld: build/felucca.elf section `.text' will not fit in region `XIP'
pi32v2/bin/ld: build/felucca.elf section `.noinit' will not fit in region `NOINIT'
pi32v2/bin/ld: region `XIP' overflowed by 6804 bytes
pi32v2/bin/ld: region `NOINIT' overflowed by 324 bytes
```

Para tener el informe completo se enlazó una vez con una región temporalmente más grande (sólo para medir; el
`app.ld` quedó como estaba):

| recurso | v2.29.1 | `main` (FASE 5) | límite | margen |
|---|---:|---:|---:|---:|
| imagen (app slot) | 580 640 B | **590 416 B** | 583 612 B | **−6 804 B** |
| `.text` (código + constantes) | 575 860 B | 584 636 B | — | +8 776 B |
| de eso: código / constantes | — | 465 844 / 119 776 B | — | — |
| `.data + .bss` | 90 808 B | 90 820 B | 98 304 B | 7 484 B |
| pool (sobra) | 16 672 B | 16 672 B | suelo 8 KiB | ok |
| LOWBUF | 28 408 B | 28 408 B | 32 768 B | ok |
| `.noinit` | 15 696 B | **16 020 B** | 15 696 B | **−324 B** |

El crecimiento desde v2.29.1 es de **+9 776 B** de imagen: las fases 1–5 de este plan (caché de ventanas de
FASE 2/6, informe de crash de FASE 3, rampa de arranque de FASE 4, los paneles de ADDITIVE/WHEEL de FASE 5 —
estos últimos, 5 744 B en seis funciones de página).

`.noinit` son 15 696 B de estado que sobrevive al reset y **15 360 de ellos son los cuatro slots de proyecto**
(`proj_slot`, formato compatible con lo ya guardado): los 324 B no salen de ningún sitio pequeño sin tocar ese
formato o las pilas.

## 4. Lo que se probó para cerrarlo, y lo que costó cada cosa

Todo medido con el mismo árbol y el mismo enlace AC791N (`./build.sh`), en bytes de desborde de `XIP`:

| cambio | resultado | conclusión |
|---|---:|---|
| `-flto` + `LLVMgold.so` bajo `ld` | **7 144** (+340) | peor; queda documentado en `tools/build.py` y **no se usa** |
| `-fno-jump-tables` | **7 892** (+1 088) | peor |
| quitar `--sort-section=alignment` | **6 920** (+116) | peor |
| `-mllvm -align-all-functions=0/1` | 6 804 | sin cambio (ya está alineado al mínimo) |
| `-mllvm -inline-threshold=0` | 6 804 | sin cambio (el inlining no es el gasto) |
| `-mllvm -enable-merge-functions` | — | **clang 4.0.1 no tiene esa opción**: el build falla, revertido |
| `-Ws`/`-Os` (registrado de una fase anterior) | +33 708 | peor, ya documentado |

Los assets ya están densos y también se comprobó de nuevo: las fuentes van en **Huffman 4 bpp** (cambiarlas a
3 bpp no ahorra el 25 % y se ve en el antialiasing, `docs/FLASH_RECLAIM.md`), `UAC_FIR` guarda media polifase,
`PRESET_BLOB` va en LZ4 (10 404 → 7 789 B), `WT_*` ya se generan al arrancar, los keycaps no ganan con RLE, y
`SH_PLATES_*` no llega al binario.

## 5. Las opciones que quedan, con su tamaño y su coste

En orden de "menos riesgo primero", con la estimación que ya estaba medida en `docs/FASE3_XIP_CPU_2026-11-26.md`:

1. **Tablas de nombres con índice de 16 bits** en vez de `const char *` (`GENRE` 2 548, `DSTYLE` 1 344,
   `RECIPE` 1 276, `ICON_MAP` 1 160, `PAGES` 1 092, `DRUM_MAP` 1 408): **~1,2–2 KB**, sin cambiar una letra, con
   el barrido de píxeles como contrato, más el `--update` de la base.
2. **`FELUCCA_WINCACHE=0`**: libera los **3 288 B** que su propia nota mide; el precio es volver a 29 952 px por
   frame quieto (hoy 21 440) — sigue por debajo del tope de 33 000 de `ui_render --idle`, pero es un retroceso de
   rendimiento real y por eso **no se tomó como decisión unilateral**.
3. **Presets de fábrica por diferencias** contra el vector por defecto del motor (lo que queda del punto 1 de
   `docs/FASE3_XIP_CPU`): **5–6 KB**, exacto y verificable valor por valor, pero toca las nueve rutas de carga.
4. **Partir `ui_input_frame`** (30 758 B en una sola función) por familias con despacho por tabla: **5–10 KB**,
   refactor puro con `ui_pixels.txt` (3 449 cuadros) como contrato.
5. **Fuentes a 3 bpp**: ~5 KB, con degradación visible del antialiasing — decisión de producto, no técnica.

Con (1) + (2) se cierra el `XIP` (−4,5 KB de 6,8) **no**; con (1)+(2)+(3) sí, con margen. Los 324 B de `.noinit`
necesitan, aparte, reducir un slot de proyecto o la pila del supervisor: es una decisión de compatibilidad, no un
ajuste.

Se descartó **agrandar el slot de la app** (`APP_SLOT = 0x8E7BC`, replicado en `web/fm1pkg.js` y en
`tests/pkg_bounds`): es un cambio de mapa de flash que hoy sólo tendría evidencia de clase "build AC791N", no de
una unidad, y `docs/VALIDATION_MATRIX.md` no lo sostiene. No se toca el mapa de flash sin esa evidencia.

## 6. Qué NO se hizo, y por qué

- **No hay release.** Un `.fwsc` de este árbol no existe: el firmware no enlaza. Publicar un paquete de otra
  fuente sería exactamente lo que `AGENTS.md` §6 prohíbe.
- **No se empezó el rediseño de los motores restantes (FASE 6).** Cada página nueva cuesta bytes de XIP y el árbol
  ya está 6 804 B por encima: dibujar pantallas que no se pueden enlazar ni barrer en el emulador sería trabajo sin
  verificar. Primero el presupuesto, después las páginas.
- **No se declaró nada sobre el emulador WASM** (emsdk seguía descargándose y no se ejecutó).

## 7. Verificación de este commit

- `tools/build.py` compila y su `generate()` produce los mismos 11 headers con los mismos hashes.
- `tests/ui_render`: **216 pantallas × 22 paletas, 0 hallazgos de lint**, 4 261 800 mediciones de alineación con
  **0 desvíos**; `tests/ui_pixels.py`: **3 449 frames idénticos** a la base (el cambio de fecha no toca un píxel:
  el banco fija `__DATE__`).
- Enlace AC791N de `v2.29.1` con el parche de fecha: **dos builds con el mismo `SOURCE_DATE_EPOCH`, el mismo
  sha256**; con otro, otro sha256 (la fecha es una entrada, no el reloj).
- Clase de todas las cifras de este documento: **build AC791N (pi32v2 clang + ld)** en host x86-64, y **host
  x86-64** para el barrido de UI. **Nada de esto se midió en una FM-1 física.**
