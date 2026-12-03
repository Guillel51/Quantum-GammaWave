# FASE 1/3 (2026-12-03) — El empaquetado de `param_desc_t` y la tercera pantalla de DELAY

Versión `v2.42.23`. Evidencia: **build AC791N** (imagen y mapa), **host x86** para el render, y el informe de
`tests/target_budget.py`. Ninguna medida es de una unidad FM-1.

## 1. Empaquetar los campos numéricos: medido, no daba bytes

La petición era pasar los campos numéricos de `param_desc_t` (y las tablas de DSTYLE) a `int8` y desempaquetarlos
en `param_desc_of()`. Ya estaban así: la FASE 1/10 dejó el descriptor en **16 B** con `fmt`, `min`, `max` y `def` de
un byte cada uno, y un barrido de todas las inicializaciones da `min` −99..40, `max` 0..240, `def` 0..127: los
cuatro campos caben y caben hoy. No hay nada que empaquetar ahí.

Lo único que quedaba por delante era el puntero `unit` (4 B por entrada). Se intentó quitarlo: **el compilador
rechaza las inicializaciones** que sí lo usan —`eng_analog.c:550` y siguientes llevan unidades de verdad— y además
`editor.c` lo serializa en el protocolo del editor y `params.c`/`ui_homeviews.c` lo concatenan al valor. Quitarlo
habría cambiado texto en pantalla y el flujo del editor, así que **se revirtió**: 0 B, y el intento queda aquí
documentado con su motivo.

Con dos punteros (`label`, `names`) y cuatro bytes numéricos el mínimo real es 12 B, y `unit` no cabe en esos 4
bytes sin perder unidades que el firmware usa. **Empaquetado: 0 B recuperados.** No se tocó ningún umbral.

## 2. Con ese margen: la tercera pantalla de DELAY

La imagen quedaba con **2 878 B** libres (suelo 2 048) y la fase pedía empezar por la tercera página de DELAY.
Se implementó **ECHO FIELD** (`graph_echo`, `ui_graph.c`), la gráfica que faltaba en la página `DLY 3` (era
`GR_NONE`): cada repetición del eco es una cabeza sobre la línea de suelo, su altura es el nivel que ese eco
todavía tiene (FEEDBACK: más cola llega más lejos, y cada eco más bajo), PING-PONG alterna el lado, WIDE separa el
soporte de cada cabeza y SPRAY la desplaza con el mismo desorden del grain delay. Todo se lee de `song.g`; nada
anima por sí solo, así que la página no se repinta quieta.

![DLY 3 · ECHO FIELD](img/fase13_echo_field.png)

## 3. Antes / después (build AC791N, este árbol)

| | antes (v2.42.22) | después (v2.42.23) | delta |
|---|---|---|---|
| Imagen en el slot | 581 428 | **581 972** | +544 |
| Libre en el slot | 2 878 | **2 334** | −544 |
| XIP código | 465 784 | 466 328 | +544 |
| XIP constantes | 110 852 | 110 852 | 0 |
| Alcance de llamadas | 8 744 | 8 200 | −544 |
| RAM `.data+.bss` | 94 004 | 94 048 | +44 |
| POOL libre | 10 016 | 10 016 | 0 |

Las cifras son las que imprime el build de `v2.42.23` en este árbol (AC791N). El primer enlace costaba 628 B de
código y dejaba el alcance en 8 116; el recorte de la copia del carril derecho y de una normalización sobrante
dejó la página en 544 B y el alcance otra vez por encima del suelo.

**Coste real de la página: 544 B de código** (más 44 B de RAM por el testigo nuevo). El alcance bajó a
**8 200 B**, ocho bytes por encima del suelo: la próxima pantalla tiene que empezar liberando código, no añadiendo.

## 4. Pruebas

- `ui_render`: **218 pantallas × 22 paletas**, 0 hallazgos de lint, 264 textos libres elididos (3 distintos), 0
  tintas sobre su propio color, 8 píxeles GREY/MONO fuera de gris (los mismos de siempre); alineación
  **4 262 471 medidas, 0 fuera**.
- Base de píxeles regrabada: entra el fotograma nuevo `dly3` y cambian los de ABOUT por la versión; `0 gone`.
- `tests/resources_test.py` 13/13; `make_release --check`, `coherence_check`, `site_check` y `check_fmhub` en
  verde antes de publicar.
