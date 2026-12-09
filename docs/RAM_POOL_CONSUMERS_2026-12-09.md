# RAM y POOL: de qué están hechos (2026-12-09)

Medición sobre el ELF AC791N del propio commit (`0e0990e1`, artefacto de `target.yml` 48295345833), con
`tools/resource_map.py` y la tabla de símbolos. Sin cambios de código: ningún corte de esta lista se aplicó, y
digo por qué en cada uno. **No se llegó a los objetivos** (RAM 8 192 B libres, POOL 16 384 B libres).

## Los números

| ventana | usado | de | libre | piso |
|---|---|---|---|---|
| RAM `.data+.bss` | 93 512 | 98 304 | **4 792** | 4 096 |
| POOL | 318 368 | 327 680 | **9 312** | 8 192 |
| LOWBUF | 29 144 | 32 768 | 3 624 | 1 024 |
| NOINIT | 15 696 | 15 696 | 0 | por diseño |
| RAMTEXT | 3 940 | 5 988 | 2 048 | — |

`.data` son 852 B; los 92 616 B de `.bss` y los 311 200 B del pool son casi todo lo demás.

## `.data + .bss` (92 616 B): los 18 mayores

| objeto | B | qué es |
|---|---|---|
| `trk` | 10 040 | el estado de las seis pistas (motor, parámetros, pasos) |
| `AF_S_DATA_B` | 8 920 | datos del SDK de audio (copia en RAM de un blob) |
| `WT_GEN` | 6 192 | tabla del wavetable generada al arrancar |
| `eng_arena` | 6 080 | estado de los motores por voz |
| `fm6_exp2_tab` | 4 100 | curva exp2 de FM6, en RAM a propósito (lectura rápida) |
| `upf` | 3 728 | banco de parches FM6 de usuario |
| `gen_keep` | 2 176 | dos patrones que GEN guarda para su UNDO |
| `SINE` | 2 050 | tabla de seno en RAM (ruta de audio) |
| `abuf` | 2 048 | bloque de audio |
| `KC_DATA_B` / `AI16_DATA_B` | 1 982 / 1 954 | datos del SDK |
| `vpool` / `slot_arena` | 1 768 / 1 632 | voces y arena de motor por slot |
| `hc_tab` | 1 548 | tabla de color de calor |
| `FM6_ROMBANK_B` | 1 408 | banco FM6 del SDK |
| `song_idx` / `dx_core` | 1 320 / 1 320 | índice de canciones y núcleo DRUM |
| `motion_base` | 1 270 | valor guardado de cada parámetro (automatización) |

## POOL (311 200 B): los 14 mayores

| objeto | B | qué es | ¿se puede cortar? |
|---|---|---|---|
| `dly_buf` | 131 072 | delay | **No**: intacto por encargo |
| `cv_buf` | 59 520 | lienzo 240 × 124 | No sin trocear otra vez las vistas de página completa |
| `rv_buf` | 32 768 | reverberación | No: cambia el sonido |
| `sl_buf` | 32 768 | slicer | No: cambia el sonido |
| `undo_st` | 7 680 | imagen(es) del proyecto para UNDO | Solo con una revisión de uso: 7 680 = 2 × 3 840 |
| `AF_M_DATA_B` | 6 316 | datos del SDK | No es nuestro |
| `up_bank` | 6 160 | banco de presets de usuario | No: es la capacidad de presets |
| `comb_buf` | 5 120 | comb del chorus | No: cambia el sonido |
| `reel` | 4 992 | tomas de la ruleta GEN (`REEL_N`) | No: es capacidad |
| `rpre_buf` / `cho_buf` | 4 096 / 4 096 | pre-delay y chorus | No: cambia el sonido |
| `song_keep` | 3 840 | la música antes de PLAY | No: vive todo el PLAY |
| `proj_wire_u` | 3 840 | escenario de serialización | Candidato a compartir |
| `mut_anchor` | 3 840 | proyecto ancla de MUTATE | Candidato a compartir |

## Los tres cortes que propongo, con su prueba

1. **Compartir `mut_anchor` con `proj_wire_u`: 3 840 B de pool.** Son el mismo tipo y los dos viven en el lazo
   principal. La prueba que falta es de exclusión: MUTATE puede estar orbitando y el usuario puede guardar o
   cargar un proyecto en ese momento, y `st_save()` usa `proj_wire` como escenario. Antes de tocarlo hay que
   trazar cada llamada a `st_load`/`st_save`/`editor_backup` contra `mut_keep`, y si alguna coincide, esto no
   se hace. Ganancia: pool 9 312 → 13 152.
2. **`undo_st[2]` (7 680 B): descartado.** Leído el código, las dos imágenes se usan: `undo_mark` empaqueta
   en `[0]`, `undo_apply` pasa la música actual a `[1]`, restaura `[0]`, y un segundo UNDO hace `[0] = [1]`.
   Quitar una es quitar el segundo nivel de deshacer: es comportamiento, no un residuo.
