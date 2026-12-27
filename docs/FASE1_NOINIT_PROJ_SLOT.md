# FASE 1/10 — REDUCIR `proj_slot` EN NOINIT: DISEÑO Y CUANTIFICACIÓN (2026-12-27)

`.noinit` es la ventana más apretada del firmware: **15 648 de 15 696 B usados, 48 libres**, y `proj_slot` ocupa
**15 360 B** de eso. Este documento cuantifica qué se gana dejando menos proyectos residentes, qué cuesta leerlos
de flash, cómo se migra y qué pruebas lo sostienen. **No está implementado**: es diseño con números medidos y
estimaciones marcadas como tales.

## 1. Lo que hay hoy, medido en el ELF (`7c3ae386`)

| Símbolo | Bytes | Dónde | Qué es |
|---|---|---|---|
| `proj_slot` | **15 360** | `.noinit` | cuatro `project_store_t` de **3 840 B** cada uno: los proyectos 0 a 3, empaquetados y listos para usar |
| `proj_wire_u` | 3 840 | `.bss` | el proyecto en formato de cable, para guardar y cargar |
| `undo_st` | 3 840 | `.bss` | el estado de deshacer |
| `fm1_crash` | 96 | `.noinit` | el registro de cuelgue |
| `felucca_dbg` | 96 | `.noinit` | los latidos del loop y del audio |
| `fm1_cr_prev` | 16 | `.noinit` | el registro anterior (count, pc, rets, …) |
| libres | 48 | `.noinit` | lo único que queda para instrumentación nueva |

Los cuatro slots son residentes permanentes. La fuente de verdad **es la flash**: `proj_fetch()` (project.c:1458)
ya sabe leer un slot de flash, desempaquetarlo y dejarlo en `proj_slot[slot & 3]`. Es decir: el mecanismo de lectura
existe y se usa como recuperación; lo que no existe es un caché con desalojo.

## 2. Variantes y bytes que libera cada una

| Variante | Slots en RAM | `proj_slot` | `.noinit` usado | **`.noinit` libre** | Libera |
|---|---|---|---|---|---|
| **A** (hoy) | 4 | 15 360 | 15 648 | 48 | — |
| **B** | 3 | 11 520 | 11 808 | **3 888** | **+3 840** |
| **C** | 2 | 7 680 | 7 968 | **7 728** | **+7 680** |
| **D** | 1 | 3 840 | 4 128 | **11 568** | **+11 520** |

Recomendada: **C**. Con 7 728 B libres la instrumentación de la Fase 1/10 (96 B de registro nuevo o una palabra
más por diagnóstico) deja de ser una decisión de bytes, que es el objetivo real de liberar esta ventana. D deja
13 440 B de la ventana sin usar pero castiga cada cambio de proyecto con una lectura de flash.

## 3. Qué cuesta leer de flash, y dónde

Un fallo de caché cuesta, por slot:

1. `st_load(proj_obj(slot), &proj_wire, sizeof proj_wire)` — **3 840 B leídos** de la flash.
2. `proj_import()` — 3 658 B de código, validación y desempaquetado; `proj_pack()` — 1 490 B, para dejarlo listo.

**Medido**: los bytes leídos (3 840) y el tamaño de las funciones. **No medido**: el tiempo. No hay unidad a mano
con esta instrumentación y el emulador no modela la flash como la unidad. No se presenta como medido.

Cuándo se paga: al cambiar de proyecto desde SONG, al abrir un slot que no está residente, al cargar una canción
que referencia un slot que no es el actual (`song_main.c:123`), y en la exportación de backup
(`editor_backup.c:70`, que recorre los cuatro). En uso normal (un proyecto por sesión) el costo es **cero**: el
proyecto en uso es el que está residente.

## 4. Migración

El estado en RAM es un **caché**, no la fuente de verdad, así que no hay migración de datos entre versiones: un
`project_store_t` sigue siendo 3 840 B y su contenido no cambia. Lo que hay que construir es el caché:

1. **Etiqueta por slot residente**: `resident[slot]` = válido/ inválido, con el número de slot que contiene.
2. **Fijado (pinned)**: el slot en uso no se desaloja nunca. Sin esto, guardar en un slot desalojaría el que se está
   editando.
3. **Sucio (dirty)**: `live.dirty` (song_main.c:275) ya marca los slots con cambios sin guardar. Un slot sucio se
   guarda antes de desalojarlo, o no se desaloja; es la única forma de no perder un proyecto.
