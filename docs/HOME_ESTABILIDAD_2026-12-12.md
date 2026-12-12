# HOME y resets: qué se encontró, qué se corrigió, qué falta (2026-12-12)

Pedido del dueño: HOME 1/5 con elementos encima de la gráfica, parpadeo celeste en las pantallas 3/5, 4/5 y 5/5
(Thermal), y reseteos inesperados. Prioridad estabilidad, sin funciones nuevas.

Estado del árbol al empezar: `main` en `b13fe5de` (v3.4.11), sin cambios locales, sin artefactos pendientes.

## 1. La pantalla de crash no podía dibujarse (causa raíz de los resets invisibles)

`firmware/src/main.c`, introducido en `098a3ee1` (v3.4.5):

```c
static void crl(char *b, uint32_t y) __attribute__((noinline));
static void crl(char *b, uint32_t y)
{
    crl(b, y);            /* el cuerpo que debía dibujar la línea */
}
```

El commit de v3.4.5 quería ahorrar 366 B en `core + unattributed` con una sola función para las catorce líneas
del reporte de crash. Lo que quedó en el cuerpo de `crl()` es una llamada a sí misma: no hay caso base. Las dos
páginas del reporte (`crash_page`) llaman `crl()` catorce veces, así que la primera línea del primer fault entra
en recursión hasta agotar la pila de la tarea que atiende la excepción. Consecuencias, todas observables:

- la pantalla de crash **nunca** se dibuja, y por lo tanto nunca dice `CAUSE`, `VEC`, `PC`, `STAGE`, `STK`;
- el fault termina en un segundo fault o en el watchdog y la unidad se reinicia;
- para el usuario eso es exactamente "un reseteo inesperado" sin motivo en pantalla.

Ningún gate lo vio: el compilador acepta la recursión (y este árbol compila con avisos apagados), el gate de
tamaño sólo pregunta si entra la imagen, y `tests/crash_title_test.py` prueba el título y no el dibujo.

Corrección: el cuerpo vuelve a ser la llamada que el commit de v3.4.5 quería compartir,
`draw_text_line(0, y, 240, &AF_S, b, UI_CRASH_INK, UI_CRASH_BG, 0)`.

Guarda nueva: `tests/no_self_call_test.py` recorre `firmware/src/*.c`, `firmware/src/*.h` y `firmware/hal/*.h`
buscando una función cuyo cuerpo entero sea una llamada a su propio nombre con sus propios parámetros en orden.
Corre en `host tests` (c-cpp.yml). Verificado en las dos direcciones: sobre el `main.c` de `b13fe5de` encuentra
`crl` en la línea 142; sobre este árbol pasa (116 ficheros, 0 hallazgos). Un envoltorio legítimo como el
`cv_text` centrado de `gfx.c` no coincide (sus argumentos no son los parámetros de la función).

Lo que esto **no** prueba: que existan faults. El reporte de crash que ahora se dibuja trae `CAUSE`, `PC`, `STAGE`
y el uso de pila, y es la evidencia que faltaba para encontrar el origen del próximo. Hasta que la unidad muestre
esa pantalla o el `crash` de la consola, no hay causa raíz del fault primario, y no se declara ninguna.

## 2. HOME 1/5: la fila de identidad estaba dentro de la bahía de la gráfica

`home_id(14, 5, 1)` en `graph_ecosys()` (`firmware/src/ui_being.c`) dibujaba un chip de 160 x 32 en (9, 2): el
rect de la bahía superior es `gw_draw_forge_bay(TSEL, 8, 2, 224, 61)`, así que el chip caía dentro de su
rectángulo, tapaba la parte alta de la cascada y de la curva de modulación, y la gráfica se dibujaba **a través**
del texto (`BPM 124` en la captura).

Nada de lo que decía era nuevo en esa pantalla: la cabecera ya lleva la pista (`1`) y el tempo (`124`), y el pie
lleva el motor (`ANALOG`) y el nombre del preset (`ACID`). Se quita el chip de HOME 1/5 y la fila sigue en HOME
2/5 (`graph_home_viz`), que tiene su banda propia y no tiene gráfica debajo.

