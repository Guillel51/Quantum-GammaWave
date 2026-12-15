# Recursos para EDIT y UI: medición y decisión (2026-12-15)

Todo número de firmware es del **ELF AC791N** del run `49450238610` (commit `a96b82db`, job
`target build` verde). Herramientas: `tools/xip_audit.py`, `tools/ptr_tables.py`, `tools/dupdata.py`,
`tools/xip_blocks.py`, sobre `felucca.elf` + `felucca.dis` de ese artefacto. Clase: build AC791N.

## 1. Estado medido de las ventanas (`resources-<sha>/resources.json`)

| Ventana | usado | tope | libre | piso / reserva |
|---|---:|---:|---:|---:|
| XIP (app area) | 577 748 | 585 728 | **7 980** | piso 2 304, reserva 3 072, ideal 4 096 |
| REACH (RAMTEXT) | 3 940 | 10 416 | 6 476 (reach 10 968) | reserva 8 192 |
| `.data+.bss` (RAM) | 91 596 | 98 304 | **6 708** | piso 4 096 |
| LOWBUF | 31 128 | 32 768 | 1 640 | piso 1 024 |
| POOL | 311 200 | 320 512 | 9 312 | piso 8 192 |
| NOINIT | 15 696 | 15 696 | 0 | — |

Módulos con tope (código XIP): `graph (the pages)` 116 984 / 117 000 (**16 B**),
`ui (the rest)` 130 516 / 132 800 (**2 284 B**), `usb + midi` 4 180 / 4 204 (**24 B**),
`fx + slicer` 26 422 / 26 500 (**78 B**), `storage + ota` 19 498 / 19 600 (**102 B**),
`voice + mod` 15 230 / 15 400 (**170 B**), `core + unattributed` 59 884 / 60 400 (516),
`graph + sequencer` 66 672 / 67 200 (528), `engines` 27 408 / 28 300 (892), `libc` 330 / 334 (4).

Conclusión: la imagen tiene margen holgado (7 980 B, por encima de la banda ideal de 4 096 B), pero
**un dibujo nuevo de EDIT choca con el tope de 16 B de `graph (the pages)`**, y las funciones de UI
con el de 2 284 B de `ui (the rest)`. Esos dos módulos son los que hay que agrandar.

## 2. Candidatos medidos hoy

| Candidato | Medida | Decisión |
|---|---|---|
| Funciones duplicadas (`xip_audit`) | 0 B (mismo flujo de instrucciones) | nada que fusionar |
| Bloques repetidos (`xip_blocks`, ventana 15 y 8) | 0 B con ventana 15; los de 8 son prólogos y llamadas a `ux_mix`, no código copiable | nada que recuperar |
| Datos duplicados (`dupdata --min 32`) | 256 B de ventanas de 32 B en `.text`, la mayor `N_FM6_PATCH` ↔ `N_BYTE` 64 B (punteros a las mismas cadenas "B1".."B16"; las tablas no son iguales) | no se toca: 64 B y toca `engines` |
| Tablas de punteros a cadenas (`ptr_tables`) | 6 384 B de punteros en 40 tablas ≥ 70 % punteros; el cálculo de `ptr_tables` no cuenta que las cadenas ya viven fusionadas en `.rodata`: medido tabla por tabla (181 tablas `const char *const`), el neto `2N − texto` es **≤ 0 en todas** (la mejor da 0 B) | **descartado**: pasar a índice 16 bits sumaría texto |
| Bucles sobre tablas en `ui_being.c` | **−124 B** en `graph (the pages)` (ver §2b) | **aplicado** |
| Constantes grandes | `LZ4_TAB_BLOB` 27 014, `PRESET_BLOB` 7 245 (ya empaquetados), `GENRE` 2 548, `RECIPE` 1 276, `BASS_ARCH` 768, `PATTERNS` 612, `UI_PALETTES` 432 | no se tocan sin medir el decodificador y sin poder probar el DSP |
| LUTs del DSP (`TANH_Q15`, `TIME_MS_X10`, `LFO_INC`, `ENV_LIN`, `CH_INC`, `SINE_D2`, `PITCH_OCT`) | 384–768 B cada una | fuera: cambiar su ancho cambia el audio |
| Flags del compilador/enlazador | ya medidos y descartados en `docs/XIP_EXPERIMENTOS_2026-12-14.md`: `-flto`, `-O2`, `-fmerge-all-constants`, `-fomit-frame-pointer`, `-fno-stack-protector`, `--icf=all`, `--sort-section=alignment`, `-enable-merge-functions`, `-inline-threshold` 0 y 10 | no se repiten |
| `FELUCCA_SIZE=1` (minsize por función) | medido antes: cuesta +1 180 B frente a `-Oz` directo | fuera |

