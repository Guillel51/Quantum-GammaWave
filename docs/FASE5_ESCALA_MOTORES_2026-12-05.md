# Fase 5 — cómo escala el coste de cada motor con las pistas (2026-12-05)

Medición pedida por la Fase 5 («medir CPU con varias pistas») hecha con una prueba nueva, `tests/part_scale_test.c`,
que es una aserción y no una tabla: falla si cinco partes de un mismo motor cuestan más de 5,25 veces una parte.

Clase de la medición: **host x86-64, `clock()`, 3 voces por parte, 20 000 bloques por toma, mejor de 3 tomas**.
No dice nada del AC791N ni de la FM-1. El bench anterior (`tests/load_bench.c`) mide una parte con doce voces; éste
mide el escalado de 1 a 5 partes del mismo motor.

## Números (µs por bloque, host x86-64)

| Motor | 1 parte | 2 | 3 | 4 | 5 | 5/1 |
|---|---|---|---|---|---|---|
| ANALOG | 34.5 | 43.9 | 56.5 | 68.2 | 75.3 | 2.18 |
| ADDITIVE | 27.9 | 40.8 | 40.0 | 53.0 | 62.9 | 2.25 |
| FM6 | 31.7 | 48.4 | 67.0 | 81.4 | 86.4 | 2.73 |
| WAVETABLE | 32.8 | 54.2 | 61.1 | 84.8 | 80.5 | 2.46 |
| LOFI | 31.8 | 46.9 | 56.4 | 70.5 | 70.2 | 2.21 |
| TRIO | 9.2 | 8.9 | 8.3 | 12.2 | 9.2 | 1.00 |
| GRAIN | 6.9 | 8.0 | 9.3 | 10.7 | 11.7 | 1.70 |
| PHYS | 7.2 | 9.0 | 10.7 | 10.8 | 10.1 | 1.40 |

## Lo que dice, y lo que no

- **El coste crece menos que las partes**, y no porque haya una optimización escondida: `core.h` tiene
  `NVOICE 12` como «voces por parte **y presupuesto compartido por todas las partes**». Cinco partes de tres voces
  piden 15 y el pool sirve 12, así que el techo es el pool y no el número de pistas. Es la explicación del 2,2–2,7×
  y no hay ningún crecimiento superlineal que perseguir: la prueba pasa en los ocho motores.
- **La primera corrida con 1500 bloques dio números no monótonos** (ANALOG con 3 partes 78,7 µs y con 4 partes
  44,7 µs; PHYS cayendo a 1,00× con cinco partes). Eso no era el firmware: era la granularidad de `clock()` en
  Windows (~15,6 ms) contra tomas de 45 ms, es decir entre dos y tres ticks. Con 20 000 bloques por toma la serie
  queda monótona en los ocho motores. Queda escrito aquí porque la primera tabla no se puede usar.
- **FM6 y WAVETABLE son los que más cargan** el bloque con varias partes (86,4 y 84,8 µs), coherente con lo que
  `load_bench` ya decía de una sola parte.

## Lo que la fase encuentra antes de implementar

Dos muros, medidos en el árbol y no supuestos:

1. **El espacio de parámetros está lleno.** `core.h`: `P_COUNT` llega a 127, «el último id que los registros de
   movimiento de 7 bits pueden llevar». Cualquier parámetro nuevo (los procesadores de modulación de la tarea 6,
   los segmentos del MSEG de la tarea 4) no tiene id: por eso la Fase 8 tuvo que inventar `track_t.mx`, un canal
   lateral para los cuatro slots extra que no se puede automatizar.
2. **El formato de proyecto es una estructura fija**, no bloques: `project_t` con `magic`/`size` y lectores
   congelados para cada tamaño anterior (`project_v5_t`, `project_v6_t`…). Un campo nuevo es un formato nuevo con su
   conversión y su lectura hacia atrás.

Es decir: la Fase 5 no empieza por una pantalla ni por un procesador, empieza por **abrir capacidad** (ids y un
formato que admita extensión) sin romper los proyectos que ya existen. Eso es lo que sigue, y hoy no está hecho.
