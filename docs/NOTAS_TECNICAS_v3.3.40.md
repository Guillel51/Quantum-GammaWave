# Notas técnicas de v3.3.40

Este archivo guarda lo que no va en el CHANGELOG: símbolos, bytes, medidas y las pruebas que se corrieron.
El CHANGELOG habla de lo que cambia al usar el FM-1; acá queda el registro de ingeniería.

## Lo asentado al preparar el release

## v3.3.40 — temas más oscuros, el arranque sin pop y la tipografía con volumen

Tres etapas que estaban sin publicar desde v3.3.39, con lo que se midió en cada una.

**Temas.** `DARK_BG`/`DARK_SURF` bajan de 26/20 a **24/6** en `tools/gen_ui_palettes.py`: el fondo y la
superficie se separan de la tinta y las tarjetas dejan de flotar. Entra **ECLIPSE** (índice 26) y se retiran
SAKURA y PLASMA (los nombres viejos siguen leyéndose por `RETIRED`, así que ningún preset se rompe). Quedan 22
paletas vivas y 0 fallos de contraste en el generador.

**El arranque.** El logo del splash lleva letras con volumen (`gw_logo_3d`) y el salto analógico del arranque
está corregido en la lógica: `audio_init()` ya no pone `boot_armed = 1`, que anulaba el hold de `main.c` y
arrancaba el convertidor a ganancia plena. Sin demoras ni mutes nuevos. **No está medido en un altavoz**: en el
host el arranque es silencioso, en el panel real falta la prueba.

**La tipografía 3D, en todas las pantallas.** El relieve vive en un solo punto de paso (`cv_text_flags` en
`gfx.c`), así que no hay cientos de llamadas que cambiar:

- **sombra** (la misma palabra un paso abajo y a la derecha, 22 % hacia su propio color) en las caras M (15 px)
  y L (28 px): valores, nombres de motor y títulos;
- **cresta** (una fila de luz encima, 45 % hacia el color de texto de la paleta) sólo en la cara L;
- la cara S (12 px) queda **plana**: es la mitad de la jerarquía que retrocede, y es lo que deja el coste bajo;
- el nombre de página del pie gana una regla encendida de su propio ancho, y la tarjeta cuyo knob gira enciende
  su filo superior mientras el valor se mueve.

**ETAPA 1 XIP: armar un texto, una sola vez.** Cada cadena que crece por partes se escribia a mano
`str_cpy(b + str_len(b), s, sz - str_len(b))`: una longitud, una suma y una resta en cada lugar, **96 veces**
repartidas en 14 archivos. Ahora hay `str_cat(b, sz, s)` en `libc.c` y los 96 lugares son una llamada. La copia
con tope y el NUL final no cambian, y `scl_cat()` de `ui_scl.c` se retira porque era el mismo cuerpo con otro
nombre (sus 10 llamadas pasan tambien a `str_cat`). Verificado en host: el barrido completo escribe sus 7 505
cuadros **identicos** a `tests/ui_pixels.txt`, 0 hallazgos de lint y 0 desalineaciones en 4 446 526 medidas.
**En el ELF de AC791N** (`0598457e`): XIP de codigo **447 328 -> 446 240 B (-1 088 B)**, constantes 103 832 B
sin cambio, imagenes 551 616 -> **550 528 B**. RAM (.data+.bss) 88 104 B y POOL 9 984 B libres no se movieron:
el ahorro queda en XIP y no se traslado a otra region.

**La rampa de calor, armada donde nacen sus colores.** `heat_col()` de `ui_graph.c` arma sus siete paradas con seis
`ux_mix` sobre cinco colores de la paleta que no cambian dentro de un cuadro, y el visualizador de HOME le pide un
color **1 260 veces por cuadro**: 7 560 de las 9 872 mezclas del cuadro se iban en volver a armar los mismos siete
colores. Una cache con clave de cinco colores bajaba eso a 2 312 mezclas pero costaba unos 2 KB de XIP y el guard
de alcance del build AC791N la rechazo. La rampa ahora nace en `palette_set` (`gfx.c`, `ux.heat`), donde los cinco
colores reciben su valor final, y `heat_col()` solo la lee: seis mezclas por cambio de paleta, ningun byte de XIP
de mas y el gasto de mezclas del cuadro en el tope. Los 7 505 cuadros del barrido host y sus 32 cuadros de splash
se revisaron uno por uno (abajo, el splash cambia a proposito).

