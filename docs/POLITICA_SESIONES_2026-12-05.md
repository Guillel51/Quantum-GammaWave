# Política permanente de sesión y de fase (2026-12-05)

Esta página es el desarrollo de §15 de `AGENTS.md`. La fijó el propietario para **todas** las fases, mensajes
y sesiones futuras, incluidas las que abran un chat nuevo, y no caduca. Si una tarea contradice algo de aquí,
la tarea se detiene y se pregunta; lo que no se hace es ignorarla.

## 1. Cuánto dura una sesión

| tipo de trabajo | objetivo | qué significa |
|---|---|---|
| fase completa | **1 h – 1 h 30 min** de trabajo efectivo | implementar, medir, probar, documentar, integrar |
| mensaje corto / tarea puntual | **30 min – 1 h** según complejidad | un arreglo, una medición, una página |
| límite absoluto | **2 h** | nunca se supera una sesión de Freebuff local |

Los tiempos son **objetivos flexibles, no esperas artificiales**. Una respuesta rápida no es una fase
terminada: si queda trabajo importante —una prueba sin correr, un presupuesto sin medir, un pendiente
heredado— se sigue trabajando hasta el objetivo de la fase o hasta el límite. Lo que no se hace es rellenar
tiempo: cuando el trabajo está hecho y verificado, la sesión termina.

## 2. Recursos: mirar antes y después

Al empezar y al terminar, con números, no con impresiones:

```bash
df -h .                                             # espacio
powershell.exe -NoProfile -Command 'Get-CimInstance Win32_OperatingSystem | Select FreePhysicalMemory,TotalVisibleMemorySize'
du -sh build release site docs                      # qué pesa
git status --porcelain                              # qué quedó sucio
```

Se libera **sólo** lo que se regenera: `build/`, `__pycache__`, `/tmp`, artefactos de una prueba, logs. Nunca
fuentes, `docs/`, `release/` con artefactos publicados, backups ni resultados medidos. Un proceso que se
cierra es uno que se puede volver a levantar con un comando (`python3 tools/emu_dev.py`, un servidor de
prueba); nunca se cierra un proceso del usuario que no sea de este trabajo.

## 3. Estado real del repositorio primero

Antes de la primera edición:

```bash
sh tools/local_session.sh --check
```

Dice árbol, rama, commit, upstream, si está limpio y qué herramientas hay. Los **pendientes heredados se
resuelven antes de avanzar**: un manifiesto que nombra otro commit, un release que quedó sin tag, una prueba
roja de la sesión anterior. Y una sola sesión escribe por repositorio; si `git status` no está limpio y no es
propio, se coordina antes de tocar.

## 4. Lo que no se toca

- Las **12 voces compartidas** no se reducen. Ni para entrar en el área de aplicación ni para bajar CPU.
- No se eliminan motores, presets, parámetros ni compatibilidad de formatos para hacer sitio.
- **El audio no se degrada**: un cambio invisible deja los renders de referencia idénticos; uno audible se
  mide y se dice qué se oye distinto.
- Sin `force-push`, sin `reset --hard` sobre historia publicada, sin borrar historial.

## 5. Clases de evidencia (AGENTS §4, sin excepciones)

HOST x86‑64, build AC791N, WASM, emulador de navegador y unidad física son **cinco afirmaciones distintas**.
Un test host no dice nada del pi32v2; un build no es una prueba; un emulador no es una unidad. En cada informe
se nombra la clase de cada número, y una prueba no realizada se declara **no realizada**, nunca "equivalente".

## 6. Versiones y releases

- Se mantiene la línea publicada **3.3.x**. Abrir 3.4.x o 4.x necesita autorización expresa.
- **Cambio de firmware** → sube `FELUCCA_VERSION`, build `--release`, sincronización, CHANGELOG, tag y push
  (§10 de `AGENTS.md`). `tools/release_gate.py` autoriza solo el **parche de una línea ya publicada** y sigue
  pidiendo `QG_RELEASE_APPROVED` para abrir una línea nueva.
- **Cambio que no toca el firmware** (workflow, test, herramienta, documento, texto del sitio) → no sube
  versión y no publica release. Debe dejar el árbol coherente: CI verde y manifiestos que nombren la versión
  que el árbol realmente es.
- Una entrega es **una**: firmware, instalador, documentación, manifiestos, SHA‑256, WASM, Web Studio, sitio,
  descargas y Firmware Hub desde el mismo commit, con los enlaces verificados.

## 7. Checkpoint

Si el límite de las 2 h llega antes que el final: commit de lo que compila y pasa, documento de estado con lo
medido, lo no probado y lo pendiente, y `git push`. La sesión siguiente arranca de `local_session.sh` y del
documento, no de la memoria de nadie.

## 8. Cómo se hace cumplir

| regla | herramienta |
|---|---|
| estado del árbol al empezar | `sh tools/local_session.sh --check` |
| comprobaciones que este host puede correr | `sh tools/local_session.sh` |
| ventanas de memoria del último build | `python3 tools/resource_map.py --check` (ahora corre aquí: usa `llvm-readelf` de `~/.qg-tools`) |
| coste de una parte más | `python3 tools/part_cost.py --parts 6` |
| release de una línea publicada | `python3 tools/release_gate.py v3.3.1` |
| firmware sin publicar | `python3 tests/release_due.py --strict` |
| coherencia de la entrega | `python3 tools/coherence_check.py` |

La política no es una lista de buenas intenciones: cada punto de arriba tiene un comando que lo comprueba.
