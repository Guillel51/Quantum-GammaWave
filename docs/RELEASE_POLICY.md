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
| Estructura de la imagen | `python3 tests/image_layout_test.py build/felucca.elf build/felucca.bin` (job AC791N) | la imagen es sus cuatro secciones de corrido: sin padding, sin secciones ajenas, sin relleno en el BIN |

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

El área de aplicación no tiene aire. Medido el 2026-11-30 y corregido el 2026-12-08 (una versión
anterior de este párrafo decía `0x8ED2B` y "725 B antes de `0x8F000`": medía contra `0x8F000` como si el
área empezara en 0): la región es `app_area_head` 288 + `APP_SLOT` 584 306 + `cfg_tool.bin` 383 + cfg 719
= **585 696 B**, se escribe en `0x4000` y **termina en `0x92FE0`, 32 B antes de la VM del vendor en
`0x93000`**. `APP_SLOT = 0x8EA72` (584 306 B) es el techo real: no puede crecer 33 B sin que la región
cruce `LDR_APP_HI`. Y agrandarlo no es una decisión de mapa de flash: la zona siguiente es la VM del
vendor, que se programa en el mismo `flash.bin` y se lee en el arranque del SPL. Ampliar el área hacia ahí
significa sobrescribir la VM de fábrica, que es exactamente el tipo de cambio que no se puede declarar
seguro sin una unidad. El camino es reducir código, no mover fronteras. (La corrección vive en
`tools/fm1pkg_make.py`, que es quien empaqueta; este documento decía lo contrario.)

## De qué está hecha la imagen, medido (tercera etapa de XIP, 2026-12-08)

La tercera etapa buscó bytes en la estructura física: padding, alineaciones, huecos, secciones
huérfanas, metadatos y lo que el paso ELF → BIN agrega. Medido sobre el ELF AC791N de `fff3a5b9`
(artefacto `ac791n-fff3a5b9`, el mismo build que imprime los presupuestos):

| sección | dirección | tamaño | qué es |
| --- | --- | --- | --- |
| `.text` | `0x02000120` | 576 632 B | código y constantes, ejecutado desde flash (XIP) |
| `.ram_text` | `0x01C7506C` | 3 792 B | código que corre desde RAM, copiado en el arranque |
| `.c1_text` | `0x01C75F3C` | 148 B | código del núcleo 1, copiado en el arranque |
| `.data` | `0x01C08000` | 852 B | datos inicializados, copiados en el arranque |

**576 632 + 3 792 + 148 + 852 = 581 424 B**, exactamente el tamaño de `felucca.bin`. No hay nada más:
las secciones con `ALLOC` son esas cuatro y `.shstrtab`/`.symtab`/`.strtab` no se cargan. No hay
`.eh_frame`, `.comment`, `.rodata` aparte ni secciones de diagnóstico en la imagen.

- **Padding entre funciones en `.text`: 0 B.** (Con sólo símbolos `FUNC` aparecían 2 B; contando
también los `OBJECT` de `.text`, el linker no deja ni un byte.) Los 858 B que no cubre ningún símbolo
por tamaño son la entrada del vector y las tablas de salto que genera el compilador (`.GJT*`), que son
código real.
- **Los huecos del archivo ELF no son imagen.** Entre `.text` y `.ram_text` el ELF deja 2 036 B de
alineación y 48 B antes de `.data`; `felucca.bin` los tira: es la concatenación de las cuatro
secciones, sin relleno. Confundir el offset del ELF con XIP ocupada fue el error que esta etapa tenía
que no repetir.
- **El `app_area_head` son 288 B** (`0x02000000..0x02000120`) y no forman parte del BIN: el límite de
`585 728 B` (área `0x04000..0x93000`) es el que cuenta, y el BIN empieza justo donde el head termina.

### Una sola verdad (3.3.40, 2026-12-09)

Los cinco números del mapa no significan lo mismo y hasta hoy dos archivos los usaban como si sí:

| Número | Bytes | Qué es |
|---|---:|---|
| área física `0x04000..0x93000` | **585 728** | la ventana de la aplicación; `ld` y `budget.py` cuentan esta |
| `APP_SLOT` `0x8EA72` | **584 306** | lo que escribe el empaquetador: área − head 288 − `cfg_tool` 383 − cfg reservado 751 |
| región escrita | **585 696** | head + slot + `cfg_tool` + cfg real (719): termina 32 B antes de la VM |
| app.bin del firmware de fábrica V1.5 | **583 612** | lectura del archivo del vendedor; sirve para reconocer un equipo de stock |
| paquete `.fwsc` | ~**610 9xx** | el contenedor, con cabeceras y bloques auxiliares |

