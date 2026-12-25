# FASE 6/10 — la UI del FM-1 vista en la pantalla, no en el código

Fecha: 2026-12-25. Estado: v3.5.68 en `main` (`09af8909` en el build dirigido).

## 1. Cómo se miró

La UI no se juzga leyendo `ui_graph.c`: se dibuja y se mira. El barrido trae la herramienta:

```
clang -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o ui_render tests/ui_render.c -lm
ui_render --shot OUT AMBER home        # una pantalla, una paleta, el frame que el sweep mide
```

`--shot` escribe el frame real (240×240, el mismo `draw()` del barrido), así que lo que se ve es lo que mide el
baseline de píxeles. Se miraron así `home`, `mixer`, `fx`, `system`, `crash` y `crash_hang`, ampliados 2× y 6×.

Clase de evidencia: **HOST, x86-64, sobre las fuentes reales**. El panel de la FM-1 no se tocó.

## 2. El defecto que se encontró y se cerró

**La pantalla de crash no tenía margen.** Las dos páginas rojas dibujaban cada fila en `x = 0` con 240 px de
ancho, así que la primera letra de cada línea —la C de CAUSE, la V de VEC, la P de PC— caía sobre la **primera
columna de píxeles del panel**, contra el bisel, mientras el título de esa misma página se centraba en el ancho
completo. En una foto se lee peor, y la pantalla de crash es precisamente la que se fotografía para mandar el
reporte.

Ahora las filas van a `CR_MX = 5` con `CR_MW = 232` de ancho, y el título se centra en esa misma caja. Son las
mismas filas, las mismas palabras y las mismas cifras; **cuesta dos constantes y ningún byte de código**.

Prueba que lo sujeta (`tests/crash_stability_test.py`): el escritor de filas tiene que quedarse dentro de 240. Una
 fila más ancha que el panel falla el test. Corrido en host: `crash stability: ok`.

**Corrección del 2026-12-25, al final de la fase 8: el margen no entra y se revirtió.** El `target build` del árbol
 que lo llevaba lo midió: `graph (the pages)` 117 010 de 117 000 y `ui (the rest)` 132 804 de 132 800, los dos por
 encima del tope. Dos inmediatos distintos costaron 26 B en dos módulos que estaban a 2 y a 10 del límite — el
 generador de código gasta esos bytes en otro sitio del módulo. Las filas volvieron a dibujarse como antes (commit
 `799a76ad`) y el margen espera al reparto de módulos que se nombra en `docs/FASE8_AUDITORIA_RECUPERACION_2026-12-25.md`.
 La lección queda escrita: "cuesta dos constantes y ningún byte" era una suposición, y el ELF la desmintió.

## 3. Lo que se miró y no es un defecto

- **Batería.** Cuatro estados con cuatro formas (vacía, celdas, punta llena, rayo) y el rayo significa *host USB
  conectado*, no "cargando": el árbol no lee ninguna señal de carga del hardware (`ui_draw.c`, v3.4.14). Es
  correcto y está documentado; inventar un estado de carga sería afirmar algo que el hardware no dice.
- **Tarjetas de perilla, cabecera, MIXER, FX.** Los valores, las perillas y las barras caen en su caja; el barrido
  de alineación no marca hallazgos nuevos.

## 4. El muro real de esta fase: no hay bytes para la UI

Medido en el build dirigido de `09af8909`:

| módulo | usado / tope | libre |
|---|---|---|
| `ui (the rest)` | 132 790 / 132 800 | **10 B** |
| `graph (the pages)` | 116 998 / 117 000 | **2 B** |
| `core + unattributed` | 60 378 / 60 400 | 22 B |

Con diez bytes y dos bytes no entra una mejora visual nueva: entra sólo lo que **no agrega código**. Eso es lo que
se hizo (dos constantes). Cualquier cosa que sume —un gráfico, una capa, una animación— necesita primero liberar
bytes del mismo módulo, y liberarlos es trabajo de una fase propia con medición por función
(`tools/attr_core.py`: 116 funciones sin dueño, 17 302 B, son atribución del mapa de módulos, no código muerto).

## 5. Pendientes nombrados

1. **Margen derecho y meta del mismo cuadro en las otras páginas de diagnóstico** (page 2 del crash, la traza): hoy
   comparten `crl`, así que ya van con margen; falta comprobarlas en foto.
2. **Alinear los valores del crash en una columna.** Las etiquetas miden 3, 4 y 5 caracteres (`ID `, `PC   `,
   `RETS `), así que los valores quedan escalonados. Se midió el costo de alinear con etiquetas de ancho fijo:
   **+7 B** de `.rodata` contra 2 B libres. No entra; queda como lo primero a pagar cuando el módulo tenga margen.
3. **El baseline de píxeles** de este cambio lo tiene que rebasar el runner: el frame `crash` se movió 5 px a la
   derecha. `tools/ship.py` lo hace por diseño (dispatch, espera, toma `ui_pixels.txt` del artefacto y lo empuja).
   Actualizarlo desde este host escribe un archivo que CI falla.
