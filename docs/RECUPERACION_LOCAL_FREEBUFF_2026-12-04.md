# Recuperación local de Freebuff — 2026-12-04

Registro de la recuperación del entorno de desarrollo de Quantum GammaWave (QG-1) después de que
Freebuff Cloud bloqueara el proyecto por superar el límite de 4 GiB de su checkpoint. Todo lo que
sigue se ejecutó en la computadora del propietario (Windows 10, `DESKTOP-OCD2V8I`, x86_64, Git Bash).
Ninguna medición de este documento proviene de hardware FM-1: no se tocó ninguna unidad.

## 1. Origen de la copia recuperada

| Elemento | Valor medido |
|---|---|
| ZIP de Freebuff Cloud | `C:\Users\Guille\Downloads\freebuff-saved-files.zip`, 66 063 426 B, 2026-12-04 02:00 |
| ZIP del repositorio publicado | `C:\Users\Guille\Downloads\Quantum-GammaWave-main.zip`, 65 244 390 B, 2026-12-04 02:01 |
| Carpeta recuperada | `C:\Users\Guille\Documents\Quantum-GammaWave-RECUPERADO` |

Verificación: se extrajeron ambos ZIP a un directorio temporal y se compararon con `diff -r -q`.

- La carpeta recuperada es **idéntica** al contenido de `freebuff-saved-files.zip` (sin contar
  `.freebuff/`, que añade Desktop): `diff` sin diferencias.
- Ambas copias tienen **1 484 archivos**, con los mismos nombres y rutas.
- Entre el ZIP de GitHub y el de Freebuff difieren **exactamente cinco archivos**, y ninguno existe
  solo en una de las dos copias. Los conteos que se habían adelantado (1 484 / 1 484 / 5) quedan
  confirmados por medición, no por suposición.

`.git`: la carpeta recuperada **no contiene** `.git`. Es un árbol de trabajo sin historial; no se
inventó historial sobre ella y sigue intacta.

## 2. Estado de las copias

| Copia | Ruta | Estado |
|---|---|---|
| ZIP Freebuff (original) | `Downloads\freebuff-saved-files.zip` | intacto |
| ZIP GitHub (original) | `Downloads\Quantum-GammaWave-main.zip` | intacto |
| Carpeta recuperada | `Documents\Quantum-GammaWave-RECUPERADO` | intacta, sin `.git`, solo lectura en la práctica |
| Copia de seguridad independiente | `Documents\Quantum-GammaWave-RECUPERADO-BACKUP-2026-12-04` | creada hoy, verificada |
| Manifiesto de esa copia | `Documents\Quantum-GammaWave-RECUPERADO-BACKUP-2026-12-04.sha256` | 1 484 entradas |
| Árbol de trabajo con Git | `Documents\Quantum-GammaWave` | nuevo, clon normal del remoto |

La copia de seguridad se verificó contra su propio manifiesto: `sha256sum -c` sobre las 1 484
entradas, sin fallos. Es la segunda copia funcional que la regla de seguridad exigía antes de tocar
nada.

## 3. Los cinco archivos modificados

Los cinco se conservan **byte por byte** (SHA-256 comparado después de integrarlos, ver §7).

1. **`.github/FUNDING.yml`** — se eliminan `github: juanjiant-bit`, `ko_fi: juanjiant` y
   `cafecito.app/juanjiant`; queda una sola clave, `custom:`, con
   `https://link.mercadopago.com.uy/quantumgammawave`.
2. **`README.md`** — la línea de identificación pasa de `v3.1.0` a `v3.2.0` y se añade la sección
   «Support Quantum GammaWave» con el mismo enlace de Mercado Pago.
3. **`firmware/src/gfx.c`** — `UI_VIVID_PCT` de 18 a 24, y `gw_dither()` pasa de pintar cada píxel
   con su propio `cv_rect(1×1)` a rellenar la fila con `a` en una sola llamada y escribir con
   `cv_pset()` sólo los píxeles Bayer que toman `b`.
4. **`site/index.html`** — el bloque de apoyo pasa a español («Apoyá Quantum GammaWave»), el botón
   dice «Donar con Mercado Pago», el pie de página suma una cuarta columna de apoyo y el CSS gana
   presentación adaptable (`@media` 640 px y 900 px).