`tools/resource_map.py` leía `STOCK_APP_SIZE` de `web/fm1pkg.js` —el app.bin del **vendedor**— y lo imprimía
como «an app slot of 583 612 B»: cada cifra de XIP libre que publicaba estaba **694 B corta** y su suelo de
2 048 B se comprobaba contra el presupuesto equivocado (el suelo de publicación es 2 560 B). Ahora el slot
sale de `tools/memmap.py`, que es el único lugar donde está escrito, y `tests/memmap_test.py` (27
comprobaciones, en la suite host) falla si `app.ld`, el empaquetador, `budget.py`, `resource_map.py`, los
suelos o el pin del vendedor se separan de él.

**Conclusión medida: la estructura no tiene bytes que recuperar** (0 B de 256 exigidos), y el número
verdadero de XIP libre es `584 306 − imagen` dentro del slot (y `585 728 − imagen` en el área).
Lo que falta para el build verde no es layout: es `reach`, 120 B de código RAM→XIP. Para que nadie
vuelva a auditar esto a mano, `tests/image_layout_test.py` sostiene la identidad en el job AC791N:
si una regla de `app.ld`, el orden de linkeo o el paso ELF → BIN empieza a gastar imagen en otra cosa,
falla ahí y no en el área de aplicación.

## Lo medido en v2.30.0, palanca por palanca (2026-11-30)

La imagen mide **580 184 B** en un slot de **584 306 B**: linkea con **4 122 B libres**, y `.data+.bss` queda en
**94 152 B de 98 304** (4 152 libres). Es la v2.33.0, con `FELUCCA_UAC=0`: la entrada de audio USB fuera del
build publicado (decisión de producto) devolvió 3 968 B de imagen y 2 624 B de RAM de una vez (los 96 B de la batería rediseñada van descontados). Antes de ella,
v2.32.1 medía 584 152 B con 154 libres (y v2.30.0, 584 148 con 158). El `APP_SLOT` pasó de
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

### El filtro del USB: medido, y no cierra el gate (2026-11-30)

La palanca que quedaba era recortar el FIR polifásico del remuestreador 44,1 → 48 kHz del USB
(`tools/gen_uac_fir.py`, 80 fases × N taps, Q15). Se midió con numpy sobre el mismo generador:

| taps por fase | tabla | libera | rizado ≤18 kHz | a 20 kHz | a 22,05 kHz |
| --- | --- | --- | --- | --- | --- |
| **24 (el que se envía)** | 3 840 B | — | 0,059 dB | −1,17 dB | −2,93 dB |
| 16 | 2 560 B | 1 280 B | 0,54 dB | −2,22 dB | −4,3 dB |
| **12** | 1 920 B | **1 920 B** | **1,15 dB** | **−3,80 dB** | −5,9 dB |

El primer recorte que alcanza los 1 890 B que faltan es 12 taps (1 920 B), y cuesta **20× el rizado** y
**−3,8 dB en el borde del audiorango**: no es un ajuste fino, es otro remuestreador. Además `tests/uac_test.c`
mide ese camino contra la especificación del diseño (0,06 dB de rizado, imágenes 90 dB abajo) y bajar esos
umbrales es exactamente lo que `AGENTS.md` §4 prohíbe. **Conclusión medida: esta palanca no existe.** De las
dos salidas limpias queda `FELUCCA_UAC=0` (imagen 580 084 B, 4 222 B libres, `.bss` 4 152 libres: cierra XIP
y RAM) o aceptar los gates en NO-GO.

### Auditoría del área (2026-11-30, FASE 1/3 bis): dónde están los bytes, y qué no da nada

Medido sobre el mapa del propio build AC791N, no sobre la documentación anterior:

| región | tamaño |
| --- | --- |
| código (`0x02000120 .. _ecode`) | **462 208 B** |
| datos constantes (`_ecode .. _etext`) | **117 148 B** |
| `LZ4_TAB_BLOB` (las cinco tablas empacadas) | 15 790 B |
| `AF_S_DATA` (la cara de 16 px) | 8 920 B |
| `PRESET_BLOB` | 7 071 B |

