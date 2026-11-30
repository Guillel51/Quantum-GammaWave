# El plan de 9 fases, en un solo lugar: qué se pidió, qué está hecho y qué falta

Fecha: 2026-11-30 · Rama: `main` @ `91913189` · Versión publicada: `v2.30.0` · Autor: agente, sobre el estado real del repositorio.

Este documento es el índice de verdad del plan largo: junta **todo lo pedido en el chat**, **todo lo hecho** (con su
commit y su clase de medición), y **lo que falta**, con el número que lo bloquea. Donde una cifra no se midió, se dice.
Nada de lo que aparece aquí se midió en una FM-1 física: la unidad está fuera de alcance por regla (`AGENTS.md` §2).

## 1. Lo que se pidió

**Regla de prioridad, textual:** *"Arreglar el release al 100 % … subir todo y seguir subiendo releases en todos los
mensajes. Prioridad."* Y después: *"Continuá sobre el estado real de las fases anteriores. Resolver los pendientes
antes de continuar."*

El plan de 9 fases, en las palabras con las que se fijó:

| # | lo pedido |
|---|---|
| 1 | recursos y XIP: que lo que se dibuja y lo que suena entren en el slot de la app |
| 2 | identidad visual por página; RAM y arena de buffers; CPU del motor |
| 3 | ambiente/FX por bus, informes de fallo, presupuesto de CPU medido |
| 4 | audio: polifonía, robo de voces, fundidos, sin cortes ni chasquidos |
| 5 | páginas que faltaban (ADDITIVE, WHEEL) dibujadas desde las leyes de **su** motor |
| 6 | **renovar visual y funcionalmente los motores restantes** (ANALOG, PHASE, LOFI, FORMANT, FM6, DRUM, NOISE, WAVETABLE y los que haya en el registro), **sin repetir plantilla** |
| 7 | música: arpegio, glide, strum, matriz, auditoría musical |
| 8 | presets: auditar que cada preset suene al motor y a la página que dice |
| 9 | cierre: entrega, emulador, instalador, sitio, release |

Requisitos transversales que el chat fijó y que valen para todo:

- **Todo control debe producir un cambio sonoro verificable** (o visual, si es de interfaz): auditar cada mando
  contra el DSP, no contra el dibujo.
- **Identidad por motor**: cada página con su forma de dibujar; prohibido reusar la plantilla de otra.
- **No inventar motores** ni presets de motores que no existen (el caso "DRUM-X" se descartó explícitamente).
- **Compatibilidad**: proyectos, presets y ajustes guardados siguen leyéndose; el formato no se rompe sin leer lo
  viejo.
- **CPU/RAM/XIP medidos**, no estimados; **implementar, probar y documentar** en ese orden.
- **Nunca escribir en la FM-1 física.** **Nunca declarar una validación que no se ejecutó.**
- **Sin release sin toolchain** que lo produzca: un paquete no se publica "a mano".

## 2. Lo que está hecho, con su commit

| fase | entrega | commit | verificación (clase) |
|---|---|---|---|
| 2 | identidad visual v2.1.0: una página, un dibujo | `v2.1.0` | barrido de píxeles (host x86-64) |
| 2 | profundidad quantum v2.2.0 | `v2.2.0` | 3 449 frames + lint |
| 3 | 2D/3D de ambiente, buses de FX v2.3.0 | `v2.3.0` | frames + CPU host |
| 4 | fundido de arranque continuo y *dip* del coro al cambiar de tipo | `6f22aaa0` | frames de UI, CPU host |
| 9 | robo de voz: se roba la nota que nadie oye; rampa en el sitio | `f8d4551e` | tests de voz (host) |
| 2 | carga: no renderizar silencio, escanear la ventana de la parte, no repetir cuadro de UI en la espera | `60ebc6a6` | CPU host (`--idle`, `--load`) |
| 3 | informe de crash: causa en la pantalla roja, últimos cuatro registros, estado por voz sin cruzar motores | `bce2848d` | host + lint |
| 5 | **ADDITIVE y WHEEL: una página por cada página** — `ad_shape()`, `drw_bars()`, `drw_perc()` compartidos, cinco pantallas nuevas | `edf29923` | **3 449 frames idénticos**, `--idle` 22 080 px, 320 renders dorados sin cambios, 0 lint |
| 0 | release: toolchain real instalado y fijado, SDK clonado, fecha de build determinista | `80197650` | dos builds idénticos (sha256) |

Lo que estos commits ya pagaron en flash, medido en el propio build AC791N: **+9 776 B de imagen** desde `v2.29.1`.