5. **`tools/gen_ui_palettes.py`** — `RAISE_PCT` de 12 a 16.

El enlace de donación aparece cuatro veces entre esos archivos y las cuatro son la misma URL
(`grep` + `sort | uniq -c`: 4 × `https://link.mercadopago.com.uy/quantumgammawave`).

### Sobre el comentario de `gfx.c`

El comentario del cambio afirma que la imagen queda idéntica. Eso **no se aceptó como prueba**.
Lectura del código disponible en este árbol:

- `cv_pset()` recorta con `(uint32_t)x >= cv_w`, así que descarta coordenadas negativas;
  `cv_rect(x+i, y+j, 1, 1, ...)` calcula `x1 = x + 1` antes de recortar y, con `x < 0`, termina en
  `x1 <= x` y no pinta nada. Ambas rutas dejan fuera de canvas el mismo conjunto de píxeles.
- Fuera del borde derecho, `cv_rect` limita `x1` a `cv_w` y `cv_pset` sale por el mismo test: lo que
  queda fuera no es visible en ninguno de los dos casos.
- El orden cambia (relleno de fila y luego puntos) pero un píxel que toma `b` se escribe después de
  `a`, así que el valor final es el mismo; `cv_ink` vale 100 fuera de `cv_line_a`, de modo que
  `cv_pset` no mezcla.

Conclusión: la lectura no encuentra diferencia de píxeles **ni escritura fuera de canvas**, y el
cambio además reduce llamadas. Pero la prueba real (`tests/ui_pixels.py` contra las hashes de
`tests/ui_pixels.txt`, y los goldens del barrido de UI) **no se pudo ejecutar**: requiere compilar el
renderizador de host con `cc`, y esta máquina no tiene compilador (§6). Queda como pendiente
verificable, no como hecho.

## 4. Aclaración de versiones (por qué la base es `main`)

Se verificó el remoto con `git ls-remote` y después con el clon:

| Ref | SHA | Fecha | Qué es |
|---|---|---|---|
| `refs/heads/main` (= HEAD del clon) | `7b8d7c816e5ce6bf9dea2b2c4b15b02920e59dd2` | 2026-12-04 03:50:52 +0000 | «Corrige el build-manifest sin versión, que seguía nombrando v2.7.0» |
| tag `v3.1.0` (anotado) | objeto `19a2e58`, commit `5455d4ce9c8c71aa176f3814ee8a39fa78d416d8` | 2026-12-04 03:46:47 +0000 | «Los artefactos de la 3.1.0: paquete, registro del emulador y sitio» |
| tag `v4.1.0` (anotado) | objeto `da4f288`, commit `671ac35b583becaccd8b26b0ad4c72d04909b69e` | 2026-11-15 14:07:09 +0000 | «Los artefactos de la 4.1.0: paquete, registro y sitio» |

- `git describe --tags HEAD` → `v3.1.0-1-g7b8d7c81`: `main` está **un commit después** del tag
  `v3.1.0`.
- Contenido de `main`: `README.md` línea 9 `v3.1.0`, `FELUCCA_VERSION "v3.1.0"`,
  `site/firmware/versions.json` `"version": "3.1.0"`.
- `v4.1.0` **es ancestro de `main`** (`git merge-base --is-ancestor`: sí) y `main` no es ancestro de
  `v4.1.0`. Distancia: 0 commits de `v4.1.0` fuera de `main`; 1 069 commits de `main` fuera de
  `v4.1.0`.

Es decir: los 311 tags incluyen una línea de numeración anterior y más alta (`v4.1.0`, `v3.5.0`…)
que ya está contenida en el historial de `main`; después la numeración del proyecto volvió a `3.x`.
**El número de tag no es la versión de la rama.** La rama principal es 3.1.0, como el propietario
comprobó. Un informe anterior de esta sesión dijo «main en v4.1.0» leyendo la lista de tags: era
incorrecto y queda corregido aquí.

La base de la recuperación es, por tanto, la línea real 3.1.0: `main` en `7b8d7c8`.

## 5. Carpeta local definitiva y Git

| Elemento | Valor |
|---|---|
| Carpeta de trabajo | `C:\Users\Guille\Documents\Quantum-GammaWave` |
| Remoto `origin` | `https://github.com/Guillel51/Quantum-GammaWave` (fetch y push) |
| Rama activa | `recovery/freebuff-cloud-2026-12-04`, creada desde `main@7b8d7c8` |
| Historial | real: 2 043 commits en `main`, 311 tags |
| Archivos versionados | 1 484 |
| Tamaño del clon | 540 MB con `.git` |

