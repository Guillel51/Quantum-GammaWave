# FASE 3/10 — Optimización del sistema gráfico y assets (2026-12-17)

Clase de evidencia: **[AC791N]** ELF del job `target build` de CI (run `50074126472`, commit
`164d89ab`). No hubo lectura ni escritura en la FM-1 física. Las pruebas de host se marcan **[HOST]**.
La versión publicada es la que produce `tools/ship.py` al cerrar esta fase (`v3.4.47`).

## 1. Inventario y auditoría

Se auditó el sistema gráfico completo: fuentes rasterizadas (`tools/gen_aa_font.py`), iconos
(`tools/gen_aa_icons.py`), keycaps y arcos de knob (`tools/gen_aa_keycaps.py`), paletas
(`tools/gen_ui_palettes.py`), motores de dibujo (`firmware/src/gfx.c`, `icons.c`, `ui*.c`), capturas
y assets del portal (`assets/screenshots`, `assets/ui-art`, `site/assets`, `web/site/assets`) y los
recursos del emulador/Web Studio.

Hallazgos relevantes:

- **Iconos:** de las 114 celdas de 12 px, 6 eran el mismo bitmap dos veces (`w_sin`/`w_sqr`,
  `w_pls`/`pulse`, `arp`/`loop`, `voice`/`trio`, `steps`/`quantize`, `hold`/`x_lock`). `AI12_IDX`
  podía apuntar a una sola celda sin cambiar ningún píxel.
- **Fuentes:** la cara M (IBM Plex Mono 15 px, 2 fases) tenía 11 bitmaps idénticos entre fases; el
  generador los escribía dos veces en el flujo y los comprimía por separado.
- **Keycaps y paletas:** 22 píldoras y 27 paletas (22 activas) sin entradas duplicadas; los
  presupuestos de `tests/asset_budget.py` ya estaban dentro de sus techos y no se tocaron.
- **Assets PNG:** las capturas del portal y de la galería tenían metadatos/compresión no óptima;
  `optimize=True` de Pillow reduce el archivo sin cambiar un solo píxel.
- **Duplicados justificados:** `web/site/assets` es la fuente que `web/make_site.py` copia a
  `site/assets`; `assets/ui-art/art` es el conjunto GPL de arte de referencia que sincroniza
  `tools/generate_screenshots.py`. Se conservan; no se añadió ningún asset nuevo.
- **Batería:** el firmware solo conoce `usb.config && !usb.suspended` (host USB configurado y no
  suspendido). No existe señal de corriente ni de estado de carga en los datos que lee. El estado se
  llamaba `BATT_CHG` y el comentario decía «CARGANDO», lo que afirmaba una carga que el hardware no
  informa; pasa a `BATT_USB` («host USB conectado»). Las cuatro formas siguen siendo distintas en
  color y en GREY/MONO: baja (marco vacío), normal (1–2 celdas), completa (3 celdas y punta caliente)
  y host USB (marco de acento y rayo).

## 2. Cambios implementados

1. `tools/gen_aa_icons.py`: deduplica celdas idénticas por bytes dentro de cada tamaño; `AI12_IDX`
   mapea todos los nombres a la celda compartida. `AI12_N` pasa de 114 a 108 celdas.
2. `tools/gen_aa_font.py`: deduplica bitmaps idénticos `(bw, bh, bytes)` antes de empaquetar; las
   entradas de `AF_*_G` comparten el mismo offset de flujo.
3. `firmware/src/ui_draw.c` y `tests/ui_test.c`: `BATT_CHG` → `BATT_USB`, comentarios y nombre de la
   comprobación alineados con la evidencia disponible.
4. Reoptimización sin pérdida de 27 PNG (capturas, arte de referencia y capturas del portal) con
   verificación de que modo, tamaño y bytes de píxel no cambian.
5. `tests/ram_holes_baseline.json` y `tests/xip_snapshot.json`: actualizados con la medición real del
   ELF de CI (el padding cambia +4 B por recolocación de alineaciones; no se debilita ningún umbral).

## 3. Resultado medido (AC791N)

Antes: ELF de `v3.4.46` (`fcf1c536`, job `target build` verde). Después: ELF de `164d89ab`, run
`50074126472` (target verde; el emulador del mismo código de firmware pasó en el run `50071080981`
de `2d99f9c4`).