Funciones más grandes (bytes, del desensamblado): `ui_input_frame` **30 464**, `fm1_main` **18 340**,
`draw_columns` **13 956**, `graph_tech` 9 682, `gen_make` 9 626, `ed_handle` 9 438, `draw_gen_page` 8 254,
`draw_layer` 7 474, `edit_param` 6 962, `part_dice` 6 662, `events_block` 5 514, `seq_step` 4 486.

**El mapa tiene 32 B de holgura, no 1 302.** La cuenta del área, con los ficheros del SDK:

| pieza | bytes |
| --- | --- |
| `app_area_head` | 288 (`0x120`) |
| `APP_SLOT` | 584 306 |
| `cfg_tool.bin` | 383 |
| cfg (32 de entrada + 32 + tabla de EQ de 655) | 719 |
| **región total, escrita en `0x4000`** | **585 696** → termina en `0x92FE0` |

La VM del vendedor arranca en `0x93000`: quedan **32 B** entre las dos. Un comentario viejo de
`tools/fm1pkg_make.py` decía `0x8ED2B`; medía contra `0x8F000` como si el área empezara en 0. Corregido ahí.
Consecuencia: `APP_SLOT` no puede crecer ni 33 B, y el área **no se toca**.

**Las tres palancas de compilador que quedaban, medidas y descartadas:** `-fmerge-all-constants` con
`--relax` → **0 B** (imagen 584 152 igual); `-inline-threshold=1 → 0` → **0 B** y `_ecode` idéntico byte a byte
(la cadena de IR de `tools/build.py` ya fija el inlining); `--sort-section=alignment` fuera → sin efecto
medible. `-Oz`, `-ffunction-sections`, `-fdata-sections` y `--gc-sections` ya estaban puestos, y `-flto` ya
se midió peor (+340 B, ver la nota de `CFLAGS`).

### El camino compuesto, medido: liberar .bss para empacar la cara S — NO EXISTE (2026-11-30)

Se pidió medir la vía que quedaba a medias en este documento: liberar RAM de `.bss` (una tabla que hoy se
calcula al arranque) y gastarla en empacar en LZ4 la cara de fuente de 16 px. Las dos mitades, medidas por
separado con el build de 2.33.1:

| pieza | número medido |
| --- | --- |
| `AF_S_DATA` (la cara de 16 px) | 8 920 B |
| lo que ocupa empacada (LZ4 del propio `tools/lz4blk.py` sobre los bytes del header generado) | **6 582 B** |
| **lo que ahorra de XIP** | **2 338 B** |
| RAM que necesita (el buffer donde se expande al arrancar) | **8 920 B** |
| `.bss` libre hoy (2.33.1, con `FELUCCA_UAC=0`) | **4 152 B** |

**El suelo de RAM ya está cumplido, y ese es el primer dato que cambia la pregunta:** con `FELUCCA_UAC=0`
`.data+.bss` bajó de 96 776 a 94 152 B, o sea **4 152 B libres contra un suelo de 4 096**. Los 1 528 B eran
de la 2.32.1, antes de sacar la entrada de audio USB.

**Y el compuesto no cierra, por aritmética:** empacar la cara pide 8 920 B contiguos y hay 4 152. Para juntar
la diferencia hay que liberar 4 768 B de `.bss`, y el único candidato de ese tamaño es `fm6_exp2_tab`
(4 100 B, tabla de `2^(k/1024)` en Q30 que `fm6_core.c` calcula al arrancar). Volverla `const` la mueve a
XIP: **+4 100 B de imagen** para **−4 100 B de RAM**, y entonces:

| escenario compuesto | RAM libre | imagen |
| --- | --- | --- |
| hoy | 4 152 | 580 088 B (4 218 libres) |
| `fm6_exp2_tab` a `const` | 8 252 | 584 188 B (−2 138) |
| + empacar `AF_S` (8 920 B de buffer) | 8 252 − 8 920 = **−668** | 584 188 − 2 338 = 581 850 B |

Es decir: **rompe el suelo de RAM por 668 B** y deja la imagen prácticamente donde estaba (el ahorro de la
cara, 2 338 B, se come casi entero el costo de mover la tabla, 4 100 B). Además `fm6_exp2_tab` alimenta la
interpolación de `fm6_exp2()`: moverla no cambia una sola muestra, pero cuesta justo lo que se quiere ganar.

