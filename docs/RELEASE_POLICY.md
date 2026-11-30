# Política de release: lo que se agrega, se publica

Este archivo existe por un error concreto, no por burocracia. Las fases 1 a 7 del plan largo se
commiteaban, se medían y se documentaban en `main` sin publicar. Cuando por fin se pidió el release, la
imagen ya no entraba en el área de aplicación (`0x8F000` = 585 728 B) y hubo que resolver el tamaño
*antes* de poder sacar nada: el trabajo estaba hecho y no se podía entregar.

## La regla

1. **Cada cosa que se agrega termina en un release.** Una página, una paleta, un arreglo audible, un
   cambio de comportamiento: en el mismo cambio sube `FELUCCA_VERSION` (`firmware/src/felucca.c`),
   se construye con `--release`, se sincronizan los artefactos y se empuja el tag. No se empieza la
   función siguiente con trabajo sin publicar.
2. **El orden es fijo:** versión → `./build.sh --release` → `python3 tools/make_release.py --sync` →
   `python3 tools/make_release.py --check` → `python3 tools/coherence_check.py` → CHANGELOG →
   `git tag vX.Y.Z` → push del tag (`tag-and-publish.yml` publica).
3. **Sin toolchain no hay release.** Si `python3 tools/check_build_env.py --strict` no está verde, no
   se publica: un paquete que no se pudo reconstruir en este host no se anuncia.
4. **Siempre se deja margen.** El área de aplicación son 572 KiB (`0x04000..0x93000`) y la imagen
   tiene que entrar con holgura para la próxima función. Un release que deja 200 B libres vuelve a
   crear el problema que este archivo describe.
5. **La verificación no se declara si no se corrió.** Ver `AGENTS.md` §4: nunca "validado" sobre
   hardware que no se tocó, y nunca un test que se saltea contado como verde.

## Las herramientas que lo hacen cumplir

| qué | dónde | qué hace |
| --- | --- | --- |
| Aviso en el código | `firmware/src/felucca.c`, sobre `FELUCCA_VERSION` | el mensaje: cada cosa que se agrega trae su release |
| Chequeo | `python3 tests/release_due.py` | dice cuántos commits hay después del último tag de la línea |
| Chequeo estricto | `python3 tests/release_due.py --strict` | falla con trabajo sin publicar (lo que corre el job de release) |
| Rutas de las herramientas | `tools/setup_env.sh` (`--check`, `--print`) | toolchain pi32v2, SDK AC79 y emsdk, con la ruta exacta y cómo arreglarla |
| Estado del host | `python3 tools/check_build_env.py [--firmware] [--strict]` | qué hay y qué falta, sin fallar por lo que este target no usa |

`tests/run_tests.sh` corre el chequeo en modo aviso: la suite no se pone roja por tener trabajo en
curso, pero lo dice todas las veces.

## El mapa de flash, para que nadie lo vuelva a buscar

Medido en este árbol (no es una suposición):

| rango | tamaño | qué es |
| --- | --- | --- |
| `0x00000..0x04000` | 16 KiB | head: SPL `uboot.boot`, `isd_config.ini`, entradas JLFS |
| `0x04000..0x93000` | **572 KiB (`0x8F000`)** | **área de aplicación**: `app_area_head` + `app.bin` (`APP_SLOT`) + `cfg_tool.bin` + `eq_cfg_hw.bin` |
| `0x93000..0xE9000` | 344 KiB | VM / FS del vendor (`jlfs`), que el SPL lee **antes** que nuestro código |
| `0xE0000..0xE5000` | 20 KiB | staging de OTA y almacén propio de Felucca (`0xE5000`, `0xE6000`) |
| `0xE9000..0xFC000` | 76 KiB | `BTIF` y `USR` del vendor |

El área de aplicación no tiene aire: `0x120 + APP_SLOT + cfg_tool(383) + cfg eq` termina en
`0x8ED2B`, o sea 725 B antes de `0x8F000`. Por eso `APP_SLOT = 0x8E7BC` (583 612 B) *es* el techo
real, y por eso agrandarlo no es una decisión de mapa de flash: la zona siguiente es la VM del vendor,
que se programa en el mismo `flash.bin` y se lee en el arranque del SPL. Ampliar el área hacia ahí
significa sobrescribir la VM de fábrica, que es exactamente el tipo de cambio que no se puede declarar
seguro sin una unidad. El camino es reducir código, no mover fronteras.

