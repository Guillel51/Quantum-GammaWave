# FASE 3/4 — ESTABILIDAD: IDLE, POWER CYCLE, AUDIO Y MULTIPISTA (2026-12-27)

Continúa `docs/FORENSICS_WATCHDOG_V3.5.100.md` (Fase 1) y `docs/FASE2_P0_BLOQUEOS_2026-12-27.md` (Fase 2).
Unidad: FM-1 física, **v3.5.100**, conectada por MIDI. Lecturas **sólo** del registro 0x14 (no escribe nada).
No se pulsó nada, no se cortó la alimentación y no se instaló firmware: los escenarios que necesitan manos o un
corte de corriente **no se pueden hacer desde software** y quedan como tales, no como verde.

## 0. La herramienta de la matriz

`tools/fm1_soak.py`: sondea 0x14 cada `--period` segundos, guarda una línea JSON por sondeo con el escenario que
el operador le pasa (`--scenario A..M`) y resume los incidentes (`--summary`). Un sondeo sin respuesta se guarda
como tal: es evidencia, no un hueco.

```bash
python3 tools/fm1_soak.py --scenario A --minutes 60 --period 60 --out soakA.jsonl
python3 tools/fm1_soak.py --summary soakA.jsonl
```

## 1. Escenario A — encendido, reposo, sin tocar nada (MEDIDO, unidad física)

Sesión de hoy 16:00–16:0x UTC, con el instrumento quieto, sin notas, sin MIDI entrante, sin tocar el panel.

Registro completo en `artifacts/forensics/v3.5.100-watchdog/soak/soakA.jsonl` (16 sondeos en 12 min).

| Hora (UTC) | count | reset | vec | stage | loop_ms | AUD | marcas |
|---|---|---|---|---|---|---|---|
| 16:00:05 | 43 | 4 WATCHDOG | FFFFFFFF | 5 DRAW | 125 493 | +0 TOGETHER | ninguna |
| 16:02:20 | 45 | 4 WATCHDOG | FFFFFFFF | 5 DRAW | 143 893 | +0 TOGETHER | ninguna |
| 16:04:54 | 47 | 4 WATCHDOG | FFFFFFFF | 5 DRAW | 129 321 | +1 TOGETHER | ninguna |
| 16:07:29 | 49 | 4 WATCHDOG | FFFFFFFF | 5 DRAW | 146 887 | +0 TOGETHER | ninguna |
| 16:09:11 | 51 | 4 WATCHDOG | FFFFFFFF | 5 DRAW | 105 679 | +0 TOGETHER | ninguna |
| 16:10:54 | 52 | 4 WATCHDOG | FFFFFFFF | 5 DRAW | 84 479 | +0 TOGETHER | ninguna |

**Seis cuelgues en doce minutos de reposo**, uno cada ~2 minutos de reloj. Un sondeo no tuvo respuesta (la
unidad estaba reiniciando): queda en el registro como tal. Los seis repiten el mismo patrón de la Fase 1: loop
latiendo 84–147 s, DRAW, audio congelado con el loop (0 o 1 mitades después), sin marcas.

`count` iba 20 a las 15:25 y 52 a las 16:11: **unos 32 cuelgues en ~46 minutos**. Con la unidad en reposo, casi
ningún arranque llega vivo a los tres minutos.

`loop_ms` no es un plazo fijo: 84, 106, 125, 129, 144, 147, 169, 176 y 177 s en las capturas de hoy. Es un
**rango de 1,5 a 3 minutos** y el valor más corto es de los últimos: algo que ocurre una vez por arranque a un
ritmo que varía, no un temporizador exacto.

## 2. Matriz completa: qué está medido y qué no

