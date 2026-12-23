# Margen de `graph (the pages)` y `ui (the rest)`: lo medido, incluido lo rechazado

Fecha: 2026-12-23. Clases de evidencia: `[ELF]` (artefacto `ac791n-*` de CI del commit que se nombra) y
`[HOST]`. **No hubo unidad FM-1.** Toda cifra de bytes sale de `budget.json`, que `target.yml` publica
como artefacto `resources-<sha>` del propio build.

## Estado de partida, medido en el build de destino

Commit `d9217c34` (artefacto `resources-d9217c34…`, run 51259493050):

| Ventana / modulo | usado | tope | libre |
|---|---|---|---|
| `graph (the pages)` | 116 952 | 117 000 | **48** |
| `ui (the rest)` | 132 790 | 132 800 | **10** |
| XIP (area de app) | 580 480 | 584 306 | 3 826 |

## `graph (the pages)`: no queda codigo repetido, y esta medido

Se barrio el desensamblado del artefacto (`.dis` del build, 205 funciones con simbolo propio atribuidas
a los ficheros de ese modulo, 105 850 B de `.text`) buscando secuencias de instrucciones identicas
entre funciones, con los operandos absolutos normalizados:

- la tirada identica mas larga son **26 B**, y esta **dentro de una sola funcion** (`scl_quality`), que
  son los dos brazos de un `if` con la misma cola; el compilador ya la comparte por tail-merge;
- no hay ningun bloque identico repetido **entre** dos funciones del modulo;
- tampoco hay dos tablas `.text` con el mismo contenido (hash de los 1 500 simbolos de datos del ELF).

El recorte de la pagina de fallo (v3.5.45) dio 22 B y la ventana sigue con 48. Un recorte mas de este
modulo tiene que venir de una decision de contenido (una fila, una animacion, una pagina), no de
extraer codigo repetido: **no hay**. Se dice aqui en vez de presentar como ahorro un cambio que mueve
codigo de sitio.

## `ui (the rest)`: dos intentos reales, los dos rechazados por la medida

La duplicacion que si existe esta en `firmware/src/ui_input.c`: `midi_leds()` y `voice_leds()` recorren
los mismos 27 keys con la misma mascara `seen[]` de 128 bits y la misma regla ("solo la tecla mas baja
de cada nota"), y solo cambia una lectura por tecla. Se probaron las dos formas posibles de unificarla,
y las dos se midieron en el build de destino:

| Intento | Commit | `ui (the rest)` | delta | Veredicto |
|---|---|---|---|---|
| Una pasada que escribe `uint8_t key[27]` y dos lectores | `6849a333` | 132 884 | **+94** (84 sobre el tope) | revertido |
| Una sola pasada con `have ? bitmap : midi_note_held()` | `a5e6bea8` | 132 896 | **+106** (96 sobre el tope) | revertido |

Por que crece: en las dos copias el compilador ve la lectura como constante (una calcula
`midi_note_held`, la otra un bit de `have`) y la pliega dentro del bucle; el cuerpo compartido emite
las dos ramas y ademas el ternario cuesta por tecla. La duplicacion es **mas barata** que el cuerpo
unico en este compilador. Los dos intentos dejaban `tests/kb_unique_test.c` probando la equivalencia
(20 000 mapas aleatorios) y `ui_test` en verde (`ui: all passed`), pero un test verde no paga 84 B en
una ventana de 10.

Los dos commits estan revertidos (`024409ad`, y el revert del segundo): el arbol queda otra vez con el
codigo de `d9217c34`, cuyo build de destino es verde (artefacto de arriba).

## Lo que esto deja dicho

- `ui (the rest)` tiene **10 B** libres y no tiene duplicacion extraible que gane bytes. Para moverla
  hace falta quitar o simplificar algo visible.
- `graph (the pages)` tiene **48 B** y tampoco tiene codigo repetido.
- Cualquier cambio que se proponga para esas dos ventanas debe traer su `budget.json` antes/despues,
  como estos. Un ahorro estimado en el fuente no es un ahorro: los dos intentos de arriba parecian
  ahorros y costaron 94 y 106 B.
