# FASE 5/6 — integración total, target build, release candidate y coherencia

## 1. Resultado de la integración, medido

El paquete que se publicó como **v3.6.9** se construyó en el commit `aba0f9cc`. Todo lo que hay en `main`
después de ese commit es esto:

| archivo | líneas | qué es |
|---|---:|---|
| `docs/FASE2_WATCHDOG_113_2026-12-28.md` | +78 | análisis de las capturas |
| `docs/PHASE2_RESOURCE_RELEASE.md` | +159 | medición de recursos |
| `docs/PHASE3_WATCHDOG_STABILITY.md` | +139 | IRQ, multicore, DMA, watchdog |
| `docs/PHASE4_STORAGE_MUSICAL_REGRESSION.md` | +106 | storage y regresión musical |
| `tests/storage_cut_test.c` | +68/−7 | cortes dentro de la página (600 cortes) |
| `tools/budget.py` | +26/−7 | la pasada por nombre sobrante, de 35 s a 2,9 s |

**`git diff --stat aba0f9cc..HEAD -- firmware/` no devuelve una línea.** El firmware del árbol es, byte a
byte, el que se publicó como v3.6.9. No hay cambio de linker, ni de presupuesto, ni de manifiesto, ni de
workflow de build, ni de `tests/module_budget.json`, ni de `tests/margin_baseline.json` después de ese
commit (esos dos se re-basaron en `1bd05228`, que es el commit del firmware que se empaquetó).

Consecuencia directa: **una versión nueva no tendría firmware nuevo.** Subir a v3.6.10 y publicarla daría
un número que no corresponde a ningún cambio del binario, que es exactamente lo que §10 prohíbe. La release
candidate de esta fase es **v3.6.9**, y sus artefactos ya existen y verifican.

## 2. Build real y artefactos

Los produjo CI, no este host (el toolchain pi32v2 es un ELF de Linux y acá no hay WSL ni Docker):

| artefacto | origen | tamaño | verificación |
|---|---|---:|---|
| `felucca-v3.6.9.fwsc` | `release package` (run del commit `1bd05228`) | 610 572 B | `fm1_sign.py verify` en `tag and publish` |
| `felucca-v3.6.9.fwsc.manifest.json` | el mismo run | 3 105 B | `coherence_check` + `make_release --check` |
| `build-manifest-v3.6.9.json` | el mismo run | 2 549 B | commit, versión e identidad dentro |
| `qg1-emulator-v3.6.9.zip` | `emulator` | 579 649 B | el registro del emulador nombra el commit |
| `SHA256SUMS` | el mismo run | 51 607 B | verifica contra el paquete del árbol |
| ELF / MAP / `.bin` | `target build` | imagen 580 964 B | `resource_map` + `xip_gate` |

Comprobado en este host sobre el árbol: `coherence: ok — v3.6.9, package and manifest agree, the site serves
that package and names it in the emulator and the installer, the emulator record matches the build,
SHA256SUMS verifies`. Cinco partes por imagen (`parts 5`); la imagen de seis sigue en cuarentena y no entra
en ninguna configuración de producción.

## 3. Recursos: baseline y candidato son el mismo binario

Como el firmware no cambió, la comparación baseline/candidato es una identidad, y por eso se puede afirmar
sin margen de duda:

| ventana | usado | tamaño | libre | piso |
|---|---:|---:|---:|---:|
| XIP | 580 964 | 584 306 | 3 342 | 2 304 (ideal 4 096) |
| POOL | 311 648 | 327 680 | 16 032 | 8 192 |
| RAM (`.data`+`.bss`) | 88 648 | 98 304 | 9 656 | 4 096 |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 |
| NOINIT | 15 652 | 15 696 | 44 | 0 |
| RAMTEXT | 3 848 | 5 008 | 1 160 | — |
| `.c1_text` | 172 | — | — | — |

