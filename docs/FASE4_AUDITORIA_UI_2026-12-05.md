# Fase 4 — auditoría de la interfaz (2026-12-05)

Este documento es el paso 1 del pedido de la Fase 4: **verificar el inventario real antes de rediseñar**. Todo lo
que sigue salió de correr el arnés que ya existe, no de leer el pedido. Las cifras son del árbol en `v3.2.0`
(`df519e05` + el paquete publicado) en host x86-64; nada está probado en la FM-1 física.

## 1. Qué se corrió

```
clang -O1 -w -DFELUCCA_VERSION='"v3.2.0"' -Ibuild/gen -Ifirmware/src -Itests \
      -o build/ui_local/ui_render.exe tests/ui_render.c -lm
./build/ui_local/ui_render.exe build/ui_new        # capturas + lint + alineación + auditoría de texto
python3 tests/ui_render.py build/ui_new            # PPM -> PNG por paleta y hoja de contactos
```

Salida de esta corrida: **6126 capturas PPM**, `build/ui_new/<PALETA>/<pantalla>.png` (240×240), una
`sheet_<PALETA>.png` por paleta, **0 hallazgos del lint**, **0 hallazgos de alineación** y **0 avisos de tinta
sobre su propio color**. El arnés sale con código 1 si algo de eso aparece, así que el verde de esta corrida es una
aserción, no una impresión.

## 2. Inventario real

| Qué | Pedido | En el árbol | Dónde |
|---|---|---|---|
| Paletas | 22 | **22** | `firmware/src/ui_palettes.h` (`UI_PALETTES`, `NPALETTES`) |
| Pantallas capturadas | 191 | **219** | `S_NAME[]` en `tests/ui_render.c` |
| Páginas de menú | — | **92** | `PAGES[]` en `firmware/src/params.c` |
| Pistas | 6 | **5** | `core.h`: `NPART 5`, `NTRK NPART` («FASE 1: was 6») |
| Resolución | 240×240 | **240×240** | `CTL`/`CTH` |

Dos discrepancias con el pedido que conviene fijar antes de tocar nada:

- **No hay seis pistas.** El instrumento tiene cinco desde la Fase 1, y `NTRK == NPART`, así que el «1..5» de la
  interfaz, los formatos y el protocolo son el mismo número. La tarea 9 («revisar la interfaz de seis pistas») es
  hoy la interfaz de **cinco**; no hay una sexta que mejorar salvo que se decida devolverla, y eso es un cambio de
  firmware, no de dibujo.
- **191 no es el número de pantallas.** El arnés dibuja 219 escenas distintas; 92 son páginas de menú y el resto son
  variantes de estado (HOME idle, mensajes, cabeceras de transporte, capas rápidas, FM6 por algoritmo, presets,
  etc.). El pedido pudo contar sólo las páginas.

## 3. Cobertura de paletas: el hueco real que había

El lint y la comprobación de alineación **ya corrían sobre las 22 paletas en cada corrida** (el lazo de
`ui_render.c` recorre `NPALETTES`). Lo que faltaba era la **imagen en disco**: `SHOW[]` sólo volcaba nueve
(`GREY MONO GREEN PAPER NIGHT THERMAL GAMMA WRAITH QUANTUM`), de modo que trece paletas —`AMBER ICE VIOLET ROSE
HI-CON SOLARIS CYBERPUNK NORDIC NEBULA PLASMA ORGANIC MINIMAL RETRO`— no tenían nada que mirar, y cualquier
comparación visual entre paletas terminaba en las nueve de siempre. Eso hacía imposible la prueba obligatoria
«todas las paletas» en su mitad visual.

**Corregido en esta corrida:** `SHOW[]` es ahora la tabla de paletas completa. De 3279 capturas (9 paletas) a
**6126** (22 paletas × 219 pantallas, más las pasadas LINE y LARGE). Es un cambio de prueba: no toca firmware, así
que no sube `FELUCCA_VERSION`.

## 4. Contraste y legibilidad en 240×240

Método: cada color de la tabla es RGB565; se expande a 8 bits (31/63/31 → 255) y se aplica la fórmula de
luminancia relativa de WCAG 2.x. «Texto/bg» es el par que se ve en el 90 % de la pantalla; «texto/superficie» es
el peor de los dos, el de las cajas y las filas.

| Paleta | texto/bg | texto/sup. |
|---|---|---|
| GREY | 12.33:1 | 10.03:1 |
| NIGHT | 14.17:1 | 12.50:1 |
| PAPER | 14.74:1 | 13.28:1 |
| VIOLET | 16.67:1 | 14.09:1 |
| MINIMAL | 16.82:1 | 14.91:1 |
| ICE | 16.86:1 | 14.04:1 |
| … (resto) | 17–21:1 | 14–21:1 |

