# Auditoría de Fase 1 — 2026-12-05

Estado real del repositorio y de la cadena de publicación, medido hoy, no heredado de informes anteriores. Cada
línea dice de dónde sale el dato: árbol local, API de GitHub, un fetch del sitio público o un run de CI.

## 1. Árbol y ramas

- `main` en `9d83b28d`, árbol limpio, sin cambios sin commitear.
- Ramas remotas antes de esta fase: **1 340**. Después: **35**.
  - **1 257 eran `ci/log/<run>-<conclusion>`**: una rama por run con un commit que sólo añadía `ci/last-run.log`.
    La causa era `ci_diag.yml`, que hacía `git push origin HEAD:refs/heads/ci/log/${RUN}-${CONCLUSION}`. Ahora el
    log va como **artefacto del propio run** (`ci-diag-<run_id>`) y no se crea ninguna rama.
  - **48 más estaban completamente mezcladas** en `main` (0 commits fuera): borradas.
  - **34 quedan porque tienen commits que no están en `main`** (era `feat/`, `fix/`, `freebuff/`, `recovery/`,
    `integ/`, de v1.x–v2.x). No se borra trabajo ajeno: quedan listadas para revisión, no se pierde nada.

## 2. Tags, releases y entregas

- 309 tags, **312 releases publicadas**: cada tag de la línea 3.x tiene su release con 5 assets.
- `v3.1.9` (`9e93f54e`): release publicada el 2026-12-05T03:29:11Z, 5 assets, digests iguales a los locales, y el
  sitio público sirviendo ese paquete (descarga real de 610 879 B con `sha256 e81e9867…`).
- **La suite de host del árbol del tag `v3.1.9` está en rojo** (`tests/xip_snapshot.json` y el cap de
  `graph (the pages)` se actualizaron en `9d83b28d`, después del tag), así que el run `release v3.1.9` que corre
  sobre el tag no puede atestiguar. Un tag verde no se consigue moviéndolo ni subiendo la versión sin un cambio de
  firmware: queda como limitación declarada, y el orden correcto —instantánea, cap y píxeles **antes** del tag— es
  el que usan las releases siguientes.
- Host tests en `9d83b28d`: **success** (la suite entera, con ASan/UBSan).

## 3. Contradicciones de documentación encontradas y corregidas

| Dónde | Decía | Lo que el código mide |
| --- | --- | --- |
| `fmhub.json` | «A **six-track** groovebox … **296** factory presets» | `NPART 5` (cinco pistas) y 309 presets navegables + 2 kits legacy = 311 entradas |
| `site/index.html` | «**296** factory sounds» | 309 (+2 legacy), como el README y `tests/preset_audit_test` |
| `site/emulator/index.html` | «**296** Factory Presets» | idem — **pendiente**: esa página es parte del zip del emulador y no se puede cambiar sin volver a empaquetar el bundle; va con el próximo build del emulador |

El hub y el portal quedaron alineados con el árbol (el portal se genera desde `web/site/index.html`, que es donde estaba el número viejo); el hub sigue pasando sus propias reglas (`tools/check_fmhub.py`) y el
sitio sus 19 ids, 10 imágenes y 33 enlaces.

## 4. Por qué las suites tardan (y qué se hace)

Medido sobre el log del run de host de `9e93f54e`:

- pared total del job: **1 439 s (24 min)**; la suma de los 230 grupos `== …` es **408 s**.
- **Los otros ~1 000 s son compilación**: cada grupo precede a su propio `$CC … -o $OUT/<test>`, en serie, y son
  más de cien binarios que recompilan casi las mismas fuentes del firmware.
- El job de release corre la misma suite otra vez, así que una entrega completa paga dos veces esos 24 min (más
  el build AC791N y el WASM).

Conclusión: el costo no está en los tests sino en compilar cien veces lo mismo. La palanca correcta es un objeto
compartido del firmware con los juegos de flags que de verdad cambian (o sharding por grupos con sus artefactos
intermedios). Queda medido y anotado como trabajo de la próxima fase; **no** se toca a la ligera porque hoy esos
tests son la evidencia de la entrega.

## 5. Regla de latencia (2 h por respuesta)

Cumplida a partir de esta fase así:

1. Se verifica **en local** todo lo que no necesita toolchain: `release_verify.py`, `coherence_check.py`,
   `make_release.py --check`, `web/test_site.py`, `check_fmhub.py`, `site_check.py`, los renders de host.
2. Se commitea y se pushea; **la respuesta no espera** a un suite de 24–45 min: se informa qué run quedó
   corriendo y se comprueba al inicio del mensaje siguiente.
3. Un run rojo se lee desde el log del propio run (paso y línea), no desde una suposición.

## 6. Automatización y verificación nueva

- **`tools/release_verify.py`** (nuevo): una sola orden comprueba la cadena completa de una versión —
  bytes locales y sus dos `SHA256SUMS`, el tag anotado y en `main`, la **release publicada** con cada asset
  comparado por digest, el sitio público sirviendo **el mismo archivo descargado y hasheado**, el portal, el
  editor, el instalador, el registro del emulador y la tarjeta del hub con sus enlaces. Distingue tag de release y
  release de entrega servida; termina en rojo si falta cualquier eslabón.
  Corrido contra `v3.1.9`: **29/29 en verde**, incluida la descarga real del paquete.
- `ci_diag.yml` ya no ensucia el repositorio con una rama por run.
- Ramas remotas: 1 340 → 35, sin perder un solo commit (los 34 que quedan tienen trabajo que no está en `main`).