**El splash: degradado en la palabra y letras con cuerpo.** `QUANTUM` toma su tono letra por letra, del color de
tema de la paleta al blanco de texto (10 % a 64 %), asi la palabra se lee como un solo objeto iluminado de
izquierda a derecha; un primer corte uso la rampa de calor completa y su barrido amarillo-verde-cian hacia las
letras mas dificiles de leer, no mas faciles. La extrusión de `gw_logo_3d` pasa de dos pasos a tres, con un tono
propio por paso y dos filas de pie en sombra, y la cresta de arriba sube de 26 % a 30 %, asi el bloque tiene cara
iluminada y costado en vez de parecer una letra impresa con sombra. Solo se dibuja mientras el splash esta arriba.
Confirmado con el render: de los 7 505 cuadros, cambian **32** y todos son `*_splash` (27 paletas + las cinco
variantes LARGE/LINE/MONO); el resto queda identico. 0 hallazgos de lint y 0 desalineaciones en 4 446 526 medidas.

**Dos checks de la suite que estaban en rojo, y no eran del firmware.** El de SCL leia la fila 61 del ruler, que
el chip comparte con el aviso de mano vacia, asi que veia los glifos del aviso como si fueran la escala: ahora
muestrea la fila 65 (`tests/scl_test.c`) y el aviso queda donde estaba, sin mover un pixel. El de MACRO pulsaba
560 ms con `settings_hold` en 600 ms, que la barrida de MENU habia dejado asi: una capa que no llega a abrirse no
queda latcheada al soltar, y el check ahora sostiene 900 ms.

**Lo que se midio y no dio nada (queda como registro).** El linker de pi32v2 rechaza `--icf=all`, asi que se
conto lo que un ICF podria recuperar en el ELF de AC791N: **48 B** en cinco cuerpos de funcion identicos, **0 B**
de constantes identicas y **0** secuencias de 16 B compartidas entre funciones. Los pool de literales ocupaban
20 667 B, con solo 442 B repetidos. La mitad de las funciones ya cae en direccion par, asi que alinear funciones
a 1 B no ahorra nada. `-mllvm -enable-machine-outliner` (el ICF del compilador) **no existe en el clang de
pi32v2**: el job de pruebas host murio en `build: pi32v2/bin/clang failed` y se revirtio con ese numero.

**ADDTV: el simbolo que el link ya habia soltado.** `ad_gains()` seguia definida en `eng_additive.c` y ya nadie la
llamaba desde que la pagina usa `ad_motion()`: el link de AC791N la descartaba, asi que `engine_size` contaba 12
simbolos para ADDTV contra los 13 que declaraba la fuente. Se quita la definicion (0 B recuperados: el linker ya
la habia dejado fuera) y `tests/engine_size_test.py` compara ahora la fuente con `build/felucca.syms` y nombra el
simbolo perdido en vez de fallar a secas. `ADDTV 1672 B XIP / 214 B .bss / 12 symbolos` en el ELF de `f63dbafe`.

**La cache de rampas de texto, 40 ranuras y la curva en la clave.** Con 26 ranuras el barrido marcaba 3 hallazgos
(PRESETS 31, MIXER 34, FX 35 rampas rehechas por cuadro). Con 40 son 0. Y la clave no incluia la curva
(`ux.light`/bold): una pagina que cambia de curva entre dos textos del mismo par podia recibir la rampa de la
otra, y cual recibia dependia de si la ranura seguia en la cache; el cuadro `QUANTUM_EDIT_12_8` lo mostraba. La
clave lleva la curva y ese cuadro queda rebasado.

**Grabar un acorde: el primer release soltaba el TIE.** Levantar una tecla de un acorde sostenido deshacia el
TIE que el acorde acababa de escribir (el restore de "soltado temprano" corria con cada tecla, no con el grupo
cerrado): el acorde de dos teclas terminaba NOTE / REST / TIE. Ahora decide `rdq[].on`, la cuenta de pulsaciones
que siguen abajo.

