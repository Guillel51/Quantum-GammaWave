# Fase 3/10 — Recursos: qué hay, qué se puede liberar y qué no

Fecha: 2026-12-28. Base: `b052f549` (v3.6.9, sin cambios de firmware desde `aba0f9cc`).

Este documento existe porque el pedido fue "liberá recursos críticos, volvé a integrar lo que sacaste, subí
release". Antes de tocar una línea se midió qué hay y de dónde puede salir. El resultado cambia el plan: **los bytes
que se pueden liberar hoy están en `core`, y los topes que bloquean el trabajo de UI y las seis partes están en
`graph` y en XIP total**. Liberar `core` no descongestiona `graph`.

## 1. Lo medido

| vía | resultado | clase |
|---|---|---|
| `tools/dup_code.py --min 32` | **0 B** duplicados | HOST/ELF |
| `tools/dupdata.py --min 64` | **0 B** que se puedan compartir | HOST/ELF |
| XIP total | 580 964 / 584 306 → **3 342 B libres**, piso 2 304 | ELF |
| `graph` | 120 058 / 120 064 → **+6 B** | ELF |
| `core` | 47 334 / 47 360 → **+26 B** | ELF |
| `ui` | 133 236 / 133 376 → **+140 B** | ELF |
| `.noinit` | 15 652 / 15 696 → **44 B** | ELF |
| `voice + mod` | **+202 B** (la ventana más holgada) | ELF |

Ninguna de las dos pasadas de deduplicación encuentra nada. No hay código muerto que el enlazador esté guardando por
un `used`: lo que está en XIP está porque alguien lo llama.

## 2. La única palanca grande: `param_desc_t`, de 12 B a 8 B

`tools/param_desc_census.py` cuenta los descriptores desde las fuentes (no del ELF: este build no trae tamaños de
símbolo en sus tablas, y un número leído a ojo no es un número):

```
descriptors: 188   (AD 8, PD 101, PE 43, literal 36)
bytes now (12 B each): 2256
bytes at 8 B:          1504
saved:                  752 B
distinct label strings: 120
names arrays:            42
```

188 descriptores, **166 en `params.c`** y 22 repartidos en las ocho hojas de motor. El campo que se va son dos
punteros de 4 B (`label`, `names`) sustituidos por un desplazamiento de 16 bits en un bloque de etiquetas y un índice
de 16 bits en una tabla de nombres. Con 188 descriptores el ahorro es **752 B** y desaparecen 376 reubicaciones.

### Qué desbloquea y qué no

- **Sí**: `core` (donde se atribuye `params.c`) pasa de +26 a ~+778 B. Eso da sitio a captura, a contadores y a
  trabajo de parámetros.
- **No**: `graph` (+6) y `ui` (+140) no se mueven. Las puertas `hv_vis` de la fase 5/8 costaron **+156 B en `graph`**
  y siguen sin entrar. Las seis partes del repartible siguen necesitando **1 574 B de XIP**.

Así que el refactor **no** recupera por sí solo la optimización de UI. Para eso hace falta, además, mover código de
`ui_homeviews.c` (módulo `graph`) a `ui_draw.c` (módulo `ui`): `ui` tiene 140 B y las puertas piden 156. Faltan 16 B,
y con `core` liberado esos 16 B no aparecen, porque el tope es por módulo.

## 3. Por qué no se hizo en esta pasada

El refactor toca: la estructura (`core.h`), los dos macros `PD`/`PE`, `AD_DESC`, **188 inicializadores en 10
archivos**, 42 tablas de nombres y **45 lectores** de `->label`/`->names`. Necesita un generador que emita el bloque
de etiquetas y la tabla de nombres en tiempo de compilación, y que reescriba los inicializadores sin cambiar ni una
etiqueta. La red de seguridad existe y es fuerte: los 7 601 cuadros de `ui_pixels` y los tests de host detectan
cualquier etiqueta que se mueva.

Ese trabajo no cabe en un parche de media hora con dos ciclos de CI de 10-20 minutos. Hacerlo a medias deja el árbol
rojo, y un árbol rojo no es un punto de recuperación.

## 4. Lo que se entrega hoy

- `tools/param_desc_census.py`: el censo, reproducible, con el reparto por archivo. Es la línea base del refactor.
- Nada de firmware, nada de versión, **nada de release**: no hay cambio que publicar, y la regla del proyecto es que
  un release lleva cambio de firmware.

## 5. El orden de la fase siguiente

1. Generador `tools/gen_param_desc.py` → `build/gen/param_desc.h` (bloque + tabla + `PL_*`/`PN_*`).
2. `core.h`: estructura de 8 B, `param_label()`/`param_names()` en línea, `PD`/`PE` de 6 argumentos.
3. Reescritura de los 188 inicializadores y de los 45 lectores; los tests de host compilan cada paso.
4. `ui_pixels` idéntico (7 601 cuadros) y `tools/budget.py` con `core` en ~+778.
5. Con ese margen: puertas `hv_vis` (156 B en `graph` movidos a `ui`) y, si el presupuesto lo permite, las seis
   partes.
6. Release sólo cuando (4) y (5) estén verdes y el firmware cambie de verdad.

## 6. Lo que entró en v3.6.10 (y por qué es poco y es real)

El aviso `SAFE BOOT` volvió a la pantalla de arranque. Se había quitado el 2026-12-26 porque sus 28 B ponían
`voice + mod` 8 B sobre el tope; después de la re-basada de v3.6.9 ese módulo tiene **202 B libres**, así que el
cambio entra con margen y sin `--allow-growth`. Es exactamente la clase de cosa que el pedido quería de vuelta: se
sacó por bytes, no por diseño.

Lo que **no** se hizo, y por qué: el refactor de 8 B que libera 752 B necesita generador y 188 inicializadores
reescritos en 10 archivos, más 45 lectores y 42 tablas de nombres que hoy son `static` en once archivos distintos.
Es una fase completa, no un parche, y va antes que las puertas de UI en la cola.
