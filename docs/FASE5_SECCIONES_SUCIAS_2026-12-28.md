# Las cuatro secciones sucias A/B/C/D: probadas, todas las combinaciones

Fecha: 2026-12-28. Clase de la evidencia: **HOST** (x86-64, llvm-mingw, `tests/persistence_test.c` sobre el NOR
simulado). Nada de esto es una lectura de la unidad.

## 1. Qué se probó

El pendiente decía: *"cuatro secciones sucias a la vez sin perder datos"*. Hasta hoy la suite solo ejercitaba una y
dos; el resto era una conclusión de lectura de código. Ahora hay una prueba por cada máscara:

`tests/persistence_test.c`, `dirty_all_test()` — para **mask 0..15**:

1. se guarda cada sección del mask con contenido propio (`P_SLEN = 20 + k`, así A=20 … D=23) por el mismo camino
   que usa el atajo `SK_STORE` (`section_store(k)`);
2. se exige `live.dirty == mask` **exacto**: ni un bit de más ni de menos;
3. `song_poll()` con el transporte detenido escribe cada sección sucia;
4. se lee cada objeto del NOR con `st_load` y se compara el contenido con `proj_import`: cada sección vuelve con
   **su** valor, y las que no estaban en el mask no se escribieron (`st_load <= 0`).

Resultado: **16 de 16 verdes**, y el caso de fallo:

5. cuatro sucias, la primera escritura falla (`fail_after = 0`): el bit de esa sección sigue sucio, las cuatro
   siguen íntegras en RAM, y el siguiente `song_poll()` las escribe todas. Verde.

Salida: `persist: dirty 0000 … dirty 1111 ok`, `a failed write keeps its section dirty and the retry loses nothing
(all four dirty) ok`, `persistence test passed`.

## 2. Qué garantiza el protocolo (leído en el código y ahora probado)

- `section_store(s)` (song_main.c) empaqueta la música en `proj_wire`, la copia a `proj_slot[s]` (`.noinit`, sobrevive
  a un reset) y sube el bit `s` de `live.dirty`. No escribe flash: puede correr con el transporte andando.
- `song_poll()` (main loop, transporte detenido) recorre los cuatro bits y llama `st_save(proj_obj(k), …)`; el bit se
  baja **solo** si esa escritura salió bien, así que un fallo deja exactamente esa sección sucia para el siguiente
  intento.
- `song_flush()` (el camino de apagado/espera) recorre los cuatro y devuelve error al primero que falla; los bits se
  limpian al final solo si todos salieron bien.

Con eso, cuatro sucias a la vez **no pierden datos**: la copia viva está en `.noinit` y la escritura es por sección.

## 3. Memoria: lo que se puede liberar y lo que no, medido

`proj_slot` son **4 × 3 840 B = 15 360 B** de los 15 696 B de `.noinit` (44 B libres hoy). Las dos vías para bajar de
cuatro residentes están cerradas por la propia función del equipo, y ahora está probado, no supuesto:

- con **menos de cuatro residentes**, guardar A, B, C y D mientras suena (el atajo `SK_STORE`, y el generador, que
  escribe hasta cuatro en una pasada) obliga a descartar una sección antes de que el transporte se detenga: eso es
  perder trabajo, y es exactamente lo que las cinco comprobaciones rojas de la pasada de dos residentes veían;
- una sección **no se puede escribir en flash mientras suena**: la escritura bloquea el NOR y corta el audio, y por eso
  el diseño difiere hasta la parada.

Lo que sí cabe, y queda medido para la próxima pasada: **guardar las copias sucias en forma empaquetada o por páginas**
en lugar del registro entero de 3 840 B. El registro tiene los campos usados al principio y un bloque fijo al final
(`PROJC_PFX_OFF`, `PROJC_DX_OFF`, el nombre en `PROJ_STORE_OFF`), con huecos de ceros en medio: un caché por páginas de
512 B con tabla de presencia solo pagaría lo que cambió. Ese es el trabajo que libera NOINIT de verdad; no se hizo, y
no se declara.

