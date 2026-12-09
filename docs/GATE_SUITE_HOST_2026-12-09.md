# El gate de la suite host en la cadena de publicación (2026-12-09)

`release_package.yml` compila lo que el árbol diga y `tag-and-publish.yml` publica el paquete que el árbol
lleve. Ninguno de los dos miraba si `host tests` (`.github/workflows/c-cpp.yml`, job `host`,
`NO_PACKAGE=1 sh tests/run_tests.sh`) había pasado: **un build no es una prueba** (AGENTS.md §4), así que una
suite roja publicaba igual, mientras el artefacto compilara. El último run de esa suite en este repositorio
(`2b204a83`, 36,8 min) terminó **failure**, y nada en la cadena lo leyó.

Ahora los dos workflows consultan la misma evidencia, y la cadena no se bloquea a sí misma.

## 1. La cadena, como queda

```
push a main (o release_package por dispatch)
  |
  +-- host tests (c-cpp.yml, job host)                        ~37 min
  |     el único productor de la evidencia que lee el gate
  |
  +-- release package
        1. la versión que lleva el firmware
        2. ¿skip? el paquete de esa versión ya está en el árbol -> no se construye nada
        3. toolchain, AC79 SDK, build.sh --release, emulador, make_release --sync/--check,
           coherence_check, web/test_site                   (30-40 min, EN PARALELO con la suite)
        4. >>> GATE: espera el run de ESTE commit, acotado          --- rojo o ausente = fin
        5. escribe release/host-suite.json dentro del release set
        6. git add -A, commit "release: ...", push con GITHUB_TOKEN  (no dispara workflows)
        7. dispatch de tag-and-publish en main
  |
  +-- tag and publish (dispatch, o un push a main)
        1. la versión que lleva el firmware
        2. release_gate.py (una 3.x necesita la aprobación del dueño)
        3. >>> GATE: verify release/host-suite.json
                 a. la API dice otra vez que ese run sigue completed/success
                 b. el head_sha de ese run == el commit del registro
                 c. el commit del build-manifest del paquete == el commit del registro
                 d. git diff commit-del-registro..HEAD sólo toca
                    release/ site/ build/ docs/ CHANGELOG.md SHA256SUMS
               --- cualquiera de a-d falla = no hay tag, no hay release
        4. el paquete verifica (fm1_sign), coherence, make_release --check, web/test_site
        5. tag, notas, atestación, gh release create, comprobación de assets
        6. dispatch de release.yml para el tag (el build atestado)
```

Una versión ya taggeada y publicada se informa y salta el paso 3 del tag: no se publica nada por primera vez,
así que un re-run de una versión vieja no queda bloqueado por un registro que en su momento no existía.

## 2. Por qué no hay ciclo

El riesgo era real: `tag and publish` corre sobre el commit del release set, que empuja `release package` con
`GITHUB_TOKEN`, y **un push con ese token no dispara workflows**. Si el tag esperara el run de su propio commit,
ese run no existiría nunca y la espera sólo podía terminar en timeout: un bloqueo circular.

Se rompe en dos piezas:

1. **El que espera es el que puede esperar.** `release package` corre sobre el commit de código, que sí tiene su
   run (`push` a `main`). Espera ahí, acotado a 50 min, y **en paralelo al build**: la suite arranca con el mismo
   push, así que lo que se espera es el remanente, no los 37 min enteros.
2. **El que no puede esperar, lee y re-verifica.** `tag and publish` no espera ningún run: lee el registro
   commiteado, **le pregunta a la API otra vez** (un archivo que dice "ok" no es evidencia), exige que el SHA de
   ese run y el `commit` del build-manifest del paquete sean el mismo, y exige que su commit no cambie nada fuera
   del release set. Mismas fuentes, mismas pruebas, un commit generado de más.

`host tests` no depende de ninguno de los dos (`NO_PACKAGE=1`), así que la dependencia va en un solo sentido.

## 3. Qué cuenta como evidencia

`pick_run()` (en `tools/host_suite_gate.py`, con pruebas en `tests/host_suite_gate_test.py`):

| lo que hay para el commit | estado | qué hace el gate |
|---|---|---|
| ningún run de `c-cpp.yml` con ese `head_sha` | `missing` | espera un rato y luego bloquea |
| un run `in_progress` | `running` | espera (acotado) |
| un run `completed/success` | `green` | abre y lo registra |
| un run `completed/failure` | `red` | bloquea en el acto, con la URL |
| sólo runs `cancelled` | `missing` | ni evidencia ni fallo: la suite no terminó de probar ese árbol |

Un run cancelado no es verde (publicaría código sin probar) ni rojo (fallaría un push que otro reemplazó por la
concurrency `host-${{ github.ref }}`). Se informa y se espera; si no queda ninguno, bloquea.

## 4. El registro

`release/host-suite.json` (schema `qg1-host-suite-1`) viaja dentro del release set:

```json
{
 "commit": "<40 hex del commit probado>",
 "conclusion": "success",
 "event": "push",
 "head_branch": "main",
 "job": "host",
 "name": "host tests",
 "run_id": 123,
 "run_url": "https://github.com/.../actions/runs/123",
 "schema": "qg1-host-suite-1",
 "workflow": "c-cpp.yml"
}
```

`make_release.py --sync` lo hashea dentro de `release/SHA256SUMS` y del `SHA256SUMS` de la raíz como cualquier
otro registro de `release/`, así que sus bytes quedan cubiertos por las sumas que el paquete publica.

## 5. Límites, dichos

- El gate prueba **la suite host de ese commit**. No dice nada del build AC791N (lo cubren `target.yml` y los
  budgets del propio `build.sh`) ni del aparato físico (AGENTS.md §3, §4).
- Si GitHub no llega a arrancar `host tests` para el commit (por ejemplo, un `workflow_dispatch` de
  `release_package` sobre una rama, donde `c-cpp.yml` no corre), la espera termina en bloqueo con el motivo. Es
  el resultado correcto: sin evidencia, no hay paquete.
- Los cambios en `.github/` y en `tools/` no tocan el firmware: no suben versión ni publican release (§10, alcance
  corregido el 2026-12-04). Toman efecto cuando lleguen a `main`, que es de donde se leen los workflows.
- El test de este gate (`tests/host_suite_gate_test.py`) no usa red: reemplaza la API y `git` por fixtures, y
  comprueba las doce decisiones, las cuatro comprobaciones del registro y el guard de rutas.

## 6. Estado

- `tools/host_suite_gate.py` (nuevo), `tests/host_suite_gate_test.py` (nuevo), un paso nuevo en
  `release_package.yml` (antes del commit del release set) y otro en `tag-and-publish.yml` (antes de verificar el
  paquete), y su línea en `tools/local_session.sh`.
- `release_package.yml`: timeout del job 70 → 120 min (la espera ahora convive con el build).
- Nada de esto se ejecutó en CI todavía: los dos workflows sólo cambian cuando el commit llega a `main`.
