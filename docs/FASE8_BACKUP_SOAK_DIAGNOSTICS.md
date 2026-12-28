# FASE 8/10 — BACKUP, DIAGNÓSTICO 0x14 Y SOAK CONFIABLE (2026-12-28)

Clases: **HOST** (x86-64), **firmware AC791N** (no aplica en esta fase), **física** (ninguna: no se abrió el puerto del
FM-1 ni se escribió nada en la unidad).

## 1. `tools/fm1_soak.py`: el contador que perdía watchdogs

El resumen contaba **un incidente por cada vez que `count` cambiaba**. Si el contador pasaba de 54 a 90 entre dos
sondeos, decía "1 incidente". Eran 36. Y un contador que envuelve (uint32) o que vuelve atrás se contaba como un
incidente igual.

Reescrito. Los ocho puntos de la fase:

| Punto | Antes | Ahora |
|---|---|---|
| A. salto de count | 54 → 90 = **1** incidente | **36**; cada fila lleva `delta` e `incidents_min`, y el informe los suma |
| B. wraparound | `count` distinto = 1 incidente, también al revés | delta modular `(cur - prev) & 0xFFFFFFFF`; un salto hacia atrás es **AMBIGUOUS**, no un incidente |
| C. lectura fallida | se saltaba sin decir nada | **no mueve la línea base**; el siguiente acierto mide todo el hueco y la ventana se nombra (`window_from`, `window_to`) con `exact_time: false` |
| D. archivo temporal viejo | una sola ruta fija `TEMP/fm1_soak_last.json` | archivo **propio de cada sondeo**; si es más viejo que el sondeo, se rechaza |
| E. datos por ejecución | todo al mismo archivo sin marca | cada corrida escribe su archivo y cada fila lleva `run` (sello de inicio) y `poll` |
| F. escenario y hora | `when` y `scenario` sí; faltaba el número de sondeo | `when` UTC, `scenario`, `poll` |
| G. clases de fallo | texto crudo en `why` | `NO_ANSWER`, `PORT_BUSY`, `COMM_ERROR`, `INVALID_RECORD`, `CRC_ERROR`, y `rebooting_suspected` en el informe |
| H. sin escribir en la unidad | ya solo leía | sigue igual; hay un test que exige que la herramienta no contenga ningún verbo destructivo |

Un salto mayor que `FM1_SOAK_JUMP` (1 000 incidentes en un período) no se cuenta: el contador volvió atrás o la unidad
estuvo demasiado tiempo fuera. Se marca **AMBIGUOUS** y no se suma.

## 2. Ejemplo de salida (JSONL real)

Una fila por sondeo:

```json
{"run": "2026-12-28T10:00:00Z", "when": "2026-12-28T10:03:00Z", "poll": 4, "scenario": "A",
 "answered": true, "ms": 214, "count": 90, "delta": 36, "incidents_min": 36, "count_prev": 54,
 "reset": 0, "vec": 4294967295, "stage": 5, "page": 0, "nested": 0,
 "loop_ms": 1000, "loop_halves": 1, "halves_at_reset": 2, "marks": [], "full": true}
{"run": "2026-12-28T10:00:00Z", "when": "2026-12-28T10:05:00Z", "poll": 6, "scenario": "A",
 "answered": false, "error": "PORT_BUSY", "why": "serial port busy", "ms": 31}
```

El informe sobre una secuencia sintética `54, 54, 54, 90, 90, fallo, fallo, 91, 0xFFFFFFFE, 3` — ejecutado en este
host, no inventado:

```
10 polls, 9 min, 1 run(s), 8 answered, 2 without answer (PORT_BUSY 2)
  count 54 -> 3: 42 incident(s) at least, 1 ambiguous window(s)
  2026-12-28T10:00:00Z..2026-12-28T10:03:00Z count 54 -> 90 +36
  2026-12-28T10:03:00Z..2026-12-28T10:07:00Z count 90 -> 91 +1
  2026-12-28T10:07:00Z..2026-12-28T10:08:00Z count 91 -> 4294967294 AMBIGUOUS
  2026-12-28T10:08:00Z..2026-12-28T10:09:00Z count 4294967294 -> 3 +5
```

El momento exacto de un incidente visto tras un hueco **no se inventa**: la fila dice entre qué dos horas ocurrió,
y `exact_time` es `false`. Con una sola lectura por sondeo, el instante no se puede saber.

## 3. Test nuevo

`tests/soak_count_test.py`, registrado en `tests/run_tests.sh`. **29 comprobaciones, todas verdes.** Cubre:

- 54 → 90 = 36; 1 → 3 → 8 → 9 = 8.
- 0xFFFFFFFE → 3 = 5 (con vuelta), y 90 → 54 = AMBIGUOUS sin sumar.
- 10, fallo, fallo, 12 = 2; la ventana empieza en la última respuesta; `exact_time` falso.
- un primer sondeo fallido no crea línea base.
- las siete clases de error con textos reales.
- la herramienta no tiene `--erase`, `--write`, `--restore` ni `--flash`.

## 4. Backup y decoder (estado real, no reescrito sin defecto)

`tools/fm1_backup.py` ya es **solo lectura** y estricto: lee 1 MiB en **dos pasadas**, exige que sean idénticas byte a
byte, escribe el manifiesto solo como `completo` cuando lo probó, y verifica la lista de tramas antes de escribir el
archivo (sin `0x30`, sin marco UPGRADE, sin borrado ni programación). `tests/chip_test.py` lo comprueba contra una
FM-1 simulada y pasa en este host: un equipo de serie se rechaza como `no-query`, y el rechazo envía 0x12 y nada más.
La lectura física no se hizo: **el puerto no se abrió**. La alternativa por programador SPI sigue siendo un
procedimiento documentado y no automatizado aquí.

El decoder (`tools/fm1_crash.py`) no se tocó en esta fase: no se encontró un defecto demostrable. Lo que pidió la fase
—registros viejos, parciales, corruptos, símbolos y offset— ya existe en el árbol con `docs/FASE1_FORENSICS_IRQ_WATCHDOG.md`
y las capturas anteriores; lo que falta es una captura **nueva** de la unidad, no código.

## 5. Matriz de escenarios A–M

Los escenarios que necesitan manos o la unidad (A–M, todos) quedan **PENDIENTES**: este host no tiene el puerto, y
no se simula una sesión física. Lo que sí queda listo es la herramienta que la matriz usa: `--scenario <letra>` sella
cada fila, y el informe separa las corridas por `run`.

## 6. Riesgos y límites

1. Sin puerto no hay soak real: la herramienta está probada con casos sintéticos.
2. Con un solo sondeo por período, un incidente se localiza en una ventana, no en un instante.
3. No se agregó lectura de `fm1_mc_max_ticks` ni `cpu2_job_us` al JSONL: 0x14 no los lleva.

## 7. Commits

Este commit: `tools/fm1_soak.py` reescrito, `tests/soak_count_test.py` nuevo y registrado, este documento.
