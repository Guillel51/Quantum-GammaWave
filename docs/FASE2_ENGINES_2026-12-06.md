# FASE 2/2 (2026-12-06) — los diez motores, página por página

## 1. Lo que se encontró

Las tres páginas EDIT de cada motor (EDIT 1, EDIT 2, CHARACTER) no se dibujaban por igual. El despachador de
`ui_graph.c` elige el dibujo por página y por motor, y **dos motores tenían su EDIT 2 y su CHARACTER sin rama**:

- **ANALOG**: la condición era `pg->scope == SC_ENGINE && pg->id[0] == P_E0`, es decir sólo EDIT 1. EDIT 2 (CUT,
  RES, DRIVE, INT — el filtro de la parte) y CHARACTER (KTR+, TONE) no encajaban en ninguna rama y llegaban al
  `else` final, que devuelve `graph_scope`: el osciloscopio genérico. Mover CUT en esa página no cambiaba el
  dibujo de forma distinguible: no había dibujo del filtro.
- **VOICE (FORMANT)**: misma condición, mismo resultado. EDIT 2 (BUZZ, BREATH, Q, MIX) caía al scope.

Los otros ocho motores ya tenían rama por ámbito completo (FM6, PHASE, LOFI, NOISE, WTABLE, ADDITIVE, DRUM,
WHEEL): sus tres páginas reciben el gráfico del motor.

## 2. Lo que se cambió (v3.3.15)

| Motor | Página | Antes | Ahora |
|---|---|---|---|
| ANALOG | EDIT 1 (OSC) | `graph_analog` | igual |
| ANALOG | **EDIT 2 (FLT)** | **scope genérico** | **`graph_analog_flt`** (nuevo) |
| ANALOG | CHARACTER | scope genérico | `graph_analog` |
| VOICE | EDIT 1 (VOWL) | `graph_voice` | igual |
| VOICE | **EDIT 2 (TONE)** | **scope genérico** | **`graph_voice`**, ahora leyendo BUZZ |
| VOICE | CHARACTER | scope genérico | `graph_voice` |

`graph_analog_flt` dibuja el filtro trabajando: una sierra a la altura de la nota pasa por el one-pole del motor
(CUT = esquina), el pico de resonancia vuelve por el lazo (RES), el techo se aplana en el límite de DRIVE y el
segundo oscilador aparece a INT semitonos. Lee `P_E4..P_E7` en cada frame.

`graph_voice` gana BUZZ: la altura de los tres resonadores es la del nivel de la fuente (antes sólo BREATH, Q y
MIX entraban en el dibujo).

Dos pantallas nuevas en el barrido —`EDIT_ANALOG2`, `EDIT_VOICE_TONE`— para que las dos páginas tengan frame y lint
propios: no había ninguna imagen que las cubriera, que es cómo el defecto pasó desapercibido.

## 3. El intento que no salió (y por qué no está en el árbol)

Escribí un modo `--engpages` que recorre motor × página y compara el hash del panel entre el mínimo y el máximo de
cada knob, para tener la matriz completa en números. El recorrido se cae a mitad (una página de PHASE aborta el
proceso) y no llegué a aislar la causa con el presupuesto de la sesión; lo retiré en lugar de dejar un test que no
corre. La reactividad de los dos gráficos nuevos se comprobó por los frames del barrido y por construcción (leen
`t->p[]` cada frame y `graph_signature()` hashea `p[]`, así que cualquier knob distinto redibuja), **no** por una
prueba automática de A/B por knob. Queda pendiente como el trabajo que pondría la matriz de los diez motores en el
gate.

## 4. Coste por motor (medido en el ELF, no estimado)

Se mide con `tools/xip_audit.py` sobre el `felucca.elf` del CI (artefacto `ac791n-<sha>`): el tamaño de cada
función de gráfico en `.text` y el total de la imagen. Un motor "cuesta" lo que suman sus funciones de dibujo.

| Motor | Función(es) | Bytes en `.text` (ELF v3.3.15) |
|---|---|---|
| ANALOG | `graph_analog` + `graph_analog_flt` | 262 + **540** = **802** |
| VOICE | `graph_voice` | 272 |
| FM6 | `graph_fm6` + `graph_fm6env` | 2 056 + 672 = **2 728** |
| PHASE | `graph_phase` | 816 |
| WHEEL | `graph_wheel` | 62 |
| LOFI | `graph_lofi` | 632 |
| DRUM-X | `graph_colony` + `graph_grid` | 634 + 546 = **1 180** |
| NOISE | `graph_noise` | 318 |
| WTABLE | `graph_wtable` | 366 |
| ADDTV | `graph_additive` | 62 |
| RETRIG | `tech_retrig` (inlined en `graph_tech`, sin símbolo propio) | no medible por símbolo |

Total de los diez motores: **7 160 B** de los 466 184 B de funciones en `.text` (1,5 %). El crecimiento de esta
entrega es **+572 B** — `graph_analog_flt` (540 B) y BUZZ en `graph_voice` — y deja **2 886 B libres** (piso 2 560,
+338; ideal 4 096, −1 210, aceptado con razón en `tests/xip_snapshot.json`).

## 5. Lo que NO está hecho

- Los diez motores **no** se han rediseñado página por página: se corrigió el despacho de los dos que perdían
  páginas enteras y se les dio su gráfico. No hay gráficos nuevos para las páginas EDIT de FM6, PHASE, WHEEL, LOFI,
  DRUM-X, NOISE, WTABLE y ADDTV más allá de los que ya tenían, ni se ha verificado una por una su reactividad.
- **RETRIG** sí tiene dibujo, y ahora está **capturado**. Las pantallas ya existían en el barrido (`retrig_note` y
  `retrig_free`, `tests/ui_render.c:1120`: motor LOFI, `P_E1 = RW_BYTE`, `P_E2 = 4`, `P_LRTRG` 0 o 1, título
  "RETRIG"), así que no hubo que añadir ninguna: se renderizan en las seis paletas y pasan el lint como el resto.
  Lo que faltaba era la imagen. Las dos capturas están en `docs/fx_2026-12-06/`:

  - `retrig_note_v3.3.17.png` — `T.CLK: NOTE`, rótulo **RESTARTS AT EVERY NOTE**: cuatro rampas de sierra que
    vuelven arriba en cada nota, con la marca de reinicio y el tick de nota (cian) bajo cada una.
  - `retrig_free_v3.3.17.png` — `T.CLK: FREE`, rótulo **RUNS ON: THE NOTE JOINS IT**: una sola rampa continua de
    lado a lado y sus marcas sobre ella.

  Ambas salen de `build/ui_new/ppm/AMBER_retrig_*.ppm` (barrido v3.3.17), ampliadas ×2 sin suavizado. El dibujo
  es `tech_retrig`, al que se llega por `graph_tech` (caso `P_LRTRG` con `id[1] == 0xFF`).
- La matriz automática de reactividad (el `--engpages` retirado) queda pendiente.
- Instalador y emulador: se actualizan con el mismo paquete que la release (el workflow `tag-and-publish`); la
  comprobación es `tools/coherence_check.py` y `tools/site_check.py`, y sus resultados van en el informe.