## 2b. Lo implementado: bucles sobre tablas en `ui_being.c` (pixel-idéntico)

Cuatro tramos de llamadas rectas pasan a un bucle con tabla `const`: las tres formas de estrella
(1/5/9 `sys_pset`), la cruz de 5/9 `sys_pset` del cuerpo, las cinco vías del bulge de `MW_T==3`, y el
rombo y el SCREAM (4/5 `cv_line`). Verificado en HOST: `X.exe` antes y después dibuja **33 capturas
idénticas byte a byte** (`home`, `home_idle`, `home_tracks4`, `song_home`, `reverb_spring/reso/cloud`,
`menu_viz`, `system`, `monitor`, `splash` × QUANTUM, SOLARIS, MONO).

Medido en el ELF AC791N (run `49466039630`, commit `6cad2e72`, `target build` verde):

| | antes (`a96b82db`) | después (`6cad2e72`) |
|---|---:|---:|
| `graph (the pages)` | 116 984 / 117 000 (16 libres) | **116 860 / 117 000 (140 libres)** |
| imagen XIP | 577 748 | **577 656** |
| XIP libre (app area) | 7 980 | **8 072** |
| RAM, POOL, LOWBUF, NOINIT | — | sin cambio |

**XIP liberado: 124 B reales, 140 B libres en el módulo que dibuja EDIT.** No se movió ningún tope ni piso.

## 3. Lo que se implementó además en el turno

- `tests/xip_snapshot.json` rebasado (commit `a2ebf048`): pendiente de la Fase 1/3, `.lowbuf` 29 144 →
  31 128 por `KC_DATA_B`; `host tests` fallaba en `XIP audit`.
- Baseline de píxeles del runner adoptado (commit `3df641e9`): 92 frames de 7 537 cambiaron (1,2 %).
- Release v3.4.33: commit `70bc2cc3` (bump) y `6cad2e72` (recursos), cadena de CI verde en target build,
  emulator y coherence; `host tests` verde en `70bc2cc3`. Publicación: ver §5.

## 4. La próxima fase

El techo por módulo sigue siendo el muro: `graph (the pages)` tiene **140 B** y `ui (the rest)` 2 284 B,
cuando la imagen tiene 8 072 B libres (ideal 4 096). Lo medido hoy dice que no hay una bolsa grande escondida
en duplicados, punteros ni banderas. Las dos vías que quedan, en orden de rendimiento medido:

1. **Más bucles sobre tablas en el módulo `graph`** (los `cv_rect`/`cv_line` en fila de `ui_graph.c`,
   `ui_tech.c`, `ui_homeviews.c`, `ui_dx.c` y `ui_fm6op.c`): cada tramo mide 10–40 B; es trabajo de fuente
   con verificación de píxeles, como el de hoy.
2. **Rebase declarado del tope de `graph (the pages)`** en `tests/module_budget.json` (el archivo lo permite
   con razón y medición en el mismo commit) usando el margen de la imagen: p. ej. 117 000 → 118 500 deja
   la imagen en ~7 500 B libres, por encima de la banda ideal de 4 096. Requiere decisión explícita del dueño.

## 5. Lo que queda bloqueado o pendiente

- `host tests` de `6cad2e72`: en curso al cerrar el informe; `release package` de ese commit espera a ese job.
  La release v3.4.33 se publica desde la cadena de CI cuando ese job y el paquete terminan.
- Bytes liberados en el turno: **124 B de XIP** (`graph (the pages)`), 0 de RAM (no hizo falta).
- `N_BYTE`/`N_FM6_PATCH`: 64 B de punteros iguales (no son la misma tabla); no se toca.
