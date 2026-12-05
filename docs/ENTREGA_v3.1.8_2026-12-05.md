# Entrega v3.1.8 — 2026-12-05

Primer incremento de la Fase 2. El paquete se ensambló con `tools/make_release.py --sync` desde los artefactos
que CI construyó del commit `db056be6`, no de un build local.

## Procedencia

| Pieza | Valor |
| --- | --- |
| Commit construido por CI | `db056be6576f2150a49488bdea50a34769415409` |
| `target build` (AC791N) | run `47465727371`, success, artefacto `ac791n-db056be6…` (id 15909620894) |
| `emulator` (WASM) | run `47465727438`, success, artefacto `emulator-db056be6…` (id 15909591939) |
| Registro del build | `release/build-manifest-v3.1.8.json`: `v3.1.8`, `commit db056be6576f`, `dirty []`, `identity FM-1_965` |
| Registro del emulador | `v3.1.8`, `commit db056be6576f` |

## Artefactos

| Archivo | Bytes | SHA-256 |
| --- | --- | --- |
| `release/felucca-v3.1.8.fwsc` | 610 879 | `09bdf752e86639943c5cb5f2031cf4d68eee569e3b18315db0881fde467216ad` |
| `release/felucca-v3.1.8.fwsc.manifest.json` | — | `59ed12470a4fc93cb46876fef139139e4241251335a8e29b6c33cb6cfbc92218` |
| `release/build-manifest-v3.1.8.json` | — | `5fe24ee36683df66625554bafe59662b091ea85443c4cf84c57855c06dbcf977` |
| `release/emu/qg1-emulator-v3.1.8.zip` | — | `794f802f9580735686e82ad3502b3f28ed323279af9b4cb04b513a136b7a859e` |

Dentro del paquete, según su registro: `felucca.bin` 581 792 B y `loader/ota.bin` 7 723 B.

## Medidas del build (del registro de CI)

- imagen 581 792 B; RAM `.data`+`.bss` 93 644 B de 98 304; pool 311 456 B con 9 056 B libres; LOWBUF
  31 412 B de 32 768.
- XIP: código 468 116 B, constantes 108 884 B.
- RAM code 3 940 B de 7 700; las llamadas alcanzan 9 272 B más allá del final del código.
- `.ram_text`: 1 193 instrucciones, sin llamadas; acceso a registros sólo en `hal/`.

Contra v3.1.7: imagen +256 B y XIP +248 B (+8 B de constantes) por el dibujo de los cuatro badges; RAM,
pool y LOWBUF quedan idénticos.

## Qué cambia

Los cuatro badges del FX y sus causas: `docs/FASE2_FX_BADGES_2026-12-05.md`. Ninguna función de DSP.

## Prueba nueva

`tests/seq_hold_test.c` (host, x86-64, las fuentes reales, en `tests/run_tests.sh`): fija que una nota
sostenida atraviesa el límite del loop, que su tope es el `LEN` del patrón (20 pasos en un patrón de 32 =
19 TIE) y que la reproducción no la re-dispara al volver al paso 0.

## Verificación

| Chequeo | Resultado |
| --- | --- |
| `tools/make_release.py --check` | ok |
| `tools/coherence_check.py` | ok — v3.1.8 en paquete, manifiesto, portal, emulador, instalador y editor; 1 496 archivos sin marca de merge |
| `web/test_site.py site` | 19 ids, 10 imágenes, 33 enlaces, 0 FAILED |
| `sha256sum -c` (raíz y `release/`) | OK |
| `ui_render --fxicons` (host, clang) | verde |
| Gate de píxeles | re-basado: 123 fotogramas (45 de ABOUT/SPLASH por los dígitos de la versión, 66 de las páginas con badge, 12 de TILT que ya no lleva el badge de CHORUS) |
