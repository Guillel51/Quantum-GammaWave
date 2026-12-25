# FASE 9/10 — validación integral: lo que se corrió, lo que se encontró y lo que falta para publicar

Fecha: 2026-12-25. Árbol: `main` en `6f1c790d` (v3.5.69 sin tag). ELF del build dirigido `799a76ad`.

Clase de todo lo de abajo, salvo lo que dice CI: **HOST, x86-64, sobre las fuentes reales**. La FM-1 física no se
tocó en esta sesión.

## 1. Defecto encontrado y cerrado: los dos contadores que cruzan un reset

El caso "reinicio sin pantalla de crash" tiene tres piezas: el registro en `.noinit`, la página que se dibuja antes
del reset, y la página que se vuelve a dibujar en el arranque siguiente. Las tres existen. Lo que **no** estaba
sujeto por ninguna prueba era la condición que las hace posibles: `crash_seen` y `crash_rounds` tienen que vivir en
`.noinit`.

Si cualquiera de las dos se muda a `.bss`:

- `crash_seen` se pone a cero en cada reset, así que `count != crash_seen` es siempre cierto y **todo registro viejo
  se vuelve a mostrar para siempre** (una unidad que arranca muestra un crash de hace días como si fuera de ahora);
- `crash_rounds` se pone a cero en cada reset, así que nunca llega a 2 y **una unidad en bucle de arranque dibuja una
  página de 2,8 s por vuelta y no arranca nunca**.

Ninguna de las dos fallas se ve en un build, y ninguna otra prueba las mira. Ahora están en
`tests/crash_stability_test.py` (commit `6f1c790d`), buscando el atributo `section(".noinit")` de cada una.

**La prueba puede fallar**: se comprobó moviendo `crash_rounds` fuera de `.noinit` en memoria; el chequeo dispara.

## 2. Qué se corrió en esta fase

| prueba | resultado | qué cubre |
|---|---|---|
| `tests/soak_test.c` | **ok** — 661 660 bloques, 480 s, peor 12 voces en una parte de 12, 304 450 hurtos de voz, 0 fuera de rango ni NaN | varias pistas y voces, presets que cargan, MIDI a 1 kHz, cola tras el stop |
| `tests/crash_trace_test.c` | ok (14 chequeos) | las migas de pan se registran, sobreviven y se leen en orden |
| `tests/crash_record_test.c` | ok | registro, primera falla gana, ida y vuelta de migas |
| `tests/crash_stability_test.py` | ok | reglas del arranque, guarda de la página, y las dos nuevas de `.noinit` |
| `tests/midi_control_test.c` | ok | control MIDI y reloj |
| `tests/midi_uart_test.c` | ok | parser del cable |
| `tests/backup_test.c` | ok | copia de seguridad |
| `tests/persistence_test.c` | ok | persistencia entre instancias |
| `tests/home_roundtrip_test.c` | ok (127 frames) | ida y vuelta de proyecto |
| `tests/timing_fidelity_test.c` | ok (A..G) | llegada real de tecla, longitud, microtiming, acordes, playback |
| `ui_render --shot` | frames renderizados y mirados | HOME, MIXER, FX, SYSTEM, crash, crash_hang |
| `NO_PACKAGE=1 tests/run_tests.sh` | **corrido en esta sesión** (resultado en §3) | la suite completa, con ASan/UBSan, goldens y lints |

## 3. La suite completa

`NO_PACKAGE=1 tests/run_tests.sh` se lanzó en este host y su salida completa está en `/c/tmp/suite9.log`. Estado
medido al escribir esto:

- **1 150+ chequeos con `ok`, y ningún fallo**: las cinco líneas que dicen `FAILED` son resúmenes con cero
  (`host_suite_gate: 0 failed`, `fmhub card: 0 failed`, `morph: 21 cases, 0 failed`, `pm: 8 cases, 0 failed`,
  `particles: 0 failed checks`).
- **Un bloqueo, reportado como bloqueo y no como verde**: `UI_ONLY=dice_all` necesita el binario `ui_test`, que
  necesita `<sys/wait.h>`; este host no lo tiene (AGENTS §12).
- La corrida **seguía en curso** en el barrido de UI (7 505 frames × paletas, más los lints de alineación) cuando
  terminó el tiempo de la sesión. No se declara terminada.

Lo que sí terminó y pasó, dentro de esa misma corrida: ASan/UBSan en los caminos de audio (`DIGITAL -> FM6 sin
división por cero`), `fm4` (18 de 18 niveles dentro de −6..+3 dB), `lofi T.CLK`, `planets`, `scales`, `morph` y `pm`.

## 4. El caso "reinicio sin pantalla": estado real

- **Vigilante**: el reloj de milisegundos congelado ya no alimenta al vigilante (v3.5.68), así que resetea y el
  registro queda escrito con `stage = 10`, que la página nombra `STALL`.
- **Falla que no puede dibujar** (ventana de flash abierta, interrupciones apagadas, falla dentro del manejador): la
  página no puede salir porque su código vive en la XIP que no se puede leer. El registro sí queda, con `/XIP` o
  `/IRQ`, y **el arranque siguiente la dibuja** (`cr_boot_show`, `main.c:377`).
- **Bucle de arranque**: como mucho dos páginas por tramo, y después el arranque sigue derecho con el registro
  guardado; una unidad que se recupera no vuelve a mostrar el aviso.
- **Arranque en frío**: `.noinit` sin `magic` no dibuja nada. Un registro de días atrás no es noticia.

No hay un camino conocido de reset que pierda el motivo *y* los datos sean recuperables. Si aparece uno, será en la
unidad física: aquí no hay instrumento que lo provoque.

## 5. Lo que falta para publicar la versión final

Medido hoy, no supuesto:

1. **`v3.5.69` YA ESTÁ PUBLICADA.** La cadena de `6f1c790d` pasó `host tests` (el baseline de píxeles volvió a
   coincidir con la reversión de la fase 6), `release package` armó el paquete en `a4dcddf3` y `tag and publish`
   publicó: **v3.5.69, 2026-12-25 08:17 UTC**. Antes de esta fase la última era v3.5.68; el atraso de 71 commits
   queda cerrado hasta `6f1c790d`.
2. **Lo empujado después del tag** (`00779d93`, este documento) corre su propia cadena: `tag and publish`, `coherence`
   y `release package` en verde, `host tests` y `target build` en vuelo. No toca firmware, así que no sube versión.
3. **Baseline de píxeles**: el frame del crash volvió a dibujarse igual que antes de la fase 6 (la reversión de
   `799a76ad`), así que la lista del runner debería volver a coincidir. Eso lo confirma `host tests`, no este host.
4. **`coherence_check.py` local: ok** — v3.5.69, paquete y manifiesto de acuerdo, el sitio sirve ese paquete y lo
   nombra; 2 427 archivos sin marca de merge. Y `tag and publish` en verde sobre la release publicada.
5. **Lo que ninguna máquina de esta sesión puede cerrar**:
   - la unidad física (nada se flasheó, nada se leyó de ella);
   - el *soak* real de horas sobre hardware;
   - `./build.sh --release` y el paquete, que necesitan el toolchain pi32v2 (Linux): los hace CI;
   - el soak de UI en el panel (flicker, DMA, corrupción) — sólo se vio en renders de host.
6. **Pendientes de contenido que la fase 8 dejó nombrados**: migas de pan del crash (158 B) y columna de valores
   (+7 B), los dos detrás del reparto de módulos (17 302 B sin dueño).
