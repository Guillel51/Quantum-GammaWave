# Release atestiguado: por qué falla su `host suite` (investigación 2026-12-30)

## 1. Resumen

El fallo **no es del entorno del constructor compartido** (`zvenson/fm1-build`) ni del presupuesto de CPU:
es un **verde falso de `host tests`** en este repositorio.

- `.github/workflows/c-cpp.yml` exporta siempre `GOLDEN_UPDATE`, con valor `'1'` o `'0'`.
- `tests/regress.c:1570` decide con `getenv("GOLDEN_UPDATE") != 0`, es decir, **cualquier valor no nulo
  activa la actualización**, incluido el literal `"0"`.
- Entonces `host tests` no compara los renders: reescribe `tests/golden.txt` en el runner y luego informa
  `0 changed`. El archivo reescrito no se commitea, así que el árbol sigue con la referencia vieja.
- El workflow `release` ejecuta la misma suite con `GOLDEN_UPDATE` **sin definir**; ahí `regress` sí compara,
  encuentra **1 render cambiado** y falla en `regression: golden renders, health, voices, CPU budget`.

La primera release roja es **v3.5.97** (run `52057212449`, job `160961760456`, 2026-12-27 04:32), justo
después del commit `2d68248f` que introduce el acotado de overflows de audio. La última verde es **v3.5.96**
(run `52042467539`). Desde v3.5.97 hasta v3.6.19 inclusive todas fallan igual; v3.6.9 es solo una de ellas
(la investigación pedía «desde v3.6.9», el inicio observado en los runs es v3.5.97).

La corrección no necesita tocar el workflow compartido, ni umbrales de CPU, ni debilitar ningún gate.

## 2. Evidencia

### 2.1 `host tests` reescribe el golden y pasa [CI]

Log del job `host` de `002285f6` (commit de firmware de v3.5.97, workflow `host tests`, run `52054403794`,
job `160951127117`):

```
GOLDEN_UPDATE: 0
== regression: golden renders, health, voices, CPU budget
regress: golden file tests/golden.txt rewritten (329 renders; 1 had changed, 0 new, 0 gone)
regress: 329 golden renders (0 changed, 0 gone), 0 health failures, 0 voice / routing checks failed, 0 CPU budget failures, ... 0 crashes
```

Mismo síntoma en el commit `14626f48` (v3.6.19, job `163045832980`, 2026-12-30 05:33):

```
GOLDEN_UPDATE: 0
regress: golden file tests/golden.txt rewritten (329 renders; 1 had changed, 0 new, 0 gone)
```

Las 329 filas se reescriben en el runner y el resumen vuelve a medir el archivo recién escrito, por eso dice
`0 changed`. El `git diff` del job no se publica y `tests/golden.txt` nunca cambia en `main` desde
`e6be7505` (2026-12-20).

### 2.2 El workflow `release` compara de verdad y falla [CI]

- v3.5.96: run `52042467539` → `success`.
- v3.5.97: run `52057212449`, job `build / build` `160961760456` → `failure` en el step
  `Tests (the repository's own command)`, anotación
  `FAIL: regression: golden renders, health, voices, CPU budget`.
- v3.6.19: run `52688776522`, job `163060346025` → mismo step y misma anotación.
- Todos los runs de `release.yml` entre v3.5.97 y la fecha tienen el mismo job rojo y `verify` en `skipped`.

El detalle fino del fallo no está en el log del job: `tests/run_tests.sh` redirige la salida a
`/tmp/stage.log` y el step solo publica la cola y la anotación. Pero el log de `host tests` de los mismos
commits muestra que, de las tres cosas que cubre esa línea de `regress` (golden, salud/voces, CPU), la única
diferencia del árbol es **1 golden**; salud, voces y CPU dieron 0 fallos en el mismo código. Por eso la
hipótesis fuerte es el golden; el nombre exacto del render no aparece en el log visible y lo revelará la
reejecución descrita en §4.

### 2.3 Causa en el código [STATIC]

- `.github/workflows/c-cpp.yml`, step `host tests`:
  `GOLDEN_UPDATE: ${{ (github.event_name == 'workflow_dispatch' && inputs.golden == 'update') && '1' || '0' }}`
  → en push y en dispatch normal la variable **existe** con el string `"0"`.
- `tests/regress.c:1570`:
  `int gupd = getenv("GOLDEN_UPDATE") != 0, cupd = getenv("BUDGET_UPDATE") != 0, verbose = getenv("VERBOSE") != 0;`
  → `"0"` es un puntero no nulo: `gupd = 1`.
- `tests/run_tests.sh:1142` invoca `"$OUT/regress" tests/golden.txt tests/cpu_baseline.txt` sin más; la
  decisión de comparar o reescribir es solo esa variable de entorno.
- `release.yml` pasa como `test` del constructor compartido `env NO_PACKAGE=1 sh tests/run_tests.sh`; no
  define `GOLDEN_UPDATE`, así que `gupd = 0` y compara.

### 2.4 Por qué cambió 1 render y no los hashes de `audio_quality` [STATIC]

`2d68248f` (v3.5.97) documenta «el audio identico: la tabla de audio_quality da los mismos ocho hashes»,
pero el acotado de overflows (`dsp`, `fm6_core`, `fx`, `voice`, etc.) sí toca al menos un caso extremo que
cubren los 329 renders de `regress` y no los 8 hashes de `audio_quality`. El golden se quedó en el valor
anterior; `host tests` no lo detectó porque lo reescribía en el runner.

## 3. Consecuencia

- El gate de goldens de `host tests` está **anulado** en cada push: acepta cualquier cambio de sonido como
  verde y reescribe la referencia solo en el runner.
