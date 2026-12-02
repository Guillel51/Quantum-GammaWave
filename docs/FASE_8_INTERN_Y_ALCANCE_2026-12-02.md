# FASE 8 (2026-12-02) — La internación, medida; el alcance de llamadas, arreglado

Versión `v2.42.20`. Evidencia: **build AC791N** (ELF, mapa y checks) y la barrida de renders del host. Nada de esto
se midió en una unidad FM-1.

## 1. Internar RECIPE.w y GENRE.name: medido, y no paga

`tools/gen_intern.py` reescribe los inicializadores de `gen_tables.c` y emite un blob por tabla más dos accesores:

- `RECIPE.w[3]`: 87 palabras, **65 únicas**, blob de 595 B, desplazamientos de 16 bits;
- `GENRE.name`: 49 nombres, blob de 431 B.

Aplicado al árbol de `v2.42.19` y construido:

| | v2.42.19 | con la internación |
| --- | --- | --- |
| código en XIP | 465 816 B | **466 304 B (+488)** |
| constantes en XIP | 110 852 B | 110 740 B (−112) |
| **imagen** | 581 460 B | **581 836 B (+376)** |
| alcance de llamadas | 8 200 B | **7 712 B** |

La razón está en el propio compilador: **ya fusionaba los literales idénticos**, así que las palabras repetidas no
costaban nada desde el principio y sólo se ahorraban los arrays de punteros (180 B de `w[3]` y 98 B de `name`),
menos de lo que cuestan las ramas de los accesores (el mutante de un `RANDOM` necesita una tercera vía). Se revirtió.
El script queda en `tools/` con la cifra en su cabecera: la medición es el resultado.

## 2. Lo que sí se arregló: el alcance de llamadas desde RAM

`v2.42.19` dejó el alcance en **8 200 B de 8 192**: pasaba con 8 B. Los dos cachés de fila del compositor se
intercambian de sitio sin tocar comportamiento —son hashes que se escriben y leen al dibujar, nunca desde una
interrupción—:

- `cv_rowh` (960 B) sale de `.bss.ramdata`;
- `cv_rowv` (240 B, el caché de columna) entra en su lugar.

`RAMTEXT` sube **512 B** (`0x01C73EC0`, largo `0x2940` = 10 560 B, guarda en `0x01C76800` intacta) y el alcance
queda en **8 748 B: 556 B de margen** en lugar de 8.

## Antes / después del build

| | v2.42.19 | v2.42.20 |
| --- | --- | --- |
| imagen | 581 460 B | **581 428 B** (−32) |
| **libre en la ranura** | 2 846 B | **2 878 B** (+32) |
| suelo de XIP | 2 048 — cumple | 2 048 — **cumple, sobran 830** |
| `.data+.bss` | 93 328 B | 94 048 B |
| libre de RAM | 4 976 B | **4 256 B** (suelo 4 096) |
| alcance de llamadas | 8 200 B | **8 748 B** (suelo 8 192) |

Los 720 B de `.data+.bss` son el precio del intercambio (960 que entran, 240 que salen) y dejan la RAM 160 B por
encima de su suelo; no se movió ningún umbral.

## Verificación

- `build.sh --release 2.42.20`: todos los checks en verde (imagen, RAM, pool, LOWBUF, alcance).
- `resources_test`: **13 checks, 0 FAILED**; XIP 2 878/2 048 y RAM 4 256/4 096.
- `ui_render`: 0 hallazgos de lint, 0 alineaciones fuera en 4 261 327 medidas. La base de píxeles se regrabó porque
  cambia el texto de versión de las pantallas `about` en las 48 combinaciones de paleta y tamaño; ningún otro
  fotograma cambió (`0 gone, 0 new`).
- Sin cambios de sonido ni de UI: el intercambio de cachés no altera ni un píxel fuera del número de versión.

## Pendiente que pasa a la siguiente fase

El margen de 8 B ya no es el bloqueo; lo que queda por delante es el alcance real de las cinco ideas de gráficos
(Voice Monitor, Modulation Flow, Spectral Motion, Track Activity, Parameter Motion), que ahora tienen 830 B de aire
en la ranura y 556 B de alcance antes de necesitar otro intercambio.
