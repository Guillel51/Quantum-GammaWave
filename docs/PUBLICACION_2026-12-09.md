# La publicación: qué falta, quién lo construye y cómo se repite sola

Escrito el 2026-12-09, al cerrar la etapa de temas, la de ARP/splash y la de tipografía 3D. Responde una
pregunta concreta: **este host no tiene toolchain pi32v2** (es ELF de Linux y aquí sólo hay Windows), así que
`./build.sh --release` no puede correr. ¿Cómo sale la versión, y cómo sale la siguiente sin que nadie lo
recuerde?

## La respuesta corta

La construcción **no se hace en este equipo**. La hace CI, en `ubuntu-24.04`, con la toolchain de JieLi y
emsdk descargados desde su hash fijo. Lo que este equipo sí hace es **decidir la versión**: subir
`FELUCCA_VERSION`, escribir la entrada del CHANGELOG y empujar `main`. Desde ahí todo es automático.

```
main (push)  ->  release_package.yml   construye, sincroniza, commitea el juego de release
             ->  (ese push) tag-and-publish.yml   verifica, etiqueta vX.Y.Z, publica el release
             ->  release.yml            construye y atestigua el tag (zvenson/fm1-build)
             ->  emulator.yml           emulador WebAssembly del mismo commit
             ->  pages.yml              sirve el sitio commiteado
```

## Qué workflow hace qué (medido en este árbol, no supuesto)

| workflow | dispara con | qué produce |
| --- | --- | --- |
| `target.yml` | dispatch o push a la rama | ELF AC791N y presupuestos: XIP, RAM, POOL, LOWBUF, `reach`, tope por módulo |
| `release_package.yml` | push a `main`, dispatch | `build.sh --release`, `make_release.py --sync`, `--check`, `coherence_check.py`, `web/test_site.py`; **commitea** `release/`, `site/`, instalador, editor y registros del emulador |
| `tag-and-publish.yml` | el push de `main` que hizo el anterior | verifica el paquete contra su manifiesto, crea el tag anotado `vX.Y.Z` y el GitHub Release |
| `release.yml` | tag `v*` o dispatch con `tag` | build compartido `zvenson/fm1-build`, atestación «Built from source on GitHub» |
| `signed-release.yml` | cambios en `release/` | hash, tamaño y manifiesto de cada paquete |
| `emulator.yml` | push con `firmware/**`, `web/**`… | emulador wasm y su prueba de humo |
| `pages.yml` | cambios en `site/` | publica el sitio commiteado |
| `coherence.yml` | push | versión, paquete, sitio e instalador dicen lo mismo |

`release_package.yml` es idempotente: si `release/felucca-<versión>.fwsc` ya existe, no construye ni
commitea nada. Por eso reintentar una publicación es seguro.

## Lo que quedaba a medias y cómo se cerró

1. **La versión.** `firmware/src/felucca.c` pasa de `v3.3.39` a **`v3.3.40`**.
2. **El CHANGELOG.** Entrada nueva arriba, con las tres etapas que estaban sin publicar y sus mediciones.
3. **El emulador y el instalador.** No se tocan a mano: `make_release.py --sync`, dentro de
   `release_package.yml`, escribe `site/versions.json`, `SHA256SUMS`, la etiqueta del editor y los registros
   del emulador desde el paquete recién construido. Hacerlo a mano es lo que produjo, en 1.3.8, un
   instalador que ofrecía el hash anterior.
4. **El primer paso, que era manual.** `tools/release_next.py` sube la versión, escribe la sección del
   CHANGELOG desde un archivo de notas, commitea y (con `--push`) empuja `main`. Rechaza un árbol sucio, una
   rama que no sea `main` o una `main` atrasada respecto de `origin/main`.

## El comando, para las próximas fases

```
python3 tools/release_next.py --dry-run              # qué versión saldría y con qué notas
python3 tools/release_next.py --notes notas.md       # sube la versión y escribe el CHANGELOG
python3 tools/release_next.py --notes notas.md --push # y empuja main: el resto lo hace CI
```

Una fase nueva termina siempre igual: gates en verde en `target.yml`, nota escrita, `--push`, y se sigue
con la siguiente sin dejar trabajo sin publicar. Es la regla 1 de `docs/RELEASE_POLICY.md`, sólo que ahora
cabe en un comando desde Windows.

## Dónde se mira si algo falla

| síntoma | dónde |
| --- | --- |
| el paquete no aparece | `release_package.yml`, job `package`: primer error de `build.sh` o de `check_build_env.py --strict` |
| el tag no se crea | `tag-and-publish.yml`: «the package for that version is here and verifies» |
| el release no se atesta | `release.yml`, job `build`: el SHA del workflow compartido está fijado en el archivo, no se mueve |
| el sitio sirve la versión vieja | `pages.yml` y `site/versions.json` en el commit del paquete |
| el build no entra | `target.yml`: ventanas XIP/RAM/POOL/LOWBUF y tope por módulo (`tests/module_budget.json`) |

## Lo que esta publicación no prueba

- No hay unidad física: la versión se publica con las pruebas de host y de CI, y el panel real sigue sin
  verificar. La nota del release lo dice.
- El salto de sonido del arranque (`pop`) está corregido en la lógica y medido en el host, no en un
  altavoz.