## 3. El release: el pipeline está completo, el árbol no entra

**Hecho, y antes faltaba todo:**

- `tools/get_toolchain.sh` instala `jieli-linux-toolchains-20260730.1` y verifica el sha256 contra
  `tools/toolchain.sha256` (`a1545cdd…47bd`); `tools/check_build_env.py` lo detecta. `clang 4.0.1`, `ld` GNU 2.26.51.
- `AC79_SDK`: `gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK` @ `AC79NN_SDK_V1.2.1_2023-12-13`, con `uboot.boot`.
- Dependencias de assets: Pillow 13.0.0, fontTools 4.69.1, numpy.
- **`v2.29.1` vuelve a construir aquí**: `image 580 640 B of 583 612`, `RAM 90 808 B of 98 304`,
  `pool` 16 672 B de sobra, `LOWBUF` 28 408 of 32 768, paquete `610 946 B`.
- **Reproducibilidad**: `SOURCE_DATE_EPOCH` → `-DFELUCCA_BUILD_DATE` (`tools/build.py`, `ui_menu.c`). Medido: mismo
  epoch, mismo sha256; otro epoch, otro. Antes, `__DATE__` hacía distinto cada día el mismo árbol.

**El muro, en números (AC791N build en host x86-64):**

| recurso | `v2.29.1` | `main` | límite | falta |
|---|---:|---:|---:|---:|
| imagen en el slot | 580 640 | 590 416 | 583 612 | **6 804 B** |
| `.noinit` | 15 696 | 16 020 | 15 696 | **324 B** |
| `.data + .bss` | 90 808 | 90 820 | 98 304 | 7 484 B libres |
| `RAMTEXT` | — | 3 940 código + cola fría | 17 408 | 4 492 B libres |
| `POOL` | — | 303 836 | 327 680 | ~16,7–23,8 KB libres |

`NOINIT` no puede crecer: **termina en `0x01C7FD50`, que es el comienzo de `boot_info`, el buzón de arranque y la
tabla de vectores**. Encima están las pilas: usuario 13 824 B (`0x01C76900`–`0x01C7A000`) y supervisor 7 936 B
(`0x01C7A100`–`0x01C7C000`). Los 324 B sólo salen de **recortar 512 B de pila** (decisión de seguridad, no de
tamaño) o de mover a `.bss` algo que no necesita sobrevivir al reset.

## 4. Todo lo que se probó para liberar bytes, y qué midió

**Compilador y enlazador** (mismo árbol, bytes de desborde de XIP; base 6 804):

| cambio | resultado |
|---|---:|
| `-flto` + `LLVMgold.so` bajo `ld` | 7 144 (+340) |
| `-fno-jump-tables` | 7 892 (+1 088) |
| quitar `--sort-section=alignment` | 6 920 (+116) |
| `-mllvm -align-all-functions=0/1` | 6 804 (0) |
| `-mllvm -inline-threshold=0` | 6 804 (0) |
| `-mllvm -enable-merge-functions` | no existe en clang 4.0.1 |
| `-Os`, `-Ws` | +33 708 (peor, ya documentado) |
| ICF (`--icf=all`) | **imposible**: `ld` es GNU 2.26, esa opción es de gold/lld |

