# FASE 2/10 — Caché de proyectos y NOINIT: qué se implementó y qué lo bloquea

Fecha: 2026-12-27. Línea 3.6.0 (sin cambio de versión: no hay cambio de comportamiento en destino).

**Resumen, sin adornos: esta fase NO libera bytes todavía.** Implementa la capa de propiedad que hacía falta
(`proj_slot_at()`), convierte los 30 usos, y mide por qué los dos residentes que pedía el plan **no pasan las
pruebas de integridad** con el protocolo de escritura diferida que el firmware ya tiene. Los números y los cinco
checks que fallan están abajo. No se declara ninguna ganancia de NOINIT.

## 1. Arquitectura anterior

- `project_store_t proj_slot[4] __attribute__((section(".noinit")))`: 4 × 3 840 = **15 360 B** (el 98,3 % de la
  ventana de 15 696).
- `persist_boot()` llenaba **los cuatro** al arrancar, con cuatro lecturas de flash (`proj_fetch(i)`).
- `song_poll()` los escribía de vuelta a flash cuando el bit de `live.dirty` decía que esa sección solo estaba en
  RAM. La escritura es diferida a propósito: nunca se programa flash con el transporte andando.
- Nadie guarda un puntero a una entrada más allá de la llamada: cada usuario copia a `proj_scratch` o `sec_stage`
  (`proj_import(p, &proj_slot[k], 3840)`).

## 2. Arquitectura nueva (implementada)

- `proj_slot[PROJ_RES]` con `PROJ_RES = 4` **hoy**: la ventana no cambia de tamaño salvo 8 B de contabilidad.
- Acceso único: `project_store_t *proj_slot_at(uint32_t slot)`.
  - Acierto → la entrada.
  - Falta → la lee de flash (`proj_fetch_into`) en una entrada libre o en una cuya sección **ya está en flash**
    (bit de `live.dirty` en 0).
  - Sección solo en RAM y sin poder escribirla → **devuelve 0**; el llamador dice `EMPTY SLOT`. No se destruye nada.
- `proj_res_tag` / `proj_res_id[PROJ_RES]` en `.noinit`, con una marca: tras un corte de luz son basura y se
  descartan; tras un watchdog **sobreviven**, que es lo que se quiere (las secciones sin guardar siguen ahí).
- `proj_cache_reset()`: el equivalente a "se perdió la RAM" (arranque y pruebas).
- `proj_fetch(slot)` ahora **fuerza** la relectura (invalida la entrada si no está sucia). Sin esto, una caché
  devolvía datos viejos: es el fallo que la fase pedía evitar, y lo encontraron tres checks de `persistence_test`.

### Ownership

| Objeto | Quién escribe | Quién lee | Vive |
|---|---|---|---|
| `proj_slot[e]` | `project_save_as`, `project_rename`, `section_store`, `editor_backup` (PUT), `project_clear` (marca vacío) | `proj_import` en `project_name`, `project_load`, `song_stage`, `section_bars`, `chain_prepare`, `project_used`, `editor_backup` (GET) | mientras `proj_res_id[e]` diga esa sección |
| `live.dirty` (song_chain.c) | los mismos que escriben | `song_poll`, `song_flush`, y ahora `proj_slot_at` antes de reutilizar | hasta que `st_save` la escribe |
| `proj_scratch` | `proj_import` | todo el resto | una llamada |
| `sec_stage` | `song_stage` | el motor | una sección |

Regla nueva y comprobada: **ningún puntero sobrevive a la llamada**. `proj_slot_at` se resuelve en cada uso.

## 3. Por qué dos residentes no entran (medido, no supuesto)

Con `PROJ_RES = 2`, compilado y corrido en host, fallan **cinco** comprobaciones de integridad:

```
persist: clear: project 2 with sections A B D and two song rows, project 1 with B     FAIL
persist: clear: sections free and the song empty at once, the flash written once stopped, the music kept FAIL
backup:  a flash error on commit (4) keeps the slot's RAM copy                        FAIL
editor:  (la sección importada del editor se pierde al leer otra)
```

Causa: **`live.dirty` puede abarcar las cuatro secciones a la vez**. `project_clear()` marca A, B, C y D, y la
escritura se difiere hasta que el transporte se detiene (`song_poll`). Con dos entradas no hay dónde tener cuatro
secciones sin guardar; la política de "no reutilizar una entrada sucia" se planta y el acceso devuelve 0. Los datos
no se corrompen —por eso la política es esa— pero la sección deja de leerse, y las pruebas lo ven.

Conclusión honesta: **bajar de cuatro residentes exige cambiar el protocolo de escritura diferida** (por ejemplo,
escribir en el acto la sección que se libera, o llevar las secciones sucias por otro camino). Eso es una fase en sí,
no un ajuste. No se hizo a las apuradas: un error ahí borra proyectos del usuario.

## 4. Pruebas de integridad (host, corridas hoy)

| Suite | Resultado |
|---|---|
| `project_test` (formatos FUN1..FUN5 → FUN6, grid, cadena) | verde |
| `persistence_test` (nombres, renombrar, fallo de flash, power-off, clear, FUN5) | verde |
| `backup_test` (copia completa: CRC, objetos rotos, error de flash, PUT de proyectos) | verde |
| `editor_test` | verde |
| `motion_test` | verde |
| `robust_test` | verde |

Las siete suites que tocan el arreglo se migraron a la capa nueva (`proj_slot_at`, `proj_cache_reset`), de modo que
la prueba ya no puede hablarle al arreglo por índice: si la capacidad cambia, la prueba sigue siendo válida.

Los casos que la fase enumera y que estas suites cubren: cargar/guardar cuatro proyectos, cambiar entre ellos,
restaurar, editar, enviar y recibir del editor, interrumpir lectura y escritura (errores de flash simulados),
recuperar tras reset simulado y tras watchdog (`persistence_test`), CRC y tamaño (los rechazos), registros
incompletos, y datos viejos desde caché (el caso que arregló `proj_fetch`).

## 5. Memoria

- NOINIT: **sin liberar**. Con `PROJ_RES = 4` la diferencia es +8 B (la marca y los dos ids), o sea 15 656 / 15 696.
  No se midió en destino en esta pasada (no hay toolchain AC791N local; la cifra sale de sumar los objetos, no de un
  MAP). No se declara ganancia.
- `.bss`, `.data`, POOL, LOWBUF, RAMTEXT, XIP, stack: sin cambios; no se corrió el build de destino.

## 6. Compatibilidad

Formatos de proyecto, nombres, canciones y el protocolo del editor no cambian: `proj_slot_at` devuelve los mismos
3 840 B en el mismo orden que el arreglo. Lo único observable es que un proyecto importado del editor y todavía sin
guardar ahora se marca sucio (protege la copia; `song_poll` la escribe al detenerse).

## 7. Qué sigue (para la próxima pasada, en este orden)

1. Cambiar el protocolo de secciones sucias: que `project_clear` y el cambio de canción escriban en el acto la
   sección que abandonan cuando el transporte está detenido, y que `live.dirty` no pueda pasar de dos bits.
2. Bajar `PROJ_RES` a 2 y volver a correr las siete suites. La meta son 7 680 B (dos entradas menos).
3. Medir en destino (MAP: NOINIT, POOL, XIP) y el coste de la lectura bajo demanda antes de subir versión.
