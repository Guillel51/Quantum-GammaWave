# FASE 1/6 — Estabilización, mediciones y cierre de pendientes

**Fecha:** 2026-12-06 · **Versión publicada:** `v3.3.6` · **Toolchain AC791N:** el pineado por CI
(`a1545cddbc451a06bac43eb5cd96d831470c42a97c5c0b1f98879a20fc7647bd`), el mismo en las dos mediciones.

## 1. Punto de partida real, no el declarado

El estado que el pedido daba por conocido (`v3.3.4`, HEAD `e98a57cd`) estaba vencido: al empezar esta fase el
árbol ya estaba en **`v3.3.5`** (`1ac864af`, tag `v3.3.5` → `cbf93b10`), publicada y con la atestación
`release v3.3.5` en success — que era justamente el bloqueo histórico de `v3.3.4`. No hacía falta rehacer
`v3.3.4`: hacía falta comprobar que sus arreglos seguían en pie, y siguen (`DIGITAL_PRESETS`,
`host_rec`/`preset_take_pk`, `preset_swap`, `descdump`, `fm4_test`, `fm4_div0_test`, `settings_test`,
`load_test`).

El tag es inmutable y no se reescribe: los problemas de atestación se resolvieron publicando una versión nueva
desde un árbol verde, que es lo que ya había pasado con `v3.3.5`.

## 2. Suite HOST

| corrida | commit | resultado |
|---|---|---|
| `47621504359` | `1ac864af` | `ALL HOST TESTS PASSED`, grupo `browser emulator` ejecutado de verdad (emsdk 6.0.11, `STRICT_EMU=1`): `88200 frames, bit for bit ok`; `coherence`, `target build`, `pages`, `release package`, `tag and publish` en success |

La cancelación anterior no era una prueba fallida: el job de host no tenía emsdk, el grupo `browser emulator`
se saltaba y la corrida quedó cancelada antes de la suite. Ahora el emulador entra en el job de host y la
suite corre completa, sin grupos saltados y sin assertions debilitadas.

## 3. `ui_render`: el panel técnico y los 6 126 frames

**El 0 px no era del harness.** La comprobación `fxicons` mira una ventana fija del panel técnico
(`(199,83)-(235,118)`); el emblema de DELAY se había ido a dibujar sobre el túnel (`tech_dly`, coordenadas de
lienzo, +81 px en pantalla), es decir, fuera de esa ventana. El emblema volvió a la esquina superior derecha
del panel —como el de `graph_echo`— y la comprobación **original** (ventana, bbox, `>20 px`) da 40 ok / 0 FAIL,
con `0 px` cuando no corresponde y `28 px` al pasar `fx_dly_gen` de 2 a 5 en `dly` y `dly2`.

**6 126 contra 3 279 no era una regresión:** el baseline viejo se había generado con 21 paletas y los headers
se regeneran en CI con `tools/gen_ui_palettes.py`, que hoy define **24 paletas (21 vivas)**; AMBER, ICE y
VIOLET se retiraron del registro vivo pero siguen definidas. Clasificación: 136 frames cambiaron por el badge
y los dígitos de versión; el resto son frames de paletas que el baseline viejo no tenía. La baseline se
regeneró desde el runner real y hoy el barrido completo contesta
`ui pixels: 6126 frames identical to the baseline`.

## 4. Ahorro XIP real (ELF AC791N, antes/después sobre el mismo toolchain)

El ahorro no es una estimación de HOST: es una función que estaba enlazada y no podía ejecutarse.
`tech_dly`, `tech_dly2` y `dly_tunnel` solo se alcanzaban desde dos casos de `graph_tech` (`G_DTIME`,
`G_WIDTH`), y desde FASE 7 las dos páginas DLY llevan `GR_DLY` en `GR_TAB` (ui_graph.c): el despachador
consulta la tabla **antes** del switch y sale con `goto gr_done`. Los dos casos eran inalcanzables.

