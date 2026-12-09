# XIP: tres familias de dos llamadas que pasan a una (2026-12-09)

Rama `fx-339`. Cada corte se midió **solo**, en el **ELF AC791N de CI** (`measure.yml`), y se quedó únicamente
si bajaba el código. Los renders HOST se compararon píxel a píxel contra el árbol anterior.

| corte | commit | código antes | código después | neto código | imagen |
|---|---|---|---|---|---|
| — | `6fd40c33` | 470 712 B | — | — | 578 636 B |
| A, texto centrado | `cef62033` | 470 712 B | 470 536 B | **−176 B** | 578 460 B |
| B, etiqueta y su valor | `cc4c0155` | 470 536 B | 470 400 B | **−136 B** | 578 316 B |
| C, las dos reglas de una caja | `01fd98ac` | 470 400 B | 470 308 B | **−92 B** | 578 236 B |

**Total: 404 B de código menos, 400 B de imagen menos** (las constantes suben 4 B por alineación). XIP libre
5 670 → **6 070 B**; reach 8 388 → **8 792 B**; RAM, POOL y LOWBUF sin cambio (93 512/98 304 · 311 200 con
9 312 de repuesto · 29 144/32 768). El job de medición terminó verde en los tres cortes.

## A. `cv_text_cw()` — el texto centrado en su caja (10 sitios)

```c
cv_text(x0 + (w - text_w(f, s)) / 2, y, f, s, c);        /* antes */
cv_text_cw(x0, w, y, f, s, c);                          /* después */
```

Las pantallas de REEL medían el mismo texto **dos veces**: una para colocarlo y otra dentro de `cv_text`, con
la misma cadena pasada dos veces — y dos de ellas pasaban una **expresión** (`b[0] == '0' ? b + 1 : b`,
`key_letter(c)`) que se evaluaba también dos veces. El ayudante mide una vez.

Un sitio más no era un centrado sino un borde derecho a 4 px dentro de su píldora: `216 - tw - 4` es lo mismo
que `cv_text_r(212, ...)`, así que usa el que ya existía y conserva la alineación exacta.

## B. `cv_text_next()` — la etiqueta y su valor en la misma fila (5 sitios)

```c
cv_text(x, y, f, lab, lc);
cv_text(x + text_w(f, lab), y, f, val, vc);             /* antes: la etiqueta medida dos veces */
cv_text_next(x, y, f, lab, lc, val, vc);                /* después */
```

Las cinco filas de la página ARP (ROOT, BASS, INV, VOICES, NEXT). Misma cara, misma fila, mismo fondo: son un
texto escrito en dos trozos.

## C. `cv_bevel()` — las dos reglas que cierran una caja (5 sitios)

```c
cv_rect(x, y, w, 1, top);
cv_rect(x, y + h - 1, w, 1, bottom);                    /* antes: el mismo y + h - 1 escrito cinco veces */
cv_bevel(x, y, w, h, top, bottom);                      /* después */
```

La tarjeta de SCL, la fila seleccionada del menú, el contorno de la pastilla JIANT y la tecla FX elevada.

## Equivalencia

- Cada ayudante escribe **las mismas llamadas con los mismos argumentos**; el corte no cambia geometría, colores
  ni orden de dibujo.
- Render HOST comparado byte a byte contra el árbol de `6fd40c33`, reconstruido en un worktree aparte con los
  mismos headers: `scl_scale` **idéntico**, `mock_menu` **idéntico**, `arp` **idéntico**. Es la clase HOST, no el
  aparato físico.
- No se añadió RAM, ni caché, ni estado: los tres ayudantes son funciones de dibujo sin memoria.
- El renderizador compila con `-Wall` sin avisos nuevos; `pn_names_test`, `memmap_test`, `host_suite_gate_test`
  y `resource_map` siguen verdes.

## Lo que se miró y no se tocó

`cv_rrect + cv_rrect` de medidor (5 sitios: `ui_draw` 603/840, `ui_graph` 1083/5234, `gen` 2284): un ayudante
costaría ~35 B y devolvería ~65 B, es decir ~30 B netos y un corte más de CI para nada claro; queda anotado.
`cv_text + cv_text_r` (12 pares) no forma familia: la mitad cambia de `y` entre las dos llamadas y el fondo de
la segunda no siempre es el `cv_bg` de la primera. Los 55 pares de `cv_rect` con la misma x y ancho son reglas
en `y` distintas, no un idioma repetido.

## Estado

- Ramas y commits: `fx-339` en `01fd98ac`. Sin force-push, sin borrar nada, sin tocar el aparato.
- Pendiente (fase de publicación, no de este corte): versión, CHANGELOG, manifiestos, `.fwsc`, emulador y sitio.