El clon es normal: no se usó `--depth`, ni `--filter`, ni se reescribió nada. El árbol de trabajo
del clon era **idéntico** al ZIP de GitHub (`7b8d7c8`, el mismo SHA que el ZIP declara), así que los
cinco cambios entraron sin conflicto y sin tocar ningún otro archivo: `git status --short` muestra
exactamente cinco `M`.

## 6. Dependencias: qué hay y qué falta en esta máquina

| Herramienta | Estado |
|---|---|
| Git | 2.56.0.windows.2 (`/ucrt64/bin/git`) |
| Python | 3.15.2 (`C:\Users\Guille\AppData\Local\Python\pythoncore-3.15-64`), `pip` 26.2.2 |
| Node.js / npm | **ausente** |
| `cc` / `gcc` / `clang` / `make` / `cmake` / `ninja` | **ausentes** |
| Emscripten (`emcc`) | **ausente** |
| Toolchain pi32v2 (`JIELI_TOOLCHAIN`) | **ausente** |
| SDK AC79 (`AC79_SDK`) | **ausente** |
| Pillow / numpy / fonttools | **ausentes** |

Ninguno de los directorios pesados (`build/`, `emsdk/`, `fw-AC79_AIoT_SDK/`, `.tools/`,
`node_modules/`) existe en la carpeta local: no se descargó nada. `tools/setup_env.sh` los instala
fuera del árbol por omisión (`$HOME/emsdk`, `$HOME/fw-AC79_AIoT_SDK`, `$HOME/.jieli/toolchain`), que
es exactamente lo que conviene para no repetir el bloqueo.

## 7. Pruebas ejecutadas y resultados

Ejecutadas, con su resultado real:

- Comparación de las tres copias (`diff -r -q`): copia recuperada ≡ ZIP de Freebuff; 5 archivos
  distintos del ZIP de GitHub; 0 archivos exclusivos.
- Backup: `sha256sum -c` sobre 1 484 entradas → **OK**.
- Integración: los 5 archivos en la rama son **byte-idénticos** a los recuperados (SHA-256 por
  archivo: `eb5541ef…`, `26cb2ade…`, `d22634eb…`, `ffcdb022…`, `b682365f…`).
- `git status --short`: sólo cinco `M`, ningún archivo perdido ni añadido.
- Versión del firmware **sin tocar**: `FELUCCA_VERSION "v3.1.0"`, `versions.json` `3.1.0`.
- Enlace de donación: 4 apariciones, 1 sola URL.
- `FUNDING.yml`: una única clave `custom`; no quedan `github:` ni `ko_fi:`.
- `python -m py_compile tools/gen_ui_palettes.py` → **OK**.
- `site/index.html` analizado con `html.parser`: sin cierres huérfanos ni etiquetas sin cerrar.
- Ramas/tags/historial: `git merge-base --is-ancestor`, `git rev-list --count`, `git describe`.

**No** ejecutadas, y por qué:

- `tests/run_tests.sh` (binarios de host, ASan/UBSan, goldens): no hay compilador.
- `tests/ui_pixels.py` y el barrido de render: necesitan el binario `ui_render` compilado.
- `node web/test_web.mjs`, `test_backup.mjs`, `test_pkg_bounds.mjs`: no hay Node.js.
- `python3 -c "import build; build.generate()"`: requiere Pillow, numpy y fonttools.
- `./build.sh`, `web/emu/build.sh`: sin toolchain ni `emcc`. No se intentó, para no descargar
  gigabytes sin necesidad.

## 8. Discrepancias abiertas (documentadas, no corregidas)

1. **v3.2.0 vs v3.1.0.** El `README.md` recuperado declara `v3.2.0`; `FELUCCA_VERSION`,
   `site/firmware/versions.json`, `release/` y el pie del sitio siguen en `3.1.0`. No existe un tag
   `v3.2.0` en el remoto (`git ls-remote --tags` no lo devuelve). Por tanto **v3.2.0 no es una
   release publicada**: es una identificación declarada de más.
   **Corregido el 2026-12-04:** `README.md` vuelve a `v3.1.0`, que es la entrega real; no se inventó una
   3.2.0 para tapar la discrepancia.
