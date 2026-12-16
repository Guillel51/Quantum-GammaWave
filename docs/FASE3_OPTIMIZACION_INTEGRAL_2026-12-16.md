# FASE 3/7 — Optimización integral, liberación adicional y margen para EDIT (2026-12-16)

Clase de evidencia: **[AC791N]** ELF del job `target build` de CI. No hubo lectura ni escritura en la
FM-1 física. Las pruebas de host se marcan **[HOST]**.

## 1. Entrada y pendientes heredados

Punto de partida: `main` en `201dfe64` (baseline de UI de `ae31590f` para el runner `ubuntu-24.04`), con
la Fase 2 medida en la rama `measure/p2-ram`. La rama de esta fase (`measure/p3-integral`) integra la
Fase 2 y la corrección de `page_title`; el árbol de trabajo queda limpio.

Pendientes heredados y su estado en esta fase:

- La baseline de UI se tomó del runner con `tools/ui_baseline.py fetch --write` para `ae31590f`
  (run `49716715426`): 7 537 frames, 388 cambiadas, 0 perdidas, 0 nuevas. El texto que la Fase 1
  corrigió (`MASTER EQ 1/2`) queda registrado.
- Tras la corrección de la cache de rampas, la baseline se volvió a tomar del runner para `8c0a681e`
  (run `49733580281`): 7 537 frames, 2 cambiadas, 0 perdidas, 0 nuevas. Los dos frames son
  `QUANTUM_EDIT_12_6` y `QUANTUM_EDIT_3_5`; el resto no cambia.
- La release `v3.4.41` se publicó el 2026-12-16 desde `22e87765`, con el host de `5e06c3a9` verde.
- La Fase 2 (UNDO de una sola imagen) se integra en esta rama. Esta entrega publica la Fase 2 y la
  Fase 3 juntas como `v3.4.42`.

## 2. Investigación nueva

No se dio por agotado lo anterior. Se repitieron las mediciones sobre el ELF de la Fase 2 (`7f3d7451`)
con los instrumentos del repositorio:

| Línea investigada | Resultado medido | Decisión |
|---|---:|---|
| Recomprimir `LZ4_TAB_BLOB` con cadenas mayores (1 024, 4 096, 16 384) | 0 B; el parser óptimo actual ya da el mínimo de las 28 658 B | No se toca |
| LZ4 de `PRESET_BLOB` (7 245 B) | 191 B; no compensa el decodificador ni el riesgo de acceso aleatorio | Descartado |
| LZ4 de `GENRE` (2 548 B) | 192 B; exigiría copia en RAM | Descartado |
| LZ4 de `RECIPE` (1 276 B) | 284 B; exigiría 1 276 B de RAM/POOL para una tabla del generador | Descartado por trasvase |
| LZ4 de `BASS_ARCH` (768 B) | 385 B; tiene punteros a texto, exigiría reescritura a offsets | Descartado |
| LZ4 de `TP` (1 524 B) | 921 B; sus descriptores llevan punteros a etiquetas y a listas de nombres, y `memcpy` de un blob con relocaciones no es válido | Descartado |
| LZ4 de `PAGES` (1 104 B) | 234 B; título por puntero, mismo problema que `TP` | Descartado |
| `dupdata` sobre todo el ELF | 984 B en ventanas de 24 B, ninguna ventana de 64 B duplicada; no hay dos tablas iguales que fusionar | No se toca |
| `xip_blocks` (15 instrucciones) | Solo stubs de fatal y secuencias con semántica distinta; no hay helper compartible | No se toca |
| Fuentes e iconos | `AF_S_G` ya son 4 B por glifo empaquetados; `AF_S_DATA_B`/`AI12`/`AI16`/`KC` ya están comprimidos | No se toca |
| Uniones de buffers para ganar RAM | `lz4_arena` se expande en el lazo principal (no solo al boot), `slot_arena` vive con las voces; `upf`, `sec_stage` y `qg_scratch` tienen vidas simultáneas | Descartado |
| Mover `AI16_DATA_B` de LOWBUF a `.bss` | Libera 1 954 B de LOWBUF pero consume el mismo margen de RAM; es un trasvase, no margen nuevo | Descartado |