- El constructor atestiguado, que no define la variable, sí aplica el gate; por eso falla desde v3.5.97.
- Los paquetes publicados salen del `release package` normal (que no corre el constructor compartido) y
  llevan firmware con un render distinto al golden de `main`.

## 4. Corrección propuesta (sin debilitar gates)

1. **Arreglar la lectura de la variable en `tests/regress.c`** (el defecto real). Interpretar solo `"1"`
   como activado, con un helper para los tres booleanos:
   ```c
   static int env_on(const char *n)
   {
       const char *v = getenv(n);
       return v != 0 && v[0] == '1' && v[1] == '\0';
   }
   ...
   int gupd = env_on("GOLDEN_UPDATE"), cupd = env_on("BUDGET_UPDATE"), verbose = env_on("VERBOSE");
   ```
   Así `"0"`, `""` o ausente significan comparar; `"1"` sigue reescribiendo (el dispatch `golden=update`
   conserva su función). No se toca ningún hash, umbral ni tolerancia.
2. **Alinear `c-cpp.yml`**: definir `GOLDEN_UPDATE` solo cuando `inputs.golden == 'update'` (o mantener `"0"`,
   que con el arreglo ya significa comparar). Lo primero elimina la ambigüedad para cualquier otro lector.
3. **Re-basar el golden con el procedimiento explícito**, no a mano: tras (1) `host tests` debe quedar rojo
   y nombrar el render cambiado; luego `workflow_dispatch` con `golden=update` reescribe el archivo en el
   runner Linux y lo sube como artefacto `golden`. Revisar el diff (se espera 1 fila), confirmar que es el
   cambio de `2d68248f` y commitearlo con la explicación del cambio de sonido.
4. **Verificar los dos consumidores**: `host tests` verde con `GOLDEN_UPDATE` ausente/`"0"` y comparación
   real (`0 changed`); después relanzar `release.yml` (o el push/tag que corresponda) para que el `host
   suite` del builder compartido pase y se emita la atestación. `verify` deja de quedar `skipped`.

### Por qué no debilita el gate

- No se borra ni se afloja la comparación de goldens, CPU ni salud: se quita el `update` involuntario.
- El golden se mueve una sola vez, con el mecanismo documentado (`GOLDEN_UPDATE=1` + artefacto + commit
  revisado), no por reescritura silenciosa en cada CI.
- No se toca el workflow compartido `zvenson/fm1-build` ni los presupuestos de CPU/RAM/XIP.

## 5. Estado de la evidencia

| Afirmación | Clase |
|---|---|
| `host tests` reescribe `tests/golden.txt` con `GOLDEN_UPDATE: 0` y reporta 1 cambiado | `[CI]` logs 160951127117 y 163045832980 |
| `release` falla desde v3.5.97 y estaba verde en v3.5.96, en `regression: golden renders, health, voices, CPU budget` | `[CI]` runs 52057212449, 52042467539, 52688776522 |
| `getenv("GOLDEN_UPDATE") != 0` con el valor `"0"` activa la reescritura | `[STATIC]` `tests/regress.c:1570`, `c-cpp.yml` |
| El fallo concreto es el golden y no CPU/salud/voces | `[CI]` indirecto (host tests: 0 fallos de CPU/salud/voces, 1 golden cambiado); el log del builder no muestra el detalle por el redireccionamiento a `/tmp/stage.log` |
| Nombre del render y hash nuevo | `[CI]` dispatch `golden=update` (run `52733750980`, artefacto `golden`): `preset/WTABLE/24_HOLD_GLASS` `85b9601ac54bb085` → `71218f16b65583ae` (1 de 329; salud, voces y CPU sin fallos) |
| Corrección aplicada | `[STATIC]`/`[HOST]` commit `1854dd2d`: `env_on()` en `tests/regress.c`, `GOLDEN_UPDATE` vacío fuera de `golden=update` en `c-cpp.yml`; `tests/golden.txt` re-basado con el artefacto del runner Linux |
| `host tests` de `c2aa93f2` compara de verdad y pasa | `[CI]` run `52738926174` success (job `163229621604`): `GOLDEN_UPDATE` vacío y `regress: 329 golden renders (0 changed, 0 gone), 0 health failures, 0 voice / routing checks failed, 0 CPU budget failures`; sin línea `rewritten` |
| Release atestiguado verde con el arreglo | `[CI]` depende del siguiente tag que salga de `main`; el `v3.6.20` ya estaba etiquetado con el árbol viejo y su run `52732819606` se canceló por rojo conocido. `release_due.py --strict` confirma que los commits del arreglo no tocan firmware y no piden versión (AGENTS §10) |

## 6. Cierre de la sesión: recursos y márgenes

- `target build` de `c2aa93f2` verde (`52738926128`), `release package` verde (`52738926143`), `coherence`
  verde (`52738926081`) y `tag and publish` verde (`52739080474`).
- El paquete publicado es **v3.6.20** (Release 2026-12-30 10:40 UTC); `tools/site_check.py` y
  `tools/coherence_check.py` locales dan verde sobre v3.6.20.
- Recursos locales liberados: `build/` pasó de 7.2 GB a 1.4 GB (se borraron copias de barrido UI viejas,
  binarios de host y directorios de mediciones ya incorporadas; se conservaron `build/gen`, el ELF del
  target y `preset_dump.jsonl`); el disco libre pasó de 102 GB a 108 GB.
- Márgenes del build AC791N de v3.6.20 (`[CI]` target build `52726291956`): XIP 581 540 / 584 306 B
  (2 766 B libres), RAM `.data+.bss` 88 648 / 98 304 B (9 656 B libres), RAMTEXT 3 904 / 5 008 B
  (1 104 B libres). No se movió ningún cap ni baseline.