4. **Lectura de reemplazo**: en cada sitio que hoy usa `&proj_slot[k]` directo, un `slot_get(k)` que devuelve el
   puntero residente y, si no lo está, desaloja al más viejo no fijado y no sucio y llama a `proj_fetch(k)`.
5. **Arranque**: el caché arranca vacío; el primer `slot_get(0)` lee el proyecto 0 de la flash. El comportamiento
   visible es el mismo que hoy, que también lo lee al encender.

Riesgo principal y cómo se cierra: un `proj_slot[k]` usado como destino de escritura sin pasar por `slot_get()`
escribiría en un slot que no es el que se cree. Se cierra con el compilador: `proj_slot` pasa a `static` en
project.c y **solo** `slot_get()` y el caché pueden tocarlo; todo acceso que hoy lo toma de afuera se convierte en
una llamada, y el build falla si queda uno.

## 4bis. Medición de la política (simulación en host, no firmware)

`tests/proj_cache_sim_test.c` corre el modelo de la variante C —cuatro proyectos de 3 840 B, dos residentes, LRU,
con las reglas de fijado y sucio— y cuenta las lecturas de flash. Medido en host x86-64 (clang de `~/.qg-tools`),
con el patrón de cada slot verificado byte a byte contra la flash:

| Escenario | Lecturas de flash | Escrituras por desalojo |
|---|---|---|
| Sesión normal: encender, trabajar en 0, cambiar a 1 | **2** | 1 (el 0 sucio) |
| Recorrer los cuatro slots | **4** (una por slot) | 0 |
| Ocho pedidos del mismo slot | **0** nuevas | 0 |
| Edición sin guardar y desalojo | 1 | **1**, contenido conservado |
| Dos pasadas de una cadena con los cuatro | **8** | 0 |

Hoy, con cuatro residentes, esas cinco filas cuestan **0 lecturas**. La diferencia es el precio real de liberar
7 680 B de `.noinit`: dos lecturas de 3 840 B en una sesión normal, cuatro al recorrer los proyectos y ocho al
reproducir una canción que los referencia a todos en dos pasadas. Es **simulación de la política en host**: no mide
tiempo ni la flash de la unidad, y no dice nada del firmware, que todavía tiene cuatro residentes.

## 5. Pruebas que lo sostienen

Host, sobre la flash simulada que ya usan `project_test` y `backup_test`:

1. **Caché vacío**: `slot_get(k)` de los cuatro slots devuelve contenido idéntico al que dejó `st_save` (byte a byte,
   comparando `sizeof project_store_t`).
2. **Desalojo**: con 2 residentes y 4 slots usados, pedirlos en orden 0,1,2,3,2,0,1 da siempre el contenido correcto
   y la cantidad de lecturas de flash es la mínima (4 la primera vez, después una por cambio).
3. **Fijado**: el slot en uso nunca se desaloja; se fuerza el ciclo de los otros tres y se verifica que el fijado
   sigue siendo el mismo puntero y el mismo contenido.
4. **Sucio**: un slot con `live.dirty` puesto se guarda antes de desalojarse; el contenido que llega a flash es el
   que estaba en RAM, no el viejo.
5. **Backup completo**: `editor_backup` exporta los cuatro ids con el caché en cualquier estado (0, 1 o 2 residentes)
   y el resultado es idéntico al de hoy.
6. **Canción**: `song_main` que referencia los cuatro slots en su cadena (chain_config.row[i].slot) reproduce la
   misma secuencia de eventos con caché de 2 que con 4.
7. **Encendido sin caché**: cargar el proyecto 0 desde flash en el arranque deja el mismo estado observable que hoy.

## 6. Lo que este documento no dice

- No dice que el cambio esté hecho: no lo está.
- No dice cuánto tarda un fallo de caché en la unidad: ese tiempo no se midió.
- No cambia ningún tope: `.noinit` seguiría midiendo 15 696 B, con más libre dentro.

## 7. Orden de trabajo sugerido

0. ~~Modelo de la política en host~~: hecho, `tests/proj_cache_sim_test.c`, verde, con los números de §4bis.
1. `slot_get()` con `proj_slot` privado + las siete pruebas de §5 (sin cambiar el número de residentes todavía).
2. Bajar a 3 residentes (B): libera 3 840 B con un solo slot de desalojo, el caso más fácil de razonar.
3. Bajar a 2 (C) cuando la suite esté verde en B, y medir entonces cuántas lecturas hace un uso normal.
