# EDIT: inventario real y el bloqueo de entrada (2026-12-10)

Leído de `firmware/src/params.c` (tabla `PAGES`) y del ELF de AC791N del HEAD. No es un diseño: es lo que hay.

## 1. Las páginas de EDIT (31)

| Página | Sección | Gráfico | Knobs |
|---|---|---|---|
| EDIT 1 | ENGINE | **sin gráfico** | E0, E1, E2, E3 |
| EDIT 2 | ENGINE | **sin gráfico** | E4, E5, E6, E7 |
| CHARACTER | ENGINE | **sin gráfico** | X0, X1, XCH |
| RETRIG | TRACK | **sin gráfico** | LRTRG |
| MORPH | TRACK | `GR_MORPH` | MORPH, E0, HARM, DETUNE |
| KIT 3 | TRACK | `GR_DXIMG` | — |
| X-MOD | TRACK | `GR_DXSND` | — |
| OPERATOR / OPERATOR 2 | TRACK | `GR_FMOP` / `GR_FMOP2` | — |
| OP ENV | TRACK | `GR_FMENV` | — |
| OP1..OP4 ENV | TRACK | `GR_ADSR` | ataque, decay, sustain, release por operador |
| OP LEVEL | TRACK | **sin gráfico** | nivel de FM1..FM4 |
| FILTER | TRACK | `GR_FILTER` | tipo, E4, E5, E6 / tipo, FCUT, FRES, DIST |
| TILT | TRACK | `GR_TILT` | DETUNE, HARM, MSTART, GLIDE |
| SOUND / SOUND 2..4 | TRACK | `GR_DXSND` | — |
| LEVELS / LEVELS 2 | TRACK | `GR_LEVELS` | LN0..LN7 |
| DRAW / DRAW 2 | TRACK | `GR_DRAW` | LN0..LN7 |
| SYNC | TRACK | **sin gráfico** | LN0, LN1 |
| PHASE | TRACK | `GR_WTPHASE` | LRTRG |
| STEREO | TRACK | `GR_DXIMG` | DXIMG |
| VOICE / VOICE 2 | TRACK | `GR_GLIDE` | VOICE, GLIDE, GLMODE, PRIO / MSTART, NRATE, DXIMG, ALLOC |

**Seis páginas de EDIT no tienen representación**: EDIT 1, EDIT 2, CHARACTER, RETRIG, SYNC y OP LEVEL. Son los
dos slots estructurales por motor, el carácter, el retrigger, el sync y los niveles de operador. Cualquier trabajo
visual de esta fase empieza por ahí, no por rehacer las trece familias de gráficos que ya existen
(`GR_ADSR`, `GR_DRAW`, `GR_DXIMG`, `GR_DXSND`, `GR_FILTER`, `GR_FMENV`, `GR_FMOP`, `GR_FMOP2`, `GR_GLIDE`,
`GR_LEVELS`, `GR_MORPH`, `GR_TILT`, `GR_WTPHASE`).

Las páginas de cada motor son las mismas: EDIT 1 y EDIT 2 llevan E0..E7, y el significado de cada E lo fija el
motor. Un gráfico por motor (**diez**) es lo que falta, y tiene que leer `t->p[P_E0..P_E7]` del motor activo.

## 2. La regla de entrada, medida

**Histórico (build anterior a esta fase).** El build de AC791N seguía en rojo por dos caps de módulo, no por REACH:

| Ventana | Valor | Límite | Falta |
|---|---:|---:|---:|
| `ui (the rest)` | 133 330 B | 132 800 B | **530 B** |
| `usb + midi` | 4 246 B | 4 204 B | **42 B** |
| REACH | 8 448 B | 8 192 B | ok (+256 B) |

**Actual (build de AC791N de `58b8f5fe`, `target.yml`).** `ui` cerró su hueco y sobra margen; el único módulo en
rojo es `usb + midi`:

| Ventana | Valor | Límite | Margen |
|---|---:|---:|---:|
| `ui (the rest)` | 131 986 B | 132 800 B | +814 B, ok |
| `usb + midi` | 4 224 B | 4 204 B | **−20 B, FAIL** |
| REACH | 9 776 B | 8 192 B | ok |

Los detalles de la fase y la clase de cada medición están en `docs/MEDICION_2026-12-10_POPUP_PARTICULAS_BASELINE.md`.

Con el build parado en el gate, el barrido de píxeles no corre, y sin barrido no hay antes/después por motor ni
capturas reales. Cualquier gráfico nuevo sería código sin verificar y además subiría el XIP de un árbol que ya
está 530 B por encima de su cap.

## 3. Lo que se descartó hoy con número (buscando esos 530 B)

- **Cuerpos duplicados** (`build/inlined.py`, nuevo): busca la secuencia completa de una función pequeña dentro
  del cuerpo de otra (una copia inlineada al lado de la de fuera). Resultado: **0 de 1 397** funciones pequeñas
  aparecen copiadas dentro de otra. El compilador ya deja una sola copia.
- **Rachas `constante → misma llamada`** (`build/callruns.py`): solo `ed_handle`, ya convertida.
- **Pares casi idénticos** (`build/near_dup.py`): solo el de PHASE, ya unificado.
- **Ventanas repetidas** (`build/dup_windows.py`, `build/repeat_scan.py`): nada de tamaño en `ui`.

Los 530 B de `ui` no salen de duplicación. Salen de simplificar código de dibujo con la pantalla delante.

## 4. Orden propuesto para la fase, cuando el build pase

1. Cerrar los 530 B y los 42 B (recorte real, no reetiquetado de módulos).
2. Con el barrido verde: los seis gráficos que faltan, empezando por EDIT 1/2 con un gráfico por motor (diez
   variantes que leen E0..E7 reales), y OP LEVEL, RETRIG y SYNC.
3. Sin tocar los trece gráficos que ya existen ni las correcciones FX de diciembre.
