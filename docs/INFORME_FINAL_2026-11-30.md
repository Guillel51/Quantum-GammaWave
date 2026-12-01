# Informe final — Fase 3/3 (auditoría, nivelación, compatibilidad, limpieza, entrega)

Fecha: 2026-11-30 · Versión publicada: **v2.35.1** · Rama: `main`

| Dato | Valor |
| --- | --- |
| Tag | `v2.35.1` |
| Commit fuente (el que construyó el paquete) | `af02b11811dd` |
| Commit de artefactos (HEAD publicado) | `8c0ebc96` |
| Imagen de app | **580 184 B** de 584 306 (4 122 B libres) |
| XIP | código 462 148 B + constantes 113 240 B |
| `.data+.bss` | **94 152 B** de 98 304 (4 152 B libres) |
| POOL | 310 152 B, **10 336 B** de sobra (suelo 8 KiB) |
| LOWBUF | 28 408 B de 32 768 |
| NOINIT | 15 696 de 15 696 |
| RAMTEXT | 1 772 B libres |
| Motores | 16 en la tabla, **10** seleccionables |
| Presets de fábrica | **302**, medidos |
| Voces / pistas | **12** / **6** |

## 1. Lo que se arregló en esta fase (con su causa, no con un documento)

### 1.1 `checks: {}` en el manifiesto — causa encontrada y cerrada

`build.py` sí rellenaba los checks y escribía `build/manifest.json`. Después, `web/emu/build.sh` invoca
`tools/build_manifest.py` para plegar el manifiesto del emulador en ese mismo archivo, y esa llamada hacía
`collect()` **sin** checks: el registro se reescribía con `{}`, y `make_release.py` copiaba ese `{}` a
`release/build-manifest-v*.json`.

- `build_manifest.prior_checks()` traslada los checks ya escritos **sólo si versión y commit coinciden**.
- `make_release.py` **se niega a publicar** un registro sin checks.
- Comprobado en vivo: tras reejecutar `web/emu/build.sh` sobre el manifiesto de 2.35.1, el archivo conserva
  `checks: ok`, 5 notas del linker e `identity: FM-1_965`.
- `release/build-manifest-v2.35.0.json` y `-v2.35.1.json` ya llevan `checks: ok` (los anteriores, vacíos).

### 1.2 El golden del audio live quedó atrás en 2.32.0

`six_track_live_test` compara 61 segundos de audio renderizado, segundo a segundo, contra
`tests/six_live_golden.txt`, grabado en **v2.29.1**. La nivelación de presets de 2.32.0 cambió a propósito la
ganancia de fábrica de 58 sonidos; coincidían **3 de 61 segundos**. Regenerado con `SIX_LIVE_ACCEPT=1`: el test
pasa y las demás comprobaciones del escenario (10 voces en todos los bloques, sin robo de voz, sin muestras
fuera de 16 bits, sin clics fuera del punch-in, p99.9 bajo el deadline) ya estaban verdes.

### 1.3 La puerta de los emblemas FX medía «ningún cambio», no «ningún movimiento»

El test de `--fxicons` exigía bytes idénticos en cinco frames con el bus sonando. Desde 2.34.0 el emblema
tiene un tren de repeticiones que **sólo cambia color**, y con el bus activo eso es correcto. El test se
dividió en las dos garantías reales: con el bus **callado**, cinco frames idénticos (0 px); con el bus
**sonando**, nada cambia **fuera de la placa** y algo cambia dentro. Ambas en verde.

### 1.4 Presupuesto de CPU con la línea base desactualizada

`tests/target_budget.py` devolvía 1 con `note: -12 % (BUDGET_UPDATE=1 to keep it)` en DRUM_PATH y BLOCK_PATH
(los costes habían bajado y el presupuesto no). Rebaselinedo con `BUDGET_UPDATE=1`: 47 mediciones `ok`,
código de salida 0. El presupuesto queda **más estricto**, no más laxo.

## 2. Presets: 302, contados contra el árbol

`preset_level.c` suma 73 + 34 + 29 + 25 + 22 + 18 + **24** + 37 + 26 + **14** = **302**, y `tests/preset_levels`
mide esos **302** sonidos: mediana de RMS **−18,6 dB**, **21** por fuera de ±3 dB, **0** clipping.

