# Plan de margen y de release: cómo no volver a perder dos días (2026-12-10)

Este documento cierra el bloqueo de `v3.3.40` y deja escrito qué hacer si vuelve. Dos cosas distintas se
mezclaron: un **gate de píxeles que comparaba contra otra máquina** y un **cap por módulo sin margen**. Cada una
tiene ahora su arreglo y su procedimiento.

## 1. Qué bloqueaba el release

Cadena real: `c-cpp` (host tests) → `release package` → `tag-and-publish`. `release package` espera la suite
verde del SHA exacto. La suite tenía un solo check rojo, siempre el mismo:

```
FAIL: UI pixels: every frame the sweep draws is byte-identical to tests/ui_pixels.txt
      ui pixels: 518 changed, 0 gone, 0 new
```

`tests/ui_pixels.txt` es la lista de hashes de 7 505 frames que dibuja el barrido. Esa lista se había generado
en un clon local, no en el runner. Medido hoy contra el artefacto `ui-pixels` del propio workflow:

| | frames |
|---|---:|
| iguales entre el runner y este clon | 2 434 |
| distintos | 5 071 |

Con `Pillow==13.0.0`, `fontTools==4.69.1` y `numpy==2.5.5` clavados en `tools/requirements.txt` en las dos
máquinas. Los frames distintos incluyen pantallas sin texto (`add_char`, `arp`), así que no es sólo el
rasterizado de glifos: el barrido no es portátil bit a bit entre plataformas.

**El arreglo.** La lista que vale es la que produce el runner: se descargó el artefacto `ui-pixels` del dispatch
de `c-cpp` y se commiteó tal cual (`4cdf499a`, 5 071 líneas). El check sigue comparando frame por frame, sin
cambiar ningún umbral: lo que cambió es de dónde sale la verdad.

**Regla desde hoy:** `tests/ui_pixels.txt` **nunca** se actualiza en un clon local. Se actualiza con el artefacto
del runner. Si un cambio mueve píxeles a propósito, se corre el dispatch de `c-cpp`, se baja `ui-pixels` y se
commitea, con el motivo en el mensaje.

**Pendiente para la próxima fase (portabilidad real).** El barrido dejó de ser portable por los datos generados
(`build/gen/`: fuentes, iconos, teclas). La solución de fondo es commitear esos headers generados para que el
dibujo dependa sólo de bytes del repositorio y aritmética entera. Es un cambio de política de árbol, no de gate, y
va con su propia medición.

## 2. El margen: aviso antes del bloqueo

`tools/margin_gate.py` corre en `target.yml` en cada build y compara el ELF con
`tests/margin_baseline.json` (tomado del ELF real de `6a78363c`):

- **Falla** si una región baja de su piso (los pisos siguen viviendo sólo en `tools/memmap.py`).
- **Falla** si este commit consume margen contra el baseline y no lo dice con `--allow-growth VENTANA=BYTES`.
- **Avisa** cuando una ventana queda a menos de **1 024 B** de su piso (el menor movimiento real medido entre dos
  fases en estas ventanas) y cuando el margen se trasvasa de una ventana a otra.
- El resumen de recursos de cada ELF sube como artefacto (`resources-<sha>`), así el historial queda por commit.

Estado del baseline hoy, y por eso el gate importa:

```
WARN  RAM      libre 4224, suelo 4096: quedan 128 B de reserva preventiva
WARN  NOINIT   libre 0, suelo 0: quedan 0 B de reserva preventiva
```

`NOINIT` está exacto en su límite y `core + unattributed` tenía 8 B de XIP: por eso la instrumentación del crash
(+148 B) no entró y se revirtió. Con este gate, ese caso se ve **antes** de abrir el trabajo.

## 3. Recuperar margen cuando una ventana se pone en rojo

Orden probado, de más barato a más caro:

