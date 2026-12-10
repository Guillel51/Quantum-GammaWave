# FASE 7 — el reporte se identifica, y el margen real de v3.3.41 (2026-12-10)

Esta fase continúa `docs/FASE6_ESTABILIDAD_2026-12-10.md`. La regla no cambia: ninguna causa inventada, ninguna
afirmación de hardware, y cada número medido del ELF real de CI.

## 1. El fallo del 2026-12-10: qué se pudo y qué no

- La captura disponible sigue siendo la **segunda página** (`BRANCH TRACE`). La primera (`CAUSE`, `VEC`, `STK`) no
  está. Sin ella el firmware no declaró causa.
- La resolución de direcciones contra el ELF de `6a78363c` **no es identificación**: `PC 02005B96` cae entre dos
  instrucciones de ese binario (multiplos de 4), así que el firmware instalado no era ese. Se mantiene como
  hipótesis, no como causa, tal como pide §1.
- **No existe** el ELF del firmware instalado en la unidad, ni el MAP, ni los SYMS. Ninguna resolución de
  dirección puede cerrar esa brecha sin ellos. Queda como **causa no identificada**.
- Lo que sí faltaba y se podía arreglar sin evidencia nueva: **el reporte no decía qué firmware lo había dibujado**.
  Eso es lo que entra en esta fase (§2).

## 2. Lo implementado: el título lleva la versión

`firmware/src/main.c` dibujaba el título fijo `GAMMAWAVE CRASH`. Ahora compone `CRASH ` + `FELUCCA_VERSION`, la
misma cadena que el arranque ya imprime, así que no entra texto nuevo al binario: entra una llamada a `ap()`.

**Costo medido:** XIP 577 368 → **577 380 B**, es decir **+12 B** (artefacto `ac791n-4a82f6d4`), declarado en
`tests/margin_baseline.json` con `--allow-growth XIP=12`. Ningún módulo se pasó de su cap y el gate por módulo dio
`ok`. RAM, POOL, LOWBUF y NOINIT no se movieron.

- Misma línea, misma fuente (`AF_M`), mismo color y misma duración de página. Un fallo nunca se dibuja como
  operación normal.
- Regresión: `tests/crash_title_test.py` (lee la fuente, corre en cualquier host) está wireado en
  `tests/run_tests.sh` como `CRASH TITLE`.
- Lo que NO se hizo, y por qué: la captura de `R0..R7` en `.bss` (~32 B, gratis en RAM) y su línea en la página 2.
  La versión anterior costó **148 B** de XIP en `core + unattributed`, que tenía **8 B** de margen. La alternativa
  barata (reusar la línea `EVT`) se estimó en **+40 B**, y ese módulo tiene **+28 B**. No entra hasta recuperar
  bytes en ese mismo módulo; no se mueve un cap ni se traslada el costo a otra ventana.

## 3. El margen real del ELF de v3.3.40 (`ac791n-ba645343`)

Medido con `tools/resource_map.py --check` y `tools/budget.py --gate --elf` sobre el artefacto de CI:

| Ventana | Uso | Capacidad | Libre |
|---|---|---|---|
| RAM `.data+.bss` | 94 092 B | 98 304 B | 4 212 B |
| XIP | 577 368 B | 584 306 B | 6 938 B |
| POOL | 301 888 B | 311 200 B | 9 312 B (piso 8 192) |
| NOINIT | 15 696 B | 15 696 B | 0 B (exacto por diseño) |

Módulos XIP con menos margen: `storage + ota` **+0 B**, `libc` **+4 B**, `usb + midi` **+24 B**,
`core + unattributed` **+28 B**.

Consecuencia práctica, y es la razón de este documento: **cualquier instrumentación nueva del reporte tiene que
pagar su propio XIP en el módulo donde vive**. Lo que esta fase no gastó, lo deja disponible para la próxima.

## 4. Qué queda pendiente, y cómo se ataca

1. **Primera página de la captura**: cuando llegue, se compara `CAUSE`/`VEC`/`PKG` con el reporte que hoy imprime
   la versión y la búsqueda del ELF pasa a ser una búsqueda con nombre.
2. **`R0..R7` en la página 2**: necesita ~40 B libres en `core + unattributed`. La vía medida para recuperarlos es
   código frío de ese mismo módulo, no un cap nuevo.
3. **RAM**: 4 212 B libres. Los objetos grandes son `trk` (10 040 B), `qg_scratch` (8 140 B), `sec_stage` (7 946 B),
   `undo_st` (7 680 B) y `eng_arena` (6 080 B). Ninguno se puede mover a otra ventana sin empeorarla; los
   candidatos reales son estructura por pista y staging de guardado, y piden su propia ronda de medición.
4. **Flags del compilador**: el juego `-inline-threshold=1` con `-tail-dup-size=0` mueve los límites de bucle que
   mide `tests/target_budget.py`. La ronda de flags sigue debida; su resultado se anota en `target_budget.txt`.

## 5. Lo que no se declara

- No se reprodujo el fallo: ni en host, ni en emulador, ni en la unidad. No hay escenario reproducible.
- No hay prueba física. No se flasheó ningún FM-1.
- El título con la versión se verificó en host (test de contrato y compilación del firmware); **no se miró en el
  panel de una unidad**.