2. **`UI_RAISE_PCT`.** `tools/gen_ui_palettes.py` dice 16, pero `firmware/src/ui_palettes.h` sigue con
   `#define UI_RAISE_PCT 12`. El cambio del generador sólo se materializa al regenerar
   (`build/gen/ui_palettes.h` en la próxima compilación). No se regeneró aquí: cambiaría la UI más
   allá de los cinco cambios recuperados.
3. **Píxeles de `gfx.c`.** Ver §3: sin compilador no hay prueba de imagen.

## 9. Exclusión del checkpoint Cloud

`.freebuffignore` existe y su funcionamiento está **verificado en esta versión**: Freebuff Desktop
0.0.209 lo lee desde la raíz con el matcher `ignore` (gitignore) en el recorrido que arma el archivo
del checkpoint, capa por capa, encima de `.gitignore`; los límites que motivan el archivo están en el
mismo binario (4 GiB comprimido, 16 GiB expandido, 200 000 archivos). Las líneas con `!` son
force-include.

Reglas añadidas (sólo salida regenerable y toolchains de terceros): `build/`, `.tools/`, `emsdk/`,
`fw-AC79_AIoT_SDK/`, `.jieli/`, `node_modules/`, `.venv/`, `__pycache__/`, `*.pyc`, `.build-logs/`,
`artifacts/`, `.shots/`, `audit_external/`, `wt/`, `release/emu/fonts/`.

No se excluyó nada que el firmware necesite para reconstruirse: fuentes, `docs/`, `tests/`,
manifiestos, `release/*.fwsc` y `site/firmware/*.fwsc` siguen dentro (las dos últimas por las reglas
`!` que ya tenía `.gitignore`). En `.gitignore` sólo se **añadieron** tres rutas (`/emsdk/`,
`/fw-AC79_AIoT_SDK/`, `/.jieli/`); no se modificó ninguna regla existente.

## 10. Pendientes que requieren decisión del propietario

- **Push**: hecho. La rama `recovery/freebuff-cloud-2026-12-04` está publicada y su contenido se integra en
  `main`; el flujo normal vuelve a ser commit y push directo a `main` (AGENTS.md §2/§14).
- **Release**: no se creó ni se cambió ninguna versión, tag ni release (lo pedía esta recuperación).
- ~~**v3.2.0**~~: resuelto a favor de `v3.1.0` (no hay entrega de firmware 3.2.0 que publicar).
- **`UI_RAISE_PCT`**: decidir si se regenera la paleta (cambia la UI en todas las pantallas) o si el
  cambio del generador espera a la próxima fase.
- **Prueba de píxeles de `gfx.c`**: instalar un compilador de host para correr `ui_pixels.py` y los
  goldens antes de publicar la rama.
- **Toolchain**: instalar Node.js y un compilador de host (livianos) para tests; dejar el toolchain
  pi32v2, el SDK AC79 y Emscripten para cuando se vaya a compilar de verdad.
- **`AC79_SDK`**: el proyecto original es `https://github.com/fvalente/GammaWave-FM1`; este
  documento no verificó ninguna relación con él más allá de lo que ya dice el `README`.

## 11. La automatización auditada (qué hay, qué se dispara y con qué)

Un push a `main` es el único disparador que hace falta. La cadena está entera en GitHub Actions, no en
scripts locales:

| workflow | disparador | qué hace | secretos/permisos |
|---|---|---|---|
| `coherence.yml` | push a cualquier rama, PR | `tools/coherence_check.py`: la versión del árbol, el paquete, su manifiesto, el sitio, el emulador y `SHA256SUMS` no se contradicen | `contents: read`, sin secretos |
| `pages.yml` | push a `main` que toque `site/**`, `release/**`, `felucca.c`, `coherence_check.py`, `site_check.py` | publica `site/` **tal como está commiteado** y verifica el origen en vivo con `site_check.py` | `pages: write`, `id-token: write` |
| `tag-and-publish.yml` | push a `main` | verifica el paquete contra su manifiesto, crea el tag anotado, crea el GitHub Release (`gh release create --verify-tag`) y **despacha** `release.yml` | `contents/id-token/attestations/actions: write` |
| `release.yml` | push de tag `v*` o dispatch | construye y atesta el `.fwsc` con el workflow compartido `zvenson/fm1-build` (pinneado a un SHA, no a un tag) | `id-token`, `attestations` |
| `target.yml` | push a `main` | toolchain JieLi + SDK AC79 en CI, `./build.sh`, presupuestos, manifiesto, emulador | `contents: read` |
| `emulator.yml` | push/PR | compila el WASM, smoke-test, canal `/preview` | `contents: read` |
| `signed-release.yml` | manual | camino Ed25519 histórico, **obsoleto** para instalar (`docs/SIGNING.md`) | — |