**La única forma de que la cara S dé XIP sin pagar RAM es empacarla por glifo**, no entera: un bloque LZ4 por
glifo con su tabla de offsets (95 glifos × 2 B ≈ 190 B de XIP) y un buffer de decodificación de unas decenas
de bytes, con caché del último glifo. Ahorraría del orden de **2 100 B de XIP por ~200 B de RAM** y es la
palanca que sí existe, pero no es un cambio de tabla: es reescribir el camino de dibujo de `cv_text` y sus
métricas, con los 3 449 frames como única prueba aceptable. Queda anotada como el siguiente trabajo real, no
como un ajuste.

### El orden que se siguió y el que sigue

Versión → `./build.sh --release 2.30.0` → `make_release.py --sync` → `--check` → `coherence_check.py` →
CHANGELOG → tag `v2.30.0` → push. Nada se declara hecho si `./build.sh` no sale verde y si la suite tiene
grupos rojos que este cambio tocó.

## Presupuesto medido en v2.42.31 (2026-12-03, etapa 1/10)

| recurso | usado | tope | libre |
| --- | --- | --- | --- |
| Imagen en el slot | **581 264 B** | 584 306 B | **3 042 B** (suelo 2 048 → 994 gastables) |
| XIP código | **465 768 B** | — | `reach` **8 904 B** contra los 8 192 exigidos → 712 B |
| XIP constantes | 110 704 B | — | — |
| RAM `.data+.bss` | 94 048 B | 98 304 B | 4 256 B |
| `RAMTEXT` | 3 940 B (5 rutinas de flash) | 10 416 B | 6 476 B |
| `POOL` | — | — | 10 016 B (suelo 8 192 → 1 824 usables) |
| `LOWBUF` | 31 412 B | 32 768 B | 1 356 B |
| `NOINIT` | 15 696 B | 15 696 B | 0 |

Las cifras de 2026-11-30 de la sección anterior son historia: describen v2.30.0. El detalle de cómo se llegó a
éstas, qué se midió y qué se descartó está en `docs/FASE_1_10_XIP_2026-12-03.md`.

## Presupuesto medido en v2.42.42 (2026-12-03, fase 1/3)

El descriptor de parámetro pasó de 16 a 12 B (el `unit`, que sólo usaban tres descriptores, es ahora un `fmt`), y
esa es toda la fase en bytes: constantes **110 616 → 109 036 B**, imagen **581 572 → 580 048 B**, libre en el slot
**2 734 → 5 680 B** (suelo 2 048 → 3 632 gastables), a cambio de **56 B de código** (`reach` 8 508 → 8 452). RAM
`.data+.bss` 94 048 de 98 304; `RAMTEXT` 3 940 de 10 416; `POOL` 10 016 libres; `LOWBUF` 1 356 libres; `NOINIT`
15 696 de 15 696. El código sigue siendo la pared: 260 B de margen de llamada, y una página con el gráfico mediano
(668 B) no entra. `tools/budget.py --gate` hace cumplir además un tope de código XIP por módulo
(`tests/module_budget.json`), y `tools/cost_estimate.py` estima el coste antes de escribir.

## El snapshot de XIP es una deuda, no un cero móvil (v3.0.5)

`tests/xip_gate.py` mide el crecimiento de cada sección contra `tests/xip_snapshot.json`. Mover ese snapshot con
`tools/xip_audit.py --save` **no es contabilidad: es una amnistía**. Todo lo que creció deja de existir para el gate,
que en el commit siguiente pasa en verde sin importar cuántos bytes costó. El caso que lo destapó es v2.42.57: el
snapshot se re-basó con `.text` en 575 672 B, **+160 B** sobre los 575 512 B de v2.42.56, y la deuda que ese re-basado
absorbió es la que hoy deja la ventana en 3 878 B libres, 218 por debajo de la banda ideal.

**La regla, desde v3.0.5, la hace cumplir el propio `--save`:**

1. Se puede re-basar **sólo con la ventana XIP en la banda ideal (4 096 B libres)**. Si está por debajo, el comando
   sale con error y no escribe nada.
