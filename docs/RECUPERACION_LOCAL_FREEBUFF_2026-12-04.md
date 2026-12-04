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
   release publicada**: es una identificación declarada de más. No se corrigió, según lo pedido.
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

- **Push**: no se hizo. La rama `recovery/freebuff-cloud-2026-12-04` es local; publicarla es decisión
  del propietario.
- **Release**: no se creó ni se cambió ninguna versión, tag ni release (lo pedía esta recuperación).
- **v3.2.0**: decidir si el README vuelve a `v3.1.0` o si se prepara una release 3.2.0 real con su
  bump, paquete, manifiestos y sitio.
- **`UI_RAISE_PCT`**: decidir si se regenera la paleta (cambia la UI en todas las pantallas) o si el
  cambio del generador espera a la próxima fase.
- **Prueba de píxeles de `gfx.c`**: instalar un compilador de host para correr `ui_pixels.py` y los
  goldens antes de publicar la rama.
- **Toolchain**: instalar Node.js y un compilador de host (livianos) para tests; dejar el toolchain
  pi32v2, el SDK AC79 y Emscripten para cuando se vaya a compilar de verdad.
- **`AC79_SDK`**: el proyecto original es `https://github.com/fvalente/GammaWave-FM1`; este
  documento no verificó ninguna relación con él más allá de lo que ya dice el `README`.