| medida (mismo toolchain, mismo gate) | v3.3.5 (`1ac864af`) | v3.3.6 | diferencia |
|---|---|---|---|
| `.text` | 576 480 B | 575 312 B | **−1 168 B** |
| funciones en `.text` | 1 492 (466 626 B) | 1 491 (465 464 B) | −1 función, −1 162 B |
| imagen XIP (`.bin`, lo que ocupa el slot) | 581 728 B | 580 104 B | **−1 624 B** |
| XIP libre (ventana 584 306 B, piso 2 048, ideal 4 096) | 2 578 B | **4 202 B** | +1 624 B, **por encima del ideal** |
| RAM `.data+.bss` (98 304 B) | 79 728 B | 79 668 B | −60 B, **18 636 B libres** |
| POOL (320 512 B) | spare 9 312 B | spare 9 312 B | sin cambio, piso 8 192 |
| LOWBUF (32 768 B) | 31 596 B | 31 596 B | **1 172 B libres**, piso 1 024 |

Caps por módulo (`tests/module_budget.json`, sin mover ninguno):

```
engines                    31058 / 31058 B       +0  ok
voice + mod                17384 / 17384 B       +0  ok
fx + slicer                36362 / 36362 B       +0  ok
graph + sequencer          71862 / 71864 B       +2  ok
graph (the pages)         116110 / 117266 B    +1156  ok
ui (the rest)             121712 / 121714 B       +2  ok
storage + ota              19978 / 19978 B       +0  ok
usb + midi                  4204 / 4204 B        +0  ok
libc                         270 / 270 B         +0  ok
core + unattributed        46524 / 46526 B       +2  ok
```

Ni un píxel cambió con este ahorro: `6126 frames identical to the baseline` y `--fxicons` 40 ok / 0 FAIL. Las
seis partes, las 12 voces, los diez motores, los efectos y la calidad quedan intactos: lo que se fue es un
dibujo que ninguna página podía llamar.

## 5. Instrumentos corregidos en esta fase

- **`tools/budget.py`** leyó un `build/felucca.syms` de la imagen **anterior** junto a un árbol nuevo: el
  símbolo viejo pasó a "unattributed", un módulo perdió 1 096 B y el cajón de sobras ganó exactamente lo
  mismo, con lo que el informe acusó a `core + unattributed` de crecer cuando no había crecido nada. Ahora
  `symbols()` se niega a leer si el `.syms` es más viejo que el ELF.
- **`tools/xip_audit.py --save`** calcula el margen libre desde `build/resources.json`, y ese archivo lo
  escribe `resource_map.py` leyendo el `.bin` y el `.map` del build: hay que medir SIEMPRE sobre los artefactos
  del mismo enlace (`felucca.elf`, `.dis`, `.map`, `.bin`), o el margen que se guarda es el de otra imagen.
  Esta fase guardó el snapshot con los cuatro artefactos de `04453c97` en `build/`.
- **`tools/coherence_check.py`** no leía el README, y el README llevaba dos derivas seguidas (`v3.1.9` durante
  semanas, `v3.3.4` con el árbol en `v3.3.5`). Gana `check_readme`: exige que el README nombre la versión del
  firmware y que sus números de partes y voces sean `NPART` y `NVOICE` leídos de `firmware/src/core.h`. Con el
  README viejo falla; con el de esta versión pasa.

## 6. `ui_input_frame` y RAMTEXT — medidos, no tocados

- `ui_input_frame` mide **30 232 B** en este ELF (6,5 % del código XIP), dimensionado por los caminos de UI
  que atiende; en esta fase no se partió ni se reescribió. Cualquier corte ahí es trabajo de FASE 2/6, con
  barrido de píxeles completo por delante.
- `.ram_text` 3 792 B y `.c1_text` 148 B: quedan **3 910 B libres** de la ventana de 7 700 B. La compresión de
  RAMTEXT con enlace en dos pasadas **no se midió** en esta fase: el descompresor, su arranque y el ahorro neto
  siguen sin número propio, y no se declaran como ganancia.

## 7. Lo que esta fase NO hizo

Con el alcance de esta entrega, y declarado para no venderlo como hecho:

- No se añadieron las pruebas de interrupción inyectada con colas compartidas main loop/ISR, ni las de
  pulsación larga/simultánea: las de pulsación breve que ya existían siguen corriendo en la suite HOST.
