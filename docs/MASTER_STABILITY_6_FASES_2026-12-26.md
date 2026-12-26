# Estabilidad en seis fases: estado maestro (2026-12-26)

Documento maestro de la campaña P0 + fases 2–6. Cada fila dice **qué clase de evidencia** la sostiene y **qué falta**.
Las clases no se mezclan: **HOST** = esta PC (x86-64, compilador local), **CI** = GitHub Actions (build AC791N,
WASM, coherencia), **UNIT** = el FM-1 físico.

**Estado general: la campaña no se puede cerrar.** El FM-1 no se presenta al bus USB y sus dos extremos MIDI devuelven
7 bits por byte (ver `docs/FM1_USB_CRASH_CAPTURE.md`), así que ninguna fila tiene evidencia UNIT.

## Tabla final por área

| Área | Estado final | Evidencia |
|---|---|---|
| **USB físico** | **NO VERIFICADO**. `tools/fm1_winusb.py --list` → *no USB device interface for VID 1209 / PID 0001 is present*; el PC solo enumera cámara, hub y Bluetooth. Los endpoints MIDI leen 7 bits por byte. | UNIT: ninguna. La herramienta y su parser están probados en HOST (`tests/fm1_crash_tool_test.py`, `usb_midi_open_test.c`). |
| **Lectura de crash (0x14)** | **NO VERIFICADA en la unidad.** El decodificador valida 96 B, nonce y CRC16, simboliza PC/RETS/SP contra el ELF y guarda JSON: todo probado en HOST; del aparato no hay ni un registro. | HOST: `crash_record_test.c`, `crash_report_test.c`, `crash_stability_test.py`; herramienta `tools/fm1_crash.py`. |
| **Issue #113** | **ABIERTA**. PC `0x02058E04` = `draw_graph+0x200`; RETS `0x0204108E` = `graph_h+0x6` (una línea, retorno residual); SP `0x01C7BFFC` = `_sstack_top-4`. Las cadenas estáticas de pila no lo explican (55 % y 15 %). | SRC + ELF de v3.5.81 y v3.5.83 (HOST/CI). Falta el registro de la unidad para cerrarla. |
| **Excepciones de CPU** | Handler en RAMTEXT con stubs, captura antes de cualquier llamada, paquete de diagnóstico y pintado de pila: probado. Nada de esto se vio fallar en un aparato porque no hubo aparato. | HOST: `crash_stability_test.py`, `crash_record_test.c`, `ram_fault` (stubs y handler en `.ram_text.fault`). CI: `.ram_text` en el ELF. |
| **Resets silenciosos** | Causas conocidas de v3.5.79 corregidas (guardián a UBOOT sin LCD, reintento de la sesión que falló, supervisor juzgando el bring-up). Sin observación nueva: no hubo sesión física. | SRC (`docs/P0_BOOT_CAUSA_2026-12-26.md`), HOST (`bootguard_test.c` 112 comprobaciones, `audio_sup_test.c` 20 318). |
| **DMA / ALNK0** | ISR con `ack_half()` antes de renderizar, cuenta de mitades repetidas (`audio_lost`) y `late` si el DMA avanzó durante el render. Lógica revisada; comportamiento en silicio **no medido**. | HOST: `audio_test.c`, `multitrack_out_test.c`, `soak_test.c` (130 min de audio, 0 mitades perdidas en el modelo). |
| **Multicór** | Núcleo 1 renderiza partes 4–6; las notas que llegan mientras trabaja se encolan (32 entradas) y se repiten al inicio del bloque. Cadena de pila del núcleo 0 y del supervisor medida contra el ELF; el núcleo 1 entra por puntero y queda **sin medir** (declarado). | HOST: `voice_defer_test.c`, `poly_voices_test.c`, `multitrack_out_test.c`. CI: `tools/stack_scan.py` como gate. |
| **Audio multipista** | Host: 6 de 6 pistas presentes en la mezcla, 12 slots con gate de 12, un cambio de preset no corta a las demás, sin NaN ni clic en 2 112 bloques. Unidad: **no medido**. | HOST: `tests/multitrack_out_test.c`, `tests/audio_stress.c`. |
| **Restauración** | Transaccional en la ruta de arranque y de editor: se valida en memoria temporal antes de tocar el estado activo; tests de límites, datos corruptos, versiones viejas y cargas interrumpidas. Unidad: **no medido**. | HOST: `restore_bounds_test.c`, `seq_hold_test.c` (persistencia), `fuzz_proj.c`, `project_test`. |
| **Recursos** | Ningún tope, reserva ni piso movido. Imagen 581 028/584 306 (3 278 libres); `ui (the rest)` +26 B, `core + unattributed` +10, `storage + ota` +8, `libc` +4, `NOINIT` 52 B libres. 42 B de XIP recuperados (`ENG_LIVE`). Duplicados byte a byte en la imagen: 0 B. | CI: `target build` de cada commit + `tests/margin_gate.py`. Tabla completa en `docs/CIERRE_CAMPANA_2026-12-26.md` §13. |
| **CI y release** | CI verde en build AC791N, coherencia, WASM y build sin storage para los commits de la campaña. **Release del trabajo de la campaña: no publicada** (sin arranque físico verificado, por decisión del dueño y §9 de AGENTS). `release_due --strict` falla con 9 commits sin publicar; la release pública verificable sigue siendo v3.5.83. | CI: `ac791n-<sha>`, `coherence`, `host tests`. |

## Lo que cambió en la campaña

| cambio | medida |
|---|---|
| arranque seguro tras un fallo (`bootguard.h`, `bg_step`) | 112 comprobaciones HOST |
| supervisor de audio armado por el contador de frames (`armed`) | 20 318 comprobaciones HOST |
| `ENG_LIVE(e)` en vez de `% NENGINES` | `voice + mod` 15 408 → 15 366 B (CI) |
| gate de pila en `target.yml` (`tools/stack_scan.py`) | usuario 7 696/14 080 (55 %), supervisor 1 228/7 936 (15 %) |
| un acorde de cinco teclas ya no pisa la cuarta nota del step | `timing_out_test.c` caso E |
| soak con cinco pistas, batería, tempo, transporte, engines y knobs | 130 min de audio, 10 749 575 bloques, 0 muestras fuera de campo |

## Riesgo observado (no causa cerrada)

- **#113**: fault dentro de un ISR o en la pila del supervisor es la hipótesis viva; las cadenas estáticas medidas la
  dejan sin apoyo numérico. No se cierra sin registro de la unidad.
- **Crecimiento**: `ui (the rest)` +26 B y `core + unattributed` +10 B no admiten otro arreglo sin liberar antes.

## Cómo se cierra

1. Con la unidad en el bus: `tools/fm1_winusb.py --list`, identidad, JEDEC y ELF instalado.
2. Soak físico por escenarios A–E con los contadores `felucca_dbg` anotados en cada transición.
3. Tras cualquier reset: `tools/fm1_crash.py --save` antes de tocar nada; simbolizar contra el ELF exacto.
4. Solo entonces: v3.5.84, `./build.sh --release`, `make_release.py --sync --check`, tag y publicación.