3. **`cv_buf` 59 520 B.** El lienzo es 240 × 124 y `cv_begin()` recorta a `CV_MAX`; las vistas que lo llenan
   (home views, TECH) se dibujan a 124 filas y `ui_graph.c` ya trocea a 88. Bajar a 240 × 100 daría **2 880 B**
   y obligaría a trocear tres vistas más. No es un corte gratis: es un rediseño del dibujo.

## Lo que descarté con la razón, no con la intuición

- `fm6_exp2_tab` (4 100), `SINE` (2 050), `WT_GEN` (6 192): están en RAM porque se leen por muestra o por
  cuadro; pasarlas a flash cuesta XIP (hay 2 614 B libres) y velocidad. No se tocan.
- `upf` (3 728): ya se movió de pool a `.bss` en v3.3.29 para levantar el origen de RAMTEXT. Moverlo otra vez
  reabre ese fallo.
- `AF_S_DATA_B`, `AF_M_DATA_B`, `KC_DATA_B`, `AI16_DATA_B`, `FM6_ROMBANK_B`: datos del SDK, con su propio
  ciclo de vida. No son del firmware.
- `trk`, `eng_arena`, `vpool`, `slot_arena`, `abuf`, `motion_base`, `gen_keep`, `reel`, `up_bank`: seis pistas,
  12 voces, 10 motores y la capacidad de presets y tomas. Recortarlos es quitar funciones, que esta etapa no
  permite.
- `qg_scratch` y `sec_stage` ya están compartidos; no se repite esa optimización.

## Estado

Ningún corte aplicado, ninguna versión, ningún tag, ninguna liberación: **el objetivo de RAM y POOL no se
cumplió**. El árbol sigue en `87b05258`, con CI AC791N verde. El único corte que queda vivo es el punto 1
(`mut_anchor` compartido con `proj_wire_u`, 3 840 B), y no se aplicó porque su prueba de exclusión falla a
primera vista: con MUTATE orbitando se puede guardar o cargar un proyecto, y ese camino usa `proj_wire`. Para
llevarlo adelante hace falta mover el escenario de serialización a `mut_anchor` solo cuando MUTATE está
apagado, o dar a MUTATE un ancla más pequeña; las dos son decisiones de diseño que se miden en `target.yml`.

## El corte de `mut_anchor`, medido: no existe (2026-12-09)

El punto 1 era el unico corte vivo. Se intentaron las dos formas y las dos se cierran con numeros.

**Forma A: compartir `mut_anchor` con el escenario de serializacion.** `proj_wire_u` no es solo el staging
de `st_save`/`st_load`: `editor_backup.c` lo usa como `ED_BK_RAW` y su copia en tiempo de ejecucion vive ahi
(`proj_wire_gen` la invalida cuando una escritura reusa la RAM). MUTATE necesita su ancla **mientras esta
encendido**, y es exactamente cuando el usuario puede guardar, cargar o hacer un backup. Compartir los dos
obliga a que uno de los dos se pierda: el ancla (ORBIT pierde la musica de referencia y se vuelve DRIFT) o el
backup (su copia deja de ser valida). No es un cambio de tamano, es un cambio de comportamiento.

**Forma B: darle a MUTATE un ancla propia mas chica.** Se midio lo que MUTATE lee de verdad del ancla:
`mut_sound()` usa `a->p[]` y `mut_pattern()` usa `a->step[]`, mas `engine` para decidir si orbita. Ese
subconjunto crudo, por pista, mide:

| pieza | B |
| --- | ---: |
| `p[P_COUNT]` (P_COUNT 127) | 254 |
| `step[NSTEP]` (NSTEP 64, `sizeof(step_t)` 17) | 1 088 |
| `engine` + relleno de alineacion | 2 |
| **una pista** | **1 344** |
| **cinco pistas (NTRK 5)** | **6 720** |

**6 720 B crudos contra los 3 840 B empacados de hoy**: guardar el subconjunto sin empacar lo hace *mas
grande*, no mas chico. Empacarlo pide un buffer de tamano de peor caso, y `proj_pack()` puede llegar al
tamano del original cuando los datos no comprimen; reservar menos que 3 840 B seria reservar un desborde
posible en un proyecto denso (64 pasos por pista, las cinco pistas llenas).

**Conclusion medida: ningun corte de `mut_anchor` sube el POOL sin quitar una funcion.** El POOL queda en
**311 200 B usados de 320 512, 9 312 B libres** (suelo 8 192), igual que antes de esta etapa. Lo que si se
midio y se puede afirmar: el ancla no es un residuo de 3 840 B redondos por descuido, es el tamano de un
proyecto empacado, y el subconjunto que MUTATE usa seria un 75 % mas grande si se guardara tal cual.
