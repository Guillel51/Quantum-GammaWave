# FASE ADICIONAL 4 — el orden del barrido no es estado (v2.42.5)

Fecha: 2026-12-02. Cierra el encargo: «al añadir AUTO PAN al barrido se movieron 312 fotogramas que no tienen nada
que ver; que cada pantalla parta del mismo estado de animación y que la base de píxeles quede con sólo los cambios
de los siete iconos».

Clase de toda medida de este documento: **host x86** (`tests/ui_render.c` dibujando en su framebuffer de 240×240 y
`tests/ui_sweep_order_test.c`). Nada de esto se midió en la unidad FM-1, ni la unidad se tocó (AGENTS.md §3, §4).

## El encargo, y por qué no era el polvo

El barrido dibuja 217 pantallas × 22 paletas en un solo proceso. Lo que una pantalla dejaba detrás — un reloj, un
decaimiento con marca de tiempo, la memoria de un medidor, un contador usado como semilla — lo dibujaba la
siguiente. Por eso una pantalla nueva al final de la lista (AUTO PAN, `S_FX_APAN`) movió 312 fotogramas del polvo y
de los medidores de las paletas siguientes, y la base de píxeles grabó esa fase movida como si el dibujo hubiera
cambiado.

La causa no era una: eran cuatro, y cada una se encontró midiendo, no leyendo.

| Portador | Dónde | Qué hacía |
|---|---|---|
| El reloj | `tests/ui_render.c` `setup()` | `fm1_ms` y `host_ticks` llegaban a la pantalla con lo que había avanzado el barrido: el campo profundo (`gw_viz_world`, `fm1_ms * 7`), el vaivén y la luz del sistema (`ui_being.c`) cambiaban de fase con el número de pantallas anteriores. |
| El fotograma | idem, `ui.frame` | `ui_power_on()` lo pone a 0, así que el polvo (`gw_embers`, `hv_air`, `ui.frame / 8`) ya era por pantalla; pero un reloj reiniciado *atrás* deja las marcas de decaimiento de la pantalla anterior en el futuro y el `ui.frame - pl_poke_t[k]` se desborda: el `ui.frame` tiene que empezar **por delante** de todo lo que la corrida pudo dejar. |
| Los medidores | `firmware/src/ui_graph.c` | `vu[4] / hold[4] / hold_t[4]` eran estáticos de función sin vuelta atrás: la página FX comenzaba sus barras con los picos y las líneas de retención de la pantalla anterior. Medido: 72 px de una barra en `GAMMA_fx`. |
| La habitación de la capa | `firmware/src/ui_layer.c` | `ux_ambient(..., l * K + ux.gen, ...)`: `ux.gen` es un **contador** (lo sube `palette_set`), así que la misma capa, en la misma paleta, abría un fondo distinto según cuántas paletas se habían aplicado antes. Medido con un volcado de `.data+.bss`: 2 833 B distintos, de los que `ux` era el único símbolo del firmware implicado, y dentro de `ux`, el byte 44 (`gen`). |

El sistema de HOME (`pl_ex`, `pl_flash`, `pl_poke_t`, la banda, la estrella y su anillo) **no resultó portador**. Se
escribió un `ui_being_reset()` para devolverlo a su reposo y, medido, no movía **ni un fotograma**: con los relojes
reiniciados por delante de la corrida y con la habitación sembrada con `ux.bg`, el barrido ya daba 0 diferencias
antes y después (0 de 3 456 en el invariante, 3 465 idénticos en la base, 18/18 en la prueba de orden). Se retiró
en vez de dejarlo en el binario: el XIP vive en el suelo del slot y un reset que no cambia nada es código gastado.

## Los cambios

- `tests/ui_render.c` `setup()`: `fm1_ms = 3 600 000` (una hora), `host_ticks = 3 600 000 000` (µs), `ui.frame =
  10 000 000` — los mismos para cada pantalla, y **por delante** de cualquier marca que la corrida haya dejado, para
  que un decaimiento con marca de tiempo lea «hace mucho» y no se desborde. Además `fx_preset_flush()` (los
  registros de los buses, el chorus, el reverb y `fx_vu`; sin él se movían 172 fotogramas, porque `fx_vu` alimenta
  las chispas de la página FX).
- `firmware/src/ui_graph.c`: `vu/hold/hold_t/meter_trk` pasan a `fxm_*` de ámbito de fichero (siguen **estáticos**:
  con enlace externo el compilador los direcciona por literales y el código crece 80 B) y el arnés los reinicia en
  su power-on. `tests/ui_test.c` incluye `ui_graph.c`, así que es la misma unidad de traducción: no hace falta API
  nueva en el firmware.
- `firmware/src/ui_layer.c`: la habitación se siembra con `ux.bg` (el color de la paleta y del STYLE) en vez de con
  el contador `ux.gen`. La intención se conserva — dos capas abren en dibujos distintos, y el campo cambia con el
  tema — sin que el número de veces que se aplicó una paleta sea un dato del dibujo.