**La capa REC, en su mapa de 3.3.39.** F3 limpia la toma, G3 limpia la automatizacion y A3 es CLICK; el test
seguia pulsando G3 para CLICK.

**El arranque, con el numero de version mas chico.** La linea de version del splash estaba en AF_M (15 px), la
misma altura que el rotulo; pasa a AF_S (12 px) y dos pixeles mas abajo, asi la regla mantiene su aire. La
tagline no cambia. `tests/ui_pixels.txt` se re-basa completo en este commit (venia de v3.3.39 y no se habia
re-basado con el relieve de la tipografia ni con la version), 7 505 cuadros.

**El emblema de DELAY, con la fase del repeat.** El emblema tomaba su fase de `ui.frame`, el contador de
cuadros, y por eso la caminata de ocho cuadros del badge cambiaba sólo el calor: dos cuadros caían en el mismo
color y `--fxicons` marcaba "el badge cambia 0..68 px". `fx_emblem_ph()` acepta la fase y la página DELAY le pasa
la del repeat que dibuja (`fx_dly_gen`/`fx_dly_frac`, cuatro pasos de fracción por muesca) más el reloj de audio;
un bus callado sigue quieto. Los ocho cuadros difieren (0..92 px), sin tocar el umbral y sin saturar el extremo
brillante.

Coste medido en el host (`--cost`, mejor de 30 cuadros, x86): HOME **818 a 821 µs (+0,4 %)**, OVERVIEW
**642 a 710 µs (+10,5 %)**, MIXER **678 a 687 µs (+1,3 %)**. El primer intento, con sombra y cresta en toda cara
de 15 px o más, costaba +22 % y +32 %: por eso la cresta es sólo de los títulos.

**El relieve es una sola copia.** `cv_text_flags` se inlineaba en cada sitio que dibuja texto, y las dos pasadas
viajaban dentro de cada uno. Ahora son una función fuera de línea y una llamada: el sitio que no dibuja una cara
M no lleva nada, y MIXER pasó de +13 % a +1,3 %.

**ARP.** La página tenía filas que repetían lo que ya dicen las tarjetas y el teclado se comía el espacio: se
retiraron los medidores GATE/SWING/PROB y la palabra ORDER, las filas IN/OUT bajaron, y los chips y el teclado
quedaron separados. El teclado sigue visible y operativo.

**Un dibujo duplicado, encontrado por el lint.** La página BARS dibujaba su etiqueta y su registro dos veces en
la misma función (resto de una edición): el lint lo leía como solape en las 24 paletas y cada cuadro pintaba dos
palabras dos veces. Ahora se dibujan una vez.

**El lint que mentía en Windows.** Las escenas que apilan dibujos a propósito (el barrido de alineación) mandan
sus hallazgos al dispositivo nulo, y en Windows `fopen("/dev/null")` devuelve NULL: los 108 hallazgos que el
código quería descartar se imprimían como defectos. Con el sumidero correcto (`NUL`) el barrido da **0 hallazgos
reales**: 4,4 millones de medidas, 0 textos a 1 px o más de su sitio.

**El presupuesto que cobraba a quien no debía.** `tools/budget.py` decidía el dueño de cada función con
`any(k in f for k in keys)`, y `"fx.c"` está dentro de `"gfx.c"`: los 9 956 B de `gfx.c` —el archivo que dibuja
todo el texto— se cobraban a la ventana `fx + slicer`, que fallaba su tope por 124 B **sin haber cambiado una
línea**. Ahora el nombre de un archivo se compara entero y sólo una familia (`eng_`, `ui`, `midi_`) es prefijo,
y una definición se reconoce porque su línea empieza por el tipo.

**Para la próxima versión.** `tools/release_next.py` sube `FELUCCA_VERSION`, escribe esta entrada desde un
archivo de notas y empuja `main`; `release_package.yml` construye el paquete con la toolchain pi32v2 en CI,
sincroniza el sitio, el instalador y el emulador, y `tag-and-publish.yml` etiqueta y publica. El plan completo
está en `docs/PUBLICACION_2026-12-09.md`.

