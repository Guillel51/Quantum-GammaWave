# FASE 3 — auditoría, la barra naranja de HOME 2 y el estado de la entrega (2026-12-24)

Clases: `[HOST]` (render del firmware real y pruebas compiladas en este equipo, clang 23), `[CI]` (enlace AC791N).
**No hubo unidad FM-1**: nada de lo que sigue dice nada sobre el pop físico ni sobre los FPS de la unidad.

## 1. La barra naranja sobre "SPECTRUM" (arreglado, con captura)

**Causa raíz.** En el pie de la segunda pantalla de HOME (`graph_*` del visualizador, `ui_graph.c`) convivían tres
cosas en 216 px: la píldora `[HOME] EXIT` en 12..84, **cuatro arcos de encoder desde x 94 a 162 en la fila 188**, y
el subtítulo `"SPECTRUM / WAVEFORM"` alineado a la derecha en 228 en la fila 183. Con AF_S (7 px por carácter) ese
texto de 18 caracteres empieza cerca de x 102: **los tres últimos arcos se dibujaban encima de las palabras**. En
OXIDE el arco y la píldora son el naranja del tema, que es la barra que el propietario fotografió.

**Corrección.** El subtítulo pasa a la fila 140, el espacio vacío entre el pie del osciloscopio (135) y el campo
del espectro (153), que es justamente lo que el texto nombra. Mismo texto, mismo margen derecho, nada más se mueve.

**Prueba.** `C:/tmp/vis3_cmp.png`: antes (izquierda) el arco naranja cruza "SPECTRUM / WAVEFORM"; después
(derecha) el texto está en su fila, sobre el campo, y el pie queda para la píldora y los encoders. Barrido completo
con el cambio: **232 pantallas × 27 paletas, 0 hallazgos**, 4 503 911 medidas de alineación, **0 fuera por 1 px**.

**Por qué el lint no lo vio antes.** El lint mide celdas de texto, iconos y teclas contra otras celdas. Un
rectángulo o un arco dibujado **después** del texto no es una celda: nada lo declara. Es un hueco conocido del
comprobador, y la captura es el único testigo. Queda como pendiente convertirlo en regla (una tinta pintada sobre
la caja de un texto ya escrito).

## 2. Reinicios sin pantalla (ya commiteado antes en esta sesión)

`CR_RST_STOP` + `cr_stopped()`: los reinicios por alimentación (`VDDIO`, `VCM`, `1V2`) ahora escriben registro y el
arranque siguiente **muestra la pantalla roja**, con la fila `CAUSE` nombrando el reinicio real. Antes solo el
watchdog lo hacía. Ver `docs/REINICIO_SIN_PANTALLA_2026-12-24.md`.

## 3. Pop de audio al encender: lo que el código ya hace, y lo que no se puede afirmar

El arranque **ya** implementa la secuencia segura que pide la fase: la salida queda en silencio digital exacto
(ganancia 0) hasta que `audio_fade_in()` arma la rampa, y el DAC entra con un desvanecimiento de `BOOT_FADE`
(~27 ms) aplicado a la ganancia que el master ya rampaba por bloque (`audio.c`). No hay pop conocido en el arranque
por software, ni un retardo arbitrario: no se agregó nada y no se bajó ningún volumen.

**No se puede afirmar que el pop físico desapareció**: eso necesita una prueba auditiva en una FM-1 real, y no la
hay. Si el pop que el propietario oye ocurre antes de que el firmware arranque (etapa analógica, amplificador), no
está en este repositorio y este cambio no lo toca.

## 4. Release: bloqueada por 1 362 B de XIP

`region 'XIP' overflowed by 1362 bytes` sigue en pie. En esta sesión se probaron los dos ahorros grandes que no
quitan funciones y **los dos rompen el texto**, medido con captura:

| palanca | ahorro | resultado |
|---|---:|---|
| cara S de 4 fases a 2 | 6 096 B | texto ilegible |
| cara M de 2 fases a 1 | 4 299 B | valores ilegibles |

La causa es la misma en los dos casos: el reparto de fases está cableado a la tabla empaquetada y a las máscaras de
`cv_text`, que asumen cuatro fases para S y dos para M. Bajar el número en el generador no es una palanca: es una
reescritura del renderizador de texto. Las dos se revirtieron con su captura y el `.h` regenerado.

Por eso **no hay release**: sin enlace no hay paquete. Y no se mueve ningún tope para que un rojo desaparezca.
