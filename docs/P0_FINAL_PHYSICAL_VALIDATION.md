# P0 — FASE 5/5: validación física prolongada y cierre de la excepción

Fecha: 2027-01-01. Base: `main` en `bcf751a4` (v3.7.1); firmware candidato v3.7.2.
Estado de la fase: **NO VALIDADA FÍSICAMENTE — NO MEDIDA**.

Clases de evidencia: **[HOST]** tests nativos; **[CI]** build/emulador/WASM/paquete;
**[NO MEDIDO]** FM-1 física. **No se flasheó ninguna FM-1.**

## 1. Motivo de bloqueo

- No hay una unidad FM-1 conectada ni autorización expresa del propietario para flashear.
- La regla permanente del repositorio prohíbe escribir en la FM-1 del propietario: no instalar,
  no borrar, no programar, no restaurar, no tocar bootloader ni cabecera de arranque.
- Por tanto no se ejecutó ninguna de las operaciones de preparación que implican la unidad:
  backup verifiable, lectura de identidad/JEDEC, SysEx 0x14, instalación ni ciclos de encendido.

Un resultado HOST o WASM no demuestra el comportamiento de la FM-1. Esta fase no declara
0 crashes ni ausencia de watchdogs en hardware.

## 2. Preparación segura (checklist para cuando haya unidad y autorización)

Antes de cualquier escritura, y sin ejecutarla en esta sesión:

1. Backup completo verificable de flash y del estado del usuario; conservar el firmware anterior.
2. Verificar SHA-256 y tamaño del paquete `felucca-3.7.2.fwsc` contra su manifest y
   `release/SHA256SUMS`.
3. Verificar identidad FM-1 (`FM-1_965`) y versión instalada.
4. Leer y guardar el registro de crash anterior por SysEx 0x14 **sin borrarlo**.
5. Conservar ELF, MAP, DIS y manifiesto exactos del build AC791N de v3.7.2 (run de CI que se
   registre en la release).
6. Confirmar autorización expresa del propietario antes de instalar.

## 3. Matriz de pruebas físicas — todas NO MEDIDAS

| Prueba | Condiciones | Tiempo | Resultado |
|---|---|---|---|
| A. Reposo | FM-1 encendida sin tocar, observar pantalla y audio | Varias horas | **NO MEDIDA** |
| B. Uso normal | Navegación, knobs, parámetros, cambios de motor, EDIT, FX | — | **NO MEDIDA** |
| C. Carga musical | 5 pistas, 12 voces, acordes, notas sostenidas, grabación, MIDI, secuenciador | — | **NO MEDIDA** |
| D. Carga extrema | DRUM-X, FX simultáneos, cambios de preset, automatización, cambios rápidos de página, visualizadores | — | **NO MEDIDA** |
| E. Ciclos | Apagado/encendido normal, sesiones repetidas, reposo posterior a uso intenso | — | **NO MEDIDA** |

Tiempo total de prueba física: **0 h** (no iniciada).

## 4. Evidencia recogida en esta sesión

- **[HOST]** `p0_stability_matrix_test`: 12 000 bloques, máximo 12 voces, pico 20 474, RMS 6 792,
  DC -2, 0 clips, `fx_bad` nunca, DRUM-X sin corrupción de lanes; `matrix: all passed`.
- **[HOST]** `mix_feedback_test`: título MIXER con carga real `n/12` y `LIM` por píxeles y firma; `mixfb: all passed`.
- **[HOST]** ASan/UBSan del matrix: `matrix: all passed` con las mismas métricas (12 voces, 0 clips); encontró y se corrigieron dos overflows reales (preview WTABLE HOLD en `eng_wavetable.c` y ancho M/S en `fx.c`).
- **[HOST]** correcciones de `voice_live` (LOFI/DRUM) y de `trk_all_off` (fade); detalle en
  `docs/P0_FULL_STABILITY_STRESS.md`.
- **[CI]** ELF/MAP/SHA-256 de v3.7.2: los produce el workflow de release; deben consultarse en el
  run de v3.7.2 y en `release/SHA256SUMS`.
- **Capturas / registros SysEx 0x14**: ninguno nuevo; no hubo unidad ni incidente físico.
  Las capturas anteriores se conservan en `docs/P0_V3630_FORENSICS.md`,
  `docs/P0_V3630_ROOT_CAUSE.md`, `docs/P0_V3630_ROOT_FIX.md` y
  `docs/P0_ESTABILIDAD_2026-12-26.md`.

## 5. Criterios de aceptación

La fase solo se cerrará como validada si, en la unidad física y con el ELF/MAP exactos de v3.7.2:

- no aparecen excepciones ni watchdogs;
- no hay bloqueos, reinicios espontáneos ni corrupción de proyectos;
- no hay interrupciones de audio, notas perdidas ni fallos de UI;
- no hay degradación bajo carga;
- se registran tiempo total, condiciones, hash del firmware instalado y registros 0x14.

Todos esos criterios quedan **PENDIENTES / NO MEDIDOS**.

## 6. Mini mejora UI de la fase 5

No hay evidencia de un problema real de legibilidad o diagnóstico en la pantalla de crash porque
no se obtuvo ninguna captura física nueva. Se conserva la pantalla de crash tal como está.

## 7. Riesgos residuales

- La causa física del PC repetido `0x0207330C` sigue sin demostración en el registro de debug unit.
- DMA/LCD, SFC/XIP bajo ISR, perder halves de audio y el watchdog físico no se han medido en
  la unidad.
- Las correcciones de fase 4/5 están probadas en HOST y deben confirmarse en AC791N (build/recursos)
  y en la unidad cuando lo autorice el propietario.
- No se garantiza `0 crashes` en hardware: solo se informa de lo medido en HOST y de lo que
  publique CI para v3.7.2.