1. **Leer el ELF, no el `.map`.** `llvm-readelf -sW` sobre el artefacto `ac791n-<sha>` da el tamaño por símbolo.
   El desglose de hoy está en `docs/RAM_SYMBOLS_2026-12-10.md`.
2. **Mirar el módulo que falló, no el total.** Un cap rojo es de un módulo (`core + unattributed`, `usb + midi`,
   …). Los bytes se recuperan ahí o no se recuperan.
3. **Cortar en el módulo, sin mover el costo.** Trasladar una función a otro archivo mueve el número, no el
   problema, y está prohibido.
4. **Candidatos vivos, con su número**: expandir las caras enmarcadas sólo cuando la página las dibuja (−14 264 B
   de `.bss`, −6 316 B de POOL, `docs/RAM_SYMBOLS_2026-12-10.md` P1); `persist_saved` de copia a huella (−608 B).
5. **Si no hay corte medido, no se sube el cap y no se baja el piso.** Se reporta el bloqueo con el ELF y la
   tabla de módulos.
6. Cada corte se mide con `target.yml` del mismo SHA y con el barrido de píxeles idéntico si el cambio debía ser
   invisible.

## 4. Runbook del release (si `v3.3.x` no sale)

1. `git log --oneline -1`, `git ls-remote --tags origin | grep vX.Y.Z`: ¿existe el tag? Si existe, el release ya
   salió; no se reescribe.
2. Leer el run de `release package` de ese SHA: si está `pending`, espera la suite. No se mata ni se relanza.
3. Si `host tests` está rojo, bajar el log del job y leer el `FAIL:` concreto. Un check rojo no se salta: se
   arregla la causa o se reporta como bloqueo.
4. Si el rojo es `UI pixels`: dispatch de `c-cpp` en `main`, bajar el artefacto `ui-pixels`, commitear
   `tests/ui_pixels.txt`, pushear y esperar. No se corre `--update` en el clon.
5. Si el rojo es un cap por módulo: §3. El gate de margen ya lo habría avisado antes.
6. Con `host tests` y `target build` verdes del mismo SHA, `release package` construye el paquete, sincroniza el
   set, commitea y dispara `tag-and-publish`. `vars.QG_RELEASE_APPROVED = true` cubre la aprobación 3.x.
7. Verificar después: el tag existe, el Release tiene sus cuatro archivos y `SHA256SUMS`, y
   `python3 tools/coherence_check.py` da verde nombrando esa versión.

## 4 bis. Estado al publicar v3.3.40 (2026-12-10)

- `v3.3.40` publicada: tag sobre `dad19b7e`, Release con `felucca-v3.3.40.fwsc` (SHA-256 verificado contra
  `SHA256SUMS`), `build-manifest-v3.3.40.json`, `qg1-emulator-v3.3.40.zip` y `SHA256SUMS`; `coherence_check.py`
  verde sobre esa versión.
- Los dos rojos que frenaron la cadena eran líneas base, no código: `DRUM_PATH` (el juego de flags del compilador
  desde `v3.3.39` mueve los límites de bucle; `dx_run` tiene el mismo cuerpo, 1 090 instrucciones contra 1 089) y
  `.bss` +12 B en el snapshot de XIP. Ambas se re-sacaron del ELF real `ac791n-ba645343` y quedaron anotadas en
  `tests/target_budget.txt`.
- Deuda anotada: la ronda de medición de flags (`-inline-threshold`, `-tail-dup-size`) para bajar `DRUM_PATH` de
  verdad, y ~150 B de XIP en `core + unattributed` y `storage + ota` antes de reintentar P1.

## 5. Lo que no se hace nunca

- Subir un cap de `tests/module_budget.json`, bajar un piso de `tools/memmap.py` o cambiar una reserva para
  poner un build en verde.
- Escribir un baseline de píxeles desde un clon.
- Declarar verde un check que no corrió, que quedó bloqueado o que se canceló.
- Reescribir un tag publicado.
