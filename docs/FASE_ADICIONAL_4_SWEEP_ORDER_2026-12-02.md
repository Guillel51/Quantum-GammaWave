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

Además, `ui_being_reset()` (nuevo, `ui_being.c`) devuelve el sistema a su reposo — `pl_ex`, `pl_flash`, `pl_poke_t`,
la banda (`gal_t`), la estrella y su anillo, y el estanque de chispas cuando `UI_NO_DRIFT=0` — porque en el aparato
el sistema es una cosa continua y en un barrido cada pantalla tiene que empezar donde arranca el aparato.

## Los cambios

- `tests/ui_render.c` `setup()`: `fm1_ms = 3 600 000` (una hora), `host_ticks = 3 600 000 000` (µs), `ui.frame =
  10 000 000` — los mismos para cada pantalla, y **por delante** de cualquier marca que la corrida haya dejado, para
  que un decaimiento con marca de tiempo lea «hace mucho» y no se desborde. Además `fx_preset_flush()` (los
  registros de los buses y `fx_vu`), `ui_fx_meter_reset()` y `ui_being_reset()`.
- `firmware/src/ui_graph.c`: `vu/hold/hold_t/meter_trk` suben a ámbito de fichero (`fxm_*`) y `ui_fx_meter_reset()`
  los devuelve a nada, que es el estado con el que el aparato enciende. La balística sigue igual: lo que cambia es
  que ahora hay una forma de volver al principio.
- `firmware/src/ui_being.c`: `ui_being_reset()`.
- `firmware/src/ui_layer.c`: la habitación se siembra con `ux.bg` (el color de la paleta y del STYLE) en vez de con
  el contador `ux.gen`. La intención se conserva — dos capas abren en dibujos distintos, y el campo cambia con el
  tema — sin que el número de veces que se aplicó una paleta sea un dato del dibujo.
- `firmware/src/core.h`: los dos prototipos nuevos.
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

## El enganche del enlazador (y por qué RAMTEXT subió)

Los tres resets por pantalla crecieron el código XIP 512 B, y `tools/build.py` exige que desde el código en RAM se
llegue **8 192 B** más allá del final del código XIP (la ventana de llamada). Quedó en 8 124 B: en rojo. RAMTEXT sube
512 B y la longitud baja lo mismo, así que la banda de guarda de `0x01C76800` no se mueve. Ese movimiento dejó al
descubierto el enganche siguiente: el rabo `.ramdata` del mismo ventana, que se pasaba **280 B**. Se sacó de allí
`hc_tab` (1 560 B, `gfx.c`): es una cache de LUT que se reconstruye cuando cambia la fuente y que sólo lee el bucle
principal, nunca el ISR, y estaba en el rabo de RAMTEXT cuando el ventana apretada era el de 96 KiB. Ahora el
apretado es RAMTEXT: la tabla paga sus 1 560 B en el ventana de RAM (que tiene 7 232 B libres) y el rabo recibe los
suyos. Medido (AC791N, imagen de v2.42.5): imagen **582 340 B** de 584 306, `.data+.bss` **91 072 B** de 98 304,
XIP 464 068 B de código + 113 480 B de constantes, RAM code 3 940 B, paquete **610 946 B** (FM-1_965).