Medido en el renderer host (clase: host x86, `tests/ui_render.c`, no la unidad):

- antes: `build/shots/AMBER_home.ppm`, el chip se superpone a la cascada y a la curva;
- después: la cascada y la curva se ven completas, de fila 26 a 62, sin texto encima;
- THERMAL también revisado en la misma toma.

## 3. El parpadeo celeste: por qué aparece y qué lo causaría de verdad

Lo que el código dice, y se puede comprobar leyendo `ui_homeviews.c` y `gfx.c`:

- las pantallas 3/5 (OVERVIEW), 4/5 (MIXER) y 5/5 (PERFORMANCE) dibujan su cuerpo de 240 x 176 en **tres
  ventanas** de panel: una tapa de 6 filas (20..26) y dos pasadas de 88 filas (26..114 y 114..202);
- el canvas es de 240 x 124 px (`CV_MAX`, `gfx.c:105`), así que 176 filas **no caben** en una sola ventana:
  la división no es un descuido, es el tamaño de RAM del compositor;
- cada ventana se envía por SPI cuando termina de dibujarse, y las filas que no cambiaron no se envían
  (tabla de hashes por fila de panel, `cv_blit`).

Con eso, un cambio de tema (`style_apply()` / `palette_set()`, que hace `gfx_forget()` y `ui.force = 1`) repinta
las tres ventanas en tres envíos seguidos. Entre el primero y el último, el panel muestra media pantalla con la
paleta nueva y media con la anterior. Si se viene de una piel fría (ICE/STEEL, celeste) hacia Thermal (fondo
negro), la mitad que todavía no se repintó es **literalmente una banda celeste**, y aparece primero en una zona y
después en la otra. Eso coincide con el reporte: "primero en la zona inferior y después en la superior, como si
la pantalla se actualizara por partes".

Lo que **no** se puede hacer sin romper otra regla: un cuerpo de 176 filas de una sola escritura necesita 84 KB de
buffer; el compositor tiene 59,5 KB y el presupuesto de `.data+.bss` es 96 KiB para todo. Cualquier "arreglo" que
no cambie eso mueve el problema, no lo quita.

Lo que sí queda identificado y medido para la próxima fase (es la corrección de raíz, no un parche):

1. **Repintar en una sola escritura cuando el tema cambia.** Antes de las tres ventanas, un `lcd_fill` del cuerpo
   entero en el `T_BG` nuevo: la transición pasa a ser "fondo nuevo" en vez de "paleta vieja", sin banda de otro
   color. Cuesta una escritura por cambio de piel (no por frame) y no toca ningún dibujo.
2. **Bajar el cuerpo de esas tres pantallas a ≤124 filas** para que quepa en una ventana. Es un cambio de
   distribución de tres pantallas y cambia píxeles: va con su propio sello de baseline y su propia fase.

Ninguna de las dos está hecha en este commit. No se declara el parpadeo corregido.

## 4. Pruebas ejecutadas y no ejecutadas

Ejecutadas (clase host x86 / análisis de fuente):

- `tests/no_self_call_test.py`: 116 ficheros, 0 hallazgos; y contra el `main.c` de `b13fe5de`: 1 hallazgo (`crl`).
- renderer host: `--shot` de HOME 1/5 en AMBER y THERMAL, antes y después; revisadas a ojo, no sólo comparadas.
- barrido completo del renderer: 230 pantallas x 27 paletas, lint y alineación (resultado en el commit).

No ejecutadas, y por qué:

- **unidad física**: nunca se escribe ni se prueba en el FM-1 del dueño. Que la pantalla de crash se dibuje en la
  unidad es una afirmación que sólo la unidad puede dar.
- **build AC791N local**: no hay toolchain pi32v2 en este host; el tamaño y el enlazado los da `target build` en CI.
- **reproducción de resets**: no hay registro de un reset del equipo en el árbol; el reporte de crash corregido es
  lo que permitirá capturarlo.