| Esc. | Condición | Estado | Cómo se mide |
|---|---|---|---|
| A | encendido, reposo, sin tocar | **MEDIDO** (§1) | `fm1_soak.py --scenario A` |
| B | reposo con proyecto vacío | **no ejecutado** | necesita que el propietario cargue el proyecto; el sondeo no toca la UI |
| C | reposo restaurando un proyecto | **no ejecutado** | igual, y con RESTORE LAST activo |
| D | reproducción sin interacción | **no ejecutado** | necesita arrancar el transporte (botón PLAY) |
| E | reproducción tocando | **no ejecutado** | manos del propietario |
| F | cambios de preset | **no ejecutado** | manos |
| G | MIDI entrante | **no ejecutado** | necesita un generador MIDI: puedo enviarlo por software, pero cambiaría el estado de la unidad sin autorización |
| H | secuenciador | **no ejecutado** | manos |
| I | grabación | **no ejecutado** | manos (y escribe en el proyecto) |
| J | varias pistas | **no ejecutado** | manos |
| K | efectos simultáneos | **no ejecutado** | manos |
| L | navegación intensiva de UI | **no ejecutado** | manos |
| M | combinaciones | **no ejecutado** | manos |

**Nada de B–M se marca como verde.** Lo que sí se puede hacer cuando el propietario preste las manos: abrir una
terminal con `python3 tools/fm1_soak.py --scenario <letra> --minutes 60` y dejar que corra mientras él usa el
instrumento; el archivo queda con la etiqueta de cada fila y `--summary` cuenta los cuelgues de ese escenario.
Los ciclos de encendido (apagado y vuelta a encender) **no se hacen desde software**: el sondeo detecta el
reinicio por el cambio de `count`, pero cortar la alimentación lo hace el propietario.

## 3. Mediciones por clase

| Medición | Clase | Valor de hoy |
|---|---|---|
| Cuelgues en reposo | **unidad física** | 6 en 12 min; ~32 en 46 min (count 20 → 52) |
| `loop_ms` al cuelgue | unidad física | 84 479 – 177 000 ms (9 capturas) |
| Mitades de audio tras el último latido | unidad física | 0 o 1 (siempre < 64: TOGETHER) |
| Marcas `/XIP`, `/IRQ`, `STALL` | unidad física | ninguna en las 5 capturas |
| Stack de usuario (estático) | AC791N | 4 288 B de 14 080 B (30,5 %) |
| Stack supervisor (estático) | AC791N | 7 808 B declarados |
| XIP / NOINIT / POOL | AC791N | 3 498 / 52 / 16 032 B libres (Fase 2) |
| Bloque de audio máximo, jitter, pérdida de bloques | **HOST** | no medido en esta fase; `tests/audio_quality.c` y `tests/target_budget.py` (AC791N, presupuesto 725 µs) son los instrumentos |

**Nota sobre `audio_quality` en este host**: compilado con clang 23 de `~/.qg-tools` y comparado contra la
referencia del árbol, falla en todas las escenas ("the samples changed") y en "engine change under notes: step
5959 > 5444 + 500". Lo mismo pasa compilando **v3.5.100** en un worktree limpio, así que no lo introduce
v3.5.103. La referencia es de `ubuntu-24.04` de CI (misma clase de diferencia que `ui_pixels`), y el veredicto
válido es el `host tests` de CI, no esta corrida local. No se re-baselinizó nada desde aquí.

## 4. Lo que la matriz NO puede decir todavía

* **Por qué se para el CPU.** El registro no guarda dónde estaba: eso es el dato que falta desde la Fase 1.
* **Si el reposo es distinto de tocar.** Con un cuelgue por cada arranque, el escenario A ya satura la muestra:
  no hay una diferencia observable que separar sin la instrumentación.
* **Si el power cycle importa.** El reporte del propietario lo sugiere, pero con ~25 cuelgues por arranque en
  reposo el "después de encender" es el caso normal, no un caso especial; no se puede afirmar una dependencia.

## 5. Riesgo para el propietario, hoy

La unidad en v3.5.100 **se cuelga casi siempre entre 2 y 3 minutos después de encender, también en reposo**. No
es un fallo esporádico: es el comportamiento normal de esta versión. Un firmware posterior no se puede instalar
desde acá (§3 de AGENTS.md: nunca se escribe en la unidad del propietario sin su autorización y un backup
verificable).