**La peor paleta de las 22 está en 10.03:1 en su peor par**, muy por encima del 7:1 de AAA y del 4.5:1 de AA. No
hay una paleta con un problema de contraste de color: si el dueño reporta «no leo esto», es densidad, tamaño de
glifo o solapamiento, no el par de colores. Eso cambia el trabajo: no hay que retocar la tabla de paletas, hay que
medir las pantallas concretas.

## 5. Lo que el pedido da por faltante y el código ya tiene

Revisando `ui_homeviews.c` y el resto de la capa de dibujo, buena parte de las tareas 2, 3, 8 y 9 ya están hechas
y medidas, con el número de versión en el comentario:

- **Mixer (tarea 9)**: `hv_mix()` dibuja una fila por pista con el motor que corre (tres letras), medidor
  segmentado con tapa de pico en la posición real (`trk[].peak`), regla de pan centrada en C, pastilla `MUTE`,
  voces en curso, fader en las mismas celdas, raíl de 2 px en la pista seleccionada, filete entre filas, y la banda
  de MASTER con L/R, LEVEL y sus porcentajes alineados a la derecha. Es un escritorio, no una lista.
- **Jerarquía y fondos (tarea 2)**: `hv_grad()`/`hv_air()` dan el degradado y el aire por vista; `ux_mix()` mezcla
  tonos para las ranuras de los medidores y los filetes.
- **Parpadeo y elementos que desaparecen (tarea 4)**: el comentario de `ui_homeviews.c` sobre la línea de carga
  documenta el caso concreto (la línea de carga se redibujaba hasta sesenta veces por segundo en OVERVIEW, MIXER y
  PERFORMANCE) y cómo quedó resuelto.
- **Presets (tarea 8)**: la tarjeta de preset es la del gráfico, y la pasada LARGE la excluye a propósito
  (`ui_render.c:3760`), lo que dice que el caso ya se pensó.
- **Filtros, envolventes, osciloscopio (tarea 5)**: `ui_graph.c`, `graph_fm6` y `ui_dx.c` tienen sus propias
  comprobaciones dentro del arnés (cajas de operador sin solapar ni tocar, rutas y bucles fuera de las cajas,
  todo dentro del panel).

## 6. Lo que no se midió en esta corrida

- **Costo de renderizado**: `tests/frame_bench.c` incluye `build/capture/ui_render_nomain.c` (lo genera
  `tests/run_tests.sh:423`) y **no enlaza en mingw**: `undefined symbol: clock_gettime64`. El número de coste de
  dibujo por pantalla queda pendiente hasta correrlo en Linux/CI o añadir el shim de reloj al host.
- **Emulador y Web Studio**: no se navegó esta corrida. La navegación completa en ambos sigue siendo una prueba
  obligatoria abierta.
- **Hardware FM-1**: nada. Todo lo de arriba es host x86-64 sobre el mismo `draw()` que usa el panel.

## 7. Propuesta de orden para el resto de la fase

Lo que sigue está ordenado por lo que **puede verificarse**, no por lo que suena más grande:

1. **Costo de renderizado** (`frame_bench` en Linux/CI): sin ese número no se puede prometer que una animación
   nueva «no interfiere con el audio» (tarea 6). Es el primero porque es el único que hoy no tiene medición.
2. **Revisión visual de las 13 paletas nuevas** ya capturadas, pantalla por pantalla, anotando lo que el lint no
   ve (densidad, jerarquía, pesos). El lint cubre solapamiento, texto cortado, alineación y tinta sobre su color;
   no cubre «esto se lee mal aunque esté bien medido».
3. **Cambios de dibujo concretos** que salgan de (2), cada uno con su captura antes/después y su comparación de
   píxeles (`an_shot`/`an_diff` ya existen en `ui_render.c` para eso).
4. **Sitio web (tarea 10)**: es independiente del firmware y puede ir en paralelo; hoy el portal, el instalador y el
   editor ya se generan desde `make_release.py` con la misma versión, así que el trabajo es de contenido y de
   imágenes, no de coherencia.
5. **Release de cierre**: sólo cuando haya cambios de firmware; entonces sí hay bump, `make_release.py --sync/--check`,
   `coherence_check.py`, CHANGELOG y tag.

Nada de esto se hizo todavía: este mensaje entregó la auditoría y la cobertura de capturas, y dejó el rediseño
para los siguientes, con la lista de arriba como orden de trabajo.
