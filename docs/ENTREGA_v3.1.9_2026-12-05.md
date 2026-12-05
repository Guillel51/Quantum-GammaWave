# Entrega v3.1.9 — 2026-12-05

Corrige lo que la v3.1.8 no podía pasar: el margen del área de aplicación. El paquete se ensambló con
`tools/make_release.py --sync` desde los artefactos de CI del commit `3aba5e40`, no de un build local.

## Por qué hay una 3.1.9

La suite de host del árbol del tag v3.1.8 falló con

```
FAIL  window XIP is above its floor (2514 B free, floor 2560)
```

Los cuatro badges de la Fase 2 sumaban 248 B de XIP y el área de aplicación ya estaba contra su pared. El piso
de 2 560 B es el de publicación (`tools/budget.py`, `tests/resources_test.py`) y no se mueve para que un rojo se
vaya. La 3.1.8 queda publicada —sus bytes son válidos y sus digests coinciden—, pero su build atestiguado no
existe; la 3.1.9 la sucede con la suite en verde.

## Procedencia

| Pieza | Valor |
| --- | --- |
| Commit construido por CI | `3aba5e40e10073971eb76502b5a631a878111fb0` |
| `target build` (AC791N) | run `47471331581`, success, artefacto `ac791n-3aba5e40…` (id 15911099962) |
| `emulator` (WASM) | run `47471331250`, success, artefacto `emulator-3aba5e40…` (id 15911632149) |
| Registro del build | `v3.1.9`, `commit 3aba5e40e100`, `dirty []`, identity `FM-1_965` |
| Registro del emulador | `v3.1.9`, `commit 3aba5e40e100` |

## Artefactos

| Archivo | Bytes | SHA-256 |
| --- | --- | --- |
| `release/felucca-v3.1.9.fwsc` | 610 879 | `e81e9867c7d4395690411949dab88bf35ce8c3eb42adc38b1f64217292203f5b` |
| `release/felucca-v3.1.9.fwsc.manifest.json` | — | `f704686a2fc93772d41f4c08072df00ffb0a158ffac0a4afb0c7e35dff016de7` |
| `release/build-manifest-v3.1.9.json` | — | `4a5c51529b242c82c7d73f9e0e61e8277ad283b6132e24548978133a056f07e5` |
| `release/emu/qg1-emulator-v3.1.9.zip` | 562 977 | `1bf9647fae5def96e45a5a0a29b2ea4fb49c5a30c62e9cb03002231fd43a2665` |

## Medidas del build, antes y después

| | v3.1.7 (sin badges nuevos) | v3.1.8 (los cuatro casos) | v3.1.9 (compactos) |
| --- | --- | --- | --- |
| imagen | 581 536 B | 581 792 B | **581 568 B** |
| XIP código | 467 868 B | 468 116 B | **467 904 B** |
| XIP constantes | 108 876 B | 108 884 B | **108 872 B** |
| XIP código + constantes | 576 744 B | 577 000 B | **576 776 B** |
| gate del área (piso 2 560 B libres) | ok | **rojo: 2 514 B** | **ok** |
| WASM | 1 411 651 B | 1 411 651 B | **1 412 923 B** |
| RAM `.data+.bss` | 93 644 B | 93 644 B | 93 644 B |
| pool libre | 9 056 B | 9 056 B | 9 056 B |
| LOWBUF | 31 412 B | 31 412 B | 31 412 B |

La imagen queda 32 B por encima de la 3.1.7 y 224 B por debajo de la 3.1.8: los cuatro badges cuestan, en total,
32 B de imagen y 32 B de XIP sobre el árbol sin ellos, y el gate del área vuelve a verde con 2 560 B de piso. RAM, pool y ventana de streaming no se movieron en ninguna de las tres.

## Qué cambia en el dibujo

Los cuatro glifos se dibujan con pocas primitivas y colores del tema, sin la cadena `heat_col()`/`ux_mix()` por
barra: el SLICER marca el paso de la compuerta con el color de frente, el MASTER pone sus dos topes en la altura
de la señal y el M-WIDE abre sus dos lados según el ancho pedido. Medido en el render de host (x86-64, clang
`-O1`), `fx_emblem` pasa de 2 543 a 2 190 instrucciones.

## Verificación

| Chequeo | Resultado |
| --- | --- |
| `target build` y sus gates de presupuesto | success |
| `tools/make_release.py --check` | ok |
| `tools/coherence_check.py` | ok — v3.1.9 en paquete, manifiesto, portal, emulador, instalador y editor |
| `web/test_site.py site` | 19 ids, 10 imágenes, 33 enlaces, 0 FAILED |
| `sha256sum -c` (raíz y `release/`) | OK |
| `ui_render --fxicons` (host, clang) | verde |
| Gate de píxeles | re-basado: 97 fotogramas (about/about_rec/splash por los dígitos de la versión, master/msside/slbus/slicer por los glifos) |
