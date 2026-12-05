# FASE 5 — inventario de lo que ya existe, y por qué esta sesión no cierra la medición

2026-12-05. Este documento es un inventario de código, no una medición: cada fila dice dónde está la capacidad
en el árbol y en qué estado la encontré. Donde digo "existe" quiero decir "la leí en el código"; donde digo
"medido" no hay nada, porque esta sesión **no** produjo una medición válida (lo cuento al final, con el error
concreto, para que la próxima no lo repita).

## 1. Notas más largas que un paso (la petición principal)

Todo lo que la fase pide como base **ya está en el código**:

| capacidad | dónde |
|---|---|
| patrón de hasta 64 pasos, por pista | `NSTEP 64` (`core.h:182`), longitud en `P_SLEN` |
| duración de una nota dentro del paso, 0..15/16 | `step_dur`/`step_set_dur` (`core.h:789-801`), bits 5-7 y 2 de `flags`, grabada al note-off (FASE 4) |
| nota que atraviesa pasos | `ST_TIE` + `seq_step()`: la rama TIE mantiene `seq_hold` y corre el `seq_off` (`seq.c` ~1686-1725) |
| nota que atraviesa el loop del patrón | el mismo mecanismo, porque el TIE de un paso mira el siguiente con `% len` |
| visualización de la nota que cruza | `tie_span()` (`seq.c:1588`) |
| secciones y cadena | `song_chain.c`, `sec_stage`, `chain_tick()` |
| acordes por paso | `step_t.note[4]` y `n` (hasta 4 notas por paso) |

Lo que **no** hay que inventar: una "nota de 64 pasos" no es un patrón de 64 pasos, y el árbol ya distingue
las tres cosas (longitud de patrón `P_SLEN`, duración de nota `ST_DUR`/TIE, longitud de canción en la cadena).

Lo que **falta** de verdad, y es interfaz, no motor: edición cómoda del final de una nota larga (hoy se hace
poniendo TIEs uno a uno), y una vista que dibuje la nota que cruza el límite de patrón/sección.

## 2. Grabación y timing

Existe: grabación de duración real al note-off (`step_dur`), humanize de tiempo/velocidad/gate
(`hum_rnd`, `HUM_TMAX` = hasta 30 ms tarde al 100 %, `seq.c` ~1675), cuantización (`P_QUANT`, `QN_*`),
swing (en `gen.c`/`seq.c`), MIDI clock (`midi_clock.c`), overdub y modo libre (la grabación late el paso
actual, no cuantiza al vuelo). No verificado en esta sesión: continuidad de tempo en un cambio a mitad de
compás, y edición que no toque eventos vecinos.

## 3. Organización musical

Existe: cadenas y secciones (`song_chain.c`), ratchet/accent/slide (`SF_RATCH`, `SF_ACCENT`, `SF_SLIDE`),
probabilidad por paso (`step_chance`), componentes por paso (`comp`/`comp2`), motion.

## 4. Herramientas de creación de sonido

Existe: A/B (`ab_snd_t`, `morph.c`, `ui.c`), macros (`mod.c`, `params.c`), motion recorder (`motion_capture`,
`tests/motion_test.c` lo cubre), dados/azar (`part_dice`), copia de patrones (`pat_load`).

No encontrado con ninguna de sus formas: **INIT PATCH**, **MSEG**, **LFO Shape Designer**. "Sound lock"
aparece sólo como texto en `gen.c`; no hay un `P_SLOCK` ni equivalente. Antes de implementarlos hay que
decidir cuánto de cada uno cabe en los 2 ids de parámetro libres (`P_COUNT` 125 de 127, ver
`docs/FASE3_RECURSOS_2026-12-05.md`).

## 5. Funciones adicionales (históricas)

MIDI Learn y Quantum Tuning no los busqué con el detalle suficiente como para afirmar nada: quedan como
pendiente explícito, no como "no existe".

## 6. La medición que esta sesión NO produjo, y por qué

Intenté cerrar §1 con una prueba de duración real (`tests/seq_long_test.c`): arma una cadena de TIEs, corre el
secuenciador y el camino de audio bloque a bloque, y cuenta los bloques con voz activa. La borré en vez de
commitearla, porque **no medía lo que decía medir** y sus números se contradecían entre corridas:

- Contar `V(t,k).active` sin renderizar el bloque mide una voz que nunca se libera: la primera versión leyó
  todas las notas como "dura toda la corrida".
- La longitud del paso **no es una constante a suponer**. La escribí tres veces (4 410, 8 820 y una deducida
  de una corrida anterior) y las tres estaban mal: la misma nota de 17 pasos salió 6,0, 34,3 y 16,4 pasos en
  tres corridas. La única fuente válida es `step_samples(t, div_samples(t->p[P_SDIV]), 0)`, y aun usándola el
  número no cuadró.
- La última corrida además tenía un error mío de armado: con `len` 16 y una cadena de 32 pasos, el lazo
  escribía un TIE encima del `ST_NOTE` del paso 0 y el patrón quedaba sin notas (0 voces, 0,0 pasos).

Conclusión honesta: **no afirmo que las notas largas duren lo que deben ni que no lo duren.** El código tiene
todo el mecanismo; la prueba que lo demostraría quedó a medio escribir y la próxima sesión la empieza por el
paso 1 de la lista siguiente, no desde cero.

## 7. Lo primero que hace la próxima sesión

1. Escribir la prueba de duración con `step_samples()` desde el principio, y **antes** de medir nada, imprimir
   `step_frames` y la duración esperada en bloques de un solo paso: si eso no da exacto, el resto del test no
   vale nada.
2. Un caso por archivo de test, no cinco en un lazo: el error de armado del paso 0 no se vio porque el lazo
   reutilizaba el mismo patrón.
3. Sólo entonces: la edición cómoda del final de nota y la vista de nota que cruza, que es lo que de verdad
   falta de §1.
