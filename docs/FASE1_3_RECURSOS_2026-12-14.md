# Fase 1/3 (2026-12-14): recursos, pendientes y el margen que queda para EDIT

Clase de evidencia: **ELF AC791N** (`target.yml`). Las cifras de host y de emulador se dicen como tales y
no se mezclan.

## 1. Entrada

`main` en `52dea2ec` (v3.4.27). `tools/local_session.sh --check`: árbol limpio, `main`, clang de
`~/.qg-tools`, `AC79_SDK` y toolchain pi32v2 **ausentes** en este host (bloqueado, no falso): toda medición
de firmware sale de CI.

Pendiente heredado número uno: la release de v3.4.27 (paquete, etiqueta y Release). `target build` del
commit: **success**. `release package` y `host tests`: en ejecución al cerrar esta fase.

## 2. XIP: lo que se recuperó y lo que queda

Medido en el run 49230037559 (job de AC791N), commit `6a3bfa96`:

| Módulo | Antes | Después | Margen |
|---|---:|---:|---:|
| `ui (the rest)` | 132 642 | **132 606** | +194 |
| `core + unattributed` | 59 934 | **59 886** | +514 |
| `graph (the pages)` | 116 284 | 116 284 | +716 |
| `usb + midi` | 4 180 | 4 180 | +24 |
| `graph + sequencer` | 66 672 | 66 672 | +528 |
| `fx + slicer` | 26 412 | 26 412 | +88 |

Total devuelto en código: **84 B** (36 en `ui`, 48 en `core`), con `hint_tag()`: `cv_free_hint` y
`head_hint_w` abrían la pista de keycap con el mismo bloque de ocho líneas.

Ventana de XIP del último build completo: **5 316 B libres** de 585 728. El objetivo de esta fase (≥ 8 192)
no se alcanzó: faltan 2 876 B.

## 3. Regiones de RAM: lo que se miró, con su tamaño

Del mapa de enlace (`.bss` 92 680 B, `.pool` 311 200 B, `.lowbuf` 29 144 B):

| Símbolo | B | Qué es | Por qué no se toca |
|---|---:|---|---|
| `trk` | 10 040 | el estado de las seis pistas | es el formato de proyecto: cambiar el diseño rompe proyectos guardados |
| `WT_GEN` | 6 192 | tablas generadas del motor de wavetable | las lee el motor en audio; generarlas por bloque cuesta CPU del bloque |
| `upf` | 3 728 | buffer de preset/proyecto | su vida se solapa con la de `gen_keep` en el guardado; sin prueba de no solape no se fusiona |
| `gen_keep` | 2 176 | patrón generado (undo de GEN) | ídem |
| `abuf` | 2 048 | buffer de audio | no se toca |
| `hc_tab` | 1 032 | tabla de Huffman | ya se redujo a dos ranuras en v3.4.3 (516 B de RAM) |
| `song_idx` | 1 320 | índice de canción | persistido |

Objetivos de la fase en RAM: libre **4 696** de 6 144 (faltan 1 448), POOL **9 312** de 10 240 (faltan
928), LOWBUF **3 624** de 4 096 (faltan 472), RAMTEXT 2 048 libre. Ninguno se alcanzó y no se movió ningún
buffer: no hay una fusión demostrada, y una fusión por suposición es la que la política prohíbe.

## 4. La palanca grande que existe y no se tomó

`TP` + `GP` (las tablas de parámetros) empaquetadas en LZ4 dan **2 113 B de XIP** y cuestan **3 232 B de
`.bss`**: dejaría la RAM en ~1 464 B libres. Está medido desde v3.4.4 (`docs/FASE_3_5_XIP_2026-12-03.md`
§4) y no se tomó porque empeora la región más apretada. Esta fase tampoco la toma: el objetivo es margen
para EDIT, no cambiarlo de sitio.

## 5. Barridos nuevos de este día

- Bloques de 3, 4, 5 y 6 líneas repetidos en todo `firmware/src`: 16 grupos de 5 líneas y 13 de 6, todos
  dentro de un mismo archivo y **de datos**, no de código: los cuatro `{0x0f, 0, 0, 0, 0, 0, 0, 0}` de las
  pools de percusión (32 B de constantes) y bloques de `eng_analog.c` que ya comparten su macro. No hay un
  bloque de código copiado entre archivos más grande que el de `hint_tag`.
- Duplicados de función (`xip_audit` con el destino de cada `call` incluido): **0 B**. Los cinco pares que
  el informe anterior listaba son dos primitivas distintas.
- Constantes grandes: `LZ4_TAB_BLOB` 27 014, `PRESET_BLOB` 7 245, `GENRE` 2 548, `PN_PACK` 2 051. Son
  contenido ya comprimido o de formato (comprimirlas otra vez está medido en ~100–500 B a cambio de
  `.bss`), y `GENRE` es una tabla de estructuras con números, no texto que se pueda empacar a 6 bits.

## 6. Margen disponible para las fases 2 y 3

| Región | Libre hoy | Para qué alcanza |
|---|---:|---|
| `graph (the pages)` | 716 | dos gráficos de EDIT pequeños (~350 B cada uno) |
| `ui (the rest)` | 194 | un tercio de un gráfico; **es el cuello** |
| `XIP (app)` | 5 316 | 2 gráficos medianos, no los diez |
| `usb + midi` | 24 | nada nuevo; cualquier función allí lo pasa |
| RAM | 4 696 | no hay arena nueva; cualquier buffer tiene que salir de otro |

Con esto, la fase 2 puede entrar con **un** gráfico de EDIT medido (por ejemplo EDIT 1 con sus ocho
parámetros) y no con los diez: el presupuesto no da para más sin liberar `ui` o sin rehacer un dibujante
grande, que es trabajo de una fase propia.
