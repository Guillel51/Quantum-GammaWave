# FASE 2/10 — Caché de proyectos y NOINIT: lo medido, y por qué no entra

Fecha: 2026-12-27. Línea 3.6.0 (sin cambio de versión). El código de esta fase se escribió, se probó y se
retiró: **no libera bytes y ponía dos ventanas en rojo**. Los dos caminos que el plan pedía quedan medidos y
cerrados con su número. Aquí está el porqué, y qué hace falta para abrirlos.

## 1. Arquitectura anterior (la que sigue)

- `project_store_t proj_slot[4]` en `.noinit`: 4 × 3 840 = **15 360 B**, el 98,3 % de la ventana de 15 696.
- `persist_boot()` los llena los cuatro al arrancar (cuatro lecturas de flash).
- `song_poll()` los escribe a flash cuando el bit de `live.dirty` dice que esa sección solo está en RAM. La
  escritura es diferida a propósito: nunca se programa flash con el transporte andando.
- Nadie guarda un puntero a una entrada más allá de la llamada: cada usuario copia a `proj_scratch` o `sec_stage`.

## 2. Lo que se implementó y se midió (commit 3d1647f2, retirado)

Una capa de propiedad, `proj_slot_at(slot)`: único acceso a las cuatro entradas (30 usos en `project.c`,
`song_main.c`, `editor_backup.c`), `proj_fetch()` forzando la relectura de flash (sin eso la caché devolvía datos
viejos: lo cazaron tres checks de `persistence_test`), `proj_cache_reset()` para "se perdió la RAM", y las siete
suites de host migradas para ya no hablarle al arreglo por índice.

Host, corrido: `project_test`, `persistence_test`, `backup_test`, `editor_test`, `motion_test`, `robust_test`,
`ui_test` (`ui: all passed`) — **verde** con la capa puesta.

Build AC791N (clase: build de destino en CI, job `AC791N build + memory budgets + manifest`, run 52175834112):

```
window                 used   budget     free  reserve   state
  ui (the rest)           133064 / 132890 B    -174  FAIL
  storage + ota            19788 /  19600 B    -188  FAIL
```

La capa cuesta **348 B de código** y libera **0 B de NOINIT** (con cuatro residentes el costo es +8 B de
contabilidad). Dos ventanas duras en rojo sin ninguna ganancia no es un cambio: se retiró.

## 3. Por qué dos residentes no entran (medido, no supuesto)

Con `PROJ_RES = 2`, compilado y corrido en host, fallan **cinco** comprobaciones:

```
persist: clear: project 2 with sections A B D and two song rows, project 1 with B     FAIL
persist: clear: sections free and the song empty at once, the flash written once stopped, the music kept FAIL
backup:  a flash error on commit (4) keeps the slot's RAM copy                        FAIL
editor:  la sección importada del editor se pierde al leer otra
```

Causa única: **`live.dirty` puede abarcar las cuatro secciones a la vez**. `project_clear()` marca A, B, C y D y
la escritura se difiere hasta que el transporte se detiene. Con dos entradas no hay dónde tener cuatro secciones
sin guardar; la política de no reutilizar una entrada sucia devuelve "vacío" para no corromper nada, y las pruebas
lo ven. Los datos no se destruyen, pero la sección deja de leerse.

## 4. Ownership (para la próxima pasada)

| Objeto | Escribe | Lee | Vive |
|---|---|---|---|
| `proj_slot[e]` | `project_save_as`, `project_rename`, `section_store`, `editor_backup` PUT, `project_clear` | `proj_import` en `project_name`, `project_load`, `song_stage`, `section_bars`, `chain_prepare`, `project_used`, `editor_backup` GET | la sesión |
| `live.dirty` | los mismos | `song_poll`, `song_flush` | hasta el `st_save` |
| `proj_scratch` | `proj_import` | todo el resto | una llamada |
| `sec_stage` | `song_stage` | el motor | una sección |

## 4bis. Lo que cierra el camino de "menos de cuatro residentes" (2026-12-27, segunda pasada)

No es un artefacto de las pruebas: cuatro secciones sin guardar a la vez es **una función del equipo**.

- `ui_layer.c:481` — el atajo SK_STORE A/B/C/D llama a `section_store()` **sin condición de transporte**: el
  usuario puede guardar A, B, C y D mientras suena.
- `song_main.c` — `section_store()` lo dice en su propio comentario: "RAM at once (playing too), flash once
  stopped (song_poll)".
- `gen.c:1278` y `gen.c:1384` — el generador escribe A y hasta tres secciones más en una sola pasada.

Con cuatro secciones sucias posibles, un caché de dos entradas no puede cumplir la promesa "tu trabajo no se
pierde". Por eso el único camino real de NOINIT es la **variante C** (caché por bloques: una sección sucia ocupa
solo los bloques que cambiaron), y no "menos residentes". Cualquier intento de bajar `PROJ_RES` sin eso pierde
o deja de leer una sección, y eso ya está medido arriba.

## 5. Los dos caminos que quedan, en orden

1. **Protocolo de secciones sucias primero.** Que `project_clear` y el cambio de canción escriban en el acto la
   sección que abandonan cuando el transporte está detenido, y que `live.dirty` no pueda pasar de dos bits. Sin
   eso, cualquier capacidad menor que cuatro pierde o deja de leer una sección. Es una fase en sí: escribir flash
   en el lugar equivocado borra proyectos.
2. **Caché por bloques (variante C).** Partir `project_store_t` en páginas de 512 B con una tabla de presencia:
   el ahorro sería proporcional a lo que se toca, no a la sección entera. Necesita medir el coste de lectura por
   página y demostrar que un bloque a medio escribir se detecta por hash.

Después de cualquiera de las dos: bajar `PROJ_RES`, correr las siete suites, y recién entonces medir NOINIT,
POOL y XIP en el ELF de destino antes de subir versión.

## 6. Pendientes que pasan a la fase siguiente

- NOINIT sigue en 15 648 / 15 696 (48 B libres). **No se liberó nada.**
- El guard del roll sigue fuera (necesita ~74 B en `ui (the rest)`).
- `proj_slot` sigue con cuatro residentes.
- No hay medición física: la unidad no contesta 0x12 y no se tocó (§3 de AGENTS.md).
