# FASE 8 (2026-12-03) — Cierre: cifras reales, banner nuevo y estado de los gates

Versión `v2.42.22`. Evidencia: **build AC791N**, **host x86** para los tests, y el sitio servido. Ninguna medida es de
una FM-1 física.

## 1. Cifras del sitio, corregidas contra la fuente

El sitio anunciaba **296** sonidos de fábrica y **22** paletas; el README decía 302. Contado con
`tests/preset_audit_test` sobre las tablas reales de los motores:

| motor | presets | | motor | presets |
| --- | --- | --- | --- | --- |
| ANALOG | 73 | | DRUM | 21 |
| PHASE | 34 | | NOISE | 24 |
| LOFI | 29 | | FM6 | 37 |
| VOICE | 25 | | WTABLE | 26 |
| WHEEL | 25 | | ADDTV | 17 |

**311 presets** (0 silenciosos, 0 duplicados, 0 fuera de rango, DC máx 1,48 %). **19 paletas** vivas
(`UI_NPAL_LIVE`; AMBER, ICE y VIOLET están retiradas). Corregido en `site/index.html`,
`site/emulator/index.html`, `site/i18n.js` (ES/EN/ZH) y `README.md`.

## 2. Banner nuevo, sin inventar el dispositivo

`assets/branding/quantum_banner.png` (2 400 × 900) y `site/assets/og.png` (1 200 × 630) se rehicieron desde cero:
fondo oscuro con gradiente y rejilla tenue, tipografía Michroma/ChakraPetch/IBM Plex (las del repositorio),
y **tres capturas auténticas del firmware** —HOME, EDIT · ANALOG y DRUM-X— en marcos con relieve.

**No hay fotografía real del M-VAVE FM-1 en el repositorio**, así que **no hay recorte del dispositivo**: no se
sustituyó por una imagen generada. El recurso que falta está declarado aquí y en el README; cuando exista una foto
con fondo neutro, el banner puede montarla en el tercio derecho sin rehacer la composición.

## 3. Gates de la fase

| gate | estado |
| --- | --- |
| `make_release --check` | ok |
| `coherence_check` | ok |
| `site_check` | ok |
| `check_fmhub` | ok — «every rule the hub publishes holds» |
| `release_due --strict` | ok |
| `preset_audit_test` | 311 presets, passed |
| `resources_test` | 13/13 |
| `ui_render` | 217 × 22, 0 lint, 0 desalineaciones |
| `install_test`, `test_web`, `test_backup`, `test_pkg_bounds` | ok |

## 4. Lo que esta fase NO cierra

- **Custodia de claves**: el test sigue sin ejecutarse por falta de la dependencia `cryptography` en el entorno.
  Estado **NOT MEASURED**, no aprobado.
- **POP de encendido**: sin instrumentar y sin probar en hardware. **NOT MEASURED**.
- Auditoría de instalador con dispositivo real, recuperación tras desconexión y compatibilidad de JEDEC en unidad
  física: **NOT MEASURED** (no hay FM-1 aquí; los dos IDs siguen en la allowlist del código).
- Puntos 2 a 6 de la fase 7/8 (Echo Field, emblemas de DELAY, REVERB/FX LATCH, bugs de botones en HOLD, batería,
  popup de presets, 0,8 s del splash): **no implementados**, con la razón medida de siempre — **830 B** de aire de
  XIP y una pantalla de motor de **1 026–1 084 B**.