- `tests/ui_sweep_order_test.c` (nuevo, registrado en `tests/run_tests.sh`): el invariante, medido. Nueve pantallas
  (HOME, HOME MIX, VISUALIZER, FX, MIXER, ROLL tocando, una capa, EDIT PEEK, HEAD GLO TURN) en dos paletas (GREY y
  GAMMA): cada una se dibuja primero (referencia), después se dibuja AUTO PAN, después una capa sobre HOME y se
  avanza el reloj como lo harían las pantallas anteriores del barrido, y se vuelve a dibujar la pantalla. Todo
  píxel tiene que ser el de la referencia.

## Medidas

- **El invariante del barrido**: con la lista completa y con `S_FX_APAN` saltada, los 3 456 fotogramas comunes son
  idénticos (`0` distintos, 9 fotogramas son los de AUTO PAN). Antes de este cambio: 312 movidos.
- **Sin el reinicio** (`setup()` con el bloque quitado, misma compilación): `tests/ui_sweep_order_test.c` falla en 5
  de sus 18 casos — `home` 100 px, `home_viz` 98 px, y los otros tres de la primera paleta — y sale con 1. Con el
  reinicio: 18/18 en 0 px, sale con 0. El test es rojo sin el arreglo, verde con él.
- **El barrido mismo**: `0` hallazgos de lint, `0` tintas sobre su propio color, `0` píxeles GREY/MONO fuera de
  gris/neutro, alineación `0` fuera por 1 px o más en 4 261 339 medidas de 73 sitios (host).
- **La base de píxeles** se regrabó entera (3 465 fotogramas). Esto es la consecuencia inevitable y hay que decirla
  sin adornos: la base anterior **no era reproducible** — sus 3 465 fotogramas llevaban la fase acumulada de la
  corrida, y los 312 que se movieron al añadir AUTO PAN eran sólo la parte visible de eso. Con el reinicio por
  pantalla, la fase es una constante del arnés y un fotograma depende de la pantalla y la paleta y de nada más. Qué
  parte de esos 3 465 es dibujo y qué parte fase está medido en la viñeta siguiente, y la respuesta es que no se
  pueden separar con una medida de píxeles: la base nueva no es «los iconos», es la fase fija más los iconos.
- **Sólo los iconos: lo que el encargo pedía y lo que la base puede dar.** Se intentó aislarlo devolviendo el
  generador de los siete iconos a su versión anterior (`git checkout 4e415d7b -- tools/gen_aa_icons.py`,
  `tools/build.generate()`): **no compila**, porque los iconos no viven en un asset sino en el código que los pide
  (`icons.c`, `ui_graph.c`, `ui_layer.c`, `ui_render.c`), así que ese árbol no se puede dibujar sin ellos. No hay,
  por tanto, una medida de píxeles que separe «los iconos» de «la fase» en la base. Lo que sí se midió: de los
  3 465 fotogramas regrabados, 45 son los de la versión (splash y ABOUT, que llevan `FELUCCA_VERSION`) y 72 los de
  las páginas que dibujan los siete iconos; el resto es la fase acumulada que la base tenía grabada. La segunda
  mitad del encargo —«la base con sólo los cambios de los siete iconos»— **no se puede cumplir a la vez que la
  primera**: la base anterior guardaba la acumulación de la corrida, y hacerla reproducible mueve todos los
  fotogramas que la llevaban. Lo que la base gana es que un fotograma ya depende de la pantalla y la paleta y de
  nada más, que es lo que impide que la próxima pantalla mueva 312.

## Lo que no se hizo y lo que falta

- La unidad FM-1 no se tocó ni se midió: todo lo de arriba es host x86.
- `fm1_timer5_irq` sigue por encima de su presupuesto (hallazgo de la fase anterior, preexistente).
- El render a `-O1` y a `-O2` con DSP entero sigue dando píxeles distintos (UB anotada en la fase anterior, sin
  corregir): no se toca aquí.

## El enlazador no se toca (y lo que costó llegar ahí)

La primera versión del arreglo eran **tres resets en firmware** (reloj, medidores y sistema de HOME). Creció el XIP
512 B, la ventana de llamada cayó a 8 124 B de los 8 192 que exige `tools/build.py`, y se pagó subiendo RAMTEXT
y sacando `hc_tab` del rabo `.ramdata`. Después se midió pieza por pieza y sobraba casi todo: el reset de HOME no
movía un fotograma (retirado), el de los medidores puede vivir en el power-on del arnés (misma unidad de
traducción, sin API) y los `fxm_*` se quedan estáticos. El arreglo final cuesta **16 B** de XIP:

| Medida (clase: build AC791N, pi32v2 clang + ld) | Valor |
|---|---|
| Imagen | **582 244 B** de 584 306 (2 062 B libres en el slot, suelo 2 048) |
| `.data+.bss` | **89 524 B** de 98 304 (8 780 libres) |
| XIP | 463 972 B de código + 113 480 B de constantes |
| Código en RAM | 3 940 B de 12 896; las llamadas alcanzan **8 220 B** de los 8 192 exigidos |
| `RAMTEXT` / `hc_tab` | **sin cambios** respecto a v2.42.4 (`0x01C735A0`/`0x3260`, `hc_tab` en `.ramdata`) |
| Paquete | 610 946 B, identidad **FM-1_965** |

La lección queda escrita porque se va a repetir: con el slot a 2 062 B del borde, cada reset se paga; el que no
mueve un píxel no se queda, y el que sí mueve píxeles se implementa en el arnés cuando el arnés incluye el fichero.