La conclusión de la auditoría es que **no queda una bolsa grande y segura de XIP**: las tablas que aún
comprimen bien son pequeñas y su decodificación exige RAM, mientras que las tablas grandes ya están
comprimidas o empaquetadas. Se implementó solo la optimización de código que no traslada el costo.

## 3. Lo implementado

`firmware/src/gen_reel.c` repetía el par «prefijo constante + número» en las etiquetas del reel de GEN
(`TAKE n`, `FROM TAKE n`, `DELETE TAKE n`, `n OF m`, `SAVE: TAKE n`). Ahora usa los helpers existentes
`str_kv()` y `str_add_int()` de `ui.c`, con la misma capacidad, el mismo clamp y los mismos bytes en
pantalla. Son diez sitios; no cambia ninguna tecla, ningún texto ni el formato.

**Ahorro medido: 176 B de código XIP.** El módulo `ui (the rest)` baja de 132 390 a 132 372 B
(-18 B); el resto del ahorro queda en los módulos que comparten la unidad de compilación.

También se corrigió el pendiente heredado que el host encontró en FX: la cache de rampas de texto tenía
40 ranuras y la pantalla FX usa 41 pares, así que reconstruía 41 rampas por frame. `NRAMP` pasa a 48
(+312 B de `.bss`). No es un ahorro de esta fase: es el coste de volver verde el gate de UI, y se declara
en la tabla con su signo.

## 4. Resultado medido (AC791N)

Antes: `main` de la Fase 2 con la corrección de `page_title`, ELF `7f3d7451`, run `49719363107`.
Después: el mismo árbol más el cambio de `gen_reel.c` y la corrección del cache de rampas, ELF
`d937b0f1` de la rama `measure/p3-integral`, run `49729005259` (target verde, emulador verde).

| Ventana / dato | Antes | Después | Diferencia |
|---|---:|---:|---:|
| Imagen | 577 956 B | **577 780 B** | **−176 B** |
| Código XIP | 470 352 B | **470 176 B** | **−176 B** |
| Constantes XIP | 104 920 B | 104 920 B | 0 B |
| XIP, ventana de app (`584 306`) | 577 956 / libre 6 350 | **577 780 / libre 6 526** | **+176 B** |
| XIP de `budget.py` (`585 728`) | 580 064 / libre 5 664 | **579 888 / libre 5 840** | **+176 B** |
| RAM `.data+.bss` | 89 644 / 98 304 | **89 956 / 98 304** | **+312 B** |
| POOL | 314 528 / 327 680 (libre 13 152) | 314 528 / 327 680 (libre 13 152) | 0 B |
| LOWBUF | 31 124 / 32 768 (libre 1 644) | 31 124 / 32 768 (libre 1 644) | 0 B |
| RAMTEXT | 3 940 / 5 988 (libre 2 048) | 3 940 / 5 988 (libre 2 048) | 0 B |
| NOINIT | 15 696 / 15 696 | 15 696 / 15 696 | 0 B |
| REACH | 8 748 B | **8 924 B** | **+176 B** |
| `ui (the rest)` | 132 390 / 132 800 | **132 372 / 132 800** | −18 B |
| `graph (the pages)` | 116 724 / 117 000 | 116 724 / 117 000 | 0 B |

El REACH mejora con el código recuperado; queda 732 B por encima de su reserva de 8 192 B. La RAM sube
312 B por la corrección del cache de rampas, no por el cambio del reel: su margen baja de 8 660 a
8 348 B libres, todavía 4 252 B sobre el piso de 4 096 B.

## 5. Comparación acumulada de las tres fases

Línea base: `3e004f88`, ELF del run `49689945458`. Final: `measure/p3-integral`, ELF del run
`49729005259`. Todas las filas son [AC791N].

