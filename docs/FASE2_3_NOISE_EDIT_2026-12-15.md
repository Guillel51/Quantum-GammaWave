# FASE 2/3 — RENOVACIÓN DE EDIT: NOISE (entrega parcial, 2026-12-15)

Continúa desde el HEAD de la Fase 1 (`af0d0c02`, v3.4.32 en cola). Esta entrega toca sólo el motor
**NOISE** en EDIT (`firmware/src/ui_graph.c`); ANALOG, LOFI TONE y ADDTV quedan inventariados al final.

## 1. Defecto demostrado

En el barrido HOST de las 149 páginas de EDIT (`./build/X.exe --editpages`), NOISE 1/7 (`SRC`), 2/7
(`MOVE`) y 3/7 (`CHAR`) mostraban **la misma imagen**: `graph_noise()` lee sólo `P_E0..P_E5`
(MODE, COLOR, FREQ, PEAK, DENSE). Los encoders de MOVE (TRK, DENSE, DRIFT, CRUSH) y los de CHAR
(BAND, EVOL, HPF) no cambiaban un píxel. Además, con los valores por defecto la página 2/7 salía como
una línea diagonal plana.

## 2. Cambio

`graph_noise_tail(t, c, chr)` (una función, `noinline`) y despacho en `draw_graph()`:
`pg->id[0] == P_E4` → MOVE, `pg->id[0] == P_X0` → CHAR, el resto sigue en `graph_noise()` (SRC, intacto).

| Página | Dibujo | Parámetros reales (leídos cada cuadro) | Números que usa (eng_noise.c) |
|---|---|---|---|
| SRC 1/7 | sin cambio | MODE, COLOR, FREQ, PEAK, DENSE | — |
| MOVE 2/7 | bloques de muestra retenida sobre una línea base, más una ondulación de profundidad variable | DENSE `P_E5`, DRIFT `P_E6`, CRUSH `P_E7` | ancho de bloque `15 * (1 + CRUSH/8)` = retención de 1..16 muestras; altura `5 + rand * (DENSE+6)/38`; la ondulación mide `DRIFT` |
| CHAR 3/7 | peine espectral plano con corte en los extremos y caída fuera de la banda, más la ondulación | BAND `xamt 0`, EVOL `xamt 1`, HPF `xamt 2` (`P_MORPH`) | `hw = 7 - BAND*6/127` (media anchura de la banda); `cut = HPF*6/127` barras bajas que no se dibujan; altura `40 * hw/d` fuera de la banda; ondulación de altura `EVOL` |

La cabecera de ambas páginas dice `MOVE` o `CHAR` con el color del motor; las tarjetas de arriba ya
muestran los cuatro valores. TRK no se dibuja (sólo mueve el corte con la tecla; ya se ve en SRC).

No hay estado guardado ni audio leído: todo sale de `t->p` en cada pintada.

## 3. Medición (ELF AC791N, run 49450238610, commit `a96b82db`)

| Ventana | Antes (`af0d0c02`) | Después | Tope / autorización |
|---|---|---|---|
| `graph (the pages)` | 116 116 B | **116 984 B** (+868) | 117 000 B, **16 B libres** |
| `ui (the rest)` | 132 590 B | 130 516 B (−2 074) | 132 800 B |
| `graph + sequencer` | 66 676 B | 66 672 B | — |

`margin gate`: 0 fallos, 2 ventanas justas, 1 trasvase (el de la Fase 1: RAM/LOWBUF). `coherence` y
`emulator` verdes en el mismo commit. RAM, POOL, LOWBUF y XIP total no cambian (sólo código).

El primer intento medido (run 49441001542) daba 117 446 B: 446 B sobre el cap. Se recortó el dibujo
hasta 116 984 B (una función compartida, sin plato extra, ondulación directa).

## 4. Pruebas

- HOST: 149 frames de EDIT generados sin error; NOISE 1/7, 2/7 y 3/7 revisados en 240×240 (antes:
  tres imágenes iguales; después: tres distintas).
- Lint HOST completo (versión intermedia, misma geometría): 0 hallazgos, 0 GREY/MONO fuera de gris,
  0 alineaciones fuera por 1 px o más (231 pantallas × 27 paletas).
- AC791N: `target build` verde (caps por módulo, reservas y margen).
- WASM: `emulator` verde.
- No se probó en la FM-1 física (no se flashea).

## 5. Pendientes reales

1. **Baseline de píxeles**: el `host tests` de `a96b82db` falla por diseño al mover píxeles. Falta
   `python3 tools/ui_baseline.py fetch --wait 45 --accept-mass` + commit de `tests/ui_pixels.txt`, y
   después `python3 tools/ship.py --note "..."` para publicar la release.
2. **ANALOG 1–3/10**: 1/10 (sierra + sub + anillo/sync/unison/PWM según knobs) y 2/10 (filtro) ya
   tienen dibujo propio; 3/10 (`CHAR`) muestra dos líneas planas y una fila de 10 torres de 5 px con
   KTR+=0 que se lee como teclado en pantalla. Hay que rehacer el cuerpo de 3/10 y eliminar esa fila.
3. **LOFI TONE 2/8**: la curva de pliegue es una diagonal plana con los valores por defecto
   (vib=0, bend=0, mask=0); falta darle cuerpo (pliegue, palabra de MASK y wobble visibles) y revisar
   la distribución de letras. 3/8 (`CHAR`) ya tiene escalera y ruedas; 1/8 se revisa para continuidad.
4. **ADDTV 1–3/9**: parciales (barras), espectro×filtro y evolución tienen dibujo; falta volumen 3D y
   marcar qué parciales están activos en la suma.
5. Cualquier dibujo nuevo en `graph (the pages)` sólo tiene **16 B** de margen: la próxima página
   exige liberar bytes del módulo antes.

## 6. Clase de evidencia

HOST (barrido `--editpages`, lint): x86 local. AC791N: ELF del build de CI (run 49450238610). WASM:
job `emulator` del mismo run. Hardware físico: ninguno.
