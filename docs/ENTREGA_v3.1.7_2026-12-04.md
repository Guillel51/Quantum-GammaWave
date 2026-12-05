# Entrega v3.1.7 — 2026-12-04

El paquete de esta versión se ensambló con `tools/make_release.py --sync` a partir de los artefactos que
GitHub Actions construyó desde el commit de versión, no de un build local y no de los artefactos de v3.1.0.

## Procedencia

| Pieza | Valor |
| --- | --- |
| Commit de versión (construido por CI) | `f94ed4ec09ec3cb613709841c4a2c2939dd051eb` |
| `target build` (AC791N, FIRMWARE.md) | run `47452661292`, success |
| `emulator` (WASM) | run `47452661255`, success |
| Artefactos descargados | `ac791n-f94ed4ec…` (id 15903766076), `emulator-f94ed4ec…` (id 15902004678) |
| Registro del build | `release/build-manifest-v3.1.7.json`, `version v3.1.7`, `commit f94ed4ec09ec`, `dirty []`, `identity FM-1_965` |
| Registro del emulador | `version v3.1.7`, `commit f94ed4ec09ec`, `emcc 6.0.11`, `dirty []` |

Los otros tres workflows de ese commit (`coherence`, `pages`, `tag and publish`) fallaron a propósito: el
paquete v3.1.7 todavía no existía. Es el gate diciendo "versión sin paquete", no un build roto.

## Artefactos

| Archivo | Bytes | SHA-256 |
| --- | --- | --- |
| `release/felucca-v3.1.7.fwsc` | 610 879 | `d16fbb1b393c6f28fcc194f377aacf0841d1f18c6a28e85ef0d54a9e4631a029` |
| `release/felucca-v3.1.7.fwsc.manifest.json` | — | `61d64cdb519abfc82a7a1d4b3b3b1d902f4cefdaa46b4862e4c8f252f582a12a` |
| `release/build-manifest-v3.1.7.json` | — | `cf6c3afb4b245d2ed6a458d6171490dd707c85fa597257131c0fe49751717a74` |
| `release/emu/felucca.wasm` | 1 407 840 | `888ea88109992c483e55b80ab41921e7bc08459aff466660cdb7aed4677b41e0` |
| `release/emu/qg1-emulator-v3.1.7.zip` | 561 772 | `5183139b1b3cda2109bfdd428f1c83d3a9b6596bc1e5a322450859f247863e56` |
| `site/firmware/felucca-3.1.7.fwsc` | 610 879 | `d16fbb1b…1a029` (los mismos bytes que el paquete) |

Dentro del paquete, según su registro: `felucca.bin` 581 536 B (`659a7501…f0126`) y `loader/ota.bin`
7 723 B (`e265fe69…21dd7`).

El sitio publica además el instalador (`site/webapp/installer/index.html`, 299 265 B), el Web Studio
(`site/webapp/editor/index.html`, 471 150 B), el portal (`site/index.html`, 51 650 B) y el emulador
(`site/emulator/`, portal 39 108 B + `worklet.js` 6 973 B + el mismo `felucca.wasm`).

## Medidas del build (del registro de CI, no estimadas)

- imagen 581 536 B; RAM `.data`+`.bss` 93 644 B de 98 304; pool 311 456 B con 9 056 B libres; LOWBUF
  31 412 B de 32 768.
- XIP: código 467 868 B, constantes 108 876 B.
- RAM code 3 940 B de 7 700; las llamadas alcanzan 9 520 B más allá del final del código.
- `.ram_text`: 1 193 instrucciones, sin llamadas.
- acceso a registros: sólo en `hal/` (`src/` y `loader/` limpios).

Contra v3.1.0: la imagen crece 16 B y el XIP 12 B (24 B más de código y 4 B más de constantes); RAM,
pool y LOWBUF quedan idénticos.

## Verificación local antes de publicar

| Chequeo | Resultado |
| --- | --- |
| `tools/make_release.py --check` | ok — release/, site/, instalador, editor y ambos `SHA256SUMS` describen un solo paquete |
| `tools/coherence_check.py` | ok — v3.1.7, paquete y manifiesto de acuerdo, el sitio sirve ese paquete, el registro del emulador coincide, 1 489 archivos sin marca de merge |
| `web/test_site.py site` | 19 ids, 10 imágenes, 33 enlaces, 0 FAILED |
| `tools/fm1_sign.py verify` | íntegro: SHA-256 `d16fbb1b…`, modelo de integridad sin firma, igual que v3.1.0 |
| `sha256sum -c SHA256SUMS` (raíz) | OK, 193 líneas |
| `sha256sum -c release/SHA256SUMS` | OK, 188 líneas |

## Dos arreglos que la entrega necesitó

1. **La plantilla del portal no tenía el bloque de apoyo.** `web/make_site.py` escribe `site/index.html`
   desde `web/site/index.html` sustituyendo `{{VERSION}}`; el bloque de Mercado Pago del commit `4869cd4b`
   se había aplicado a mano sobre `site/index.html`, así que un `--sync` lo habría borrado del sitio
   publicado. Se portó el bloque a la plantilla y ahora `sed 's/{{VERSION}}/3.1.0/g'` sobre la plantilla
   reproduce `site/index.html` byte a byte.
2. **`web/test_site.py` miraba la plantilla, no el sitio.** Leía `web/site/index.html` y exigía
   `Support Quantum GammaWave` / `DONATE`, la redacción en inglés que la plantilla conservaba; la sección
   publicada dice `Apoyá Quantum GammaWave` / `Donar con Mercado Pago`. El chequeo ahora nombra la copia
   que el lector recibe.

## Lo que sigue, automático

`tag and publish` crea el tag `v3.1.7` sobre este commit, publica los archivos y sus checksums, corre la
atestación de procedencia y despacha `release.yml`; `pages` despliega `site/` y verifica el origen con
`tools/site_check.py --expect-commit --expect-sha256 --expect-emu-commit`.
