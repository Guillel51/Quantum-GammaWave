# FASE ADICIONAL 5 — el sitio publicado vuelve a seguir al firmware

Fecha: 2026-12-02. Versión: **v2.42.6**. Clase de toda medida aquí: CI, build de host y lectura del origen
público por HTTPS. Nada de esto es una prueba sobre la FM-1 física (AGENTS.md §4).

## El síntoma, leído del origen y no supuesto

El dueño lo dijo varias veces: *«el emulador e instalador siguen en la 2.29.1»*. Se comprobó en el origen:

```
$ curl -s https://guillel51.github.io/Quantum-GammaWave/firmware/versions.json
 { "version": "v2.29.1-88c9784", "file": "felucca-2.29.1.fwsc", ... }
```

El árbol, en ese momento, estaba en **v2.42.5** con `make_release --check` y `coherence_check.py` en verde. Las dos
cosas eran ciertas a la vez porque nadie comparaba la versión del sitio con la del firmware: `coherence_check.py`
leía el SHA-256 del paquete, el portal y `SHA256SUMS`, pero **no** `EXPECTED_VERSION` de `site/emulator/index.html`,
ni el `meta` del instalador, ni la versión de `site/firmware/versions.json` contra `FELUCCA_VERSION`.

## La causa

El sitio lo publicaba el workflow `emulator`, y ese workflow necesita el toolchain de JieLi: el emulador compila
las tablas empaquetadas del firmware (`preset_pack.h`, `lz4_tables.h`), que sólo escribe el paso de empaquetado de
`./build.sh`. El paso del toolchain es `continue-on-error` (gitee falla a menudo) y el paso `the emulator` moría
después, con **dos líneas de log**.

Leído de la API de GitHub (`/actions/workflows/emulator.yml/runs`): los runs **996 a 1001** (2026-12-02,
04:35 → 10:17) terminaron los seis en `failure`; en el run 1001 el paso 9 (`the emulator`) falló, el paso 21
(`a package and a site exist`) falló en cascada (`no package anywhere`) y el trabajo `deploy` quedó **skipped**.
Pages conserva el último artefacto publicado: el de la última vez que ese deploy corrió, la 2.29.1.

No es un fallo del árbol: el mismo paso, sobre un árbol limpio y con el toolchain presente, se reproduce aquí sin
error (`rsync` del repo sin `build/`, `build.generate()`, `./build.sh` → `rc=0`, paquete de 610 946 B). El fallo es
de acoplamiento: **publicar la release ya construida no debería necesitar una descarga**.

## Lo que se arregla

1. **`pages.yml` (nuevo) publica el `site/` comprometido.** Es el que escribe `make_release.py --sync` desde la
   release firmada de `release/`; no necesita toolchain, ni emsdk, ni red más allá de la de GitHub. Falla cerrado
   antes de subir: `coherence_check.py` (versión, paquete, manifiestos, registro del emulador, portal, página del
   emulador, meta del instalador, `versions.json`, `SHA256SUMS`) y `web/test_site.py site` (ids, recursos reales,
   rutas, y la versión que muestra la página). Después del deploy, `tools/site_check.py --expect-commit
   --expect-sha256 --expect-emu-commit` lee el origen publicado y se pone en rojo si el sitio no quedó en esta
   release.
2. **`emulator.yml` deja de publicar.** Un solo publicador (la nota M3.4 ya lo exigía: dos publicadores fueron los
   que pusieron una vez un árbol viejo encima del de `main`). Sigue construyendo, probando y guardando el emulador
   como artefacto, y ahora, si el build de destino o el del emulador fallan, imprime el log de lo que falló como
   líneas `::error::`.
3. **`ci_diag` guarda el log entero del paso que falla** (primeras 100 y últimas 400 líneas), no sólo las líneas
   que nombran un fallo: un paso puede morir sin decir por qué, y ése fue exactamente el caso durante semanas.
4. **`coherence_check.py` mira las versiones de las páginas** (punto de arriba): un sitio atrasado ya no puede pasar
   en verde.

## Medidas de esta release (build AC791N, pi32v2 clang + ld)

| Medida | Valor |
|---|---|
| Imagen | 582 244 B de 584 306 (2 062 B libres, suelo 2 048) |
| `.data+.bss` | 89 524 B de 98 304 (8 780 libres) |
| Código en RAM | 3 940 B de 12 896; llamadas a 8 220 B de 8 192 exigidos |
| Paquete | 610 946 B, sha256 `1ef0273f…`, build `fafd04c` |
| Emulador | 1 388 403 B de WASM, build `fafd04c`, misma release |
| `make_release --check` / `coherence_check` | verdes, con la versión 2.42.6 en portal, emulador, instalador y `versions.json` |

El firmware no cambia de comportamiento en esta fase (la imagen es la de v2.42.5 byte a byte: mismo tamaño y mismas
notas de checks); lo que cambia es cómo se publica y cómo se comprueba.

## Lo que queda pendiente, dicho sin adornos

- La publicación real la hace GitHub Actions al empujar `main`: este host no puede ejecutar workflows. Lo que aquí
  se puede probar es que el árbol comprometido pasa `coherence_check` y `web/test_site.py`, y que `pages.yml` es
  YAML válido con el publicador y los permisos correctos (`pages: write`, `id-token: write`). La confirmación de
  que el origen sirve 2.42.6 es la salida de ese workflow (`site_check.py` corre dentro) y una lectura de
  `versions.json` en el origen.
- El paso `the emulator` de CI sigue necesitando el toolchain. Si vuelve a fallar, el motivo queda ahora escrito en
  `ci/log/<run>-failure` (log entero del paso), y el sitio se publica igual.
