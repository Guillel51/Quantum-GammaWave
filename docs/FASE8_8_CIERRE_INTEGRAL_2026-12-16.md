# Fase 8/8 — cierre integral, limpieza y renovación visual (2026-12-16)

## Alcance

Cierre de la línea v3.4.x sobre el firmware v3.4.45: revisión del árbol, del portal y de la
documentación vigente, sin tocar el firmware ni la unidad FM-1 física. El firmware mantiene seis partes,
doce voces y diez motores.

## Pendientes heredados

1. **Publicación de v3.4.45.** Los tres commits de la Fase 7 estaban sin tag porque el primer
   `release package` falló en el `host tests`: el audit XIP vio `.lowbuf +24` por el glifo DIST y después
   `.bss +600` por el traslado de `ed_out`. El target AC791N ya pasaba el presupuesto. Se actualizó la
   foto de secciones con el ELF real del run `49860860371` (misma huella `.text`, `.bss 89060 -> 89660`,
   `.lowbuf 31124 -> 30548`, neto +24 B de icono, XIP libre 5 942 B) y el gate vuelve a medir contra la
   imagen real; no se movió ningún piso, reserva ni cap.
2. **Documentación desactualizada.** `docs/VALIDATION_MATRIX.md` encabezaba v1.11.1; ahora encabeza
   v3.4.45 con la evidencia HOST/TARGET/PUBLIC/HW de la línea actual y conserva su historial.
3. **Capturas y banner.** El banner y las capturas del portal se regeneraron desde los renders actuales
   del firmware (`tools/fw_shots.py`, `tools/make_banner.py`): HOME con la tira y las pantallas 3–5
   corregidas, visualizador, mixer, FX, master, presets, buses, mod, navegador, escala y acorde.
4. **Portal.** Se agregó el atlas de los diez motores con glifos propios, la sección de novedades reales
   de v3.4.45 (DIST, HOME, PRESETS y estado de brillo), dos capturas más de SCL y transiciones discretas
   de tarjetas; se mantuvo el inglés como idioma base y el español en la sección de donaciones.

## Brillo y hardware

Sin cambios: PA2 es el backlight activo-bajo, no hay PWM demostrado ni medición física; no se inventó
un valor de brillo. La FM-1 no se flasheó ni se escribió.

## Validación

- `[HOST]` `python3 web/test_site.py`: 0 FAILED sobre la fuente del portal.
- `[HOST]` Node: `web/test_web.mjs`, `web/test_backup.mjs`, `web/test_pkg_bounds.mjs` y
  `web/test_verify_only.mjs` (179 checks) verdes.
- `[HOST]` `tests/install_test.py`, `tests/panel_table_test.py`, `tests/boot_order_test.py`,
  `tests/readme_nav_test.py`, `tests/make_site_name_test.py` y `tests/ui_baseline_test.py` verdes.
- `[HOST]` Suite completa y gates de publicación: los corre CI en el push final; su resultado queda en
  el run del commit de cierre.
- `[PUBLIC]` `coherence_check.py` y `site_check.py` se verifican contra la release y el sitio desplegado.

## Estado

La release v3.4.45 se publica con el flujo normal del repositorio; este cierre no modifica el firmware y
no abre una versión nueva. Los únicos pendientes físicos siguen siendo la medición de brillo/PA2 y las
pruebas de flash/recuperación por unidad.