## Lo que falta hoy, medido palanca por palanca (2026-11-30)

La imagen mide **588 524 B**. El área de aplicación tiene 725 B sin usar (`0x8ED2B..0x8F000`), así que el
techo físico real es `APP_SLOT = 0x8EA91` = **584 593 B**: hay que sacar **3 931 B** sólo para linkear, y unos
5 900 B para dejar 2 KiB de margen.

| palanca | ahorro medido | qué cuesta |
| --- | --- | --- |
| ventana de caché apagada (`FELUCCA_WINCACHE=0`) | **3 808 B** | quieto 21 440 → 29 952 px/frame (bajo el tope 33 000); y `RAMTEXT` hay que subirlo 2 688 B (el chequeo de alcance exige 8 KiB: queda en 5 612) |
| pack de presets por campos (bit-width por posición de byte) | **718 B** | nada visible; el pack por *diferencia* ya estaba hecho (7 789 B de 10 404), así que no hay 4-6 KB que recuperar: la estimación anterior era falsa |
| etiquetas/`ICON_MAP` a índices de 16 bits | **~150 B** | nada visible, pero 46 sitios; los punteros son 46 × 4 B y las cadenas ya las fusiona `ld` |
| tablas a LZ4 con su buffer en `RAMTEXT` (que `WINCACHE=0` deja libre) | iconos + cara S: **1 032 B**; `WT_COEF`+`BASS_ARCH`+`RECIPE`+`DSTYLE`+`PATTERNS`: **1 595 B** | 8 652 / 6 048 B de RAM; hoy `RAM` está en 1 552 libres contra suelo 4 096, así que primero hay que mudar buffers de `.bss` a `RAMTEXT` |

Suma de todo lo anterior sin tocar funciones: **≈ 7 300 B** — pero exige, en el mismo cambio, mudar `RAMTEXT`,
sacar 324 B de `.noinit` (`proj_slot` 15 360 + anillo de crash 660 en una ventana de 15 696) y bajar
`BLOCK_PATH` de 34 582 a ≤ 34 380 (+202 sobre su presupuesto).

**Lo que no da el mapa:** nada. Ampliar el área hacia `0x93000` es sobrescribir la VM del vendor que el SPL lee
en el arranque; un SPL que no encuentra su VM puede reformatearla encima de `app.bin`. No hay evidencia para
hacerlo y no se hace.

### Qué queda por hacer, en orden (y qué no se hace)

Con `APP_SLOT` en el techo físico del área (`0x8EA91`) y las palancas medidas, el enlace es alcanzable: los
7,3 KB de arriba dan una imagen de 581 221 B, **3 372 B de margen**. No es una decisión de producto: es trabajo
de ingeniería acoplado, y en este orden:

1. `FELUCCA_WINCACHE=0` con `RAMTEXT` subido 2 688 B (alcance 8 300 B) y su `LENGTH` bajado lo mismo.
2. `APP_SLOT`, `XIP LENGTH`, `STOCK_APP_SIZE` y los tests de límites a `0x8EA91` (los 725 B que el área tiene
   sin usar), con el mapa medido en este documento como evidencia.
3. Pack de presets por campos (718 B) y las tablas a LZ4 con buffers mudados de `.bss` a `RAMTEXT`
   (2 627 B entre iconos, cara S y los cinco arreglos que comprimen 20-45 %).
4. `.noinit`: la ventana no crece (termina en `0x01C7FD50`). `WINCACHE=0` devuelve sólo los 48 B de `cv_win`;
   los otros **276 B** hay que sacarlos de `proj_slot` (15 360 B, cuatro slots) o del anillo de crash (660 B),
   y eso sí es una decisión de producto: un slot de proyecto menos o menos historial de crash.
5. `BLOCK_PATH` de 34 582 a ≤ 34 380 (+202): el lector de tablas LZ4 en el bloque de mezcla.

Nada de esto se declara hecho hasta que `./build.sh` salga verde **y** la suite no tenga grupos rojos.

**Lo que no se hace:** ampliar el área hacia `0x93000` es sobrescribir la VM del vendor que el SPL lee en el
arranque, y un SPL que no encuentra su VM puede reformatearla encima de `app.bin`. Sin una unidad y una lectura
verificada no hay evidencia, y no se simula.