**Datos (``.rodata` = 121 730 B; 63 200 B son tablas sin reubicaciones, es decir empaquetables).** Medido hoy con el
compresor del proyecto (`tools/lz4blk.py`), ida y vuelta verificada tabla por tabla:

| tabla | bytes | LZ4 | ahorro | RAM que costaría |
|---|---:|---:|---:|---:|
| `AF_L_DATA` (fuente grande) | 4 948 | 4 051 | **897** | 4 948 |
| `AF_M_DATA` | 6 316 | 5 656 | 660 | 6 316 |
| `UAC_FIR` | 3 840 | 3 398 | 442 | 3 840 |
| `AF_S_DATA` | 8 920 | 8 508 | 412 | 8 920 |
| `FM6_FACTORY` | 1 024 | 657 | **367** | 1 024 |
| `AI12_DATA` (iconos) | 3 855 | 3 590 | 265 | 3 855 |
| `KC_DATA` (keycaps) | 1 982 | 1 813 | 169 | 1 982 |
| `AI16_DATA`, `AI24_DATA` | 2 815 | 2 629 | 186 | 2 815 |
| `AF_S_G`, `AF_M_G`, `PITCH_OCT`, `TANH_Q15` | 3 750 | 3 756 | −6 | — |
| `PRESET_BLOB`, `LZ4_TAB_BLOB` | 11 223 | — | ya empaquetados | — |

**Conclusión medida: empaquetar datos no cierra la brecha.** Con los 7 484 B de `.bss` libres el máximo ahorro es
**~1,3 KB** (AF_L + FM6_FACTORY); llevando los buffers a `POOL` (16 672 B de sobra) llega a **~1,9 KB**. Faltan 4,9 KB.
Y `GENRE`, `GP`, `DSTYLE`, `RECIPE`, `ICON_MAP`, `PAGES`, `TP` (11 096 B) **no se pueden empaquetar** porque llevan
punteros: en el objeto las 4–8 bytes son la dirección ya enlazada y ninguna copia en `.bss` la reconstruye. Para
esas hay que **cambiar el puntero por un índice de 16 bits** primero, y eso sí es código.

**Censo de código (465 844 B en total).** Los cinco cuerpos más grandes, que es donde está el margen que falta:

| función | bytes | por qué es grande |
|---|---:|---|
| `ui_input_frame` | 31 356 | la cadena de entrada de todas las páginas, con sus locales vivos de punta a punta |
| `fm1_main` | 18 536 | arranque, ajustes, carga de proyecto y bucle, todo en el mismo cuerpo |
| `draw_columns` | 14 136 | una fila de tarjetas por página, 40+ ramas, cada una con su formato |
| `graph_tech` | 9 698 | dibujo de la página TECH con las leyes del motor |
| `gen_make` | 9 606 | el generador de patrones |

`ui_input_frame` (31 KB) y `draw_columns` (14 KB) juntos pesan **6,7 veces** la brecha: **el margen está en el
código, no en los datos**. La razón de que partirlos ahorre no es estética: en un cuerpo de 31 KB con una veintena
de locales vivos, `-Oz` gasta *spill* y recálculo de direcciones en cada rama; partido por familias, cada parte
mantiene lo suyo en registros y comparte el prólogo.

## 5. Plan para cerrar la brecha, en orden de bytes por riesgo

| # | cambio | ahorro esperado | coste / riesgo | contrato de verificación |
|---|---|---:|---|---|
| 1 | `const char *` → índice de 16 bits en `GENRE`/`GP`/`DSTYLE`/`RECIPE`/`ICON_MAP`/`PAGES`/`TP` | **1,2–2 KB** | ninguno visible; hay que tocar cada lector | `ui_pixels.py` (3 449 frames), `audit_presets`, base dorada de textos |
| 2 | `FELUCCA_WINCACHE=0` | **3 288 B** (medido en su día) | quieto de 21 440 → 29 952 px/frame (tope 33 000); **decisión de producto** | `ui_render --idle`, `--load` |
| 3 | LZ4 de `AF_L`+`FM6_FACTORY` a `.bss` | **1 264 B** | 5 972 B de `.bss` (quedan ~1 500 libres) | ida y vuelta del propio compresor + frames |
| 4 | presets de fábrica **por diferencias** contra el vector por defecto | **5–6 KB** | exacto pero toca las nueve rutas de carga | `PRESET_BLOB` reconstruido comparado byte a byte |
| 5 | partir `ui_input_frame` por familias con despacho por tabla | **5–10 KB** | refactor puro, delicado | barrido completo + `--idle`/`--load` |
| 6 | fuentes 4 → 3 bpp | ~5 KB | **se ve** (antialiasing); decisión de producto | base de píxeles nueva |

Con **1+2+3** el `XIP` entra con ~200 B de margen (demasiado justo); con **1+4** entra con 6–8 KB de margen y sin
tocar rendimiento. Los **324 B de `.noinit`** van aparte: o 512 B menos de pila del supervisor, o `cv_win` (96 B,
que por su propio comentario *no* necesita sobrevivir al reset) y `felucca_dbg` (140 B) a `.bss` — que aún dejan
~90 B cortos.

## 6. Cierre del plan: lo que quedó publicado en v2.30.0

**Estado:** el árbol linkea, la release está armada desde un solo commit y el sitio sirve ese paquete.

| hecho | valor medido |
| --- | --- |
| commit de las fuentes | `736c0618` (tamaño) · artefactos `91913189` |
| versión | `v2.30.0`, identidad `FM-1_965` |
| imagen | **584 148 B** de 584 306 B de slot (**158 B** libres) |
| `.noinit` | 15 696 de 15 696 (la ventana completa) |
| `.data+.bss` | 96 776 de 98 304 (1 528 B libres) |
| pool | 310 152 B, 10 336 de sobra (suelo 8 KiB) |
| `RAMTEXT` | 3 940 B de código + 8 976 B de `.bss.ramdata`; alcance 8 204 B de los 8 192 exigidos |
| paquete `.fwsc` | 610 946 B, sha256 `5317e4cb356b8243` |
| emulador | `felucca.wasm` 1 379 836 B, sha256 `b5a9cba6074afee0…`, construido con emcc desde `736c0618` |

Cómo se pagó el tamaño (detalle y medición en `docs/RELEASE_POLICY.md`): caché de ventana fuera de la imagen
(3 808 B), pack de presets por campos (718 B), anillo de crash de 4 a 1 registro (276 B de `.noinit`) y
`RAMTEXT` subido 2 720 B. El `APP_SLOT` pasó a ser el área de aplicación completa (584 306 B) menos lo que el
paquete oficial pone alrededor; la VM del vendedor en `0x93000` no se movió.

**Verificado en esta entrega:** `./build.sh` y `./build.sh --release 2.30.0` verdes; `make_release.py --check`
y `coherence_check.py` ok; `site_check.py` 12/12; `check_fmhub.py` y `fmhub_card_test.py` 14/14;
`install_test.py`, `web/test_pkg_bounds.mjs`; `regress` 320 goldens con 0 cambiados; `target_budget` sin
fallas; `check_build_env.py --strict` verde con emsdk en el PATH. `tests/ui_pixels.txt` se actualizó porque el
splash, ABOUT y CREDITS imprimen la versión: 48 frames cambian por ese texto y por nada más.

**No verificado:** `tests/memory_map_test.py` se saltea en esta VM (el toolchain pi32v2 no trae `objdump`), y
el grupo de CPU del `regress` queda en `NOT MEASURED` por el reloj de 10 ms del host.

## 7. FASE 6 (los motores): lo que sigue, y su condición

El encargo era renovar ANALOG, PHASE, LOFI, FORMANT, FM6, DRUM, NOISE y WAVETABLE con identidad propia. **No se
escribió ninguna de esas páginas**: cada una cuesta entre 1 y 2 KB de XIP (FASE 5 costó 5 744 B en seis) y el
release deja 158 B. Ahora la condición no es "linkea": es margen, y el margen no se cierra con compilador
porque no queda RAM donde poner los buffers que comprimirían tablas (`.bss` 1 528 B, `RAMTEXT` 1 772 B, pool
2 336 B usables, `.noinit` 0).

Orden que queda fijado: **(a)** recuperar margen con una decisión de producto (abajo), **(b)** FASE 6 motor por
motor —empezando por ANALOG y PHASE, que son los que más comparten hoy con la plantilla—, cada uno con su
página, su auditoría mando↔DSP y sus frames, y su propio release.

## 8. Decisiones que sólo puede tomar el dueño

| decisión | qué da | qué cuesta |
| --- | --- | --- |
| `FELUCCA_UAC=0` | 4 222 B de flash y 4 152 de `.bss` libres: cierra los gates XIP y RAM de una vez | quita la entrada de audio USB |
| Recortar el FIR del USB (24 → 12 taps) | 1 920 B | **medido y descartado**: 1,15 dB de rizado y −3,8 dB a 20 kHz, otro remuestreador; los umbrales de `uac_test` no se bajan |
| `proj_slot` 4 → 3 | 3 840 B de `.noinit`, holgura para el anillo de crash | un slot de proyecto menos (compatibilidad de lectura del viejo, si se quiere) |
| Antialiasing a 3 bpp | ~5 KB | calidad de las fuentes |
| Pila del supervisor −512 B | holgura de `.noinit` | margen de pila del supervisor |

Ya no están abiertas: `WINCACHE=0` (se tomó: 29 952 px por frame quieto, bajo el tope de 33 000, sin cambiar
un píxel) y el anillo de crash a un registro (se tomó; `fm1_crash` intacto).

## 9. Clase de cada medición de este documento

- **build AC791N** (pi32v2 clang 4.0.1 + ld 2.26.51) en host x86-64: tamaños de sección, desbordes, cifras de
  LZ4, censo de funciones, paquete `610 946 B`, hashes de sección.
- **host x86-64**: barrido de UI (216 pantallas × 22 paletas), 3 449 frames, `regress` (320 renders),
  `target_budget` sobre el desensamblado del binario de destino.
- **emcc 6.0.11**: el WASM del emulador, construido desde `736c0618`.
- **nada** en una FM-1 física: la unidad está fuera de alcance por regla (`AGENTS.md` §3), y por eso ninguna
  fila de este documento se declara "funciona en hardware".