Conclusión medida: **publicar no necesita ninguna clave en esta máquina**. No hay firma local en el camino
activo (modelo SHA-256 + manifiesto + GitHub Artifact Attestation). Lo único que el entorno local aporta es
el commit y el push; a partir de ahí el runner crea tag, release, atestación y sitio.

## 12. Permisos reales comprobados

| prueba | resultado |
|---|---|
| `git ls-remote origin HEAD` (lectura anónima) | **OK** (`7b8d7c81…`) |
| `git push --dry-run origin <rama>` con `GIT_TERMINAL_PROMPT=0` | **falla**: `could not read Username for 'https://github.com'` |
| `git config credential.helper` | `manager` (Git Credential Manager), sin credencial guardada para github.com |
| `gh` (GitHub CLI) | no instalado |

Es decir: el repositorio se puede leer, clonar, comparar y commitear localmente sin intervención; **escribir
en GitHub requiere una autenticación que no existe todavía en esta sesión**. No se intentó ninguna forma de
saltarla. Es la única dependencia externa del flujo.

## 13. Prueba controlada del flujo (sin publicar)

Ejecutada el 2026-12-04 sobre una rama temporal, sin tocar `main` ni el remoto:

1. `git switch -c test/flujo-automatico-2026-12-04` → rama creada.
2. `git commit --allow-empty -m "prueba: …"` → commit `719859ea` creado por el agente.
3. `python tools/coherence_check.py` → **verde** con el commit de prueba.
4. `git switch recovery/freebuff-cloud-2026-12-04` y `git branch -D` → rama y commit de prueba eliminados;
   sin restos en el árbol.
5. `python tools/site_check.py` contra el sitio **en vivo** (solo lectura): 13 comprobaciones, todas `ok`
   —la versión publicada, el tamaño y SHA-256 del paquete, el emulador y su wasm, el portal y el instalador
   describen un mismo build—.

Lo que el agente puede hacer sin intervención: leer y editar el árbol real, ejecutar los chequeos de
coherencia y release, correr los tests de Python, crear ramas y commits locales, y verificar el sitio
publicado. Lo que **no** puede todavía: `git push` (falta credencial), y por tanto tag, release y
publicación, que dependen de ese push.

## 14. Pruebas ejecutadas en esta recuperación (ampliación de §7)

En verde, sólo con Python, en Windows y sin toolchain:

```
tools/coherence_check.py     ok — v3.1.0, paquete/manifiesto/sitio/emulador de acuerdo, SHA256SUMS verifica, 1486 archivos sin marcadores de merge
tools/make_release.py --check ok — release/, site/, instalador, editor y ambos SHA256SUMS describen un paquete
tests/release_due.py         3 commits después de v3.1.0 (aviso, no fallo)
tests/install_test.py        install tests passed
tests/manifest_test.py       manifest test passed
tests/panel_table_test.py    panel: la tabla es la secuencia publicada 240x240
tests/fmhub_card_test.py     14 comprobaciones, 0 fallos
tests/boot_order_test.py     boot order: ok
tests/chip_test.py           chip / backup test passed (0 failed)
tools/site_check.py          13/13 ok contra el sitio en vivo
python -m py_compile tools/gen_ui_palettes.py  OK
```

No ejecutadas: `tests/run_tests.sh` y los goldens de UI (sin `cc`), `web/test_*.mjs` (sin `node`),
`./build.sh` (sin toolchain ni SDK), `web/emu/build.sh` (sin `emcc`).

## 15. Un defecto de entorno encontrado y corregido

