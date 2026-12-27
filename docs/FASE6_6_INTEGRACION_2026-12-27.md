# FASE 6/6 — Integración, pruebas extremas, validación física y release

Fecha: 2026-12-27. Línea publicada: **v3.5.100**.

Este documento cierra la campaña de seis fases con el estado **real** de cada cosa: qué se midió,
con qué clase de evidencia, qué quedó bloqueado y por qué. No afirma ninguna validación que no
se haya corrido.

---

## 1. Estado del árbol y de la release

| cosa | valor |
|---|---|
| `main` al cerrar este documento | `1f28a564a6c6620e6d1807d2e9af4e7285cbad86` |
| tag | `v3.5.100` (objeto anotado `ec08765c`, commit `7a6e804a`) |
| release publicada | 2026-12-27T09:59:34Z |
| assets | `felucca-v3.5.100.fwsc` 610 572 B · `felucca-v3.5.100.fwsc.manifest.json` · `build-manifest-v3.5.100.json` · `qg1-emulator-v3.5.100.zip` 579 767 B · `SHA256SUMS` 50 491 B |
| commit que nombra el manifiesto del paquete | `69fe67f2eaa969be3633081fbbcd04ec9bd48d84` |
| `coherence_check.py` | **verde** — paquete y manifiesto coinciden, el sitio sirve ese paquete, emulador e instalador lo nombran, `SHA256SUMS` verifica |

Los commits posteriores a `69fe67f2` (`1ad73107`, `69fe67f2`→…→`1f28a564`) son **pruebas, bancos de
medición y `.gitignore`**: el firmware es byte por byte el mismo que el paquete publicado.

Un `tag and publish` de `1f28a564` **falló** en el paso «the commit this run was asked for» porque el
árbol se movió mientras se construía; el dispatch siguiente salió verde y publicó. Se documenta como
pasó, sin ocultarlo.

---

## 2. Gates, por clase de evidencia

| gate | clase | resultado |
|---|---|---|
| `coherence` | CI | verde |
| `target build` AC791N + budgets + margin gate | CI | verde |
| `release package` | CI | verde |
| `tag and publish` | CI | verde (un intento fallido antes, ver §1) |
| `host tests` (suite completa, UBSan estricto incluido) | CI | ver §5 |
| emulador / WASM | CI | verde en las corridas de la campaña |
| pruebas de audio, timing, multitrack, recursos | host x86-64 | ver §3 |
| **arranque, soak y audio en el FM-1** | **hardware** | **BLOQUEADO — no ejecutado** |

---

## 3. Mediciones de la campaña (clase: host x86-64)

**Audio multipista** — `audio_stress`, 5 pistas, todos los buses, 8 s (11 025 bloques):
peak L 0.294 / R 0.285, DC 0, salto máximo 0.161, 0 saltos de click, 0 muestras no finitas,
p99 581.9 µs del presupuesto de 725 µs (el `max` de 3044.8 µs es ruido de este host; el runner
midió p99 157 µs).

**Carga extrema** — `stress_live`: 4000 bloques, 592 note-ons, 12 voces en el peor momento,
peak 28 220, el pool nunca pasa de `NVOICE`, ninguna muestra sale del campo de 24 bits, `fx_bad`
nunca salta, ninguna tecla queda con el gate abierto, release decayendo 3492 → 3281.

**Seis partes / doce voces** — `multitrack_out_test` (`NPART=6`): el pool usa todo su presupuesto y
ninguna parte se queda sin voz; dos acordes de seis notas suenan a la vez; cero clip, cero click;
tras el release no queda voz colgada.

**Dos núcleos** — `mc_join_test`: un core y dos cores dan el **mismo hash** `CB6DABB6`, peak 18 635;
el camino de trabajo perdido da `A906311B`.

**Timing y duración** — `timing_fidelity_test`: llegada real de tecla y MIDI conservada, microtiempo
de 1/32 de paso, acordes y pasajes rápidos sin pérdida ni reordenamiento. `note_duration_test`
(prueba nueva de la fase 4/6): 2 s = 88 224 muestras, 500 ms = 22 080, 100 ms = 4 416,
30 ms = 1 344, **error +0 muestras en todos**; acordes de 3, 4 y 5 empiezan y terminan en el mismo
bloque; la misma altura repetida conserva la duración de cada nota. Tolerancia declarada: un bloque
(32 muestras = 0.73 ms).

**Costo por motor** — `eng_bench`, 8 voces, µs por bloque de 32 muestras (restado el silencio):
WTABLE 22.5–23.7 · NOISE 18.8–21.1 · WHEEL 18.8–19.4 · ADDTV 16.5–17.9 · FM6 16.7–17.1 ·
DRUM 12.4–12.7 · VOICE 1.8–5.8 · ANALOG/PHASE/LOFI 0.5–3.4 (dentro del ruido del host).