| Dato | `3e004f88` | Final | Acumulado |
|---|---:|---:|---:|
| Imagen | 578 516 B | 577 780 B | **−736 B** |
| Código XIP | 470 912 B | 470 176 B | **−736 B** |
| Constantes XIP | 104 920 B | 104 920 B | 0 B |
| XIP ventana de app, libre | 5 790 B | **6 526 B** | **+736 B** |
| XIP `budget.py`, libre | 5 104 B | **5 840 B** | **+736 B** |
| RAM `.data+.bss` | 89 644 B | **89 956 B** | **+312 B** |
| POOL usado | 318 368 B | **314 528 B** | **−3 840 B** |
| POOL libre sobre el piso | 9 312 B | **13 152 B** | **+3 840 B** |
| LOWBUF | 31 124 B | 31 124 B | 0 B |
| RAMTEXT | 3 940 B | 3 940 B | 0 B |
| NOINIT | 15 696 B | 15 696 B | 0 B |
| REACH | 8 188 B | **8 924 B** | **+736 B** |

Desglose del ahorro XIP:

| Fase | Cambio | XIP |
|---|---|---:|
| 1 | MENÚ sin módulos redundantes | −252 B |
| 1 | `str_kv`/`str_add_int` en la UI | −356 B |
| 1 | Corrección de `page_title` (texto `MASTER EQ 1/2`) | +48 B |
| 2 | Staging del UNDO de una imagen | +16 B |
| 3 | `str_kv`/`str_add_int` en el reel de GEN | −176 B |
| **Total** | | **−736 B** |

## 6. Margen disponible para las tres fases de EDIT

No se movió ningún piso, reserva ni cap. El margen **por encima del piso** es:

| Ventana | Libre | Piso | Usable sobre el piso |
|---|---:|---:|---:|
| XIP (ventana de app) | 6 526 B | 2 304 B | **4 222 B** |
| RAM `.data+.bss` | 8 348 B | 4 096 B | **4 252 B** |
| POOL | 13 152 B | 8 192 B | **4 960 B** |
| LOWBUF | 1 644 B | 1 024 B | **620 B** |
| RAMTEXT | 2 048 B | — | **2 048 B** |
| NOINIT | 0 B | — | **0 B** |
| REACH | 8 924 B | 8 192 B | **732 B** |

El límite real para EDIT no es el XIP global sino los caps por módulo, que no se tocaron:

| Módulo | Usado | Cap | Libre |
|---|---:|---:|---:|
| `ui (the rest)` | 132 372 B | 132 800 B | **428 B** |
| `graph (the pages)` | 116 724 B | 117 000 B | **276 B** |
| `graph + sequencer` | 66 534 B | 67 200 B | 666 B |
| `core + unattributed` | 60 274 B | 60 400 B | 126 B |
| `engines` | 27 580 B | 28 300 B | 720 B |
| `fx + slicer` | 26 422 B | 26 500 B | 78 B |
| `storage + ota` | 19 520 B | 19 600 B | 80 B |
| `voice + mod` | 15 230 B | 15 400 B | 170 B |
| `usb + midi` | 4 180 B | 4 204 B | 24 B |
| `libc` | 330 B | 334 B | 4 B |

Conclusión para EDIT: hay 4 222 B de XIP por encima del piso y 4 252 B de RAM, pero **solo 428 B en
`ui (the rest)` y 276 B en `graph (the pages)`**. Cualquier renovación gráfica que agregue código a esos
dos módulos necesita recuperar espacio dentro de ellos o una reasignación de caps aprobada con medición;
no se puede gastar el margen global sin resolver ese límite. Los gráficos dinámicos y las
representaciones 3D deberán entrar preferentemente en buffers existentes (`qg_scratch`, `sec_stage`,
`lz4_arena` no son libres: tienen vidas propias) o en el margen de POOL, no en RAM nueva.

## 7. Validación

- `target build` del árbol con el cambio: **verde**, presupuestos, REACH y márgenes incluidos.
- `emulator`: **verde**.
- `coherence`: **verde**.
- `host tests` de la rama `measure/p3-integral`: se ejecutan después de este documento; su resultado se
  registra en la entrega de la fase.
- No se ejecutó hardware físico; no hay toolchain AC791N local.

## 8. Pendientes

- Publicar `v3.4.42` con la Fase 2 y la Fase 3 integradas, y borrar `measure/p2-ram` y
  `measure/p3-integral` después del host verde.
- El margen de `ui`/`graph` es el próximo trabajo real de EDIT; no se empieza ninguna renovación de EDIT
  hasta que exista una medición de esa reasignación.
