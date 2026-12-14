# Fase integral (2026-12-14): estado real, márgenes y lo que se midió

Clase de evidencia de todas las cifras: **build AC791N** (`target.yml`, ELF recién enlazado, `budget.py`,
`resource_map.py` y `margin_gate.py`). Ninguna cifra es de host, de emulador ni de la unidad física.

## 1. Punto de partida

`main` en `e175ea15`: v3.4.26 publicada (tag y Release con cinco assets), `coherence_check.py` y
`site_check.py` verdes. El árbol quedaba con estos números, del run 49221885822:

| Ventana | Usado | Límite | Margen | Objetivo de la fase | Estado |
|---|---:|---:|---:|---:|---|
| XIP (app) | 580 412 | 585 728 | **5 316** | ≥ 8 192 | faltan 2 876 |
| RAM `.data+.bss` | 93 608 | 98 304 | **4 696** | ≥ 6 144 | faltan 1 448 |
| POOL | 311 200 | 320 512 | **9 312** | ≥ 10 240 | faltan 928 |
| LOWBUF | 29 144 | 32 768 | **3 624** | ≥ 4 096 | faltan 472 |
| RAMTEXT (+ alcance) | 3 940 | 5 988 | **2 048** | conservar | ok, es el más justo |
| NOINIT | 15 696 | 15 696 | **0** | conservar | en el tope por diseño |

Módulos, del mismo run:

| Módulo | Usado | Cap | Margen |
|---|---:|---:|---:|
| `ui (the rest)` | 132 642 | 132 800 | **+158** |
| `graph (the pages)` | 116 284 | 117 000 | **+716** |
| `graph + sequencer` | 66 672 | 67 200 | +528 |
| `core + unattributed` | 59 934 | 60 400 | +466 |
| `usb + midi` | 4 180 | 4 204 | **+24** |
| `fx + slicer` | 26 412 | 26 500 | +88 |

## 2. Lo que ya se había probado y no ahorra (no se repite)

Todas están medidas en ELF de CI; el número es el coste, no el ahorro:

| intento | resultado |
|---|---|
| `grid_ctx` (contexto compartido de la grilla) | `ui` +110 (run 49218476594) |
| `grid_map` (los dos recorridos en uno, con flag) | `ui` +290 (run 49214779316) |
| `ep1_put`, `cv_corner4` y `grid_ctx` juntos | `ui` +52 y `usb` +24 (run 49212825181) |
| disco del MASTER con tabla propia | `ui` +198, `usb` +12 (run de `fd110c7e`) |
| disco del MASTER sobre `knob_arc` | `graph` +652, `usb` +36 (run 49220709173) |
| unir `rng_range`/`grr`, `gch`/`chance`, `tl_take`/`steps_sig` | imposible: llaman a `rng` y a `gr`, o a `memcpy` y a `fnv` |

Lección que queda escrita: en este árbol el compilador ya comparte las tiendas y los bucles pequeños;
un helper nuevo paga prologue y llamada, y el inliner global mueve `usb + midi` y `voice + mod` decenas de
bytes cuando entra una función nueva en `ui_graph.c` o `ui_draw.c`. **Una función no ahorra por sí sola:
ahorra cuando reemplaza cinco o más llamados** (`draw_step_card`, 106 B ganados; `hint_tag`, ver §3).

## 3. Lo que se hizo en esta fase

- `hint_tag()` en `gfx.c`: `cv_free_hint` y `head_hint_w` abrían la misma pista de keycap con ocho líneas
  cada una (tag al principio o después de la primera palabra, y la palabra copiada a un buffer de 8). Las
  dos llaman a la misma función ahora. Medición en §4.

## 4. Medición de esta fase

Run 49230037559 (job de AC791N), commit `6a3bfa96`:

| Módulo | Antes | Después | Margen |
|---|---:|---:|---:|
| `ui (the rest)` | 132 642 | **132 606** | +194 (36 B recuperados) |
| `core + unattributed` | 59 934 | **59 886** | +514 (48 B recuperados) |
| `graph (the pages)` | 116 284 | 116 284 | +716 |
| `usb + midi` | 4 180 | 4 180 | +24 |

Total de código devuelto: **84 B**, sin tocar caps, pisos ni comportamiento. Es la entrega de esta fase en
XIP: pequeña, y por eso se publica como v3.4.27 (§10: cada cambio de firmware termina en su release).

## 5. Pendientes que esta fase deja abiertos

1. **XIP libre**: faltan 2 876 B para el objetivo de 8 192. No hay un recorte único de ese tamaño que no
   toque audio o dibujo; las vías medidas (§2) dan cero o negativo.
2. **RAM 1 448 B / POOL 928 B / LOWBUF 472 B** por debajo del objetivo. `persist_saved` →
   `persist_pending` sigue sin implementarse: el balance RAM/XIP no está demostrado y la semántica de
   persistencia es la que no se puede tocar a ciegas.
3. **EDIT**: las seis páginas sin gráfico (EDIT 1, EDIT 2, CHARACTER, RETRIG, SYNC, OP LEVEL) siguen sin
   él. Con `graph (the pages)` en +716 y `ui (the rest)` en +158, un gráfico nuevo por motor (diez) no
   cabe sin liberar antes: cada uno cuesta entre 150 y 400 B según la familia que copie.