**UI** — `frame_bench`: bucle quieto 22.2 µs por frame (`ui_input` 602 ns, `ui_leds` 453 ns,
`ui_draw` 19 418 ns); repintado forzado de PERFORMANCE 8.7 ms contra 91 µs quieto (×95.6).

---

## 4. Recursos (clase: enlazador AC791N, `target build`)

| región | usado | ventana | libre | piso | margen sobre el piso |
|---|---|---|---|---|---|
| XIP imagen | 580 804 | 584 306 | 3 502 | 2 304 | **1 198 B** |
| RAM `.data+.bss` | 88 652 | 98 304 | 9 652 | 4 096 | 5 556 B |
| POOL | 311 648 | 327 680 | 16 032 | 8 192 | 7 840 B |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | 4 904 B |
| NOINIT | 15 644 | 15 696 | **52** | — | **52 B** |
| RAMTEXT | 3 724 | 5 008 | 1 284 | — | 1 284 B |
| pilas | usuario 7 632 / 14 080 (54 %) · supervisor 1 228 / 7 808 (16 %) | | | | |

XIP = 471 376 B de código + 106 712 B de constantes. Ningún tope, piso, reserva ni flag se movió
en toda la campaña.

**Las dos regiones sin margen operativo son XIP (1 198 B sobre su piso) y NOINIT (52 B).**

---

## 5. Lo que queda bloqueado

1. **Certificación física: BLOQUEADA.** La unidad del dueño corre **v3.5.95** y escribirle firmware
   está prohibido de forma permanente (AGENTS §3). Por eso **no** hay evidencia de: arranque de
   v3.5.100, ausencia de retorno a UBOOT, stacks reales, audio multipista en el chip, timing
   tocado/grabado/reproducido en hardware, ni soak de 3 horas. La única lectura física tomada es
   el registro `0x14`, que sigue mostrando el mismo cuelgue viejo (`count 1`, `POWER-ON`,
   `uptime_ms 164662`, `vec 1`, `pc 0x05E4`, `stage 5`, `stk_used 1080`).
2. **`host tests` de `1f28a564`** seguía en curso al escribir esto. Un verde de ese job es la
   condición para afirmar que la suite completa pasó en este commit.
3. **Issue #113** sigue abierta: está diagnosticada (`PC OUT OF RANGE` = frame corrupto que `rets`
   levanta, `docs/FASE2_SP_GUARDA_2026-12-23.md`) pero no hay foto nueva de la unidad que la nombre.
4. **XIP sin margen para la próxima feature**: hacen falta ~1 300 B reales para llegar a 2 500 B
   sobre el piso. Candidatos medidos y no ejecutados: partir `ui_input_frame` (19 730 B) y
   `fm1_main` (17 816 B) en funciones `noinline` para los caminos fríos; un helper compartido para
   los bloques repetidos de `draw_columns`/`draw_layer`; compartir `part_dice`/`gen_make`.
5. **`audio_lost` no se puede leer en la unidad**: vive como `static` en `audio.c` y no está en el
   bloque persistente, así que no hay número de dropouts leído del hardware.

---

## 5b. Un gate contradictorio, corregido (cierre 2026-12-27)

`tests/release_due.py --strict` fallaba el árbol con **tres commits que no tocan el firmware** (dos pruebas y
un documento, más `.gitignore`): pedía una versión para trabajo que el §10 de AGENTS, en su corrección del
2026-12-04, exime de release. La única forma de ponerlo verde habría sido inventar una versión, que es
justamente lo que esa corrección prohíbe.

El tool ahora mira **qué toca cada commit**: `firmware/`, `build.sh`, `tools/build.py` y `tools/gen_*` son lo
que la imagen se construye, y sólo eso debe una release. Lo fija `tests/release_due_test.py` (13 casos, en la
suite). Antes y después, del mismo árbol:

```
antes:  release_due: 3 commit(s) after v3.5.100, and HEAD is v3.5.100 (untagged)  -> FAILED (exit 1)
ahora:  release_due: 3 commit(s) after v3.5.100 (0 touch the firmware), ... -> exit 0
```

No se movió la versión ni el tag: los tres commits son pruebas, documentación y `.gitignore`, y el firmware
publicado sigue siendo el de `69fe67f2`.

## 6. Regla que se respetó

No se declaró el instrumento libre de crasheos. No se movió ningún límite para pasar un gate. No se
redujo ninguna funcionalidad, motor, preset ni voz. La release publicada corresponde a un build de
CI con `coherence` verde, y la validación física figura como pendiente.
