# FASE 2 — memoria crítica, XIP y estabilidad: lo medido

Estado al 2026-12-10. Todas las cifras son de la clase **build AC791N** (ELF `build/elf_bf/felucca.elf` y
job `target.yml`), salvo donde dice host. Ninguna es una lectura de la unidad física.

## 1. El mapa de los buffers grandes (leído del ELF)

| Bytes | Sección | Símbolo | Qué es | Toca en esta fase |
|---:|---|---|---|---|
| 131 072 | `.pool` | `dly_buf` | la línea de delay | **protegido** |
| 59 520 | `.pool` | `cv_buf` | el lienzo de dibujo (píxeles) | sí, pero es el tamaño real del lienzo |
| 32 768 | `.pool` | `sl_buf` | la línea del slicer | sí |
| 32 768 | `.pool` | `rv_buf` | la línea de reverb | sí |
| 15 360 | `.noinit` | `proj_slot` | los cuatro slots de proyecto | **protegido** |
| 10 040 | `.bss` | `trk` | las seis pistas | sí |
| 8 920 | `.bss` | `AF_S_DATA_B` | glifos de la cara S | generados en el arranque |
| 8 140 | `.lowbuf` | `qg_scratch` | banco de trabajo del diagnóstico | sí |
| 7 946 | `.lowbuf` | `sec_stage` | etapa del secuenciador | sí |
| 7 680 | `.pool` | `undo_st` | el UNDO | sí |
| 6 316 | `.bss` | `AF_M_DATA_B` | glifos de la cara M | generados en el arranque |
| 6 192 | `.bss` | `WT_GEN` | tablas de wavetable | generadas en el arranque |
| 6 160 | `.pool` | `up_bank` | banco de subida | sí |
| 6 080 | `.bss` | `eng_arena` | memoria de trabajo de los motores | sí |
| 5 120 | `.pool` | `comb_buf` | la línea del comb | sí |
| 4 992 | `.pool` | `reel` | la cinta de TAKES | sí |
| 4 100 | `.bss` | `fm6_exp2_tab` | exponenciales de FM6 | generada en el arranque |
| 4 096 | `.pool` | `rpre_buf` / `cho_buf` | pre-reverb y chorus | sí |
| 3 840 | `.pool` | `song_keep`, `proj_wire_u`, `mut_anchor` | copias de trabajo | sí |
| 2 495 | `.lowbuf` | `AF_L_DATA_B` | glifos de la cara L | generados en el arranque |

Las tablas dichas "generadas en el arranque" (`WT_GEN`, `fm6_exp2_tab`, `AF_*_DATA_B`, `SINE`) están en RAM
porque el arranque las construye a partir de datos comprimidos. Pasarlas a XIP como constantes exigiría
**sumar** de 2 050 a 8 920 B al área de XIP, que hoy tiene 2 614 B libres: no hay ventana. La dirección
contraria —liberar RAM— no se puede pagar con XIP mientras la ventana esté así.

## 2. Vías que se midieron y no dan nada

1. **Los seis "pares de funciones duplicadas" del audit (164 B).** No son intercambiables, y el audit solo
   compara el flujo de instrucciones:
   - `gch` usa `gr()` (`gq`, gen.c) y `chance` usa `rng()` (`rng_state`, libc.c): **dos flujos aleatorios
     distintos**. Juntarlos cambiaría la música que genera cada tecla.
   - `grr` y `rng_range`, igual: uno dibuja de `gr()`, el otro de `rng()`. `grr` está en línea, `rng_range`
     es `noinline` a propósito (lo pide `ui_input.c` para no engordar el llamador).
   - `lcd_rule` pinta con `lcd_fill` y `cv_rule` con `cv_rect` (con `cv_oy`): dos primitivas distintas.
   - `set_engine` y `apply_preset` envuelven funciones distintas (`set_engine_of`, `apply_preset_to`).
   - `tl_take` es un `memcpy` y `steps_sig` un `fnv`; solo comparten una ventana de 18 B.
   - (2026-12-14) El audit ya no los lista: `xip_audit.py` borraba el destino de cada `call`/`goto` al normalizar el
     cuerpo, y eso convertía en "idéntico" cualquier envoltorio que sólo cambia de primitiva. Ahora conserva el
     nombre del destino y el ELF de CI del run 49215356856 marca **0 B** de funciones duplicadas.
   - Único par realmente unificable: `gw_ring_tab` / `gw_ring_clip` (**28 B**), que solo cambian la función
     de línea (`cv_line` / `sys_line`). Se deja anotado; no mueve el gate.

2. **Cadenas `else if (X == N)` convertidas en `switch`.** El árbol no las tiene: un escaneo de todo
   `firmware/src` encuentra **dos** cadenas de tres casos (en `gen.c`, sobre `op` y `k`) y **ninguna** densa.
   El despacho ya es por tabla, así que no hay código de comparación que mover a datos.

3. **Funciones `static` sin uso (16 candidatas).** 0 B: el linker ya las descarta, y las llaman los tests.

4. **Codegen, medido en el job de AC791N, una palanca por corrida:**
   `-tail-dup-size=0` **+172 B** de reach (es lo único que queda en el árbol);
   `-unroll-threshold=0 -fno-vectorize -fno-slp-vectorize` 0 B;
   `-fno-inline` **−2 040 B** (el código crece y no entra en la ventana);
   `-enable-early-ifcvt=false` y `-disable-block-placement=true` no existen en clang 4.0.1.

## 3. Las cuatro ventanas, hoy

| Ventana | Valor | Piso | Estado |
|---|---:|---:|---|
| REACH (llamadas de RAM a XIP) | 7 296 B | 8 192 B | **−896 B** |
| XIP (área de la aplicación) libre | 2 614 B | 2 304 B | justo |
| RAMTEXT | 3 940 B código + 2 048 B margen = 5 988 B | su longitud exacta | lleno |
| POOL libre | 9 984 B | 8 192 B | ok |

El código en RAM es solo el driver de flash (`fl_prog_ram` 1 172, `fl_erase4k_ram` 1 100,
`fl_read_ram` 582, `fl_status_ram` 484, `fl_jedec_ram` 452) y `fm1_c1_main` 146: todos corren mientras la
flash está ocupada, así que no pueden salir de RAM. Por eso RAMTEXT no se puede mover hacia arriba, y el
REACH solo mejora si el **código** de XIP baja.

## 4. Por qué la fase no cierra

El §8 pide build en verde y más margen de REACH. Faltan 896 B de código XIP y todas las vías de datos
(constantes, tablas, buffers) son ciegas a ese número: `reach` se mide contra `_ecode`, el final del
**código**, y las constantes van después. Un ahorro de datos mejora la ventana de la imagen y no mueve el
REACH. Por eso esta fase no puede cerrar sola: necesita el recorte de código que quedó abierto, y su
trabajo de datos (que sí está identificado aquí) se vuelve útil en cuanto la ventana de XIP tenga holgura,
porque es la que decide cuánto cabe después.

## 5. Pendientes que pasan a la fase siguiente

- Recorte de ~900 B de código en el módulo `ui` con tabla y bucle, medido en el job de AC791N.
- Unificar `gw_ring_tab` / `gw_ring_clip` (28 B) junto con ese recorte, no antes.
- Con la ventana de XIP holgada: mover a XIP las tablas generadas en el arranque que sean constantes puras
  (`SINE` 2 050 B, `fm6_exp2_tab` 4 100 B), que son RAM a cambio de XIP y hoy no hay dónde ponerlas.
- La publicación de v3.3.40 sigue detenida en el gate de REACH; no se creó versión ni tag.
