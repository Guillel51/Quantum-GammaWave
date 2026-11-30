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

## Lo medido en v2.30.0, palanca por palanca (2026-11-30)

La imagen mide **584 148 B** en un slot de **584 306 B**: linkea con **158 B libres**. El `APP_SLOT` pasó de
`0x8E7BC` (583 612) a `0x8EA72` (584 306), que es el área `0x04000..0x93000` completa menos lo que el paquete
oficial pone alrededor de `app.bin` (`app_area_head` 0x120, `cfg_tool.bin` 383 B, bloque de cfg 96 + 655 B de
tabla de EQ). La VM del vendedor en `0x93000` no se movió: no hay evidencia de hardware para tocarla y no se toca.

| palanca | ahorro medido | estado |
| --- | --- | --- |
| ventana de caché apagada (`FELUCCA_WINCACHE=0`) | **3 808 B** | **aplicada**; quieto 21 440 → 29 952 px/frame, bajo el tope 33 000, y ningún píxel cambia |
| pack de presets por campos (ancho por byte, LSB-first) | **718 B** | **aplicada**; el generador descomprime su salida y aborta si no coincide |
| anillo de crash 4 → 1 registro (`FM1_CRASH_LOG`) | **276 B** de `.noinit` | **aplicada**; `fm1_crash` intacto |
| `RAMTEXT` subido 2 720 B (`0x01C72EA0`, guardia en `0x01C76800`) | — | **aplicada**; el alcance pasa de 5 612 a 8 204 B de los 8 192 exigidos |
| `trk_preset_changed` fuera del loop por pista | **4 378 B** de `BLOCK_PATH` | ya estaba (commit `bef957f9`); `BLOCK_PATH` 30 262 contra 34 380 |

**Lo que NO entra, y por qué es aritmética y no opinión.** Las dos palancas de tabla que quedan —iconos
(`AI12`/`AI16`/`AI24`/`KC`: 620 B de flash, 8 652 B de RAM) y la cara S de la fuente (412 B de flash, 8 920 B
de RAM)— necesitan RAM contigua que no existe en ninguna región:

- `.bss`: 96 776 de 98 304 → **1 528 B** libres (el suelo de `resources_test` es 4 096 y ya estaba rojo).
- `RAMTEXT`: `.bss.ramdata` 8 976 B (`hc_tab`, `gen_keep`, `motion_base`, `upf`, los datos calientes de 2.5.0)
  más 3 940 B de código → **1 772 B** libres. Moverlos costaría latencia de audio y de glifos, que es
  exactamente lo que 2.5.0 pagó por tenerlos ahí.
- `pool`: 10 336 B de sobra con suelo de 8 KiB → 2 336 B usables.
- `NOINIT`: 15 696 de 15 696, **sin holgura** (la ventana termina en `0x01C7FD50`).

Las otras dos —`ICON_MAP`/etiquetas a índices de 16 bits (~150 B, 46 sitios) y los cinco arreglos numéricos
(913 B)— se midieron: `PATTERNS` y `DSTYLE` guardan punteros `const char *`, así que el empacador de LZ4 los
rechaza por relocación, y los que sí comprimen no llegan a 1 KiB entre todos.

**Consecuencia, dicha sin adornos:** con estas restricciones el área queda usada al 99,97 %. La regla 4 pide
2 KiB de holgura; este release no la cumple y la diferencia no se cierra con compilador. Lo que la cierra es
una **decisión de producto**, y las dos honestas son:

1. `FELUCCA_UAC=0` (entrada de audio USB): libera flash y RAM de una vez, pero quita una función.
2. Un slot de proyecto menos (`proj_slot` 4 → 3): libera 3 840 B de `NOINIT`, no de flash; sirve para el
   anillo de crash y la holgura de la ventana, no para la imagen.

Ninguna se toma sin que el dueño lo pida: son funciones, no tamaños.

### El orden que se siguió y el que sigue

Versión → `./build.sh --release 2.30.0` → `make_release.py --sync` → `--check` → `coherence_check.py` →
CHANGELOG → tag `v2.30.0` → push. Nada se declara hecho si `./build.sh` no sale verde y si la suite tiene
grupos rojos que este cambio tocó.
