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

## Lo que falta hoy, con números

La imagen mide 588 524 B y el techo son 583 612 B: **4 912 B de más**, y para dejar margen hacen
falta unos 9 000 B. Palancas medidas y disponibles (ninguna invisible es suficiente sola):

| palanca | ahorro | costo |
| --- | --- | --- |
| ventana de caché apagada (`FELUCCA_WINCACHE=0`) | 3 288 B | quieto 21 440 → 29 952 px por frame (bajo el tope de 33 000, pero se nota) |
| presets por diferencia (empacar `preset_t` por campos, no por bytes) | ~4-6 KB (estimado, **no medido**) | ninguno visible; toca `gen_preset_pack.py` y su reconstrucción |
| etiquetas y `ICON_MAP` a índices de 16 bits con un blob único | ~1 400 B | ninguno visible; 46 sitios |
| fuentes a 3 bpp | ~5 000 B | visible: el AA de 4 bpp es lo que se ve hoy |

La combinación sin costo visible (presets por diferencia + índices) debería cerrar los 4 912 B y dejar
entre 300 B y 2 500 B, que todavía no es margen: por eso el próximo cambio mide primero el pack de
presets y, si no alcanza solo, suma la ventana apagada. Es un cambio, no siete.