| Dato | Antes | Después | Diferencia |
|---|---:|---:|---:|
| Imagen (`tools/budget.py`) | 580 372 B | **580 272 B** | **−100 B** |
| Código XIP | 575 580 B | **575 480 B** | **−100 B** |
| XIP libre (ventana de 585 728) | 5 356 B | **5 456 B** | **+100 B** |
| RAM `.data+.bss` | 88 544 B | 88 548 B | +4 B |
| Ventana RAM usada | 88 588 B | 88 592 B | +4 B |
| Ventana RAM libre | 9 716 B | **9 712 B** | −4 B |
| POOL usado / libre | 313 440 / 14 240 B | **313 056 / 14 624 B** | **+384 B libres** |
| LOWBUF usado / libre | 30 548 / 2 220 B | **30 340 / 2 428 B** | **+208 B libres** |
| `.data+.bss` (símbolos) | 88 544 B | 88 548 B | +4 B |

Detalle de símbolos:

| Símbolo | Antes | Después | Diferencia |
|---|---:|---:|---:|
| `AF_M_DATA_B` (POOL) | 6 316 B | **5 906 B** | **−410 B** |
| `AI12_DATA_B` (LOWBUF) | 4 044 B | **3 835 B** | **−209 B** |
| `AI12_OFF` | 228 B | **216 B** | **−12 B** |
| `AI12_INK` | 228 B | **216 B** | **−12 B** |
| `LZ4_TAB_BLOB` | 27 007 B | **26 930 B** | **−77 B** |
| `AI16_DATA_B` | 1 954 B | 1 955 B | +1 B |
| `AI12_IDX` | 139 B | 139 B | 0 B |

La RAM no baja porque el enlace recoloca alineaciones y el padding sube 4 B (302 B en 73 huecos
frente a 298 B en 70); aun así quedan 9 712 B libres en la ventana RAM y el POOL y LOWBUF ganan
384 B y 208 B. El `ram_holes` de CI pasa contra la nueva baseline exacta.

Assets del repositorio: **−22 057 B** en 27 PNG (10 119 B en `site/assets/shots`, otros 10 119 B en
`web/site/assets/shots`, 1 267 B en `assets/screenshots`, 552 B en `assets/ui-art/art`), con píxeles
idénticos verificados por comparación de `tobytes()`.

## 4. Auditoría de pantallas y paletas

- Las 27 paletas y 22 activas se mantienen sin cambios de datos; `gen_ui_palettes.py` conserva sus
  comprobaciones de contraste y el barrido de UI de CI revisa todas las pantallas en todas las
  paletas (GREY, MONO, LINE, LARGE, alineación y desbordes).
- Ningún cambio de esta fase altera píxeles: los iconos y fuentes deduplicados decodifican a los
  mismos nibbles, los PNG conservan sus píxeles y el cambio de batería es de nombre/comentario.
  Por eso la baseline de píxeles del runner no necesita moverse.
- El barrido completo de UI y las pruebas de host corren en el job `host tests` del commit de
  release; el resultado se registra en el cierre de la release.

## 5. Pruebas ejecutadas y pendientes

- **[AC791N]** `target build` run `50074126472`: **success** (incluye `budget.py`, `margin_gate.py`,
  `ram_holes`, `resources_test.py`, `asset_budget.py`, `xip_gate.py`).
- **[AC791N]** `emulator` run `50071080981` sobre `2d99f9c4` (mismo código de firmware): **success**.
- **[HOST]** `UI_ONLY=dice_all` con los headers regenerados: **passed** (compilación local con
  llvm-mingw, sin cambios de píxeles).
- **[HOST]** `tests/font_charset_test.py`, `web/test_site.py` y `tools/coherence_check.py` antes del
  bump: **ok**.
- **[HOST]** `tests/resources_test.py` sobre el ELF de CI descargado: **14 checks, 0 FAILED**.
- **[HOST]** La suite de host completa (incluye `ui_render`, `ui_pixels`, ASan/UBSan y el barrido de
  7537 frames) se ejecuta en CI para el commit de release; ver el run final de `v3.4.47`.
- No se declaró validación en FM-1 física, carga real de batería ni audio físico: bloqueado por
  ausencia de unidad. No se inventaron estados eléctricos ni mediciones de hardware.
