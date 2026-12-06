# De dónde puede salir más XIP (medido sobre el ELF de v3.3.17)

Estado tras el recorte: **`.text` 576 280 B**, imagen XIP 581 072 B, **3 234 B libres** (piso 2 560 → **+686**,
ideal 4 096 → −862, aceptado con razón en `tests/xip_snapshot.json`). El recorte de `graph_analog_flt` devolvió
**348 B** (540 → 206 B de función; los 14 B restantes son las cadenas y llamadas de los rótulos).

Lo que el auditor encuentra hoy, y qué costaría cada cosa:

| vía | bytes | qué exige | por qué no está hecho |
|---|---|---|---|
| funciones duplicadas (mismo flujo de instrucciones) | **368** en 12 pares | fusionar cada par en una función y llamarla desde ambos sitios | cada par son módulos distintos con estado propio; el ahorro por par es 16–64 B y una llamada cuesta 4–8 B, así que el neto es de decenas de bytes por un cambio que toca audio o dibujo. `mut_rr`/`grr`/`dk_rr` usan **RNG distinto**, y los `*_rr` de 64 B son el premio gordo y el más arriesgado |
| ventanas de constantes repetidas `N_CLEN` ↔ `N_FM6_ALG` | **192** (128 + 64) | fusionar los arrays de punteros | las cadenas ya están deduplicadas por el compilador; lo que se repite es el array de punteros, y fusionarlo pide una indirección en tiempo de ejecución (más código del que ahorra) |
| `fx_eq_sqrt_gain_q24` / `fx_eq_gain_q24` | 32 | una función con la tabla por parámetro | son la misma instrucción con **tablas distintas** (`EQ_A_Q12` vs `EQ_SQRT_A_Q12`): fusionar introduce un argumento en la ruta del EQ maestro |
| código inalcanzable | 0 | — | los tres casos reales se retiraron en v3.3.6/v3.3.10 (1 728 B medidos); no queda ninguno |
| tablas grandes (`PRESET_BLOB` 7 245 B, `GENRE` 2 548 B, `PN_PACK` 2 461 B) | — | empaquetar o generar en tiempo de ejecución | son datos de preset ya compactos; recomprimirlos cambia el formato de proyecto/preset y rompe compatibilidad |
| `PAGES` 1 104 B, `ICON_MAP` 1 088 B, `PITCH_OCT` 768 B, `BASS_ARCH` 768 B | — | quitar entradas muertas | hay que demostrar entrada por entrada que ninguna ruta las lee; es trabajo de auditoría con prueba, no un recorte a ciegas |

Conclusión honesta: el XIP ya no tiene bolsas grandes. Lo que queda son **decenas de bytes por fusión** y una
sola vía estructural (las tablas), que no es un recorte sino un cambio de formato. Las 3 234 B libres dan margen
para el próximo cambio de UI sin tocar nada de esto.

## Lo que sí se hizo en esta entrega

- `graph_analog_flt`: fuera la segunda curva por píxel (217 `cv_line_t` menos por frame) y los dos rótulos con sus
  cinco cadenas → **−334 B** de función, **−348 B** de `.text`, **+348 B** de XIP libre.
- El sitio público volvió a publicarse: el preflight de `pages` trataba un **403** como "Pages deshabilitado" y
  fallaba en todos los runs desde v3.3.9, dejando el sitio en v3.3.8. Corregido (sólo un 404 significa apagado),
  `pages` en verde y el origen en vivo sirviendo **v3.3.17** (emulador, instalador y `versions.json`).