**Medición de esta pasada: 0 B liberados.** No se tocó el tamaño de `proj_slot` porque ninguna reducción es compatible
con cuatro sucias sin cambiar la representación. Preferí eso a dejar una sección sin leer.

## 4. Pendientes que pasan

1. Caché por páginas de 512 B con tabla de presencia y hash por bloque (la variante C de `FASE2_NOINIT_PROJECT_CACHE.md`),
   medida por página antes de bajar `PROJ_RES`.
2. `song_flush()` todavía reescribe las secciones ya escritas si una posterior falla; es inocuo (mismo contenido) pero
   gasta un ciclo de borrado. Un bit por sección en vez de un `live.dirty = 0` final lo evita.
3. La página roja sigue sin imprimir la familia del cuelgue (`cr_family()`), y el módulo `core + unattributed` sigue
   +74 B sobre su cap: ese es el primer trabajo del próximo turno.

## 5. El caché por páginas de 512 B: la aritmética, antes de escribirlo (2026-12-28, misma sesión)

Se pidió el caché por páginas de 512 B con tabla de presencia. Antes de tocar `proj_slot` se midió el registro que
tendría que trocear, y la conclusión es la misma para cualquier versión sin pérdida de datos:

- `project_store_t` = **3 840 B** por sección; en páginas de 512 B son **7,5**, o sea **8 páginas** por sección (la
  última paga 256 B de relleno, así que **7 páginas de 512 B y una de 256 B** cubren el registro exacto).
- Cuatro secciones sucias a la vez (la función del equipo: `SK_STORE`, el generador, `project_clear`) son **32
  páginas** en el peor caso, y ese peor caso es real: una sección recién generada cambia sus siete páginas.
- 32 × 512 = **16 384 B**, contra los **15 360 B** de los cuatro registros de hoy. Un caché que pueda sostener las
  cuatro secciones sin pérdida es **1 024 B más grande**, no más chico.

Lo que sí ahorra, y es lo único que puede: las páginas que son **todas cero** no ocupan ranura (el registro tiene
huecos de ceros entre `PROJC_PFX_OFF`, `PROJC_DX_OFF` y el nombre, y el prefijo empaquetado no llega al final del
espacio). Eso mejora el caso típico y **no** el peor, y un caché cuya corrección depende de que el peor caso no
llegue es exactamente la promesa que estas pruebas existen para impedir: cuatro secciones sucias sin perder trabajo.

Las dos formas de que el caché sí baje `NOINIT`, y por qué ninguna se hizo en esta pasada:

1. **Acotar `live.dirty`** (escribir en el acto la sección que se abandona con el transporte detenido, que es el
   protocolo del §5 de `docs/FASE2_NOINIT_PROJECT_CACHE.md`). Con dos secciones vivas el caché *puede* bajar de
   15 360 B, pero el cambio de protocolo toca `project_clear`, el cambio de canción y el generador; las cinco
   comprobaciones que fallaron con dos residentes son su lista de requisitos.
2. **Guardar solo páginas no nulas** con una cota declarada y probada, y decir en voz alta qué pasa cuando la cota
   se llena. Elegir la cota midiendo cuántas páginas no nulas tiene un registro real es el paso previo, y esa
   medición no se hizo en esta sesión.

**Medición de esta pasada: `NOINIT` antes = 15 652 / 15 696 B (44 libres), después = igual: 0 B.** No se cambió la
representación de `proj_slot` porque ninguna variante sin pérdida entra en la ventana, y `dirty_all_test` sigue
verde con las 16 máscaras y el caso de la escritura fallida (que además tenía un `ok` sin inicializar y ahora lo
tiene: la comprobación estaba en rojo por esa lectura indefinida, no por el protocolo).
