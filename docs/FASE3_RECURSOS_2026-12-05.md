# FASE 3 — recursos: inventario medido, qué se puede cortar y qué falta

2026-12-05. Clase de cada número, siempre: **[TARGET]** = ELF y mapa del build AC791N encadenado por CI
(`build/felucca.elf`, `build/felucca.map`), leído con `tools/resource_map.py`, `tools/mem_report.py`,
`tools/part_cost.py` y `llvm-nm`; **[HOST]** = x86-64 con la toolchain de `~/.qg-tools`, **nunca** el tiempo
ni el tamaño del AC791N; **[UNIDAD]** = nada en este documento.

## 1. Dónde está el margen hoy (TARGET)

| ventana | usado | libre | piso | usable |
|---|---|---|---|---|
| XIP | 581 728 de 584 306 | 2 578 | 2 048 | **530** |
| RAM (.data+.bss) | 93 644 de 98 304 | 4 660 | 4 096 | **564** |
| POOL | 318 624 de 327 680 | 9 056 | 8 192 | **864** |
| LOWBUF | 31 412 de 32 768 | 1 356 | 1 024 | **332** |
| NOINIT | 15 696 de 15 696 | 0 | — | **0** |
| RAMTEXT | 7 668 de 7 700 | 32 | — | **32** |

El slot de aplicación son 583 612 B y la imagen mide 581 728: **1 884 B** por debajo del techo, y 2 578 por
debajo de la ventana del script de enlace. Los dos números tienen que subir juntos o no se puede crecer.

### Qué ocupa XIP (TARGET, objetos mayores)

`ui_input_frame` 30 718 B · `LZ4_TAB_BLOB` 19 549 (los presets, ya comprimidos) · `fm1_main` 18 474 ·
`draw_columns` 13 276 · `gen_make` 9 702 · `ed_handle` 9 504 · `graph_tech` 9 136 · `AF_S_DATA` 8 920 ·
`draw_graph` 7 704 · `graph_home_view` 7 246 · `draw_gen_page` 6 820 · `PRESET_BLOB` 6 581.

Por subsistema: `other` 348 281 B de XIP, `ui/gfx` 95 076, `generator` 35 669, `project` 21 491,
`fx` 19 313, `sdk` 12 603, `fm6` 11 551, `dsp/voice` 7 494, `wavetable` 3 186.

`ui_input_frame` es el objeto más grande del firmware por un margen de 11 KB: es la superficie con más
palanca y todavía nadie la ha mirado con el mapa en la mano.

### Qué ocupa RAM (TARGET)

`trk` 10 040 · `WT_GEN` 6 192 · `eng_arena` 6 080 · `fm6_exp2_tab` 4 100 · `AI12_DATA_B` 4 024 ·
`ANALOG_PRESETS` 2 482 · `gen_keep` 2 176 · `SINE` 2 050 · `abuf` 2 048 · `KC_DATA_B` 1 982 ·
`AI16_DATA_B` 1 954 · `vpool` 1 768.

Pool: `dly_buf` 131 072 · `cv_buf` 59 520 · `rv_buf` 32 768 · `sl_buf` 32 768 · `comb_buf` 5 120.

LOWBUF: `proj_scratch` 8 140 · `sec_stage` 7 946 · `AF_L_DATA_B` 4 948 · `st_buf` 3 840 ·
`DSTYLE_B` 1 218 · `midi_sel_on` 1 024 · OTA (`hdr` 944 + `b` 512 + `mine` 512) · `fm6_patch` 780 ·
`ed_out` 600 · `scope_snap` 512.

### La sexta parte, medida (TARGET, `tools/part_cost.py`)

Una parte más cuesta **4 448 B**: 4 248 de estructuras (`eng_arena` 1 216 + `comb_buf` 1 024 +
`vpool`/`slot_arena` 200) **más** 200 B de un slot de pool por parte. Con los 3 840 B de LOWBUF que libera
el movimiento ya modelado entran LOWBUF y NOINIT, pero **faltan 2 816 B de RAM y 160 B de POOL por encima
del piso**. Ese es el número a atacar, no "no entra".

## 2. Lo que se probó y no ahorra (medido, para que nadie lo repita)

- **`-fmerge-all-constants`**: 0 B. El firmware es una sola unidad de traducción (`tools/build.py` compila
  `felucca.c`), así que las constantes idénticas ya se fusionan. [HOST] medido, 256 432 B de imagen en los
  dos casos.
- **Código muerto por `--gc-sections`**: 0 B, ya está encendido con `-ffunction-sections`/`-fdata-sections`.
  Cualquier "función que no se usa" ya está fuera del binario; decirlo como ahorro es mentir.