- No se auditó en detalle `docs/FASE3_RECURSOS`, `FASE5_INVENTARIO`, `FASE7_FX_AUDIT` ni el manual y la matriz
  más allá de lo que toca la versión; los defectos FX cerrados en la auditoría no se reabrieron, porque no hay
  regresión reproducible.
- `tests/ui_test.c` no compila en mingw local (usa `fork`/`waitpid` POSIX): su resultado es el de CI.

## 8. El gate que faltaba: el baseline de píxeles y la versión (`v3.3.7`)

Al subir a `v3.3.6`, la suite HOST listó **63 frames distintos** — `*_about.ppm`, `*_about_rec.ppm`,
`*_splash.ppm` de todas las paletas — que nadie había tocado: esos frames **imprimen la versión**. Mi build
local los había dado por buenos porque compilé `ui_render` con `-DFELUCCA_VERSION="v3.3.5"`, así que el fallo
solo apareció en CI, con el árbol real. Es exactamente el modo de error que esta fase tenía que encontrar: el
"verde local" no era el verde del árbol.

Se corrigió como pide la regla del tag: versión nueva, `v3.3.7`, con el baseline regenerado **en el mismo
commit** del bump (`6126 frames identical to the baseline`, 24 paletas), y el baseline ahora empieza con
`# vX.Y.Z`: `ui_pixels.py` compara esa marca con `FELUCCA_VERSION` de `felucca.c` y, si no coinciden, se niega
a comparar frames contestando qué hacer, en lugar de listar 63 cambios. Probado a mano: con la marca puesta en
`v3.3.5` y el árbol en `v3.3.7`, el script sale con código 1 y ese mensaje.

**Y el guardia que debía vigilar ese rebase no podía pasar nunca.** El paso «UI pixel baseline, from this
runner» de `c-cpp.yml` preguntaba con `comm` sobre `ls`: la lista guarda `NAME.ppm` y el guardia le quitaba
`.ppm` a la salida de `ls`, de modo que comparaba `AMBER_about.ppm` contra `AMBER_about` y ningún nombre
coincidía; encima `grep -c .` contaba el `# v3.3.7` como si fuera un frame. Con el barrido completo escribiendo
6126 frames contestó `6126 frames against 6127 listed, 6127 listed frame(s) missing` y se puso rojo en
`686bbf36`. Reproducido en HOST sobre los 6126 nombres de la lista: el pipeline daba 6127 faltantes.

Ahora el guardia es `ui_pixels.py --check-set`: el mismo parser que lee la lista, la marca de versión no cuenta
como frame y la comparación es por nombre, así que un frame nuevo es el barrido haciendo más y uno que falta es
un barrido que se paró. Probado en HOST dos veces: con los 6126 nombres, `0 listed frame(s) missing` y código 0;
quitando `AMBER_about.ppm`, `1 listed frame(s) missing` con el nombre y código 1.

Confirmado en CI sobre `868e853d` (run `47664210009`, `workflow_dispatch`): `host tests` **success** con `ui pixels: 6126
frames identical to the baseline` y `ALL HOST TESTS PASSED`, y el paso del baseline **success** con `ui pixels:
6126 frames drawn, 6126 listed, 0 listed frame(s) missing, 0 new` más `6126 frames recorded in ui_pixels.txt`
(el `git diff --stat` de la lista quedó vacío: el rebase reescribe el mismo contenido). Ese run es el mismo código
de guardia que `c3512127`; el `host tests` de push sobre `868e853d` (run `47664100580`) fue **cancelado** por el
propio dispatch —el grupo de concurrencia del workflow cancela el run anterior—, no fallado.

**Pendiente de proceso, dicho como es:** el commit del bump de versión falla por diseño el test del conjunto
de release (el paquete lo escribe el commit siguiente, `tag and publish`) y los workflows de `pages` y
`coherence` no se dispararon solos sobre el commit de artefactos en v3.3.6. En ambas versiones hubo que
relanzarlos a mano; conviene que `tag and publish` los dispare al terminar, o que el test del conjunto de
release acepte "paquete pendiente" solo en el commit del bump.