2. Si el crecimiento es deliberado y la deuda se acepta a conciencia, hay que decirlo:
   `tools/xip_audit.py --save tests/xip_snapshot.json --accept-below-ideal "para qué son esos bytes"`. La razón y las
   cifras (`free`, `ideal`, `under_ideal`) quedan escritas en el snapshot, así que el próximo que lo lea ve la deuda
   sin tener que reconstruirla desde el historial de git.
3. El suelo de publicación y la reserva del `xip_gate` son los de la política vigente (§«La política de XIP», al
   final): esta regla se suma, no los reemplaza. La banda ideal deja de ser "reportada" para el único camino que
   podía gastarla sin que nadie mirara.

**Lo que la propia herramienta dice que hay para recuperar** (v3.0.4, `xip_audit.py`): **372 B** en funciones con
stream de instrucciones idéntico (`mut_rr`/`grr`/`dk_rr` 64 B, `xp_kt`/`snd_trk`/`drw_part` 60 B, `set_engine`/
`apply_preset`, `fx_eq_sqrt_gain_q24`/`fx_eq_gain_q24`, `gch`/`chance`…) y **192 B** en ventanas de constantes
duplicadas (`N_CLEN` <-> `N_FM6_ALG`). Alcanza para pagar los 218 B sin sacrificar nada, y es el trabajo pendiente
antes del próximo re-basado.

### v3.0.11: el piso de reserva baja a 2 548 B, por decisión del dueño

El dueño pidió, con el árbol ya contra la muralla, que el **piso de reserva** sea **2 548 B** en lugar de 3 072. Se
aplica tal cual en `tests/xip_gate.py` (`RESERVE`) y en la banda que reporta `tests/resources_test.py`, y **no se
toca el suelo de publicación de 2 560 B**: 2 548 queda por debajo a propósito, así que el suelo sigue siendo la
restricción que manda y la reserva deja de exigir bytes que la imagen no tiene. La banda ideal de 4 096 B se sigue
reportando como deuda, con su razón escrita en `tests/xip_snapshot.json`.

Lo que se comprobó antes de bajar nada, y por qué no se cobró:

- **372 B de "funciones duplicadas"**: el audit compara instrucciones normalizadas y no ve callees. `mut_rr` usa
  `rng()`, `grr` usa `gr()`, `dk_rr` usa `rng()`; `lcd_rule` escribe el LCD y `cv_rule` el canvas; `drum_lane_name` y
  `drum_lane_abbr` devuelven textos distintos. Fusionarlas cambia comportamiento. Se probó la única pareja con el
  mismo callee (`mut_rr`/`dk_rr`) y el resultado medido fue **+100 B** (el compilador inlinea el ayudante en cuatro
  llamadas), así que se revirtió.
- **192 B de ventanas de constantes**: `N_CLEN` y `N_FM6_ALG` comparten los punteros a "1".."31", pero son arrays
  de punteros detrás de `param_desc_t`; compartirlos pide un campo de offset en la estructura (2 B por parámetro,
  cientos de parámetros) y sale más caro que el ahorro.

## La política de XIP, fijada por el dueño el 2026-12-09

Cuatro números, escritos **una sola vez** en `tools/memmap.py` y leídos de ahí por `tools/budget.py`,
`tools/resource_map.py`, `tests/resources_test.py` y `tests/xip_gate.py` (`tests/memmap_test.py` falla si uno de
los cuatro se separa):

| Banda | Bytes libres | Qué significa |
|---|---:|---|
| piso excepcional absoluto | **2 304** | ningún paquete se publica por debajo. Entre 2 304 y 3 071 el release es **EXCEPCIONAL** y su nota lo dice |
| reserva recomendada | **3 072** | por debajo, el release no tiene margen saludable |
| ideal | **4 096** | la banda en la que el árbol deja de mirar el muro |
| objetivo de recuperación | **8 192** | margen para las próximas versiones |

Bajar el piso **es flexibilizar el gate, no ahorrar memoria**: no cambia ni un byte de la imagen y no se presenta
como espacio recuperado. La prioridad sigue siendo recuperar XIP real, y el camino que paga está medido: una
llamada menos con muchos menos argumentos (~15 B por sitio: `cv_gauge` +88 B en 6 sitios, `cv_pill` +128 B en 10),
mientras quitar una división paga 0,6 B y subir el inliner cuesta 3 130 B.

Estado medido del build de v3.3.39 (`measure.yml`, ELF AC791N): imagen 579 232 B de un slot de 584 306,
**5 074 B libres** — banda ideal, no excepcional.
