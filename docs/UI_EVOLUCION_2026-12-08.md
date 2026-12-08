# Evolución visual: qué ya estaba, qué se intentó y por qué no se publicó (2026-12-08)

Rama `fx-339`. Este documento registra la etapa visual **incluido el intento que no convino**, con sus
números. Todo está medido en CI (clase AC791N) o en HOST, y se dice cuál.

## 1. Inventario: buena parte del lenguaje visual ya existía

Antes de escribir una línea se leyó lo que hay. Lo que la etapa pedía y **ya está implementado** desde
fases anteriores, para no repetirlo ni romperlo:

| pedido | estado real |
|---|---|
| iconos con volumen e iluminación | `cv_icon_card` (icons.c) pinta los glifos de 12 px de las tarjetas con profundidad y borde superior iluminado; `param_icon_spark` los anima con una chispa sobre el bus de la página |
| respuesta de los knobs | anillo/barra de 3 px `gauge_col(ratio)`, marcas de límite MIN/MAX (`ui.limit_t`), acento `ui.hot` en icono, etiqueta, valor y barra, valor con rodillo (`ui.roll`), icono MOTION en la tarjeta cuyo parámetro está automatizado |
| profundidad en gráficos | `cv_shadow` proyecta las cajas y barras (curvas, FM, EDIT) 1 y 2 px abajo a la derecha en su propio color degradado; las curvas ya traen capas de fondo |
| tipografía | familia `AF_S` 12 px, `AF_M` 15 px, `AF_L` 28 px, con kerning, fases AA y bandas de mayúsculas (`CAP_IN`); `cv_text_fit_bold` da el peso "fuerte" reusando las mismas máscaras |
| paleta | 26 paletas y los tokens `T_*`; la identidad Quantum intacta |

Es decir: el hueco real de la etapa no es "agregar volumen" en general, es **tipografía de display** y
algunos gestos puntuales.

## 2. Lo que se implementó y se midió

`cv_text_emb()` en `gfx.c`: una segunda pasada de las **mismas** máscaras de `AF_L`, 1 px abajo y a la
derecha, en la tinta del valor mezclada al 74 % con la tarjeta (`ux_mix`), para que el valor de cada
tarjeta de knob lea elevado sin una segunda fuente en flash. Se aplicó al valor grande de `draw_column`
(la línea más grande de cada pantalla) y se agregó la luz del borde superior de la barra del gauge.

Medición CI (run 47968226987, commit `49b269a6`):

- `ok image 582872 B` (antes 582716: **+156 B**)
- `ok XIP code 469840 B, constants 108240 B` (antes 469672 / 108252: **+168 code, −12 const**)
- `FAIL RAM code reaches only 8060 B past the XIP code's end (< 8 KiB)` — **empeoró el gate de colocación**
- `WASM builds and matches the native render` falló: la referencia `tests/ui_pixels.txt` describe los
  fotogramas viejos y el cambio es visible a propósito

Y en HOST, el barrido completo (223 pantallas × 26 paletas, 7 950 frames) volvió con **541 478 hallazgos
de lint y 498 432 desalineaciones**: la pasada de sombra es también una llamada de texto, y el lint de
alineación cuenta cada una contra el lugar esperado del texto real.

## 3. Por qué se revirtió (commit `2f98e728`)

Tres razones, ninguna cosmética:

1. **XIP**: el árbol ya venía **460 B por encima** del piso (1 590 B libres contra 2 048) y este cambio
   sumó 156 B de imagen. Publicar era imposible y empeoraba el punto de partida de la próxima fase.
2. **El lint no es un detalle**: una pasada de decoración tiene que ser invisible para el lint de
   colocación (`GFX_HOOK_TEXT`), como ya lo son `cv_bold` y `cv_flip`. Enseñarle un bit de "decoración"
   cuesta poco (~15 B) pero exige volver a medir el barrido completo, y sin eso no hay forma honesta de
   decir que la etapa está verde.
3. **Orden correcto**: primero se recupera el XIP que falta y recién después se gasta en tipografía. Un
   cambio visible no se sostiene sobre un gate rojo.

## 4. El camino para la próxima sesión (medido, en orden)

1. Recuperar ~630 B de `.text` en la capa REC que la etapa anterior agregó (`draw_layer` +518,
   `ui_input_frame` +346 según `xip_audit --diff`). Es el único lugar del árbol con ese gasto concentrado.
2. Volver a aplicar `cv_text_emb` con un bit de decoración en `cv_text_flags` que el hook de alineación
   ignore, y elegir los destinos por jerarquía: valor grande de tarjeta (ya probado), nombre de motor en
   EDIT, título de página. Etiquetas, unidades y ayudas quedan planas.
3. Regenerar `tests/ui_pixels.txt` en el mismo commit del cambio visible (`ui_pixels.py --update`), que es
   lo que la política pide para un cambio que se ve.
4. Extender el mismo bit a la chispa y al bevel de iconos antes de tocar más pantallas, para que el lint
   siga midiendo colocación y no decoración.

## 5. Estado

`main` sigue en `5205b1c8` sirviendo v3.3.38. En `fx-339` quedan los commits de la etapa de XIP y el
revert de este intento: el árbol compila en HOST y no deja lint roto. **No se publica nada**: el gate de
XIP sigue rojo por los 460 B que la etapa anterior dejó sin recuperar.

## Estado del 2026-12-08 (cierre de la sesión)

La etapa visual **no se implementó**, y no por falta de análisis: está detrás del piso de recursos. El
barrido de punteros de `song_dice.c` (§ `docs/XIP_RECUPERACION_2026-12-08.md` §6) recuperó **916 B**
medidos en el ELF AC791N (imagen 582 716 → 581 800; XIP libre 1 590 → **2 506 B**), y con eso
`resource_map`/`xip_gate` de 2 048 pasan, pero el piso de publicación de **2 560 B queda a 54 B**. La
tipografía de display medida antes costaba **+168 B** de código: sumada a lo que falta, dejaría el piso
otra vez en rojo, y `AGENTS.md` §11 prohíbe recortar filas o funciones para hacerla entrar.

Lo que queda listo para la próxima etapa, y ya medido:

- `cv_icon_card`, `gauge_col`, `ui.limit_t`, `ui.roll` y `cv_shadow` existen y están en uso: la decoración
  se construye sobre ellos, no encima de un sistema nuevo.
- Cualquier emboss o bisel pasa por `cv_text_flags`/`GFX_HOOK_TEXT`, que es lo que el lint de alineación
  mide: la pasada decorativa necesita su bit de "esto es decoración" o el barrido HOST se llena de
  hallazgos (ya pasó con `cv_text_emb`: 541 478).
- El camino de bytes que falta es el de §7 del documento de XIP: tablas de nombre de parámetro a pool +
  offsets de 16 bits, ~600-1 000 B, que es lo que abre el presupuesto para la tipografía y los iconos.