- **`midi_sel_on`**: ya está empaquetado a nibble (16 canales × 64 B = 1 024 B para 128 notas por canal).
  No queda nada que apretar ahí.

## 3. §1 — flash/XIP, formatos de proyecto, espacio de parámetros

**Espacio de parámetros: 125 de 127.** `P_COUNT` es 125 y los ids de motion y de los stores son de 7 bits
(`core.h`: "los ids de 7 bits que llevan los motion y los stores están llenos"). Quedan **dos** ids libres.
Cualquier extensión de parámetros a partir de acá necesita una de estas tres cosas, en este orden de coste:

1. reutilizar un id muerto (hay que demostrar que ningún proyecto ni motion guardado lo usa),
2. subir el id de 7 a 8 bits (toca el formato de motion, el de proyecto y el protocolo del editor — tres
   versiones de formato a la vez),
3. empaquetar varios parámetros booleanos en un solo id (cambia la semántica del editor).

**Formatos de proyecto**: `project.c` convierte al cargar ("whatever format the project is: the conversion
runs on every load"), así que un formato nuevo se escribe a la vez que se lee; el riesgo no es leer, es
escribir un registro que una versión anterior no entienda. Pendiente medido: cuántos `project_store_t`
distintos caben en un slot y cuánto margen deja el próximo campo.

**Flash**: el slot de aplicación (583 612 B) y la ventana XIP (584 306 B) son dos techos distintos y la
imagen tiene que quedar debajo del menor. Hoy 1 884 B por debajo del slot. Cualquier crecimiento de XIP
consume primero esos 1 884 y después los 2 578 de la ventana — el piso de 2 048 es lo último.

## 4. §2 — teclado, LED, colas, secciones críticas

La pulsación breve ya está cubierta (`tests/ui_test.c`, `test_brief_press`: un frame en FX/EDIT/GLO/ENV/SCL
no queda latcheado). Lo que **no** está cubierto y queda pendiente:

- El barrido de la matriz y el LED viven en `hal/`, fuera de lo que las suites de host pueden ejecutar
  (`fm1_input.h`, `fm1_gpio.h`): su coste y su latencia **no** están medidos en ninguna clase. Es una
  medición de unidad o de CI con el disassembler, no de host.
- Las secciones críticas del árbol son cuatro y están todas con `irq_restore(f)` en el camino de salida
  (`ota_hw.c`, `project.c`, `storage_hw.c` ×2). Falta la revisión de las que protegen **colas** entre el
  main loop y la ISR de audio: no hay hoy una prueba que inyecte una interrupción en el punto exacto en que
  la cola está a medio escribir.
- `pj_btn` (una pulsación no debe encender la capa) está probado en host; la variante de **pulsación larga**
  y la de **dos teclas a la vez** no.

## 5. §6 — gates más allá de lo automatizado

`docs/VALIDATION_MATRIX.md` marca cada fila con su clase ([STATIC]/[HOST]/[TARGET]) y `tests/release_gate.py`
deja pasar el parche de una línea ya publicada. Lo que sigue sin automatizar, y por lo tanto sin evidencia
fresca:

- La matriz no se regenera: una fila puede decir `pass` de un commit que ya no es el árbol. `release_gate`
  comprueba versión y paquete, no que cada fila se haya vuelto a medir.
- No hay gate que una el número de `tests/load_bench` con el presupuesto del §8 (725 µs por bloque): la
  comparación existe en el informe, no en el CI.
- El gate de la unidad física (JEDEC, geometría, escritura) es `NO-GO` por definición: no hay unidad.

## 6. Orden de ataque para la próxima sesión (con el número de entrada)

1. **XIP, `ui_input_frame` (30 718 B)**: es el mayor objeto del firmware. Partirlo por pantalla y medir cada
   trozo con el mapa es la única palanca que puede devolver kilobytes sin tocar audio.
2. **RAM: 2 816 B** para que entre la sexta parte. Candidatos con tamaño ya medido y uso acotado:
   `gen_keep` 2 176 (generador, main loop), `abuf` 2 048, `ANALOG_PRESETS` 2 482.
3. **POOL: 160 B** — es el más barato de los dos; con `comb_buf` repartido de otra forma entra sin drama.
4. **NOINIT y RAMTEXT están en 0 y 32**: no hay margen y no hace falta para la sexta parte; queda anotado.

Todo lo de arriba necesita el build de destino para cerrarse: los números de este documento son
**[TARGET]** del último ELF encadenado, y cada cambio de esta lista se verifica con `resource_map.py` y
`part_cost.py` sobre el ELF nuevo, no sobre este.