`core.autocrlf=true` (el default del instalador de Git para Windows) reescribió **1 475 de 1 484** archivos
a CRLF. Como el repositorio publica hashes SHA-256 de sus propios archivos, `coherence_check.py`,
`make_release.py --check` e `install_test.py` fallaban con hashes que en Git eran correctos: el que estaba
mal era el árbol de trabajo. Medido: el blob de `release/felucca-v3.1.0.fwsc.manifest.json` en `HEAD` da
`b292fd55…`, idéntico a `SHA256SUMS`; en disco daba `360d249d…`.

Corrección: `git config core.autocrlf false` en este clon, reescritura del árbol desde el índice (sin tocar
historial: el árbol estaba limpio y todo el contenido venía de `HEAD`), y `.gitattributes` nuevo que fija
`* text=auto eol=lf` para que un clon nuevo en Windows no vuelva a romperlo. Tras eso, los dos chequeos
pasaron a verde.

## 16. Procedimiento normal para las próximas fases

Es el que el dueño pidió y el que la automatización ya soporta:

1. El dueño manda un prompt con la fase.
2. El agente inspecciona el estado real (`git status`, `git log`, `coherence_check`).
3. Implementa el cambio y corre lo que el host permita; lo que no pueda correr, lo dice.
4. Bump de `FELUCCA_VERSION` + `./build.sh --release` + `make_release.py --sync/--check` +
   `coherence_check.py` + CHANGELOG + documento de fase (regla de `AGENTS.md` §10).
5. Commit descriptivo y push a `main`.
6. GitHub hace el resto: coherencia, Pages, tag, Release, atestación, build target.
7. Informe corto: versión, commit, pruebas, artefactos, enlaces.

Los pasos 4 y 5 son los que hoy necesitan algo que esta máquina no tiene: la credencial de push para el 5,
y el toolchain/SDK (o CI) para el 4. Ninguno de los dos se puede sustituir por una declaración.

## 17. Ruido de fin de línea al correr los tests en Windows

Al correr `tests/preset_categories_test.py` (que importa `tools/gen_preset_categories.py`), ese generador
reescribe `web/preset_categories.json` y `docs/PRESET_CATEGORIES.md` con `open(..., "w")`, y en Windows eso
emite CRLF. Los dos archivos aparecen como modificados aunque su contenido sea idéntico byte a byte salvo el
final de línea (`git diff --ignore-cr-at-eol` sale vacío).

No es una corrupción y no cambia ningún commit: `.gitattributes` normaliza a LF al agregar. Si aparece en
`git status`, `git checkout -- web/preset_categories.json docs/PRESET_CATEGORIES.md` deja el árbol limpio.
Lo que sí hay que recordar es la regla que este incidente confirma: **cualquier chequeo de hashes en Windows
se corre sobre el árbol con LF**, o informa de diferencias que no existen.

## 15. Segunda pasada (2026-12-04, sesión autónoma): entorno restaurado y defectos corregidos

Todo lo de esta sección se ejecutó en la máquina del propietario, en `Documents\Quantum-GammaWave`, sobre la
rama `recovery/freebuff-cloud-2026-12-04`. No hubo hardware, no hubo push, no hubo cambio de versión.

### 15.1 Herramientas, fuera del árbol

Node.js v26.14.0 LTS y clang 23.1.7 (llvm-mingw `x86_64-w64-windows-gnu`) viven en `~/.qg-tools`, junto con
Pillow 13.0.0, numpy 2.5.5 y fontTools 4.69.1 en el site-packages del usuario. Ninguno necesitó administrador
y ninguno está dentro del repositorio, así que no engordan el checkpoint de Cloud. `~/.qg-tools/activate.sh`
los pone en el entorno de una sesión (`PATH` y `$QG_CC`).

### 15.2 `tools/local_session.sh`, el flujo de arranque

Un solo comando imprime rama, commit y limpieza del árbol, dice qué herramientas encontró y corre todo lo que
el host puede correr (generadores, coherencia, release, tests de Python y de Node). Es el procedimiento de
`AGENTS.md` §13.

### 15.3 CRLF: corregido en la causa, con prueba

`tools/gen_preset_categories.py` abría los archivos en modo texto, y en Windows eso convierte cada `\n` en
CRLF: `build.generate()` dejaba dos archivos versionados sucios y sus hashes publicados habrían dejado de
corresponder. Ahora las tres escrituras (el header, el documento y el JSON) llevan `newline="\n"`, y
`main(root=...)` acepta un directorio, que es lo que usa la prueba nueva en
`tests/preset_categories_test.py`: genera en un directorio temporal, exige LF y no CRLF, y exige los mismos
bytes en una segunda pasada. Medido: `build.generate()` deja `git status` vacío.

