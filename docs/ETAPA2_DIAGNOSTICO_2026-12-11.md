# ETAPA 2 — diagnóstico y sistema de publicación, 2026-12-11

Todo lo de abajo se midió en este repositorio y en la API de GitHub en la sesión del 2026-12-11. Donde no se
pudo medir, dice qué falta y con qué se mide.

## 1. Estado real al empezar

| cosa | estado |
|---|---|
| `main` local | `59983ad2` + 1 commit local (`d7c87a3a`, la sala del delay) |
| releases publicadas | hasta **v3.3.43** (`published_at` real) |
| tags | hasta `v3.3.41` en la línea 3.3.4x |
| versión del árbol | **v3.3.45** (`FELUCCA_VERSION`) |
| sitio (`versions.json` y emulador) | servía **3.3.41** |
| run `48712105697` | terminó **failure** con el artefacto `ui-pixels` (el paso de rebase corre con `always()`) |
| commit `2312b55c` | local, sin empujar |

## 2. Problemas confirmados y causa raíz

### 2.1 Una release bloqueada sin que la máquina local lo dijera

`v3.3.44` y `v3.3.45` se subieron con el árbol local verde y ninguna de las dos se publicó. Causa demostrada, en
dos eslabones:

1. `host tests` falla en `UI pixels: every frame the sweep draws is byte-identical to tests/ui_pixels.txt`.
2. `release package` **depende** de `host tests`, así que nunca hizo el paquete, el manifiesto ni el commit de
   release, y `tag-and-publish` no tenía nada que publicar.

El gate de píxeles no corre en el host de desarrollo (necesita el barrido completo y, sobre todo, el rasterizado
del runner), así que el árbol local no podía verlo. **La causa no es el test: es que el flujo de release no tenía
ningún paso que lo ejecutara antes de publicar.**

### 2.2 La baseline no era portable y no tenía procedencia

`tests/ui_pixels.txt` son 7 505 hashes de frames dibujados en `ubuntu-24.04` por el clang del propio CI. El mismo
código en `llvm-mingw`/Windows mueve **518** de esos frames un tono (el barrido mezcla texto en coma flotante).
Un `ui_pixels.py --update` local escribía una lista que CI rechaza. Además la lista **no decía** de qué commit,
de qué run, de qué runner ni de qué renderer era: cuando CI y el host discreparon no había forma de decir cuál
describía el código.

### 2.3 El sitio publicado quedó atrás de las releases

`versions.json` y la página del emulador servían **3.3.41** con releases publicadas hasta 3.3.43. `coherence_check.py`
solo mira el árbol, y `site_check.py` comprobaba forma, no versión. Nada comparaba la versión **publicada** con la
del árbol.

### 2.4 Un rebase local podía esconder una regresión

`ui_pixels.py --update` aceptaba cualquier lista. Una paleta rota, un glifo perdido o un layout corrido se
"arreglaban" aceptándolos. No había guarda de frames perdidos, duplicados ni cambio masivo.

## 3. Lo que se corrigió en esta sesión

- **Baseline con procedencia**: `tests/ui_pixels.meta.json` (commit, run, runner, sweep, frames, SHA-256 de la
  lista) y `tools/ui_baseline.py` con `verify`, `compare`, `stamp` y `fetch`.
- **Guardas de la baseline**: nombre perdido → rechazo siempre; frame nuevo → exige `--add`; más de 20 % de los
  frames movidos a la vez → rechazo salvo `--accept-mass`; cabecera de otro renderer → rechazo.
- **La baseline es del runner**: `tools/ui_baseline.py fetch` despacha `host tests`, espera, comprueba que el run
  es del commit de `main` y toma `tests/ui_pixels.txt` del artefacto `ui-pixels`.
- **Pruebas del sistema**: `tests/ui_baseline_test.py` prueba las cinco guardas (incluida la que no se puede
  rodear), y `tests/run_tests.sh` corre `verify` y ese test en cada pasada.
- **`tools/ship.py` completo**: versión siguiente sin reutilizar tags, README y CHANGELOG, commit, push, espera del
  CI de ese commit, y **un** ciclo de recuperación automática: si el único rojo es `UI pixels`, baja la baseline
  del runner, la estampa, la empuja y vuelve a esperar. Al final exige `coherence_check`, `site_check` y que
  `versions.json` en vivo diga la versión nueva. Sin token, se detiene y lo dice.

## 4. Diferencias de estado (lo que no es una regresión de UI)

- **Local vs `main`**: `d7c87a3a` (sala del delay) existe solo en local. No se empujó todavía porque un push a
  `main` cancela el run de release en curso (mismo grupo de concurrencia `host-refs/heads/main`).
- **`main` vs releases**: el árbol lleva v3.3.45; la última release es v3.3.43.
- **Plataforma**: 518 de 7 505 frames difieren entre Windows y `ubuntu-24.04`. Es rasterizado, no diseño; por eso
  la baseline solo se acepta del runner.

## 5. Pendientes, por gravedad

| # | pendiente | gravedad | cómo se cierra |
|---|---|---|---|
| 1 | v3.3.45 sin publicar: la cadena está corriendo sobre `59983ad2` | alta | esperar el run, o `ship.py` si vuelve a quedar rojo |
| 2 | `d7c87a3a` (sala del delay) sin empujar | media | push cuando la cadena esté en reposo, con su propia versión |
| 3 | Etapa 2 de FX sin completar (reverb, chorus, m-wide, master, resto) | alta | cortes por efecto, cada uno con su release |
| 4 | La release publicada nunca se comparó con lo descargable (SHA-256 del asset) | media | añadir a `verify_published` la descarga del asset y su hash |
| 5 | Anclaje de la baseline a la versión (solo tiene commit y run) | baja | el commit ya lo fija; la versión es derivable del commit |
| 6 | Hardware físico: nada de esta etapa se probó en un FM-1 | — | pendiente de validación física, no simulable aquí |

## 6. Riesgos de regresión que quedan vigilados

- **Cambio masivo aceptado con `--accept-mass`**: puede tapar una paleta rota. Mitigación: el commit tiene que
  decir por qué, y `compare` imprime el porcentaje.
- **Una segunda máquina con token**: `fetch` siempre usa `main`, nunca una rama, así que no puede estampar una
  baseline de otro código.
- **Un release antes de que la baseline del runner exista**: es exactamente el ciclo que `ship.py` automatiza.
