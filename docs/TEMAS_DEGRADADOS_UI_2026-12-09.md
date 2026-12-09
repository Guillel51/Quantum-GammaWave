# Temas, fondos y auditoría visual de FX (2026-12-09)

Rama `fx-339`, sobre la entrega v3.3.39, que sigue **sin publicar**. Este documento cubre lo que se cambió,
lo que se midió y lo que quedó bloqueado.

## 1. Fondos de todos los temas, un paso más abajo

El generador (`tools/gen_ui_palettes.py`) oscurece el fondo y la superficie de cada tema oscuro al convertir
8 bits a RGB565. Ese factor era 12 % / 8 % desde 3.3.39; ahora es **24 % / 6 %**:

- el fondo baja el doble que antes, así que el panel se separa más de la página en vez de acercarse a ella;
- los temas con fondo negro puro (NIGHT, MONO, THERMAL, GRAPHITE, OXIDE, ECLIPSE) no cambian: el factor
  sobre (0,0,0) sigue siendo 0, y no se toca su identidad;
- PAPER es el único tema claro y conserva su papel (8 % / 6 %, sin cambios);
- las 21 comprobaciones de contraste WCAG del generador (`--report`) siguen pasando, y oscurecer el fondo
  solo puede subir el contraste del texto y de los acentos sobre él, nunca bajarlo.

Medición: `python3 tools/gen_ui_palettes.py --report` da `FAIL` en cero filas; los valores están en la salida
del generador y en `firmware/src/ui_palettes.h` (generado).

## 2. Temas redundantes, retirados con número

No se decidió por el nombre: se midió la distancia perceptual (CIELAB, ΔE76 medio y máximo sobre las cinco
colores del tema) entre las 351 parejas del catálogo. Las dos parejas más cercanas del catálogo vivo:

| pareja | ΔE medio | ΔE máx | decisión |
|---|---|---|---|
| ROSE / SAKURA | 7.1 | 26.0 | **SAKURA se retira** (mapea a ROSE) |
| ROSE / PLASMA | 7.2 | 10.9 | **PLASMA se retira** (mapea a ROSE) |
| ICE / TUNDRA | 8.0 | 21.8 | ICE ya estaba retirada |

Un ΔE medio de 7 con el mismo fondo y el mismo acento es el mismo tema con otro nombre. ROSE queda como la
única familia rosa: es el destino de los ids antiguos `RED` y `PINK` (`UI_PALETTE_MIGRATE`). La retirada es
la que el proyecto ya usaba (3.5): la fila permanece en la tabla para que los índices guardados no se
desplacen, el menú recorre `UI_PAL_LIVE`, y `UI_PAL_SLOT` lleva SAKURA y PLASMA a ROSE. Un preset o un
proyecto que guardó esos ids lee ROSE, nunca el tema vecino.

Resultado: de 23 paletas ofrecidas a 22, con dos temas menos redundantes y el mismo número de familias.

## 3. Tema nuevo, completamente oscuro: ECLIPSE

`ECLIPSE` (índice 26, añadido al final: los ids guardados son índices) es el tercer tema sobre negro puro y
tiene su propio sujeto, no es una variante:

- fondo `(0,0,0)` y superficies en índigo casi negro `(12,10,22)`: los paneles son pasos de profundidad;
- valores violeta `(188,164,255)` y un solo acento lima ácido `(188,255,84)` — una pareja que ninguna otra
  paleta usa (GRAPHITE tiene lima con acero, IONBLOOM magenta con lima, NEBULA violeta con cian);
- las 21 comprobaciones de contraste pasan; `ink/sel` fue el único rojo en el primer intento (4.32 < 4.5) y
  se corrigió subiendo el violeta del tema, no bajando el umbral.

## 4. FX: la etiqueta que caía sobre el borde de la tarjeta

En FX (1/3), la etiqueta TYPE / SEND de las cuatro tarjetas estaba en la fila 66: su tinta llegaba a 75, el
borde de la tarjeta estaba en 79 y el límite de banda del degradado en 65-66. La palabra se leía cruzada por
esa línea. Ahora está en 56, entre dos límites de banda, con once filas de aire hasta el borde, y el color
del texto de SEND subió de `T_DIM` a `T_MID` (una etiqueta, no un estado inactivo).

Antes/después: `build/host/fx0/QUANTUM_fx.png` y `build/host/fx2/QUANTUM_fx.png` (render HOST).

## 5. XIP: qué se buscó y qué no se pudo liberar

- La entrega anterior dejó 5 550 B libres en el área de app (CI `48303946064`, commit `a3d7b519`). Esta
  etapa **no añade** una reducción de código: las vías de duplicación ya se midieron y se descartaron
  (`docs/XIP_ETAPA3_AUDIT_2026-12-09.md`), y las dos que quedan abiertas necesitan una medición que esta
  sesión no pudo completar:
  1. **re-codificar `LZ4_TAB_BLOB`** (27 014 B) con un analizador óptimo en `tools/lz4blk.py`. El decodificador
     del firmware no cambia si el bloque es LZ4 válido. Se intentó medir sobre el ELF del artefacto de CI y
     la extracción del blob por offset de sección no coincidió: el intento se abandonó antes de escribir
     código para no publicar una cifra sin verificar;
  2. **recortar la cara `AF_L`** (4 948 B) a los glifos que se usan: es un cambio de datos de fuente y su
     verificación es el lint de alineación más el barrido de renders, que no se completó aquí.
- Lo que sí se midió, del `target.yml` de este commit (`48312319820`, job AC791N, `success`): constants
  105 220 → **105 236 B** (+16: la fila de ECLIPSE; el nombre viaja en la misma tabla), imagen
  **578 772 B** de 584 306 (**5 534 B libres**), RAM 93 512 B (4 792 libres), pool 311 200 con 9 312 de
  reserva, LOWBUF 29 144, reach 8 248 B. Todo en verde; el coste del tema lo absorbe el margen.

**Declarado como bloqueado, no como hecho:** no hay liberación de XIP en esta etapa.

## 6. Pruebas

- `python3 tools/gen_ui_palettes.py firmware/src/ui_palettes.h --report`: 0 fallos de contraste.
- `NO_PACKAGE=1 ./tests/run_tests.sh` (host x86, clang 23): el barrido completo se lanzó y seguía corriendo al
  cerrar la sesión; llegó a verde en las secciones de proyecto, partículas y Firmware Hub. Las pruebas de CI
del commit (`48312319820`) sí terminaron en verde.
- Render HOST de `fx` en QUANTUM y en ECLIPSE, `home`, `edit_analog` y `splash` en ECLIPSE.
- `target.yml` del commit: XIP, RAM, POOL, LOWBUF y reach, medidos en el build AC791N real.

**No verificado:** la apariencia en el panel físico del FM-1 (no hay unidad en esta sesión) y la medición
física de contraste en ese panel; todo lo anterior es render HOST y build de CI.