| módulo | medido | tope | margen |
|---|---:|---:|---:|
| ui | 133 236 | 133 376 | +140 |
| graph | 120 058 | 120 064 | **+6** |
| graph + seq | 71 564 | 71 680 | +116 |
| core + unattributed | 47 334 | 47 360 | **+26** |
| engines | 30 580 | 30 720 | +140 |
| fx + slicer | 26 744 | 26 880 | +136 |
| storage + ota | 19 802 | 19 968 | +166 |
| voice + mod | 17 462 | 17 664 | +202 |
| usb + midi | 4 160 | 4 352 | +192 |
| libc | 330 | 512 | +182 |

Ningún módulo excede su cap y ningún piso se tocó. **El margen preventivo real que la fase pide no está
todavía**: `graph` tiene 6 B y `core` 26 B, y el ideal de XIP está 754 B por encima de lo libre. Ese margen
no se inventa moviendo topes; sale de la única palanca medida que llega (`param_desc_t` de 12 B a 8 B,
1 408 B), que es un cambio de firmware y por lo tanto su propia release. Queda declarado como el trabajo
que abre la próxima versión, no como un resultado de esta.

## 4. Gates y dónde corrió cada uno

| gate | dónde | resultado |
|---|---|---|
| host tests (ASan + UBSan incluidos) | CI, commit del firmware `1bd05228` | **verde** |
| storage cuts (600 cortes, 40 objetos) | este host | verde |
| ASan/UBSan sobre `ui_test` (`load_draw`, `load_fuzz`) | CI (`run_tests.sh`) | verde |
| concurencia `mc_*`, `audio_sup` con mutantes | CI + este host (`mc_busy`, `mc_wait_bound`, `audio_supervisor`) | verde |
| audio regression (`audio_quality`, `stress_live`) | CI | verde |
| golden renders (`tests/golden.txt`) | CI | verde |
| golden UI (7 601 cuadros) | este host (`ui_baseline_test`) + CI | verde |
| target build (AC791N, cinco partes) | CI | **verde** |
| resource map / `budget --gate` / `margin_gate` | este host | verde (`0 fallo(s)`) |
| `xip_gate` contra el snapshot | este host | verde |
| emulator / WASM | CI | verde |
| coherence | este host + CI | verde |
| security / installer / package | CI (`release package`, `tag and publish`) | verde |

No se desactivó ningún gate ni se alteró ningún umbral en esta fase.

## 5. Release candidate

**La release candidate es v3.6.9, y ya está publicada.** Sincroniza en un solo commit (`aba0f9cc`): firmware,
`.fwsc`, manifiesto, `SHA256SUMS`, `versions.json`, portal, descargas, emulador/WASM, instalador, README y
CHANGELOG. La línea sigue en 3.6.x; no se creó ningún 3.7.x y no se creó ningún tag nuevo en esta fase.

Lo que **no** se hizo, a propósito:

- no se subió a v3.6.10, porque el firmware no cambió y un número sin binario nuevo es un número que miente;
- no se creó un tag antes de tener el paquete verificado: el tag `v3.6.9` ya existía y `tag and publish` es
  idempotente, así que un push de documentación no lo mueve ni lo duplica;
- no se instaló nada en el FM-1.

## 6. Lo que abre la próxima versión

1. `param_desc_t` a 8 B: 1 408 B de XIP, cubre los 754 B del ideal y deja margen real en `graph`, `core` y
   `ui`. Es la única palanca medida que llega sin recortar capacidad.
2. `.noinit`: 44 B libres; cualquier testigo nuevo tiene que entrar sacando otro.
3. Watchdog #113: falta una captura del firmware actual con su sha.
4. `edit_param`: 3 608 B de marco, sin arrays locales; buffer compartido fuera del stack, medido contra `ui`.

## 7. Nota sobre los runs de los commits de documentación

En un commit que no toca `firmware/`, el `target build` del run anterior puede aparecer **cancelled**: el
grupo de concurrencia de `target.yml` cancela el build viejo cuando llega un push nuevo del mismo árbol de
trabajo. No es un fallo: el build que cuenta es el del commit que sí trae firmware (`1bd05228`, verde), y es
el que produjo el ELF y el paquete que se publicaron. Un run cancelado no se lee nunca como un gate rojo ni
como un gate verde: se lee como un run que no llegó a medir.