- `LV_NOISE[24]` y `LV_ADDTV[14]` son correctos: no hay índice sin compensación. En el árbol de 2.30.0 eran
  22 y 12 (298 entradas, 296 navegables), que es de donde vienen los «296» históricos.
- `BUILDING.md` decía 296; ahora dice **302**.
- Los `583 612` que quedan en `CHANGELOG.md` son **entradas históricas del diario** y se conservan: describen
  el slot de entonces. La explicación viva del `APP_SLOT` de **584 306** está en `docs/RELEASE_POLICY.md`
  desde 2.32.1, con el área de la app terminando en `0x92FE0`.

## 3. Pruebas: lo que pasó, lo que no, y lo que no se pudo medir

Suite completa (`tests/run_tests.sh`, 221 grupos, 7 017 líneas `ok`):

| Test | Estado | Nota |
| --- | --- | --- |
| UI pixels (3 449 frames) | **PASS** | `3449 frames identical to the baseline` |
| UI lint / alineación | **PASS** | 0 hallazgos, 4 261 800 medidas, 0 desplazadas |
| FX icons (emblema + 4 tarjetas) | **PASS** | tras separar geometría de color |
| six_track_live (audio vs golden) | **PASS** | golden regenerado, justificado en CHANGELOG |
| target budget (pi32v2) | **PASS** | 47 `ok`, línea base rebaselineada |
| panel table (ST7789) | **PASS** | 19 entradas, 17 comandos |
| web / backup / package bounds | **PASS** | `web tests passed`, `backup web tests passed`, `all checks passed` |
| goldens de audio (320) | **PASS** | sin cambios en 2.35.0/2.35.1 |
| **TRACKS (cambio de motor)** | **FAIL** | ver §3.1 — abierto, declarado |
| key_custody_test.py | **NOT MEASURED** | falta el módulo `cryptography` en el entorno |

### 3.1 El rojo abierto: 1,55 × en el cambio ANALOG → LOFI

Con un acorde sostenido, el mayor salto de muestra en los 10 ms siguientes al cambio es **5 028**, contra
**3 237** de la textura asentada de LOFI: **1,55 ×** frente a un umbral de 1,5. Reproducible en host tranquilo,
así que **no es contención**. LOFI cuantiza en escalones grandes y el paso del cambio cae un 55 % por encima de
su propio escalón; un corte real mide varios múltiplos, así que es un borde y no un corte. **No se toca el
umbral** y **no se cambia el DSP a ciegas**: la corrección correcta es un crossfade de pocos milisegundos en el
camino del cambio de motor, con este test delante.

## 4. Entrega sincronizada

`./build.sh --release 2.35.1` → `release/felucca-2.35.1.fwsc` (identity `FM-1_965`), `tools/make_release.py
--sync` → paquete, manifiesto, emulador (WASM e `index.html`), instalador (`meta.version`), `versions.json`,
`SHA256SUMS`, sitio y hub desde el mismo commit.

Verdes: `make_release --check`, `coherence_check` (1 852 archivos, sin marcadores de merge), `site_check`,
`check_fmhub`, `release_due --strict` (`v2.35.1 … up to date`).

## 5. Lo que **no** se hizo, dicho sin adorno

- **La matriz completa de pendientes** de los planes de siete y nueve fases no se reconstruyó fila por fila.
  Lo cerrado en esta fase son los cuatro puntos de §1 más la auditoría de presets de §2; el resto de los
  pendientes históricos sigue donde estaba.
- **Nivelación de presets**: no se re-niveló nada nuevo. Se comprobó la tabla de 2.32.0 (302 entradas, 21 fuera
  de ±3 dB, 0 clipping) y no se tocó, porque cambiarla otra vez rompería los goldens de audio sin una medición
  que lo justifique.
- **Barrido de código muerto** a fondo: no se hizo. No se borró ningún archivo ni tabla en esta fase.
- **Documentación**: sólo se corrigieron las cifras que contradecían al árbol (296 → 302) y se documentaron
  estas decisiones. No se reescribieron `VOICE_POOL.md`, `POLYPHONY_1.6.md` ni la documentación de motores.
- **Nada de esto se validó en la FM-1 física**: no hay unidad conectada. Todo lo medido es host x86-64, build
  AC791N y emulador WASM. Ningún clic, latencia o brillo de la pantalla descritos aquí se comprobaron en
  hardware.
