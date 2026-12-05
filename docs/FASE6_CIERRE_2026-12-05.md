# Fase 6 — cierre del plan: qué pasó, qué no, y con qué evidencia (2026-12-05)

Release de cierre: **v3.3.0**, paquete `felucca-v3.3.0.fwsc` (610 879 B, SHA-256 `12a1fbbb…`), build y emulador
`be059e16`, publicado como GitHub Release con cinco adjuntos (paquete, sus dos manifiestos, `qg1-emulator-v3.3.0.zip`
y `SHA256SUMS`) y servido por el sitio. El firmware es el de v3.2.0: no hay un cambio de audio, guardado ni
interfaz entre las dos versiones (ver `CHANGELOG.md`).

## 1. El defecto que la fase encontró antes de cerrar

`tests/manifest_test.py` falló en su mitad «live»:

```
manifest: live: this tree's manifest verifies   FAIL
    commit df519e057f541452ad89d7dc92506cc754000374 in the manifest,
    ceea97018f3a200382aa1f6f2ed5d4012fbd7507 is the code being checked
```

El paquete publicado en v3.2.0 se construyó en `df519e05`; después de ese release el árbol se movió en `tools/`
(`make_release.py` pasó a escribir con `newline="\n"`, la corrección del CRLF que había dejado un `SHA256SUMS`
cubriendo bytes que git no guarda). El manifiesto nombraba código que ya no era el del árbol: §5 lo prohíbe y bajar
la comprobación estaba fuera de discusión. Por eso el cierre es **v3.3.0** y no una reetiqueta de v3.2.0: un número
nuevo para un paquete nuevo, sin reutilizar ni mover nada.

Tras el reensamblado, las tres comprobaciones «live» quedan en verde sobre HEAD: el manifiesto verifica, nombra este
commit (o uno con estas fuentes) y nombra esta versión.

## 2. Puertas de la fase

| Puerta | Resultado | Clase |
|---|---|---|
| Suite host: `seq_hold_test`, `project_test`, `preset_swap_test`, `upreset_test`, `part_scale_test` | verde | host x86-64 |
| Auditoría de presets (`preset_audit_test`) | **311 presets: 0 silenciosos, 0 duplicados exactos, 0 nombres repetidos, 0 fuera de rango, 0 con DC > 2 %** | host x86-64, estructura y señal |
| Biblioteca de presets (`preset_library_test`) | **309 de fábrica** (ANALOG 73, PHASE 34, LOFI 29, FORMANT 25, WHEEL 25, DRUM 19, NOISE 24, FM6 37, WTABLE 26, ADDTV 17), 299 nombres únicos, 16 nuevos, legacy 10/11 conservados | host, tablas |
| Categorías (`preset_categories_test`) | 309/309 con una categoría primaria | host, tablas |
| Slots (`preset_slots_test`) | 319 presets dentro de sus 6 slots | host, tablas |
| Orden de cambio de preset (`preset_change_order_test`) | sin reset sin guarda | host |
| Capturas de interfaz (`ui_render`) | **6126 imágenes, 219 pantallas × 22 paletas, 0 hallazgos de lint, 0 de alineación, 0 de tinta sobre su propio color** | host, render |
| Escala por pistas (`part_scale_test`) | 8 motores, 1..5 partes, 5 partes ≤ 2,73× una (la aserción exige ≤ 5,25×) | host, `clock()` |
| `make_release --check`, `coherence_check`, `manifest_test` (live), `install_test`, `panel_table_test`, `fmhub_card_test`, `boot_order_test`, `chip_test` | verde | Python, sobre el árbol |
| Build AC791N | verde en CI (`target build`), artefacto `ac791n-be059e16…` con `.dis/.map/.elf` | CI, pi32v2 |
| Build WASM | verde en CI (`emulator`), `emulator-be059e16…` | CI, emcc |
| Publicación: `coherence`, `pages`, `tag and publish`, `signed release` | verde | CI |
| Sitio en vivo (`tools/site_check.py`) | **todas las comprobaciones**: el portal imprime la versión publicada, ofrece el emulador, el instalador ofrece esa versión y la página es la del checklist Verify Only, el SHA-256 del WASM es el del manifiesto | sitio en vivo |
| Suite host completa en CI (`host tests`) | **en curso al cerrar este documento** | CI |

## 3. Lo que esta fase no probó

- **Nada en la FM-1 física.** No hay lectura de JEDEC, ni geometría, ni escritura, ni recuperación medidas en una
  unidad; §3 del documento de operación prohíbe escribir en la del dueño. Todo lo anterior es host, CI y sitio.
- **El emulador y Web Studio no se navegaron.** `site_check` verifica que el sitio sirve el WASM del manifiesto y
  que las páginas ofrecen la versión publicada; no es un recorrido de la interfaz en un navegador.
- **`tests/run_tests.sh` local sigue bloqueado**: necesita `build/gen/preset_pack.h` y `lz4_tables.h`, que salen del
  compilador pi32v2 (Linux ELF) que este host no tiene. En CI sí corre.
- **`tests/frame_bench.c` (coste de dibujo) no enlaza en mingw**: `undefined symbol: clock_gettime64`. El coste de
  renderizado por pantalla sigue sin número propio.
- **Segundo núcleo en el destino**: el reparto 3/2 y su fallback no se midieron en el AC791N en esta fase.

## 4. Pendientes que pasan a la siguiente

1. Un formato de proyecto extensible y espacio de ids (una fase entera de capacidad, condición de MSEG y de los
   procesadores de modulación).
2. Coste de dibujo por pantalla (`frame_bench` en CI).
3. Recorrido del emulador y de Web Studio en un navegador real, con capturas.
4. Las mediciones que sólo la unidad puede dar (JEDEC, geometría, escritura, recuperación) cuando el dueño las
   autorice.