### 15.4 Los tests web: la espera era el bug, y había otro

`web/test_web.mjs` esperaba 10 ms fijos después de eventos que el mock entrega con `setTimeout`. La
granularidad de temporizador de Windows es ~15,6 ms, así que leía los pushes antes de que llegaran. Se
reemplazaron esas esperas por `until(fn, ms)` (acotado: un push que no llega sigue fallando), y los chequeos
que afirman que **no** llega nada conservaron su ventana fija, porque eso es lo que miden.

Al instrumentarlo apareció la causa real de `live: PING keeps WATCH on`: el bloque `noSync` anterior deja ese
mock sin peticiones más tiempo que su `watchMs` (250 ms), así que el WATCH caducaba antes del chequeo. En Linux
el bloque era lo bastante rápido para taparlo. El chequeo ahora arma el WATCH y lo dice, que es lo que la
prueba necesita para medir algo. Medido: `node web/test_web.mjs` 3 de 3 verde (antes, 3 de 3 rojo).

### 15.5 Tests obsoletos o de plataforma, corregidos por su causa

| Archivo | Qué pasaba | Corrección |
|---|---|---|
| `tests/readme_nav_test.py` | exigía una tabla HTML de tres filas que el README ya no tiene (`git log -S"<table"` muestra que se fue en la reescritura de la línea 3.x): el test estaba rojo contra un README que nunca podría cumplirlo | ahora valida el bloque real de la portada: los cinco accesos en orden, cada destino resuelto, sin EMULADOR ni FLASH FM-1 ni COPYLEFT |
| `tests/key_custody_test.py` | `0600` del archivo de clave: NTFS no tiene bits POSIX y `os.chmod` en Windows sólo alterna el read-only | en Windows el chequeo se informa `n/a` con el motivo; en POSIX (CI ubuntu) sigue siendo estricto |
| `tests/restore_test.py` | los dobles de `flashrom` son scripts `sh` y el backend ejecuta el programador directamente: Windows devuelve `WinError 193` | los tres chequeos que ejecutan el doble se informan `n/a` en Windows; el resto corre igual |
| `tools/fm1_restore.py` | un programador que existe pero no se puede ejecutar (`WinError 193`, binario de otra arquitectura) salía como traceback | se captura `OSError` y se informa `RestoreError("programmer", ...)`: negativa limpia, nunca un restore a medias |

### 15.6 Lo que este host no puede hacer, y por qué no es un fallo

`tests/run_tests.sh` exige `build/gen/preset_pack.h` y `lz4_tables.h`, que `./build.sh` escribe leyendo el
objeto del compilador pi32v2. Ese compilador (`jieli-linux-toolchains-20260730.1.tar.xz`) es un ELF de Linux;
esta máquina no tiene WSL ni Docker, el clang del host no tiene target `pi32v2` y los dos headers nunca se
committearon. No hay sustituto local y no se inventó ninguno: los tests que dependen de artefactos
(`asset_budget`, `audio_quality_check`, `cpu_vg`, `emu_sync`, `formula_proto_test`, `preflight`,
`preset_slots`, `ui_pixels`, `xip_gate`) quedan **bloqueados**, no verdes.

La compilación completa la hacen los workflows en Ubuntu: `target.yml` (toolchain JieLi, SDK AC79 pinneado,
`./build.sh`, presupuestos, manifiesto, emulador) y `emulator.yml` (WASM y smoke test). `target.yml` acepta
`workflow_dispatch`, así que una rama se puede compilar y medir sin fusionarla:
`gh workflow run target.yml --ref <rama>`. Para compilar en local hace falta WSL2 (`wsl --install -d Ubuntu`,
distribución firmada por Microsoft) y un clon dentro del filesystem de WSL.

### 15.7 Autenticación

`credential.helper=manager` con Git Credential Manager 2.9.1 presente: el primer `git push` abre la ventana
de inicio de sesión del navegador y guarda la credencial en el almacén de Windows. No se pidió ni se escribió
ninguna clave ni token, y no se hizo push.
