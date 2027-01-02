## v3.7.10 — FASE 4/4: SIX TRACK READINESS (auditoría e integración completa de seis pistas)

FASE 4/4 SIX TRACK READINESS: seis pistas integradas en firmware, UI, secuenciador, proyectos, editor, MIDI, Web Studio, emulador y documentación.

- Arquitectura: `NPART=NTRK=6` por defecto, `NVOICE=12`, `VPOOLN=18`, `trk[6]`, `eng_arena[6]`, `slot_arena[6]`, `vpart_taken/denied[6]`, máscara `MC_PM=0x3F`; T6 arranca en WHEEL/preset 0 (`TRK_DEF[5]`), no en ANALOG. Sin límites activos de 5 ni cambios de caps, pisos, umbrales o voces.
- UI: OVERVIEW con seis filas a 17 px (T6 en el cuerpo, fuera del pie); HOME1 con selector T1–T6 de ingot por pista (código de pista + dos letras de motor), pulso de selección sin ISR, congelado con ANIM OFF, rail accent en solo y mute atenuado; MIXER de seis filas verificado por nivel; textos activos y públicos actualizados a seis pistas.
- Proyectos: FUNC de 3 840 B guarda NTRK=6, checksum/daño/fuzz; compatibilidad FUNC de 5 pistas con fixture real (`tests/fixtures/func5_project.bin`: T6 toma el sonido de arranque) y FUN1..FUNB sin reinterpretar; SECTION FULL con seis llenas; DRUM-X y patch FM6 por pista intactos.
- MIDI/secuencia/automatización: CH1–6 → T1–T6, 7–16 ignorados, ROUT SEL sobre T6; locks y automatización de T6 aislados de T5; grabación T6 solo en T6; 24 notas densas con pool ≤ 12 y voz por parte.
- Nuevo test integral `tests/six_tracks_phase4_test.c` (layout/memoria/defaults, UI OVERVIEW/MIXER/HOME1, MIDI, locks T6, dos combos de seis motores con DRUM-X + los diez motores, 600 bloques de audio, 24 notas, hexa guardado/carga, páginas) y ampliación de `tests/project_test.c`, `web/test_web.mjs`, `tests/six_parts_shipped_test.py` y `tests/run_tests.sh`.
- Mediciones HOST: trk 12 048 B (2 008 B/pista), vpool 1 872 B, eng_arena 7 200 B, slot_arena 1 656 B, project_t 9 644 B, project_store 3 840 B, motion 260 B; combos de 600 bloques (0.44 s audio): 6–8 % y 26–35 % de tiempo real HOST (wall 26–34 ms / 112–153 ms), peak ≤ 18 491, jumps ≤ 16 967, 0 NaN, 0 clips, seis partes oídas `0x3F`.
- Informe: `docs/PHASE_04_SIX_TRACK_READINESS.md` con matriz IMPLEMENTADO/TESTEADO/MEDIDO/PENDIENTE. Medición AC791N/XIP/RAM/LOWBUF/POOL/RAMTEXT de v3.7.10 y baseline de píxeles: se registran con el `target build` y `host tests` del commit de release. Nada físico medido (FM-1 no disponible).

## v3.7.9 — recursos: más margen de XIP que v3.7.7 (7 390 B libres) y de RAM (6 956 B)

Recursos: más margen de XIP que v3.7.7 (7 390 B libres) y de RAM (6 956 B)

- `BASS_N_BLOB` (1 392 B) se empaqueta como cuarto blob del arena LZ4 compartido (663 B); se expande al generar el bajo, sin RAM permanente. `BASS_F_BLOB` (438 B) pasa a 165 B con decodificador de tres bits. Sin cambio de sonido, texto ni formato.
- Imagen AC791N de seis pistas: 576 916 B (XIP libre 7 390 B; v3.7.8 6 442, v3.7.7 6 810). RAM `.data+.bss` 91 348 B (6 956 libres; +128 sobre v3.7.7). LOWBUF 29 524, POOL 308 020, NOINIT 11 840, RAMTEXT 3 900; margin gate 0 fallos. Reach 10 864 B (piso 8 192).
- Evidencia: target build run 53271963031 y host tests del release. Nada físico medido.

## v3.7.8 — v3.7.8: seis pistas publicadas, TRACKS 4/5/6, mixer y bus de seis; doce voces y tests de estabilidad

v3.7.8: seis pistas publicadas, TRACKS 4/5/6, mixer y bus de seis; doce voces y tests de estabilidad

## v3.7.7 — P0: cierra esperas sin reloj y libera recursos para 5 y 6 pistas

P0: cierra esperas sin reloj y libera recursos para 5 y 6 pistas

- LED dim, OTA RX/TX, ota_idle y loader solo alimentan o salen con reloj o progreso real.
- Recuperacion de core 1 respeta el latch barred tras fallo.
- El enlace .bssmerged empaqueta los grupos GlobalMerge a 4 B; fm1_mc_box y um_ring conservan su alineacion.
- project.c comparte lectores y cola de guardado: storage + ota queda en 19852 B (5 pistas) y 20070 B (6 pistas) contra cap 20224.
- La imagen de 6 pistas compila, enlaza y queda con 6810 B libres de XIP, 6828 de RAM y 3244 de LOWBUF; tiene baseline propio tests/margin_baseline_npart6.json.
- Tests host de TIMER4 congelado, reloj congelado en OTA/MIDI, core 1 barred, formatos de proyecto y backup.
- Evidencia fisica de v3.7.3 y pendientes de FM-1 en docs/P0_WATCHDOG_ROOT_CAUSE_V373_PHYSICAL.md; nada fisico medido.

## v3.7.6 — Fase 3/4: voice allocation y monitor de carga; liberación de recursos para 6 pistas

Fase 3/4: voice allocation y monitor de carga; liberación de recursos para 6 pistas
- Voice allocation recorre la ventana real y la pool; monitor de carga por pista y estado DRUM-X; baseline de píxeles del runner ubuntu-24.04.
- Con -mllvm -global-merge-ignore-single-use=false el ELF de 6 pistas enlaza con app.ld original (imagen 577 784 B, 6 522 B libres de XIP, todos los caps ok) y el de 5 pistas queda en 577 572 B, 6 734 B libres (sobre el ideal 4 096); fx + slicer 26 650 / 26 652 bajo cap 26 880.
- Sin mover caps, pisos, reservas, umbrales ni presupuestos; sin cambios de audio; 6 pistas sigue experimental y no se habilita en el firmware distribuido.
- Snapshot XIP rebasado desde el ELF AC791N final (6 734 B libres). Evidencia CI: runs 53184719790 y 53187457011.

## v3.7.5 — FASE 2/4: DRUM-X multitrack integrity. voice_window_grow() solo presta el ultimo slot inactivo y no reempaqueta indices (evita que una voz DRUM-X activa pierda su lane con >3 pistas); test multipista A-F, ownership, FX, grabacion, ciclos, extremos, fuzz y goldens WAV; mejora ligera UI DRUM-X > SOUND solo con la lane seleccionada dibujando onda. Host y target 5 partes verdes (XIP libre 3962 B, graph pages 119988/120064, ui rest 133364/133376, voice+mod 17530/17664); 6 partes sigue experimental con overflow XIP 734 B. Informe en docs/PHASE_02_DRUMX_MULTITRACK_INTEGRITY.md.

FASE 2/4: DRUM-X multitrack integrity. voice_window_grow() solo presta el ultimo slot inactivo y no reempaqueta indices (evita que una voz DRUM-X activa pierda su lane con >3 pistas); test multipista A-F, ownership, FX, grabacion, ciclos, extremos, fuzz y goldens WAV; mejora ligera UI DRUM-X > SOUND solo con la lane seleccionada dibujando onda. Host y target 5 partes verdes (XIP libre 3962 B, graph pages 119988/120064, ui rest 133364/133376, voice+mod 17530/17664); 6 partes sigue experimental con overflow XIP 734 B. Informe en docs/PHASE_02_DRUMX_MULTITRACK_INTEGRITY.md.

## v3.7.4 — FASE 1/4: liberacion profunda de recursos y preparacion multipista. XIP libre 3910 -> 4042 B (+132 B, imagen 580396 -> 580264), reach 8320 -> 8456 B (+136 B), sin mover caps, pisos ni umbrales. rowb_init fuera de linea, slot_arena_at directo noinline, MONITOR con voces activas/libres/pico y contadores en un lazo, voice_stats en un barrido de vpool; sexta pista medida con XIP overflowed by 686 bytes (antes 886) y sigue en cuarentena. Informe en docs/PHASE_01_RESOURCE_MARGIN.md.

FASE 1/4: liberacion profunda de recursos y preparacion multipista. XIP libre 3910 -> 4042 B (+132 B, imagen 580396 -> 580264), reach 8320 -> 8456 B (+136 B), sin mover caps, pisos ni umbrales. rowb_init fuera de linea, slot_arena_at directo noinline, MONITOR con voces activas/libres/pico y contadores en un lazo, voice_stats en un barrido de vpool; sexta pista medida con XIP overflowed by 686 bytes (antes 886) y sigue en cuarentena. Informe en docs/PHASE_01_RESOURCE_MARGIN.md.

## v3.7.3 — FASE 5/16 pendiente y FASE 6/16 segunda ronda XIP, optimizacion global y PRESETS (validacion fisica NO MEDIDA):

- Fase 6/16: `char_desc()` compartido en `params.c` (`core + unattributed` 47 356 -> 47 318, -38 B); una lectura de `beat_samples()` en `midi_clock_pulse` (con resto `q - d*24` sin `% 24`), `perf_len`, `events_block` y `dx_mot_block` (`graph + sequencer` 71 336 -> 71 314, -22 B; `fx + slicer` 26 848 -> 26 844, -4 B).
- XIP final ELF codigo `2eee0382` (run AC791N 53126500974): imagen 580 396/584 306 (3 910 libres, +32 vs Fase 5 y +1 036 vs baseline Fase 1); `.text` 577 500; reach 8 320; RAMTEXT 3 904/4 976; `.data+.bss` 86 752/98 304; LOWBUF 26 332/32 768; POOL 308 020; NOINIT 11 840/15 696; margin_gate 0 fallos sin mover caps, pisos, reservas ni umbrales. Modulos: core 47 318, engines 30 602, fx 26 844, graph pages 120 042, graph+seq 71 314, storage 20 062, ui 133 338, usb 4 172, voice 17 572, libc 330.
- PRESETS: tag de motor coloreado por categoria de fabrica con la rampa `heat_col` existente (usuario en `T_DIM`) y favorito con estrella sobre badge `T_ACCENT`; sin tabla nueva ni almacenamiento nuevo. Baseline de pixeles rebasado desde runner ubuntu-24.04 (run 53123369624): 90 frames cambiados, 0 desaparecidos, 0 nuevos de 7 601; `ui_pixels.meta.json` sellado.
- Audio/voz: se retira el `continue` de Fase 4/5 tras `e->amp()` (cambiaba 17 golden LOFI/DRUM) y `voice_live--` pasa a `lofi_amp`/`drum_amp` donde se limpia `active`; 329 golden renders 0 cambiados y hash P0 `246aaa43de1494eb` intacto. Intentos revertidos y medidos: reestructura de `page_desc` LFO y division de `dx_mot_block` (+20 B en fx).
- Pendientes de Fase 5/16 incluidos: NOINIT/RAMTEXT/DMA/ABOUT, baseline de pixeles/XIP y documentacion `docs/PHASE05_NOINIT_RAMTEXT_DMA.md`; nuevo documento `docs/PHASE06_XIP_SECOND_PASS.md`.
- Snapshot XIP rebasado desde ELF final (`tests/xip_snapshot.json`: `.text` 577 500, XIP libre 3 910, `under_ideal` 186 con motivo). Release v3.7.3 publicada desde el mismo commit por CI; DMA/ISR reales, underruns, watchdog y la FM-1 siguen NO MEDIDOS; no se flasheo ninguna unidad.

## v3.7.2 — P0 FASE 4/5 y FASE 5/16 NOINIT/RAMTEXT/DMA/ABOUT (validacion fisica NO MEDIDA):

P0 FASE 4/5 y FASE 5/16 NOINIT/RAMTEXT/DMA/ABOUT (validacion fisica NO MEDIDA):

- Fase 5/16: auditoria NOINIT sin duplicados eliminables; mapa completo, magics `CRSH`/`FFC1`/`DBG1`/`JAR1`/`PAN5`/`SET4`/`PER5`/`FUN*` y compatibilidad SysEx 0x14 (96 B, `CRSH`) conservados. NOINIT 11 840/15 696 (3 856 libres).
- RAMTEXT: reach 8 152 -> 8 288 B (piso 8 192) sin mover funciones ni caps; `.ram_text`+`.c1_text` 3 904/4 976 B. XIP 580 428/584 306 (3 878 libres); `graph (the pages)` 120 022/120 064; `fx + slicer` 26 848/26 880 (+52 autorizado); `core + unattributed` 47 356/47 360; `.data+.bss` 86 752/98 304; LOWBUF 26 332/32 768; POOL 308 020/320 512. Run AC791N 53115050930, commit `f0f2bf33`; margin_gate 0 fallos, sin mover caps, pisos, reservas ni umbrales.
- DMA/buffers: prueba nueva `dma_buffers()` en `tests/audio_test.c` (alineacion 4, tamano `2*HALF_WORDS`, canarios por mitad sin solapamiento, contadores y limpieza de `audio_init`); ack antes de render, `late`/`audio_lost` y golden P0 conservados.
- ABOUT: titulo `AUDIO + BUFFERS`, fila viva `RENDER n% OK/HIGH` o `RENDER -- WAIT`, fila acumulada `MAX m%  DMA LATE l  VOICES CUT v` solo con `load_diag.valid`, y estados `DSP CORES 2 (RUNNING)` / `DSP CORE 1 (...)`; prueba `qg_about_load()` ampliada para `valid=0` sin fuga de telemetria vieja.
- Pixeles: baseline rebasado desde el runner `ubuntu-24.04` (run 53111985062; 62 frames cambiados, 0 desaparecidos, 0 nuevos, 7601 totales); snapshot XIP rebasado desde el ELF final (`.text` 577 532, XIP libre 3 878 sobre el objetivo 3 072 y piso 2 304; motivo de `under_ideal` 218 registrado en el snapshot).
- Documento: `docs/PHASE05_NOINIT_RAMTEXT_DMA.md`. DMA/ISR reales, underruns, watchdog y la FM-1 siguen NO MEDIDOS; no se flasheo ninguna unidad.

- Presupuesto de voces: `trk_all_off()` ya no devuelve a release las voces en fade (`stage 4`); el stress con 12 voces y cambios de preset deja de saltar a 15. `voice_live` se mantiene cuando `lofi_amp`/`drum_amp` terminan una voz.
- Overflows reales corregidos: preview WTABLE HOLD (`wt_chr_samp`) usa la misma division exacta que el render; el ancho M/S de `master_out()` usa `mw_mul15()` sin salir de `int32_t`.
- MIXER: nueva fila con carga real de voces (`VOICES n/12`) y `LIM` desde `fx_lim_env() > FX_LIM_T` (18000), con redraw por `hv_view_sig` sin `ui.force`.
- Tests nuevos: `mix_feedback_test` (pixeles y firma) y `p0_stability_matrix_test` (golden 384 bloques hash 246aaa43de1494eb; 12000 bloques, 16852 note-ons, max 12 voces, pico 20474, RMS 6792, DC -2, 0 clips, limitador 11939 bloques; DRUM-X aislado) en suite normal y ASan/UBSan.
- Documentos: `docs/P0_FULL_STABILITY_STRESS.md` y `docs/P0_FINAL_PHYSICAL_VALIDATION.md`. La validacion fisica A-E, DMA/ISR reales, watchdog y underruns en la FM-1 quedan NO MEDIDOS: no hay unidad conectada ni autorizacion de flasheo; no se flasheo ninguna FM-1.

## v3.7.1 — release notes

P0 FASE 3/5, parche de diagnostico y contexto (sin afirmar causa fisica resuelta):

- La excepcion de CPU (vector 1) sin bits de causa se nombra `CPU EXCEPTION`, no `INTERRUPT`; una IRQ
  adjunta (por ejemplo vector 24) sigue siendo `INTERRUPT`. Los bits de causa conservan su prioridad.
- La fila `C1` de la pagina roja muestra `ISR` tambien cuando el registro conserva `FM1_CR_INISR`
  (excepcion de CPU ocurrida dentro de una ISR), no solo por el bit de audio; reutiliza el texto
  existente y no anade filas ni `.noinit`.
- Se verifica en Fase 3 el contrato de render sin flash/`proj_scratch` corregido en Fase 2
  (`render_flash_test.py`, `p0_v3630_sequence_test.py`) y la captura FULL cruda de 28 B de v3.7.0
  (`SF/RX/RE/L0/L1`).
- Tests actualizados: `crash_record_test.c`, `crash_report_test.c`, `crash_part_ctx_source_test.py`.
- Recursos AC791N (run 53073157803): `graph (the pages)` 120 058/120 064 (6 B libres), `core +
  unattributed` 47 356/47 360 (4 B), XIP 580 308/584 306 (3 998 libres, 98 bajo ideal aceptado),
  NOINIT 11 840/15 696, RAM/POOL/LOWBUF/RAMTEXT verdes. Sin mover caps, pisos ni reservas.
- Documento: `docs/P0_V3630_ROOT_FIX.md`. La causa fisica del fetch rechazado en `isr_timer5+2` sigue
  no demostrada; el timeout DMA de `fm1_lcd_wait` sigue documentado sin corregir. La FM-1 no se flasheo.

## v3.7.0 — release notes

Fase forense P0 del PC repetido 0x0207330C (v3.6.30/v3.6.31): informe docs/FORENSICS_REPEATED_PC_0207330C.md con ELF/MAP/DIS exactos, PC = isr_timer5+2 (instruccion valida, misma direccion y bytes en ambos builds), RETS en contextos distintos (v3.6.30 lcd_sync+0x16; v3.6.31 fm1_alnk0_irq+0x18 con ISR activo), TR/PV/CA demostrados (PV = .noinit viejo en POWER-ON, no incidente actual), causa raiz fisica no demostrada y ninguna afirmacion de hardware. Captura FULL corregida: fm1_fc_t de 28 B en .noinit copia antes de pisar icfg/etm el SFC_CON crudo, rete/retx y PC_LIMIT0_L/H; pagina 2 muestra SF/RX/RE/L0/L1 solo con magia y count actuales; --allow-growth NOINIT=28 sin mover caps, pisos ni reservas. AC791N run 53058480606: NOINIT 11840/15696 (3856 libre), XIP 580296/584306 (4010 libre), core + unattributed 47356/47360 (4 libre), graph pages 120040/120064 (24 libre), RAMTEXT reach 8336, RAM/POOL/LOWBUF verdes. Host focal verde; FM-1 no flasheada. La instrumentacion es la prueba para el proximo incidente.

## v3.6.32 — barras de HOME 1/5 con companding raiz cuadrada para niveles bajos (5%: 12 -> 55/255; 75%: 191 -> 220/255; headroom 12000 y release 1/2 por frame); gw_isqrt bitwise de 8 iteraciones libera CPU de render; lcd_small 64 -> 16 B libera 48 B de RAM (.bss 85904 -> 85856, RAM libre 11504 -> 11552); XIP 580104 (4202 libres), reach 8520, topes verdes; snapshot XIP del run 53039585363; pendientes P0 de render y target cerrados; tests ui_test/home_viz, p0, render, panel y target CI verdes; la FM-1 no se flasheo.

barras de HOME 1/5 con companding raiz cuadrada para niveles bajos (5%: 12 -> 55/255; 75%: 191 -> 220/255; headroom 12000 y release 1/2 por frame); gw_isqrt bitwise de 8 iteraciones libera CPU de render; lcd_small 64 -> 16 B libera 48 B de RAM (.bss 85904 -> 85856, RAM libre 11504 -> 11552); XIP 580104 (4202 libres), reach 8520, topes verdes; snapshot XIP del run 53039585363; pendientes P0 de render y target cerrados; tests ui_test/home_viz, p0, render, panel y target CI verdes; la FM-1 no se flasheo.

## v3.6.31 — barras del grafico superior de HOME mas dinamicas: escala 9000 -> 12000 (sin saturar en 255) y release 1/2 por frame con llegada exacta (test_home_viz verde); cache de rampas rc de .bss a .pool libera 1688 B de RAM (RAM libre 9816 -> 11504 B, .bss 87592 -> 85904 B; POOL libre 12492 B, +280 sobre baseline; XIP 4234 B, graph (the pages) 119854/120064 sin cambio); baseline de pixeles actualizado para los 300 frames de HOME/overlays (7601 frames, 0 gone, 0 new); pendientes 1-3 de PHASE04 cerrados

barras del grafico superior de HOME mas dinamicas: escala 9000 -> 12000 (sin saturar en 255) y release 1/2 por frame con llegada exacta (test_home_viz verde); cache de rampas rc de .bss a .pool libera 1688 B de RAM (RAM libre 9816 -> 11504 B, .bss 87592 -> 85904 B; POOL libre 12492 B, +280 sobre baseline; XIP 4234 B, graph (the pages) 119854/120064 sin cambio); baseline de pixeles actualizado para los 300 frames de HOME/overlays (7601 frames, 0 gone, 0 new); pendientes 1-3 de PHASE04 cerrados

## v3.6.30 — graph: helpers de clamp de un argumento y p127 en las páginas; graph (the pages) 120060 -> 119854 B (210 B libres, cap 120064 sin tocar), XIP imagen 580072 B (4234 libres, .text 577176), render/goldens sin cambios (7601 frames, 0 changed); baseline de píxeles de 6c9d104e

graph: helpers de clamp de un argumento y p127 en las páginas; graph (the pages) 120060 -> 119854 B (210 B libres, cap 120064 sin tocar), XIP imagen 580072 B (4234 libres, .text 577176), render/goldens sin cambios (7601 frames, 0 changed); baseline de píxeles de 6c9d104e

## v3.6.29 — FASE 4/16 POOL/LOWBUF: OTA staging en main_scratch (-1968 B POOL), scope_snap en main_scratch (-512 B LOWBUF), lámpara FX RACK con estado activo; tests/pool_lowbuf_test.py; documento docs/PHASE04_POOL_LOWBUF.md. POOL libre 12192 -> 14176 B, LOWBUF libre 5924 -> 6436 B, XIP libre 4010 B (86 bajo ideal), RAM 9836 B; caps y gates verdes.

FASE 4/16 POOL/LOWBUF: OTA staging en main_scratch (-1968 B POOL), scope_snap en main_scratch (-512 B LOWBUF), lámpara FX RACK con estado activo; tests/pool_lowbuf_test.py; documento docs/PHASE04_POOL_LOWBUF.md. POOL libre 12192 -> 14176 B, LOWBUF libre 5924 -> 6436 B, XIP libre 4010 B (86 bajo ideal), RAM 9836 B; caps y gates verdes.

## v3.6.28 — FASE 4/16: param_desc_t de 12 a 7 B (blob de etiquetas y tabla de nombres) y cierre de la Fase 3/16. XIP libre 3358 -> 4122 B (ideal 4096 alcanzado, imagen 580948 -> 580184 B, .text 578052 -> 577288 B), sin tocar caps ni prestaciones; RAM libre 9836 B, POOL 12192 B, LOWBUF 5924 B. Documento docs/PHASE04_PARAM_DESC_XIP.md.

FASE 4/16: param_desc_t de 12 a 7 B (blob de etiquetas y tabla de nombres) y cierre de la Fase 3/16. XIP libre 3358 -> 4122 B (ideal 4096 alcanzado, imagen 580948 -> 580184 B, .text 578052 -> 577288 B), sin tocar caps ni prestaciones; RAM libre 9836 B, POOL 12192 B, LOWBUF 5924 B. Documento docs/PHASE04_PARAM_DESC_XIP.md.

## v3.6.27 — FASE 3/16: RAM/stack real (RAM libre 9816 B, XIP libre 3358 B, peor pila 5512 B): arenas 1200/92 con align 4, seq_tool_apply con un temporal y EUCLID in-place, MIXER con voces N/12 sin buffers, arreglo div 0..9 de Fase 2; docs/PHASE03_RAM_STACK.md; pendientes fisicos [NO MEDIDO]

FASE 3/16: RAM/stack real (RAM libre 9816 B, XIP libre 3358 B, peor pila 5512 B): arenas 1200/92 con align 4, seq_tool_apply con un temporal y EUCLID in-place, MIXER con voces N/12 sin buffers, arreglo div 0..9 de Fase 2; docs/PHASE03_RAM_STACK.md; pendientes fisicos [NO MEDIDO]

## v3.6.26 — FASE 2/16: optimizacion XIP real libera 252 B (XIP libre 3326 B, imagen 580980 B) con deduplicacion de tablas constantes, fin de enum_orig y formato mas barato; EDIT DEST/LFO DEST muestra valor actual y rango min/max con resaltado del knob; snapshot XIP actualizado; pendientes fisicos [NO MEDIDO]

FASE 2/16: optimizacion XIP real libera 252 B (XIP libre 3326 B, imagen 580980 B) con deduplicacion de tablas constantes, fin de enum_orig y formato mas barato; EDIT DEST/LFO DEST muestra valor actual y rango min/max con resaltado del knob; snapshot XIP actualizado; pendientes fisicos [NO MEDIDO]

## v3.6.25 — FASE 1/16 cierre: limpieza de modulos NTRK/NPART redundantes libera 416 B de XIP y 408 B de reach (XIP libre 3074, graph pages 236 libres, graph+seq 308); snapshot XIP actualizado; ABOUT sin cambios; pendientes fisicos [NO MEDIDO]

FASE 1/16 cierre: limpieza de modulos NTRK/NPART redundantes libera 416 B de XIP y 408 B de reach (XIP libre 3074, graph pages 236 libres, graph+seq 308); snapshot XIP actualizado; ABOUT sin cambios; pendientes fisicos [NO MEDIDO]

## v3.6.24 — FASE 1/16: ABOUT AUDIO LOAD separa NOW de PEAK/LATE/SHED con barra de margen; baseline AC791N, forense v3.6.17 y snapshot XIP

FASE 1/16: ABOUT AUDIO LOAD separa NOW de PEAK/LATE/SHED con barra de margen; baseline AC791N, forense v3.6.17 y snapshot XIP

## v3.6.23 — FASE 7/8: optimizacion estructural del arranque de presets (mapa legacy generado en build)

### Fase 8/8 — integracion total, validacion y cierre de campana (2026-12-30)

Informe completo en docs/FASE_8_INTEGRACION_FINAL_2026-12-30.md. Revision de commits, issues, PRs, TODO/FIXME, docs, workflows, manifiestos, versiones, artefactos, instalador, sitio, Firmware Hub y emulador/WASM: sin TODO/FIXME reales; unico issue abierto #113 (sin proyecto original ni captura fisica; mitigado y cubierto con load_draw/load_fuzz ASan/UBSan); PRs abiertos: ninguno. Corregidos dos pendientes documentales: encabezado de docs/VALIDATION_MATRIX.md (seguia en v3.4.45) y aritmetica de RAM en docs/FASE_7_8 (libre +44 B, no +64 B: 88 680->88 636 B, 9 624->9 668 B). Sin cambio de firmware, DSP, paquete, sitio ni version: la release final 3.6.x sigue siendo v3.6.23 (tag bdaf8f87, 5 assets, fwsc SHA-256 7afce24a...b268). Automatizadas al mismo arbol: host tests/ASan/UBSan (run 52833287654 en 0b0c0535), target AC791N 52833287656, emulator 52833287605, release package 52833287593, coherence/tag/pages sobre c70329cd; locales: resource/budget/margin/xip/image layout/stack scan, manifest, coherencia, sitio, Hub, instalador, emulador WASM, backup, UI pixels 7 601. Seis pistas sigue en cuarentena en firmware (faltan ~4 246 B para el piso XIP; bloqueo explicado). Validacion fisica FM-1 [NO MEDIDO] en todos los puntos.

FASE 7/8: optimizacion estructural del arranque de presets (mapa legacy generado en build)

presets_pack_init() decodificaba los 319 records del pack O(n^2) solo para obtener el bit legacy que usan las listas. tools/gen_preset_pack.py emite ahora PRESET_LEGACY (40 B) desde las tablas y el firmware lo enlaza como constante; el arranque solo copia los 319 nombres. HOST: voices_boot ~1.3 ms -> ~0.2 ms. ELF AC791N (02825e77): .text 578672 -> 578536 (-136 B), presets_pack_init 172 -> 78 B, .bss 87784 -> 87740 (-44 B), XIP libre 2738 -> 2874 (+136 B, piso 2304). Sin cambios de audio, motores, presets, voces, FX, UI, controles, formato de proyecto ni budgets; blob empaquetado identico (7245 B); payload_fill/preset_take sin cambios (poda descartada por medicion HOST). Snapshot XIP rebasado desde el ELF de target run 52826562174; target_budget, xip_gate, memory_layout e irq_pairs verdes. Informe en docs/FASE_7_8_OPTIMIZACIONES_2026-12-30.md. Validacion fisica FM-1 [NO MEDIDO].

## v3.6.22 — FASE 6/8: GLOB > LENGTH con LINK (G_GLEN) vincula la longitud global a los patrones sin destruir sus longitudes propias, que se recuperan al volver a 0; PATTERN LEN, grid y STRETCH/REPEAT siguen el global mientras está vinculado; persistencia compatible en el byte libre 65 del proyecto (proyectos viejos cargan con LINK 0). Cierre de memoria: glen_sync fuera del inline, % NTRK redundantes recortados, RAMTEXT +32 B (mismo fin): XIP 581 568 (2 738 libres), RAMTEXT 3 904/4 976 (1 072 libres), reach 8 244 (+52), RAM 9 624 libre, LOWBUF 5 924 libre, storage+ota 20 074/20 224. Tests HOST: pattern_len, project, backup, ui_test completo verdes; target AC791N de 7b83fa1e verde. docs/FASE_6_8_LONGITUD_GLOBAL_2026-12-30.md. Validación FM-1 [NO MEDIDO].

FASE 6/8: GLOB > LENGTH con LINK (G_GLEN) vincula la longitud global a los patrones sin destruir sus longitudes propias, que se recuperan al volver a 0; PATTERN LEN, grid y STRETCH/REPEAT siguen el global mientras está vinculado; persistencia compatible en el byte libre 65 del proyecto (proyectos viejos cargan con LINK 0). Cierre de memoria: glen_sync fuera del inline, % NTRK redundantes recortados, RAMTEXT +32 B (mismo fin): XIP 581 568 (2 738 libres), RAMTEXT 3 904/4 976 (1 072 libres), reach 8 244 (+52), RAM 9 624 libre, LOWBUF 5 924 libre, storage+ota 20 074/20 224. Tests HOST: pattern_len, project, backup, ui_test completo verdes; target AC791N de 7b83fa1e verde. docs/FASE_6_8_LONGITUD_GLOBAL_2026-12-30.md. Validación FM-1 [NO MEDIDO].

## v3.6.21 — cierre 10/10: release con el árbol de pruebas corregido (GOLDEN_UPDATE solo con 1, golden del runner Linux, seis pistas en cuarentena y pruebas de FX/proyecto). Sin cambios de audio, motores, UI ni DSP: mismo firmware funcional de cinco partes, ahora con el builder atestiguado en condiciones de pasar.

cierre 10/10: release con el árbol de pruebas corregido (GOLDEN_UPDATE solo con 1, golden del runner Linux, seis pistas en cuarentena y pruebas de FX/proyecto). Sin cambios de audio, motores, UI ni DSP: mismo firmware funcional de cinco partes, ahora con el builder atestiguado en condiciones de pasar.

## v3.6.20 — FASE 8/10: cambio de tempo interno en marcha. Mover BPM mientras el transporte suena no reescalaba la fase de lo que cuenta muestras al ritmo del beat (solo el reloj MIDI externo lo hacía): al bajar 120→60 a mitad de un paso de 1/16 el paso siguiente llegaba a los 8256 muestras en vez de ~5512, la compuerta de la nota seguía la medida vieja (corte a 32 muestras del cambio en vez de ~2701) y el ARP esperaba 8256 en vez de ~5512; al subir 60→120 el paso siguiente arrancaba de golpe en la posición vieja (56 muestras en vez de ~2756). `tempo_rescale()` (firmware/src/midi_clock.c) reescala en Q12 `seq_pos`, `seq_off`, `arp_pos`, `arp_off`, `beat_pos` y `clk_pos`; lo usan el BPM interno (events_block al detectar el cambio de BPM con el transporte andando) y el reloj externo (midi_clock_pulse, que tenía su copia). Sin campos nuevos de canción ni cambios de formato; solo 1 byte (`bpm_prev`) junto a los `uint8_t` del secuenciador. Probado en HOST con `tests/tempo_live_test.c` (4 checks, rojo antes del arreglo y verde después); `timing_fidelity`, `timing_out` y el resto de la batería de secuenciador y MIDI verdes. `docs/MUSICAL_QUALITY_TIMING_AUDIT.md`.

## v3.6.19 — FASE 2/3 P0: la captura PART ya no se pierde por un SFC ocupado en un instante. El bloque RAM espera (acotado, 20 000 vueltas) a que el bit 31 de SFC_CON se limpie y aplica el mismo test de siempre antes de llamar al tail XIP; guarda el contexto de ISR en el bit 7 de nested (INISR, desde ssp=f[23]), rete y retx en etm[1]/etm[2] (f[17]/f[18], que el marco ya guardaba y el registro descartaba), el SFC_CON crudo en icfg (el tail lo pisa con fm1_dbg_pack como hasta ahora) y conserva INISR al reescribir nested. Sin campos nuevos: 96 B, protocolo 0x14. La página del crash no se toca: graph (the pages) tenía 12 B libres y las dos formas medidas costaban +200 y +144 B (120282 y 120206 de 120064); tools/fm1_crash.py dice qué palabras de un PART son de este incidente. La causa raíz del fetch rechazado de v3.6.17 sigue sin demostrar (H1/H2): este cambio garantiza que el próximo registro la nombre. Medido en AC791N: XIP 581412 (+72), RAMTEXT 3904 (+56), reach 8344, módulos ok. Tests HOST nuevos: crash_part_ctx (16 checks, segundo fault en 19 puntos de captura) y crash_part_ctx_source (18 checks). docs/FASE2_P0_CAPTURE_PART_2026-12-30.md.

FASE 2/3 P0: la captura PART ya no se pierde por un SFC ocupado en un instante. El bloque RAM espera (acotado, 20 000 vueltas) a que el bit 31 de SFC_CON se limpie y aplica el mismo test de siempre antes de llamar al tail XIP; guarda el contexto de ISR en el bit 7 de nested (INISR, desde ssp=f[23]), rete y retx en etm[1]/etm[2] (f[17]/f[18], que el marco ya guardaba y el registro descartaba), el SFC_CON crudo en icfg (el tail lo pisa con fm1_dbg_pack como hasta ahora) y conserva INISR al reescribir nested. Sin campos nuevos: 96 B, protocolo 0x14. La página del crash no se toca: graph (the pages) tenía 12 B libres y las dos formas medidas costaban +200 y +144 B (120282 y 120206 de 120064); tools/fm1_crash.py dice qué palabras de un PART son de este incidente. La causa raíz del fetch rechazado de v3.6.17 sigue sin demostrar (H1/H2): este cambio garantiza que el próximo registro la nombre. Medido en AC791N: XIP 581412 (+72), RAMTEXT 3904 (+56), reach 8344, módulos ok. Tests HOST nuevos: crash_part_ctx (16 checks, segundo fault en 19 puntos de captura) y crash_part_ctx_source (18 checks). docs/FASE2_P0_CAPTURE_PART_2026-12-30.md.

## v3.6.18 — FASE 12/12: el EQ de master y M-WIDTH ya viajan con el proyecto. Se guardaban nunca: `project.c` empaquetaba los 27 globales del encabezado, el bloque de la capa de FX y el bloque `SL` del slicer, y los cinco globales del EQ de master y del ancho estéreo (`G_EQMODE`, `G_EQFREQ`, `G_EQGAIN`, `G_EQQ`, `G_MWIDTH`) quedaban fuera, así que cargar cualquier proyecto los devolvía a su valor por defecto: el EQ apagado y M-WIDE en 64. Ahora hay un bloque opcional `'E' 'M'` de 7 bytes (2 de marca y 5 valores sesgados +64) al final de la cadena, después de `'M' 'X'`: un proyecto que no los tocó no escribe bloque y queda byte a byte como antes, y un firmware anterior ignora lo que sigue a la matriz. Un proyecto sin el bloque carga sus valores por defecto, como antes. Probado en HOST (`tests/project_test.c`: ida y vuelta de modo, frecuencia, ganancia, Q y ancho; los valores por defecto no escriben bloque; el bloque cuesta 7 bytes empaquetados) y contra los tests de proyecto que lo incluyen (editor, backup, persistencia, storage, movimiento, robustez, hold). `docs/FINAL_12_PHASES_STABILITY_OPTIMIZATION.md` cierra la campaña de doce fases.

## v3.6.17 — P1 fase 11/13: la ventana más apretada pasa de `.bss` a `.noinit`. v3.6.15 liberó 7 680 B de `.noinit` y los dejó sin usar, mientras `.bss` seguía siendo la ventana más justa del mapa (5 836 B sobre su piso de 4 096). La segunda imagen fría de proyecto (`proj_slot_cold2`, 3 840 B) ya no vive en `.bss`: pasa a `.noinit`, donde hay 7 724 B libres. No cambia lo que el firmware recuerda: un slot es un caché y cada lectura lo valida con `proj_import()` (magia, tamaño, hash, cadena y movimiento), y `live.dirty` sigue en `.bss`, que el arranque pone a cero — una imagen sin guardar nunca se escribió de vuelta desde RAM, ni antes ni ahora. Las dos imágenes de la sesión ya estaban en `.noinit` desde v3.6.15. Medido en el build de destino: `.bss` 91 592 → 87 752 B (RAM libre 5 836 → 9 676), `.noinit` 7 972 → 11 812 de 15 696 (quedan 3 884), XIP sin cambio. `tests/memory_layout_test.py` fija el reparto nuevo: dos imágenes en `.noinit`, una más en `.noinit` desde esta versión, una en `.pool`, y ningún `proj_slot[` suelto. El mapa completo, las pilas medidas y lo que queda en cada ventana están en `docs/PHASE11_MEMORY_NOInit_REBALANCE.md`.

## v3.6.16 — P1 fase 7/13: la recuperación de core 1 deja de ser invisible. `fm1_mc_revive()` devuelve core 1 tras una pérdida y hasta ahora no dejaba rastro de cuántas veces: `fm1_mc_revs`, un byte escrito sólo donde un arranque contesta 1, cuenta recuperaciones (nunca intentos) y la consola lo publica como `cpu2_revives`, al lado de las demás cifras del segundo core. No entra en ABOUT: la fila medida cuesta +28 B sobre `graph (the pages)`, que está exactamente en su cap de 120 064 B. `tools/fm1_soak.py` añade `since_prev_s` a cada lectura para separar un hueco del host de un cuelgue de la unidad. La auditoría completa de las rutas de flash, XIP, esperas, core 1, watchdog y captura sin pantalla está en `docs/PHASE7_FLASH_MULTICORE_STABILITY.md`: siete clases de fallo, cada una con su detector y su evidencia, el riesgo residual del hold de silicio escrito sin disimulo, y el procedimiento de soak físico listo. Ningún timeout, periodo ni alimentación de watchdog se tocó. El cuelgue de 90 minutos **no** está declarado resuelto: no hay firmware validado en la unidad.

## v3.6.15 — Fase 6/12: la ventana más apretada respira. `.noinit` estaba en 15 652 de 15 696 B y `proj_slot` (cuatro imágenes de proyecto de 3 840 B) ocupaba 15 360 de eso, mientras `.bss` y `.pool` tenían miles de bytes libres. Las cuatro imágenes no tienen por qué vivir en la ventana que está llena: las dos que usa la sesión quedan en `.noinit` (un reinicio suave no relee nada) y las dos frías pasan a `.bss` y `.pool`, donde un reinicio cuesta una lectura de 3 840 B de flash — lo mismo que `persist_boot()` ya hace con una imagen cuyo hash no cierra. La flash es la fuente de verdad y esto es un caché: `live.dirty` vive en `.bss` y el arranque lo pone a cero, así que una imagen sin guardar nunca se escribía de vuelta desde RAM aunque sobreviviera en `.noinit`. `proj_slot` deja de ser un arreglo: `proj_slot_at(k)` es la tabla de las cuatro y `(k & 3u)` mantiene todo acceso dentro. Resultado: **`.noinit` pasa de 44 B libres a 7 724 B** (‑7 680 B usados), medido en el build de destino; el código no crece (la tabla es más barata que la aritmética del índice). Las ocho suites de persistencia y UI en host quedaron verdes, incluida la de corte de energía (`persistence_test`), y el test de layout fija el reparto: dos en `.noinit`, una en `.bss`, una en `.pool`, y ningún `proj_slot[` suelto.

## v3.6.14 — perder core 1 deja de ser para siempre. `fm1_mc_wait()` da el segundo core por perdido a los 8 ms (o ante una lectura mala o un fault) y **nadie volvía a llamar a `fm1_mc_start()`**: un solo bloque lento —un autoguardado, una ventana de flash, un preset que recarga un banco— dejaba todas las pistas, los buses y la UI en una CPU hasta apagar la unidad, y el watchdog no lo veía porque el lazo principal seguía alimentándolo. Ahora `fm1_mc_revive()` (hal/fm1_multicore.h) reintenta el arranque desde el lazo principal cada 240 pasadas del lazo (~4 s), sólo mientras hay una pérdida registrada; cuenta sus propias llamadas y no lee ningún reloj, porque `felucca_dbg` no existe en la compilación `FELUCCA_FLASH=0` (el target lo dijo: `use of undeclared identifier` en `fx.c`) y un `static uint32_t` nuevo no cabía en la instantánea de `.bss`, y limpia la marca cuando el arranque contesta 1: MENÚ > ABOUT vuelve a decir CORES 2 y las pistas regresan al segundo core en el bloque siguiente. La llamada está en `fx_rev_service()`, que el lazo ya ejecuta cada pasada, y nunca en el ISR de audio (`fm1_mc_start` espera hasta 20 ms). `tests/mc_revive_test.c` corre la máquina de estados del mailbox en un host: hace fallar `fm1_mc_wait` con un trabajo que no vuelve, muestra que mil pasadas no lo recuperan, y que la vuelta acotada sí; antes de este cambio el archivo no compila. La sección 5 de `docs/CRASH_90MIN_ROOT_CAUSE.md` deja de decir "medido y no entregado": entra con la tabla de tamaño del gate. Fase 3/12, optimización 1/7: el bloque entró porque `core + unattributed` recuperó 66 B reales (47 372 → 47 306, 54 libres contra el cap) al unir dos copias del mismo texto en `param_format` — `fmt_plus` para F_BIPCT y F_SEMI, `fmt_hz` para F_LFOHZ y F_CHHZ, mismo texto y mismas unidades. El costo de la vuelta es de `fx + slicer` (26 744 → 26 788, +44 B declarados; el cap de 26 880 queda con 92 B libres). Cifras finales del ELF AC791N de `1c41f407`, en `docs/OPTIMIZATION_XIP_PHASE3.md`: XIP 581 072 de 584 306 (**3 234 B libres**, 930 sobre el piso de 2 304), `core + unattributed` 47 306 (54 libres), `fx + slicer` 26 782 (98), `ui (the rest)` 133 114, `voice + mod` 17 574. En la misma fase se arreglaron cuatro gates que estaban rojos por medidas viejas: `mc_wait_bound_test.py` leía el stub de host en vez del brazo de la unidad, `target_budget.txt` seguía con `dx_run_sn` en 275 desde que la fase de DRUM lo subió a 371, `build/snap_rebase.py` rechazaba un símbolo de 1 B que cabe en el relleno de `.bss` (y fallaba sin la clave `xip`), y `watchdog_marks_test.py` miraba el primer `for (;;)` del header, que desde la fase 2/12 es el del stub de host. `graph (the pages)` queda **exactamente en su cap, 0 B libres**: su código es todo vivo (0 B de funciones duplicadas, ninguna ventana de 32 B repetida dentro del módulo, las dos funciones sin referencia en el desensamblado se llaman desde tablas de páginas) y el des-enlazado de `emb_heat`/`emb_mix` dio el mismo ELF byte a byte, así que se revirtió. Es la primera tarea de la fase siguiente.

## v3.6.12 — Fase 5/10: DRUM deja de preguntar por una división lo que ya sabe, y su coste por bloque queda medido. `dv_kb(tau)` -- una división de 32 bits y una serie de cuarto orden -- se llamaba cuatro, cinco o hasta seis veces por bloque y por golpe sonando, siempre con las mismas constantes: 1.5 ms de un golpe chokeado, 3 y 3.5 ms de un SNAP, 4 ms del envelope de pitch, 10 ms de la octava de abajo de un SNARE, 2.5 ms de cada golpe de una ráfaga CLAP. Ahora el motor lleva esas respuestas (`DV_K1500` … `DV_K10000`) y `drumx_test` comprueba cada una contra `dv_kb()`, así que editar la función sin tocar la tabla falla el test. Además, en CLASSIC el ruido reusa el decaimiento de la amplitud cuando el tau es el mismo (todos los modos salvo SNAP): una división menos por bloque. Divisiones por bloque y por golpe: `dx_run` de 3–4 a 2–3, `dx_run_sn` de hasta 6 a 2. El sonido no cambia: los valores son los mismos números, y los tests de host (drumx, audio) pasan. En el FM-1 pesa más que en este host, porque `pi32v2` no tiene división en hardware; el conteo estático del ELF lo dirá. Medida nueva: `tests/drum_bench` (HOST x86-64, ns por bloque de 32 muestras, kit sonando): kick 10 517/10 005 → 9 698/9 626, clap 11 096/10 274 → 9 962/9 549, hat cerrado 8 376/8 933 → 8 027/8 186, rim 9 082/8 641 → 8 139/8 383, los ocho carriles 18 101/16 725 → 16 237/15 886 (≈ −5 %, con el ruido del host en ±8 %; tom y bell quedan dentro de ese ruido). Informe: `docs/FASE5_DSP_2026-12-29.md`.

## v3.6.11 — Un solo parser para las tres herramientas de pila, DRUM medido contra el deadline, y el contador de racha medido y retirado. Sin cambio funcional de firmware: el binario es el de v3.6.10 salvo el número de versión, y los topes de módulo quedan como estaban.

**Pila, una sola verdad.** `tools/stack_worst.py`, `stack_depth.py` y `stack_scan.py` tenían tres parsers y daban 4 288 B contra 7 632 B sobre el mismo `felucca.dis`. La causa: `stack_worst` cortaba la función en cada etiqueta, y `edit_param` (7 040 B) tiene una tabla de salto en el medio que la dejaba en 20 líneas, con lo que se perdían las llamadas que vienen después. Ahora `tools/stack_parse.py` es el único modelo —fronteras por tabla de símbolos del ELF, marco = prólogo hasta la primera llamada, aristas resueltas por dirección, y un valor calculado con un corte de recursión que no se memoriza— y las tres dicen **7 636 B** sobre el mismo listado. `tests/stack_tools_agree_test.py` falla si vuelven a discrepar, y trae control negativo: la regla vieja tiene que seguir dando el número equivocado (28 contra 44) en el fixture, o el fixture ya no reproduce el defecto. El gate de CI sigue en 54 % de usuario y 16 % de supervisor anidado.

**DRUM contra el deadline.** Conteo estático del ELF sobre el camino por bloque: `BLOCK_PATH` 8 270 de 8 305, `DRUM_PATH` 997 de 1 001, `dx_run` 427, `dx_run_sn` 270, `drum_mix` 123, `drum_out` 18. El único caso que parecía corrupción —una nota CLASSIC sonando con el kit cambiado a CLAP, donde `dx_run_sn` divide por `v->gap` y `gap` vale 0— **no lo es**: la guarda `v->age < 2u * v->gap` no se cumple. Queda como test permanente en `drumx_test`. Informe: `docs/CPU_UNDERRUN_DRUM_FORENSICS.md`.

**El contador de racha no entra, y está medido.** `late` es un total y no distingue un pico de carga de una corriente que se quedó atrás. Se escribió el máximo de mitades tardías consecutivas y `target build` lo rechazó en tres formas: campo en `.noinit` con función en `.ram_text` (+22 B en `core`, +26 B en `graph`), campo en `.bss` con la misma función (idéntico) y las líneas en línea dentro de `audio_diag` (+58 B en `core`, +26 B igual en `graph`). Ningún tope se mueve y ningún umbral se afloja: se retira, con la tabla de las tres mediciones en el informe.

## v3.6.10 — El aviso de arranque seguro vuelve, porque ahora sobra el lugar que le faltaba. El `SAFE BOOT` por `ui_message` se había quitado el 2026-12-26 (commit `1499a848`) porque el texto y su llamada ponían `voice + mod` 8 B sobre un tope sin `--allow-growth`; el módulo medía 15 408 de 15 400 y no había con qué pagarlo. La corrección del medidor de v3.6.9 re-basó los diez topes sobre la medida real y ese módulo quedó en 17 462 con 202 B libres, así que los 28 B que costaba el aviso entran con margen y la unidad que arranca en sus valores por defecto después de un fallo vuelve a decir por qué, en vez de sólo estar encendida. La condición es la misma de antes: `boot_safe`, con el cuadro del arranque ya en la pantalla. Nada más cambia: ni el registro de 96 B, ni `.noinit`, ni los gates. En el mismo tramo se publica el censo de recursos que la próxima fase necesita (`tools/param_desc_census.py`): **188 descriptores de parámetro a 12 B, 752 B de palanca** al pasar a 8 B con un bloque de etiquetas y una tabla de nombres (166 de esos descriptores viven en `params.c`), y el dato que ordena el trabajo: liberar `core` no descongestiona `graph`, que es donde las puertas de UI que se sacaron por bytes necesitan su sitio. Medido en host antes de publicar: `coherence_check.py` verde y la suite de host completa; el ELF AC791N de este commit dice los bytes y ningún tope, piso ni reserva se movió.

## v3.6.9 — El presupuesto por módulo deja de mentir: el medidor no veía las definiciones `noinline`. `tools/budget.py` atribuía cada función a su archivo con una expresión regular que una macro se tragaba: desde un `#define` cuyo nombre no está en la tabla de símbolos, la búsqueda corría hasta la llave del cuerpo de la función siguiente y la consumía, así que `finditer` seguía después de ella. Medido en el ELF de `9c6f08ed`: **121 de 1 586 funciones y 13 268 B** de `seq.c`, `drumx_voice.c`, `eng_lofi.c`, `ui_graph.c`, `ui_being.c` y otros se cobraban a `core + unattributed`, y por eso solo ese módulo podía fallar, con −64 B que ningún recorte de código cerraba. Tres pasadas nuevas (`DEF_LINE`, `DEF_LINE_NL` y una búsqueda anclada por nombre para las firmas que ocupan varias líneas) dan el dueño verdadero; los bytes de XIP no se movieron: imagen 580 964 de 584 306, 3 342 libres, piso 2 304. Con el dueño verdadero los módulos miden: ui 133 236, graph 120 058, graph + sequencer 71 564, core + unattributed 47 334, engines 30 580, fx + slicer 26 744, storage + ota 19 802, voice + mod 17 462, usb + midi 4 160, libc 330, y los diez topes se re-basan en esa única medida (cada uno es su número redondeado a los 256 B siguientes, nunca más de 255 B por encima de lo que gasta): siete módulos estaban por encima de su tope sin que se viera. El gate queda en 0 fallos, `tests/margin_gate_test.py` sigue verde contra las dos imágenes reales. Además, en el mismo tramo: el banco de DSP mide los binarios de `build/host/` (antes buscaba en `build/` y la mitad de la tabla no se llenaba nunca), `measure.yml` publica la tabla por commit sin usarla de puerta, un `workflow_dispatch` de `target.yml` ya no cancela el build del push del mismo commit, catorce tests que existían y no corría nadie están enganchados a la suite y a CI, y las seis partes quedan en cuarentena con `tests/six_parts_quarantine_test.py` (la imagen de seis sigue sin entrar en XIP: `ld: region XIP overflowed by 1574 bytes`).

## v3.6.8 — El testigo /IRQ y el pintado del stack, por fin sin trampa de bytes. Las dos cosas existian y las dos rompian el cap de `core + unattributed` (60 700 / 60 700 exacto: cualquier byte nuevo lo pasa). Ahora el testigo es UNA funcion en `.ram_text` -- `fm1_cr_marks_boot()`, codigo copiado a RAM al arrancar, que no pertenece al codigo XIP de ningun modulo -- que lee la profundidad que el run muerto dejo en `.noinit`, sube `/IRQ`, limpia las marcas y el contador y entrega las marcas al arranque. El arranque llama a esa funcion donde antes hacia el `& FM1_CR_MARKS` y el `= 0` en linea, asi que el modulo no crece, y `fm1_irq_off`/`save`/`restore` siguen con las mismas instrucciones: el camino del mask no paga nada. El pintado del stack de core 1 vuelve a `.c1_text`, que es codigo RAM suyo y no lo cuenta ningun cap; medido antes de moverlo: `.boot_blob` empaqueta 2 582 B y solo `.ram_text` y `.data` (`tools/bootpack.py: PACKED`), y `_c1t_load == _bb_end`, o sea que `.c1_text` va en XIP justo DESPUES del bloque de arranque y no lo altera. Tests actualizados: `tests/irq_depth_boot_test.py` (la funcion en `.ram_text`, el arranque por llamada, `fm1_irq_init` sin testigo, off/save sin marcas) y `tests/c1_stack_paint_test.py` (el bucle dentro de `fm1_c1_main`, del guardian a la punta, antes de `alive`, y cero llamadas de core 0). Ademas: la pagina roja imprime la familia que responde `cr_family()` -- `MASCARA` o `CHIP DETENIDO` -- en la fila SP, junto al `SP` del registro, sin sumar una fila (once filas terminan en y 224 de 240) y dentro del ancho del panel (209 de 240 px con AF_S, medido sobre `AF_S_ADV`); prueba nueva `tests/crash_family_page_test.py`. Y `tests/persistence_test.c` deja de leer `ok` sin inicializar en el caso de la escritura fallida: era una lectura indefinida que ponia esa comprobacion en rojo en este host.

## v3.6.7 — El stack de core 1 se mide de verdad, y el pintado no toca el bloque de arranque. Primero se midio, del ELF de v3.6.5: `.boot_blob` ocupa 0x0208D354..0x0208DD9C y `_c1t_load` (donde se coloca `.c1_text`) es exactamente `_bb_end`, o sea que `.c1_text` va en XIP justo DESPUES del blob y no dentro; `tools/bootpack.py` empaqueta solo `.ram_text` y `.data` (`PACKED`) y `.c1_text` se copia tal cual. Con ese dato el pintado deja de ser de core 1: lo hace core 0 en `fm1_mc_start()`, en `.text`, con core 1 retenido por `fm1_mc_hold()` y antes de soltarlo, desde el mismo guardian de 256 B que core 1 fija en su banco EMU, una vez por corrida (`fm1_c1_painted`). `.c1_text` y `.boot_blob` quedan byte por byte como estaban. La consola imprime `c1stack usado/tamano` junto a `ustack` y `sstack`, con aviso al 90 %, asi que la cifra de 7 608 B de 14 080 -- estimacion estatica de la cadena de llamadas -- deja de ser la unica. Tests: `tests/c1_stack_paint_test.py` (la seccion, el guardian, una vez por corrida, cero pintado en `.c1_text`, y que el blob no empaqueta `.c1_text`) y `tests/c1_stack_test.c` (la aritmetica del medidor). docs/FASE3_INTEGRAL_STABILITY_AND_PENDING_WORK.md.

## v3.6.6 — El testigo de la mascara llega por el camino barato: el contador sobrevive al reset. El cuelgue de v3.6.0 no se pudo separar entre la mascara que quedo puesta y el chip que se detuvo porque la marca `/IRQ` no cupo: la forma directa (subir la marca dentro de `fm1_irq_off`/`save`) puso un read-modify-write inlineado en cada sitio y el build de destino la rechazo por los caps por modulo y por el margen de cada ventana. La forma que si cabe no toca el camino del mask: el contador de profundidad (`fm1_irq_depth`) vive en `.noinit`, donde crt0 no lo limpia, y `fm1_irq_init()` -- lo primero del setup de interrupciones, antes del clear de `.bss` -- lo lee, lo pliega en `fm1_cr_marks` y lo limpia. Un run que murio con interrupciones enmascaradas en cualquier sitio, no solo en la ventana de flash, ahora lee `/IRQ` en la pagina roja. Coste: el contador sale de `.bss` y entra en `.noinit` (1 byte), y `fm1_irq_init()` paga un compare y dos stores en `core + unattributed`; el camino del mask queda identico. Test nuevo: `tests/irq_depth_boot_test.py` (la seccion, el orden lectura-marca-clear, la lectura antes del clear de `.bss`, y que off/save no tocan las marcas). Ademas se revierte el pintado del stack de core 1 del primer intento de este numero: tocaba `.c1_text`, que viaja en el bloque de arranque comprimido, y el build de destino lo rechazo en cuatro gates; queda `fm1_c1_stk_report()` con su test en host y el diseno del proximo intento. docs/FASE3_INTEGRAL_STABILITY_AND_PENDING_WORK.md.

## v3.6.5 — Los dos testigos del watchdog que llegaban a cero, y la clase que leia mal 14 ticks. La captura de v3.6.0 dice: VEC FFFFFFFF, LOOP 69916 ms, AUD+0 TOGETHER, EMU 0000000E, DBG 00000000, PV 11. LOOP es el uptime del ultimo latido del bucle, no un plazo: no hay un ciclo de 70 s, el reset llego 8 s despues por el watchdog de siempre. EMU = 14 son los ticks de TIMER5 despues de ese latido: 1,4 ms. Con el audio congelado a la vez (AUD+0), el bucle, el tick de 10 kHz y la ISR de audio se detuvieron juntos, y DBG 0 dice que el unit de debug no vio ningun acceso invalido. Habia dos defectos de instrumentacion y uno de clasificacion. Primero: `fm1_c1_beat` vivia en `.bss`, que crt0 limpia antes de que el arranque lea el registro, asi que DBG era siempre 00000000 hubiera core 1 vivo o aparcado; ahora esta en `.noinit` y se limpia despues del registro. Segundo: `FM1_CR_IROFF` solo lo ponia `fl_enter`, asi que un cuelgue con las interrupciones enmascaradas en cualquier otro camino no dejaba marca; ahora la levanta el propio mask al abrir la seccion mas externa y la baja el par que llega a cero. Tercero: `cr_stop_class()` tomaba `emu != 0` como reloj vivo y llamaba LOOP SPIN a un registro con 14 ticks; el umbral es 100 ms (1000 ticks) y la captura pasa a CPU GONE. La TR 0 de la foto y LOOP son el mismo word, asi que los 12 ms que se veian son un digito mal leido, no un desfase. Tests nuevos: `tests/hang_capture_test.c` (11 comprobaciones) y `tests/watchdog_marks_test.py`. La causa raiz del cuelgue sigue sin demostrar: la proxima captura lo dira con /IRQ.

## v3.6.4 — La proxima captura PART trae la palabra del stack que decide si el retorno estaba corrupto. El registro de v3.6.0 dejo tres hechos juntos que ninguna ejecucion normal del mismo sitio produce: `pc` valido (`draw_graph+0x208`), `rets` valido (`graph_h+0x6`, justo tras `call large_kind`, en una funcion de 20 B que termina en `pc = [sp++]`) y el bit 12 del unit de debug, que es limite de PC. La pregunta que falta es si esa palabra del stack era la direccion de retorno o basura. El bloque RAM lo guarda ahora: un load y un store, dentro del mismo test de ventana que hace el tail, en `etm[0]`, con el centinela `STKT` en `etm[3]` para que un lector sepa que esa palabra es del stack interrumpido y no del run anterior. El tail sigue escribiendo el rastro real cuando corre, asi que una captura FULL no cambia; una PART, que era la que no se podia leer, ahora se puede. Coste: `etm` ya existia, ningun campo nuevo, 0x14 sigue en 96 bytes. La prueba de host `crash_part_test` cubre el centinela, y `ram_fault_test` atrapo de inmediato un store de `psr` que la edicion habia perdido, que es exactamente el defecto que el bloque no puede permitirse. v3.6.3 queda publicado con la parte de las marcas y el core.

## v3.6.3 — Una captura PART ya dice de que familia fue, porque el bloque RAM guarda lo que el tail no llego a escribir. La unidad, en reposo y con v3.6.0, tomo una excepcion de CPU: `VEC 1`, `DBG 00001000` (bit 12, limite de PC de core 0), `PC 020591C0` (`draw_graph+0x208` en el ELF que produjo el `.fwsc` publicado, SHA-256 `268c3ecc…`), `RETS 0204139A` (`graph_h+0x6`), `SP 01C799F8` dentro de la pila de usuario, `EMU 0`. El registro termino en PART, y ahi estaba el defecto: el bloque RAM del handler guardaba `nested = 0` y el core lo escribia el tail, que vive en XIP y no corre cuando una operacion de flash tiene XIP apagado. Asi que `core`, `stage`, `page`, `icfg`, `etm`, `stk_used` y las marcas `/XIP` y `/IRQ` de esa foto son del run anterior — el `CORE 0`, el `PAGE ?` y el `STK 1240931704?` no son medidas — y la pregunta que mas importa, si la excepcion ocurrio dentro de una ventana de flash o con las interrupciones enmascaradas, no se podia contestar. Ahora el bloque RAM escribe `nested = fm1_cr_marks & ~FM1_CR_FULL` (las marcas, sin FULL, y antes del magic: una captura cortada no se puede leer como completa) y el core con una instruccion `cnum`, antes de la primera llamada: dos stores, ninguna llamada nueva, y el tail ya no borra las marcas. La causa raiz no esta demostrada: `reti` y `rets` son direcciones validas y el bit 12 pide un fetch fuera de ventana, asi que falta el PC de error del unit de debug y el contenido de la pila en el fault; los dos son loads que la proxima captura puede llevar. Prueba nueva: `tests/crash_part_test.c`, 10 comprobaciones en host sobre los valores reales de la unidad. La causa del cuelgue del roll (lectura doble de `lock_held()`) sigue arreglada desde v3.6.2. El ELF AC791N de este commit dice los bytes; ningun tope, piso ni reserva se movio.

## v3.6.2 — El cuelgue del roll, arreglado: era una lectura de los locks de mas. El dibujo del roll preguntaba `lock_held()` dos veces, una en el `if` y otra para la palabra que recorre. `lock_held()` lee las teclas y el estado de la pagina en cada llamada, asi que una tecla soltada entre las dos devuelve cero y el recorrido de bits desplaza una palabra en cero para siempre: sin salida, sin otro sintoma, `stage 5 DRAW`. Es el unico cuelgue que este arbol pudo reproducir desde el codigo, y el arreglo no cuesta bytes: el valor se toma una sola vez, en la prueba, asi que no puede llegar cero al recorrido, y el primer bit encendido de una palabra distinta de cero siempre esta por debajo de 64 (ningun desplazamiento fuera de ancho). Ademas es una llamada menos que antes. Probado en host: `ui_test` completo, `ui: all passed`. El ELF AC791N del commit dice los bytes del modulo. Incluye la correccion del decoder de v3.6.1: `tools/fm1_crash.py` probaba el word `etm[3]` entero y habria respondido HANG INSIDE THE AUDIO ISR para un frame a mitad de pagina; ahora prueba el bit 0.

## v3.6.1 — El decoder del cuelgue deja de poder mentir, y la instrumentacion de DRAW queda medida y fuera.
`tools/fm1_crash.py` probaba `if rec["etm"][3]:` para decidir HANG INSIDE THE AUDIO ISR. Ese word lleva un bit (`in_audio`) y la fase 3 le puso encima el hito de DRAW (bits 1-3), asi que la prueba del word entero habria respondido "dentro del ISR de audio" para un frame a mitad de pagina, con el hito en 4 o 6. Ahora prueba el bit 0 y hay `hang_draw()`, que imprime el hito cuando un build lo escriba.

La instrumentacion completa (cinco hitos de DRAW, contador de bloques del cable) se implemento, se probo en host y se midio en el build de destino; no entra, y el motivo es un numero: cinco hitos dejan `ui (the rest)` en 132 908 de 132 890 B, dos hitos y la expresion del bloque del cuelgue dejan `ui (the rest)` en 132 898 y `core + unattributed` en 60 774 de 60 700, y el snapshot del cable por frame cuesta +342 B en `fm1_main`. Las dos ventanas tienen 2 y 10 B libres, asi que ningun tope, piso ni reserva se movio para que entrara: el firmware de este build es el de v3.6.0, byte a byte, y la unica diferencia de comportamiento es el decoder. El orden medido para la proxima pasada queda en `docs/FASE3_FORENSIC_RUNTIME.md`.

## v3.6.0 — Cierre de la campana P0: diagnostico del cuelgue, backup y recuperacion reparados. La unidad en reposo se cuelga casi en cada arranque (9 capturas fisicas: WATCHDOG, `vec FFFFFFFF`, stage 5 DRAW, audio y loop parados juntos, sin marcas `/XIP` ni `/IRQ`; en dos, `early = 1`, o sea una excepcion de CPU anterior). Esta version no corrige la causa raiz —no esta demostrada— y si cierra lo que la impedia investigar. Ahora el registro de un cuelgue lleva los dos testigos que faltaban: `emu` guarda cuantos ticks de TIMER5 corrieron despues del ultimo latido del loop (cero: el reloj se paro con el loop) y `dbg` el conteo de pasadas del buzon de core 1 (sin moverse: el segundo nucleo tambien esta detenido), que es lo que `tools/fm1_crash.py stop_class()` ya decodifica; costo 26 B, no los 114 que pedia el empaquetado anterior, porque usa dos palabras que un cuelgue nunca escribia. Ademas: `fm1_backup.py` y `fm1_restore.py` llamaban a `fm1_install.MidiBackend()`, una clase que no existe (es `MidoBackend`), asi que la unidad no se podia respaldar ni recuperar con este arbol; ahora los dos abren el puerto y `tests/backend_name_test.py` lo guarda. La instrumentacion que separa CPU detenido, TIMER5 vivo, audio muerto y core 1 vivo esta escrita y probada en host (`cr_stop_class`, 11 casos) pero NO entra en este build: el empaquetado del registro de cuelgue deja `core + unattributed` 114 B sobre su cap, y no se mueve ningun limite para que entre; su fuente queda en los commits `8185b75b` y `1a579ec3` para cuando existan esos bytes. Los clamps de audio de v3.5.103 sostienen `voice + mod` en 15 336 de 15 400 y el gate AC791N del arbol queda en verde.

El backup y la recuperacion del FM-1 vuelven a abrir el puerto, y el registro de un cuelgue ya dice si se paro el reloj, el loop o el segundo nucleo. Medido en el build AC791N de `b34859aa`: todos los modulos ok, `core + unattributed` 60 674 de 60 700, imagen 580 844 B con 3 462 libres, NOINIT 15 648 con 48 libres, RAMTEXT 3 744 con 1 264 libres, POOL 16 052 libres, LOWBUF 5 928 libres. Ningun tope, piso ni reserva se movio.

Queda un hallazgo sin entrar: en el roll con un paso tomado, el dibujo llamaba a `lock_held()` dos veces y, si una tecla se soltaba entre las dos, la segunda valia cero y el recorrido de bits no terminaba — un cuelgue en el dibujo, el mismo stage 5 DRAW de los nueve registros. El guard cuesta 32 B y `ui (the rest)` tiene 2 B libres de su tope de 132 890, asi que se revierte y espera su turno junto con los bytes que lo paguen.

## v3.5.103 — Los dos clamps de audio que faltaban, con el estado real del gate medido. La fase 2/6 cerró nueve sitios de overflow el 2026-12-26 y dejó fuera dos cotas defensivas: la entrada del SVF de la voz y la diferencia del crossfade de DIST. La primera importa porque el estado `ic1`/`ic2` ya se acotaba pero `x` no, así que un escenario forzado le entrega a `c.a2 * v3` un valor fuera de los ±150 000 que el módulo declara (UBSan lo alcanzó como `653 * -19073830`). Ahora `x` y `v3` se acotan a ±262 143 —la cota para la que están dimensionados los coeficientes, la misma de `eng_analog.c` `svf_mode`— en los dos filtros de `voice.c` (el de la parte y el de los envíos), y los cuatro `clamp()` de estado pasan a `clamp_sym()`, una comparación sin signo, para pagar el par nuevo sin crecer. En `fx.c`, la diferencia del crossfade de DIST se acota a ±2 000 000, que es lo que un peso Q12 puede llevar y 80 veces la muestra real más fuerte. Ninguna cota toca el rango de diseño: `audio_quality` pasa con sus siete escenas y `stress_live_test` sigue en `live: all passed`. Medido en este host x86-64: `audio_quality` en sus siete escenas y `stress_live_test` en verde, y la corrida estricta de UBSan sobre `stress_live_test`, `multitrack_out_test` (`-DNPART=6`), `mix_sum_test` y `audio_quality` sin un solo `runtime error`. El coste en XIP, medido en el build AC791N de este mismo commit (run del 2026-12-27): `voice + mod` **15 336 de 15 400** —54 B menos que antes del cambio, porque los cuatro `clamp()` de estado pasan a `clamp_sym()` y pagan las dos cotas nuevas— y `fx + slicer` 26 390 de 26 500; XIP 580 808 de 584 306, o sea 3 498 B libres sobre un piso de 2 304. Ningún tope, piso ni reserva se movió: el crecimiento de `fx + slicer` se declara en `target.yml`.

La entrada del SVF de la voz y la diferencia del crossfade de DIST se acotan; el resto de la familia ya estaba y la corrida estricta de UBSan sigue sin hallazgos.

## v3.5.102 — La ventana de flash preguntaba lo equivocado al buzón del segundo núcleo. `fl_enter` se negaba con `-6` mientras `job != done`, sin mirar `fm1_mc_on`. Cuando un trabajo se dá por perdido (el timeout de `fm1_mc_wait`, un rechazo, un fallo), core 0 retiene al núcleo y renderiza todo él mismo, pero el buzón deja `job != done` para el resto de la sesión: ese guardián cerraba la ventana para siempre y **toda** escritura, lectura o borrado de flash devolvía `-6`, que el que llama lee como "reintentá después". Pérdida silenciosa y permanente de flash hasta apagar la unidad, sin ningún trabajo en vuelo. Ahora `fl_enter` pregunta `fm1_mc_job_busy()`, el mismo predicado del camino de audio (`felucca.c` `FELUCCA_MC_BUSY`), que empieza por `fm1_mc_on`. El buzón no tenía prueba ejecutable (era asm pi32v2 y registros, así que sólo se leía el texto): `-DFM1_MC_HOST` deja la estructura y el predicado compilables en x86 y `tests/mc_box_test.c` corre los tres estados —ocioso, trabajo en vuelo, núcleo dado por perdido— más la palabra de control sobre función, argumento y número de trabajo. `tests/mc_busy_test.py` rechaza el guardián de dos palabras, con la muestra defectuosa como autochequeo: contra `HEAD` anterior ese chequeo sale 1 con dos fallos, y contra este árbol sale 0. Medido en host x86-64; el build AC791N del commit dice los bytes.

La ventana de flash pregunta `fm1_mc_job_busy()` en vez de comparar `job` y `done`: después de un núcleo dado por perdido, guardar o cargar un proyecto volvía a funcionar sólo apagando la unidad.

## v3.5.100 — El secuenciador ya se puede alargar desde SEQ: ACC + perilla 1 mueve LEN, y el patrón pasa de 16 steps. La página PATTERN mostraba LEN (`P_SLEN`, 1..64) en su primera columna desde siempre, pero los cuatro mandos de esa página son del grid (cursor, lane, hit, accent), así que **ningún control llegaba al valor**: la longitud sólo la movían STRETCH y REPEAT de la página SHAPE, y la entrada de steps no podía pasar de dieciseis. Ahora, con ACC apretado, la perilla 1 sube y baja LEN de a un step (mensaje `LEN 24`, y el cursor se recoge si queda fuera), con el tope y el piso en 64 y 1. El único escritor es `seq_len_turn` (src/seq.c), el mismo que usan las pruebas. Un corte **no borra**: los steps que quedan fuera del largo conservan sus notas, hits y locks, así que volver a subir LEN devuelve la música; se prueba con la nota del step 20 sobreviviendo a LEN 12. Los buffers ya eran de 64 steps, así que no hay buffer nuevo ni ventana que crezca. Medido en host x86-64: `pattern_len_test` verde con cuatro casos nuevos (16+20 = 36, tope 64, piso 1, la nota del 20 intacta). El build AC791N y los gates van en el commit.

El secuenciador ya se puede alargar desde SEQ: con ACC apretado, la perilla 1 mueve LEN de a un step hasta 64, y los steps que quedan fuera de un corte no se borran.

## v3.5.99 — La pila de supervisor deja de compartir su borde con `.noinit`: el marco de una excepción ya no puede escribir encima del registro. La captura de la unidad del 2026-12-27 guarda `sp = 0x01C7C068`, y con el marco del vector (26 palabras, 104 B) eso dice que el contexto interrumpido corría con `sp = 0x01C7C06C`: 108 B por encima de `_sstack_top`. El tope de la pila era `0x01C7C000`, que es exactamente `ORIGIN(NOINIT)` y el primer byte de `fm1_crash` (`felucca_dbg` en `+0x60`), así que ese marco se escribió dentro del registro que debía describir. No hay constante `0xC06C` en la imagen y ningún código escribe `ssp` salvo `crt0.S`, así que el puntero se subió en ejecución, en modo supervisor; la causa sigue abierta. Lo que se corrige es la consecuencia: el tope baja a `0x01C7BF80` y el linker lo asegura con `ASSERT(ORIGIN(NOINIT) - _sstack_top >= 0x80)`, para que el peor caso dañe la pila (que el vigilante ya mira) y no la evidencia. La pila queda en 7 808 de sus 7 936 B. `FM1_SSTACK_TOP` (el límite que usa el tail) nombra el mismo número, y `crash_stability` falla si los dos se separan. El cambio es de `app.ld` y de un inmediato del mismo ancho: no mueve bytes de código, y el build AC791N del commit lo confirma en sus gates.

La pila de supervisor baja su tope 128 B para que el marco de una excepción no pueda escribir encima de `fm1_crash`.

## v3.5.98 — El registro de cuelgue guarda el fallo que pisa, y la traza ya no cuenta las cadenas. `cr_trace_scan` filtraba por la ventana XIP, y las cadenas del image viven en esa misma ventana: la captura del 2026-12-27 traía `etm1 02086CDA`, que es el texto ".TR.PING. M-WIDE..." y no el retorno de ningún frame. Ahora el filtro pregunta por el código real (`_ecode`, que app.ld pone entre .text y .rodata) además de la ventana y la alineación, y `tests/crash_report_test.c` lo prueba con las palabras de esa captura y con la frontera misma. El registro de cuelgue toma el vec, el dbg y el emu del registro que reemplaza (en `early`, `gx` y los bits 16..23 de `icfg`, que un cuelgue no usa) leídos antes del memset, así que la próxima pantalla de WATCHDOG dice si el run anterior murió con un vector tomado y con qué dijo el depurador: es lo que separa "el tail del fallo no corrió con las interrupciones apagadas" de "la excepción no se recuperó". Los bytes salen de `fm1_crash_reset_cause`, que se retira: el handler lee `fm1_boot.p3_rst`, la misma palabra en RAM. Medido en el build AC791N de este commit; ningún cap se movió.

El registro de cuelgue guarda el fallo que pisa, y la traza de pila filtra por código real en vez de por la ventana XIP.

## v3.5.97 — FASE 3/10: la familia de overflows de audio entra al árbol, y `engines` queda con 270 B libres. Los siete archivos de la fase vuelven (dsp, eng_analog, eng_lofi, eng_wavetable, fm6_core, fx, voice) con la misma corrección de cada uno y sin un bit de audio distinto: `mulq12_wide` y `soft_knee` fuera de línea, `svf_mode` en una copia con la rodilla dentro, el estado del SVF acotado, el polo del wavetable y el envolvente de FM6 en 64 bits, los polos de DIST y la ganancia del tono con `mulq15_wide`, los envíos y fades con `mulq12_wide`, el crossfade de TYPE con `mulq12_wide`, y `p[P_E4] * 256` en vez de `<< 8` sobre un valor con signo. Los 104 B que faltaban salen de un bucle: `analog_dirty` era `analog_morph` con otra pareja de osciladores dentro (mismo prólogo, ruido, drive, filtro y amplitud, 494 B de copia), así que `analog_morph` toma un `an_dirt_t` opcional y TUBE/FOLD lo prepara una vez por bloque. Medido en el build AC791N: `engines` 28 404 -> **28 030 de 28 300** (270 libres, el cap no se movió; el crecimiento declarado contra el baseline 27 408 baja de 860 a 622, o sea este árbol gasta 238 B menos que v3.5.96), las otras nueve ventanas quietas (`core + unattributed` 60 694, `voice + mod` 15 390, `fx + slicer` 26 376). Audio idéntico (los ocho hashes de `audio_quality` son los de `main`, muestreados en este host x86-64) y UBSan estricto en cero sitios en `stress_live`. El acotado del estado del SVF por muestra se midió y no recupera bytes: moverlo a la entrada de los seis bucles cuesta lo que quita (~48 B y ~48 B), y su valor es CPU, no tamaño; la cuenta está en docs/FASE3_10_AUDIO_UB_ENGINES_2026-12-26.md.

FASE 3/10: la familia de overflows de audio entra al árbol. Los siete archivos de la fase vuelven con la corrección de cada uno y sin un bit de audio distinto, y `engines` queda en 28 030 de 28 300 B: los 104 B que faltaban salen de un solo bucle, porque `analog_dirty` era `analog_morph` con otra pareja de osciladores adentro. Medido en el ELF AC791N de este release; el cap no se movió.

## v3.5.96 — 0x15 por 8 B: el comando que dice que build corre (version exacta del image) y el ancho del registro que ese mismo build manda por 0x14, que es el dato que resuelve una disposicion de fm1_crash_t sin adivinar. No es otro manejador: 0x14 y 0x15 comparten encabezado, eco del nonce, crc16 y envio, y el despachador acepta los dos con (cmd & 0xFE) == 0x14. Medido en el build AC791N: core + unattributed 60 686 -> 60 694 de 60 700 (la version anterior del comando costaba 154 B, 140 sobre el tope), las otras nueve ventanas quietas y ningun cap tocado. Pruebas host nuevas en ota_crash_test: cuerpo y crc de 0x15 sin una sola llamada a flash, y 0x15 con crc malo -> estado 7 sin cuerpo.

0x15 por 8 B: el comando que dice que build corre (version exacta del image) y el ancho del registro que ese mismo build manda por 0x14, que es el dato que resuelve una disposicion de fm1_crash_t sin adivinar. No es otro manejador: 0x14 y 0x15 comparten encabezado, eco del nonce, crc16 y envio, y el despachador acepta los dos con (cmd & 0xFE) == 0x14. Medido en el build AC791N: core + unattributed 60 686 -> 60 694 de 60 700 (la version anterior del comando costaba 154 B, 140 sobre el tope), las otras nueve ventanas quietas y ningun cap tocado. Pruebas host nuevas en ota_crash_test: cuerpo y crc de 0x15 sin una sola llamada a flash, y 0x15 con crc malo -> estado 7 sin cuerpo.

## v3.5.95 — Marcas de flash: el sondeo de identidad del arranque, st_erase y ota_jedec dejaban FM1_CR_INFLASH puesta para el resto de la corrida, asi que todo registro de cuelgue decia /XIP; los tres guardan y restauran el byte ahora. El respaldo contado de fl_wait_ready baja a 250 000 lecturas (media ventana del vigilante). Diagnostico: 0x14 clasifica quien se detuvo, tools/fm1_layouts.py prueba las disposiciones historicas y tools/fm1_probe.py pregunta identidad, NOR y version sin escribir nada. Tests nuevos: crash_tool_layout y flash_marks.

Marcas de flash: el sondeo de identidad del arranque, st_erase y ota_jedec dejaban FM1_CR_INFLASH puesta para el resto de la corrida, asi que todo registro de cuelgue decia /XIP; los tres guardan y restauran el byte ahora. El respaldo contado de fl_wait_ready baja a 250 000 lecturas (media ventana del vigilante). Diagnostico: 0x14 clasifica quien se detuvo, tools/fm1_layouts.py prueba las disposiciones historicas y tools/fm1_probe.py pregunta identidad, NOR y version sin escribir nada. Tests nuevos: crash_tool_layout y flash_marks.

## v3.5.94 — v3.5.93 queda publicada: la fila CAUSE de la pagina de cuelgue dice WATCHDOG (y VDDIO LOW / VCM / 1V2 para los rieles) con el mismo word que la fila ID, verificado con el render local del fotograma y 32 fotogramas del runner. Suma dos overflows cerrados (envios de mix_part con mulq15_wide, tilt acotado a 1048575) sin mover un bit del render, y el hand-off de fm1_mc_run que rechaza un segundo trabajo en vuelo: antes costaba el segundo nucleo para toda la sesion.

v3.5.93 queda publicada: la fila CAUSE de la pagina de cuelgue dice WATCHDOG (y VDDIO LOW / VCM / 1V2 para los rieles) con el mismo word que la fila ID, verificado con el render local del fotograma y 32 fotogramas del runner. Suma dos overflows cerrados (envios de mix_part con mulq15_wide, tilt acotado a 1048575) sin mover un bit del render, y el hand-off de fm1_mc_run que rechaza un segundo trabajo en vuelo: antes costaba el segundo nucleo para toda la sesion.

## v3.5.93 — Retiro los clamps de audio que entraron por error en v3.5.92: el build AC791N los rechazo (engines 28458/28300, voice + mod 15408/15400) y el emulador mostro una tecla apagada (peak 0.006) porque la cota del SVF de la voz era el rango interno del filtro. Se queda la regla del guardian que si queria entrar: un riel se registra pero no cuenta, cuelgue y falla si cuentan.

Retiro los clamps de audio que entraron por error en v3.5.92: el build AC791N los rechazo (engines 28458/28300, voice + mod 15408/15400) y el emulador mostro una tecla apagada (peak 0.006) porque la cota del SVF de la voz era el rango interno del filtro. Se queda la regla del guardian que si queria entrar: un riel se registra pero no cuenta, cuelgue y falla si cuentan.

## v3.5.92 — Arranque: una caida de riel ya no cuenta como fallo del guardian. Dos glitches de alimentacion seguidos llevaban la unidad a UBOOT (pantalla negra en un equipo sano); ahora el guardian cuenta solo lo que hizo el firmware -cuelgue (WDT) o falla- y el riel queda como evidencia en el registro. Probado: dos glitches seguidos arrancan normal, dos cuelgues seguidos dan SAFE y luego UBOOT.

Arranque: una caida de riel ya no cuenta como fallo del guardian. Dos glitches de alimentacion seguidos llevaban la unidad a UBOOT (pantalla negra en un equipo sano); ahora el guardian cuenta solo lo que hizo el firmware -cuelgue (WDT) o falla- y el riel queda como evidencia en el registro. Probado: dos glitches seguidos arrancan normal, dos cuelgues seguidos dan SAFE y luego UBOOT.

## v3.5.91 — P0 arranque: el watchdog se armaba para 8 s sobre todo el bring-up (clears, panel, flash, pagina de crash, splash, motores, audio) y el primer feed esta dentro del bucle del splash, asi que un arranque lento se reseteaba antes de HOME: ahora el arranque usa el maximo del chip (32 s) y el bucle arma los 8 s de su contrato. Con esto y las correcciones anteriores (supervisor armado por el contador del bucle, guardian que si cuenta los fallos y arranque seguro, reset intencional que no cuenta, falla o reset ambiente que si cuentan) el reporte de v3.5.79 -splash, reinicio, y no arranca- tiene las cinco causas identificadas y corregidas en el arbol.

P0 arranque: el watchdog se armaba para 8 s sobre todo el bring-up (clears, panel, flash, pagina de crash, splash, motores, audio) y el primer feed esta dentro del bucle del splash, asi que un arranque lento se reseteaba antes de HOME: ahora el arranque usa el maximo del chip (32 s) y el bucle arma los 8 s de su contrato. Con esto y las correcciones anteriores (supervisor armado por el contador del bucle, guardian que si cuenta los fallos y arranque seguro, reset intencional que no cuenta, falla o reset ambiente que si cuentan) el reporte de v3.5.79 -splash, reinicio, y no arranca- tiene las cinco causas identificadas y corregidas en el arbol.

## v3.5.90 — Retiro los clamps de audio de la fase 2: el gate de margenes los midio y no caben (engines 28390/28300, voice+mod 15450/15400, fx+slicer +44). Los tres modulos estan en su tope y un tope no se mueve: se liberan bytes, que es trabajo propio. Los tres archivos vuelven al estado de v3.5.86 y el documento de la fase deja la lista, la reproduccion con UBSan y lo que falta. Lo que queda de pie es el guardian: reset intencional no cuenta como fallo, falla o reset ambiente arma el guardian a cualquier hora.

Retiro los clamps de audio de la fase 2: el gate de margenes los midio y no caben (engines 28390/28300, voice+mod 15450/15400, fx+slicer +44). Los tres modulos estan en su tope y un tope no se mueve: se liberan bytes, que es trabajo propio. Los tres archivos vuelven al estado de v3.5.86 y el documento de la fase deja la lista, la reproduccion con UBSan y lo que falta. Lo que queda de pie es el guardian: reset intencional no cuenta como fallo, falla o reset ambiente arma el guardian a cualquier hora.

## v3.5.89 — ota_hw: include bootguard.h, que bg_intentional necesitaba (felucca.c incluye ota_hw.c en la linea 201 y main.c, que trae el header, en la 209: el emulador y el target fallaban en el build de v3.5.88). El cambio de fondo es el guardian: el reset intencional ya no cuenta como fallo y una falla o un reset ambiente arma el guardian aunque el run haya pasado los 30 s.

ota_hw: include bootguard.h, que bg_intentional necesitaba (felucca.c incluye ota_hw.c en la linea 201 y main.c, que trae el header, en la 209: el emulador y el target fallaban en el build de v3.5.88). El cambio de fondo es el guardian: el reset intencional ya no cuenta como fallo y una falla o un reset ambiente arma el guardian aunque el run haya pasado los 30 s.

## v3.5.88 — Guardian de arranque: el reset intencional ya no cuenta como fallo (bg_intentional() en bootguard.h, usado por la salida a UBOOT del bucle y por el commit de la actualizacion), y del otro lado una falla o un reset ambiente (watchdog, VDDIO, VCM, 1V2) arma el guardian aunque el run haya pasado los 30 s, asi que el arranque siguiente sale en defaults en vez de restaurar la sesion que cayo. Prueba: bootguard_test caso 8 y 9, 119 comprobaciones; guardas en crash_stability_test.py.

Guardian de arranque: el reset intencional ya no cuenta como fallo (bg_intentional() en bootguard.h, usado por la salida a UBOOT del bucle y por el commit de la actualizacion), y del otro lado una falla o un reset ambiente (watchdog, VDDIO, VCM, 1V2) arma el guardian aunque el run haya pasado los 30 s, asi que el arranque siguiente sale en defaults en vez de restaurar la sesion que cayo. Prueba: bootguard_test caso 8 y 9, 119 comprobaciones; guardas en crash_stability_test.py.

## v3.5.87 — FASE 2/6: overflow con signo en la ruta de audio. UBSan estricto sobre stress_live_test (que la corrida estricta no cubria) nombro cuatro productos fuera de int32: el tilt de la voz (-529058041*74), la entrada del SVF de la voz (653*-19073830), el estado que un slot cambia de motor deja al SVF analogico (7819*-608363) y la diferencia del crossfade de la distorsion (-3327651*4080). Los cuatro se acotan al rango que el modulo ya declara, sin cambiar un bit dentro de el: audio_quality pasa con su hash, churn y el mix verdes. El quinto sitio queda documentado con su reproduccion.

FASE 2/6: overflow con signo en la ruta de audio. UBSan estricto sobre stress_live_test (que la corrida estricta no cubria) nombro cuatro productos fuera de int32: el tilt de la voz (-529058041*74), la entrada del SVF de la voz (653*-19073830), el estado que un slot cambia de motor deja al SVF analogico (7819*-608363) y la diferencia del crossfade de la distorsion (-3327651*4080). Los cuatro se acotan al rango que el modulo ya declara, sin cambiar un bit dentro de el: audio_quality pasa con su hash, churn y el mix verdes. El quinto sitio queda documentado con su reproduccion.

## v3.5.86 — P0 arranque: bootguard.pending no lo subia nadie, asi que el guardian nunca contaba un fallo y el bucle de arranque reintentaba la misma sesion rota para siempre; ahora fm1_cstart lo arma y el arranque seguro existe. El supervisor de audio se armaba con felucca_dbg.ui_frames, un contador de .noinit que no se limpiaba, asi que en todo arranque con RAM sobreviviente juzgaba el bring-up; ahora se guarda en prev_frames y el contador arranca en 0. Ademas el test multitrack escribia trk[5] sin -DNPART=6 (el buffer overflow que abortaba host tests) y run() ahora nombra al test que cuelga.

P0 arranque: bootguard.pending no lo subia nadie, asi que el guardian nunca contaba un fallo y el bucle de arranque reintentaba la misma sesion rota para siempre; ahora fm1_cstart lo arma y el arranque seguro existe. El supervisor de audio se armaba con felucca_dbg.ui_frames, un contador de .noinit que no se limpiaba, asi que en todo arranque con RAM sobreviviente juzgaba el bring-up; ahora se guarda en prev_frames y el contador arranca en 0. Ademas el test multitrack escribia trk[5] sin -DNPART=6 (el buffer overflow que abortaba host tests) y run() ahora nombra al test que cuelga.

## v3.5.85 — La fila CAUSE de la pagina roja nombra los cuatro paros: CAUSE WATCHDOG, VDDIO LOW, VCM, 1V2, con la misma palabra de la fila ID. Antes el vigilante quedaba con la clase HANG (WDT) y la fila tenia dos vocabularios. Los 4 B pendientes salieron del test que sobraba (!(c->reset & CR_RST_WDT)): graph (the pages) queda 116 972 de 117 020 y la imagen baja 16 B, medido en el build AC791N de a9fb7345. Esta release lleva tambien la v3.5.84: el registro de crash viaja entero por 0x14.

La fila CAUSE de la pagina roja nombra los cuatro paros: CAUSE WATCHDOG, VDDIO LOW, VCM, 1V2, con la misma palabra de la fila ID. Antes el vigilante quedaba con la clase HANG (WDT) y la fila tenia dos vocabularios. Los 4 B pendientes salieron del test que sobraba (!(c->reset & CR_RST_WDT)): graph (the pages) queda 116 972 de 117 020 y la imagen baja 16 B, medido en el build AC791N de a9fb7345. Esta release lleva tambien la v3.5.84: el registro de crash viaja entero por 0x14.

## v3.5.84 — 0x14: el registro de crash ahora viaja entero. El flag estaba en 1 pero la copia no se compilaba (felucca.c leia el macro antes de que ota.c lo definiera), asi que toda unidad respondia status 1 y 8 bytes; medido en el ELF de 61debdad. La copia vive en hal/fm1_crash.h y la prueba tests/crash_copy_test.c; el chequeo de peticion se comparte (ota_qry.h) y la respuesta de 0x12 se escribe de a cuatro bytes, asi que la imagen baja 96 B y core + unattributed baja a 60 586 de 60 700.

0x14: el registro de crash ahora viaja entero. El flag estaba en 1 pero la copia no se compilaba (felucca.c leia el macro antes de que ota.c lo definiera), asi que toda unidad respondia status 1 y 8 bytes; medido en el ELF de 61debdad. La copia vive en hal/fm1_crash.h y la prueba tests/crash_copy_test.c; el chequeo de peticion se comparte (ota_qry.h) y la respuesta de 0x12 se escribe de a cuatro bytes, asi que la imagen baja 96 B y core + unattributed baja a 60 586 de 60 700.

## v3.5.83 — P0: el arranque deja su rastro, y el watchdog se alimenta en cada etapa.

Antes, un reset que llegaba **antes** del bucle principal dejaba en el registro la etapa de la vuelta anterior: "murio
en el splash", "murio leyendo la sesion" y "murio levantando el audio" se leian igual. Ahora `boot_stage()` escribe
`felucca_dbg.stage` (campo que ya vivia en `.noinit`, sin bytes nuevos) con codigos 20..32 en cada etapa del arranque,
y el siguiente arranque los copia como `prev_stage` en el registro de cuelgue. El informe los nombra: `BOOT`.

Y el watchdog: `fm1_cstart` lo arma a 8 s y entre esa linea y el primer alimento (arriba del bucle del splash) corria
todo el arranque -- la lectura de `persist_boot`, la limpieza de staging de la OTA, los ajustes, el panel, el autosave.
Una lectura NOR lenta en una parte gastada y el perro reiniciaba la unidad a mitad de arranque, dos veces, y el guardian
la dejaba en modo actualizacion USB. Ahora `boot_stage()` alimenta en la misma linea que marca la etapa: una etapa es
lo maximo que se puede pasar sin alimento, no un arranque entero.

`tests/boot_stage_test.py` (nuevo) exige las trece marcas en orden de arranque, que 20..22 ocurran dentro de
`fm1_cstart`, que cada marca alimente el watchdog y que `crash_info.h` nombre el rango.

## v3.5.82 — P0: un fallo de arranque ya no lleva la unidad a una pantalla negra sin decir nada.

El propietario informo que el FM-1, tras instalar v3.5.79, carga el splash, se reinicia y no vuelve a encender.
Medido en el codigo: `fm1_cstart` deja `bootguard.pending` puesto y solo el bucle principal lo limpia pasados 30 s,
asi que cualquier arranque que muera antes cuenta como fallo; al segundo seguido llamaba a `fm1_enter_uboot()`
--que escribe `usb_update_mode` y resetea-- **antes de inicializar el LCD**: pantalla negra, sin splash, esperando
a M-Flasher. Y el primer arranque fallido no cambiaba nada: volvia a leer la misma sesion y la dibujaba con el
mismo codigo que acababa de caer.

- `firmware/src/bootguard.h` (nuevo): `BG_GO` / `BG_SAFE` / `BG_UBOOT`, con la decision fuera del arranque.
- Un fallo -> **arranque seguro**: sin restaurar sesion, sin segundo nucleo.
- Dos seguidos -> UBOOT, como antes, y el contador se limpia ahi: la unidad no queda enclavada.
- La decision se toma despues del borrado de `.bss` porque su respuesta vive ahi (`boot_safe`). El aviso `SAFE BOOT` en
el panel se quito: su texto ponia `voice + mod` 8 B sobre un cap sin `--allow-growth`, y el arranque seguro ya es la
diferencia que se ve.

`tests/bootguard_test.c` (112 comprobaciones) conduce la secuencia completa y queda en `tests/run_tests.sh`.
Verdes ademas: `ui_test`, `audio_supervisor_test.py`, `crash_stability_test.py`, `boot_order_test.py`,
`install_test.py`. **No hubo lectura de la unidad**: ahora mismo no se presenta al bus USB (`fm1_winusb --list` no
la ve, y el inventario del PC no muestra `VID_1209` ni `WL82 UBOOT1.00`); el procedimiento de recuperacion y lo que
falta estan en `docs/INCIDENTE_P0_BOOT_2026-12-26.md`.

## v3.5.81 — Margen medido: lo que quedaba duplicado, y las cifras reales del ELF.

Barrido medido sobre el ELF de v3.5.80: funciones identicas 49 B en total; tablas de 16 B repetidas 1 200 B, todas
dentro de los blobs ya empacados; `lz4_audit` sigue en cero de ganancia; `-Oz`, `-ffunction-sections` y
`--gc-sections` ya puestos. Lo recuperable de verdad eran tres copias del mismo cuerpo, y se fue:

1. **`fm1_mc_ticks()`** leia el mismo registro que `fm1_ticks()` con cuerpo propio; ahora llama a la otra.
2. **El motor silencioso**: `phys_gone_*` y `fm4_gone_*` eran tres copias del par vacio; ahora una sola en `core.h`.
3. **`N_RT`** repetia `{"OFF","ON"}` de `N_ONOFF` en `params.c`.

**Medido en el ELF del target build: 580 972 -> 580 964 B, 8 B y no los ~52 que sumaban las copias.** El linker ya
plegaba parte de esos cuerpos identicos; la prediccion de esta fase estaba mal y queda anotada como error. Los tres
cambios se quedan (quitan la duplicacion en la fuente y no cuestan nada); el margen de XIP no subio: 3 342 B libres.

Cifras del ELF de v3.5.80, para no trabajar de memoria: XIP 580 972/584 306 (3 334 libres), `.data+.bss` 88 648 de
98 304, NOINIT 15 644/15 696 (52 libres, `proj_slot` son 15 360), lowbuf 5 928 libres, pool 16 032 libres;
`ui` 132 884/132 890, `graph (the pages)` 117 002/117 020, `core` 60 664/60 700, `engines` 28 268/28 300,
`voice + mod` 15 380/15 400. Ningun modulo fuera de presupuesto y ningun limite movido.

**No hay medicion de audio en la unidad**: sin canal de lectura (`MI_00` en `usbaudio`) no se puede leer
`audio_max_us` ni `late`; los tests de carga son de host x86 y asi se declaran.

## v3.5.80 — La regla de las esperas, medida en todo el arbol: dos la violaban.

El barrido de esperas no es una lista mas: es `tests/wait_audit_test.py`, que recorre `firmware/`, encuentra los 14
bucles que esperan hardware o estado y exige una segunda salida en cada uno. Las 9 retenciones infinitas a proposito
quedan declaradas con su razon, y el test falla si desaparecen o si una espera se esconde dentro de una de ellas.

1. **`ed_flash_stop()` (editor.c)** tenia por unico tope el contador de TIMER5 y **alimentaba el watchdog en cada
vuelta**. Con el audio ISR muerto y el reloj parado (`song.playing` que no baja, fecha que no llega) la unidad quedaba
congelada dentro de una escritura del editor, sin reset y sin registro — la clase que el informe del propietario deja
sin evidencia. Ahora lleva un contador (`n = 400000u`); al agotarse contesta "no se detuvo" y todos sus llamadores ya
lo tratan como "no escribas".
2. **`fm1_mc_start()`** esperaba 20 ms de TIMER4 y nada mas: si el reloj muere, 8 s de arranque sin pantalla por un
saludo de 20 ms. Ahora comparte el contador de `fm1_mc_wait` (`FM1_MC_WAIT_SPINS`).
3. **Lo que el supervisor cubre, dicho sin adornos**: TIMER5 muerto lo cubre el lazo (stage 10 deja de alimentar el
perro); TIMER5 vivo con DMA parado o ISR sin avanzar lo cubre el supervisor de v3.5.78 con marca `FM1_CR_STALL`;
nucleo 1 retenido con la musica andando no tiene supervisor (solo `fm1_mc_lost`); una caida de alimentacion no
conserva el registro. Nada de esto se probo en la unidad: `MI_00` sigue en `usbaudio` y no se escribe su flash.

## v3.5.79 — La ruta del render ya no llega al flash: la regla se mide como grafo de llamadas.

El caso A de #113 (`PC 0x02858E04`, `PAGE 68`) queda con su cadena de evidencia cerrada en lo que el arbol puede
cerrar, y el guard de v3.5.13 tenia un agujero real:

1. **`act_ready()` llamaba a `project_used()`** — `proj_import()` sobre el slot, o sea una lectura del SPI NOR con XIP
apagado **dentro del frame** (la firma de `ui_draw`, la columna OCT, y cada `oct_leds`), y ademas escribia el
`proj_scratch` compartido. En SLOTS y en TOOLS (CLEAR PROJECT: cuatro importaciones por frame) era exactamente la
mitad del caso A que v3.5.13 quiso cerrar; el guard no la veia porque miraba prefijos de nombre. Ahora lee el bit
cacheado del banco (`graph_project_used()`), y el unico lector del flash sigue siendo `graph_bank_refresh()`.
2. **`tests/render_flash_test.py` mide el grafo de llamadas**: desde `ui_draw` y `ui_leds` ninguna funcion alcanzable
puede llamar al driver de flash ni tocar `proj_scratch`, y el mensaje nombra la cadena. Con el arbol de v3.5.78
falla con `proj_import <- project_used <- act_ready <- oct_leds <- ui_leds`; con este, pasa. Autocomprobacion de una
llamada de profundidad incluida.
3. **La restauracion es transaccional, y ahora se prueba como estado**: un registro 0xFF, uno con magia danada, uno
con motor 250 o `== NENGINES` (hash recalculado) y uno con tamano +4 se rechazan y el estado vivo queda identico
(FNV-1a de pistas, cancion, kits, macros, motion y nombre), con control positivo del mismo registro intacto.
4. **`tools/fm1_winusb.py` ya no revienta al importarse fuera de Windows**: `ctypes.WinDLL("setupapi")` corria al importar, asi
que en el corredor Linux `tests/fm1_winusb_cli_test.py` veia un traceback antes de argparse y el gate `host tests`
quedaba rojo por una herramienta, no por la unidad. Las DLLs cargan solo en Windows; en otro host cualquier peticion
dice una frase, nombra WinUSB y sale con 2 (el mismo codigo que "no ligado a WinUSB"), y `--help` contesta igual.
5. **El ELF exacto de v3.4.64, medido otra vez**: `draw_graph+0x200` es `[sp+8] = r2` justo despues de `call graph_h`,
y `RETS graph_h+6` es el `rets` que queda de la llamada interna de `graph_h` (vuelve con `pc = [sp++]`). El par es
coherente: no hubo salto salvaje, el nucleo no pudo buscar una instruccion valida de `draw_graph`. `PAGES[68]` es
PROJECT en el arbol del tag. Todo en `docs/FASE3_113_RENDER_FLASH_2026-12-25.md`.

## v3.5.78 — El supervisor de audio se decide en una funcion con estado, y el gate dejo de contar la 10 kHz.

Tres rojos de CI que se tapaban entre si, resueltos por su causa:

1. **`t5_ms_account` costaba 19 contra un presupuesto de 5** (`target cost of the render loops`). El supervisor de
audio vivia dentro del `while` que cuenta milisegundos, asi que sus 14 instrucciones por vuelta eran "el reloj".
Ahora es `t5_audio_sup()` (`noinline`, una llamada por milisegundo) y la decision vive en `hal/fm1_audio_sup.h`, con
la linea del tick en 6 y la del supervisor en 0 (codigo recto, sin bucle). No se subio ningun umbral de memoria.
2. **La regla de la primera mitad era un agujero**: `seen && ++still` no disparaba nunca si el contador seguia en 0
al arrancar el flujo. Ahora la unica referencia es el bit de ALNK0: habilitado y sin avanzar durante 0,5 s es un
cuelgue, se haya renderizado antes o no. `tests/audio_sup_test.c` (host, nuevo) recorre las ocho transiciones:
detenido a proposito, habilitado sin renderizar, lento, stop/start, wrap de 32 bits y el tick exacto de la ventana.
3. **El test del espejo se ponia rojo en un runner con red**: su caso negativo podia instalar la toolchain real desde
pkgman. Ahora usa un pin que ningun archivo puede cumplir, asi que lo unico posible es "nada se descomprimio".

Y el exceso de 20 B de `voice + mod`, sin tocar el cap: `dx_run` y `dx_run_sn` repetian el mismo par de topes de
velocidad que el bloque de llamada de `eng_drum.c` puede hacer una vez (32 B medidos por el modelo del sueldo, y
la misma semantica, porque los dos reciben el `v->vel` de la misma voz). El numero final lo da el ELF del runner.

## v3.5.77 — El supervisor de audio salia de `hal/`, y esa regla tenia cuatro jobs en rojo.

Con la descarga arreglada (v3.5.76, abajo) los builds por fin compilaron, y el primer fallo real fue este: el
supervisor de audio de `main.c` leia `FM1_ALNK_CON0` y pedia el reset con un store crudo a `0x10000u`. La regla del
build -- `src/*.c` y `loader/*.c` no nombran un registro ni una direccion de ventana -- lo rechazo con tres `FAIL` en
los cuatro trabajos que compilan (target, `FELUCCA_FLASH=0`, host, emulador). No es un error de estilo: el acceso a un
registro esta en `hal/` para que exista un solo lugar donde el mapa de memoria puede estar mal. Ahora hay
`fm1_audio_running()` (`hal/fm1_audio.h`) y `fm1_reset_now()` (`hal/fm1_sys.h`): el mismo bit, el mismo store y en el
mismo orden, con nombre. `python3 -c "import build; build.mmio_check()"` da 0 errores.

## v3.5.76 — El fix del descriptor USB queda marcado como hipotesis, con las alternativas medidas.

`wTotalLength 0x41 -> 0x25` no es la causa demostrada de `MMSYSERR_NOMEM`: es la correccion de la unica regla de
la clase que el descriptor rompia, y una hipotesis sobre el sintoma. Queda asi en el codigo (`firmware/src/usb.c`,
arriba de `D_MIDI`), en el CHANGELOG y en `docs/FM1_USB_CRASH_CAPTURE.md` seccion 10, con la tabla de hechos.
Descartadas con medicion: la interfaz AC sin terminales (legal, USB MIDI 1.0 anexo B.2/B.3), la capa Python, la
falta de memoria del host y una instancia de driver vieja. Hecho nuevo: las capacidades del puerto traen
`wMid = wPid = 0xFFFF` y `vDriverVersion` = el `bcdDevice`: el driver nunca lleno sus datos, asi que el fallo es
al instanciar el dispositivo. Nuevo `tests/usb_unit_desc_match_test.py`: el descriptor de la unidad es byte por
byte el de este arbol como build solo MIDI, salvo ese byte. La prueba que falta no cambia: instalar la correccion
y correr `tools/fm1_midi.py --check`.

Y el mismo dia, lo que impedia publicar esto: **CI no llegaba ni a compilar**. Los 4 jobs morian antes del primer
`clang` con `could not fetch the pi32v2 toolchain (4 attempts)` y `could not clone the AC79 SDK branch ... from gitee`
-- los dos hosts del vendor, desde un runner de GitHub. Los dos insumos estan fijados por SHA-256, asi que un espejo
no puede cambiar que se compila, solo de donde llegan los bytes: el release `build-inputs` de este repositorio
lleva el archivo de la toolchain (26 027 508 B, sha256 `a1545cdd...`, el mismo pin de `tools/toolchain.sha256`) y
los tres blobs del SDK. `tools/get_toolchain.sh` y `tools/get_ac791n.py` prueban ese espejo primero y el sitio del
vendor despues; cada archivo se verifica antes de escribirse y un espejo que sirve otros bytes se rechaza sin
escribir nada (el job de paridad ya no clona 1.1 GB: usa los tres blobs). `tests/mirror_fetch_test.py` lo prueba con
un servidor local, incluido el caso negativo.

## v3.5.75 — El registro de cuelgue son 96 bytes, y ahora lo exige el compilador; captura por 0x14 probada de punta a punta.

`fm1_crash_t` medía 96 B en el código y en el test, y dos documentos decían 92. Se midió con `offsetof` (24 palabras,
`magic` en 0, `gx` en 92) y se corrigió el texto. `firmware/hal/fm1_crash.h` lleva `_Static_assert(sizeof(fm1_crash_t)
== 96)`: un build con otro ancho no compila, en vez de mandar bytes que el PC no sabe leer. Nuevo
`tests/fm1_crash_frame_test.py`: el `ota.c` del firmware arma la respuesta de `0x14`, el test C la guarda como hex y la
herramienta del PC la decodifica, con las 24 palabras comparadas una por una, nonce, CRC y una trama con un byte
cambiado que debe ser rechazada. `tools/fm1_crash.py` gana `--hex` para decodificar una captura guardada y escribe los
papeles del registro (fecha UTC, puerto, host, protocolo, nonce, CRC, identidad 0x12). Leído del hub, sin driver, la
unidad corre un build **solo MIDI** (`bcdUSB 0110`, clase `00 00 00`, `bcdDevice 0300`, 101 B de configuración): no es
el release por defecto. La lectura física sigue bloqueada: los dos extremos MIDI devuelven 7 (MMSYSERR_NOMEM) y esta
sesión no escribe en la flash. Clases: HOST, USB, CI bloqueada por la descarga del SDK, UNIT sin registrar.

## v3.5.74 — El descriptor USB MIDI decia 65 bytes donde los jacks terminan en 37. Windows responde NOMEM.

En esta PC, con el FM-1 conectado, `midiInOpen` y `midiOutOpen` sobre `Felucca` devuelven 7 (MMSYSERR_NOMEM), y el
GS Wavetable abre con 0. Un programa C nativo (prototipos del SDK, sin ctypes) da los mismos codigos, asi que la
capa Python no es la causa; igual se le declararon todos los prototipos, que faltaban. Los descriptores reales de la
unidad se leyeron del hub con SetupAPI y se compararon con la tabla 6-2 de USB MIDI 1.0: el header MS declara
`wTotalLength` 0x41 (65) cuando la suma es el header y los cuatro jacks, 37 (0x25). El campo contaba 28 bytes de mas,
que son los dos endpoints, y un driver que camina con el cae dentro de ellos. El byte se corrige en `src/usb.c` y
`tests/usb_desc_test.c` ahora exige la suma en las 32 variantes. La prueba de unidad queda bloqueada: el fix necesita
un firmware nuevo en la unidad, y esta sesion no escribe en su flash. Clase de evidencia: HOST, USB, UNIT sin verificar.

## v3.5.73 — El audio tiene su propio supervisor, y no le pregunta a su propia interrupcion. "DMA activo pero que no avanza" era la unica familia sin detector: cada numero que podia mostrarla (mitades, carga, max_us) salia justo de la ISR que se habia parado, asi que un flujo muerto y una unidad muerta se veian igual desde adentro. Ahora el tick de 10 kHz de TIMER5 (otro reloj, otra interrupcion) mira el bit de habilitacion de ALNK0 y el contador de mitades: medio segundo con el flujo encendido y ninguna mitad renderizada no es un bloque lento (725 us), y pide el reset del nucleo para que el arranque escriba el registro del cuelgue con AUD. Con el flujo apagado a proposito (pagina roja, UBOOT) no mira nada. `tests/audio_supervisor_test.py` lo sujeta y rechaza cuatro muestras defectuosas.

## v3.5.72 — (final) La calibracion de hardware ya no puede congelar la unidad: sus tres esperas alimentaban el vigilante y salian solo por `fm1_ms` (TIMER5) o por una tecla de piano, que TIMER5 escanea. Con el reloj detenido no pasaba ni una cosa ni la otra: espera infinita con el vigilante alimentado, sin reinicio y sin pagina roja. Ahora llevan un contador propio (`SETUP_SPINS`), la misma regla que `fm1_mc_wait` y `fl_wait_ready`, y `tests/blocking_waits_test.py` lo sujeta rechazando tres muestras defectuosas.

## v3.5.72 — El registro de un cuelgue se puede leer por SysEx otra vez: `0x14` vuelve encendido. Se habia apagado en v3.5.70 porque +302 B no entraban en `core + unattributed` (60 702 de 60 400); ahora esos 302 B se declaran como crecimiento autorizado en target.yml con su numero, y la zona de la app conserva su margen (XIP libre ~3 384 B sobre un piso de 2 304). El registro (92 B: clase, reset, PC, LR, SP, estado del nucleo 1, contadores de audio) sale con CRC y nonce, y `tools/fm1_crash.py` lo decodifica. La fila CAUSE de la pagina roja nombra ahora el paro: VDDIO LOW, VCM o 1V2 en vez de llamar "HANG (WDT)" a un riel que se hundio (el nombre se calcula una sola vez y la fila ID imprime el mismo; tests/crash_reset_test.c sujeta las cuatro palabras). Los dos crecimientos quedan declarados con su medicion en tests/module_budget.json y en target.yml; los pisos de memoria no se tocaron y XIP queda con 3 462 B libres.

## v3.5.71 — La espera del segundo nucleo tiene dos topes y no uno: `fm1_mc_wait` corria dentro de la ISR de audio con solo TIMER4 como plazo, y con el reloj detenido el bucle no terminaba: la ISR no volvia, el bucle principal no corria y el vigilante reiniciaba con audio y bucle parados a la vez, la misma familia de la captura del 2026-12-24. Ahora tiene el plazo y un contador (`FM1_MC_WAIT_SPINS`), igual que `fl_wait_ready` en el flash; la espera del arranque lleva la misma regla (`FM1_MC_START_SPINS`). `tests/mc_wait_bound_test.py` lo sujeta y rechaza dos muestras defectuosas.

## v3.5.70 — Los tres reinicios de alimentacion dejan registro: P3_RST VDDIO, VCM y 1V2 arman el mismo registro ambiente que el vigilante (mascara CR_RST_AMBIENT), asi que un riel que se hundio ya no reinicia la unidad en silencio; la pagina roja lo dibuja y la fila ID lo nombra, y la fila CAUSE nombra la clase. Poner el nombre del paro en CAUSE cuesta 4 B mas de los que `graph (the pages)` tiene, medido en dos builds dirigidos (117 004 de 117 000): queda anotado y esperando un recorte real en ese modulo. tests/crash_reset_test.c sujeta la regla del arranque, el registro, la pagina dibujada y la fila ID para los cuatro reinicios.

Los tres reinicios de alimentacion dejan registro: P3_RST VDDIO, VCM y 1V2 arman el mismo registro ambiente que el vigilante (mascara CR_RST_AMBIENT), asi que un riel que se hundio ya no reinicia la unidad en silencio; la pagina roja lo dibuja y la fila ID lo nombra, y la fila CAUSE nombra la clase. Poner el nombre del paro en CAUSE cuesta 4 B mas de los que `graph (the pages)` tiene, medido en dos builds dirigidos (117 004 de 117 000): queda anotado y esperando un recorte real en ese modulo. tests/crash_reset_test.c sujeta la regla del arranque, el registro, la pagina dibujada y la fila ID para los cuatro reinicios.

## v3.5.69 — Correccion de este registro (2026-12-25, fase 10): esta version NO lleva el margen de la pagina de crash. El margen se escribio, se miro en el frame renderizado y el build dirigido lo rechazo: `graph (the pages)` 117 010 de 117 000 y `ui (the rest)` 132 804 de 132 800, los dos sobre su tope, por dos constantes distintas. Se revirtio en `799a76ad`, antes del paquete. El paquete de v3.5.69 es el de v3.5.68 mas el numero de version; las fases 7 a 9 de la serie son medidas, herramientas y pruebas, no firmware.

Correccion de este registro (2026-12-25, fase 10): esta version NO lleva el margen de la pagina de crash. El margen se escribio, se miro en el frame renderizado y el build dirigido lo rechazo: `graph (the pages)` 117 010 de 117 000 y `ui (the rest)` 132 804 de 132 800, los dos sobre su tope, por dos constantes distintas. Se revirtio en `799a76ad`, antes del paquete. El paquete de v3.5.69 es el de v3.5.68 mas el numero de version; las fases 7 a 9 de la serie son medidas, herramientas y pruebas, no firmware.

## v3.5.68 — Una sola regla decide las dos paginas de crash (magic, incidente, rondas): un .noinit frio ya no dibuja un cuelgue que no ocurrio y un ciclo de arranque no redibuja el mismo. Con los bytes que devuelve ese duplicado, el bucle deja de alimentar al vigilante en un cuadro STALL, asi que un reloj de milisegundos detenido resetea con stage 10 en vez de congelarse sin rastro.

Una sola regla decide las dos paginas de crash (magic, incidente, rondas): un .noinit frio ya no dibuja un cuelgue que no ocurrio y un ciclo de arranque no redibuja el mismo. Con los bytes que devuelve ese duplicado, el bucle deja de alimentar al vigilante en un cuadro STALL, asi que un reloj de milisegundos detenido resetea con stage 10 en vez de congelarse sin rastro.

## v3.5.67 — Integridad de ejecucion: el manejador de excepcion fija el contador de mascara (255) despues del cli, asi que ningun irq_save/irq_restore dentro de la captura puede ejecutar sti con el registro a medio escribir; el par ya saturaba en 255, y la prueba estatica nueva lo sujeta.

Integridad de ejecucion: el manejador de excepcion fija el contador de mascara (255) despues del cli, asi que ningun irq_save/irq_restore dentro de la captura puede ejecutar sti con el registro a medio escribir; el par ya saturaba en 255, y la prueba estatica nueva lo sujeta.

## v3.5.66 — La pagina de cuelgue del arranque: el defecto queda diagnosticado y medido, y el cambio se revierte porque no entra en los topes

El arranque dibujaba la pagina de cuelgue con dos solas condiciones: el reset lleva el bit de vigilante y `fm1_crash_log[0].vec` vale `0xFFFFFFFF`. Nunca preguntaba si el registro era de esta unidad ni si ya se habia mostrado. De ahi salen dos casos reales: un `.noinit` frio lee `0xFFFFFFFF` (RAM borrada) y dibuja un cuelgue que no ocurrio, sin ID, sin PC y sin etapa; y como el registro sobrevive al reset, un ciclo de arranque que termina siempre en vigilante redibuja el mismo cuelgue en cada vuelta.

Se implemento `cr_page_show()` (una sola decision para las dos paginas, con el vector como constante) y `cr_hang_show()`, con ocho casos de prueba en host. **El build dirigido al AC791N lo rechazo dos veces**: `core + unattributed` 60 414 y despues 60 436 sobre un tope de 60 400, y `graph (the pages)` 117 012 sobre 117 000 (runs 1b1ad288 y af52d259). Los dos modulos estaban exactamente en su tope antes del cambio, con cero bytes libres, y esta fase no mueve topes. El cambio se revierte entero: el firmware de v3.5.66 es el de v3.5.65 y el defecto pasa a pendiente con su costo medido, documentado en `docs/MASTER_CRASH_RECOVERY.md` §15bis.

## v3.5.65 — Audio: mute is a level in the mixer now, through the ramp it already had (17 842 -> 10 549 with five parts muted); the ladder from one to six tracks is measured in samples (17 851 of 32 767, 54.5 % of full scale, no voice left after a note off, no click on a preset change under load).

Audio: mute is a level in the mixer now, through the ramp it already had (17 842 -> 10 549 with five parts muted); the ladder from one to six tracks is measured in samples (17 851 of 32 767, 54.5 % of full scale, no voice left after a note off, no click on a preset change under load).

## v3.5.64 — El audit de XIP acepta el crecimiento medido del reporte de cuelgue y escribe la razon en el snapshot; con eso host tests vuelve a verde

El audit de XIP acepta el crecimiento medido del reporte de cuelgue y escribe la razon en el snapshot; con eso host tests vuelve a verde

## v3.5.63 — El registro del cuelgue muestra el incidente anterior en la pagina roja (PV n dir), escrito desde el mismo compare que numera el nuevo; y el test multicore deja de esperar diez minutos por modo

El registro del cuelgue muestra el incidente anterior en la pagina roja (PV n dir), escrito desde el mismo compare que numera el nuevo; y el test multicore deja de esperar diez minutos por modo

## v3.5.62 — Cierre de las tres fases de estabilidad: el par del incidente anterior no entra en core + unattributed (tres mediciones), se revierte sin publicar sobre un tope; quedan los arreglos de CI, el test multicore y la documentacion medida

Cierre de las tres fases de estabilidad: el par del incidente anterior no entra en core + unattributed (tres mediciones), se revierte sin publicar sobre un tope; quedan los arreglos de CI, el test multicore y la documentacion medida

## v3.5.61 — El registro de cuelgue llega a la pagina roja: el incidente anterior se imprime como PV n y su direccion, con el guardian fuera de linea para no pasar el tope del cajon

El registro de cuelgue llega a la pagina roja: el incidente anterior se imprime como PV n y su direccion, con el guardian fuera de linea para no pasar el tope del cajon

## v3.5.60 — El registro de cuelgue llega a la pagina roja: el incidente anterior se imprime como PV n PC dir, y por fin el par sobrevive en el build de destino (la consola se compila fuera)

El registro de cuelgue llega a la pagina roja: el incidente anterior se imprime como PV n PC dir, y por fin el par sobrevive en el build de destino (la consola se compila fuera)

## v3.5.59 — El registro guarda el número y el PC del incidente que reemplaza; medido: NO llega al binario de destino con la consola compilada fuera

`fm1_cr_prev[2]` son dos palabras de `.noinit` que guardan el número y el PC del incidente que el siguiente hang
reemplaza, escritas antes de la copia en `fm1_crash_log_add`. El guardián vive en `fm1_crash.h` porque
`crash_record_test` y `crash_report_test` incluyen ese header solos.

**Lo que el ELF de este mismo commit dice, y no es lo que se buscaba.** `llvm-nm` no encuentra `fm1_cr_prev` y
`strings felucca.bin` no encuentra `prev_pc`: en el build de destino la consola (`console.c`) se compila fuera, ese
par de palabras no lo lee nadie, y el compilador las borra junto con las dos escrituras. `.noinit` sigue en
15 636 B y XIP en 580 540 B, igual que antes del cambio. Lo que falta es leerlo desde la **página roja**, que sí se
compila siempre; esa parte es el pendiente nombrado de la próxima sesión, y hasta entonces esta entrada no promete
nada en la unidad.

## v3.5.58 — El registro del cuelgue guarda el incidente y las marcas que sobreviven; la espera del flash se mide en ticks y libera 276 B de RAM; el cajón core + unattributed queda en 60 378 de 60 400; y dos núcleos rinden la misma mezcla que uno, probado en muestras

El registro del cuelgue guarda el incidente y las marcas que sobreviven; la espera del flash se mide en ticks y libera 276 B de RAM; el cajón core + unattributed queda en 60 378 de 60 400; y dos núcleos rinden la misma mezcla que uno, probado en muestras

## v3.5.57 — The crashed page's VEC row prints the record's own vector word: a watchdog stop reads VEC FFFFFFFF NO VECTOR instead of the invented 000000FF, and a new crash_hang frame in the sweep draws that record

The crashed page's VEC row prints the record's own vector word: a watchdog stop reads VEC FFFFFFFF NO VECTOR instead of the invented 000000FF, and a new crash_hang frame in the sweep draws that record

## v3.5.56 (1) — dos marcas que dicen en qué familia se cayó, y un caso que se puede correr

La captura del 2026-12-24 no puede separar tres familias que se ven igual en la pantalla: la ventana de flash abierta
(XIP apagado), interrupciones enmascaradas con una espera dentro, o un reloj o alimentación que paró el chip.

Ahora hay **dos marcas de un byte** en `.noinit`: `FM1_CR_INFLASH` la sube cada entrada al flash y la baja cuando
vuelve; `FM1_CR_IROFF` dice que en ese instante había interrupciones enmascaradas. Una llamada que no vuelve deja su
marca arriba —eso es todo el punto—, el arranque las copia al registro antes de borrar el byte, y la página las
muestra como `/XIP` y `/IRQ` en la fila del reset. Las dos familias que no llevan sufijo son la tercera.

`tests/flash_window_test.c` (en `run_tests.sh`) **hace correr el `fm1_flash.h` real en x86**: los SFR apuntan a una
estructura en RAM, el chip nunca responde y TIMER4 está congelado. Comprueba que la espera vuelve, que XIP y la máscara
se restauran, y que un reset en medio de la llamada (`longjmp`) deja XIP apagado con las dos marcas arriba. Es el caso
reproducible que la fase anterior debía y no tenía; la espera acotada de v3.5.54 es lo que lo hace pasar.

Busqué las otras salidas: `SFC_CON = 0` aparece **una sola vez** en todo el firmware (`fm1_flash.h`, dentro de
`fl_enter`), así que apagar XIP sin pasar por ahí no es posible, y toda espera del driver ya está contada.

## v3.5.55 (1) — la página del cuelgue deja de mentir en dos líneas

La captura del 2026-12-24 en la unidad decía `VEC 000000FF IRQ` y `AUD+3`. Ninguna de las dos cosas era cierta:

- Un reinicio por vigilante **no toma vector**: el registro guarda `0xFFFFFFFF`, la página lo recortaba a `0xFF` y el
  nombre de respaldo decía `IRQ`. Ahora dice **`NO VECTOR`**.
- `AUD+3` son **tres mitades, dos milisegundos**, no un audio que sobrevivió al bucle. Con 1 378 mitades por segundo,
  una diferencia menor a 64 mitades (~46 ms) es el bloque que estaba en vuelo cuando se pararon los dos. La página
  agrega **`TOGETHER`** en ese caso, y sólo dice `IN ISR` cuando de verdad el cuelgue ocurrió dentro de la ISR.

Las dos lecturas viven en `crash_info.h` (`cr_vec_name`, `cr_hang_audio_kept`) y las usan la pantalla y la consola.
Comprobado en este host: `tests/crash_report_test.c` (con los cinco casos del umbral y el recorte de 32 bits) y
`tests/crash_stability_test.py` verdes; los dos fallan si alguien vuelve a llamar `IRQ` a un vigilante.

## v3.5.54 (1) — una espera del flash ya no depende sólo de un reloj

La captura del 2026-12-24 en la unidad física dice `CAUSE HANG (WDT)`, `LOOP 139924ms`, `AUD+3`, `PAGE 71` (ARP) y
nada más: ni vector, ni PC, ni pila. El audio avanzó tres mitades (2 ms) después de la última vuelta del bucle, así
que el bucle y la ISR de audio se pararon **a la vez**, que es lo que pasa cuando XIP está apagado y no se devuelve.

Encontré una espera así en el driver: `fl_wait_ready` sólo terminaba cuando TIMER4 pasaba de su plazo. Un reloj
congelado dejaba `dt` en cero para siempre dentro de la ventana de flash. Ahora la espera lleva también un contador
(`max_us / 2 + 64` vueltas): con reloj sano termina por su plazo, con reloj congelado termina por el contador y la
operación devuelve `-4` en vez de colgar la unidad. Ningún plazo, vigilante ni presupuesto se movió.

`tests/flash_wait_bound_test.py` exige un contador en **toda** espera de `fm1_flash.h`, y se autocomprueba con una
espera que sólo mira el reloj y un bucle vacío. La lectura completa de la captura, campo por campo, está en
`docs/MASTER_CRASH_RECOVERY.md`.

## v3.5.53 (2) — el instalador acepta el paquete que su firma nombra


El instalador rechazaba todo paquete con `The package's Ed25519 signature does not verify against the key pinned in
this page` y el detalle `the signature names firmware this build does not have (felucca.fwsc)`. La firma se escribe
cuando existe el build, así que nombra el archivo del build (`felucca.fwsc`); el sitio publica el mismo archivo con el
nombre de la release (`felucca-v3.5.53.fwsc`). La página comparaba los dos nombres literalmente y daba por ausente un
paquete cuyos bytes son exactamente los firmados.

Ahora cualquier `.fwsc` que nombre la firma se resuelve al paquete que el registro del build nombra, y el SHA-256
sigue siendo la comprobación: la imagen (`felucca.bin`) y el cargador (`loader/ota.bin`) se siguen emparejando por su
propio nombre, y una firma cuya hash no coincida sigue cerrando INSTALL.

## Lo que se midió y no entra: comprimir GENRE, RECIPE o TP con LZ4

Se midió la compresión real de las tablas grandes del ELF (zlib -9, como cota optimista del LZ4 que el árbol usa):

| tabla | tamaño | comprimida | ratio | ¿se puede empaquetar? |
|---|---|---|---|---|
| `GENRE` | 2 352 B | 1 641 B | 70 % | **no**: lleva punteros |
| `RECIPE` | 1 044 B | 684 B | 66 % | **no**: 87 punteros (ya documentado en `lz4_tab.c`) |
| `TP` | 1 524 B | 473 B | 31 % | **no**: `param_desc_t`, nombres por puntero |
| `PN_PACK` | 2 051 B | 1 933 B | 94 % | técnicamente sí, y no vale la pena |
| `PRESET_BLOB` | 7 245 B | 6 846 B | 94 % | ídem |

`tools/gen_lz4_tables.py` rechaza una tabla con una reubicación, y con razón: los bytes del objeto llevan la
dirección enlazada y ningún `memcpy` la reconstruye (`gen_lz4_tables.py:182`). Las tres tablas con mejor ratio son
justamente las que tienen punteros, así que el mecanismo LZ4 del árbol **no puede** devolver esos bytes. Queda
documentado para no volver a intentarlo a ciegas.

## v3.5.53 — la ventana de páginas gana 156 B: el cuerpo de MASTER EQ es una regla

La respuesta de MASTER EQ se pintaba dos veces: un degradado de tres pasos por columna y, debajo, una segunda pasada
de relleno del suelo. Ahora el cuerpo de cada columna es **una regla**, del mismo color que antes (tema para un
refuerzo, acento para un corte) y desde la curva hasta los 0 dB, así que la forma se lee igual; lo que se fue es el
sombreado escalonado y la pasada que repintaba las mismas filas.

Medido en el build de destino:

| | antes | ahora |
|---|---|---|
| `graph (the pages)` | 116 972 / 117 000 (**28 libres**) | 116 816 / 117 000 (**184 libres**) |
| imagen | 580 544 B | 580 384 B |
| XIP libre | 3 826 B | 3 922 B |

**Lo que no entra todavía, y por qué.** Las filas `EV` (migas) y `UP` (uptime y PSR) de la página 2 del informe se
implementaron y se midieron cuatro veces: cuestan **204 B** donde se escriban (empaquetadas o no, con los escritores
en línea o fuera de línea), y además el compilador emite una copia de 30 B del escritor de migas en `voice + mod`,
que tiene 8. Con los 184 B libres de ahora la fila cabe en páginas, pero `voice + mod` sigue 22 B arriba. El
`always_inline` se probó y **empeoró** la imagen (+102 en `voice + mod`, +214 en el secuenciador): está revertido.

## v3.5.52 — las dos esperas de TIMER4 tienen tope, y el hold del informe se alimenta

Dos esperas del HAL giraban sin cota: `fm1__wait(us)` en `fm1_input.h` y `fm1_delay_us()` / `fm1_delay_ms()` en
`fm1_time.h`. Las dos esperan que un contador avance, y ninguna contaba las vueltas. Si el reloj no avanzaba, el
firmware quedaba ahí para siempre, con el watchdog como única salida y sin registro. Ahora las tres cuentan con
`FM1_WAIT_SPINS` (4 000 000) en `firmware/hal/fm1_wait.h`, y las dos funciones de retardo devuelven `int`: 1 si
midieron el tiempo, 0 si cortaron. `tests/hal_wait_test.c` prueba los casos con un contador que el test controla.

`crash_hold()`, la espera entre las dos páginas del informe de fallo, se alimentaba al watchdog una sola vez, así
que un reloj muerto cortaba el informe. Ahora son 22 tramos de `fm1_delay_ms(100u)` con `fm1_wdt_feed()` entre
ellos, y el corte queda en `CRASH_HOLD_SPINS` (`firmware/src/crash_hold.h`).

La prueba de estrés creció: notas colgadas, ventanas compartidas y cambios de preset bajo un acorde
(`tests/poly_stress_test.c`). `--stack-peak` deja de publicar la pila de la UI como si fuera la del firmware: el
número era el del arnés, con un cuadro de 230 552 B; ahora mide el audio, que es lo que se comprueba contra los
6 144 B del núcleo 1.

El costo medido en el build de destino es +6 B en `core + unattributed` (60 400 / 60 400), y el resto de las
ventanas no se movió.

## v3.5.51 — los nombres de las migas, una tabla; y el tag que el workflow sí puede crear

Los nombres de los eventos del informe de fallo eran un `switch` de seis ramas en `crash_info.h`, inlineado en cada
lugar que lo llamaba, y con una copia fuera de línea de 30 B que caía en `voice + mod` (un módulo que no tiene nada
que ver). Ahora son una tabla (`CR_EVT3`) con un solo lector, y el lector es `always_inline`: el consola y la
pantalla leen la misma palabra y no se emite ninguna copia.

La página 2 del informe perdió su título `TRACE`: se dibujaba en la fila 4 en `AF_S` y el panel se lo comía, 38 B
de tinta que nadie veía. Las migas `EV` (los últimos cuatro eventos del anillo de `felucca_dbg`) están construidas y
medidas, y **no entran todavía**: con la fila puesta el build de destino da `graph (the pages)` 117 102 / 117 000 y
`voice + mod` 15 422 / 15 400 (runs 51352672954 y 51356029889). Cuestan 158 B y la ventana tiene 18, así que la fila
espera al recorte que las pague dentro de este módulo; nada se publica por encima de un tope.

**El release.** `tag-and-publish.yml` comparaba el commit que se le pide en el dispatch como texto contra los 40
caracteres de `HEAD`, así que un sha corto (`b9bbbb5d`) nunca coincidía con su propio árbol y el run se negaba a
etiquetar: es donde murieron los dos reintentos posteriores a v3.5.36 (runs 51208597827 y 51209341402). Ahora el
commit se resuelve con `git rev-parse` primero y después se comparan dos shas completos. El tag manual `v3.5.47`
(puesto a mano contra el que crea el workflow) se borró, local y remoto.

## v3.5.50 — las 28 barras del visualizador de HOME: un solo hueco, ninguna corta

Las 28 bandas del bay de HOME (`ui_being.c`, `gw_draw_forge_bay`) se dibujaban con el ancho fijo `step - 1` y la
posición `i * (gw - 4) / WF_BANDS`: la división truncada daba un paso de 6 px en unas juntas y de 7 en otras, así que
dos vecinas quedaban a 1 px en un lugar y a 2 px en el siguiente — la fila se leía como barras que se pegan y barras
que flotan — y la última terminaba 4 px antes del borde derecho del bay. Ahora cada barra es la rebanada de su propia
banda (5 o 6 px) y el hueco es el del bay, 1 px, en las 27 juntas.

Lo medí con una sonda en el host sobre este mismo árbol, no a ojo: `QUANTUM`, `home`, `gw_draw_forge_bay` imprimía
`bx, bw, bh, top_y, gx0, gw, gy0` de cada banda. Antes: `bx` 14, 20, 27, 34, 41 … 199 con `bw = 5` siempre (paso 6, 6,
7, 7, 7 …), de `gx0 = 12` y `gw = 196`. Después: la misma `bx` y `bw` 5 o 6, de modo que `bx + bw + 1` vale la `bx`
de la banda siguiente en las 27 juntas y la última barra llega a 204, dentro del bay que termina en 207.

La captura antes y después es el mismo `home` de `QUANTUM` en el host: 415 px cambian, todos dentro de la fila de
barras (filas 92..140, columnas 12..208); nada más del visualizador se mueve. No encontré ninguna barra fuera de su
caja ni pisando a otra con esta geometría, ni antes ni después: lo que había era el reparto irregular.

## v3.5.49 — auditoría de causas de fallo: el scope y la grabación del SLICER

Segunda pasada de la auditoría, sobre las clases que faltaban: los índices que vienen de la tabla de páginas o del
banco FM6 en flash, y las lecturas fuera de rango en los buffers del scope y en las grabaciones del SLICER.

**Un defecto real, y es una división por cero.** El reloj de pasos del SLICER dividía por `song.g[G_BPM]` sin
guarda (`slicer.c`, `sl_enter`): era la única división por el tempo que quedaba en el camino de audio. `fx.c`
(`beat_samples`) ya trataba un tempo 0 como 120 "para que un BPM 0 de un momento nunca divida", pero el SLICER no.
Un tempo 0 —de una memoria, de una edición o de una conversión— trababa la unidad dentro de la interrupción de
audio. Ahora usa la misma regla: menos de 40 se lee como 120.

**Los índices, revisados y limpios.** `page_ok` limita toda página que llega a `PAGES[]` (`cur_page`, `page_visible`,
`page_first`, `ui.fam_last` al volver a una familia, y `ui.plk_src` con `lock_page_ok`), y el número de página solo lo
escriben la tecla y el menú, nunca una memoria. El banco FM6 limita por partida doble: `fm6_bank_slot` deja el índice
en 0..31 y `fm6_slot_ok` exige que ese lugar tenga voz antes de que `fm6_bank_read` lo toque; el parámetro SLOT no pasa
de `FM6_OWN + FM6_NBANK`. No se corrigió nada ahí porque no había nada que corregir.

**Lo que sí estaba flojo, y queda atado.** La traza del scope (`ui_graph.c`, `graph_scope`) lee
`scope_snap[trig + x]` **sin máscara**: cabe porque el anillo tiene 256 muestras y hay 16 de búsqueda de disparo más
220 de panel, pero nada lo decía. Ahora un `_Static_assert` lo exige, así que un panel más ancho o un anillo más corto
rompen la compilación en vez de leer fuera. Y la lectura de la repetición (`sl_seg`) restaba 1 a `sl.rec` sin
comprobar que hubiera grabación: la invariante se cumplía (una repetición solo se arma con al menos 256 muestras),
pero un `slicer_drop` la deja en 0 bajo un `sl.loop` vivo. Ahora lee la muestra 0 en ese caso, nunca `-1`.

**La prueba.** `tests/slicer_test.c` gana el caso 7: un tempo 0 con el reloj de pasos andando a 120 (su largo de paso
se compara con el de 120 BPM), 1 061 repeticiones con 14 devoluciones del buffer —el camino de `perform.c`, que lo
pide prestado para su REPEAT— y 300 barridos de modo/patrón/rate/profundidad con BPM 0 y 40..240 y el buffer
devuelto. Después de cada bloque se comprueba `sl.rec <= SL_FR`, `sl.loop <= 2 * SL_FR` y, con repetición viva,
`sl.rq >> 16 < sl.rec`. Verde en este host con ASan y UBSan. Con la guarda quitada, la misma prueba da
`int-divide-by-zero` en `sl_enter` (línea 122): el defecto era real y la prueba lo alcanza.

## v3.5.48 — auditoría de causas de fallo: divisiones, índices restaurados y `t->engine`

Se revisaron las tres clases en todo `firmware/src`, y se escribió la prueba que las sostiene:
`tests/restore_bounds_test.c` (ASan/UBSan), con 1 024 números de motor por cada ayudante, 600 registros de basura
—todo `0x00`, todo `0xFF`, `0x55`, `0xAA` y barridos aleatorios con semilla fija, con y sin checksum válido y con las
magias `FUN1..FUN8`— y 200 registros válidos mutados. Si un registro se acepta, el motor de cada pista y la pista
seleccionada quedan dentro de sus tablas y cada parámetro dentro del rango de su descriptor, antes y después de
`proj_bound` y de `project_restore_runtime`. Verde en este host, con y sin sanitizadores.

Lo único que se corrigió es una comprobación **escrita dos veces** en `project.c`: la segunda repetía el mismo
`e >= NENGINES` del motor del registro. Una sola, comportamiento idéntico. Las divisiones por variable que se
auditaron ya tenían guarda (`fx_ratio_q15`, `fg_next`, `dx_mot_block`, `MS_BAR`, `motion_value`, `perf_buf_start`), y
las escrituras a `t->engine` pasan las cuatro por `eng_idx`/`eng_live` o por una comprobación propia.

## v3.5.47 — las dos figuras de FX vuelven, y la ventana de páginas recupera 124 B

El rediseño de FX se había comido dos cosas por falta de bytes: el túnel de DELAY 3 tenía cuatro anillos y el CHORUS
una traza plana. Ahora el túnel tiene seis anillos (26, 22, 18, 14, 10 y 6 px) y la traza lleva una cresta de una fila
encendida sobre su cuerpo de 2 px. Eso costó **48 B** en `graph_chorus` (1112 → 1160).

Los pagó un recorte de contenido, no un tope: salieron la diagonal punteada de unidad de DIST (decía "in = out" por
tercera vez, sobre un gráfico que ya tiene los dos ejes, la cruz de 0 dB y la curva) y las 28 barras de energía que se
pintaban bajo la respuesta de MASTER EQ (el espectro del scope, "no es una medición del EQ" por el comentario de la
propia función). `graph_tech` bajó **124 B** (6790 → 6666), así que la ventana de páginas pasa de 116 952 a **116 876 de
117 000 B, 124 B libres**, con las dos figuras adentro. `.text` 577 716 → 577 652 (−64 B); el snapshot de XIP se
re-estampó en el mismo cambio, desde el ELF del build, con el motivo escrito en el archivo.

La pantalla de fallo vuelve a tener su **segunda página**: `TRACE`, con los cuatro words de la traza de ramas
(`etm[0..3]`). Se había quitado el 2026-12-13 por falta de bytes y esa es la razón por la que BUG #113 no se pudo
reconstruir: la foto no traía la traza. Las migas y el `uptime` quedan en la consola (`crash`). La página 1 no cambia
y el barrido no mueve un frame; el reset sigue esperando 3,5 s en total.

Los 61 frames que cambian (`dist` y `master_eq` en cada paleta, las dos tomas por defecto y `MASTER_2`) los dibujó el
runner `ubuntu-24.04` y la lista de píxeles se adoptó de su artefacto, no de este host.

## v3.5.46 — el feed entra en las etapas de flash, y dos lazos se vuelven `memcpy`

El feed por frame del splash acota el arranque a **un frame más una etapa**, pero la etapa es una sola llamada que
lee o escribe un objeto entero: `autosave_boot` y `reel_boot` hacen toda su lectura adentro, y una escritura borra
(hasta 500 ms de espera del chip) y programa página por página (hasta 10 ms cada una). Un objeto de 8 KB son 32
páginas más tres borrados, y una parte gastada que responde en su límite cubre todo eso dentro de un frame.

Ahora `st_load` alimenta antes de leer, y `st_save_to` alimenta antes del borrado y una vez por página. La cota pasa a
ser una página más un borrado.

Y una victima del intento que no se queda: el lazo de copia de `st_load` se probo como `memcpy` para borrar su cuerpo,
y **el build de destino lo rechazo** — pi32v2 no tiene `<string.h>` y el libc del arbol no declara `memcpy`, asi que la
llamada compila en el host y no en la parte. El lazo se queda, y el commit lo dice en vez de fingir el ahorro.

## v3.5.45 — la página de fallo adelgaza: un cursor de renglón en vez de once argumentos

El recorte, concreto: `ui_dxb_crash.c` repetía once veces `crl(b, y); y += 18u;` — once movimientos de argumento
hacia una llamada fuera de línea y diez pasos en el sitio de llamada, en el módulo que el build de v3.5.44 midió en
**116 974 / 117 000 B (+26 libres)**.

Ahora el cursor vive en `cr_y` (una palabra de `.bss`) y `crl(b)` lo avanza. Los renglones caen en 28, 46, 64… igual
que antes: la página renderizada es **idéntica píxel a píxel** a la de v3.5.43 (comparada en HOST con `PIL`,
`identical`), y el fixture del barrido de píxeles no cambia. Ningún tope ni piso se movió.

Medido en el build AC791N, antes y después (`tools/budget.py --gate` sobre el ELF de cada versión):

| módulo | v3.5.44 | v3.5.45 |
|---|---|---|
| `graph (the pages)` | 116 974 / 117 000 (**+26**) | 116 952 / 117 000 (**+48**) |
| `ui (the rest)` | 132 790 / 132 800 (**+10**) | 132 790 / 132 800 (**+10**, sin cambio) |

22 B recuperados en el módulo apretado, y 4 B de `.bss` para el cursor (83 360 → 83 364 de 98 304). La auditoría de XIP
no encuentra funciones duplicadas en esta imagen (0 B recuperables por fusión), así que el siguiente paso grande no es un
recorte cosmético: hay que sacar código de verdad de `ui_graph.c` o cambiar la atribución de un archivo.

## v3.5.44 — el arranque ya no puede cruzar la ventana del watchdog (FASE 2, idle)

El watchdog se arma con `fm1_wdt_arm(0x0D)` — **8 s**, modo reset — como primera cosa del arranque, y el único feed
antes del loop principal era el del **tope** de ese loop. Entre las dos cosas corre el splash: `SPL_WRITE + SPL_HOLD`
= **4 500 ms** de dibujo, con un tope de `span/4 + 400` frames de 4 ms = **6 100 ms**, y una etapa de flash por frame
(autosave, cinta de TAKES, dados de la sesión), más el init de LCD y de audio.

Medido contra las constantes del árbol: al arranque le quedaban **menos de 1,9 s** de ventana para todo eso. Un NOR
gastado o un frame lento la cruza, el equipo **se resetea solo** con el splash en pantalla y sin que nadie toque nada,
y a la segunda vez el boot-guard lo manda a UBOOT. Ese es el reinicio sin interacción.

Arreglo: un `fm1_wdt_feed()` por frame en el loop del splash, antes de la etapa de ese frame. La cota pasa a ser un
frame más una etapa, no el arranque entero.

La otra causa del camino de idle ya está en v3.5.40: el contador de interrupciones perdía una actualización, las IRQ
quedaban apagadas para siempre y el equipo quedaba mudo con el loop vivo.

Pruebas: `tests/boot_order_test.py` (el armado, el feed en el loop y la aritmética contra `SPL_WRITE`/`SPL_HOLD` y la
ventana de `fm1_sys.h`). Informe: `docs/FASE2_IDLE_WATCHDOG_2026-12-23.md`. Clase de evidencia: fuentes y
constantes (HOST) más el build AC791N para los bytes. Sin unidad física.

**Y el portón de XIP, que estaba rojo desde v3.5.39.** `tests/xip_gate.py` no permite que una sección crezca contra
`tests/xip_snapshot.json`, y esta fase creció en tres: `.noinit` +4 B (la palabra `usp` del registro, v3.5.39),
`.ram_text` +20 B (el contador de interrupciones seguro, v3.5.40) y `.text` +164 B (la clase del SP en el tail, el
texto de los flags y el feed del arranque). Ningún tope se tocó: el snapshot se reescribió desde el ELF del build de
destino que ya había pasado todo, como manda la regla de la herramienta. XIP 580 080 de 584 306 B, **4 226 B libres**,
reserva y piso intactos, `.text` +0 contra el snapshot nuevo. Ese rojo es el que tenía `host tests` en rojo desde
v3.5.39 y el que retrasó los paquetes.

## v3.5.43 — la próxima foto dice de qué clase fue el SP (FASE 2)

Los dos casos abiertos (`draw_graph`, `isr_timer5`) traían `sp` en el tope del stack de supervisor. Leído el árbol
entero, **ningún código de C escribe el SP**: sólo los dos stubs (`fm1_vec.S`) empujan, y la entrada de la
excepción lo recarga al tope de `boot` en **toda** captura. Por eso ese número no distinguía nada. La
investigación completa está en `docs/FASE2_SP_GUARDA_2026-12-23.md`.

Lo que sí distingue es el SP interrumpido (`usp`), y ahora tiene clase. Bit 4 de `nested` (`FM1_CR_USP_SUP`, antes
reservado para un marcador de IRQ que nunca se escribió), escrito en el tail de XIP con dos comparaciones contra
números que el header ya tiene: si `usp` está en `[_sstack_lo, _sstack_top]`, el fallo llegó con código ya
corriendo en el stack de supervisor — una ISR o un fallo dentro del gestor — y **la función que la página nombra no
estaba ejecutando**. La página lo imprime: `SP^` (stack de supervisor), `SP!` (fuera de las dos ventanas: pérdida
real), sin sufijo (el fallo interrumpió código de tarea, sano). Ningún tope, piso ni ventana se movió.

Y un defecto que la guarda encontró, del mismo commit: la página decía `" 2ND SP!"` con el único flag del SP
puesto, o sea afirmaba un segundo fallo que `cr_nested()` negaba. Ahora cada flag se lee por separado.

Pruebas: `tests/crash_record_test.c` bloque 8 (las tres clases) y `tests/crash_stability_test.py` (el bit, la
ventana, el helper, las dos marcas y la cadena vieja ausente). Clase de evidencia: HOST.

## v3.5.42 — el cuarto anillo del túnel de DELAY 3, sin gastar un byte

El comentario de `graph_echo` decía "cuatro frames cerrándose" y el `for` dibujaba tres. `docs/FASE8_FX_AUDIT_2026-12-20.md`
lo tenía listado como el único candidato FX que cuesta **0 B de código** — el mismo loop, una vuelta más — y quedó afuera
cuando el módulo tenía 32 B libres. Ahora tiene 2 B libres y esto no gasta ninguno: cambia el tope `3 → 4` y el cuerpo
queda igual. Los marcos son 26, 21, 16 y 11 px, así que el cuarto entra dentro del tercero sin tocarlo, y el panel llega
hasta `PANEL_X0 + PANEL_W - 16`. Ningún tope, piso ni reserva se movió.

Los píxeles del túnel cambian en las páginas DELAY 3: la línea base de píxeles se rebasa con la lista que da el corredor,
no con una corrida local (el sombreado no coincide con el del corredor).

## v3.5.41 — la ventana de RAMTEXT mide el bloque de RAM que realmente tiene

El build de destino de v3.5.39 dio `RAM code headroom 1020 B < 1024 B`: guardar el SP interrumpido (`usp`) en el bloque
de RAM del gestor sumó 4 B a `.ram_text` (3 980 → 3 984). La ventana se dimensiona ahora desde ese número,
3 984 + 1 024 = **5 008 B = 0x1390**, con el inicio en `0x01C76800 - 0x1390 = 0x01C75470`. El fin, la banda de guarda
`0x01C76800` y el piso de 1 024 no se mueven; `reach` queda en 9 172 B contra 8 192. Ningún tope ni piso cambió: es
aritmética del mapa, escrita al lado del número.

## v3.5.40 — FASE 2: el contador de interrupciones ya no puede quedarse trabado

La primera causa real de la FASE 2 es el guardián de interrupciones, no el audio.

`fm1_irq_depth` (`hal/fm1_irq.h`) tenía tres defectos, los tres en el camino que apaga y vuelve a encender las
interrupciones:

1. **No era `volatile`.** Una prueba posterior de "¿llegó a cero?" podía leer una copia en registro.
2. **`fm1_irq_on()` y `fm1_irq_restore()` cambiaban el contador FUERA de la máscara.** Si una interrupción anidaba su
   propio `irq_save` entre la lectura y la escritura, se perdía una actualización: el contador no llegaba nunca a cero,
   las interrupciones quedaban apagadas y el loop principal seguía corriendo ciego. Eso es un equipo en silencio con el
   loop vivo, o un reset de watchdog sin nada en pantalla — el síntoma reportado.
3. **El incremento podía desbordar a 255** y convertir "profundo" en "nada tomado", reencendiendo interrupciones
   dentro de la sección crítica que protegía.

Corrección: `volatile`, toda actualización detrás de `cli`, incremento saturado y `fm1_irq_restore()` con techo (un
handle viejo no puede dejar al equipo arriba del tope del contador). Un solo contador, como ya compartían los tres
llamadores, y ningún valor movido de ventana.

Tests: `tests/irq_guard_test.py` suma `counter_is_race_safe()` (volatile, máscara antes de tocar el contador, techo de
255, `save` dentro de la máscara) y su regla vieja de "cli solo en el llamador más externo" se reescribe con la razón
medida: esa regla era justo la que dejaba la lectura-modificación-escritura sin proteger. `tests/xip_off_test.py` sigue
verificando que la máscara se cuenta en un solo lugar.

Regla final: host verde en `irq_guard`, `xip_off`, `crash_stability`, `crash_record`, `crash_report`, `crash_trace` y
`memmap`. **No** hay prueba en la unidad física.

## v3.5.39 — el SP del informe es el que el fallo interrumpió, no el del gestor

**La respuesta a los dos casos del SP en el tope**, reconstruida en `fm1_vec.S` y no por analogía: la excepción de CPU
**recarga** el puntero del stack de supervisor al valor que dejó el arranque (su tope), y el stub empuja `rets` sobre
él antes de nada. Por eso `[--sp] = {sp, ...}` guarda siempre `_sstack_top - 4`, y las fotos reales de #113 dieron
`0x01C7BFFC` y `0x01C7BFF0`: es la base del frame del gestor, no un stack perdido. El SP del código interrumpido es
`f[22]`.

- **`usp` entra al registro** (4 B de los 68 libres en `.noinit`, 25 palabras / 100 B): es la palabra que la próxima
  foto necesita para comparar el SP con la traza.
- **La página imprime `usp`**, no `sp`: mismo `af()`, cero bytes nuevos. `sp` queda en el registro para la consola.
- **El flag de stack cambia de pregunta**: antes medía `f[24]` contra la ventana del stack de supervisor, que el gestor
  cumple por construcción en cada excepción (siempre verdadero, nunca informativo). Ahora mide `usp` contra
  `[_ustack_lo, _ustack_top]`: si queda fuera, el frame que falló no estaba en su stack, que es evidencia real. Se
  imprime como `SP!`.
- Tests: `crash_record_test` conduce los dos SP y los dos lados del flag; `crash_report_test` fija 25 palabras / 100 B;
  `crash_stability` verifica en el fuente que la página imprime `usp` y que el flag se mide sobre la ventana de usuario.

## v3.5.38 — FASE 1 del rescate: el diagnostico deja de apagarse solo

El FM-1 reiniciaba sin pantalla. La causa estaba en una condicion de `main.c`, no en el hardware.

**El fallo**: `fm1_fault_tail()` cuenta en `fm1_crash.early` los fallos que ocurren a menos de 3 s del arranque, y el
arranque siguiente saltaba la pagina del registro cuando ese contador no era cero. Ese contador ya vale **1 en el
primer** fallo temprano, asi que el primer reinicio mudo -- panel apagado, pagina dibujada con la luz baja, corte de
alimentacion durante los 5 s -- era justo el que no volvia a mostrarse. Ademas el contador lo escribe el tail, que es
XIP: una captura cuyo tail no corrio deja el contador del incidente anterior.

**El diseno nuevo**, en tres piezas:

1. `cr_boot_show()` (`src/crash_info.h`) decide con dos hechos que no se solapan: el registro es de un incidente que
   esta unidad **no mostro** (`count` contra `crash_seen`), y este ciclo de arranque **no gasto sus dos paginas**
   (`crash_rounds`, en `.noinit`, vuelto a cero cuando la interfaz arranco). `early` deja de filtrar: queda como dato
   del incidente. Dos rondas y el equipo sube, con el registro intacto para `crash` en consola.
2. **El registro dice si la captura termino.** El bloque de RAM limpia `nested` como PRIMER store y el tail pone
   `FM1_CR_FULL` como ULTIMO: una captura cortada por un reset no puede leerse como completa, y sus campos del tail
   (icfg, uptime, etm, stage, page, core, stk) no se presentan como de este incidente. La pagina lo imprime como
   ` PART` en el ultimo renglon.
3. **El motivo del reset entro al conjunto minimo**: `fm1_crash.reset` se guarda en el bloque de RAM, no solo en el
   tail, asi que existe aunque el tail no llegue a correr. El camino anidado hace `nested |= 1` en vez de
   `nested = 1`: conserva `FULL` y la marca de SP del primer registro.

**Tests que lo prueban** (host, sin hardware): `tests/crash_record_test.c` conduce las cinco decisiones de arranque
-- primer fallo temprano se muestra, segundo fallo conserva el primer registro, dos rondas y el bucle se corta, un
arranque posterior no repite el incidente, un reset de watchdog es el camino de hang y no una excepcion -- mas captura
parcial y captura completa. `tests/crash_stability_test.py` verifica los invariantes en el fuente: sin `!early`, la
llamada a `cr_boot_show`, la guarda de rondas, el orden "limpia antes del magic", `FULL` como ultimo store, el OR del
camino anidado, la marca ` PART` y el reset dentro del bloque de RAM.

**Recursos**: sin mover pisos. `reach` 9 208 B de 8 192, RAMTEXT 3 964 de 4 988, `.noinit` con `crash_rounds` (4 B)
dentro de los 72 B libres. La pagina no crece: el marcador ` PART` reusa la cadena del ultimo renglon.

**No afirmo** que los reinicios fisicos esten resueltos: no hay unidad FM-1 en esta sesion. Lo que cambia es que un
fallo ya no puede reiniciar sin dejar registro y sin mostrarlo en el arranque siguiente.

## v3.5.37 — el renglon `EMU`/`DBG` cuesta dos llamadas en vez de cuatro, y el modulo vuelve bajo su tope

El build de destino de v3.5.36 dio `graph (the pages)` en **117 006 / 117 000 B**: la fila nueva armaba el bufer a mano
(`ap` + `apx` dos veces, cuatro llamadas) y eso dejaba el modulo 6 B sobre su tope. Ahora la escribe el mismo escritor
que el resto de la pagina (`af`, dos llamadas). `reach` no cambia con esto: 9 268 B de layout, 9 208 B con la fila,
piso 8 192. El paquete de v3.5.36 ya se habia publicado, asi que este parche es el que deja el arbol bajo el cap.

## v3.5.36 — `reach` se re-balancea en `app.ld` (+1 024 B), y con eso entra la fila `EMU`/`DBG`

Cuatro versiones seguidas recortaron decenas de bytes de codigo XIP para no bajar el piso de `reach`. El piso estaba
mal puesto de origen, no el codigo de mas.

**Que mide `reach`, medido en el ELF de `d4adbae0`** (`tools/build.py`): `reach = _rt_start + 0x400000 - _ecode`. Es
la distancia entre el primer byte del codigo que corre en RAM y el ultimo byte de codigo en XIP; el procesador codifica
una llamada dentro de +-4 MiB, asi que esa distancia es el margen que queda antes de que una llamada de la pagina de
fallo no alcance su destino. No mide espacio libre ni tamano de imagen.

**El mapa tenia 1 024 B de reserva muerta ahi mismo.** La ventana de RAMTEXT eran 6 012 B: 3 964 B de codigo
(`.ram_text` 3 816 + `.c1_text` 148, con `.hot_text` y `.ramdata` vacios) mas 2 048 B de reserva que ningun build uso
desde v3.5.6 (el mayor salto real de ese codigo fue 200 B). Mientras tanto `reach` estaba en 8 244 de 8 192.

**El cambio:** `RAMTEXT` pasa de `ORIGIN = 0x01C75084, LENGTH = 0x177C` a `ORIGIN = 0x01C75484, LENGTH = 0x137C`. El
fin de la ventana y la banda de guarda en `0x01C76800` no se mueven. `reach` sube 1 024 B (8 244 -> 9 268) y la
reserva baja a 1 024 B (cinco veces el mayor salto medido). `tools/build.py` baja su piso de headroom con el cambio
(2 048 -> 1 024), `target.yml` declara `--allow-growth RAMTEXT=1024` y el baseline se reescribe con la medicion.

**Lo que el layout NO puede dar:** el hueco sin region entre `POOL` (`0x01C70000`) y `RAMTEXT` (`0x01C75084`) son
20 612 B muertos, pero estan **debajo**: bajar la ventana la aleja de XIP y empeora `reach`. La banda de guarda y las
pilas de arriba (22 528 B) chocan con `NOINIT` en `0x01C7C000`, que el cargador fija. Con esas dos puertas cerradas,
la reserva de RAMTEXT era el unico margen disponible.

**Y con el aire entra la fila `EMU`/`DBG`** en la pantalla de fallo: las dos palabras crudas de las que `CAUSE` es un
nombre derivado, que es lo que el fallo abierto #113 no pudo comprobar desde una foto. Once renglones, sin solape,
verificado por captura de host; con ella `reach` queda en 9 212 B (1 020 B sobre el piso).

## v3.5.35 — NOINIT medido desde el ELF, y el primer campo muerto fuera del registro

**Qué ocupa `.noinit`, medido en el ELF del corredor** (sección de `0x01C7C000` a `0x01C7FD0C`, 15 628 B):

| Objeto | Bytes | Qué es |
|---|---:|---|
| `proj_slot` | 15 360 | el area de staging del proyecto en flash: 98,3 % de la ventana |
| `fm1_crash` | 96 | el registro de fallo completo (24 palabras) |
| `felucca_dbg` | 92 | contadores y breadcrumbs de ejecucion |
| `panel` | 32 | el estado del panel |
| `settings` | 16 | la preferencia viva |
| `bootguard` | 12 | la guarda de arranque |
| `fm1_mc_bar` | 8 | la barra de progreso del mailbox |
| `fm1_crash_log_ord`, `fm1_crash_in_fault`, `crash_seen` | 4 + 4 + 4 | orden, guarda del primer fallo, aviso de crash |

**No hay padding.** Los simbolos son contiguos (`0x0000`, `0x0060`, `0x00BC`, `0x00C8`, `0x00CC`, `0x00D0`,
`0x00D8`, `0x00F8`, `0x0108`, `0x1...D08`), asi que no hay relleno que recuperar: los 68 B libres son la cola
reservada que termina en `0x01C7FD50` (boot_info y los mailboxes) y no son de este diagnostico.

**Se liberaron 4 B quitando `home` del registro.** Nadie lo escribia y nadie lo leia: la bandera de HOME tiene su copia
viva en `felucca_dbg.home`, que `main.c` escribe cada cuadro y la consola imprime. El registro pasa de 96 a **92 B**
(24 a 23 palabras) y NOINIT de 15 628 a **15 624 B**, con 72 B libres. `tests/crash_report_test.c` fija el ancho para
que ningun campo entre sin decirlo, y ahora fija 23 palabras / 92 B. Nada de lo que nombra el fallo (#113) usa el campo.

**El diagnostico completo son 200 B de 15 628** (registro, `felucca_dbg`, orden, guarda y `crash_seen`). El resto es el
staging del proyecto; una ventana mas grande para diagnosticos solo sale de ahi, no de un relleno.

## v3.5.34 — recorte real en el diagnostico de fallos, y la pantalla muestra las palabras crudas

**Seis casos muertos fuera de `cr_evt_short`** (`firmware/src/crash_info.h`). El anillo de breadcrumbs solo guarda lo
que `dbg_evt()` escribe, y los unicos escritores son PRESET, ENGINE, FXTYPE, SCREEN, VOICE y TRANSPORT. BOOT, MIDI,
PATTERN, SAVE, DRUM y MENU estaban declarados en el enum y no los empuja nadie: eran ramas que el alcance del codigo
RAM pagaba y que ninguna foto podia mostrar. Un codigo desconocido sigue leyendo `---`. Las cadenas viven despues de
`_ecode`; lo que se fue son las ramas.

**Un solo limite y un solo escritor.** `cr_page_ok`, `cr_eng_ok` y `cr_gx_id` hacian el mismo compare-and-select:
ahora las tres llaman a `cr_ok(v, n)`. En la pagina, las tres copias del `if (v == CR_ID_UNKNOWN) "?" else numero`
son una llamada a `crid()`.

**La fila `EMU`/`DBG` se escribio, se midio y se retiro.** `CAUSE` es un nombre derivado, y #113 nombraba
"PC OUT OF RANGE" sin que los bits del registro de debug estuvieran en pantalla. La fila costo 20 B de codigo antes
de `_ecode` y dejo el alcance en **8 184 B** contra el piso de 8 192, asi que volvio a salir: el recorte se queda y
el gate queda verde. Las dos palabras siguen legibles sin panel: `crash` en la consola las imprime desde
`crash_info.h`. Ponerlas en la pantalla necesita un recorte de ~100 B en otro lugar, no una fila aqui.

### v3.5.33 (cont.) — dos `run` de la suite llevaban `
` literal y no corrían el test

`tests/run_tests.sh` tenia dos lineas terminadas en `
` (barra invertida y una n, no una continuacion de linea): el
shell las partia en dos palabras y `run` recibia `
` como comando. Por eso `host tests` fallaba en COMB RINGS sin
que el binario llegara a correr, aunque `tests/comb_rings_test` pasa solo en host (4 grupos ok). Las dos lineas son
una invocacion normal. El mismo patron ya no queda en el archivo.

### v3.5.33 (cont.) — `viz_layers_test` era el ultimo archivo que escribia `ui.late`

`tests/viz_layers_test.c` ponia `ui.late` para dibujar la escena "atrasada" y comparar: con el campo fuera, el job
`host tests` moria compilando. El test ahora dibuja la misma escena dos veces y exige 0 px de diferencia (12 tonos,
0 px), mantiene las comprobaciones de LOW y la corrida de 200 cuadros. Le quedan al arbol solo comentarios que
nombran el campo, cada uno explicando por que se fue.

## v3.5.33 (cont.) — los dos gates que `host tests` mostraba tras el error de compilacion

`tests/particle_bounds_test.py` exigia `if (q >= 2u) return` en `gw_viz_deep`: la regla de la Fase 2 es lo contrario,
la banda, el polvo y el gigante se dibujan a toda calidad. La comprobacion ahora pide que no haya retorno temprano y
que la banda se llame siempre.

`tests/ui_render.c` marcaba `GREY GREY/crash: pixel 0,0 = a000 off gray`: la pantalla de crash es la unica que no
esta en el eje gris a proposito (un fallo no se dibuja como operacion normal), asi que `mono_check` la salta con su
razon escrita. El barrido de paletas la sigue dibujando y el lint sigue leyendo su texto.

## v3.5.33 — el segundo test que seguia limpiando `comb_buf`

`tests/lofi_tclk_test.c` ponia a cero `comb_buf`, que los rings del COMB reemplazaron en v3.5.22: el job `host tests`
moria compilando ese archivo. Ahora limpia `comb_ring` y pasa entero (`lofi T.CLK: all passed`). Con esto `target
build` quedo **verde por primera vez** (alcance 8 200 de 8 192, `voice + mod` 15 392 / 15 400 y sus 162 B
declarados), y `host tests` era el unico gate en rojo.

## v3.5.32 — el campo `ui.late` fuera, y el crecimiento de voice + mod declarado con su medida

`ui.late` ya no tenia escritor ni lector: se borro del struct `ui` (`ui.c`) y se saco del arbol. `tests/frame_bench.c`
perdia dos lineas que lo ponian para medir "deco on/off"; ese par medía dos dibujos que ahora son el mismo, asi que se
fue con el flag y el costo del campo profundo se mide con `-DVIZ_PROF` (el bloque que ya imprimia milky, limb, giant,
rock y arc). Queda una nota en cada lugar que decia por que, para que el proximo cambio no lo reviva por error.

**Alcance de RAM: verde y medido.** v3.5.31 cerro en **8 200 B de 8 192** (`RAM code 3 964 de 6 012`), tras la serie
8 084 -> 8 104 -> 8 164 -> (8 120 con el `noinline` que se revirtio) -> 8 200. Ningun piso se movio.

Lo que quedaba rojo en `target build` no era el alcance sino la **declaracion** de crecimiento: `voice + mod` mide
15 392 contra un baseline de 15 230 (**+162**) y declara 40. Los 162 B son el anillo del COMB (`comb_take`,
`comb_assign`, la tabla de rings) que vive en `voice.c` desde v3.5.22 y es la razon por la que ese modulo tiene su
tope en 15 400: el cap **no se toca**, se declara lo medido, que es lo que la regla pide.

## v3.5.31 — noinline revertido, y dos escrituras muertas fuera

El `noinline` de v3.5.30 **empeoro** el alcance (8 164 -> 8 120): cada decodificador sumo su copia y su llamada. Revertido.
Fuera dos escrituras que nadie lee: `fm1_crash.home` (se escribia en el fallo y en el registro de hang, y ni la pagina ni
`crash` lo imprimen) y la llamada extra de `cr_pc_region` a `cr_pc_flagged`.

Serie medida del alcance: 8 084 (v3.5.27) -> 8 104 (v3.5.28) -> 8 164 (v3.5.29) -> 8 120 (v3.5.30, revertido en esta).
Estimado para esta: ~8 180 de 8 192. `voice + mod` sigue cerrado en 15 392 / 15 400.

## v3.5.30 — un cuerpo por decodificador, no uno por llamador

`felucca.c` es un build unico: cada `static` de `crash_info.h` se inlinea en el sitio que lo llama, y la pagina y la
consola llevaban cada una su copia de `cr_kind`, `cr_kind_name`, `cr_reset_name`, `cr_stage_name` y `cr_vec_name`. La
pagina sola medía 1 069 B en el ELF de v3.5.28 por eso. Los cinco llevan `noinline` (`CR_NOINL`): una copia, compartida.
En el camino de crash el costo de una llamada no existe (termina en reset) y en la consola tampoco.

## v3.5.29 — cinco casos muertos en el nombre del vector

`cr_vec_name()` nombraba SPI1, UART1, SARADC, SPI2 y SOFT0, y ninguno de esos vectores se adjunta: una entrada sin
adjuntar cae en `fm1_fatal_other` y el registro dice 0x7F, asi que esos nombres no se podian imprimir nunca. Cada caso
era instrucciones que el alcance de la RAM pagaba. Las cadenas no cuestan (viven despues de `_ecode`); las ramas si.

`voice + mod` cerrado y medido por el gate: **15 392 / 15 400 B (+8, ok)**. Alcance: 8 104 de 8 192 tras v3.5.28
(+20 B por las tres consolidaciones). Sigue rojo y esto es lo unico que bloquea la release.

## v3.5.28 — alcance de RAM: tres consolidaciones de codigo real

`reach = _ecode` es el final de las instrucciones, asi que solo el codigo cuenta (las cadenas van a `.rodata`, despues
de `_ecode`, y no descuentan). Tres consolidaciones, ninguna cosmetica:

- El tail leia las cuatro ventanas de stack por `extern char[]`: cuatro inmediatos de seis bytes. Ahora son numeros
  (`FM1_USTACK_*`, `FM1_SSTACK_*`), y `tests/crash_stability_test.py` falla si `app.ld` deja de colocarlas ahi.
- Los dos escritores de dos digitos hex (`apb`/`afb`) son un tipo mas de `af` (`CR_BYTE`): una funcion menos.
- Los dos marcadores del registro (`2ND`, `SP!`) son una sola llamada con una cadena compuesta, no dos.

`voice + mod` ya pasaba (15 392 / 15 400, +8) desde v3.5.26. Ningun piso, tope ni presupuesto se movio.

## v3.5.27 — la pagina de crash, fotografiada; y el SP del registro, medido

El barrido de render tiene una escena nueva (`ui_render --shot OUT QUANTUM crash`): la pantalla roja dibujada desde un
registro sintetico (el fallo del BUG 113: pc 0x02858E04 con el bit de bandera, DRAW, PAGE 68, el pan de grafico), sin
pasar por el renderizador normal. Diez renglones, 18 px cada uno desde y=28: el ultimo ocupa 190..206 y no se
superpone. Dos defectos que solo la foto mostro y que estan corregidos: el valor de `ID` se pegaba a su etiqueta
(`ID154CBB8`), y con los dos marcadores puestos la ultima linea se salia del panel por la derecha -- `C1` y `PK` ahora
son dos digitos hex cada uno y la linea `C1 02 PK 57 ISR 2ND SP!` entra completa.

El SP de las dos capturas reales (`0x01C7BFFC`, `0x01C7BFF0`, cuatro y dieciseis bytes bajo `_sstack_top`) es la base
del marco del propio handler, no el SP de un marco en ejecucion: es el valor que empuja su primer `[--sp]`. Por eso no
prueba que el SP se haya recargado o perdido. El informe ahora lo dice: si el sp del marco cae fuera de
`[_sstack_lo, _sstack_top]` la pagina imprime `SP!`. Se agrega tambien una guarda estatica: cada llamada a un lector
de flash que corre desde `.ram_text` con XIP apagado tiene que estar entre `irq_save`/`irq_restore` -- es el mecanismo
de `isr_timer5+2` documentado en `ota_hw.c`, y el unico sitio que no lo cumple (`flash_identify`) corre antes de que
TIMER5 arranque.

MEDIDO `[HOST]`: crash_stability, crash_record, crash_report, viz_layers, viz_worlds y coherence verdes; la foto es
del renderer de host, no de la unidad.

## v3.5.26 — 2 B en voice + mod y la fila del crash, medida

`voice + mod` seguia 2 B sobre su tope: `comb_assign` leia `comb_of_part[i]` tres veces y ahora una. La fila nueva de la
pagina de crash pasa de cuatro llamadas a dos (`af` en hex en lugar de `af` + `ap` + `api` + `ap`), y `main.c` pierde
el store de `ui.late`, que ya no lee nadie. La ventana de RAM y el alcance estan en su piso exacto: 3 964 B de
`.ram_text` (2 048 de aire) y alcance 8 144 de 8 192, 48 B corto. **Ese alcance sigue rojo y es lo unico que bloquea
la release.**

## v3.5.25 — la Via Lactea deja de depender del cronometro del cuadro

El visualizador perdia su banda, su polvo y el gigante de la esquina cuando un cuadro pasaba 20 ms. `main.c` ponia
`ui.late` y `gw_viz_deep` / `gw_embers` volvian antes de dibujar: la Via Lactea aparecia un segundo, se iba, volvia, y
la placa quedaba casi negra con solo los mundos legibles. Medido `[HOST]`, mismo cuadro con la marca en 1 y en 0:
antes **12 tonos -> 1 tono y 906 px distintos**; ahora **12 tonos y 0 px distintos**. La escena se dibuja en cada
cuadro; el ritmo del bucle es lo que protege el costo y el audio corre en su propio ISR. En LOW el cielo y el gigante
tambien se dibujan (solo el segundo mundo sigue siendo un ajuste).

Pendiente de la fase anterior, sin tocar umbrales: la guarda de XIP apagado se escribe como un solo test
(`(int32_t)SFC_CON > 0`) para devolverle 8 B a la ventana de RAM.

MEDIDO `[HOST]`: viz_layers (nuevo), viz_worlds, crash record/report/trace/stability/title y coherence verdes.

## v3.5.24 — la salida sin informe cabe en la ventana de RAM

v3.5.23 dejo la ventana de codigo en RAM con 2 040 B de aire sobre su piso de 2 048: la guarda de XIP apagado gastaba
24 B. Ahora comparte el registro y el bucle del camino anidado (12 B), el piso no se movio y la pagina pierde el
marcador `2ND?`, que ya no se escribe.

## v3.5.23 — la pantalla de crash vuelve a aparecer, y dice mas

Un fallo se dibujaba una vez, 3.5 s, y terminaba en reset. Si el panel estaba apagado en ese primer cuadro, si la foto
llegaba tarde, si un segundo fallo cortaba la espera o si la unidad perdia la alimentacion, el dueno solo veia un
reinicio: el registro sobrevivia en `.noinit` y no habia nadie que lo mostrara. El arranque que sigue a un fallo
ahora dibuja esa misma pagina una vez, con el mismo ID de incidente, antes de tocar el panel. Solo el hang tenia esa
segunda oportunidad; el fallo tambien la tiene, y `early` sigue saltandola para que un bucle de arranque no gaste
cinco segundos por vuelta.

La pagina suma la mitad del diagnostico empaquetado que se escribia y no se leia: fallos del otro nucleo, pico de carga
del audio y si el fallo interrumpio su ISR. El ultimo renglon dice que paso con el registro mismo: `2ND` es un segundo
fallo durante el informe (se conservo el primero) y `2ND?` es un fallo tomado con XIP apagado, donde el informe no
puede correr y no se dibujo nada -- el arranque siguiente lo muestra.

`comb_take` ya no devuelve un valor que nadie usaba (voice + mod quedo 2 B sobre su tope en v3.5.22) y la ventana
`graph + sequencer` declara sus 180 B: la fila nueva de la pagina cuesta bytes y esta medida, no escondida.

MEDIDO `[HOST]`: crash record, crash report, crash stability y coherence verdes. NO verificado en la FM-1.

## v3.5.22 — los rings del COMB sin robo, y el test que v3.5.21 dejo roto

v3.5.21 no publico: `fx + slicer` quedo en 26 574 B sobre su tope de 26 500, `voice + mod` crecio 48 B sin declararlo y
`tests/microstart_test.c` todavia ponia a cero `comb_buf`, que ya no existe. Las dos cosas estan arregladas: `comb_take` y
`comb_assign` son `noinline` y viven en `voice.c`, que es su archivo, y el robo de un ring se fue: el que lo tiene lo
conserva hasta que su TIPO se va, y la pista que llega sin ring va seca ese bloque. Menos politica, menos bytes, y una
pista que suena no pierde nunca su linea. `microstart_test` limpia `comb_ring`.

MEDIDO `[HOST]`: los samples del COMB con una, dos y tres pistas siguen iguales bit a bit al build de lineas fijas, y
`microstart_test` pasa entero.

## v3.5.21 — los rings del COMB se toman y se dejan, y MC_PM llega a la sexta pista

`comb_buf` eran `NTRK` lineas fijas en `.pool`: 1 024 B por pista aunque el COMB no se usara nunca, 5 120 B con cinco
pistas y 6 144 con seis. Ahora hay `COMB_RINGS` (3) lineas de un pool propio; una pista toma la suya cuando su TIPO pasa
a COMB y la deja cuando se va y su cola sono. Sin ring libre se le quita a una pista que no tiene voces y cuya linea
quedo en silencio; si no hay ninguna, la que llega va seca ese bloque y vuelve a pedir en el siguiente. Asigna core 0 al
abrir el bloque (`comb_assign`), asi que las dos rutas de render solo leen y no hace falta cerrojo entre nucleos.

`MC_PM` era `0x1F` -- un bit por pista, cinco -- con una asercion que impedia pasar de cinco: la sexta pista no se podia
direccionar, core 1 no podia recibirla. Ahora es `(1u << NPART) - 1` con la asercion en seis.

MEDIDO `[HOST, x86-64]`, el mismo renderizador compilado antes y despues, preset ANALOG 36_COMB_PLUCK: los samples con
una, dos y tres pistas en COMB son los mismos bit a bit (`25e9a92b10b940bd`, `d7ba0e63d474f5d3`, `6ba2e05cdf53723c`);
con cinco pistas el render cambia porque dos se quedan sin ring, y sigue siendo senal (pico 19 093). La mascara pasa con
NPART 5 (`0x1F`) y con `-DNPART=6` (`0x3F`). `[unidad fisica]` no medido. `[AC791N]` los bytes del POOL: el efecto
esperado es -2 048 B, y se confirma en el `target build` de este commit.

`tools/resource_map.py` y `tools/budget.py` dicen ahora lo mismo que el gate: `used` del POOL es lo que ocupa la ventana
(`.pool` + `.c1_stacks`) y la ventana de XIP es el slot del packer contra el `app.bin`, no el area del linker script
contra una suma de secciones. `spare` y `stacks` van siempre en el JSON.

## v3.5.20 — la cuenta de pistas se puede pedir desde el compilador, y la auditoria de seis pistas da sus dos bloqueos

`NPART` era un `#define NPART 5` sin guarda: la unica forma de compilar una imagen de seis pistas era editar esa linea y
acordarse de volverla a poner. Ahora esta dentro de `#ifndef NPART`, asi que una compilacion de auditoria pide
`-DNPART=6` y el firmware que se publica sigue en cinco. Todo lo que cuenta pistas se dimensiona por `NTRK` (= `NPART`).

Con seis pistas el arbol falla en dos aserciones estaticas, y eso es el resultado: los bloqueos estaban declarados, no
escondidos. `fx.c` dice `MC_PM holds one bit per part` (la mascara de trabajo de core 1 no puede direccionar una sexta
pista) y `ui_graph.c` dice `the mixer's columns fit the panel` (3 + 47 x 5 + 46 = 284 px sobre 240: la sexta columna del
MIXER no entra). Con cinco pistas todo compila y `ui_render` corre.

MEDIDO `[AC791N, estatico]`: una pista cuesta 4 448 B (3 420 de RAM + 1 024 de `comb_buf` y 200 de slot en el
POOL); con seis partes quedan 2 148 B de RAM y 4 768 B de POOL sobre los pisos, asi que la memoria no es lo que frena
la sexta pista: lo frenan las dos aserciones. `xip_audit.py` sobre el ELF: funciones duplicadas que devolverian 0 B y
ninguna ventana de constantes duplicada. `[unidad fisica]` no medido: sin ella no hay carga por nucleo, ni stack real,
ni audio del COMB.

CORREGIDO el mismo dia, sin cambio de firmware: la primera version de esta nota decia 2 132 B de RAM y 672 B de POOL.
Salian de un `build/resources.json` de tres dias que `part_cost.py` leia sin avisar. Con el JSON del ELF de este commit
son los numeros de arriba, y `part_cost.py` ahora se niega a comparar si el JSON es mas viejo que el ELF.

## v3.5.19 (segunda parte) — la lectura de flash que caia en cada detent

`graph_bank_refresh()` leia los nombres de los cuatro proyectos por el driver SPI —que apaga y prende XIP— y su
condicion de cache era `ready && !ui.force && edad < 500 ms`. `ui.force` se pone en cada detent de encoder, en cada
boton y en cada carga de preset, asi que **mientras el dueno tocaba el instrumento la lectura se repetia varias veces
por frame**: cuatro lecturas de NOR mas el apagado de XIP, dentro del bucle, en el mismo momento en que el audio y la
interfaz compiten. Ahora la cache no depende de `ui.force`: se refresca cuando termina una escritura (`busy_save()`
marca el cambio y el primer frame posterior relee una vez) y cada 500 ms como antes.

MEDIDO `[HOST, codigo]`: lecturas de proyecto por frame mientras un encoder gira: **antes hasta 4 por frame; ahora 0**
(la unica entrada es el cambio de `busy_save()` y el vencimiento de 500 ms). `[AC791N]` no medido: sin unidad, FPS y
carga por nucleo no se pueden leer aca; lo que cambia es el numero de accesos a flash, no una estimacion de tiempo.

## v3.5.19 (tercera parte) — la linea del titulo vuelve a entrar en su placa, con degradado

La regla bajo el titulo se dibujaba `PANEL_X0 + 2, 228`: la placa mide `PANEL_W = 220` desde `PANEL_X0 = 10`, asi que
la linea iba de x 12 a x 240 y sus ultimos 10 px caian fuera de la placa. El recorte del area de dibujo es la caja de
la placa: por eso se veia cortada en el borde derecho. Ahora mide `PANEL_W - 4` desde el mismo margen de 2 px y la
pinta `ux_gradbar()`, el mismo degradado en pasos de 4 px que ya usan las barras de DIST y MASTER EQ: apagada del lado
del titulo, con la tinta de la pagina en el extremo derecho. `tests/crash_stability_test.py` falla si la regla vuelve
a ser un literal mas ancho que la placa.

## v3.5.19 — LOOP se dibuja como triangulo, y la ventana libc suelta su envoltorio

- **ENV DEST, la fila de LOOP**: el valor que LOOP repite se dibujaba como envolvente (ataque, caida doblada por
  SUSTAIN y release), asi que en el fondo de la pantalla leia como un bulto. Ahora son dos lineas con el pico en el
  medio: un triangulo, sin ninguna perilla metida en la forma (`firmware/src/ui_tech.c`, `dest_glyph`).
- **libc**: `fmt_int()` se probo como macro para dejar la ventana. El corredor midio el costo: al expandir
  `fmt_fix(b, v, 0)` en 182 lugares, `.text` crecio y el alcance de RAMTEXT bajo a **8 068 B** contra su piso de
  8 KiB. Se revirtio: el envoltorio sigue siendo una funcion, que es para lo que esta la ventana.

MEDIDO `[AC791N build del corredor]` sobre `42b2bbbc`, antes de este cambio: la ventana **libc 330 / 334 B (+4)** y
sus ocupantes, un cuerpo por rutina: `fmt_fix` 108, `rng_range` 32, `str_cpy` 32, `rng` 28, `str_cat` 28, `memcmp`
24, `memcpy` 22, `str_eq` 20, `memset` 16, `str_len` 14, `fmt_int` 6. Cada uno tiene entre 10 y 182 llamadas, asi que
los bytes de esa ventana no salen de borrar funciones sino de achicar cuerpos: el unico gratis era el envoltorio.

## v3.5.18 (segunda parte) — el visualizador en temas claros deja de ser una pagina blanca

PAPER y los temas claros le daban al visualizador una pagina apenas debajo de su papel y una placa apenas debajo de
esa: el campo, sus estrellas y los dos mundos quedaban sobre blanco y la traza perdia el contraste que tienen los
temas oscuros. Las mismas dos tonalidades se bajan mas cuando la paleta es clara (`ux.light`, que `gfx.c` pone
según la luminancia del fondo): sin color nuevo y sin llamada nueva. Los temas oscuros conservan los numeros que
tenian, y eso se ve en el barrido.

MEDIDO `[HOST]`: 7 537 frames antes y despues, **28 se movieron, todos con la paleta clara (PAPER)**; ninguna otra
paleta cambio.

## v3.5.18 (quinta parte) — la espera del bucle tiene techo

Esta es la única forma en que el propio bucle puede colgarse en reposo, y encaja con el síntoma: reinicio en
momentos al azar, sin ninguna nota sonando. La espera entre frames sale sólo cuando `fm1_ms` avanza, y `fm1_ms` lo
mueve la interrupción del milisegundo. Si esa interrupción se pierde, si una operación de flash la retiene o si la
comparación se lee mal en un desborde, el bucle espera un reloj que no va a venir, el watchdog reinicia la unidad y
**la pantalla roja no aparece nunca**: un cuelgue no escribe falla.

- `firmware/src/main.c`: la espera cuenta sus vueltas. Al millón de vueltas sin que el reloj se mueva, marca el paso
  **10 STALL** y sigue con el frame siguiente. El instrumento deja de reiniciarse; el paso queda nombrado.
- `firmware/src/crash_info.h`: `cr_stage_name()` nombra ese paso `STALL`.
- `tests/crash_stability_test.py`: exige el techo y el nombre. Probado al revés: reemplazando la condición por
  `if (0)` da FAIL (1); restaurada, vuelve a ok.

Qué evidencia hay: `[HOST]` compila, `crash_report_test` y `crash_stability_test` pasan. **Qué no hay**: no hay
unidad ni forma de provocar la pérdida de la interrupción acá, así que no digo que el reinicio esté explicado; digo
que este bucle ya no puede quedarse esperando, y que si la causa era ésta, la próxima vez la pantalla lo dirá.

## v3.5.18 (sexta parte) — un cuelgue ahora dice quién se detuvo

Un reinicio por watchdog escribe un registro con `vec = 0xFFFFFFFF` y nada más: la causa, el paso y la página, pero
no **qué** se detuvo. El audio corre en su propia interrupción y sigue renderizando bloques aunque el bucle
principal no avance, así que ese número distingue las dos clases que el propietario no puede separar mirando la
pantalla.

- `firmware/src/audio.c`: dos latidos en `.noinit` — el bucle escribe su uptime y el contador de mitades de audio en
  cada vuelta; el arranque guarda los dos, más las mitades y `in_audio` encontrados en el reinicio.
- `firmware/src/crash_info.h`: `cr_hang_audio_after()` (mitades de audio después de la última vuelta del bucle;
  cero = el audio también paró) y `cr_hang_who()`.
- `firmware/src/main.c`: los tres accesores (`fm1_dbg_hang_loop_ms`, `…_audio_after`, `…_in_isr`).
- `firmware/src/ui_dxb_crash.c`: en un cuelgue, una línea `LOOP <ms> ms AUD+<n> IN ISR`.
- `firmware/src/console.c`: `HANG (WDT) AUDIO ALIVE loop=<ms>ms aud=+<n> in_isr`.

Cómo se lee: **falla real** = bits de falla, vector, PC y causa; **cuelgue del bucle** = sin bits, `AUD+` mayor que
cero (el audio seguía); **parada total** = `AUD+0` (el audio también paró: tormenta de interrupciones o el reloj);
**`IN ISR`** = el reinicio cayó dentro de la interrupción de audio.

Prueba: `tests/crash_report_test.c` verifica la resta, el desborde de 32 bits y los dos nombres;
`tests/crash_stability_test.py` exige el latido, la copia en el arranque, la función y el uso en la pantalla.

## v3.5.18 (cuarta parte) — el crasheo en reposo dice en qué paso cayó

El propietario lo describe así: se reinicia en momentos al azar, aunque no se esté tocando ninguna nota. El
registro de crash ya guardaba `stage`, pero el bucle principal lo escribía **tres veces** por frame (1 al entrar,
2 antes de dibujar, 9 al esperar). Un fallo dentro de la lectura de flash del refresco de bancos y un fallo dentro
de `ui_draw` imprimían el mismo número, así que la pantalla roja no alcanzaba para separarlos.

- `firmware/src/main.c`: un código por paso del bucle en reposo — **1 INPUT, 2 SAVE** (los guardados en cola),
  **3 SONG** (los pollers de la canción y el carrete), **4 FLASH** (`graph_bank_refresh`, que lee el flash),
  **5 DRAW**, **9 WAIT** (la espera al frame siguiente).
- `firmware/src/crash_info.h`: `cr_stage_name()` traduce el código a nombre, junto a los nombres de vector y de
  causa. Un código que este build no conoce se lee como número, nunca como un nombre que podría no ser.
- `firmware/src/ui_dxb_crash.c`: la pantalla roja imprime el paso **por nombre** (`CORE 0 DRAW`) en vez del número.
- `firmware/src/console.c`: `crash` imprime el número y el nombre, para que lo copiado del puerto coincida con la
  foto de la pantalla.

`tests/crash_stability_test.py` exige los seis códigos en `main.c`, los seis nombres y el uso de `cr_stage_name()`
en la pantalla. Probado: quitando `felucca_dbg.stage = 4;` da FAIL (1) y al restaurarlo vuelve a ok.

Qué evidencia hay: `[HOST]` compila y las tres pruebas de crash pasan (`crash_report`, `crash_record`,
`crash_stability`). **Qué no hay**: no hay unidad, y esto no reproduce el reinicio. Lo que hace es que la próxima
foto de la pantalla roja diga si murió leyendo el flash, dibujando, guardando o esperando.

## v3.5.18 (tercera parte) — la misma clase, barrida sobre el estado guardado

`tools/saved_state_audit.py` recorre los cargadores (proyecto, song, presets, ajustes, patrones, toma) y hace dos
cosas. Informa toda division o resto cuyo divisor es un **valor** en vez de un literal: son cuatro en todo el arbol
(`section_bars`, `mut_progress`, los dos `mut_every` del pulso y uno en `project.c`) y las cuatro ya estaban
guardadas (`if (!bar || ...)`, `if (!e || k >= trk_live)`), revisadas a mano una por una. Y exige **nueve
guardas** que ya existen en el arbol: el indice de pagina (`page_ok`), la fila escenificada del song, el motor de
una pista guardada (`>= NENGINES`), el divisor de mutacion, el divisor de compas, la paleta guardada
(`>= NPALETTES`), el bloque de ajustes con su magia, `palette_set` con su `%= NPALETTES` y el slot de preset
(`>= UP_SLOTS`). Quitar una la pone roja: probado con `page_ok`, que dio FAIL (1) al quitarla y volvio a ok al
restaurarla.

NO ENCONTRO UNA LECTURA FUERA DE TABLA NUEVA EN LOS CARGADORES: las que habia se cerraron en las dos partes
anteriores de este release. Lo que queda es la herramienta, en `tests/run_tests.sh`, para que la clase no vuelva
por un refactor.

## v3.5.18 — dos indices sin limite, que son crashes sin pantalla

UN INDICE DE PAGINA NO SE COMPRUEBA EN NINGUN LADO HASTA HOY. `cur_page()` es `&PAGES[ui.page]` y `open_family()`
lee `PAGES[ui.fam_last[fam]]`: una tabla de 92 entradas y dos lecturas directas. Un valor que quede de una version
con mas paginas -- o uno que escriba algo que no es el paginador -- lee fuera de la tabla, y ese fallo no tiene
pantalla roja que lo explique: la direccion no esta ni en XIP ni en las pilas guardadas. Las dos pasan por
`page_ok()`, que devuelve 0 fuera de rango.

LA FILA ESCENIFICADA DEL SONG TAMPOCO. `chain_apply()` leia `chain.config.row[sec_stage.row].bars` sin comparar
contra `count`. Borrar la fila que esta escenificada un compas adelante achica `count` debajo de ella: la lectura cae
fuera de la tabla y el compas dura lo que diga la memoria de al lado (nunca termina, o termina enseguida). Ahora la
fila se acota a `count` y cae en la 0, que es la misma seccion a la que vuelve el recorrido de abajo.

LAS DOS ESTAN FIJADAS POR UNA PRUEBA. `tests/crash_stability_test.py` ya no solo lee el registro del crash: exige
`page_ok()`, exige que `cur_page()` y `open_family()` lo usen, y exige el limite de la fila del song. Quitar
cualquiera de las tres la pone roja.

NO HAY MAS CAUSAS CERRADAS EN ESTE RELEASE, Y NO DIGO QUE NO QUEDEN: esto busca lecturas fuera de tabla, que es la
clase que produce un fallo sin rastro. Sigue abierto lo que pide la unidad: reproducir un crash en hardware y leer
su registro.

## v3.5.17 — 92 B reales fuera de `ui (the rest)`, y los tres mensajes que se cortaban

LAS CUATRO RUTINAS DE CAPA SON UN CUERPO, NO DOS. `ui_input_frame` llama a `layer_gesture`, `layer_tap`,
`layer_knob` y `layer_oct` dos veces cada una, y en `-Oz` la herramienta pegaba las dos copias dentro de una función
que ya pesa 21 386 B. Con `noinline` queda un cuerpo y dos llamadas.

MEDIDO `[ELF]` EN EL ELF DEL CORREDOR, con la misma herramienta sobre las dos imágenes:
`ac791n-3db5bec0` (run 50950642507) -> `ac791n-2c4bbc3a` (run 50964475377):
`ui (the rest)` **132 858 -> 132 766 B, −92 B** (de −58 B bajo el tope a **+34 B libres**), y la imagen XIP
**581 988 -> 581 892 B, −96 B**. `.text` y el resto de los módulos sin cambio. Ningún tope se movió: `budget.py`
mide contra `tests/module_budget.json`, que sigue igual.

`libc` NO SE MOVIÓ, Y NO ES UN OLVIDO: 330 / 334 B son once rutinas (la mayor `fmt_fix` con 108 B, `memcmp` 24,
`memcpy` 22, `memset` 16, `str_len` 14). No hay copia duplicada, ningún cuerpo está inlined dos veces y cada una es
de una a cuatro instrucciones por byte de trabajo; forzar un cambio ahí sólo cambia el reparto del mismo total. Los
4 B libres se quedan como están, medidos y no maquillados.

LOS MENSAJES. El barrido de la suite cuenta los textos libres que su caja no aguanta: 411 en 5 clases. Tres eran
literales del firmware que no entran en la barra del encabezado -- `SAVED (NO FLASH)`, `RENAMED (NO FLASH)` y
`ERASED (NO FLASH)`. Dicen lo mismo en menos letras (`SAVED (RAM)`, `RENAMED (RAM)`, `ERASED (RAM)`: se guardó, en
RAM y no en el flash) y entran completos. Medido `[HOST]` con el mismo barrido: **411 -> 249 textos elipsados, 5 -> 4
clases**, 0 hallazgos de lint y 4 501 471 medidas de alineación sin una fuera de su lugar.


EL BARRIDO DE LA SUITE CUENTA LOS TEXTOS QUE SU CAJA NO AGUANTA: 411 textos libres elipsados en 5 clases. Tres eran
literales del firmware que no entran en la barra del encabezado: `SAVED (NO FLASH)`, `RENAMED (NO FLASH)` y
`ERASED (NO FLASH)`. El mensaje dice lo mismo en menos letras -- `SAVED (RAM)`, `RENAMED (RAM)`, `ERASED (RAM)`: se
guardo, pero en RAM y no en el flash -- y entra completo.

MEDIDO `[HOST]` con el mismo barrido, antes y despues: **411 -> 249 textos elipsados, 5 -> 4 clases**; 0 hallazgos de
lint y 4 501 471 medidas de alineacion sin una fuera de su lugar, igual que antes. No se movio ninguna caja, no se
cambio ninguna fuente y no se agrego codigo: son tres literales.

LO QUE QUEDA ABIERTO, CON SU NUMERO: `LOADED 07 A VE…` (el nombre del patron no entra en la barra con el numero
delante), `HOLD TO…` (la pista de una tecla en las pantallas de capas), `ADDTV ORG…` (el nombre de ocho letras en
la tarjeta LARGE de ADDTV) y el nombre de 12 caracteres de un proyecto en su columna. Son nombres y pistas, no
mensajes: arreglarlos pide ensanchar cajas, y esa decision mueve pixeles y necesita bytes de `ui (the rest)`, que
tiene 10 B libres. Queda para el cambio que libere esos bytes.

## v3.5.16 — Home 2/5: el campo profundo deja de parpadear y deja de quedarse negro al tocar

EL PARPADEO ERA UNA COMPARACION, NO UN FALLO DE DIBUJO. `main.c` ponia `ui.late` a 1 con un frame de 20 ms o mas, y
a 0 con 16 ms o menos: un frame que oscila entre esos dos valores encendia y apagaba el campo profundo del
visualizador frame a frame. Con notas sonando los frames quedan por encima de 20 ms de forma estable, asi que el
campo se apagaba y quedaba solo la placa: el fondo negro con los planetas desaparecidos del reporte.

UN FRAME TARDE COMPRA 45 FRAMES DE CAMPO POBRE (~0,7 s), y el campo rico vuelve solo cuando 45 frames seguidos
midieron 18 ms o menos. Misma medicion, misma fuente, sin umbral nuevo: lo unico que cambia es que el estado no
puede alternar cada frame.

UN FRAME TARDE YA NO ES UN FONDO VACIO. `gw_viz_deep` devolvia antes de dibujar nada. Ahora entra en modo pobre:
se salta la via lactea (unos 2 000 psets), su polvo y el gigante de la esquina, y sigue dibujando los dos mundos
con sus halos. El codigo es el mismo con las tres llamadas mas caras saltadas, asi que el modulo no gana texto por
esto.

MEDIDO `[HOST]` con el propio barrido de la suite (`build/host/ui_render3`, 231 pantallas x 27 paletas y el
recorrido de paginas y valores): 7 077 frames escritos, **0 hallazgos de lint, 0 medidas de alineacion fuera de su
lugar por 1 px o mas** (4 501 471 medidas), y los frames idénticos a los de antes del cambio: `ui.late` es 0 en un
barrido que no corre `main.c`, y con el 0 el dibujo es el de siempre.

LO QUE ESTE RELEASE NO HACE, MEDIDO Y NOMBRADO EN EL MISMO BARRIDO: el informe cuenta **411 textos libres
elipsados, de 5 clases** -- `SAVED (NO FLASH)` (proyecto y song), `LOADED 07 A VE…`, `HOLD TO…`, `ADDTV ORG…` y
el nombre de 12 caracteres de un proyecto -- y dos zonas "tight" (`CLEAR SEQ` a 1 px, los ocho pads de DRUM-X a
0 px). Son las zonas sobrepasadas de las pantallas 3 a 5; quedan para el proximo cambio, junto con los bytes de
`ui (the rest)` (10 B libres) que ese arreglo necesita.

## v3.5.15 — caso B cerrado: ninguna ISR puede llegar al flash, y ahora hay una prueba que lo demuestra

EL CASO B (`isr_timer5+2`) ERA EL MISMO MECANISMO QUE EL A, DENTRO DE UNA INTERRUPCION. La regla estaba escrita en
comentarios y en una revision del camino OTA; nada la ejecutaba. `tests/isr_flash_test.py` la ejecuta sobre la imagen
enlazada: parte de los manejadores que el arbol adjunta (`hal/fm1_isr.S` y cada `fm1_*_start(fn, prio)` de `src/`),
recorre el grafo de llamadas de `build/felucca.dis` de forma transitiva, y falla si un manejador alcanza el driver de
flash o el estado guardado.

EL CONJUNTO PROHIBIDO SE ARMA POR DONDE VIVE EL CODIGO, NO POR COMO SE LLAMA. El primer intento falló tres veces por
prefijo: `seq.c` tiene su propio `fl_*` (el contador del flam, `fl_reset`) y su propio `st_*` (el estado del paso), y
ninguno es el flash. La prueba toma los nombres definidos en `hal/fm1_flash.h` y en `src/storage.c`, `project.c`,
`ota_hw.c`, `upreset.c`, `fm6_vbank.c`, los dos puntos de entrada `fl_enter`/`fl_exit` y cualquier funcion cuyo
cuerpo escriba `SFC_CON`. Son 179 nombres.

LAS LLAMADAS SIN NOMBRE TAMBIEN SE SIGUEN. Una `call` que el listado no rotula se resuelve por su desplazamiento y la
tabla de simbolos; si no se puede resolver, la prueba lo informa y no lo salta.

RESULTADO EN ESTA IMAGEN: dos manejadores (`isr_timer5` y `isr_alnk0`), 2 401 funciones, ningun nombre alcanzable de
la lista. **El caso B no tiene hoy una ruta de ISR al flash**; lo que queda abierto es que la unidad lo confirme.

LA PRUEBA FALLA CUANDO TIENE QUE FALLAR: inyectando `call <fl_read_ram>` dentro de `fm1_alnk0_irq` en una copia del
listado, la prueba la reporta (`isr_alnk0 reaches the flash: fm1_alnk0_irq -> fl_read_ram`). Sin imagen o sin
simbolos se declara bloqueada y no verde.

## v3.5.14 — la cadena del crash queda entera en RAM: ni una llamada a la imagen antes del registro

LA COMPROBACION DEL NUCLEO 1 SALIA A LA IMAGEN ANTES DE ESCRIBIR EL REGISTRO. `fm1_fault_c` corre en
`.ram_text.fault`, y su primera llamada era `fm1_core1_fault_c`, que vivia en `.text` (XIP, `0x02000192`). En el
caso que este bloque existe para cubrir —un fallo dentro de una ventana con el flash apagado: un guardado de
proyecto, un borrado de sector— esa llamada no se puede buscar: el fetch falla, entra otra vez la excepcion, la
guarda ya esta armada y el camino termina en el reinicio por watchdog **sin registro**. Se perdia el unico dato
que el bloque tenia que conservar. Clase de evidencia: `[ELF]` (desensamblado del artefacto `ac791n-d3388dd9…`),
mas `[HOST]` para las pruebas.

AHORA LA FUNCION VIVE EN EL BLOQUE. `fm1_core1_fault_c` lleva `FM1_RAMFAULT` como el vector: su cuerpo solo toca
registros, la unidad de depuracion y `.bss` (`fm1_cnum`, `fm1_core1_stop`, `FM1_DBG_*`, `FM1_CSYNC`), asi que
cumple la regla que el build ya aplica: nada del bloque llama a la imagen. Un fallo del nucleo 1 se sigue
atendiendo igual —se detiene el nucleo, se cuenta el fallo y el nucleo 0 sigue tocando— y el nucleo 0 conserva su
registro completo.

LA REGLA DEL BUILD SE APRIETA. `tools/build.py` permitia dos nombres fuera del bloque: el chequeo del nucleo 1 y
`fm1_fault_tail`. Ahora permite **solo** la cola, que corre despues de los nueve stores del registro. Una llamada
nueva en el camino del fallo ya no puede pasar callada. `tests/ram_fault_test.py` fija las tres cosas: que la
funcion sea `FM1_RAMFAULT`, que la lista permitida sea solo la cola y que la guarda siga siendo lo primero.

LOS DOS AYUDANTES QUE EL BLOQUE USA TAMBIEN. El primer intento de este cambio lo rechazo el `target build`:
`fm1_cnum` (0x0200017A) y `fm1_core1_stop` (0x02000180) son `static inline`, pero a `-Oz` el compilador dejo copias
sueltas en `.text` y el bloque las llamaba. Ahora las dos llevan `always_inline` y `tests/ram_fault_test.py` falla si
pierden el atributo: es la misma trampa que v3.5.12 documento para `fm1_irq_off` y `fm1_crash_take`.

COSTE, MEDIDO EN EL ELF DEL CORREDOR (`7d5f976f`, artefacto `ac791n-7d5f976f…`). La funcion mide 110 B y la
ventana `RAMTEXT` pasa de 3 832 a 3 948 B usados (libre 2 064); el XIP no baja: `engines` paga 12 B por los dos
stores y el `csync` repetidos en los sitios de llamada, y el total queda en 579 880 usados, 4 426 libres. El
`.ram_text` crece 110 B y `tests/xip_snapshot.json` se rebasa con ese mismo ELF (`xip_gate`: `.text` +0 B, XIP
580 140 de 584 306, libre 4 166, suelo 2 304, ideal 4 096). Ningun cap, piso ni reserva se movio.

SIN UNIDAD NO HAY CAPTURA. Lo que esto arregla es una clase de fallo que solo aparece con el flash apagado; la
prueba es de fuente y de enlace, no de hardware.

## v3.5.13 — la pagina PROJECT ya no lee el flash dentro del dibujo

CASO A: LA PAGINA DEL PROYECTO YA NO LEE EL FLASH DENTRO DEL DIBUJO. El registro de la captura dice PAGE 68
(PROJECT, graph SLOTS) y un PC en draw_graph. Esa pagina era la unica que llamaba a `project_name()` desde dentro del
frame: `graph_signature()` -> `graph_project_used()` -> `project_name()` -> `proj_import()`, o sea una lectura del SPI
NOR con XIP apagado en medio del render, y ademas escribia `proj_scratch` debajo de cualquier guardado en vuelo. Las
cuatro lineas que comparten bit 23 en las dos capturas no las escribe ninguna instruccion del arbol: el bit lo pone el
marco de excepcion, y la direccion de abajo es la real, dentro de draw_graph. Un fallo dentro de esa ventana se reporta
en la direccion del llamador, que es exactamente la forma del caso A.

Ahora los nombres del banco los lee `graph_bank_refresh()`, llamado desde el bucle principal antes de `ui_draw()`, y
el dibujo solo mira su cache (cuatro bits + cuatro nombres). `tests/render_flash_test.py` falla si cualquier funcion de
dibujo vuelve a tocar el driver o el scratch.

EL REGISTRO SON 24 PALABRAS, Y LA PRUEBA LO DICE. `crash_report_test.c` afirmaba 92 B y el registro mide 96 desde
v3.5.11 (la palabra `gx` del breadcrumb): el host estaba rojo por un numero escrito a mano, no por el layout. Ahora
comprueba las dos cosas que importan, 24 palabras y 96 B, y la nota de `crash_stability_test.py` dice lo mismo.

EL COSTO SE DECLARA CONTRA EL SNAPSHOT. `host tests` del primer intento quedo rojo en `xip_gate`: `.text` +208 B y
`.ram_text` +216 B contra `tests/xip_snapshot.json` (la guarda del crash que 4494b944 metio inline en RAM y la cache
del banco). `tools/xip_audit.py --save tests/xip_snapshot.json` con el ELF del `target build` de este commit deja el
`.text` en 577 212 B y la seccion en 3 684 B; `xip_gate` dice: XIP 580 140 de 584 306, libre 4 166 B, suelo 2 304
(+1 862) e ideal 4 096 (+70). Ningun cap se movio.

LAS IMAGENES SON LAS DE ESTE CODIGO. `tools/generate_screenshots.py` regenero `assets/screenshots` (39 capturas) y
`assets/ui-art/art` (20 laminas) desde el mismo `tests/ui_render.c` que corre el host, `tools/make_banner.py` el
banner y las tres del portal, y `tools/fw_shots.py` las once laminas del portal desde los renders de este commit.
`web/site/assets` y `site/assets` quedan byte a byte iguales entre si. Las carpetas `docs/` de capturas por fase no se
tocan: son el registro de su fecha.

## v3.5.12 — una sola mascara de interrupciones, y la ventana XIP rechaza a un nucleo 1 ocupado

UNA SOLA MASCARA DE INTERRUPCIONES, Y AHORA CUENTA SU ANIDAMIENTO. Habia tres formas de apagarlas: `fm1_irq_off()`/
`fm1_irq_on()` (cli/sti sueltos), `irq_save()`/`irq_restore()` de `hal/fm1_flash.h` (contador propio) y el par de
motion/morph, que devolvia el registro `icfg` entero. Dos de ellas se anidaban dentro de la tercera y la interna
volvia a encender lo que la externa habia apagado: una lectura de flash dentro de la seccion de una carga de project
traia la ISR de audio de vuelta en medio de un sonido a medio publicar. Ahora hay un solo contador (`fm1_irq_depth`,
RAM, en `hal/fm1_irq.h`), solo la capa mas externa ejecuta `cli`/`sti`, y `irq_save`/`irq_restore` son ese par. El
loader, que compila el header del flash sin el HAL, conserva su rama propia. `tests/irq_guard_test.py` fija el
contrato y ademas falla si aparece un `return`/`goto` dentro de una seccion IRQ-off en todo el arbol.

LA VENTANA XIP RECHAZA A UN NUCLEO 1 OCUPADO. `fl_enter()` apaga SFC_CON; un trabajo del nucleo 1 en vuelo busca su
instruccion en la imagen y falla en el fetch. El argumento de que "no puede pasar" era valido para el camino del
bloque, no para una llamada de flash desde una ISR anidada dentro de el. Ahora la ventana lee el buzon (inline, RAM)
antes de apagar XIP y devuelve -6 sin tocar SFC_CON.

## v3.5.11 — el registro en RAM, el informe en flash; la grilla del delay vuelve

EL HANDLER GUARDA EL REGISTRO Y NADA MAS. `fm1_fault_c` escribia el registro y despues seguia dentro del mismo bloque
de RAM: el diagnostic habitual, TIMER4, la traza, el barrido de pila, las palabras de etapa/pagina, el log y el
informe. Todo eso necesita la flash, y en un fallo con el driver de flash caido esa llamada nunca vuelve -- no hace
falta que vuelva: las nueve palabras del registro ya estan guardadas y `in_fault` las conserva. Lo que sigue vive
ahora en `fm1_fault_tail()` (flash), una llamada despues de los stores. El bloque de RAM baja de ~490 B a ~120 B y la
ventana `RAMTEXT` recupera el piso de 2 048 B de holgura que el build exige (`ram_fault_test.py` verifica el orden:
registro, despues la primera llamada).

EL CRASH DICE QUE GRAFICO ESTABA DIBUJANDO. El registro decia PAGE 68 y nada mas: la pagina restaurada era 68 y el
fallo cayo dentro del grafico, sin forma de saber que entrada de la tabla de despacho se habia tomado. `draw_graph`
guarda ahora una palabra (`fm1_dbg_gx`, en `felucca_dbg`) en la rama misma: id del grafico, alto en px y modo de
tira; `fm1_fault_tail` la copia al registro y la pantalla roja la imprime en una linea nueva, `GR <id> H <px> L <m>`.
No ocupa `.noinit` nuevo: el log era una copia del propio registro (`FM1_CRASH_LOG 1`), 88 B duplicados que ahora son
un alias.

LA GRILLA DEL DELAY VUELVE, Y LA PAGA PATT. Los diez chips bajo la sala de DELAY 1/3 (la division que la leyenda
nombra y que el dibujo no tenia) no entraban en `graph (the pages)` con 32 B libres. `graph_steps`, la grilla de pasos
de la pagina PATTERN, es un dibujo del secuenciador: paso a `qg_graph_extra.c`, que cobra la serie del secuenciador y
tenia 818 B libres. Ningun cap se movio.

LA INSTRUMENTACION DEL CRASH TIENE PRUEBAS. La guarda que conserva el primer fallo dejo de ser un `static` dentro
del handler: es `fm1_crash_take()`/`fm1_crash_release()` (`hal/fm1_crash.h`), portable, y `tests/crash_record_test.c`
la ejecuta en el host: primer fallo escribe, segundo fallo responde anidado y el registro del primero queda intacto
palabra por palabra. La misma prueba recorre la palabra del breadcrumb (`cr_gx_pack` -> registro -> `cr_gx_id/h/kind`)
y comprueba los limites de indice: pagina fuera de la tabla, motor 12..15 (el campo tiene cuatro bits y hay doce
motores) y grafico fuera del enum responden `CR_ID_UNKNOWN` en lugar de un numero que no nombra nada. La pantalla
roja imprime `?` en esos tres casos.

PENDIENTES DE HERRAMIENTA. `tools/size_fns.py` listaba `ui_organic.c`, un archivo que el barrido de codigo muerto
habia borrado: con `FELUCCA_SIZE=1` el build se caia antes de compilar. `margin_gate` declara el costo real del
trasvase (`RAMTEXT=312` y los 20 B que el LTO puso en `core + unattributed`), sin mover ningun cap ni piso.

## v3.5.10 — el handler de excepciones corre entero desde RAM (`ram_fault`)

LA CADENA DE EXCEPCION YA NO DEPENDE DE XIP. La tabla de vectores estaba en RAM (`0x01C7FE00`) pero el codigo al que
apuntaba vivia en `.text`: con `SFC_CON` a cero (`fl_enter`) una excepcion saltaba a una flash que nadie servia, el
fetch volvia a fallar en el mismo vector y la unidad reiniciaba por watchdog **sin registro**. Ahora los stubs, el
camino comun y `fm1_fault_c` viven en `.ram_text.fault_vec` / `.ram_text.fault_common` / `.ram_text.fault`
(`FM1_RAMFAULT`), que `app.ld` toma **primero** dentro de `.ram_text` y acota con `_rf_start`/`_rf_end`. El bloque
viaja en la misma copia de arranque que ya existia: no hay un segundo paso que se pueda olvidar.

LA REGLA DE "RAM NO LLAMA" SE MANTIENE, CON UN LIMITE MEDIDO. `tools/build.py` rechaza llamadas en `.ram_text`
porque ese codigo corre sin poder buscar en la imagen. El unico bloque exento es el que acotan los dos simbolos, y
dentro de el la regla que importa se cumple por orden: `fm1_fault_c` escribe el registro con stores planos (magic,
count, vector, pc, rets, sp, psr y la palabra de debug) **antes** de la primera llamada a `fm1_dbg_pack()`; un
segundo fallo durante el informe encuentra `in_fault` puesto y conserva el primero.

`tests/ram_fault_test.py` lo comprueba en el fuente y falla si alguien devuelve una pieza a `.text`, si el bloque
deja de acotarse, si la regla del build deja de leer los simbolos, o si un campo se escribe despues de la primera
llamada. La medicion del ELF (mapa, `.ram_text` y los topes por modulo) la hace el `target build` de este commit.

## v3.5.9 — 756 B de XIP de vuelta: dos stubs en vez de 128

LA TABLA DE VECTORES ENTERA PAGABA 768 B POR UN NUMERO QUE NO SE USABA. Habia un stub de 6 B por cada uno de los 128 vectores para que el codigo comun dedjera cual salto desde `rets`. El unico vector del que este informe habla es el 1 (la excepcion de CPU) y todos los demas que pueden saltar fueron reemplazados por `fm1_irq_attach`. Ahora el vector 1 tiene su stub con indice y los otros 127 comparten uno que informa sin indice (`vec` = 0x7F, se imprime como desconocido). La ventana XIP estaba en 3 496 B libres, 600 bajo el ideal de 4 096: esto es lo que la devuelve. El numero final sale del `target build` de este commit; no se declara antes.

`tests/vec_frame_test.py` sigue midiendo el marco (26 palabras: la del stub mas las 25 del comun) y falla si alguien vuelve a una tabla con el conteo viejo.

## v3.5.8 — el marco de excepcion y el duenio de SFC_CON pasan a ser tests

LO QUE FALTABA NO ERA EL ARREGLO, ERA LA COMPROBACION. `fm1_vec.S` empuja 26 palabras, `fm1_fault_c` las lee por indice y el retorno reubica `reti`/`rets`/`psr` en f[23..25] para el pop `{psr, rets, reti}`; nada comparaba esos tres archivos. `tests/vec_frame_test.py` lo hace, y falla si se mueve un store o el paso de 28 B: se probo moviendo los dos. `tests/xip_off_test.py` ahora recorre todo `firmware/` y falla si algo que no sea `fl_enter` o `fl_exit` escribe `SFC_CON`, y fija el limite de `fl_spi_wait` bajo el watchdog. Los dos corren en `host tests`.

LA CADENA DEL CRASH SIGUE EN XIP, Y AHORA SE SABE POR QUE NO SE MUEVE TODAVIA. Con `SFC_CON` a cero el vector apunta a codigo de la flash: el fetch falla en el mismo vector y el watchdog reinicia sin registro. El arreglo parecia mover los stubs y `fm1_fault_c` a `.ram_text`, y se intento: `./build.sh` lo rechaza, porque `tools/build.py` falla si `.ram_text` contiene **llamadas**, y este camino tiene que llamar a la pantalla. La regla es correcta (el codigo de RAM no puede depender de la flash) y la requisicion tambien: hace falta una seccion propia para el informe, copiada al arranque y excluida de esa regla, o un informe que no llame a nada. Queda medido y escrito en `docs/ESTABILIDAD_2026-12-21.md`; no se declara resuelto.

## v3.5.7 — un SPI muerto paga su espera una vez, no una vez por byte

LA VENTANA XIP-OFF, OTRA VEZ, PERO SIN INTERRUPCIONES DE POR MEDIO. `fl_spi_wait` esperaba la bandera del SPI hasta 50 000 000 iteraciones: en un bus trabado son unos 4 s con `SFC_CON` a cero y las interrupciones apagadas, y `fl_tx` la llama por cada byte, asi que un programa de 256 bytes podia pasar minutos ahi. El watchdog (1 s en su ventana mas corta) reinicia la unidad en medio de un erase, y la pantalla de crash no puede salir: su codigo esta en XIP, que en ese momento esta apagado. Ahora el limite es 50 000 iteraciones (~6 ms, mil veces el byte a ~5 us) y `fl_io_err` corta el resto: el primer byte que vence falla la operacion y los siguientes vuelven al instante. Prueba: `tests/xip_off_test.py` fija el limite por debajo del watchdog y el corte por `fl_io_err`; `tests/vec_frame_test.py` fija el marco de excepcion.

EL RETORNO DEL MARCO DE EXCEPCION, MEDIDO EN EL FUENTE. `fm1_vec.S` empuja 26 palabras, lee `reti` de f[16], `psr` de f[20] y el `rets` interrumpido de f[25], y los devuelve a f[23..25] en el orden en que los saca el pop `{psr, rets, reti}`; el paso de 28 B y el pop de 12 B dejan `sp` donde la excepcion lo encontro. No habia ninguna comprobacion de eso en el arbol: lo fija `tests/vec_frame_test.py`, que compara los tres archivos (el asm, el comentario del marco en `fm1_irq.h` y los indices que lee `fm1_fault_c`). Se probo que el test falla: mover un solo store a la palabra de al lado o cambiar el paso de 28 a 24 lo pone en rojo. **No hay defecto encontrado en esa aritmetica**; lo que queda abierto es estructural y esta anotado en `docs/ESTABILIDAD_2026-12-21.md`.

SFC_CON TIENE DOS DUEÑOS, Y AHORA ES UN TEST. `fl_enter` apaga XIP y `fl_exit` lo vuelve a encender; cualquier otro escritor seria una ventana sin mascara y sin cierre. `tests/xip_off_test.py` recorre todo `firmware/` y falla si aparece un tercero, ademas de exigir que los dos sigan escribiendo el registro (si la ventana se muda, el test pide que se diga donde).

## v3.5.6 — 4 096 B de POOL liberados: la linea de pre-delay del reverb ya no es un array aparte

ESTABILIDAD, LA VENTANA XIP-OFF. `ota_hw.c` llamaba a `fl_jedec_ram()` **sin** `irq_save`, y esa funcion corre con `SFC_CON` a cero: durante ese rato no hay XIP. El tick de TIMER5 (10 kHz) caia dentro de la ventana y busca su primera instruccion en una flash que nadie esta sirviendo; ese fetch falla como `PC OUT OF RANGE` en la entrada del handler, que es la forma de las dos pantallas rojas (`pc = isr_timer5+2`). Ahora enmascara igual que `st_read`, `st_erase` y `ota_rawread`. Ademas, cuando el escaneo de pila del informe no encuentra ni una direccion de codigo, el registro guarda las cuatro palabras crudas junto al `sp` interrumpido: asi el proximo incidente dice si el retorno ya estaba corrupto antes del fallo o si lo rechazo el filtro. Sin almacenamiento nuevo. `tests/crash_report_test.c` y `crash_trace_test.c` pasan en este host.

CRASHES REALES, LAS DOS CAPTURAS YA SE LEEN. Las dos pantallas rojas que quedaban sin identificar (`PC OUT OF RANGE`, VEC 1, CORE 0) traian un PC que no era una direccion cualquiera: `0x02858E04` en v3.4.64 y `0x02872F24` en v3.5.5 son **una direccion XIP valida con el bit 23 encendido**, y ninguna instruccion de la imagen ni carga del arbol escribe ese bit. Resueltas contra el ELF exacto de cada release, con el bit quitado caen en codigo real: `0x02058E04` = `draw_graph+0xd8` y `0x02072F24` = `isr_timer5+2` (la ISR de scan, 10 kHz); los RETS son `cv_blit+0xec` en la de v3.5.5 y una funcion local del compilador en la otra. O sea: las dos estan en la ruta de pantalla, una de ellas dentro de la interrupcion periodica, y el informe decia `?` de un sitio que podia nombrar. `cr_pc_norm()` lee el bit de vuelta (`crash_info.h`), la pantalla roja imprime la direccion de ejecucion y la region sale como `XIP*` en vez de `?`. El registro crudo no cambia: `cr_incident` y el `crash` de consola siguen leyendo la palabra tal cual, asi que no se pierde evidencia. Regresion en `tests/crash_report_test.c` con las dos direcciones reales. **No se declara la causa raiz corregida:** no hay unidad fisica ni forma de forzar el fallo aqui, y subir un firmware sin la causa demostrada no es una release estable. Lo que si es seguro: la pila no es el problema medido (`STK` 1068 y 1312 B de 14 080 en las dos capturas).

MARGEN, SIN CAMBIO DE SONIDO: el pre-delay del reverb pagaba 4 096 B de `.pool` por una linea de 2 048 muestras a media tasa que solo corre con ROOM y SPRING (`fx_block`: `G_RTYPE <= 1`; SHIMMER, RESO y CLOUD llevan ese mando a AIR o a PITCH). Esos dos modelos viven enteros dentro de `rv_buf.room`, el struct que la union del reverb ya usa: 20 060 B de una union que la linea unica de CLOUD hace 32 768. La linea entra en ese struct (`rv_buf.room.pre`), asi que el byte que el pool pagaba dos veces desaparece: **4 096 B**, con las mismas muestras en el cable. Un `_Static_assert` nuevo falla el build si los modelos que usan la linea y ella misma dejan de caber en la union. Bit-exacto `[HOST]` x86-64: `tests/audio_quality` da los mismos hashes y los mismos picos antes y despues del cambio (diff vacio sobre las 14 lineas que imprime), y `tests/reverb_test` pasa sus 51 comprobaciones, pre-delay incluido. El numero de POOL del binario AC791N queda para el run de CI de este commit: no se declara un ahorro en la unidad sin el ELF.

DIBUJO, LAS BARRAS QUE SE MUEVEN: DIST y MASTER EQ. La barra de TONE de DIST se movia con el mando y su ancho lo ponia LEVEL, y con TONE en +100 % y LEVEL alto arrancaba en 222 y seguia 82 px mas: se salia del panel. Ahora se acota a su propio carril. Las tres barras que funcionan asi (esa y las de boost y cut de MASTER EQ) comparten un solo cuerpo, `ux_gradbar()`: degradado en tramos de 4 px desde el extremo apagado al encendido, once `ux_mix` y ninguna tabla. Verificado `[HOST]` con el fotograma de `dist` en TONE +100 % y LEVEL 4.0 dB: la barra termina en el borde y el degradado se ve.

XIP, PANTALLAS FRIAS COMPILADAS POR TAMAÑO. `draw_menu()` (2 512 B) y `splash_sig()` (2 622 B) se dibujan solo cuando estan en pantalla: el compilador puede cambiar sus instrucciones por bytes ahi. Los fotogramas de MENU y SPLASH quedan **byte a byte iguales** (comparados con `cmp` antes y despues). El resto del ahorro lo mide CI en el ELF.

DIBUJO, WAVETABLE > PHASE: KNEE, HOLD y X2 dejan de ser la misma linea. Compartian el trazo de siempre y lo unico que decia cual corria era la palabra de arriba. Ahora los tres que no son seno proyectan sombra dos filas bajo la curva, asi el trazo se apoya en el piso en vez de estar impreso en el, y cada uno marca lo que lo hace el mismo: KNEE la esquina donde dobla, HOLD un escalon iluminado bajo cada plano, X2 la linea donde arranca el segundo ciclo. Mismos nueve puntos, mismas dos reglas, SINE **byte a byte igual** (comparado con `cmp` contra el fotograma anterior). Verificado `[HOST]` con fotogramas del barrido en las cuatro leyes.

EL BARRIDO PROBABA OTRA PAGINA, Y NO APLICABA LOS PARAMETROS. Dos defectos del arnes, los dos con el mismo efecto: lo que se miraba no era lo que decia el nombre. (1) `S_EDIT_PHASE` abria `eng(2)` cuando WAVETABLE es el motor **14**, asi que el fotograma llamado `edit_phase` era la pagina EDIT 1 de otro motor. Ahora usa `eng(14)` y `go_page(GR_WTPHASE)`. (2) Los pares `NAME=VALUE` del modo `--shot` se aplicaban **antes** de que la pagina se dibujara, y ese primer dibujo es el que carga el preset, que escribe los mismos parametros: `PHASE=1` seguia dibujando SINE. Ahora se dibuja una vez, se aplican los pares y se fuerza un segundo fotograma. Sin este arreglo, ninguna revision visual de una pagina por sus mandos decia la verdad.

DIBUJO, NOISE > MOVE Y CHAR: las barras dejaron de ser un rectangulo plano. `bar3d()` da a cada barra tres caras con el mismo color: el cuerpo, un labio iluminado en la fila de arriba y una columna sombreada a la derecha, asi una fila de bloques se lee como un muro con profundidad y no como un grafico impreso en el vidrio. Son dos `cv_rect` mas por barra, sin tabla y sin gradiente por pixel, y lo usan las dos paginas que compartian ese dibujo: MOVE 2/7 y CHAR 3/7. Verificado `[HOST]` con el fotograma que dibuja el propio barrido (`ui_render --shot ... edit_noise`, paleta QUANTUM): el labio y el borde se ven en las 20 barras. La baseline de pixeles de esas dos pantallas cambia, y la toma el corredor de CI.

LIMPEZA: se retira `tests/stack_probe_test.c`. Pintaba 256 KiB bajo el puntero de pila para leer la profundidad del arbol de llamadas en el host; contaba al reves, el compilador borraba el pintado por ser escritura muerta, y aun corregidas las dos cosas daba la region entera como usada. No estaba en `run_tests.sh` y no medía nada: la medicion de pila valida es `tools/stack_depth.py`, que lee los frames del desensamblado del AC791N.

## v3.5.5 — Dos lecturas de tabla acotadas y un id de motor comprobado

ENDURECIMIENTO, SIN CAMBIO DE SONIDO NI DE COMPATIBILIDAD: las dos lecturas crudas de `ENGINES[t->eng_req]` (la columna ENG de la pagina de pista y el anuncio ENGINE) usan ahora `eng_idx()`, como el resto del arbol: un `eng_req` de 250 leia un puntero fuera de la tabla y `->name` leia una direccion que nadie mapea. `proj_unpack_c` (el respaldo del editor) comprueba el id de motor como ya hacia la carga de proyecto: un registro que nombra un motor que este firmware no tiene no es un registro que pueda restaurar. Se revirtio el acotado global de parametros al importar (ver la entrada de v3.5.4) porque cambiaba la carga de los formatos viejos. `tools/stack_depth.py` mide la pila del binario AC791N desde su propio desensamblado.

## v3.5.4 — La linea del pie vuelve a verse entera, y la decoracion cede cuando el lazo va tarde. La regla bajo el nombre de la pagina arrancaba en el borde derecho del titulo (`title_3d()` devuelve la pluma DESPUES del texto, y el codigo la usaba como borde izquierdo), asi que solo se veian sus primeros 8 px: ahora se ancla al borde izquierdo del titulo, termina en 232 y lleva el degradado de la paleta en cuatro tramos de 1 px (cuatro `ux_mix` por fotograma, sin mezcla por pixel). Rendimiento medido `[HOST]` x86-64, `tests/frame_bench`: el visualizador asentado cuesta 507 640 ns y forzado 790 000; el campo profundo y las ascuas son el 9 % de ese fotograma forzado, asi que cuando el lazo pasa de 20 ms (`main.c`) el fotograma siguiente no los dibuja y conserva traza, barras, picos, metros y etiquetas. NO se declara fluidez en la FM-1: la atribucion del coste restante es trabajo pendiente y el panel real no se midio.

RENDIMIENTO: `engine_block()` pedia los ocho descriptores del motor (llamadas indirectas) en cada bloque de cada pista solo para descubrir que ninguno de los ocho valores se habia movido; ahora compara 16 B primero y en reposo no pide ninguno (~55 000 llamadas por segundo menos con cinco pistas a 44,1 kHz). `voice_victim()` cuenta las voces ocupadas y busca el bajo en el mismo recorrido con que elige el candidato, no en dos pasadas sobre las cinco partes. Sin cambios de sonido, de reparto ni de orden de victimas. Ver docs/FASE1_RENDIMIENTO_2026-12-20.md.

SONIDO: DRUM-X escucha la velocidad. Antes la velocidad llegaba a la caja del motor como nivel y nada mas: a 40 y a 127 el golpe arrancaba igual —mismo descenso de tono, mismo golpe de maza— y el golpe suave era el fuerte bajado. Ahora `dx_run()` escala la profundidad de su envolvente de tono (x0,5..x1,5 del PMOD del parche) y `dx_run_sn()` arranca el click a la mitad en la velocidad 0 y entero en 127; las dos cosas son funcion de la velocidad de la nota, asi que una secuencia suena igual cada vez. Por eso cambiaron las muestras: `tests/audio_quality.txt` se re-leyo del mismo corredor que las midio (run 50637078623), con los picos, la continua y el escalon intactos y solo el hash movido en las siete escenas que llevan bateria. Regresion en `tests/drumx_test.c`: un parche de bombo y uno de caja golpeados a 20 y a 127, el bombo contado en cruces por cero en 11 ms (21 -> 28) y el click de la caja en el pico de sus primeros samples (7 538 -> 8 555); un build que vuelva a ignorar `vel` da los mismos numeros dos veces y falla. 29 checks en este host. No hay validacion auditiva: no se escucho la FM-1.

EL ACOTADO GLOBAL DE LA CARGA SE PROBO Y SE REVIRTIO. Acotar cada parametro de cada pista al `[min, max]` de su descriptor al importar parecia la raiz de las lecturas fuera de tabla, y `project_test` demostro que no: \"every parameter kept\" paso a rojo en FUN2, FUN3, FUN4, FUN5 y FUN1 -> FUN6, porque un registro escrito contra un rango anterior tiene que conservar lo que guardo. La compatibilidad manda. Las lecturas se corrigen donde ocurren (`LEVEL_DB_X10`, `N_NOTE`, `level_db_text`), que no toca ningun valor guardado.

DOS LECTURAS FUERA DE TABLA EN LA RUTA DE DIBUJO, CORREGIDAS: `LEVEL_DB_X10` tiene 128 entradas y se indexaba con el valor guardado de LEVEL, que un proyecto restaurado o un preset de usuario viejo puede llevar como cualquier int16: con 130 se leian dos bytes pasados del final (`params.c`, y los dos strips del mezclador en `ui_graph.c`). Y `N_NOTE[v % 12]` con `v` negativo indexaba hacia atras: un -8 leia -8. UBSan lo nombra exacto ("index 128 out of bounds for type 'const int16_t[128]'", "index -8 out of bounds for type 'const char *const[12]'") y ASan corta con `global-buffer-overflow`. Las dos se indexan ahora con el valor acotado o sin signo, y los dos strips comparten un solo cuerpo (`level_db_text`), que ademas quita una copia de la cuenta. Ninguna de las dos voltea la CPU: el registro esta en XIP y el dibujo muestra un numero falso. Se encontraron barriendo cada descriptor contra los 65 536 valores con `tests/param_format_test.c`, que ahora corre en `run_tests.sh`.

CRASH, DEFECTO LATENTE CORREGIDO: `params_by_count()` leia fuera de su array cuando un registro traia menos de ocho parametros. `nc = np - 8u` es aritmetica sin signo: con `np` de 0 a 7 se envolvia a ~4,29e9 y el segundo lazo leia `in[nc + i]`, muy lejos del final del array del llamador (`up_params` le pasa una pila de `UP_PMAX * 2`; `project.c` su propio `values`). Con el cuerpo viejo, ASan corta con `access-violation ... in params_by_count` en esa linea. **Hoy no es alcanzable**: `up_valid()` exige `np >= 8` y los dos lectores de proyecto validan `np` 8..P_COUNT antes de mapear, asi que es una guarda ausente, no la explicacion del crash fisico. Ahora, si `np < 8`, el registro no tiene bloque de parametros de motor y todos toman su valor por defecto, que es lo que los dos lazos del camino normal escriben; `tests/params_count_test.c` pasa con `np` 0..7, 8, 69 y P_COUNT. El fuzz de proyectos gana ademas el cambio de motor y de preset antes de capturar el registro, y un cambio de motor sobre el proyecto restaurado con el audio sonando (6 000 iteraciones, 632 importados, ASan/UBSan limpio en este host).

DIAGNOSTICO (Bug #113): el informe de un crash llevaba cuatro palabras `etm0..3` tomadas del rastro de bifurcacion del depurador, y el registro del crash que se persigue las traia vacias: con el PC fuera de la imagen y el RETS dentro de `graph_h` no habia forma de saber que frame venia despues, y la cadena de llamadas no se pudo reconstruir. Ahora, cuando el rastro del depurador no es una direccion de codigo, esas cuatro palabras se leen de la pila interrumpida (`cr_trace_scan`, crash_info.h), del frame mas cercano al mas lejano, con cero bytes de RAM y sin estado. Coste medido `[ELF]` y `[HOST]`: la funcion es pura y la prueba `tests/crash_report_test.c` la ejerce con la pila del informe (skips de palabras impares y de direcciones fuera de la ventana). El `.ram_text` (3 940 B) no se rastrea: sus direcciones de retorno no se anotan, y se dice en el codigo. Tambien entran `UI_ONLY=load_draw` (las 92 paginas dibujadas tras cada restauracion) y `UI_ONLY=load_fuzz` (registros validos con valores absurdos: 120 de 400 pasan el escritor, todos se restauran y dibujan), los dos bajo ASan/UBSan en `host tests`. Sigue sin demostrarse la causa raiz del crash fisico: ese limite esta escrito en docs/FASE1_BUG113_CRASH_2026-12-20.md.

CIERRE: la linea del pie y la decoracion adaptativa. Ver docs/FASE1_FPS_PIE_2026-12-20.md.

## v3.5.3 — CIERRE: auditoría FX y documentación de las fases. Revisadas en código y en frames QUANTUM todas las páginas de FX: DELAY 1/2/3 ya dibujan el campo de ecos con perspectiva, carriles L/R, PING-PONG, WIDE, PITCH, SPRAY, MOD y el cabezal del DSP; REVERB, CHORUS, SLICER, MASTER y MASTER EQ tienen figuras propias que responden a sus mandos. Nada que rehacer y 32 B libres en graph, así que no se añadió dibujo. Sin cambios de audio, sin mover caps ni umbrales. Documento: docs/FASE8_FX_AUDIT_2026-12-20.md. HOST, AC791N, WASM y la FM-1 física se validan por separado.

CIERRE: auditoría FX y documentación de las fases. Revisadas en código y en frames QUANTUM todas las páginas de FX: DELAY 1/2/3 ya dibujan el campo de ecos con perspectiva, carriles L/R, PING-PONG, WIDE, PITCH, SPRAY, MOD y el cabezal del DSP; REVERB, CHORUS, SLICER, MASTER y MASTER EQ tienen figuras propias que responden a sus mandos. Nada que rehacer y 32 B libres en graph, así que no se añadió dibujo. Sin cambios de audio, sin mover caps ni umbrales. Documento: docs/FASE8_FX_AUDIT_2026-12-20.md. HOST, AC791N, WASM y la FM-1 física se validan por separado.

## v3.5.2 — EDIT: WTABLE PHASE tiene por fin su propio dibujo. La pagina GR_WTPHASE no estaba en la tabla de graficos: el unico pixel que cambiaba era el pill generico NOTE/FREE, que ademas tapaba la palabra del modo. Al retirar el pill, la auditoria EDIT del CI mostro que MODE no movia el panel. Ahora tech_wtphase dibuja el ciclo de cada modo (SINE, KNEE, HOLD, X2) con su eje y su nombre; se pagan los bytes retirando las cuatro placas de VOICE 2. Host: auditoria 89 paginas / 295 mandos / 0 sin respuesta, y ui: all passed. La medicion AC791N y la baseline de pixeles quedan al run de CI.

EDIT: WTABLE PHASE tiene por fin su propio dibujo. La pagina GR_WTPHASE no estaba en la tabla de graficos: el unico pixel que cambiaba era el pill generico NOTE/FREE, que ademas tapaba la palabra del modo. Al retirar el pill, la auditoria EDIT del CI mostro que MODE no movia el panel. Ahora tech_wtphase dibuja el ciclo de cada modo (SINE, KNEE, HOLD, X2) con su eje y su nombre; se pagan los bytes retirando las cuatro placas de VOICE 2. Host: auditoria 89 paginas / 295 mandos / 0 sin respuesta, y ui: all passed. La medicion AC791N y la baseline de pixeles quedan al run de CI.

## v3.5.1 — EDIT: el margen vuelve a caber y FREE deja de tapar el modo de Phase. VOICE 2 estrena las placas hundidas de ADDITIVE; NOISE MOVE acota el ancho de CRUSH y el alto de sus bloques, que antes dibujaban una torre de 120 px; los suelos de página cubren el panel completo; el pill genérico NOTE/FREE ya no se dibuja en WTABLE PHASE, donde cubría SINE/KNEE/HOLD/X2. Los cuerpos 3D de NOISE CHAR, las variantes de Phase y las partículas de ANALOG CHAR quedan documentados como bloqueados por los caps (graph +64 B, ui +0 B en host).

EDIT: el margen vuelve a caber y FREE deja de tapar el modo de Phase. VOICE 2 estrena las placas hundidas de ADDITIVE; NOISE MOVE acota el ancho de CRUSH y el alto de sus bloques, que antes dibujaban una torre de 120 px; los suelos de página cubren el panel completo; el pill genérico NOTE/FREE ya no se dibuja en WTABLE PHASE, donde cubría SINE/KNEE/HOLD/X2. Los cuerpos 3D de NOISE CHAR, las variantes de Phase y las partículas de ANALOG CHAR quedan documentados como bloqueados por los caps (graph +64 B, ui +0 B en host).

## v3.5.0 — Línea 3.5: iconografía global, legibilidad y suelo con el color de cada tema

Abre la línea 3.5 con el trabajo de acabado de la 3.4.x ya medido: icono de página global por familia (sin tablas
ni dibujos nuevos), Master EQ 2/2 con M y S en la misma baseline, L/R y M/S en tinta primaria, `UI_DIM_PCT` de 42 a
52 para los grises de SAVE/PRESETS, y un solo suelo por página: `ground_col` lleva el pie hacia `T_THEME` con ACCENT
de minoría y `graph_heat` se retira. Recursos: imagen AC791N 579 316 B (**-112 B**), `graph` 116 782 B de 117 000 B
(**218 B** de margen, +104 B), RAM libre 9 668 B. Sin cambios de audio, voces, motores, FX, presets ni formato de
proyecto.

## v3.4.68 — Degradado compartido con el color de cada tema: ground_col lleva el pie hacia T_THEME y arranca más claro en todas las páginas. graph_heat se retira porque duplicaba la sombra sobre la misma rampa y gastaba graph, que tenía 114 B de margen. Sin cambios de audio.

Degradado compartido con el color de cada tema: ground_col lleva el pie hacia T_THEME y arranca más claro en todas las páginas. graph_heat se retira porque duplicaba la sombra sobre la misma rampa y gastaba graph, que tenía 114 B de margen. Sin cambios de audio.

## v3.4.67 — Icono de pagina global por familia (glifo, tamano y footer existentes), Master EQ 2/2 con M y S en la misma baseline y en tinta primaria, L/R legibles y UI_DIM_PCT 42 -> 52 para los grises de SAVE/PRESETS en todas las paletas. La fila 0 del encabezado recupera el labio del tema: el cambio a T_BG fallaba la prueba de roll del host.

Icono de pagina global por familia (glifo, tamano y footer existentes), Master EQ 2/2 con M y S en la misma baseline y en tinta primaria, L/R legibles y UI_DIM_PCT 42 -> 52 para los grises de SAVE/PRESETS en todas las paletas. La fila 0 del encabezado recupera el labio del tema: el cambio a T_BG fallaba la prueba de roll del host.

## v3.4.66 — CHAR: fondo del tema y centro, sin línea superior

CHAR: fondo del tema y centro, sin línea superior

## v3.4.65 — FASE 5/9: interna nombres de GENRE/RECIPE (+268 B XIP, +16 B RAM) y etiquetas FILTER con cv_pill; sin cambios de audio

FASE 5/9: interna nombres de GENRE/RECIPE (+268 B XIP, +16 B RAM) y etiquetas FILTER con cv_pill; sin cambios de audio

## v3.4.64 — FASE 5/9 — EDIT: FILTER compartido y CHARACTER. Etiquetas 100/1K/10K con placa e tinta del tema (T_BG/T_SURF/T_TEXT, sin color fijo) en todas las páginas FILTER de los diez motores; muro con desvanecido por profundidad, cresta con sombra y DRIVE en ocho celdas bajo el eje, distinto de CUT/RES. CHARACTER baja a 30..88 % con cama, relleno frontal y eje; KTR+/TONE siguen leyendo el DSP sin cambios. Cabecera EDIT sin el glifo de motor redundante (transporte, metrónomo, BPM y carga intactos) y sin el flash de 900 ms que ocultaba nombre y pasos: draw_foot en el primer cuadro. HOST: 7537 cuadros, 231x27 pantallas, 0 lint, 4 488 256 alineaciones sin error, baseline actualizado. AC791N/WASM/emulador en CI.

FASE 5/9 — EDIT: FILTER compartido y CHARACTER. Etiquetas 100/1K/10K con placa e tinta del tema (T_BG/T_SURF/T_TEXT, sin color fijo) en todas las páginas FILTER de los diez motores; muro con desvanecido por profundidad, cresta con sombra y DRIVE en ocho celdas bajo el eje, distinto de CUT/RES. CHARACTER baja a 30..88 % con cama, relleno frontal y eje; KTR+/TONE siguen leyendo el DSP sin cambios. Cabecera EDIT sin el glifo de motor redundante (transporte, metrónomo, BPM y carga intactos) y sin el flash de 900 ms que ocultaba nombre y pasos: draw_foot en el primer cuadro. HOST: 7537 cuadros, 231x27 pantallas, 0 lint, 4 488 256 alineaciones sin error, baseline actualizado. AC791N/WASM/emulador en CI.

## v3.4.63 — FASE 4/9 — CPU, renderizado y arquitectura: el campo profundo del visualizador salta por banda lo que cae fuera de sus 88 filas y elimina el arco muerto bajo el panel; el bucle de espera sirve FX/EDITOR una vez por ms; el detent del encoder usa desplazamiento (t5_key_scan 234 -> 224, 0 divides). AC791N: .text 577440 -> 577472 B, imagen 580140 -> 580172 B, XIP libre 4166 -> 4134 B, RAM 9652 B igual, huecos 269 B; 7537 cuadros HOST identicos, visualizador HOST ~6 % menos pared; target run 50490227302. Incluye el contrato del test de particulas actualizado a la firma con banda.

FASE 4/9 — CPU, renderizado y arquitectura: el campo profundo del visualizador salta por banda lo que cae fuera de sus 88 filas y elimina el arco muerto bajo el panel; el bucle de espera sirve FX/EDITOR una vez por ms; el detent del encoder usa desplazamiento (t5_key_scan 234 -> 224, 0 divides). AC791N: .text 577440 -> 577472 B, imagen 580140 -> 580172 B, XIP libre 4166 -> 4134 B, RAM 9652 B igual, huecos 269 B; 7537 cuadros HOST identicos, visualizador HOST ~6 % menos pared; target run 50490227302. Incluye el contrato del test de particulas actualizado a la firma con banda.

## v3.4.61 — FASE 3/9 — assets y sistema gráfico: iconos 16/24 con listas dispersas y centinela (139 -> 33/4 B), offsets de los tres tamaños a 12 bits en una tabla (359 -> 215 B) y búsqueda de celda más corta. AC791N: .text 577704 -> 577440 B, imagen 580404 -> 580140 B y XIP libre 3902 -> 4166 B; RAM 9652 B y POOL/LOWBUF sin cambio, ui (the rest) 132784/132800. HOST: text_ref 8262 cadenas exactas, ui_render 231x27 pantallas y 4492663 alineaciones sin hallazgos; target run 50482912222.

FASE 3/9 — assets y sistema gráfico: iconos 16/24 con listas dispersas y centinela (139 -> 33/4 B), offsets de los tres tamaños a 12 bits en una tabla (359 -> 215 B) y búsqueda de celda más corta. AC791N: .text 577704 -> 577440 B, imagen 580404 -> 580140 B y XIP libre 3902 -> 4166 B; RAM 9652 B y POOL/LOWBUF sin cambio, ui (the rest) 132784/132800. HOST: text_ref 8262 cadenas exactas, ui_render 231x27 pantallas y 4492663 alineaciones sin hallazgos; target run 50482912222.

## v3.4.60 — FASE 2/9 — RAM y memoria: .bss 88480 -> 87776 B (-704) y RAM libre 8928 -> 9632 B en AC791N; .text -176 B e imagen 580580 -> 580404 B (XIP libre 3726 -> 3902 B), huecos 315 -> 269 B. cv_rowv pasa a bitset (240 -> 30 B), lcd_fillbuf a 128 px (480 -> 256 B) y el chunk de backup usa main_scratch (256 -> 0 B). POOL y LOWBUF intactos; sin mover caps, pisos ni reservas. Intentos step_t bitfields y quitar proj_drop_fm6 medidos y revertidos por XIP (+1622/+166 B). HOST: ui_render --sectionaudit, backup_test y lcd_st7789_test con ASan/UBSan, project_test; target AC791N run 50469104028 success.

FASE 2/9 — RAM y memoria: .bss 88480 -> 87776 B (-704) y RAM libre 8928 -> 9632 B en AC791N; .text -176 B e imagen 580580 -> 580404 B (XIP libre 3726 -> 3902 B), huecos 315 -> 269 B. cv_rowv pasa a bitset (240 -> 30 B), lcd_fillbuf a 128 px (480 -> 256 B) y el chunk de backup usa main_scratch (256 -> 0 B). POOL y LOWBUF intactos; sin mover caps, pisos ni reservas. Intentos step_t bitfields y quitar proj_drop_fm6 medidos y revertidos por XIP (+1622/+166 B). HOST: ui_render --sectionaudit, backup_test y lcd_st7789_test con ASan/UBSan, project_test; target AC791N run 50469104028 success.

## v3.4.59 — FASE 1/9: XIP -700 B y REACH +80 B en AC791N; tablas de iconos y arquetipos de bajo compactadas, curva EQ compartida

FASE 1/9: XIP -700 B y REACH +80 B en AC791N; tablas de iconos y arquetipos de bajo compactadas, curva EQ compartida

## v3.4.58 — FX/SEQ/HOME: 144 mandos con dibujo que responde a sus parametros reales (0 fallos en HOST), cabecera 1 px arriba y recursos recuperados: XIP libre 1664 -> 2332 B (sobre piso 2304) y reach 7628 -> 8248 B en el ELF AC791N, sin mover caps ni pisos

FX/SEQ/HOME: 144 mandos con dibujo que responde a sus parametros reales (0 fallos en HOST), cabecera 1 px arriba y recursos recuperados: XIP libre 1664 -> 2332 B (sobre piso 2304) y reach 7628 -> 8248 B en el ELF AC791N, sin mover caps ni pisos

## v3.4.57 — FX/SEQ/HOME: auditoria conductual (0 fallos), dibujos de FX/SEQ/HOME responden a sus mandos y --sectionaudit en run_tests.sh

FX/SEQ/HOME: auditoria conductual (0 fallos), dibujos de FX/SEQ/HOME responden a sus mandos y --sectionaudit en run_tests.sh

## v3.4.56 — Auditoría EDIT de los diez motores: prueba conductual sobre 89 páginas y 295 mandos; corrige 11 gráficos sin respuesta (MORPH TILT/DETUNE, NOISE CHARACTER/HPF y FM6 EDIT 1/2) sin tocar DSP, parámetros, presets ni páginas; cierre documentado de v3.4.55.

Auditoría EDIT de los diez motores: prueba conductual sobre 89 páginas y 295 mandos; corrige 11 gráficos sin respuesta (MORPH TILT/DETUNE, NOISE CHARACTER/HPF y FM6 EDIT 1/2) sin tocar DSP, parámetros, presets ni páginas; cierre documentado de v3.4.55.

## v3.4.55 — FASE 9–10: estabilidad del registro de fallo (fallo anidado, pila de usuario pintada, diagnóstico empaquetado), timing musical corregido según FM1_TICKS_PER_US, estrés de 10 motores y recorte/movimiento de la pantalla de fallo para recuperar margen de core y XIP.

FASE 9–10: estabilidad del registro de fallo (fallo anidado, pila de usuario pintada, diagnóstico empaquetado), timing musical corregido según FM1_TICKS_PER_US, estrés de 10 motores y recorte/movimiento de la pantalla de fallo para recuperar margen de core y XIP.

## v3.4.54 — FASE 8/10: renueva WTABLE 1-3, ADDTV DRAW/DRAW 2 y DRUM-X KIT 3 / X-MOD; audita los 10 motores y publica matriz pagina/mando/parametro/grafico/prueba

FASE 8/10: renueva WTABLE 1-3, ADDTV DRAW/DRAW 2 y DRUM-X KIT 3 / X-MOD; audita los 10 motores y publica matriz pagina/mando/parametro/grafico/prueba

WTABLE 1-3: MORPH con onda actual/fantasma/segunda onda DETUNE, UNI y SUB en la lectura; TONE con respuesta de dos polos, RES, HARM y DRIVE con curva y pulsos animados; CHARACTER con WARP/POSMOD/FOLD, medidor y cursor POSMOD desde 1%, fantasma interpolado Q8 y modo SINE/KNEE/HOLD/X2. POSMOD pasa a Q8 en wt_pos/wt_preview y wt_render suma psm sin >>8, manteniendo la escala DSP y eliminando el umbral ~17%. ADDTV DRAW/DRAW 2 conserva las ocho torres 3D con cara superior/lateral, gradiente, tono armonico, riel de fase y perfil real; GR_DRAW incluye ad_live_sig y addtv_main prueba fase viva en ambas paginas. DRUM-X conserva sus 15 paginas: KIT 3 muestra BP/FEEDBK en tiras de 16 segmentos, X-MOD dibuja LFO con DEPTH minimo visible, banda RAND y cursor por RATE, y GR_DXIMG incluye dx_tone. Auditoria de los 10 motores y matriz completa en docs/FASE8_AUDITORIA_MOTORES_2026-12-18.md. HOST: --selftest fase8 ok, --selftest fase7 ok, --addtv ok (DRAW y DRAW 2 vivos), --editpages 149 frames 0 LINT. No se toca audio/DSP/presets/formatos fuera de la precision Q8 de WTABLE; FM-1 fisica no verificada. AC791N/WASM y pixel baseline se miden en CI.

## v3.4.53 — v3.4.53: recursos criticos con margen, splash restaurado, header 17 px (elementos 1 px abajo), bateria cargando en zigzag, GLO/MONITOR sin solapes, SCL TUNE 6 px mas abajo, MASTER EQ dentro de sus cuadros y release/instalador/emulador actualizados

v3.4.53: recursos criticos con margen, splash restaurado, header 17 px (elementos 1 px abajo), bateria cargando en zigzag, GLO/MONITOR sin solapes, SCL TUNE 6 px mas abajo, MASTER EQ dentro de sus cuadros y release/instalador/emulador actualizados

## v3.4.52 — recorte de 2 438 B en graph (the pages) sin cambiar píxeles: helpers de tinta compartidos (bg_mix, bg_tint, surf_tint y tint_text/tint_bg/tint_surf/tint_acc) y cuerpo de planetas común gw_sys_body en ui_being.c, ui_tech.c y ui_graph.c.

recorte de 2 438 B en graph (the pages) sin cambiar píxeles: helpers de tinta compartidos (bg_mix, bg_tint, surf_tint y tint_text/tint_bg/tint_surf/tint_acc) y cuerpo de planetas común gw_sys_body en ui_being.c, ui_tech.c y ui_graph.c.

HOST: el barrido completo da 7 537 frames idénticos byte a byte al baseline build/ui_new/ppm (0 diferencias), 0 lint findings y 0 fallos de alineación en 4 492 525 mediciones de 71 lugares. AC791N (ELF real de CI run 50275114384, commit 91183e6a): imagen 578 792 B de 585 728 (6 936 libres, piso 2 304), código 466 320 B, graph (the pages) 114 458 / 117 000 B (2 542 libres; contra v3.4.48, 116 458 B y 542 libres, el módulo cede 2 438 B y supera aquel margen por 2 000 B), ui (the rest) 130 452 / 132 800; RAM .data+.bss 89 376 / 98 304 (8 928 libres), LOWBUF 26 840 / 32 768 (5 928 libres), POOL 310 604 / 320 512 (9 908 libres); engines 28 260 / 28 300 (+852 contra margin_baseline, declarado en target.yml sin mover caps ni pisos). WASM y FELUCCA_FLASH=0 verdes en el mismo run. No se tocan audio/DSP/voces/pistas/motores/presets/formatos; FM-1 física no verificada. El snapshot XIP se rebasa con el ELF AC791N de CI de esta versión.

## v3.4.51 — FASE 7/10 + tipografía plana Space Grotesk: renueva PHASE, LOFI RETRIG, WHEEL y NOISE; libera recursos y publica release

FASE 7/10 + tipografía plana Space Grotesk: renueva PHASE, LOFI RETRIG, WHEEL y NOISE; libera recursos y publica release


FASE 7/10: PHASE 1/2 añade movimiento de fase, ondas más profundas, fantasma de WAVE2/ENV, SUB en la onda, separación visual MIX/RING/PM, cabezal de fase y rieles de PM; LOFI RETRIG conserva las rampas NOTE/FREE con pila de profundidad, añade cabezal proporcional y la línea vertical del cabezal; WHEEL corrige la velocidad real del rotor (0,8/6,7 Hz, sin movimiento con ROTOR OFF), recupera el barrido de BARS y el rotor pequeño de CHAR, y CHAR responde a ROTOR+ y P.DCY; NOISE SRC deja de depender de DENSE (que vive en MOVE), mueve la fuente, desplaza las muestras retenidas y la deriva. Sin estados persistentes nuevos; no se tocaron voces, pistas, motores, presets, formatos ni DSP. Para margen se movieron los buffers OTA (`hdr`, `b`, `mine`) y `midi_sel_on` de LOWBUF a `.pool`, se compactó el bucle RESO de REVERB, se despachó el grafo por índice de motor y se recortaron cálculos repetidos en WHEEL/TECH; LOWBUF pasa de 2 428 a 5 420 B libres, RAM `.data+.bss` queda en 88 240 / 98 304 B (10 064 libres, +5 852 sobre el baseline 4 212), POOL en 308 856 / 320 512 B (11 656 libres) y `ram_holes` se mantiene en el baseline. `tests/ui_render --selftest fase7` (HOST): 9/9 comprobaciones ok, 0 FAIL; barrido completo HOST: 0 lint findings y 0 fallos de alineación. Medido en el ELF AC791N (target build run 50225454804, commit `4acd071c`): imagen 580 356 B de 585 728 (5 372 libres), XIP código 470 776 B, constantes 104 788 B, reach 8 324 B; `ui (the rest)` 132 004 / 132 800, `graph (the pages)` 116 880 / 117 000 (+120 libres), `core + unattributed` 60 380 / 60 400, `engines` 28 250 / 28 300, `fx + slicer` 26 384 / 26 500, `graph + sequencer` 66 608 / 67 200, `usb + midi` 4 168 / 4 204, `voice + mod` 15 270 / 15 400; márgenes de módulo declarados en el workflow sin mover ningún cap/piso. El baseline de píxeles se adopta del artefacto `ui-pixels` de ubuntu-24.04; WASM/emulador se construyen en CI sobre v3.4.50; FM-1 física no se tocó ni se validó.

TIPOGRAFIA PLANA (2026-12-18): se elimina todo el relieve 3D del texto en gfx.c (cv_text_depth, cv_hard, CURVE_HARD y title_3d plano) y se adopta Space Grotesk variable (SIL OFL 1.1, assets/fonts/SpaceGrotesk[wght].ttf) en las tres caras S 12 px @500, M 15 px @600 y L 18 px @700, preset space-grotesk de tools/gen_aa_font.py, con tracking -0.04/-0.05/0.0 y DEEP M en minusculas; se actualizan las metricas de theme_test y se quita el assert fijo de LZ4_AFS_LEN. Se corrigen los solapes de 1-2 px que dejaba la nueva metrica en FX, DLY, ARP, MONITOR, FM6, MACROS, LAYER DRUM y las etiquetas verticales de PERFORM/FX, sin tocar audio/DSP/voces/pistas/motores/presets/formatos ni escribir la FM-1 fisica. HOST: THEME_OK, selftest fase7 9/9 ok, barrido completo 231 pantallas x 27 paletas con 0 lint findings, 0 inks, 0 GREY/MONO fuera de neutro y 0 fallos de alineacion en 4 492 525 mediciones de 71 lugares (STYLE LINE y MENU > LARGE en 0). Medido en el ELF AC791N run 50239871957 commit ca09d1f1: imagen 582 888 / 585 728 B (2 840 libres, piso 2 304), codigo 470 404 B, reach 8 696 B; RAM .data+.bss 89 388 / 98 304 (8 916 libres), LOWBUF 26 840 / 32 768 (5 928 libres), POOL 310 604 / 320 512 (9 908 libres), RAMTEXT 3 940 / 5 988 (2 048 libres); allow-growth XIP=3408 y graph=780 declarados en target.yml sin mover caps ni pisos (transvase LOWBUF/POOL/RAM por XIP). WASM compilo y coincidio con el render nativo en el mismo run. Imagenes del repositorio (assets/screenshots, assets/ui-art/art) y del sitio (web/site/assets) regeneradas con la tipografia nueva; emulador, instalador y sitio se publican en CI sobre v3.4.51. FM-1 fisica no verificada.

## v3.4.49 — FASE 5+6/10: identidad visual 3D, gráficos EDIT por parámetro, recursos de UI recuperados y pruebas HOST de FASE 6

FASE 5+6/10: se restaura la identidad visual 3D (relieve de texto con curva dura y segundo escalón L, knobs con pozo/cuerpo/cara, bisel de header y batería con barra LOW, animación REC y barrido de cambio de motor, `ground_col` más oscuro) y se completa FASE 6 con `graph_filter` compartido (eje de frecuencia, marcador de corte, riel INT, formantes y DRIVE con transición CUT/RES), curvas KTR+/TONE y NOISE en ANALOG, barras M.STRT/GLIDE en TILT, `graph_levels` por descriptor con `F_PCTINV`, y `graph_glide` con VOICE/VOICE 2, GLMODE y curva GLIDE en 0. La caché de rampas pasa a 43 slots con `CURVE_HARD` en la clave: libera ~200 B de RAM frente a FASE 4. Para dejar margen real se compactaron el splash, el popup de presets y líneas de la pantalla de crash, y se simplificaron rutas USB/MIDI y el reporte de crash; no se quitaron voces, motores, pistas ni parámetros. `tests/ui_render --fase6`: 106 ok, 0 FAIL [HOST]. Medido en el ELF AC791N (run 50181376525, commit `1709fb7a`): imagen 577 928 B (-108 vs v3.4.48), XIP código 470 480 B, constantes 104 748 B, libre XIP 5 684 B (+108), alcance/reach 8 620 B (+108), RAM `.data+.bss` 88 240 B (-160), `ui (the rest)` 131 872 / 132 800 B (+928 libres), `graph (the pages)` 116 716 / 117 000 B (+284), `core + unattributed` 60 380 / 60 400 B (+20), `usb + midi` 4 168 / 4 204 B (+36), `voice + mod` 15 270 / 15 400 B (+130, `voice + mod=40` declarado por el corrimiento de LTO), `engines` 28 250 / 28 300 B (+50); padding de RAM rebasado a 311 B medido en CI. Release, paquete, instalador, emulador y sitio se construyen y publican desde CI sobre v3.4.49; la validación WASM y la FM-1 física no se pueden medir en este host.

## v3.4.48 — FASE 4/10: optimizacion transversal de CPU y arquitectura grafica compartida; auditoria de 10 motores, curvas de filtro/envolvente y tintas sin recalculo, separacion audio/UI, mediciones AC791N y baselines

FASE 4/10: optimizacion transversal de CPU y arquitectura grafica compartida; auditoria de 10 motores, curvas de filtro/envolvente y tintas sin recalculo, separacion audio/UI, mediciones AC791N y baselines

## v3.4.47 — FASE 3/10: optimiza iconos, fuentes y PNG sin perder calidad; audita pantallas, paletas y bateria

FASE 3/10: optimiza iconos, fuentes y PNG sin perder calidad; audita pantallas, paletas y bateria

## v3.4.46 — FASE 2/10: recupera 3264 B de RAM con un scratch unico del lazo principal y prepara la UI

FASE 2/10: recupera 3264 B de RAM con un scratch unico del lazo principal y prepara la UI

## v3.4.45 — Fase 7/7: DIST legible, HOME sin solapes, indicador de preset estable y revisión de brillo

Fase 7/7 de UI global: el icono DIST pasa a una onda cuadrada recortada; OVERVIEW, MIXER y PERFORMANCE eliminan los solapes de guion/pasos, tira indicadora/placa y etiqueta/valor en filas extremas; el número de PRESETS ya no rueda y queda visible durante el cambio. El brillo físico queda sin validar y documentado como bloqueado: PA2 es GPIO y no hay PWM demostrado ni medición en la FM-1.

## v3.4.44 — docs: estado y pendientes de la release v3.4.43 publicados en main

docs: estado y pendientes de la release v3.4.43 publicados en main

## v3.4.43 — FASE 4-7: ANALOG/LOFI/NOISE, WTABLE/ADDTV, PHASE/WHEEL y mapa F1/F2 de VOICE

Fase 4: páginas de ANALOG, LOFI y NOISE con las leyes del motor, sin recursos duplicados.
Fase 5: WTABLE y ADDTV con páginas propias, tono y carácter; la suma de ADDTV no se recortó.
Fase 6: PHASE, WHEEL y cierre visual de los ocho motores; el alcance de RAMTEXT y la reserva de XIP pasan.
Fase 7: mapa F1/F2 de VOICE con anclas de `formant_show()`, VOWEL/VOWEL2 y transición según TALK; reutiliza `cv_rect`, `cv_line_t` y `ux_mix`. `wt_chr_samp` pasa a `eng_wavetable.c` junto a `wt_preview`; se quitan rótulos duplicados por las tarjetas.

Medido en el ELF AC791N del run 49803452439, commit 22c0756f: imagen 578 364 B; XIP libre 5 256 B; `graph` 116 292 / 117 000 B (708 libres); `ui` 132 780 / 132 800 B (20 libres); `engines` 28 248 / 28 300 B (52 libres, `engines=840` declarado en `target.yml`); RAM `.data+.bss` 89 956 / 98 304 B; POOL 307 360 / 320 512 B; LOWBUF 31 124 / 32 768 B; RAMTEXT 3 940 / 5 988 B con alcance 8 280 B sobre piso 8 192 B. `margin gate` sin fallos. Snapshot XIP y baseline de UI del runner actualizados. No se escribió la FM-1 física.

## v3.4.42 — Fase 2/7 y Fase 3/7: UNDO de una sola imagen, reel de GEN con menos XIP y cache de rampas de texto de 48

Fase 2/7: el UNDO usa una sola imagen de proyecto. El staging es `proj_wire` y se copia a `undo_st`; el POOL recupera 3 840 B sin cambiar el comportamiento del UNDO ni del REDO.

Fase 3/7: el reel de GEN usa `str_kv`/`str_add_int` en diez etiquetas con numero; el codigo XIP baja 176 B. La cache de rampas de texto pasa de 40 a 48 ranuras porque FX usa 41 pares: cuesta 312 B de `.bss` y el lint de FX vuelve a cero.

Medido en el ELF AC791N: imagen 577 780 B, XIP libre 6 526 B, POOL 314 528 B con 13 152 B libres, REACH 8 924 B. Snapshot XIP y baseline de UI del runner actualizados.

## v3.4.41 — fx: icono DIST original, ajustes CHORUS/SLICER, leyenda DELAY bajo el grafico y baseline confiable desde CI; ship.py detecta UI pixels y valida versiones

fx: icono DIST original, ajustes CHORUS/SLICER, leyenda DELAY bajo el grafico y baseline confiable desde CI; ship.py detecta UI pixels y valida versiones

## v3.4.40 — temas oscuros: degradado de altura completa, superficies con tono (THERMAL), bisel 3D en cabeceras e iconos de motor, marcas min/max en knobs, NOISE MOVE TRK y margen de modulos

temas oscuros: degradado de altura completa, superficies con tono (THERMAL), bisel 3D en cabeceras e iconos de motor, marcas min/max en knobs, NOISE MOVE TRK y margen de modulos

Temas oscuros: en palette_set (gfx.c) THERMAL levanta T_SURF con ux_mix(T_BG, ux_mix(theme, accent, 45), 22) cuando surf==0 y no es MONO; con T_SURF distinto de T_BG las tarjetas de knobs y las cajas SCL dejan de ser cuadros negros y el chamfer de cv_rrect pinta su rampa. ux_ground_rows y ux_ground_at pasan a rampa lineal sin curva cuadratica ni amortiguacion: el degradado de HOME (OVERVIEW, MIX, PERFORMANCE) y de todas las paginas con suelo comun llega a la parte superior. Revisados con capturas HOST x86 QUANTUM, GRAPHITE, OXIDE, ECLIPSE, NIGHT, GREY y MONO.

Visual: pg_head dibuja linea de luz y titulo con title_3d (graph_fm6_char usa pg_head); cv_icon_eng (deco.c) pinta placa biselada bajo el glifo en el pie y en la cabecera; ux_gauge_marks marca minimo y maximo en card_gauge; knob_arc y gw_mini_bakelite_knob marcan los extremos de su arco; graph_noise_tail (MOVE) dibuja el riel de TRK con su muesca, cerrando el pendiente de NOISE MOVE.

Recursos medidos en el ELF AC791N de CI (run 49667477376, commit 97d4061e): icon_bus_pk usa mascara de medidores en un lazo (mismo pico), palette_set usa mascara de chamfer y un solo modulo, helpers compartidos en deco.c con noinline y un cuerpo para dos llamadores. graph (the pages) 116 986 -> 116 968 / 117 000 (32 libres, -18 B vs v3.4.39); ui (the rest) 132 762 -> 132 710 / 132 800 (90 libres, -52 B vs v3.4.39); core + unattributed 60 272 / 60 400 (128 libres); RAM .data+.bss 89 644 / 98 304 (8 660 libres); XIP gate libre 5 100 con --allow-growth XIP=1180 declarado (crecimiento medido 1 148; imagen 578 520 / 584 306, 5 786 libres); POOL 311 200/320 512 (9 312 libres), LOWBUF 31 128/32 768 (1 640), RAMTEXT 3 940/5 988 con reach 8 200 (>= 8 192), NOINIT 15 696. Caps de modulo sin mover. Snapshot XIP actualizado del ELF de CI. Detalle en docs/FASE4_16_VISUAL_TEMAS_RECURSOS_2026-12-15.md. Pixels: baseline del runner ubuntu-24.04 via ship.py. No se ejecuto hardware fisico ni se escribio la FM-1.

## v3.4.39 — recursos: arena LZ4 compartida (RAM .data+.bss -1952 B), graph bajo cap sin cambiar dibujo y cierre de motores KIT 3 / X-MOD / NOISE SRC

recursos: arena LZ4 compartida (RAM .data+.bss -1952 B), graph bajo cap sin cambiar dibujo y cierre de motores KIT 3 / X-MOD / NOISE SRC

Arena LZ4 compartida: LZ4_FM6_BLOB (1408 B), LZ4_FM6F_BLOB (1024 B) y LZ4_DM_BLOB (928 B) usan una arena de 1408 B + 1 byte de tag con lz4_arena_get() noinline (lz4_tab.c). Libera 1 952 B de .data+.bss medidos en el ELF de CI (RAM .data+.bss 91 596 -> 89 644 / 98 304, 8 660 libres; +4 448 contra baseline). Costo declarado en target.yml: engines=172, graph + sequencer=16, storage + ota=10; XIP allowance sigue en 980.

Recortes sin cambio de pixeles: pg_head noinline, gw_span_at comparte el paso de span de los tres mundos de ui_being.c, gw_ring_semi usa el cuerpo de gw_ring con half=1+back. graph (the pages) 117 068 -> 116 986 / 117 000 (+14); ui (the rest) 132 762 / 132 800 (+38); caps sin mover.

Motores: DRUM-X KIT 3 dibuja BP/FEEDBK en la cinta superior (DX_KIT3, DX_TONE_BP/FB); X-MOD dibuja la curva del LFO con tabla XL[5][8] (RATE/DEPTH/SHAPE/RAND); NOISE SRC usa tabla NSRC[5][14] (MODE elige fuente, DENSE escala altura). NOISE MOVE TRK queda sin marca visual (TRK en la tarjeta) por cap de graph: documentado en docs/FASE4_15_RECURSOS_2026-12-15.md.

Medicion AC791N ELF CI run 49630381469 (commit b0c5d394): XIP 580 364 / 585 728 (5 364 libres, -884 autorizado 980), POOL 311 200/320 512, LOWBUF 31 128/32 768, RAMTEXT 3 940/5 988, NOINIT 15 696/15 696; margin gate 0 fallos. Snapshot XIP actualizado del ELF de CI y baseline de pixeles del runner ubuntu-24.04 (run 49617591115).

## v3.4.38 — auditoría EDIT del resto de motores (LOFI, NOISE, ADDITIVE): DRAW y DRAW 2 ligados al DSP, sin barras genéricas

Auditoría página por página de LOFI, NOISE y ADDITIVE y de las páginas compartidas contra su DSP real (tabla en docs/FASE4_14_EDIT_AUDIT_RESTO_2026-12-15.md). ADDITIVE DRAW 6/9 y DRAW 2 7/9 caían en `graph_card_bars` (cuatro barras genéricas): ahora `ag_page_draw` dibuja las cuatro torres de nivel (`P_LN0..P_LN7`) con etiqueta H1..H4 / H5..H8 y valor, y una marca accent con el parcial que el perfil/TILT/DECAY/EVOLVE/RULE deja en la suma (`ag_spec`, ley del DSP); torre gris si el perfil lo deja mudo. Se retiró `graph_card_bars` (sin uso en páginas EDIT activas; 149 cuadros `--editpages` idénticos en HOST x86) y el respaldo EDIT queda en `graph_scope`, liberando bytes de `graph (the pages)`. LOFI CHIP/TONE/CHAR/RETRIG, NOISE SRC/MOVE/CHAR y las páginas compartidas ya respondían a su DSP; límites documentados: NOISE SRC estiliza MODE, MOVE no dibuja TRK, DRUM-X KIT 3/X-MOD no dibujan BP/FEEDBK/RATE/DEPTH/SHAPE/RAND. Target build CI run 49584521162 (commit 7b82413e): graph (the pages) 116 750/117 000 (+250), ui (the rest) 132 746/132 800 (+54), XIP 579 860/585 728, RAM 91 596/98 304, POOL 311 200/320 512, LOWBUF 31 128/32 768, RAMTEXT 3 940/5 988, NOINIT 15 696/15 696; margin gate 0 fallos, caps sin mover; snapshot XIP actualizado del ELF de CI; baseline de píxeles del runner ubuntu-24.04.

## v3.4.37 — auditoría EDIT de FM6, VOICE, DRUM-X y WTABLE: gráficos ligados a su DSP, páginas distintas y primitiva 3D compartida `gw_plot`

Auditoría página por página de los cuatro motores contra `eng_formant.c`, `eng_wavetable.c`, `eng_fm6.c`, `drumx_voice.c`/`eng_drum.c` (tabla completa en docs/FASE4_13_EDIT_AUDIT_2026-12-15.md). VOICE: las tres páginas dibujaban 3 torres iguales y usaban P_E7 como mezcla VOWEL→VOWL2; ahora `graph_voice` dibuja los cuatro resonadores reales (F1..F4) como espectro de picos sobre `gw_plot`, con VOWEL/VOWEL2 (fantasma), TALK en la opacidad del fantasma, SHIFT, BUZZ/BREATH/Q (ancho y altura), RAND moviendo el fantasma hacia la vocal aleatoria, F3+ / NASAL / ARTIC. WTABLE: las tres páginas repetían `wt_preview(MORPH)`; ahora TABLE conserva tabla y tira de frames, TONE dibuja respuesta paso-bajo (CUT, RES, HARM y DRIVE con fantasma sin procesar), CHAR dibuja la onda con WARP real por modo `P_LRTRG`, POSMOD como fantasma desplazado y FOLD con la ley del motor. FM6: EDIT 1/2 mantienen el chart de algoritmo con barras de nivel por operador (FP_OL), y CHARACTER deja el chart genérico para dibujar la onda de prueba por la cadena real TONE/FOLD (mismos desplazamientos `soft_knee`/`softclip` que `fm6_render`). DRUM-X: `gw_drum_wave` ya no es una forma fija por lane: lee `dx_kit` (PITCH/DECAY/NOISE/COLOR/modo mezclados A→B por MORPH) y los macros TUNE/TONE/DECAY/NOISE/FM ENV/FOLD/DRIVE; en SOUND pages el lane elegido queda resaltado y su onda responde a sus parámetros. `gw_plot` vive en `gfx.c` como primitiva compartida de superficie 3D (cuerpo, cresta, fantasma) para no cargar `graph (the pages)`. Límites declarados: la onda de DRUM-X es una síntesis ilustrativa del comportamiento (no una captura de audio), el eje de VOICE es una suma de picos de resonancia y la respuesta de TONE es una curva de filtro de dos polos aproximada. Target build run 49568638390 (commit dabd0fff): graph (the pages) 116 796/117 000 (+204), ui (the rest) 132 784/132 800 (+16), XIP 579 924/585 728, RAM .data+.bss 91 596/98 304, POOL 311 200/320 512, LOWBUF 31 128/32 768, RAMTEXT 3 940/10 416, NOINIT 15 696/15 696; márgenes de módulo autorizados en el workflow (graph 883, ui 210), ningún cap movido; snapshot XIP actualizado desde ese ELF. HOST x86 CI (run 49572489311, ubuntu-24.04): sweep completo 231 pantallas x 27 paletas, 0 hallazgos de lint, alineación 4 502 652 medidas con 0 fuera de 1 px, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris/neutro; baseline de píxeles re-baseado del runner (7 537 cuadros, 415 líneas cambiadas, principalmente VOICE/WTABLE/FM6/DRUM-X y sus paletas) y `ui_baseline.py verify` ok. Renders editpages de las cuatro familias revisados a ojo en HOST local. No se ejecutó la suite local completa (requiere toolchain AC791N/JieLi, ausente en esta máquina).

## v3.4.36 — WHEEL 1–3 y PHASE 1–3 renovados con dibujo 3D y ligado al DSP; graph (the pages) 116 792/117 000 (+208) medido en el ELF de CI

WHEEL BARS: drawbars en pozos redondeados con cuerpo en gradiente y cara iluminada, dígito y footage separados, golpe de percusión sobre la barra que `drw_perc` marca, etiquetas de grupo SUB/BODY/TOP y onda del registro abajo. WHEEL TONE: decaimiento de PERC, P.DCY en ms, curva de transferencia de DRIVE, rotor girando según ROTOR (OFF/SLOW/FAST) con SLOW/FAST y estado en cabecera; el movimiento sigue reservado a P_E4 (`wh_live`). WHEEL CHAR: lóbulos de LEAK en las barras, P.DCY en ms y ROTOR+ con cuatro pips. PHASE PHS: superficie plegada de fase con rodilla DCW y onda resultante de dos ciclos (W2 tiñe el segundo); LINE: onda de L1 con L2 (MIX/RING/PM), DETUNE, FB y SUB; CHAR: onda con HARM y grano de NOISE. Las cabeceras muestran valores redondeados como las tarjetas. HOST x86: 0 avisos de lint en QUANTUM/GREY/MONO. Target build run 49545773625 (commit 974d543e): graph (the pages) 116 792/117 000 (+208), XIP 575 540/584 306, RAM .data+.bss 91 552/98 304, POOL 311 200/327 680, LOWBUF 31 128/32 768, RAMTEXT 3 940/5 988, NOINIT 15 696/15 696; xip_gate .text +0 B; snapshot XIP actualizado. Pendientes: auditoría de los diez motores EDIT, signal flow, consistencia transversal completa y sweep local; ver docs/FASE4_12_WHEEL_PHASE_2026-12-15.md.

## v3.4.35 — ANALOG 1/10, 2/10 y 3/10 renovados: cuerpo nuevo en las tres, sin la fila de 10 torres de CHARACTER; graph (the pages) 116 994/117 000 (6 libres) medido en el ELF de CI

ANALOG 1/10, 2/10 y 3/10 renovados: cuerpo nuevo en las tres, sin la fila de 10 torres de CHARACTER; graph (the pages) 116 994/117 000 (6 libres) medido en el ELF de CI

ANALOG EDIT 1 (1/10): la onda sonora llena su cuerpo a ambos lados del eje central y dibuja dos ciclos; DETUNE aleja osc 2, MIX abre la amplitud, NOISE reparte los granos. 2/10 FLT: el cuerpo bajo la curva es una superficie en dos bandas (borde encendido y cuerpo); el techo de DRIVE y el riel de INT no cambian. 3/10 CHARACTER: la fila de diez torres que se leia como teclado se va; el shelf de TONE y la rampa de seguimiento de KTR+ son dos superficies continuas con cresta y piso propio, una vuelta por superficie. 1/10 y 2/10 no llevan cabecera nueva; los valores siguen en las cuatro tarjetas de arriba.

Bytes: antes de dibujar se liberaron 42 B en graph (the pages) (116 992 -> 116 950/117 000, +50 libres; run target 49510428918, commit 1c291564): FILT reusa k para la esquina, ADDITIVE dibuja torre y riel de fase en una vuelta, WHEEL BARS lee el nivel del arreglo; luego pg_walk desaparece (el trazo de CHARACTER dibuja cuerpo y cresta en la misma vuelta), se van cabeceras nuevas y micro recortes (pg_tower, wh_wave, ADDITIVE). Final medido en target build run 49516480184, commit 8d6ba74: graph (the pages) 116 994/117 000 (+6 ok), engines 27 568/28 300, XIP 577 856/585 728, RAM .data+.bss 91 596/98 304, POOL 311 200/320 512, LOWBUF 31 128/32 768, NOINIT 15 696/15 696, RAMTEXT 3 940/10 416. Ningun cap movido.

Pendientes resueltos: UBSan strict en dos puntos (ui_graph.c:3416, ph[k] sin inicializar cuando calla: marcador de fase en 0; ui_graph.c:2835, shift de negativo en graph_lofi_tone: paso a uint32_t con los mismos bits, pixeles identicos); tests/xip_snapshot.json actualizado con el ELF de CI (xip_gate local: .text +0 B, ok); baseline de pixeles del runner adoptado (run 49517920685, commit f612f81a: 130 cuadros, 1.7 %, 0 perdidos, 0 nuevos). HOST x86: renders edit_analog, edit_analog2, edit_char vistos; recortes sin cambio de pixeles byte a byte en add_partial, edit_wheel, wheel_tone, wheel_char, edit_analog2.

## v3.4.34 — ADDTV 1/9-3/9 y LOFI TONE 2/8 + CHAR 3/8 renovados; cada encoder de ADDTV cambia el dibujo; graph (the pages) 116 992/117 000

ADDTV 1/9-3/9: parciales en 3D, fase y decaimiento vivos, activos en la suma; cada encoder cambia el dibujo (ui_render --addtv); engines 160 B declarados.

LOFI 2/8 TONE y 3/8 CHAR: la onda de TONE (pliegue de lofi_bend, wobble de VIB, drift de MOTN y XOR de MASK) y la escalera de CHAR (ocho peldaños de BITS+, pasos de RATE+) tienen cuerpo propio; la palabra de MASK se dibuja como sus seis bits; pg_head sube el título y los valores y baja la regla para no tapar letras. 1/8 CHIP se revisó sin cambios. HOST x86: 0 avisos de lint; target build de CI: graph (the pages) 116 992 / 117 000 (8 libres).

## v3.4.33 — NOISE MOVE y CHAR con dibujo propio en EDIT; xip_snapshot y baseline de pixeles al dia; auditoria de recursos XIP/RAM

NOISE MOVE y CHAR con dibujo propio en EDIT; xip_snapshot y baseline de pixeles al dia; auditoria de recursos XIP/RAM

## v3.4.32 — RAM: KC_DATA_B moves from .bss to LOWBUF (1 982 B freed in the 96 KiB window)

RAM: KC_DATA_B moves from .bss to LOWBUF (1 982 B freed in the 96 KiB window)

## v3.4.31 — the engine's mark in EDIT's header: its own glyph, in a colour from the palette's ramp

the engine's mark in EDIT's header: its own glyph, in a colour from the palette's ramp

## v3.4.30 — title_3d: the engine and the page name in relief in the footer, the page's own name in the panel

title_3d: the engine and the page name in relief in the footer, the page's own name in the panel

## v3.4.29 — EDIT de PHASE y WHEEL completos, y el XIP de las dos fases previas: la onda que la doblada de fase produce, las etiquetas de WHEEL TONE fuera de los dibujos, el buscador de bloques repetidos y el mapa medido de las regiones

EDIT de PHASE y WHEEL completos, y el XIP de las dos fases previas: la onda que la doblada de fase produce, las etiquetas de WHEEL TONE fuera de los dibujos, el buscador de bloques repetidos y el mapa medido de las regiones

## v3.4.28 — PHASE dibuja la onda que su inclinación produce, y WHEEL TONE deja de pisar sus dibujos

El EDIT de PHASE enseñaba la rampa de fase doblada en la rodilla de DCW y nada de lo que esa doblada le hace a
la portadora. Ahora la misma caja lleva las dos cosas: la rampa y, encima, dos ciclos de la onda que la misma ley
(`phase_ramp_lvl`) produce, de modo que DCW se ve reformar una onda y no sólo mover un marcador. El primer
intento usó las filas 124..176 y el blit lo cortó: el área del panel bajo la rampa no es superficie de dibujo.
El encabezado repetía `DCW` con otro redondeo que el del encoder (23 frente a 24 %): el número queda sólo en el
encoder.

En WHEEL TONE la etiqueta `ROTOR` estaba en (174, 26), dentro del marco de DRIVE; pasa a (186, 20). La etiqueta
`CLICK` estaba en la fila 79 y su ráfaga en 89..105, sin nada en medio: ahora está junto a sus barras. El valor
de PERC deja de estar descolgado a la derecha de su etiqueta.

Sin cambio de tamaño en `.bss` ni en los topes; los números de XIP de esta release salen del ELF de CI
(`target.yml`) y están en `docs/FASE3_3_EDIT_2026-12-14.md`.

## v3.4.27 — la pista con keycap se lee una sola vez

`cv_free_hint` (`gfx.c`) y `head_hint_w` (`ui_draw.c`) abrían la misma pista —el tag al principio del texto o
después de su primera palabra, y esa palabra copiada a un buffer de 8— con ocho líneas cada una. Es
`hint_tag()`. Medido en el ELF de CI (target.yml): `ui (the rest)` **132 642 → 132 606 / 132 800 B**, 36 B
menos; `core + unattributed` 59 934 → 59 886, 48 B menos. `graph (the pages)` 116 284 y `usb + midi` 4 180
no se movieron, y ningún cap ni piso cambió.

## v3.4.26 — la celda de la batería en las tres páginas del menú, y la tarjeta STEP una sola vez

`ui (the rest)`: la tarjeta STEP del cursor se dibujaba dos veces, letra por letra —en la grilla de DRUM y en la
página STEP— con los mismos cinco llamados. Es ahora `draw_step_card()`. Medido en el ELF de CI (target.yml):
`ui (the rest)` **132 748 → 132 642 / 132 800 B**, 106 B menos y 158 libres. `graph (the pages)` 116 284 / 117 000
y `usb + midi` 4 180 / 4 204 no se movieron. Ese margen es el que queda para los agregados de UI en Edit y la
tipografía.

menú: la celda aparece en MENU, ABOUT y HYPERSPACE VIZ. En MENU va en 68, después del título y antes de la marca
de REC; en ABOUT y en VIZ va a la izquierda de la vuelta atrás. La barra no se mueve.

`draw_battery`: el marco se dibujaba borde por borde, cinco `cv_rect`, para dejar sin pintar las cuatro esquinas.
Ahora son dos: el cuerpo de 20 x 13 y su interior de 18 x 11. Los únicos píxeles que cambian son esas cuatro
esquinas, que llevan la tinta en vez del fondo de la barra (un bisel de 1 px). Medido en el ELF de CI:
`draw_battery` baja de **286 B a 240 B**, y `ui (the rest)` entra con la celda en las tres páginas:
**132 748 / 132 800 B** (+52), con `graph (the pages)` en 116 284 / 117 000.

## v3.4.25 — las pantallas 3/5 a 5/5 de HOME llegan al pie, y la celda de la batería entra en el menú

home 3/5 a 5/5: el cuerpo medía 124 renglones (el máximo del compositor) y la placa terminaba en 143: entre 144 y
203 quedaba una banda lisa que partía la pantalla. Ahora el cuerpo mide 184 y se dibuja en dos ventanas (124 + 60),
así que la placa llega al pie (203) y los campos se reparten: OVERVIEW arranca las pistas en 100 cada 22, MIXER
reparte sus cinco renglones en 45..133 con la banda del máster desde 149, y PERFORMANCE lleva el bloque del arpegio
a 68 px con las cuatro perillas en 188.

home 4/5 MIXER: la ranura de abajo de cada medidor caía en y+7, dentro de la banda de tinta de AF_S (y+3..y+11):
cada nombre de motor y cada cuenta tenían una línea sobre el pie. Queda la ranura de arriba.

home 5/5 PERFORMANCE: la placa del arpegio era un plano liso con las etiquetas en el peso tenue. Su cara es un
degradado fila por fila y las etiquetas y los valores van en la tinta de texto, sobre el tono de la fila que pisan.

home 2/5 VISUALS: los siete bloques de nivel de cada pista caían sobre la línea de identidad (tinta 48..56). Pasan
a 59..61, entre esa tinta y la regla del osciloscopio.

FX: el glifo dibujado a mano de DIST (una onda de 10 x 7 con la chispa en el pie) costaba 344 B en
`ui (the rest)` — 276 del glifo y 68 de los dos hooks — y con él el módulo no entraba. Se fue: DIST vuelve al
glifo de recorte del atlas (`function_signal_clip`), que dibuja la misma chispa por el camino de siempre.

FX: CHORUS, MASTER, M-WIDE y MASTER EQ 2/2 tenían tres bandas de color bajo el valor de cada perilla (filas 38,
41 y 44, sólo en esas cuatro pantallas). Eran `fx_ctl_meter`; ya no se dibujan. Quedan las nueve celdas y la tapa,
que leen el mismo `ratio`. El emblema de CHORUS baja una fila, como se pidió.

menú: la batería NO entra. Medido en el ELF de CI del commit anterior: con la celda fija en MENU (68), ABOUT (140)
y VIZ (172), `ui (the rest)` daba 133 220 B contra un cap de 132 800. El cap no se sube, así que la celda queda
fuera del menú; el título de ABOUT pierde "/ CREDITS" (la página ya lo dice) y `draw_rec_mark` deja de ser
noinline. Medido en el ELF de CI, `ui (the rest)`: 133 220 B en el commit con la batería y el glifo dibujado;
132 736 / 132 800 B sin ellos (484 B menos), y 132 696 B con la rueda de HOME de abajo (104 B libres). El cap
no se movió.

HOME, la rueda SELECT: su switch de seis casos tenía una tabla real de 24 B en el ELF, y lo caro eran los dos
cuerpos de VOL y PAN, que armaban el mismo mensaje letra por letra. Ahora comparten un cuerpo con el nombre, el
rango y el porcentaje elegidos por modo. Medido en el ELF de CI: `ui (the rest)` 132 736 → 132 696 B, 40 B menos.

Las galgas de la tarjeta grande y de la chica eran los mismos dos `cv_rrect` en dos filas: ahora son una función
`card_gauge(y, gw, fillw, col)`. Y con ese margen vuelve la celda al encabezado del MENU, en 68 (después del
título, lejos de REC). Medido en el ELF de CI: `ui (the rest)` **132 764 / 132 800 B** (+36), galgas idénticas y
la celda sólo en la página MENU. El cap no se movió.

Prueba `HOME > MIXER`, que llevaba dos releases en rojo: copiaba el paso de las filas del escritorio (12), que
es 22 desde que los medidores se corrieron de la fila de identidad, así que medía el hueco entre dos filas. El
paso y la fila de arranque son ahora dos números de `ui_homeviews.c` que la prueba lee, y mide la marca de
pico en la fila de T4.

## v3.4.24 — las tres banderas que medían 0 B, fuera de CFLAGS; y el bloque del arpegio legible

build: `-fmerge-all-constants`, `-fomit-frame-pointer` y `-fno-stack-protector` salen de `CFLAGS`. v3.4.18
las puso por si acaso y el ELF de ese commit midió las tres en **0 B**: la imagen quedó en 577 532 B con
6 774 libres y ningún módulo se movió. Una bandera que no cambia un byte es ruido en la lista: queda sólo
lo que tiene número detrás (`-Oz`, `-inline-threshold=1`, `-tail-dup-size=0` y las de secciones y
unwinding, todas medidas). El comentario sobre `CFLAGS` guarda el 0 B para que nadie las reponga como
ahorro. El binario de este commit es el mismo que el de v3.4.23.

home 5/5 PERFORMANCE: las cuatro etiquetas del bloque del arpegio (RATE, OCT, GATE, SWING) iban en el
peso tenue sobre la placa levantada, y en la unidad se leían como una mancha. Pasan al peso medio, el
mismo de los nombres de las cuatro perillas de abajo. Es un valor de tinta: no mueve una llamada ni un
byte de código.

la baseline de píxeles se rebasa con la lista de `host tests` del runner, que es la única que vale: el
host de escritorio dibuja 518 de 7 505 cuadros con otro tono. Son 96 cuadros los que se mueven (1,3 %,
ninguno perdido): los tres de HOME 3/5 y 5/5 por el cambio de tinta y el resto por los dígitos de la
versión que ABOUT y SPLASH imprimen.

tests: dos pruebas seguían mirando la pantalla de v3.4.1 y fallaban desde el layout de v3.4.23. La del
tick del MIXER leía la fila de T4 en 84 (45 + 3 x 13) y ahora el renglón mide 12, así que medía el hueco
entre dos filas: pasa a 81 (45 + 3 x 12). La del gate de margen escribe su baseline desde la imagen de
v3.3.45, y `budget.py` atribuye cada función al archivo que la define hoy: una definición mudada desde
entonces cae en `core + unattributed`, que mide 60 524 B contra el cap de hoy de 60 400, con el ELF
intacto. El cap de hoy no puede juzgar la imagen de otro release —es la misma deriva que el test ya
neutralizaba para la imagen de v3.4.0—, así que se neutraliza igual, con su nota y su número, y el gate
sigue probando lo suyo.

## v3.4.23 — las pantallas 3/5, 4/5 y 5/5 de HOME, y los sesenta renglones que nadie pintaba

home 3/5 OVERVIEW: la barra del máster y su porcentaje caían sobre el renglón de STATE y sobre la primera pista
(estaban en 84 y 82). Se van de esta pantalla: MIXER ya dibuja los mismos dos números en su banda, y el renglón que
ocupaban es el que las cinco pistas necesitaban. El bloque de arriba pasa a 12 px entre renglones (ENGINE 44, SOUND
56, TEMPO 68, STATE 78) y las pistas arrancan en 92, una cada 10, con la placa de la fila activa dentro de su propio
renglón de 11 en vez de 13.

home 4/5 MIXER: la placa de la fila que giran los encoders medía 13 y su pie caía sobre la última fila de las letras;
ahora mide 14 y empieza un renglón más arriba. Se van las hairline entre filas: estaban en y+11, que es la última fila
de los glifos de arriba, y cortaban por el pie cada nombre de motor y cada "0V". La regla de pán, la píldora de MUTE y
el fader se corren 8 px a la izquierda para que no se pisen, y la banda del máster empieza en 107 con sus tres
renglones dentro del cuerpo.

home 5/5 PERFORMANCE: TRANSPOSE se dibujaba en 210 y su valor se metía debajo de la tira de iconos, que empieza en 190;
la etiqueta pasa a 112 y el valor a 186. SCALE pasa a 118 y su valor a 164. El bloque del arpegio medía 42 y su pie
caía sobre los nombres de las cuatro perillas; ahora mide 40, sus cuatro renglones van uno cada 10 y las perillas
quedan en 132, dentro de los 143 del cuerpo. También se van sus hairline, por la misma razón que en el desk.

las sesenta filas que nadie pintaba: el cuerpo de estas tres pantallas mide 124 renglones (el máximo del compositor),
o sea que la placa termina en 143 y el pie empieza en 204. Entre 144 y 203 no dibujaba nada nadie, y en la unidad
quedaba ahí el visualizador de la pantalla 2, quieto y sin contestar ninguna tecla. Una ventana más, con el fondo de
la página, va encima de esos renglones.

Medido en el ELF de CI de este commit; los renders de PAPER y GREY salen del host (`build/ab/home/`). El gate de
píxeles del runner es el que manda y se rebasa con la lista de `host tests`, no con la de esta máquina.

## v3.4.21 — el marco de la batería sin las cuatro llamadas, y la celda del menú medida

ui: el marco de la batería se dibujaba pintando los 20 x 13 del cuerpo y borrando después sus cuatro esquinas.
Las esquinas no hay que borrarlas: basta con no pintarlas, porque el fondo de la barra ya está ahí, así que el
marco se dibuja borde por borde y el bisel no cuesta una sola llamada. Son cuatro `cv_rect` menos por cada vez
que la celda se dibuja (la barra la dibuja en todas las páginas que la llevan) y el nivel se decide con dos
comparaciones donde había tres. Los píxeles son los mismos: los seis frames de PAPER del encabezado salen byte
por byte iguales.

la celda en el menú, medida y todavía sin lugar. La rama `feat/menu-battery` pone la batería en la barra de MENU
(68), ABOUT (140) y HYPERSPACE VIZ (172), en el hueco que cada barra ya tenía, y con el marco viejo costaba
**46 B** sobre un módulo exacto en su tope: el ELF de CI dejó `ui (the rest)` en 132 846 de 132 800 B. Con el
marco nuevo bajó a 132 816: los 30 B que se recuperan no alcanzan. Se probó también, con número, si el resto
venía del compilador: el umbral de inline en 3 mide 0 B, en 6 desborda XIP por 1 038 B, y `-jump-table-density`
con `-min-jump-table-entries` costaba +76 B. Un intento más de mover la marca de REC y la celda a un solo punto
de dibujo y de cambiar la tabla del título por dos comparaciones subió el módulo a 132 834 y se revirtió. La
celda no entra hasta que haya 16 B más, y eso es lo siguiente que se busca.

## v3.4.18 — tres banderas de tamaño que el árbol nunca fijó

build: el ELF de AC791N lleva 703 objetos constantes dentro de `.text` (84 206 B) y 1 518 funciones.
`-Oz` ya une los literales de texto iguales, pero deja separados los agregados de igual contenido:
`xip_audit` nombra un par de tablas con los mismos 64 B y nombres distintos. `-fmerge-all-constants`
deja que el front end entregue una sola copia de cada constante de bytes iguales; son de sólo lectura y
ninguna se compara por dirección, así que no puede mover un valor.

Se fijan además `-fomit-frame-pointer` y `-fno-stack-protector`. El clang de pi32v2 no publica sus
valores por omisión para estas dos: si están puestas, cada función las paga en bytes, y en esta imagen
no hay depurador que las use. Si ya estaban apagadas, el binario sale igual y se ve en la medición.

presupuesto: medido en el ELF de CI de este commit, las tres dan **0 B**: la imagen queda en 577 532 B
con 6 774 B libres, exactamente el tamaño de v3.4.17, y ningún módulo se mueve. Es decir que las dos
banderas de omisión ya estaban apagadas y ningún agregado constante de este árbol tiene un gemelo de
bytes iguales. Se quedan escritas porque el binario lo declare, y consta el número para que nadie las
vuelva a probar como si fueran un ahorro.

tablas de salto: también medido, y también descartado. La imagen lleva 118 tablas `.GJTIL`/`.GJTIS` que
suman **127 838 B de 577 532** (veintiuna pasan de 2 KiB, mediana 458 B). Se probó
`-jump-table-density=40` con `-min-jump-table-entries=64` para que los `switch` dispersos y los chicos se
resuelvan con ramas: el ELF de CI de `0ea5f020` **creció** — `ui (the rest)` 132 800 → 132 876 (+76 B),
`graph (the pages)` 116 564 → 116 654 (+90) y `core + unattributed` 59 928 → 60 086 (+158). O sea que esas
tablas son la forma compacta de esos `switch` y la cadena de ramas cuesta más. Revertido en `d960c409`.

## v3.4.17 — un despacho de página para dos motores

graph: ADDITIVE y WHEEL elegían su página con el mismo cuerpo -- CHARACTER, TONE y la tercera -- y sus dos
ramas llamaban a tres funciones distintas con los mismos argumentos. `xip_audit` los medía como el mismo
flujo de instrucciones (62 B cada uno). Queda un solo `graph_page3()` que recibe las tres páginas, y el
despacho le pasa las de cada motor: `graph (the pages)` pasa de 116 610 a 116 564 B en el ELF del build de
CI de este commit. Ni un píxel cambia: el sweep dibuja lo mismo y el lint no encuentra nada.

ui: se intentó lo mismo con `apply_preset()` y `set_engine()`, dos envoltorios de una línea sobre
`apply_preset_to(TSEL, …)` y `set_engine_of(TSEL, …)`. Nombrar la función en los ocho sitios de llamada
**costó** 32 B: `ui (the rest)` pasó de 132 800 a 132 832 en el ELF de CI, porque el compilador ya emitía
los dos envoltorios como un salto compartido. Se midió, se descartó y los dos quedan como estaban.

## v3.4.16 — el reporte de fallo en una página, para que `core + unattributed` respire

crash: el reporte rojo tenía dos páginas. La segunda (BRANCH TRACE) dibujaba las cuatro ventanas ETM, PC/RETS,
PAGE/HOME, PSR/ICFG y los últimos cuatro breadcrumbs. Se fue. `core + unattributed` es el módulo con menos aire
(80 B bajo su cap) y esa pantalla era su función más cara; el reset queda en una sola página y una sola espera de
3,5 s antes de reiniciar. El post-mortem no se pierde: `crash` en la consola imprime la causa, el vector, la pila y
el anillo de eventos con los mismos nombres de `crash_info.h` (`con_crash`), y `tests/crash_trace_test.c` sigue
comprobando ese anillo y el decodificador en el host. Lo que la unidad deja de mostrar es la segunda foto, no el
dato. El margen del módulo se mide en el ELF que enlaza `target.yml`, no en este host.

## v3.4.15 — HOME 3/5 y 5/5 con la placa de la fila activa, y la escala de calor de la cámara

home: OVERVIEW y PERFORMANCE dibujan la fila activa como la dibujaba el MIXER: una placa elevada con el borde de
arriba iluminado, el pie en sombra y un riel de dos tonos a la izquierda. La placa es ahora una sola función,
`hv_plate()`, que usan las tres pantallas, así que no pueden separarse; en OVERVIEW marca la fila del track
seleccionado en el bloque STEPS, y en PERFORMANCE marca las cuatro filas del ARP, que son exactamente los cuatro
valores que giran los encoders de HOME. Los indicadores entran en la misma lengua: las barras de `hv_bar` llevan
el surco de dos filas que ya tenían los medidores del MIXER, una en sombra debajo y una iluminada arriba.

tema: la escala de calor vuelve a ser la de una cámara térmica en todas las pieles: violeta profundo, violeta,
rojo, naranja, oro y blanco. `heat_col()` sale de los cinco tokens de la paleta y usa una sola tabla para todas,
con una excepción: GREY y MONO bajan a una línea neutra del fondo al texto, sin tinte. En una piel clara la punta
caliente se mezcla hacia la tinta de la página, porque blanco sobre papel no se ve. La rampa llega a la cascada de
la bahía, a la cara redonda del knob, a la barra del gauge de cada tarjeta y a la cara y el aro del dial de HOME,
que preguntan por la posición del dial en vez de dos topes fijos.

barra: el icono de batería tiene cuatro estados y una sola forma de dibujarlos. `batt_state()` responde BAJA,
NORMAL, COMPLETA o CARGANDO (un host USB), y `batt_level()` sigue siendo el nivel, con sus tres umbrales
531 / 561 / 591 intactos. Cada estado es una forma distinta y no sólo un color, porque GREY y MONO no tienen color
con que diferenciarlos: baja es el marco en el acento sin celdas; normal, una o dos celdas de la rampa; completa,
las tres y la punta rellena con el extremo caliente; cargando, el relámpago en el oro de la rampa dentro del marco
en el acento. Lo dibuja una sola función, `draw_battery()`, y el estado entra en la firma de la barra.

crash: el reporte se ve en la unidad y sobrevive al reinicio, y el gradiente del cuerpo ya no se corta en ninguna
pantalla (las dos entradas de abajo lo detallan).

presupuesto: `ui (the rest)` queda en 132 762 B sobre su cap de 132 800, medido en el ELF del build de CI de este
commit. Se recuperaron 98 B sin tocar el cap ni un píxel: el knob redondo conserva su placa, la cuenta de celdas de
la batería usa una sola llamada a la rampa y `draw_battery` deja de ser `noinline` con un solo llamador.

## v3.4.13 — el diagnóstico de crash se ve en la unidad, y sobrevive al reinicio

crash: la página del reporte no podía dibujarse desde v3.4.5 (`crl()` sólo se llamaba a sí misma), así que en la
unidad las pantallas de error salían sin datos. Además, el reporte vivía siete segundos y se iba con el reset:
un fallo que reiniciaba otra vez no dejaba nada que leer. Ahora el registro de `.noinit` se vuelve a mostrar en
el arranque que sigue a un fallo o a un cuelgue del watchdog (dos páginas, cinco y cuatro segundos), sin
depender del puerto serie, y no se muestra tras un encendido normal ni tras un reset por pulsación larga.

crash: el reporte gana lo que faltaba para cotejarlo con un registro: `ID` único del incidente (arranque, PC y
tiempo en marcha), la región del PC (`XIP`, `RAM`, `?` fuera de las dos ventanas), `CAUSE HANG (WDT)` para un cuelgue en vez
de "NO CAUSE BITS", y `-` cuando el registro no tiene pila que mostrar. Nada inventado: lo que no se capturó
se dice.

tests: `crash_report_test.c` comprueba la región, que el id siga al PC y al tiempo en marcha, y que un registro
sin PC diga N/A. `no_self_call_test.py` sigue cubriendo el caso `crl`.

pantalla: el degradado del cuerpo ya no se corta. El panel dibujaba su rampa dentro de su lienzo (filas 78..199)
y el relleno de `draw_frame()` dejaba planos los tramos de arriba y de abajo: el degradado terminaba donde
terminaba el lienzo y el panel quedaba como un cuadro más chico que el área bajo él. Ahora el color de una fila
es el color de esa fila del cuerpo (`gfx.c ground_col`), y tanto `graph_ground_ramp()` como los rellenos de
`draw_frame()` lo piden del mismo sitio (`graph_heat()` deja su sombra de bisel encima, sin cambiar la rampa): una sola rampa de `Y_LABEL` a `Y_FOOT`, y el pie aterriza
en `T_BG` como ya hacía. `graph_ground_ramp()` empieza en la primera fila del lienzo (antes dejaba trece filas
planas bajo el bisel). Se comprueba en `ui_test` (`test_ground_one_ramp`: cada fila de los dos tramos que rellena
el marco lleva la rampa de esa fila, y el tramo de arriba y el de abajo no son el mismo color).

barra: el icono de batería tiene cuatro estados y una sola forma de dibujarlos. `batt_state()` responde BAJA,
NORMAL, COMPLETA o CARGANDO (un host USB), y `batt_level()` sigue siendo la pregunta del nivel, con sus tres
umbrales 531 / 561 / 591 intactos. Cada estado es una forma distinta, no sólo un color, porque GREY y MONO no
tienen color para diferenciarlos: baja es el marco en el acento y ninguna celda; normal son una o dos celdas de la
rampa térmica; completa son las tres celdas y la punta rellena con el extremo caliente de la rampa; cargando es el
relámpago en el oro de la rampa dentro del marco en el acento. En GREY y MONO las celdas se piden en la mitad alta
de la rampa neutra, donde se leen sobre negro. El estado entra en la firma de la barra, así que un cambio de estado
redibuja el encabezado una vez. Lo dibuja una sola función, `draw_battery()`, que usan todas las pantallas con la
barra de estado. Probado en host y en el barrido de render: 230 pantallas x 27 paletas, 0 lint, 0 desalineaciones,
0 tintes sobre su propio color y 0 píxeles de GREY/MONO fuera del gris; los cuatro estados vistos en AMBER,
THERMAL y MONO.

tema: la escala de calor vuelve a ser la de una cámara térmica en todas las pieles: violeta profundo, violeta,
rojo, naranja, oro y blanco. `heat_col()` sale de los cinco tokens de la paleta y usa una sola tabla para todas,
con una excepción: GREY y MONO bajan a una línea neutra del fondo al texto, sin tinte. En una piel clara la punta
caliente se mezcla hacia la tinta de la página, porque blanco sobre papel no se ve. La rampa llega a la cascada de
la bahía (las 28 bandas, su cresta y sus brasas, por `bg_col()`), a la cara redonda del knob, a la barra del gauge
de cada tarjeta (`gauge_col()`, antes T_THEME plano en toda piel que no fuera chamfer) y a la cara y el aro del
dial de HOME, que ahora preguntan por la posición del dial en vez de dos topes fijos. Barrido: 230 pantallas x 27
paletas, 0 avisos de lint, 0 desalineaciones, 0 tintes sobre su propio color y 0 píxeles de GREY/MONO fuera del
gris. Visto en AMBER, THERMAL y MONO, en HOME 1/5 y ARP 1/2.

memoria: `core + unattributed` quedaba a 8 B de su cap (60 392 / 60 400 B) por el reporte de crash. Se
recuperaron **102 B reales** dentro del módulo, sin mover el cap y sin cambiar nada de lo que se dibuja:
las dos salidas al bootloader desde el bucle (OCT-/OCT+ y el SysEx del host) son una sola
`uboot_from_loop()`; las cuatro puestas a cero del arranque, un `zero_range()`; las cuatro copias a RAM,
un `copy_ram()`; `splash_step()` tenía cuatro copias; y cada fila del reporte armaba su línea con dos
llamadas escritas a mano, ahora `af(etiqueta, valor, hexadecimal o decimal)`. Medido con el ELF del run
del commit `f76776c9` (AC791N, estático): 60 392 → **60 290 B**, 110 B libres; el XIP baja 580 268 →
580 236 B (5 492 libres) y `ui (the rest)` declara en `target.yml` los +174 B de la rampa del cuerpo, que
son de la entrada anterior. Los dos enteros y las cuatro copias ya los había fusionado el enlazador: ahí no
había nada que ganar, y así se reportó.

pantalla: el parpadeo celeste al cambiar de tema. Las pantallas 3/5, 4/5 y 5/5 dibujan su cuerpo de 240x176 en
tres ventanas de panel (el lienzo sólo tiene 240x124) y cada una sale por SPI en cuanto se dibuja: al cambiar de
piel se repintaban las tres, y entre la primera y la última el panel enseñaba media pantalla con la paleta nueva
y media con la anterior -- viniendo de una piel clara hacia Thermal, una banda celeste que cruza la pantalla. En
cada cambio de piel el cuerpo se rellena ahora en el fondo nuevo antes de las tres ventanas: los estados
intermedios son el fondo nuevo, no la paleta vieja. Cuesta una escritura por cambio de piel, no cambia ningún
dibujo y no apaga ninguna animación. Se comprueba en `ui_test` (`test_skin_clear`: el relleno es la primera
escritura del fotograma y cubre el cuerpo entero; un fotograma sin cambio de piel no lo paga).

## v3.4.12 — la pantalla de crash vuelve a dibujarse, y HOME 1/5 deja de tapar su gráfica

crash: `crl()` se llamaba a sí misma desde v3.4.5 (`crl(b, y);`), así que la página de crash nunca podía
dibujarse: en la unidad, cualquier fallo volvía a entrar hasta agotar la pila y el resultado se veía como un
reseteo normal, sin motivo en pantalla. Ahora dibuja la línea, y `tests/no_self_call_test.py` falla si vuelve a
aparecer una función cuyo cuerpo es sólo una llamada a sí misma (probado contra el main.c de v3.4.11: falla).

home: el chip de identidad de HOME 1/5 estaba en (14, 5), dentro del rect de la bahía (8, 2, 224, 61): tapaba
la parte alta de la cascada y su curva, y la gráfica se dibujaba a través de "BPM 124". Se quita de esa
pantalla: la cabecera ya lleva la pista y el tempo, y el pie el motor y el preset. La fila sigue en HOME 2/5,
que tiene su propia banda y ninguna gráfica debajo.

## v3.4.11 — HOME 1/5: el motor ya no se cruza con el BPM

home: en la fila de identidad de HOME 1/5, el nombre del motor estaba en una x fija y un nombre largo (DIGITAL, siete
letras) se cruzaba con el BPM. Ahora el motor empieza en el borde derecho de TRK y se recorta a 64 px, y el BPM se
queda alineado a la derecha: con los dieciseis motores del store no se corta ninguno y ninguno se cruza.

## v3.4.10 — HOME 1/5 y 2/5 con su identidad y la etapa 2 de FX (fase 3 visual)

home: HOME 1/5 y 2/5 dicen quien es la pantalla (el preset en AF_M y debajo TRK, motor y BPM en AF_S); DIST y BUSES dejan de tener una tarjeta `--` (LEVEL y el STEREO del chorus). La cola de REVERB y REVERB 2 ya estaba dibujada en `ui_tech.c` y se conserva: la copia que escribi en este corte se borro al ver que era la misma imagen. Y `tools/attr_core.py` lee los headers de `firmware/src` antes que los `.c`, asi que los 38 B de `drum_from_perc` y los 18 B de `trk_index` se atribuyen a `core.h` y no a `upreset.c` ni a `midi_control.c`

## v3.4.9 — fx: el control comun de DELAY, CHORUS, M-WIDE y MASTER (volumen, degradado e indicador de posicion)

fx: el control comun de DELAY, CHORUS, M-WIDE y MASTER (volumen, degradado e indicador de posicion)

## v3.4.8 — home: la fila activa de MIXER es una placa elevada (fase 3 visual, primer corte)

home: la fila activa de MIXER es una placa elevada (fase 3 visual, primer corte)

## v3.4.7 — Los dos avisos del compilador que quedaban: inicializadores de mas y `pa`/`pb` sin escribir.

**`PD` y `PE` inicializaban un elemento de mas.** `param_desc_t` tiene seis campos desde que el puntero de unidad
salio de la estructura (F_STCLK y F_CENTK lo reemplazaron), pero las dos macros de `params.c` seguian armando
siete valores, `{l, f, mn, mx, df, 0, 0}`. Eran 127 descriptores de `TP`, 75 de `GP` y los de cada motor, uno por
uno con el mismo aviso. Se corrigieron las dos macros y ningun inicializador cambio. El resultado se comprueba con
`clang -Wall -Wextra -fsyntax-only firmware/src/params.c`: **0 avisos**.

**`pa`/`pb` en `ui_graph.c`.** `graph_morph` declara las dos formas de PHASE y solo las escribe en esa rama, pero el
estado que guarda en `morph_last[]` las copia para todos los motores: la copia leia una variable local que nadie
habia escrito. Ponerlas en cero costaba 24 B de XIP (`graph (the pages)` +298 en el build `ac791n-f6bfced3`), asi
que se condiciona la copia al motor que las lee. `clang -Wall -Wextra -fsyntax-only firmware/src/ui_graph.c`:
**0 avisos**. No se desactivo ningun diagnostico.

**Margen por modulo.** Se midio el ELF de CI `ac791n-c7fa0ed0` con `tools/attr_core.py`: `core + unattributed`
60 002 de 60 400 (**+398**), tras los 366 B de la 3.4.5. Los modulos que quedan con poco aire y su cifra estan en
`docs/ETAPA1_XIP_2026-12-11.md`, con lo que se probo. Los caps, pisos y reservas no se tocaron.

## v3.4.6 — FX, etapa 2: el polvo de fondo vuelve a moverse en todas las paginas y DELAY dice lo que dibuja.

**El fallo que el propietario reporto.** Las particulas de fondo solo se movian al girar un knob, y no solo en DELAY.
`graph_signature()` metia el fotograma en la firma dentro de la rama de GR_FX, asi que cualquier otra pagina con
polvo (DLY, DLY 2, DLY 3, BUSES, y las de EDIT) lo dibujaba una vez y lo dejaba quieto hasta que un parametro
cambiara. El termino se movio fuera de la rama y ahora usa el mismo guardia que decide si `graph_drift()` dibuja
(`drift_on()`): una pagina sin polvo sigue repintando solo cuando algo cambia.

**DELAY: la sala y su lectura.** La sala de perspectiva pasa de 34 a 44 px de medio alto y llena la tarjeta (antes
dejaba los tercios de arriba y abajo vacios y el tren leia como una raya). Debajo, sobre el piso, una fila escrita:
`SYNC` o `FREE` (TIME es una division del reloj o un tiempo suelto, con el valor tal como lo nombra la tarjeta),
cuantas repeticiones deja FEEDBK, y `L/R` o `WIDE` cuando las dos vias estan abiertas. Todo sale de `song.g`, lo
mismo que corre `fx.c`. Antes/despues en `docs/etapa2_fx/dly_before.png` y `dly_after.png`.

**Lo que NO esta hecho, y por eso la etapa no se declara terminada.** La renovacion completa de REVERB, CHORUS,
M-WIDE y MASTER, y el repaso de DIST, AUTO PAN, SLICER y BUSES, siguen pendientes: esta entrega toca DELAY y el
fallo del polvo. El inventario y lo que falta estan en `docs/ETAPA2_FX_2026-12-11.md`.

## v3.4.5 — La pagina de crash dibuja sus lineas con una sola funcion: 366 B de XIP en `core + unattributed`.

**Por que.** El modulo mas ajustado del arbol tenia 32 B de aire y la linea de `R0..R7` de la pagina 2 pide unos 40.
Las catorce lineas de las dos paginas llamaban a `draw_text_line` con los mismos siete argumentos (0, 240, la
fuente, el ink y el fondo), y cada llamada volvia a materializar esas constantes. Ahora hay una sola `crl(b, y)`
con `noinline`: es la pagina de crash, se dibuja dos veces antes de reiniciar y su CPU no vale nada, pero el
cuerpo compartido es lo que compra los bytes.

**Medido en el ELF de CI** (`ac791n-5a3c0cfb`, `target build` verde): `core + unattributed` **60 368 -> 60 002 B**,
es decir **366 B** recuperados; el margen del modulo pasa de +32 a **+398 B**. XIP de la app 579 176 B (6 552
libres). `.data+.bss` 93 576 B (4 728 libres), POOL 311 200, LOWBUF 29 144 y NOINIT 15 696: ninguna otra ventana se
movio. Los caps de modulo y el gate de margen dan `ok`; la pagina se dibuja igual, linea por linea, con los mismos
argumentos.

**Fase 3.6, el candidato mas grande: no se aplica, y esta medido por que.** `undo_st` son 7 680 B (no 15 360):
`2 x project_store_t`. `song_keep` y `mut_anchor` (3 840 cada uno) estan en `.pool`, no en `.bss`, asi que una
union liberaria POOL y no la ventana RAM que esta corta. Y la prueba de no-solapamiento no se sostiene: `undo_st[0]`
vive desde el ultimo `undo_mark()` hasta el siguiente sin que PLAY ni MUTATE lo invaliden, y con MUTATE encendido
durante la reproduccion se puede recuperar una escena de FX (`ui_input.c:2353`), que marca el UNDO mientras el
ancla de mutacion sigue viva (`mutate_poll` la importa en el compas siguiente). `song_keep` falla igual: se escribe
al dar PLAY y el UNDO tomado antes sigue valido, porque `undo_do` vuelve a arrancar el transporte. Detalle en
`docs/FASE_3_6_MEMORIA_2026-12-11.md` (Anexo 2).

## v3.4.4 — MASTER BIQUAD EQ sin superposiciones, y 516 B de .bss menos.

**La pantalla del EQ.** El título empezaba en x 16 y la esquina redondeada del cuadro le cortaba la M; las
etiquetas de los extremos ("20" y "20k") tocaban el borde de 1 px del panel; y el chip con la lectura ("20 Hz
+11.8 dB") se dibujaba sobre la etiqueta "20k" y sobre las barras de energía. Ahora el título arranca en 20, las
dos etiquetas se corren una fila adentro y el chip sube a la fila 66 del cuadro: queda sobre el cuerpo, con aire
arriba de las barras y tres filas arriba de la escala.

**Dos ranuras de Huffman, no tres.** `hc_tab` guardaba una tabla de decodificación por fuente en tres ranuras
(1 548 B). La tercera sólo servía a la fuente que se usaba menos: se midió el barrido de host y pasa de 3..10 a
4..17 reconstrucciones por frame, menos de 0,2 % del presupuesto. Se devuelven 516 B de `.bss`.

**El margen, dicho.** La ventana RAM queda en 4 728 B libres, 632 B sobre su suelo. La reserva preventiva de
1 024 B sigue 392 B corta.

**Lo que no entro, y su numero.** Compartir las 21 filas de WT_GEN (750 B de .bss) se implemento y se midio:
el render salio identico (105387DD) y el .bss bajo 750 B, pero el ELF de CI crecio **560 B de XIP** y dejo dos
modulos por encima de su tope (`core + unattributed` 60 426 de 60 400, `usb + midi` 4 216 de 4 204), con
`engines` +114, `graph` +116 y `ui` +200. Se revirtio solo ese cambio.

## v3.4.2 — el subrayado del nombre de la pagina deja de tocar las letras.

FASE 3/6 bis: el subrayado del nombre de la pagina deja de tocar las letras.

**El reporte del propietario.** En HOME, abajo a la derecha, el nombre de la pagina ("HOME 1/5") lleva una linea
que lo subraya; en el panel de 240 x 240 esa linea tocaba los glifos. Estaba en la fila 31 del pie y la cara de
12 px llega hasta la 31.

**Dos filas mas abajo, y nada mas.** La linea pasa a la fila 33: quedan dos filas de separacion y sigue dentro del
pie (filas 0..33, H_FOOT 34). No se toca la tipografia, ni el color, ni el ancho de la linea, ni el texto.

**Version 3.4.2.** Cambia lo que se ve en el panel, asi que es una entrega de firmware (AGENTS.md 10).

## v3.4.1 — FASE 3/6: el ancho del master lee sus terminos una vez por bloque.

FASE 3/6: el ancho del master lee sus terminos una vez por bloque.

**Un multiply, un clamp y una tabla por muestra que eran de un bloque.** master_out leia song.g[G_MWIDTH] en cada muestra de los dos canales, lo clampeaba a 0..127, lo multiplicaba por 512 y buscaba la compensacion de potencia en MW_COMP. Tres valores que no pueden cambiar dentro de un bloque: la UI escribe song.g entre bloques, igual que el mg de la capa de FX. mw_prep() los calcula una vez y los dos caminos del master lo llaman.

**El sonido no cambia, y esta medido.** tests/mwide_hoist_test.c renderiza seis partes con seis presets, notas simultaneas, envios y distorsion, y barre G_MWIDTH por 64, 0, 127 y todos los valores, con cambios a mitad de bloque. Hash del arbol anterior: c71f874d. Con el cambio: c71f874d. Identico bit a bit; el test queda como regression con el hash fijo.

**Menu del dia siguiente.** El perfil de destino (tests/target_budget.py) sigue siendo la unica medida de coste por funcion; esta pasada entra por el gate de margen como cualquier otra.

## v3.4.0 — FASE 3, corte 1: profundidad real en las tarjetas de HOME, EDIT y FX.

FASE 3, corte 1: profundidad real en las tarjetas de HOME, EDIT y FX.

**Las tarjetas tienen cara.** El borde de cada tarjeta de mando era una linea clara arriba y a la izquierda y una oscura abajo: sobre el panel se leia plana, como una calcomania. Ahora la cara tiene dos filas (un labio claro y la siguiente mas tenue), el pie lleva una fila de sombra dentro de la propia tarjeta y la cara derecha baja un paso respecto de la superficie. La tarjeta se levanta del panel como las teclas del instrumento.

**No cuesta nada.** Cinco rects por tarjeta, sin buffer nuevo, sin estado nuevo y sin trabajo por pixel: entra por card_edge, por donde pasan las 173 pantallas, asi que HOME, EDIT y FX ganan lo mismo a la vez. Los temas LINE siguen planos: ahi no hay tarjeta a la que dar espesor.

**Version 3.4.0.** Abre la linea 3.4.x que el propietario autorizo; 3.5.x queda cerrada hasta que la pida.

## v3.3.45 — el contador de presets cuenta la biblioteca

Lo que cambia cuando usás el FM-1.

**El cuadro No. de Save/Presets dice 1..309 y el límite no se mueve.** Contaba la lista filtrada: con una categoría
(SELECT) o el filtro de favoritos, el total bajaba al tamaño de esa vista (1/19 en DRUM) y nunca decía los 309
sonidos que tiene la máquina. Ahora cuenta la lista completa, la misma que recorre PRESETS: 309 de fábrica más los
presets de usuario usados. La lista que se ve debajo sigue filtrándose; lo que se ve y cuántos existen son dos
preguntas distintas.

## v3.3.44 — C.LEN es un número, no una tabla

Lo que cambia cuando usás el FM-1.

**Nada visible.** La lista de C.LEN sigue diciendo OFF y 1..64, en el mismo orden y con los mismos valores.

**XIP liberada.** La lista de C.LEN eran 65 punteros —264 B— a 64 cadenas que deletrean su propio número. Ahora
`param_format` imprime el valor cuando un `F_ENUM` no tiene lista, así que la tabla y sus cadenas salen de la
imagen. `.text` pasa de 574 744 a 574 420 B: **324 B menos**, medidos en el ELF AC791N de CI. Ninguna otra
región cambia.

**Dos intentos medidos y descartados, en el mismo commit.** Un cuerpo de Hz compartido entre LFO y CHORUS:
`param_format` 726 → 728 B (+2). Los slots CHARACTER de un motor en un solo cuerpo: 342 → 336 B (−6), sin
efecto real. Los dos se revirtieron; no quedan en el árbol.

## v3.3.43 — la respuesta vacía, una vez

Lo que cambia cuando usás el FM-1.

**Nada visible.** Ningún texto, ningún rango, ningún valor guardado cambia. Las mismas pantallas dicen lo mismo
y los mismos proyectos abren igual.

**Margen recuperado en `core + unattributed`.** `page_desc` escribía el mismo par de instrucciones —el puntero
en cero y el retorno cero— en seis ramas distintas, y `track_desc` pedía la tabla de motores diez veces para
el mismo motor. Ahora la respuesta vacía está una sola vez y el motor se lee una sola vez. `page_desc` pasa de
1 218 a 1 156 B y `track_desc` de 272 a 246 B: el módulo queda en 60 294 de 60 400 B, con **106 B libres**
donde había 18. Medido en el ELF del build AC791N de CI; ningún otro módulo se movió.

## v3.3.42 — más aire en el guardado de proyectos

Lo que cambia cuando usás el FM-1.

**El mismo proyecto, con la mitad de código.** Los bloques opcionales del proyecto (`D` `S`, `D` `L`, `D` `X`)
tenían su propia copia del mismo par de pasos: saltarse el bloque si está en cero y copiarlo entero si no. Ahora
hay una sola copia para escribir y otra para leer. El archivo no cambia: mismo par, mismo orden, mismos bytes, y
un proyecto viejo sigue abriendo igual.

**Margen recuperado.** El módulo `storage + ota` estaba exactamente en su tope: 19 600 de 19 600 B. Con este
cambio queda en 19 498 B, es decir **102 B libres**, medidos en el ELF de CI. Ningún otro módulo cambió.

## v3.3.41 — el reporte de fallo dice qué versión lo dibujó

Lo que cambia cuando usás el FM-1.

**La pantalla roja se identifica.** El título de la primera página pasó de `GAMMAWAVE CRASH` a
`CRASH v3.3.41`: la versión ya viajaba en el binario (el arranque la imprime), así que nombrarla en el reporte
no agrega texto. Hacía falta: el fallo del 2026-12-10 no se pudo resolver contra ningún ELF porque no había forma
de saber, desde la foto, qué firmware estaba instalado.

**Los tests de pantalla siguen iguales.** El barrido de píxeles compila con una versión fija desde v3.3.40, así
que subir la versión ya no mueve un solo frame.

## v3.3.40 — temas más oscuros, arranque sin golpe y letras con volumen

Lo que cambia cuando usás el FM-1.

**Temas.** Los fondos oscuros son más oscuros y las tarjetas se despegan de ellos: se lee mejor de noche y con
poca luz. Entra **ECLIPSE** y salen SAKURA y PLASMA; tus presets y proyectos siguen abriendo igual, porque los
nombres viejos se siguen leyendo. Quedan 22 paletas.

**El arranque, sin el golpe de sonido.** Al encender ya no suena un salto de volumen: el convertidor espera el
tiempo que le toca. Comprobado en la simulación; falta escucharlo en un altavoz.

**La tipografía con volumen.** Las letras grandes y medianas tienen relieve: una sombra abajo a la derecha y, en
las más grandes, una línea de luz arriba. Las letras chicas quedan planas. El nombre de la página, en el pie,
lleva una regla encendida, y la tarjeta cuyo knob estás girando enciende su filo de arriba mientras el valor se
mueve.

**El splash.** La palabra QUANTUM se enciende de izquierda a derecha, del color del tema al blanco, y sus letras
tienen cuerpo: cara iluminada y costado con sombra.

**La pantalla responde más pareja.** Los colores de los visualizadores se arman una vez por cambio de paleta y no
en cada cuadro, así que el dibujo no se repite en vano.

**Grabar un acorde ya no rompe el TIE.** Si sostenías un acorde y soltabas una tecla, el acorde se desarmaba solo.
Ahora el acorde se cierra cuando soltás el grupo entero.

**Detener la grabación con una tecla apretada ya no deja la siguiente grabación trabada.** Si soltabas esa tecla
después de STOP, la nota siguiente se quedaba sin cerrar su grupo. Ahora el STOP deja todo cerrado y la grabación
que empieza después se comporta igual que una limpia.

**Los macros quedan a mano.** Mantené LFO y sus tarjetas quedan puestas; un solo toque de LFO las cierra y te
devuelve la página de LFO, sin necesidad de un segundo toque.

**El ajuste de COLOR del menú aplica el tema al instante.** El color que ves es el que queda guardado.

**El borde de las tarjetas se une al fondo, sin el escalón.** El degradado de cada tarjeta llegaba a su color más
fuerte en la última fila y justo debajo estaba el fondo del tema: en los temas negros eso se veía como un salto.
Ahora el último tramo del degradado se disuelve en el fondo. Medido en píxeles: el pie de la tarjeta pasa de
RGB(106, 56, 49) a RGB(32, 16, 16) sobre negro en THERMAL. No lo vi en el panel físico.

**La pantalla de error dice más.** Además de la causa, la traza y la pila, ahora muestra si la pila se salió de su
tamaño y los cuatro primeros registros del instante del fallo, que es donde aparece la dirección que rompió algo.
El registro del fallo no ocupa ni un byte más de RAM sin inicializar: hay una ventana que está justo en su límite.

Los detalles técnicos y las medidas de este release, con sus números, están en
`docs/NOTAS_TECNICAS_v3.3.40.md` y en `docs/FASE6_ESTABILIDAD_2026-12-10.md`.

## v3.3.39 — el mapa de memoria con una sola verdad, y el build que vuelve a entrar

Esta entrega junta los 117 commits que quedaron sin publicar desde v3.3.38 (las páginas FX y DELAY, la
capa sobre página, las etapas de XIP y de datos, los filtros 6/8 y las mediciones locales, cada una con su
documento en `docs/`: `ETAPA1_XIP_CPU_2026-12-07.md`, `ETAPA_XIP_4_2026-12-08.md`, `XIP_DATOS_2026-12-08.md`,
`XIP_RECUPERACION_2026-12-08.md`, `XIP_DECISION_2026-12-08.md`, `XIP_FUENTES_ENTROPIA_2026-12-08.md`,
`CAPA_SOBRE_PAGINA_2026-12-08.md`, `FILTER_6_8_2026-12-08.md`, `UI_BOTONES_2026-12-08.md`,
`UI_EVOLUCION_2026-12-08.md`) y lo que faltaba para que volviera a linkear y a publicarse.

**El `reach` del código de RAM, que era el único rojo.** La comprobación mide `_rt_start + 0x400000 − _ecode`:
cuánto código nuevo puede crecer todavía la XIP antes de que el código de RAM (los 3 940 B calientes del
audio) deje de poder llamarlo. Estaba en **7 932 B** de los 8 192 que exige el loader. Lo que pagó, medido
corte por corte en el ELF AC791N:

- `cv_gauge()` (6 barras «pozo+relleno»): reach 7 932 → **8 020** (+88).
- `cv_pill()` (la pastilla y la palabra que lleva dentro, una sola llamada): 6 sitios → **8 116** (+88),
  y 4 sitios más → **8 156** (+40). Dos sitios no se pueden plegar y lo dicen en el código: SCALE dibuja su
  escala de 2 px ENTRE la celda y su nota (plegarlo la tapaba: 150 frames distintos) y la palabra de reloj de
  GLOBAL se apoya en la página, no en la pastilla (60 frames distintos).
- `cv_row()` (etiqueta + valor, 6 sitios): **+4 B** en vez de ahorrar: diez argumentos cuestan más que la
  llamada que evitan. **Revertido con el número** (`7b3b6dd8`).
- Los 48 B que quedaban de ventana en `RAMTEXT`, que el propio `app.ld` documentaba: **8 156 + 48 = 8 204 ✓**.

**Lo que se midió y no paga**, para que nadie lo repita sin números: `-inline-threshold=10` desborda la XIP
por **3 130 B** y `0` da exactamente lo mismo que `1` (imagen 579 360, código 471 024, reach 8 028): nada se
estaba inlineando y el inliner es el precio, no el ahorro. `cv_row()` con diez argumentos: +4 B. El idioma que
paga es **una llamada menos con muchos menos argumentos**, ~15 B por sitio; quitar una división paga 0,6 B.

**Una cifra que medía mal.** `tools/resource_map.py` leía `STOCK_APP_SIZE` de `web/fm1pkg.js` y lo imprimía como
«an app slot of 583 612 B». Ese número es el `app.bin` del firmware de fábrica V1.5 —una lectura del archivo del
vendedor—, no el slot de este firmware, que es `0x8EA72` = **584 306 B**. Cada cifra de XIP libre que publicaba
estaba **694 B corta** y su suelo de 2 048 B se comprobaba contra el presupuesto equivocado (el de publicación
es 2 560 B). Los cinco números del mapa (área 585 728, slot 584 306, región escrita 585 696, stock 583 612,
paquete) están ahora explicados en `docs/RELEASE_POLICY.md`, escritos una sola vez en `tools/memmap.py`, y
`tests/memmap_test.py` (27 comprobaciones, en la suite host) falla si `app.ld`, el empaquetador, `budget.py`,
`resource_map.py`, un suelo o el pin del vendedor se separan.

Medido en el ELF AC791N de este commit (`measure.yml`, run 48222609222, **verde**): imagen **579 232 B** de un
slot de 584 306 (**5 074 B de XIP libres**, suelo 2 560), código XIP 470 896 + constantes 105 652, código de RAM
3 940 B de 5 988 y **reach 8 204 B**. RAM `.data+.bss` 93 512 de 98 304 (4 792 libres, suelo 4 096), POOL con
9 312 B de sobra (suelo 8 192), LOWBUF 29 144 de 32 768 (3 624 libres, suelo 1 024), NOINIT lleno por diseño.
Host: **7 377 frames idénticos** al baseline en los tres cortes de dibujo, 0 hallazgos del lint de alineación
en 4 426 321 medidas, y la suite completa en verde.

**Sigue sin alcanzar los objetivos de expansión**, y se dice con la aritmética: XIP libre 5 074 B (objetivo
8 192), RAM 4 792 (8 192), POOL 9 312 (16 384), LOWBUF 3 624 (2 048 ✓), reach 8 204 (objetivo 12 288). El
`reach` está ahora **en su piso exacto**: `RAMTEXT` no tiene un byte más que dar sin bajar la reserva de 2 048 B
del código de RAM, así que el próximo byte de código es el que decide. Lo pendiente por región, con el pago
medido de cada idioma, está en `docs/RELEASE_POLICY.md`.

## v3.3.38 — las tres páginas DELAY y una sección FX que dice lo que hace

Las pantallas se miraron renderizadas antes de tocar nada, y lo que se arregló es lo que se veía:

- **El delay ya no vibra en silencio.** El emblema de la esquina se encendía con el valor de MIX, así que con el
  bus en reposo su túnel respiraba con el contador de frames para siempre. El calor ahora es el repetidor en vuelo
  o el retorno real del bus: con el delay callado la página tiene **0 px de movimiento** (`--dlyanim`, que en
  `main` fallaba con 4 px).
- **El suelo de la sala cierra en el punto de fuga** (era un rayón que terminaba en el aire) y cada bola tiene
  sombra y brillo: profundidad de objeto, no de punto.
- **DLY 3/3**: los carriles se rotulan **L** y **R** y una hairline une cada repetidor con el anterior, así que
  PING-PONG se lee como el zig-zag que es. Las dos tarjetas **"--"** que quedaban son ahora **TIME** y **FEEDBK**.
- **STEREO M/S**: sus tres tarjetas vacías son los tres valores del EQ maestro (FREQ, GAIN, Q), los mismos ids de
  la página 1/2.
- **MASTER**: la tarjeta PUNCH lleva su línea de unidad punteada y no se ve vacía con PUNCH bajo.

Medido en el ELF AC791N de este commit: imagen **581 692 B** (v3.3.37: 581 660) y **2 614 B de XIP libres**,
54 B sobre el piso de publicación. El dibujo nuevo sumó 352 B y tres reestructuraciones devolvieron 320 B de
esos bytes (costillas en la posición de las bolas en vez de un segundo cálculo de perspectiva, roles de la
paleta en vez de tres mezclas por bola, los puntos de PUNCH dentro del bucle que ya existe). RAM, POOL, LOWBUF y
NOINIT no se movieron. Detalle y pendientes en `docs/MINI_FASE_FX_DELAY_2026-12-07.md`.

## v3.3.37 — etapa 1: los dos estantes del EQ eran la misma función, y la auditoría de XIP con números

`qg_biquad_set_lowshelf` y `qg_biquad_set_highshelf` eran el mismo cuerpo escrito dos veces: los mismos
coeficientes con el signo del término cruzado cambiado. Ahora hay un `qg_biquad_set_shelf(eq, freq, gain, sigma)`
con `sigma` +1 para el grave y -1 para el agudo. El signo se aplica **después** del desplazamiento (`(-x) >> 26`
no es `-(x >> 26)`), así que los coeficientes salen bit a bit los mismos que antes: lo confirman `eq_sweep_test`,
`eq_response_test`, `eq_dc_test` y `eq_state_test`, que miden la respuesta de los filtros, no el código.
`fx_dly_flush` (muerto: solo se declaraba, nadie lo llamaba) se fue.

Lo que se midió y **no** dio ahorro, para que nadie lo vuelva a intentar sin números: `--icf=all` en el `ld`
de JieLi (el linker responde `unrecognized option`, no existe el plegado de código idéntico); recomprimir el
blob de tablas LZ4 con `compress_opt(chain=1024)` (0 B sobre las diez tablas, 28 658 B, ya incompresibles);
`-flto` (+7 144 B, medido en la etapa 7). Medido en el ELF AC791N de este commit: imagen **581 660 B** (v3.3.36: 582 060), XIP `.text` **576 868 B**
(577 268) y **2 646 B de XIP libres** (2 246): **−400 B de imagen, +400 B de XIP libre**, con `xip_gate` y
`resource_map` en verde. RAM, POOL, LOWBUF y NOINIT no se movieron. El resto de la auditoría, con lo que se
midió y no ganó, está en `docs/ETAPA1_XIP_CPU_2026-12-07.md`.

## v3.3.36 — el mismo cambio con el mapa de XIP en verde

El paquete de 3.3.35 se construyó desde 16a844c5, cuyo build medía **582 348 B** en el ELF AC791N: 1 958 B de XIP
libres, 90 por debajo del piso de 2 048. Dos anillos de la portada se dibujaban antes del cuerpo del planeta y
quedaban tapados por él (32 segmentos más un halo de ocho puntos, con comentarios `//`, los únicos del archivo):
se fueron. Medido en el ELF de este commit: imagen **582 060 B**, XIP libres **2 246**, `resource_map: ok -- every
window (XIP, RAM, POOL, LOBUF, NOINIT) above its floor`. La portada se ve igual.

Vale todo lo de 3.3.35, que se publicó antes de esta medición:

## v3.3.35 — la tira de pasos sigue la canción, y la portada tiene tipografía

Cambio de firmware; sube la versión porque la tira del pie y la portada cambian.

- **La tira de pasos del pie ya no se queda en los primeros dieciséis.** Dibujaba
  `seq_steps[ui.bank*16 .. +16]`, y `ui.bank` es la página del cursor de SEQ: sólo se mueve cuando se mueve el
  cursor. Con LEN en 32 o 64, mientras la canción corría, el pie seguía enseñando 0..15 y los pasos a los que la
  canción ya había pasado no aparecían nunca. Ahora `foot_bank()` devuelve la página que está **sonando** si la
  canción corre, y la del cursor si no; el hash del pie incluye esa página, así que cambia cuando cambia.
- **Y dice cuántas páginas hay.** Con más de una, el pie pone una pila de pips en los 12 px que las barras dejan a
  la izquierda: uno por página, el de la que se ve encendido con su filo iluminado.
- **Barras con volumen.** Cada paso encendido es un bloque de tres bandas (cresta, cuerpo, pie en su propia
  sombra) en todas las paletas, no sólo con el bisel de GAMMAWAVE; el acento conserva su color.
- **Portada: las letras.** La versión pasaba en la fuente pequeña y en gris, más apagada que la línea de abajo.
  Ahora va en la fuente media, en blanco, es lo único encendido del bloque; debajo una regla que va del gris de
  línea al acento, y la firma `QUANTUM GAMMAWAVE // QG-1` en gris debajo. Las letras del nombre ya no cambian de
  color a mitad de palabra: GAMMAWAVE hace un degradado continuo del tema al acento, letra a letra.

## v3.3.34 — WHEEL quieto y con las etiquetas en su sitio, NOISE y VOICE con cuerpo

Cambio de firmware; sube la versión porque la cara de WHEEL, NOISE y VOICE cambia y el mapa de XIP se mueve.

- **WHEEL > BARS (1/7): las barras ya no se mueven solas.** Se animaban porque pedían el estado del rotor:
  `drw_motion()` aplica la amplitud **viva** del Leslie (`drw_t[].am`, que barre mientras giran los altavoces), así
  que la página respiraba aunque nadie tocara una perilla y tapaba lo único que esa página tiene que mostrar, el
  registro. Ahora las nueve barras leen la ganancia del propio registro (`drw_level`, el dígito 0..8) y se quedan
  quietas hasta que un knob las cambie. La onda del registro tampoco camina: se dibuja con fase 0, no con
  `fm1_ms`. Y `graph_signature()` ya no mete `drw_t[].rph` en el hash: era lo que forzaba un redibujo completo
  por frame (el parpadeo). Las perillas del motor ya estaban en el hash de `t->p[]`.
- **WHEEL > TONE (2/7): los rotores no pisan sus etiquetas y se distinguen.** Cada disco medía 13 px con centro en
  x 207 (194..220) y su etiqueta estaba en x 186: el texto y el aro compartían columnas. Ahora cada rotor va en
  (206, 30) y (206, 80) con r 11, las etiquetas `HI`/`LO` se corren a x 170 y los dos mecanismos se leen distintos
  de un vistazo: HI dibuja **ocho** radios sobre un aro de doce puntos, LO **tres** sobre el mismo aro. Y no giran
  solos: la fase es fija por rotor, no `drw_t[].rph`.
- **WHEEL > CHAR (3/7): el indicador ROTOR+ salió de encima de las notas y el aro del panel.** Estaba como aro de
  16 puntos en (40, 88) con la etiqueta en y 80, que es exactamente la fila donde se imprimen los pies de las
  barras: "ROTOR+ 3x" se escribía sobre "16 5.3 8 4 2.7 2 1.6 1.3 1". Ahora es una fila de cuatro pips bajo la
  barra de P.DCY, uno por múltiplo, encendidos hasta el que el knob elige, y el aro (que además se salía del panel
  de 100 px por abajo) ya no se dibuja.
- **NOISE (MOVE 2/7): las tres bandas tienen cuerpo.** Eran rectángulos planos sobre tres reglas. Ahora el panel
  tiene su suelo en rampa, cada impulso de DENSE es un bloque con cara superior iluminada y canto en sombra, la
  fila de COLR también, y la respuesta del SVF lleva su faldón hasta el piso con una corona en la esquina cuando
  PEAK sube. Todos los números son los de `eng_noise.c`: DENSE los impulsos, COLR la inclinación, FREQ la rodilla,
  PEAK la altura del pico, Q el ancho.
- **VOICE (VOWL 1/7): los tres resonadores son torres.** Eran tres columnas planas sobre nada. Ahora se apoyan en
  el piso del panel, cada una con halo, cara iluminada y lado en sombra, unidas por la envolvente de los tres
  picos (la silueta de la voz), con la altura de BUZZ y el ancho de Q tal como los calcula `formant_show()`.
- **XIP**: el primer build de esta versión pasaba el piso por 18 B de menos (imagen 582 452 B, XIP libres 1 854 <
  2 048). El rediseño de WTABLE se descartó entero (no se había visto en un frame y es el que menos aporta) y se
  recortaron las caras laterales de NOISE y el relleno bajo la envolvente de VOICE. Medido en el ELF AC791N: ver
  `docs/FASE2_WHEEL_NOISE_VOICE_2026-12-07.md`.
- **Pendiente declarado, no hecho**: las páginas EDIT de WTABLE y ADDTV y el icono de VOICES no se tocaron en esta
  versión; siguen como en 3.3.33. Se declara aquí para que no se confunda con lo entregado.

## v3.3.33 — XIP con lo que ya no se dibujaba, y más profundidad en ANALOG y LOFI

Cambio de firmware; sube la versión porque la cara de varias páginas cambia y el mapa de XIP se mueve.

- **XIP: 1 114 B recuperados**. `graph_scale` (el dibujo del círculo de escalas) quedó huérfano cuando SCALE pasó
  a `graph_scl_scale`: seguía en `GR_TAB` sin que ninguna página pidiera `GR_SCALE`, así que `--gc-sections` no
  podía tirarlo. Se borró la función y su entrada de la tabla. Medido en el ELF AC791N: `graph_scale` era
  **0x45a = 1 114 B**. No cambia un píxel de ninguna pantalla: la ruta no era alcanzable.
- **ANALOG > OSC (1/10)**: la traza flotaba en el vacío. Ahora la onda se apoya en el piso del panel
  (`ux_ground_ramp`, un rampa de ocho bandas por frame), con horizonte, borde iluminado, el canto en sombra y
  osc 2 un paso atrás. Las cuatro perillas mueven algo: WAVE la forma, DETUNE cuánto camina osc 2 y cuánto se
  separan, MIX la amplitud a la que se suman, NOISE los granos del origen sobre la superficie.
- **ANALOG > FLT (2/10)**: la curva es un **cuerpo** y no un trazo: el área debajo se rellena con la tinta de la
  página (un relleno por columna), encima queda la cresta iluminada, RES levanta una brecha vertical en la
  esquina y DRIVE deja ver el techo donde el pico se aplana. La regla de INT del pie se queda.
- **ANALOG > SYNC (8/10)**: una rejilla de fase de ocho tramos sobre el ciclo maestro, la traza esclava con su
  sombra, y SUB ahora también **cuerpo**: el nivel se ve como volumen y no sólo como número.
- **LEVELS**: las barras más altas llegaban justo a la fila del título y se comían las palabras. Los bloques
  paran 18 px abajo, cada uno tiene su valor en el piso y una cara iluminada, así que etiqueta, valor y barra
  tienen su propia columna.
- **LOFI > CHIP (1/8)**: la barra de ancho de pulso y la escalera del conversor compartían fila y se cruzaban.
  Cada una tiene su banda (pulso 50..55, escalera 56..66 de pie en su propio piso).
- **20 kHz (investigado, no implementado)**: `CUTOFF_HZ` y `SVF_G` recorren 30 Hz..16 kHz. Llevar el techo a
  20 kHz **no es una edición de tabla**: la ley es logarítmica sobre todo el rango, así que cambia el corte de
  **todos** los presets a igual perilla, y a 44.1 kHz el bilineal queda en `tan(pi·20000/44100) = 6.92`, donde el
  SVF ya no filtra sino que satura la banda. Se deja documentado con el número medido.

## v3.3.32 — INT vuelve a mover la página ANALOG > FLT

Cambio de firmware; sube la versión porque la cara de una página cambia.

- **Qué se veía**: en `ANALOG > FLT` la perilla INT (el intervalo del oscilador 2, en semitonos, `P_E7`) cambiaba su
  número en la tarjeta y **ni un píxel del panel**. El gráfico dibuja CUT, RES y DRIVE, y después del recorte del
  panel nada del estado de INT llegaba al dibujo.
- **Qué se hizo**: una **regla de intervalo** al pie del panel. Una línea recta sobre el 0 del oscilador 2 y un
  tick de acento donde INT lo pone: a `+7 st` cae a la derecha del centro, a `-24 st` en el extremo izquierdo. Son
  **dos líneas** y nada más: ni una curva más cara por píxel, ni un segundo lazo de 217 segmentos. La traza del
  filtro no se toca.
- **Un detalle que se pagó solo**: la vuelta dibujaba `mid - y * amp / 32767` dos veces por píxel; ahora una, en
  una variable. La página dibuja lo mismo y cuesta menos. Con eso el mapa quedó en 2 046 B libres de XIP contra un
  piso de 2 048 —**dos bytes corto**— y el `clamp()` de INT se fue: el descriptor del parámetro ya lo acota a
  -24..24 y el motor lo lee igual de crudo (`eng_analog.c`), así que era un clamp de un valor ya acotado.
- **Verificación**: barrido HOST completo, 6 389 frames, 0 hallazgos del lint y 0 desalineaciones; cambian sólo
  `edit_analog2` (22 paletas) y `about`/`about_rec`/`splash` por la versión. `edit_analog2` (INT `+7 st`) es la
  pantalla que lo prueba.
- **Costo en el ELF de CI** (run 47858577406, artefacto `ac791n-c5371fa6`): `graph_analog_flt` pasa de **206 B a
  250 B** de `.text` (`llvm-nm -S`, `0xCE` → `0xFA`), **+44 B**. El mapa queda `resource_map: ok` — XIP
  582 244 de 584 306 (**2 062 libres**, piso 2 048), RAM 4 792 libres, POOL 9 312, LOWBUF 1 172, calls reach
  8 748 B.
- **Clase de la medición**: HOST x86 (`ui_render`) para la cara; build AC791N de CI para la memoria.

## v3.3.31 — la página ARP, dentro del piso de XIP

Cambio de firmware; sube la versión porque el paquete de v3.3.30 dejó el mapa de recursos por debajo de un piso.

- **Qué pasó**: el paquete de v3.3.30 se publicó del commit `1b2b9414` y su build de CI midió **1 858 B libres de
  XIP contra un piso de 2 048**. La página ARP nueva costaba 240 B más de código que el teclado que reemplazó: el
  job que empaqueta no corre ese chequeo y el que lo corre estaba en rojo por un error de compilación, así que el
  número que decide la publicación no se miró antes de taggear. Esta versión es la misma página, más chica.
- **Qué se hizo, sin cambiar lo que se ve**: el nombre, la raíz, el bajo, la inversión y la cantidad de notas se
  dibujan por un solo camino —el acorde sin nombre usa el mismo código con un guion— en vez de dos ramas
  paralelas; la inversión sale de una tabla de cuatro palabras en vez de formatear un número y pegarle "st"; y
  GATE, SWING y PROB se imprimen desde un lazo sobre dos tablas en vez de tres bloques copiados.
- **Verificación**: barrido HOST completo, 6 389 frames, **idénticos al baseline de v3.3.30** (la compactación no
  movió un píxel); 0 hallazgos del lint, 0 desalineaciones.
- **Medición del build AC791N de CI** (run 47835598420, sobre este árbol): `resource_map: ok -- every window above
  its floor` — **XIP 582 212 de 584 306 B, 2 094 libres** (piso 2 048; la compactación recuperó 236 B), RAM
  93 512 de 98 304 (4 792 libres), POOL 9 312 libres, LOWBUF 1 172, RAM code 3 940 de 7 188 y **calls reach
  8 792 B**. El margen de XIP queda en 46 B sobre el piso: es lo que hay, y la próxima página tiene que pagar su
  propio código.
- **Clase de la medición**: HOST x86 (`ui_render`) para la cara; build AC791N de CI para la memoria.

## v3.3.30 — la página ARP con la entrada y la salida separadas, y el paquete de v3.3.29 rehecho

Cambio de firmware; sube la versión porque la cara de ARP cambia y porque el paquete de v3.3.29 se construyó de
un árbol anterior a sus dos correcciones.

- **Qué se veía en ARP**: un teclado que se encendía con las teclas apretadas, la ruta de notas del arpegiador y
  los tres medidores. Nada decía **qué acorde** era: ni su nombre, ni su raíz, ni qué nota estaba en el bajo, ni
  cuántas notas lo formaban, y la ruta mezclaba lo que el arp construye con lo que el arp está sonando. La nota
  que sonaba sólo se podía deducir de la fórmula del modo; y en los modos que eligen sobre la marcha no se podía.
- **Qué se hizo**: dos bloques, y cada uno contesta una sola pregunta:
  - **IN** — el acorde que toca el usuario. El nombre sale de las clases de altura de `held[]`/`nheld` contra una
    tabla de máscaras exactas (mayor, menor, dim, aug, sus2, sus4, 7, maj7, m7, dim7, m7b5, 6, m6): un acorde que
    la tabla no conoce **no se nombra** en vez de adivinarse. Con raíz, `BASS` (la nota más grave, con octava),
    `INV` (el grado del bajo en la pila del acorde: `ROOT`, `1st`, `2nd`) y la cantidad de notas; un acorde
    invertido se escribe con barra, `C/E`.
  - **OUT** — lo que el arpegiador está sonando de verdad: `arp_note` y las tres voces de `arp_ch[]`. `NEXT` sólo
    aparece cuando el próximo paso es determinable antes de que suene (`arp_step_index()` o `arp_walk`); en RND
    —que tira la moneda en el paso—, en CHORD —que suena la lista entera— y en TRANS se calla en vez de inventar.
  - **Playhead** — la ficha encendida es la del sonido actual, buscada por su nota en la lista, no la que dice la
    fórmula: `arp_true_cur()` devuelve el mismo sitio cuando los dos coinciden y el de la nota cuando no. La barra
    de reloj bajo las fichas sigue saliendo de `arp_pos`/`arp_off`, con el tick de GATE y el swing incluidos.
- **Lo que no cambió**: OCT, GATE, SWING y PROB siguen en la página (los tres números, ahora en una fila, y OCT
  en su perilla del encabezado), la lista de notas y las fórmulas de los modos son las mismas, y no hay una sola
  rama nueva de entrada: la página lee el estado que el secuenciador ya lleva (`held`, `arp_note`, `arp_ch[]`,
  `arp_walk`, `arp_idx`, `arp_pos`, `arp_off`).
- **Por qué el paquete se rehace**: el que v3.3.29 publicó lo construyó CI del commit `5d0e717e`, y después de
  él el mismo cambio recibió dos correcciones medidas en CI: `RAMTEXT` +512 B con el banco de usuario FM6 de
  vuelta en `.bss` (la llamada RAM→XIP estaba en 7 872 B) y los cinco cuerpos del teclado FX reescritos como
  tabla de dos tonos (el mapa de recursos había medido 1 842 B libres de XIP contra un piso de 2 048). El árbol
  final es `e3045910`, y su build de CI mide **8 660 B** de alcance RAM→XIP, **XIP 577 416 B**, RAM **93 512 B** de 98 304, pool con
  **9 312 B** libres y `resource_map: ok — every window above its floor`. Un paquete con la versión vieja y otro
  binario no es la entrega; esta es la versión que lo nombra.
- **Lo que se ve en el teclado FX**: idéntico a lo descrito en v3.3.29 (sombra, rampa, bisel y los cinco
  estados); esa parte no cambia de cara, sólo de tamaño de código.
- **Verificación**: barrido HOST completo, 223 pantallas × 22 paletas = 6 389 frames, 0 hallazgos del lint, 0
  tintas sobre su propio color, 0 desalineaciones. Contra el baseline de v3.3.29 cambian 110 frames y ninguno
  más: `*_arp` (la página nueva) y `*_about`, `*_about_rec`, `*_splash` (imprimen la versión). El frame `arp`
  sostiene E4 G4 C5 con `arp_idx` 5 y `arp_note` 64, así que prueba el playhead verdadero (la ficha encendida es
  la 4, la de la nota) y no sólo el caso en que fórmula y nota coinciden.
- **Clase de la medición**: HOST x86 (`ui_render`) para la cara; build AC791N de CI para los números de memoria.

## v3.3.29 — el teclado de PUNCH IN FX, con luz y profundidad

Cambio de firmware; cambia la cara de la capa FX (y los frames de about/splash, que imprimen la versión).

- **Qué se veía**: las 27 teclas del mapa eran un rectángulo plano con una fila clara arriba y una oscura abajo.
  Una tecla pisada y una que sólo estaba ahí se distinguían por el color y nada más; una tecla latcheada no se
  distinguía de una que se estaba sosteniendo; una tecla muteada se veía igual que una viva; y una tecla que el
  motor no puede ofrecer en ese tempo (los tres REPEAT a 40 BPM) apenas se diferenciaba por la tinta.
- **Qué se hizo**: una sola función, `fx_key()`, dibuja ahora las cinco situaciones del mapa como cinco dibujos
  del mismo objeto, sin inventar colores:
  - *liberada* (disponible): tecla levantada — sombra proyectada bajo ella y en el hueco de al lado, rampa
    vertical de un borde superior iluminado a un pie en sombra, y bisel;
  - *pisada*: la misma tecla hundida — sin sombra proyectada, el borde de arriba en su propia sombra y el pie
    recibiendo la luz que perdió arriba;
  - *latcheada*: sigue levantada y suma el anillo y la tapa del acento que ya tenía, así se lee «levantada y
    trabada»;
  - *muteada* (un mute de track encendido, M1..M5): cuerpo oscuro con barra de acento al pie y rótulo en acento,
    en vez del cuerpo de acento de una tecla pisada;
  - *sin función* (fuera de alcance por tempo/estado): rehundida, un solo tono, sin bisel ni sombra y con la
    tinta baja.
- **Lo que no cambió**: las 27 teclas, su geometría (`FX_KEY_X0`, 12 + 2 px, negras de 10 px), sus asignaciones
  (`perf_key()`, el mapa de `seq.c`) y su comportamiento (`perf_held`, `perf_latched`, los mutes de `trk[]`).
  El estado es una decisión de dibujo: no hay una sola rama nueva de entrada, ni en el ISR ni en el motor.
- **Verificación**: no hizo falta una pantalla nueva. El frame que el barrido ya tenía, `perform_held`, pone
  ahora los cuatro estados en una sola imagen: REPEAT 1/16 **pisada**, LPF **latcheada**, M2 **muteada** (track 2
  en mute) y el resto **liberadas**, en las 22 paletas. Barrido HOST completo contra `tests/ui_pixels.txt`; los
  frames que cambian son los que dibujan la capa FX (`perform_peek`, `perform_held`, `perform_wait`,
  `perform_harm`, `layer_lock_fx`), más about/splash por la versión, y el baseline se rebasó con ellos en el mismo
  commit. `ui_render` cierra con 0 hallazgos del lint, 0 tintas sobre su propio color y 0 medidas desalineadas.
- **Layout del firmware**: el dibujo nuevo creció el código XIP lo justo para que la llamada RAM→XIP quedara en
  **7 872 B** medidos en el build de CI, por debajo del piso de 8 KiB. `RAMTEXT` sube **512 B**
  (`ORIGIN 0x01C749EC → 0x01C74BEC`, `LENGTH 0x1E14 → 0x1C14`; la banda de guarda `0x01C76800` no se mueve), y para
  que el origen pueda subir, la cola fría le devuelve el banco de usuario FM6 (`upf`, 3 728 B) a `.bss`, donde el
  banco de RAM tiene 8 520 B libres. La cola queda en los 3 940 B del código RAM y la ventana de llamada en
  8 384 B (los números se confirman en el build de CI). El presupuesto de XIP no admitía el dibujo tal como salió
  la primera vez —el mapa de recursos midió **1 842 B libres** contra un piso de 2 048—, así que los cinco cuerpos
  se escribieron como tabla de dos tonos y una rampa de dos mitades en vez de una función aparte de cuatro bandas:
  el mismo relieve, ~300 B menos de código. Esa reclama del XIP se confirma en el build de CI del commit de release.
- **Clase de la medición**: HOST x86 (`ui_render`, barrido de píxeles). El tamaño del ELF AC791N se mide en CI;
  no hay unidad física involucrada.

## v3.3.28 — el mini icono de MASTER EQ 2/2 baja, como CHORUS y MASTER

Cambio de firmware; la cara de la pantalla es la única que cambia (4 frames del barrido, uno por paleta).

- **Qué se veía**: en MASTER EQ 2/2 (la página STEREO M/S, el goniómetro del campo estéreo) el emblema de M-WIDE
  estaba a 22 px en (198, 56): su fila de arriba caía sobre los pies de `WIDE` —la palabra termina en 54— y su
  borde izquierdo quedaba a 8 px de la barra R, así que la placa se leía como parte del readout al que tenía que
  ilustrar. Es el mismo defecto que el dueño reportó en CHORUS y en MASTER.
- **Qué se hizo**: la placa es la de MASTER —16 px en (212, 94)—, con sus dos filas de arriba libres de las
  letras L/R y su pie en 110, dos filas dentro del panel. Mismo emblema (kind 33), misma luz (la anchura del
  knob), ningún píxel de la gráfica movido.
- **Medido**: barrido HOST de 6 389 frames contra `tests/ui_pixels.txt`; cambian **4** frames y son exactamente
  los del barrido de esta página (`<paleta>_msside`), rebasados en el mismo commit. Ningún otro frame se toca.
- **Clase**: HOST x86 (`ui_render`). No hay build AC791N nuevo para esta página (es UI pura) ni unidad física.

## v3.3.27 — la fila LIVE y la tarjeta de SCL, escritas una vez en lugar de siete

Cambio de firmware **medido en el ELF de CI** (build AC791N del commit `eae5c2d1`). El comportamiento no
cambia ni un píxel; lo que cambia es cuántas veces está escrito el mismo código.

- **Qué se escribía siete veces.** La línea LIVE y las filas de la selección dibujaban la misma forma siete
  veces: una etiqueta, el valor detrás de ella, el desplazamiento de mayúsculas y el corte. Cada una repetía
  `text_w()`, `cv_text_on()`, `cv_text_fit()` y la aritmética de x. Ahora hay dos ayudantes —`scl_row()` (la
  fila) y `scl_meta()` (la columna derecha: raíz, bajo, `ROOT`/`INV n`, `AMB n`)— más `scl_cat()`, que
  agrega a una cadena sin recalcular su largo en cada trozo, y `scl_notes_oct()` avanza un cursor en vez de
  llamar `str_len()` cuatro veces por nota. `scl_plate()` mezcla una sola vez el color que usaban sus dos
  lados.
- **Nada de la imagen se movió.** Con la versión anterior en el árbol, el barrido de render es **byte a byte
  idéntico**: 6 389 de 6 389 frames contra `tests/ui_pixels.txt`. Después del bump se rebasa la baseline y
  cambian **84 frames, exactamente los que imprimen la versión** (about y splash en las cuatro paletas), que es
  lo que mueve cualquier bump; ningún otro frame se toca. El `scl_test` (18 checks de
  `scl_live_notes()`/`SCL_PC()`) sigue verde en HOST.
- **Medido en el ELF de CI** (misma configuración; `.text` leído con `readelf -SW`, símbolos con
  `readelf -sW`):

  | símbolo / ventana | v3.3.26 | **v3.3.27** | Δ |
  |---|---|---|---|
  | `.text` (XIP código) | 576 952 | **576 792** | **−160 B** |
  | `graph_scl_scale` (la fila LIVE está dentro) | 2 534 | **2 278** | **−256 B** |
  | símbolos `scl_*` + `graph_scl_*` juntos | 9 098 | **8 942** | **−156 B** |
  | `scl_notes_oct` | 140 | **132** | −8 B |
  | `scl_plate` | 148 | **156** | +8 B (un `ux_mix` menos, pero hoistea el color) |
  | nuevos: `scl_row` / `scl_cat` | — | **68 / 32** | +100 B |
  | imagen (`felucca.bin`, slot 584 306) | 581 744 → 2 562 libres | **581 584 → 2 722 libres** | **−160 B** |

  160 B son **parte** de los 1 096 B que costaron la fila LIVE y la tarjeta, no todos: el resto está en las
  estructuras que la fila necesita (el reconocimiento, el armado de las cadenas) y en las filas de la
  selección, que siguen siendo código propio. Lo recuperado se suma al margen del área de app: **2 722 B**
  libres sobre el piso de publicación de 2 560.
- **Clase de cada medición**: los bytes son el **build AC791N de CI** de este commit; el barrido y el
  `scl_test` son **HOST x86**. No hay unidad física ni medición en el FM-1.

## v3.3.26 — cuatro ayudantes que eran la misma función, devueltos al área de app

Cambio de firmware **medido en el ELF de CI** (build AC791N del commit): cierra los 94 B que v3.3.25 dejó
faltando y **llega al piso de publicación**.

- **Cómo se buscó**: hash de los bytes de **cada** función del ELF contra el de las demás. El enlazador estaba
  manteniendo copias idénticas de cuatro ayudantes de una línea: `xp_kt` y `snd_trk` (el mismo `% NTRK` de la
  misma resta de punteros, 30 B cada uno), `drw_part` en `eng_wheel.c` (30 B, el mismo `% NPART`), `ad_part` en
  `eng_additive.c` (18 B, `trk_index` sin el módulo) y `dx_tri` en `drumx_voice.c` (24 B, byte por byte el
  `osc_tri` de `dsp.c`). Cada llamador usa ahora el que existe; `snd_trk` es el nombre de `xp_kt`.
- **Nada más se movió**: ninguna tabla, ni RAM, ni POOL, ni LOWBUF, ni un píxel de la UI.
- **Medido en el ELF de CI** (misma configuración, `resource_map.py --check` dentro del workflow):

  | ventana | v3.3.25 | **v3.3.26** | piso |
  |---|---|---|---|
  | imagen (slot de 584 306) | 581 840 → 2 466 | **581 744 → 2 562 libres** | **2 560** |
  | XIP código + constantes | 468 908 + 108 152 | **468 788 + 108 164** = 576 952 | — |
  | RAM `.data+.bss` | 89 784 | **89 784 de 98 304 → 8 520 libres** | 4 096 |
  | POOL | 318 368 | **318 368 de 327 680 → 9 312 libres** | 8 192 |
  | LOWBUF | 31 596 | **31 596 de 32 768 → 1 172 libres** | 1 024 |
  | NOINIT / RAMTEXT | 15 696 / 7 668 | **15 696 / 7 668** (32 libres) | 0 / — |

  Código **−120 B**, constantes **+12 B** (la tabla de símbolos de `xp_kt` reemplaza tres): neto **−96 B** de
  imagen, que son los 94 que faltaban más 2.
- **El margen queda fino, y se dice**: **2 B** sobre el piso de publicación y **14 B** sobre el de reserva. Es
  la única cifra que este cambio logra sin tocar RAM ni comportamiento; el próximo trabajo de XIP (recortar
  código de verdad, no otra tabla) arranca con eso como primer pendiente y está anotado abajo.
- **Clase de cada medición**: los bytes de la imagen son el **build AC791N de CI** de este commit. La UI no se
  tocó; el barrido HOST de 6 389 frames y `--editsquare` (16 páginas FILTER, 0 con franja blanca) siguen
  idénticos a la baseline. No hay unidad física.

## v3.3.25 — el cuadrado blanco de EDIT FILTER (y el barrido que no miraba esa página)

Cambio de firmware **medido en HOST, no publicado**: la imagen sigue con el pendiente de XIP de v3.3.24.

- **El barrido no tenía frames de las páginas EDIT.** Hasta ahora cada motor aportaba uno o dos frames, y los
  dos eran EDIT 1: ninguna página posterior a EDIT 2 se había dibujado nunca en un frame, y por eso un
  defecto de FILTER pudo vivir sin que el barrido lo viera. `tests/ui_render.c` enumera ahora las páginas EDIT
  con la misma regla que el panel (`page_visible()` sobre `PAGES[]`, familia `FAM_EDIT`), así que el "k/n" del
  header coincide con el nombre del frame: **149 frames** `EDIT_<motor>_<k>` (motores 0..15, entre 7 y 15
  páginas cada uno) más `MASTER_1`/`MASTER_2` para las dos páginas de MASTER, en el barrido oficial
  (`build/ui_new/ppm`) y en `tests/ui_pixels.txt`, que pasa de 6 238 a **6 389 frames**. El modo
  `--editpages [DIR]` escribe el mismo conjunto para mirarlo suelto.
- **El defecto**: `filter_pass()` rellenaba cada columna del muro con **una sola tinta**, la que `heat_y()`
  devuelve en la fila de la curva — y `heat_y()` llega a `0xFFFF` en el extremo caliente de la rampa. Toda
  columna cuya curva tocaba el techo de su propio span se pintaba **blanca** desde la curva hasta el piso: el
  "cuadrado blanco" que el propietario vio en EDIT 5/9. Estaba en **las 10 páginas FILTER de los 16 motores**
  (10 486 px blancos por frame), no en un motor.
- **El arreglo**: el muro se rellena **por filas**, no por columnas. Cada fila toma su color de la rampa
  (`FLT_HEAT`, que tope en 236 y nunca llega al blanco de `heat_col()`) y se pinta como un tramo por cada
  corrida de columnas por encima de ella: el gradiente caliente-arriba/frío-abajo que el muro decía tener, el
  alto de la curva sigue mandando el color, y cuesta **menos rectángulos** que antes. La cresta iluminada de la
  pasada frontal queda igual.
- **La prueba**: modo `--editsquare`, que recorre la página FILTER de cada motor y exige tres cosas del panel —
  ninguna zona blanca sólida (una franja son miles de píxeles, la cresta son decenas), que el muro siga
  dibujado (no se puede pasar vaciando la página) y que el resto del panel no quede en blanco. Resultado en
  HOST: **16 páginas FILTER, 0 con franja blanca** (antes 10 486 px blancos; ahora 0).
- **La cara de 26 px sale de XIP**: `AF_S_DATA` (8 920 B, la más dibujada y la menos compresible) va al pack
  LZ4 que ya llevaban L y M — 8 920 → 8 488 (**432 B** de XIP) por 8 920 B de `.bss`, que estaban libres desde
  que v3.3.24 movió `DM_PAT`. FASE 8/9 la había descartado cuando el `.bss` no tenía ese hueco.
- **El emblema de PING-PONG pierde su cruce punteado**: las dos líneas y las dos cuentas en contrafase ya dicen
  lo que el badge significa, y el bucle del diagonal era el último tramo que el piso necesitaba (~40 B).
- **Medido en el ELF de CI** (build AC791N del commit, `resource_map.py --check` corrió dentro del workflow):
  imagen **581 840 B de 584 306 → 2 466 B libres** (antes 2 098); `RAM .data+.bss` 89 784 de 98 304
  (**8 520 libres**, piso 4 096); `POOL` 318 368 de 327 680 (**9 312 libres**, piso 8 192); `LOWBUF` 31 596 de
  32 768 (**1 172 libres**, piso 1 024). Todas las ventanas por encima de su piso.
- **NO alcanza para publicar, y no se publicó**: el piso de publicación es **2 560 B** y la imagen tiene
  **2 466: 94 B corta** (94 también contra el de reserva, 2 548). `tag and publish` no se disparó.
- **Lo que se probó y no sirve**: empaquetar también `AF_S_G` (las 1 708 B de registros de la misma cara) da
  **1 708 → 1 705**: 3 B por 1 708 B de RAM y 12 B más de decodificador, o sea la imagen **empeora** 12 B. Se
  revirtió; queda medido para que nadie lo reintente.
- **Clase de cada medición**: los frames, la enumeración y `--editsquare` son **HOST x86** (`ui_render`); los
  bytes de la imagen son el **build AC791N de CI** de este commit. No hay unidad física.
- **Pendiente que pasa a la próxima**: los **94 B** que faltan. El cruce ya está cortado y la cara ya está
  empaquetada: lo que queda es un recorte de código (no otra tabla) o bajar el emblema de nuevo.

## v3.3.24 — las rejillas de batería salen de XIP (release RETENIDO: falta margen para el piso de publicación)

Cambio de firmware, **medido y no publicado**: el árbol lo lleva, la imagen no llega al piso de 2 560 B.

- **`DM_PAT` (116 × 8 celdas de nibbles, 928 B) va empaquetada con el LZ4 que la imagen ya lleva**: 928 → 621 B
  por `tools/gen_lz4_tables.py`, expandida a `.bss` en el arranque por `lz4_tables_init()`. Es la única tabla
  sin punteros que el audit encontró comprimible (`TP`, `GP`, `BASS_ARCH`, `DRECIPE`, `PAGES`, `DRUM_BAR`,
  `MENU_CREDITS` y `TS_*` llevan punteros; `PITCH_OCT` 768 → 772 y `GEN_KEY`/`N_NOTE` no comprimen).
- **Medido en el ELF de CI**: `.text` 577 692 → 577 416 (**−276 B**), `.bss` 78 816 → 79 744 (**+928 B**),
  `.data`, `.pool` (9 312 libres) y `.lowbuf` (1 172 libres) sin cambios. RAM queda en **17 664 B libres**
  sobre un piso de 4 096.
- **La imagen XIP**: 582 208 B de 584 306 → **2 098 B libres**. Es 462 B menos que el piso de publicación
  (2 560) y 450 menos que el de reserva (2 548), así que **no se publica**.
- **Hallazgo**: v3.3.23 se publicó con una imagen de 582 484 B (**1 822 B libres, 226 B bajo el piso duro de
  2 048 y 738 bajo el de publicación**). El gate local decía 3 122 porque leía un `build/felucca.bin` viejo.
  `tests/xip_gate.py` ahora se niega a medir con un bin más antiguo que el ELF, y `target.yml` corre
  `tools/resource_map.py --check` en cada build para que ningún piso vuelva a pasar inadvertido.
- **Lo que falta para publicar**: empaquetar `AF_S_DATA` (8 920 → 8 488, **432 B**) y recortar ~40 B del
  emblema de DELAY, con lo que la imagen quedaría en ~2 570 B libres.

## v3.3.23 — los emblemas de DELAY respiran en vez de parpadear

Cambio de firmware.

- **El tren de los emblemas ya no es un estrobo.** Las tres páginas de DELAY encendían su paso con
  `((ph + i*16) & 15) < 4`: cuatro frames encendido, doce apagado. Cada frame lleva ahora su propio brillo
  graduado (un triángulo sobre el mismo período), sale un solo pase por frame y no hay borde de encendido/apagado.
- **El calor del emblema camina con la ventana.** En 1/3 y 2/3 era `fx_dly_gen * 18` y en el túnel de 3/3
  `* 12`: la placa entera daba un salto en el frame en que empezaba un repeat. Ahora usa `fx_dly_frac`, la misma
  fracción que ya lee el playhead, así que sube a lo largo de la ventana en vez de a saltos.
- **PING-PONG dibuja lo que es.** Un bead sobre el carril de arriba saltando atrás pasó a ser dos carriles con un
  bead cada uno en contrafase y el cruce punteado. Se lee de un vistazo, incluso en los frames en que los dos
  beads están en los extremos.
- **Los beads del tren caen en altura par.** El último bit del pico medido movía la fila de arriba cada frame:
  ese era el brillo inquieto de la página. Dos píxeles leen como el nivel que es; uno lee como ruido.
- Medido frame por frame en la placa del emblema, ocho frames avanzando un repeat (`ui_render --fxicons`):
  antes **dly 0..84 px, dly2 0..84 px, dly3 0..48 px** — pares de frames consecutivos idénticos y después un
  salto; después **dly 12..84, dly2 12..84, dly3 17..46**, y ningún frame de los ocho repite al anterior. El
  chequeo nuevo pide exactamente eso (`lo > 0`, `hi <= 160`); el de silencio (cinco frames iguales con el bus
  apagado) no cambió.
- Medido en el ELF de CI: `.text` **+208 B**, absorbidos por el redondeo del mapa — XIP libre sigue en **3 122 B**,
  **574 B** sobre el piso de reserva. Barrido **6 238 frames**, 0 lint, 0 desalineaciones; el baseline cambió sólo
  en las tres pantallas de DELAY y en splash/About (la cadena de versión).

## v3.3.21 — los emblemas de CHORUS y MASTER bajan, y dejan de pisar la gráfica

Cambio de firmware.

- **CHORUS: el mini icono baja y se achica.** Estaba a 20 px en la fila `graph_ht-27`, y con DEPTH levantando las
  trazas su tercio superior caía sobre las crestas. Ahora son 16 px en las últimas filas libres (pie en
  `graph_ht-4`, el margen propio del panel), así que no toca ninguna traza a ningún DEPTH.
- **MASTER: lo mismo.** 16 px en la fila 94 en vez de 18 en la 92: su fila superior despeja los medidores (que
  acaban en 93) y su pie cae en 110, dos filas dentro del panel.
- Medido: `.text` **+0 B** (el cambio es geometría en dos llamadas). Barrido **6 238 frames**, 0 lint, 0
  desalineaciones; baseline rebasado sólo por los frames de esas dos páginas y los de About/splash (versión).

**Lo que el encargo pedía y esta entrega NO trae** (queda dicho, no escondido): la animación nueva de DELAY 1/3,
2/3 y 3/3, el emblema de MASTER EQ 2/2, el cuadrado blanco de EDIT 6/9, el rediseño de VOICE 7/8 y 8/8, y la caja
de pistas de HOME. Se investigaron y no se tocaron: ver el informe.

## v3.3.20 — SCALE dice qué suena, y las tres páginas SCL tienen cuerpo

Cambio de firmware.

- **SCALE separa las dos respuestas.** La página imprimía un acorde y nunca decía de dónde salía: el conjunto que
  la mano eligió (`scl_selm`) o las notas que las voces están sonando (`scl_live_mask`). Ahora la fila lleva su
  origen en una etiqueta -- **LIVE** en acento cuando algo suena, **SEL** cuando es la selección -- y con LIVE la
  página dice el nombre con su calidad, las notas con su octava ("G3 B3 D4") y, a la derecha, raíz, bajo e
  inversión ("G G ROOT", "G B INV 1"), más `AMB n` cuando más de una raíz encaja. Una sola nota se escribe como
  nota: `G3`, nunca un acorde inventado alrededor. Sin voces, las filas vuelven a ser las de la selección.
- **`SCL_PC` era una máscara y es un módulo.** `1u << (n & 11)` borra el bit 2: C#4 (61) caía en A#, D4 (62) en
  A#, F#4 (66) en D#. Todas las marcas de "suena ahora" del teclado y de la escalera estaban corridas para seis de
  las doce clases; ahora `1u << (n % 12u)`.
- **SCALE, CHORD y TUNE se apoyan en una tarjeta** con filo claro arriba y sombra abajo: el cuerpo de CHORD
  entero, la escalera y sus filas en SCALE, y la tarjeta que TUNE ya tenía. Cuatro filas por página, sin reloj ni
  bucle de degradado, y pintadas antes del texto para que nada quede tapado.
- Dos pantallas nuevas en el barrido (`scl_live`, `scl_live1`: un acorde y una nota sola, con las voces puestas)
  porque ninguna prueba miraba el caso LIVE. Informe: `docs/FASE_2_6_SCL_2026-12-06.md`.

## v3.3.19 — la tabla de íconos pierde los punteros, y la medición corrige la cuenta

Cambio de firmware.

- **`ICON_MAP`: 136 entradas de 8 bytes → tres tablas de 4, 2 y 1 byte.** Era `{const char *label; uint8_t icon;}`;
  ahora es un blob de etiquetas NUL-separadas, un `uint16_t` de offsets y un `uint8_t` de glifos, con dos
  `_Static_assert` que mantienen las tres en paso. La búsqueda sigue siendo el mismo barrido lineal.
- **El ELF dice −4 B, no los 680 B que la estructura prometía.** Las etiquetas ya estaban en el pool como literales
  compartidos con las tablas de parámetros: el blob las duplica y se come lo que la tabla ahorra. Se queda porque el
  neto sigue siendo negativo y el texto vive en XIP en vez de en `.pool`, pero queda escrito con el número real, no
  con el esperado.
- Informe completo del mapa antes/después, buffers por sección y lo que **no** se auditó:
  `docs/FASE_2_6_MEMORIA_2026-12-06.md`.

## v3.3.18 — la tarjeta de PRESETS flota, y las donaciones suben en el README

Cambio de firmware.

- **PRESETS: la tarjeta emergente tiene cuerpo.** Era una losa plana con cabecera y cinco filas. Ahora, dentro de
  su misma caja de 208 × 86 (la que `--regions` mide), lleva un tinte cálido de la paleta sobre toda la cara
  (`T_THEME` al 8/255: color, no velo), una fila de luz bajo el borde superior y una de sombra sobre el inferior, y
  las cinco filas se apoyan en un suelo algo más oscuro que la cabecera: la lista queda hundida en la tarjeta en
  vez de impresa en ella. Sin animación, sin bucle de degradado, y la tarjeta sigue enviando las mismas 86 filas.
- **La tarjeta dura 1,7 s**, como pide el encargo (era 1,5): tres umbrales en `ui_draw.c`/`ui_graph.c`.
- Lo que ya traía y se conserva: nombre y número de biblioteca ("06/309"), motor y categoría en la cabecera, la
  barra de nivel medida, la estrella de favorito y la etiqueta de usuario para los sonidos propios.
- **README: las donaciones suben y se acortan.** El bloque pasa de tres párrafos al final a cuatro líneas justo
  antes de "What it is", con el enlace de Mercado Pago, `FUNDING.yml` y el portal en una sola frase.

## v3.3.17 — `graph_analog_flt` pierde la segunda curva y los rótulos, y el sitio vuelve a publicarse

Cambio de firmware.

- **ANALOG > FLT, recortado.** El gráfico entró en v3.3.15 con 540 B de `.text` y dejó la XIP con 338 B sobre el
  piso. Fuera la **curva del oscilador 2** (un `cv_line_t` más por píxel, 217 llamadas/frame, para una línea que la
  página no mide: INT es la afinación de osc 2 y la traza es la respuesta del filtro a osc 1) y fuera los **dos
  rótulos** OPEN/CLEAN/DRIVEN (dos `cv_text` y cinco cadenas para lo que ya dicen las tarjetas CUT y DRIVE). Queda
  la sierra por su one-pole, su resonancia y su techo: los tres knobs que hacen algo en esta página. El ahorro
  medido está en el informe de la entrega (ELF del CI, símbolo por símbolo).
- **El sitio público vuelve a publicarse.** El workflow `pages` fallaba en **todos** los runs desde v3.3.9 y el
  sitio quedó en **v3.3.8** mientras el árbol iba por v3.3.16: el paso "Pages is enabled" trataba cualquier salida
  no-cero de `gh api .../pages` como "Pages deshabilitado", y lo que recibía era un **403** (permiso del token
  sobre ese endpoint). Ahora consulta la API con `curl`, distingue el **404** real (deshabilitado) del resto y sólo
  se detiene en el 404; `deploy-pages` es la autoridad sobre si puede escribir. Es la causa de que instalador y
  emulador no se actualizaran, no un fallo de `make_release`: sus ficheros ya estaban en v3.3.16 en el repo.

## v3.3.16 — la banda galáctica deja de salirse de su panel, y el coste de HOME queda medido

Cambio de firmware.

- **VISUALIZER / banda galáctica.** `gw_viz_milky` recorría `x = 2 .. 235` y pintaba también `x + 1`: escribía
  píxeles en la columna 2 y en la 236, **fuera del panel**, que va de 4 a 235. Dos columnas del núcleo brillante
  sobre el fondo de la página, justo en los bordes del marco, leían como una línea que se escapa del panel. La
  banda y su polvo empiezan ahora en 5 y acaban en 234, un píxel dentro del chaflán (mismo recorrido de 229 px,
  misma densidad): la imagen cambia sólo en esos bordes.
- **El coste de las cinco pantallas de HOME, medido.** Nuevo `ui_render --cost`: dibuja cada pantalla 30 veces y
  toma la mejor, con `clock_gettime` porque el `clock()` de la UCRT devuelve 0 en este host. Clase **HOST x86**,
  sin LCD ni DMA — sirve para ordenar las pantallas entre sí, no como tiempo de frame del AC791N:

  | pantalla | µs/frame |
  |---|---|
  | HOME 1/5 MAIN | 774 |
  | HOME 2/5 VISUALS | 780 |
  | HOME 3/5 OVERVIEW | 601 |
  | HOME 4/5 MIXER | 544 |
  | HOME 5/5 PERFORMANCE | 601 |
  | MIXER (página) | 643 |

  El visualizador es la más cara de las cinco, con 6 µs sobre HOME MAIN: el campo profundo no es un problema de
  coste frente al resto de la pantalla.

## v3.3.15 — ANALOG > FLT tiene su propio gráfico, y VOICE deja de perder BUZZ

Cambio de firmware. Auditoría de las tres páginas EDIT de cada motor, buscando las que no dibujan nada propio.

- **ANALOG > FLT (EDIT 2).** El despachador sólo respondía a `pg->id[0] == P_E0`; EDIT 2 (CUT, RES, DRIVE, INT) y
CHARACTER no encajaban en ninguna rama y caían al **osciloscopio genérico** — dos de las seis páginas de ANALOG
mostraban un dibujo que no nombraba ni al motor ni a sus knobs. Editar el filtro no movía un píxel.
- Gráfico nuevo `graph_analog_flt`: el filtro trabajando. Una sierra a la altura de la nota pasa por el one-pole del
motor (CUT fija su esquina), su pico de resonancia vuelve por el lazo como en el DSP (RES), el techo se aplana en el
límite de DRIVE, y el segundo oscilador aparece al lado a INT semitonos. Los cuatro knobs se leen de `t->p[]` en
cada frame, así que la página se mueve con cualquiera de ellos.
- **VOICE (FORMANT) > TONE (EDIT 2).** Mismo defecto de despacho: BUZZ, BREATH, Q y MIX caían al scope. Ahora las
tres páginas del motor llegan a `graph_voice`, y ese gráfico **lee BUZZ** (la altura de los tres resonadores es la
que da el nivel de la fuente), además de BREATH, Q y MIX, que ya leía.
- Dos pantallas nuevas en el barrido (`EDIT_ANALOG2`, `EDIT_VOICE_TONE`) para que las dos páginas tengan frame y
lint propios: antes no había ninguna imagen que las cubriera.

## v3.3.14 — las seis partes vuelven a tener su planeta, y la prueba que lo sostiene

Cambio de firmware. Defecto encontrado en la auditoría de HOME: **el mapeo de planetas no era el que la página
documenta**.

- El comentario de `ui_being.c` promete pares (1/4 → 0, 2/5 → 1, 3/6 → 2) y el código hacía `t % NPL` con
`NPL` = 5: con seis partes, las pistas 1..6 alimentaban los planetas 0, 1, 2, 3, 4, **0**. La batería (la sexta)
caía en el mundo interior y compartía cuerpo con la primera parte, el gigante anillado y el mundo helado
respondían a una sola pista cada uno, y las dos esferas exteriores se movían con casi cualquier nota. Ahora es
`t % 3`: cada parte tiene su cuerpo, las dos exteriores son el paisaje que se dibujó.
- El reinicio de `pl_flash` en el build congelado sólo limpiaba cuatro de los cinco cuerpos; ahora limpia `NPL`.
- **Prueba nueva** (`ui_render --planets`, sobre un build con `-DUI_NO_DRIFT=0`, porque el congelado no tiene
excitación que medir): una nota en la parte 1 enciende el planeta 1 y ningún otro; la parte 4 enciende el mismo;
las dos exteriores nunca reciben excitación; una parte muteada no enciende nada; y la nota siguiente **suma**
sobre el cuerpo (256 tras 236), no lo reinicia.

## v3.3.13 — rayo de carga limpio, VU de FX sensible abajo, FILTER como superficie y 2 px más de cuerpo

Cambio de firmware.

- **Rayo de la batería.** El rayo de carga eran tres tramos de anchos distintos (5x4, 3x2, 5x5) solapados en
la diagonal: a distancia de brazo se leía como un bulto con un muesca. Ahora son tres tramos de 4x3 centrados en
el cuerpo de 18x11 (x 6..13, filas 1..9), el del medio en el codo: el mismo rayo, con la misma diagonal, y un
solo grosor. Los cuatro estados (vacío, una celda, dos, lleno y USB) se revisaron juntos en el barrido.
- **Los VU de la página FX responden abajo.** `fx_meter_curve` era una raíz cuadrada del nivel lineal, así que
un 3 % de escala llenaba un tercio de la barra de 0..255 y en la barra de plasma de ocho segmentos eran dos:
"sólo reaccionan a porcentajes altos". `fx_meter_curve_soft` avanza un paso más (media entre la raíz y su raíz:
3 % → 47 %, 10 % → 60 %, 30 % → 79 %, 60 % → 90 %), con el tope en escala completa y la misma balística.
- **FILTER ya no son trazas de osciloscopio.** La respuesta se dibuja como la superficie que el filtro es:
cada columna rellena desde la curva hasta el suelo con la rampa de calor (la altura es la ganancia, el color lo
dice dos veces), cresta iluminada en la pasada frontal y dos copias detrás levantadas y atenuadas que dan el
espesor. La pendiente es CUT (la curva entera), el filo es RES (una costura iluminada en el corte, alta como la
resonancia) y el zócalo es DRIVE (una repisa cuyo grosor crece con el drive). Sigue leyendo el filtro real de
la parte (`flt_mag` sobre `P_FTYPE/P_E4..E6` o `P_FCUT/P_FRES/P_DIST`).
- **Dos píxeles más de cuerpo.** La barra inferior pasa de 36 a 34 px (sus dos líneas ya terminaban en la fila
30), devolviendo 2 px al área principal sin mover ningún texto.

## v3.3.12 — el delay anima al tocar, y su playhead recorre la ventana

Cambio de firmware. El defecto reportado era que DLY 1/3 no mostraba animación al tocar una nota.

- **La causa era el reloj publicado, no el dibujo.** `fx.c` publicaba `fx_dly_gen` = 0 mientras estaba abierta
la ventana del propio golpe (una `TIME` completa) y `0` significaba "silencio" en las tres páginas: la pantalla
sólo se encendía un `TIME` después de cada nota, justo cuando ya no había nada que enseñar en el instante del
golpe. Ahora `fx.c` publica también `fx_dly_armed` (el tren está corriendo), y las páginas encienden con él:
el golpe ilumina la página en el frame en que se toca.
- **El playhead barre la ventana entera.** Avanzaba `reach/(n+2)` por fracción, que dentro de la ventana del
golpe son 23 px en una `TIME` completa: se leía congelado. Ahora interpola entre la posición de esta ventana en
la curva de perspectiva y la de la siguiente, así que abandona el eco k exactamente cuando se enciende el k+1.
- **DLY 2/3 ya no vibra al cambiar de ventana:** la fase de MOD reiniciaba en cada ventana (`frac` era la fase
entera) y el salto se veía como un tirón; ahora la fase es `ventana * 65536 + fracción`, continua entre ventanas.
- **Pruebas nuevas, una por página** (`ui_render --dlyanim`, 19 comprobaciones): silencio quieto, golpe que
ilumina en el acto, playhead que recorre la ventana, eco encendido que sigue a `fx_dly_gen`, y TIME/FEEDBK/TONE/
MIX en 1/3 y WIDE/PITCH/SPRAY/MOD en 2/3 cada uno cambiando su parte; doce cambios rápidos terminan en el
último estado. En la DSP (`tests/dly_echo_test`): armado en el bloque del golpe, fracción monótona dentro de
cada ventana, vueltas de ventana reales y desarme con la línea vacía.

## v3.3.11 — LEVELS deja de ser una página vacía, y FLT 2/10 queda identificada

Cambio de firmware. Primer bloque de la FASE 2 (EDIT), con la investigación de la página de filtro hecha sobre el
código y la ruta de señal, no sobre la memoria.

- **LEVELS y LEVELS 2 dibujaban nada.** Son páginas `GR_NONE` de DRUM: cuatro knobs y un panel en blanco, el caso
more claro de "página visualmente vacía". Ahora llevan `GR_LEVELS` (id nuevo, apéndice del enum, ningún número
guardado se mueve) y `graph_levels`: un suelo con perspectiva y cuatro bloques de tres caras (frente, tapa y
sombra lateral) cuya altura es el nivel real del sonido, con la pipa iluminada a esa altura y la huella del sonido
que está en 0 (en el kit y callado, que es exactamente lo que la página cuenta). El nivel sale de `t->p[pg->id[k]]`,
que `graph_signature` ya hashea, así que cada knob repinta su bloque en el frame siguiente.
- **FLT 2/10 no es redundante y no se elimina.** Las dos páginas llamadas FILTER son **variantes de una misma
página**: `ui.c:511` elige la de ANALOG (`P_E4/P_E5/P_E6`) o la del resto de motores (`P_FCUT/P_FRES/P_DIST`), y
nunca coexisten. Su filtro es **por parte** (SVF/peine dentro del motor, `eng_analog.c:124`, `eng_lofi.c:505`),
mientras que MASTER EQ es un **paramétrico del bus maestro** sobre `song.g[]` (`G_EQMODE/G_EQFREQ/G_EQGAIN/G_EQQ`):
señal, destino y parámetros distintos. Borrarla habría quitado el filtro de cada parte.
- SYNC **no** estaba vacía: el despachador la responde por título con `graph_sync` (sierra maestra, sierra esclava
reiniciada, la regla de reset y el SUB). Se verificó antes de tocar nada y no se duplicó.

## v3.3.10 — el piso de XIP, recuperado con código que ningún jugador podía alcanzar

Cambio de firmware. Cierra el bloqueo de la entrega anterior: v3.3.8 y v3.3.9 dejaron el gate de XIP en rojo.

- **`tech_master` (MASTER) y `tech_voice` (VOICE) eran inalcanzables.** Las páginas MASTER y VOICE llevan
`GR_NONE` y `GR_GLIDE` en la tabla de `ui_graph.c`, que el despachador consulta **antes** de `graph_tech()`:
`graph_master()` y `graph_glide()` las responden y el `switch` de `ui_tech.c` nunca se ejecuta para ellas. No
otra página lleva `G_CLIP` ni `P_VOICE` en su primer knob, así que ambas funciones se enlazaban y no se podían
dibujar. Mismo hallazgo que `tech_dly` en v3.3.6, borradas por la misma razón.
- **Los píxeles no cambian**: el baseline se rebasó en la versión que imprime la placa y el barrido da
`6126 frames identical`; solo se movieron las tramas de *about* y *splash*, que llevan el número de versión.
- La medición del ELF AC791N de este commit es la que decide: se reporta en el commit de artefactos, no se estima
en HOST.

## v3.3.9 — la misma renovación de FX, dentro del piso de XIP

Cambio de firmware. Mismo trabajo visible que v3.3.8 (las páginas de FX), con el dibujo recompactado y el
baseline de píxeles rebasado en su versión.

- **v3.3.8 se midió en el ELF AC791N y el gate la rechazó**: `.text` 575 312 → 577 376 B (+2 064 B),
imagen XIP 582 168 de 584 306, **2 138 B libres** contra un piso de publicación de 2 560 B. El gate
`tests/xip_gate.py` falló por dos motivos (`+.text` creció y el libre quedó bajo el piso de emergencia).
No se acepta: los píxeles no son excusa para bajar el margen.
- **Qué se recuperó sin tocar la función ni la calidad.** El cabezal del delay pasó a ser parte de la
página (una función menos), el bead perdió el halo doble y el pie repetido, la sala perdió el suelo de tres
bandas y la sombra por bead, el carril de DLY 3 quedó en una línea y el túnel en tres marcos. El diseño
(profundidad, repeticiones medidas, cabezal real, carriles estéreo, PING-PONG) es el mismo.
- Medición final en el ELF AC791N del CI y snapshot en `tests/xip_snapshot.json`, en el commit siguiente a
la construcción: se reporta el número real, no una estimación HOST.

## v3.3.8 — FX con profundidad, y los knobs del delay por fin repintan

Cambio de firmware visible en las páginas de FX. Nada del audio, de la polifonía ni de los motores cambia.

- **El defecto de fondo: los knobs del delay no repintaban.** `graph_signature()` no hasheaba `song.g[]`
  para `GR_DLY`/`GR_ECHO` —y todo lo que esas páginas dibujan es un global de bus—, así que girar TIME,
  FEEDBK, TONE, MIX, WIDE, PITCH, SPRAY o MOD dejaba el dibujo anterior hasta que otra cosa forzara un
  frame. La firma incluye ahora esos globales, los niveles medidos `fx_dly_rep[]` y `fx_dly_gen` /
  `fx_dly_frac`, y el frame sólo mientras suena una repetición.
- **DLY / DLY 2 / DLY 3 dibujan una sala, no un osciloscopio.** Marco cercano, rieles que cierran en el
  punto de fuga, una costilla en la profundidad de cada repetición, beads con halo, filo iluminado y pie en
  sombra. TIME cambia la separación visible del tren, FEEDBK su número y su caída, MIX el golpe seco, TONE
  su temperatura; WIDE abre los dos canales, PITCH/SPRAY/MOD deforman el par, y PING-PONG cruza los
  carriles en la vista cenital de DLY 3. La animación sale del bus (`fx_dly_rep`, `fx_dly_gen`,
  `fx_dly_frac`): sin señal, la sala queda quieta y sin cabezal.
- **CHORUS**: el mini icono se mueve a la parte inferior del panel.
- **SLICER**: el glyph existía a un tercio del contraste y se leía como ausente; ahora es `T_MID` con el
  paso activo mezclado con el acento y el pie de la placa iluminado.
- **MASTER**: el mini icono baja a la fila 92 (18 px) para no tocar el VU, y los títulos de las tres
  tarjetas se centran en su tarjeta. **DUCK / REL** quedan separados por un divisor, con REL a 36 px y cada
  leyenda centrada bajo su barra.
- **M-WIDE**: el triángulo se cambia por el campo estéreo (lente cerrada en los extremos, eje M, marcas
  L/R), simétrico respecto del centro de la placa.
- **Medido en HOST:** `ui_render --fxanim` verde (chorus 3 448 px entre dos frames de 40 ms; RATE / DEPTH /
  STEREO / TYPE 4 667 / 4 585 / 697 / 7 532 px) y `--fxicons` verde. El baseline de píxeles se rebasa en
  este mismo commit porque las páginas FX cambian a propósito.
- El coste XIP de esta versión se mide en el ELF AC791N del CI; aquí no se declara ahorro.

## v3.3.7 — el baseline de píxeles deja de poder quedarse atrás de la versión

Sin cambios visibles: es la corrección del gate que v3.3.6 rompió sin tocar un píxel.

- **Los frames `about` y `splash` imprimen la versión.** Al subir a `v3.3.6` la suite HOST falló listando 63
  frames distintos (`*_about.ppm`, `*_about_rec.ppm`, `*_splash.ppm`) que nadie había tocado: lo que había
  cambiado era el texto de la versión dentro del frame. El baseline se regenera en el mismo commit del bump, y
  de aquí en adelante lo dice él mismo: `tests/ui_pixels.txt` empieza con `# vX.Y.Z`, y `ui_pixels.py` compara
  esa marca con `FELUCCA_VERSION` de `felucca.c` y se niega a comparar frames de otra versión, con un mensaje
  que dice qué hacer en lugar de una lista de 63 cambios.
- **El baseline de esta versión está regenerado y verificado:** `6126 frames identical to the baseline` en las
  24 paletas definidas.
- **El guardia de rebase de CI no podía pasar nunca.** El paso «UI pixel baseline» comparaba la lista contra
  `ls` con `comm`: la lista guarda `NAME.ppm` y el guardia le quitaba `.ppm` al `ls`, así que comparaba dos
  cadenas distintas — y además contaba el `# vX.Y.Z` como frame (`6126 frames against 6127 listed`). Sobre un
  barrido completo contestó `6127 listed frame(s) missing`, en `686bbf36`. Lo resuelve `ui_pixels.py
  --check-set`: el mismo parser lee la lista, la marca no es un frame y la respuesta es por nombre (un frame
  nuevo es el barrido haciendo más; uno que falta es un barrido que se paró). Probado en HOST con los 6126
  nombres: completo da 0 faltantes y código 0, quitando uno da 1 faltante y código 1.
- **Los gates de release-set y de páginas corren de nuevo sobre el commit de artefactos.** El commit del bump de
  versión falla por diseño el test del conjunto de release (el paquete aparece en el commit siguiente, que
  escribe `tag and publish`) y los push de ese commit hechos con `GITHUB_TOKEN` no disparan workflows: en
  v3.3.6 hubo que relanzar `pages` y `coherence` a mano sobre `00a94755`. Queda anotado como pendiente de
  proceso para la próxima fase; esta versión se verificó relanzándolos.

## v3.3.6 — XIP que se puede gastar: el túnel de eco que ninguna página dibujaba

Cambio de firmware. El ahorro no viene de una estimación en HOST ni de mover un umbral: viene de código que
seguía enlazado y no podía ejecutarse.

- **`tech_dly`, `tech_dly2` y `dly_tunnel` eran inalcanzables.** `graph_tech` (ui_tech.c) tenía dos casos,
  `G_DTIME` y `G_WIDTH`, que los llamaban. Desde FASE 7 las dos páginas DLY llevan `GR_DLY` en `GR_TAB`
  (ui_graph.c), y el despachador consulta esa tabla **antes** del switch y sale con `goto gr_done`: los dos
  casos no se ejecutaban nunca y `dly_tunnel` medía 1096 B en el ELF AC791N. Se van las tres funciones, sus dos
  casos y los dos estáticos de la pulsación (`dly_was`, `dly_hit`).
- **Nada visible cambia, y está medido.** El barrido completo (`ui_render build/ui_new build/ui_slot`) escribe
  6126 frames y `tests/ui_pixels.py` contesta `6126 frames identical to the baseline`: ni un píxel distinto en
  24 paletas. `ui_render --fxicons` sigue en verde (40 ok, 0 FAIL), que es el gate que vigila el emblema de
  DELAY que sí se dibuja (`graph_dly_train`).
- **El README vuelve a tener quien lo lea.** Decía `v3.3.4` con el árbol en `v3.3.5`, y antes había dicho
  `v3.1.9` durante semanas: nadie lo comprobaba. `tools/coherence_check.py` gana `check_readme`, que exige que
  el README nombre la versión del firmware y que sus números de partes y voces sean `NPART` y `NVOICE` leídos de
  `firmware/src/core.h` — no copiados a mano. Con el README viejo falla; con este pasa.

## v3.3.5 — el emblema de DELAY vuelve al panel, y el gate que lo mide no se toca

Cambio de firmware: las páginas **DLY 1/3 y 2/3** volvían a no decir qué efecto son. La causa no era el test:
el despachador de grafos consulta `GR_TAB` primero y hace `goto gr_done`, y esa tabla registraba
`{GR_DLY, 0, graph_dly_train}`. Esa entrada ensombrecía la rama `default`, que es la que llama a
`graph_tech()` → `tech_dly()` / `tech_dly2()` — el panel técnico, cuyo último trazo estampa el emblema del tipo.
FASE 7 sustituyó el dibujo del túnel por el tren de ecos y el badge se fue con él: dos dibujos para una página,
y ganaba el que no tiene panel. Es el mismo error que el repositorio ya había documentado y revertido en
`v2.0.1` («las páginas FX conservan los grafos de `ui_tech.c`; durante un tiempo se redirigieron a dibujos
estáticos añadidos en `ui_graph.c`, que ocultaron los grafos técnicos»).

- **El tren se queda; el badge vuelve.** `graph_dly_train` sigue dibujando los ecos de TIME, FEEDBK, TONE y
  MIX, y al final estampa el emblema en la esquina superior derecha del panel, con la misma llamada que
  `graph_echo` (la tercera página) ya usaba: `fx_emblem(PANEL_X0 + PANEL_W - 24, 2, 22, ...)`. Va después del
  tren, así que la placa cubre la tinta en vez de que el tren la cruce, que era la colisión reportada. Su nivel
  es la repetición en la que está el bus (`fx_dly_gen`): en silencio está apagado y cada repetición lo sube un
  escalón.
- **La esquina importa, y no es la del túnel.** `tech_dly` estampa el badge en coordenadas del lienzo
  (`TK_Y1 - TK_EMB - 1` = 89), y en pantalla el lienzo del gráfico está desplazado 81 px: eso cae en `y ≈ 170`,
  el pie del panel. La ventana que el gate fija, `(199,83)-(235,118)`, es la franja superior del panel — la
  misma donde `graph_echo` pone el suyo. El arreglo es de dibujo, no de ventana.
- **`fxicons` vuelve a su comprobación original, sin ensanchar nada.** Se restauró el bloque tal como estaba
  (ventana `(199,83)-(235,118)`, bbox de lo que se mueve, `> 20 px` para la repetición en vivo): con el emblema
  dibujado da **40 ok, 0 FAIL**, `0 px` con el bus en silencio en las 24 paletas y `28 px` al pasar de
  `fx_dly_gen` 2 a 5 en ambas páginas. Antes de este cambio, `--fxicons` daba `0 px` en todo el frame: el gate
  tenía razón.
- **Baseline de píxeles regenerada** desde este árbol (`v3.3.5` mueve los dígitos que ABOUT y SPLASH imprimen,
  y el badge añade tinta a dos páginas), y snapshot XIP re-medido desde el ELF AC791N de este commit.

## v3.3.4 — el árbol de v3.3.3, con la suite que sí corre

Sin cambios de DSP: el firmware es el de v3.3.3 más la cadena de versión. Esta versión existe porque la
atestación de v3.3.3 compila **el árbol de su etiqueta** (`32e90418`), que todavía tenía los tests rotos
por la decodificación de presets bajo demanda; los tags no se mueven por diseño, así que esa atestación
no era regenerable. `tests/release_due.py` reportaba los cinco arreglos como trabajo sin publicar.

- **`preset_swap` mide contra el descriptor real.** Recorría `TP[i]` para todos los ids, incluidos
  `P_E0..P_E7`, cuyos rangos los declara el descriptor del motor (`track_desc`). Ahora usa ése, y un
  descriptor sin span (`max <= min`, el slot CUT de LOFI fuera de BYTE/FLOAT) no declara espacio de
  valor: se salta, igual que el firmware. 311 presets sobre 16 motores, 0 fallos.
- **`descdump` decodifica como la aplicación.** Llamaba `host_preset` con la firma vieja y leía
  `DIGITAL_PRESETS[k]` como tabla de registros; ahora usa `host_rec()` y `preset_take_pk(&pr, 10u, k)`
  (pack 10 = DIGITAL).
- Los arreglos previos de la serie: anillo de 4 en `host_rec`, `preset_take_pk` en los tests que
  decodifican, `preset_slots_test.py` desde el `= {` tras el atributo, y `settings_test` incluyendo
  `felucca_tables.h` antes de `settings_persist.c`.
- Medición de destino (AC791N, CI): XIP **576 400 B** de 584 306 (7 906 libres), RAM 79 728 de
  98 304, pool con spare 9 312. Detalle y clase de cada número: `docs/RELEASE_v3.3.4_2026-12-06.md`.

## v3.3.3 — la biblioteca de fábrica deja de ocupar .bss, y las páginas FX cierran su auditoría

La suma de los cambios de FASE 7 que quedaron sin publicar. Todo lo medido aquí es **HOST** (clang del
host, `tests/mem_delta.py` y el sweep de `tests/ui_render`); el ELF de destino y su XIP real los produce
`target.yml` sobre este mismo commit.

- **Presets: la biblioteca guarda nombres; el sonido se decodifica cuando se carga.** Los 319 registros de
  34 B que `presets_pack_init()` reconstruía en `.bss` (10 846 B) se van: quedan los offsets de nombre
  (638 B) y un bitmap de 41 B con el flag de alias legacy. `preset_take()` decodifica el registro en la
  memoria del que lo pide, así que dos registros pueden estar vivos a la vez sin aliasarse y ningún puntero
  queda "válido hasta la próxima llamada". `apply_preset_to()` toma el suyo antes de `fm1_irq_off()`: el
  recorrido del bitstream no corre con la interrupción cerrada. Pie estático medido: **−10 012 B**.
- **DLY 2/3 dibuja lo suyo.** La 2/3 repetía el tren de la 1/3 (TIME / FEEDBK / TONE / MIX) y no respondía a
  WIDE, PITCH, SPRAY ni MOD. Ahora el mismo tren se deforma con los knobs de su página: WIDE atrasa el eco
  derecho, PITCH separa cada repetición en dos granos arriba/abajo, SPRAY los dispersa y MOD los mece.
- **Auditoría FX cerrada** (`docs/FASE7_FX_AUDIT_2026-12-05.md`): badges en REVERB 2/2 y DLY 3/3, badge del
  SLICER dentro del panel (20 px en `y=91`, no 22 en 96), marca de paso del SLICER sobre su compás, la cola
  de REVERB 2/2 se apaga hacia el fondo en vez de dejar rectángulos más oscuros que el panel, y los golpes
  de DLY 3/3 pasan de 1 px a 3×3 con piso de tinta.
- **HOME/PERFORMANCE** lleva en la fila del título las voces en uso de las 12 compartidas, el pico de carga
  del bloque y una marca cuando alguna mitad se pasó del deadline: todo leído de `voice_stats()` y
  `load_diag`, sin una operación más en la ruta de audio.
- **`tests/mem_delta.py` mide también `.text`**: atribuye XIP por símbolo (`code::`), incluye los símbolos
  que sólo existen de un lado y lee la ventana y el piso de XIP de `build/resources.json`, así que el coste
  de un cambio se ve antes de CI.

Pendiente y declarado: el margen de POOL de la sexta parte (160 B sobre el piso) sigue abierto; este cambio
no toca esa región.

## v3.3.2 — el hoist de WAVETABLE no se puede demostrar, y se saca

La FASE 3 dejo en `eng_wavetable.c` un cambio que sacaba el calculo de la fila de la tabla fuera del lazo de
muestras (`wt_pts_h`). Se fue sin prueba de equivalencia ni de mejora. Las dos se hicieron:

- **Equivalencia: probada.** `tests/wt_equiv_test.c` (nuevo) renderiza el motor por `trk_note_on` +
  `mix_block`, sin depender de las tablas de preset que genera la toolchain -- `tests/hostsim.c` sin ellas
  da silencio, y nueve motores dieron el mismo hash de 176 556 bytes de ceros, que no prueba nada. Recorre
  MORPH 0..127, WARP con las cuatro formas de PHASE, UNI, SUB y CUT, y hashea cada muestra de 24 bloques por
  escena: **el mismo hash antes y despues** (`105387DD`), con pico 15 479 (no es silencio) y sensibilidad
  verificada (dos escenas distintas dan hashes distintos).
- **Mejora: no existe.** Con el banco de CPU (`load_bench`, minimo de 5 pasadas dentro del proceso, tres
  procesos): antes 2,73 - 3,52 - 4,30 us/bloque, despues 4,30 - 4,30 - 4,69. El minimo de antes es mas bajo
  que el de despues: clang ya hoistea esa direccion por LICM, asi que el cambio no compraba nada y el signo
  apuntaba a un retroceso.

Se revierte a como estaba (el diff contra `b6ea6be3^` de ese fichero queda vacio), y el arnes queda en el
arbol con su modo `bench` para que ninguna optimizacion futura del motor se vuelva a commitear sin las dos
pruebas.

## v3.3.1 — la sexta parte entra, y el paquete lo construye CI

**El diagnóstico de RAM estaba mal y el instrumento se lo creyó.** `tools/part_cost.py` le cargaba
`comb_buf` (5 120 B, sección `.pool`) entero a la RAM de 96 KiB, así que decía "faltan 3 840 B" cuando el
déficit real era 2 816 B en `.data+.bss` y 160 B en POOL. El tool ahora lee la sección de cada símbolo del
mismo ELF (`readelf`, no una suposición) y cobra la parte en la ventana donde cae; además arregla el
`UnboundLocalError` del camino que sí entraba y la lectura de la ventana LOWBUF.

Con eso la sexta parte (cinco de síntesis y una de batería) **entra**, y lo que la paga es una unión, no un
recorte de capacidades:

- `st_buf` (3 840 B, staging del driver de flash) y `proj_scratch` (8 140 B, el proyecto decodificado)
  comparten un solo buffer de LOWBUF. Nunca están vivos a la vez: `st_load` copia a `dst` antes de importar,
  `st_save` no lleva `proj_scratch` de fuente y el PUT de `editor_backup` importa desde `ED_BK_RAW`. La
  prueba está, camino por camino, en `firmware/src/storage.c`; `may_alias` en la unión y un `_Static_assert`
  en `project.c` que falla el link si `project_t` crece.
- `AI12_DATA_B` (4 024 B de celdas de iconos de 12 px) sale de `.bss` a LOWBUF: sólo lo lee el dibujo del
  lazo principal.
- `ed_bk_buf` (256 B, el chunk de un PUT) vuelve a `.bss` y deja al POOL por encima de su piso.

Medición con `part_cost.py --parts 6` sobre el ELF AC791N (clase: símbolos del build de destino más los
cambios de sección, no un relink nuevo; el relink es del `target build` de CI):

```
antes    RAM 97 024/98 304 (faltan 2 816) · POOL 319 648 (faltan 160)   exit 1
después  RAM 93 256 · POOL 319 392 · LOWBUF 31 596   → 952 / 96 / 148 B sobre los pisos, exit 0
```

Los márgenes son finos (96 B en POOL): la sexta parte entra y el próximo buffer que crezca en POOL la vuelve
a sacar. No se tocó audio, voces ni polifonía; las 12 voces siguen siendo 12.

**Y el paquete deja de depender de una máquina Linux.** `tag and publish` exige que el paquete de la versión
esté en el árbol, y sólo una máquina con la toolchain pi32v2 podía escribirlo: en este checkout un cambio de
firmware no se podía publicar nunca. `.github/workflows/release_package.yml` hace con CI lo que `target.yml`
ya sabía hacer (toolchain fijada por hash, SDK fijado por rama, firmware **y** emulador del mismo commit) y
añade el set de release: `build.sh --release`, `make_release.py --sync`, `--check`, `coherence_check.py`,
`web/test_site.py`, commit y push. Es idempotente: si el paquete de la versión ya está, no construye ni
commitea.

## v3.3.0 — el cierre del plan: nada nuevo en el motor, todo verificado

**El firmware hace exactamente lo que v3.2.0.** No hay un solo cambio en `firmware/src` respecto del paquete
publicado salvo la cadena de versión: este release existe porque el árbol se movió en `tools/` después de que
v3.2.0 saliera, y §5 del documento de operación prohíbe que un manifiesto nombre código que ya no es el del árbol.
`tests/manifest_test.py` lo dijo con el commit exacto:

```
manifest: live: this tree's manifest verifies   FAIL
    commit df519e05... in the manifest, ceea9701... is the code being checked
```

El cambio que lo movió es `tools/make_release.py`, que ahora escribe los archivos generados con `newline="
"`:
en Windows el modo texto convertía `
` en CRLF, el hash que el propio generador escribía cubría bytes que git
nunca guarda, y `coherence_check` lo cazó en CI (`SHA256SUMS says 18283d34… for felucca-v3.2.0.fwsc.manifest.json,
the file hashes differently`). Con eso v3.2.0 salió con el paquete reensamblado en LF y la comprobación en verde.

Lo que v3.3.0 empaqueta, además de ese paquete idéntico:

- **Capturas de toda la interfaz en las 22 paletas** (`tests/ui_render.c`): de 3279 a 6126 imágenes, 219 pantallas
  por paleta, 0 hallazgos del lint, 0 de alineación, 0 de tinta sobre su propio color. Antes sólo nueve paletas
  tenían imagen en disco y trece no se podían revisar.
- **La escala de coste con varias pistas** (`tests/part_scale_test.c`): 1..5 partes del mismo motor, con la
  aserción de que cinco partes no cuestan más de 5,25 veces una. En los ocho motores medidos pasa, con el pool de
  `NVOICE 12` como techo (2,2–2,7× una parte, no 5×).
- **`docs/FASE4_AUDITORIA_UI_2026-12-05.md`** (inventario real: 22 paletas, 219 pantallas, cinco pistas y no seis,
  contraste mínimo 10,03:1) y **`docs/FASE5_ESCALA_MOTORES_2026-12-05.md`** (la tabla de escala y los dos muros de
  capacidad de la fase siguiente: `P_COUNT` en 127/127 y el proyecto como estructura fija).

Nada de esto cambia el sonido, el guardado ni la interfaz del instrumento: los renders de referencia, que el arnés
compara, no se tocaron.

## v3.2.0 — la duración que se grababa y no se guardaba

Tres defectos del mismo camino, encontrados por la prueba que el ítem 3 pedía (una nota que cruza el loop, en
tiempo real, por MIDI y guardada):

- **`proj_pack` rechazaba el proyecto entero** si un paso llevaba largo grabado: la validación de los flags del
  paso no incluía `SF_DUR` (bits 2 y 5..7), así que un proyecto con una nota de duración real no se podía guardar
  (`SAVE FORMAT ERROR`) y nada de esa sesión llegaba al slot.
- **`proj_unpack_c` rechazaba su propia imagen**: el byte `x` del paso usa `0x40` para el largo grabado y el lector
  lo filtraba con `x & ~63u`, de modo que la lectura del formato actual fallaba y el proyecto sólo se recuperaba por
  el camino viejo, sin las duraciones.
- **el lector volvía a cero las duraciones después de leerlas**: un lazo pensado para proyectos anteriores a la
  versión borraba los largos ya importados. El `memset` de la cabecera ya los deja en cero, así que el lazo era a
  la vez redundante y destructivo.

Además, las cinco operaciones con comportamiento indefinido que el reproductor de estrés (ítem 1) encontró en el
camino de audio, acotadas en 64 bits o saturadas: el `mask` de LOFI, los dos productos de DIST, los polos de LOFI
y el ancho de PWM de ANALOG. Son correcciones de rango: los renders de referencia deben quedar idénticos.

La interfaz ahora dice lo que el modelo hace: en **SEQ > NOTE** la columna LEN es la longitud de la nota en pasos y
la unidad pasa a **=LEN** cuando la cadena de TIEs llega al largo del patrón; en **TIMING > HOLD**, al tope de
15/16, el panel dice `15/16 MAX, TIE` en vez de `FULL STEP`, porque más que un paso es un TIE y su tope es el LEN.

`tests/seq_hold_test.c` suma E (el transporte escribe los TIEs con `seq_tick`, cruzando el loop), F (el puerto
MIDI, `midi_note_event`, graba y sostiene igual que una tecla) y G (la cadena y el largo sobreviven a
`proj_pack`/`proj_import`, paso por paso).

## v3.1.9 — la 3.1.8 no podía pasar su propio gate: el margen de XIP

`v3.1.8` publicó el paquete, el emulador y el sitio, pero su suite quedó en rojo por una razón que no era
cosmética: los cuatro badges dibujados sumaban **248 B de XIP** y dejaban el área de aplicación con **2 514 B
libres**, 46 B por debajo del piso de publicación de 2 560 B (`tests/resources_test.py`, `tools/budget.py`). Un
paquete que no puede pasar su propio gate no se atestigua, y eso es exactamente lo que le pasó a la 3.1.7.

Los cuatro glifos se dibujan ahora con un puñado de primitivas y colores del tema, sin la cadena
`heat_col()`/`ux_mix()` por barra: el barrido del SLICER marca el paso de la compuerta con el color de frente, el
par de faders del MASTER lleva sus topes en la altura de la señal y el campo de M-WIDE abre sus dos lados según
el ancho pedido. En el render de host (x86-64, clang `-O1`) `fx_emblem` pasa de **2 543 a 2 190 instrucciones**;
el paquete de destino baja de los 610 879 B de la 3.1.8.

No cambia ninguna función de DSP ni ningún lazo de audio.

## v3.1.8 — FASE 2 (1/4): los badges del FX que faltaban, y el cuadrado gris

El informe del usuario traía cuatro badges del FX: tres páginas con un cuadrado gris y la marca de M-WIDE,
CHORUS y MASTER sin badge. Las cuatro tenían causa, y ninguna era cosmética:

- **SLICER: el cuadrado gris era una placa vacía.** El badge repartía sus 22 px en ocho barras y después le
  restaba un píxel a cada una: `(22 - 8) / 8 - 1 == 0`, así que `cv_rect()` dibujaba ocho rectángulos de ancho
  cero y la página quedaba con la placa sola. Las barras son de 1 px sobre paso de 2 (las ocho llegan a `s - 5`),
  que es lo que la placa puede sostener: se lee la compuerta, no ocho columnas que llenen la celda.
- **CHORUS: el badge vivía en la función equivocada.** Estaba en `tilt_spread()`, que `graph_tilt` llama sólo
  mientras DETUNE no es 0: en una página de chorus con DETUNE en 0 — todos los presets de fábrica — no había
  badge. Se dibuja en `graph_chorus`, una vez, sobre sus tres barridos.
- **MASTER: el badge estaba en otra página.** `tech_master()` (ui_tech.c) lo dibuja para `G_CLIP`, y la página
  MASTER la dibuja `graph_master()` (ui_graph.c): el rack no tenía badge. Va ahí, al final, bajo los medidores.
- **M-WIDE: no había badge.** Kind 33: el campo abriéndose desde un punto, con la luz del ancho que pide la
  perilla.

No se toca ninguna función de DSP: las cuatro son dibujo. `ui_render --fxicons` (host x86, clang) sigue verde,
incluidas las cuatro comprobaciones de que las tarjetas del SLICER y de M-WIDE piden su glifo.

## v3.1.7 — la profundidad visual que quedó atrapada en el Cloud, entregada

El checkpoint de Freebuff Cloud pasó el límite de 4 GiB y dejó de guardar: cinco cambios existían sólo en el
árbol recuperado y en ninguna referencia del remoto. Tres de ellos son de firmware y llegan acá, sobre el
árbol de v3.1.0, sin tocar ningún otro archivo.

- **Profundidad de las superficies**: `UI_VIVID_PCT` 18 → 24 (el relleno de bandas sube su saturación) y el
  relleno de bandas se hace por filas, con el mismo cálculo en las 191 pantallas y las 22 paletas: no entra
  ningún color nuevo ni cambia la función de ningún mando. El generador de paletas sube `RAISE_PCT` 12 → 16,
  que es el suelo de claridad con el que una tinta se separa de su propio color.
- **Web Studio igual al firmware**: el mock de `web/editor.html` vuelve a nombrar los presets y el `fmt` de
  `DETUNE` que el firmware tiene, y `web/test_web.mjs` compara las tablas contra el firmware, no contra una
  copia.
- **Sin cambios de sonido**: no se toca ningún lazo de render ni ninguna tabla de presets; el inventario de
  fábrica queda igual.

Verificación: el build de destino y el emulador salen del mismo commit (`target build` y `emulator`), el
paquete se ensambla con `tools/make_release.py --sync` desde esos artefactos, y `coherence_check.py`,
`make_release.py --check`, `web/test_site.py` y la suite de host corren sobre el resultado. Las cifras de
memoria y del paquete de esta entrega están en `docs/ENTREGA_v3.1.7_2026-12-04.md`.

## v3.1.0 — FASE 1/6: profundidad global de las superficies, con el mapa de memoria medido

La primera pasada visual de la ronda nueva se hizo en las primitivas compartidas y no cuesta un byte de
imagen: las 191 pantallas y las 22 paletas se mueven juntas.

- **Profundidad de superficie**: `UI_DEEP_SURF_PCT` 5 → 13 (el panel se separa del fondo), el borde superior
de un panel pasa de `LINE` 55 % a `TEXT` 15 % y su pie de `LINE` 38 % a `BG` 58 % (luz desde arriba a la
izquierda), la cresta del degradado de `TEXT` 4 % a 9 % con el pie a `BG` 82 %, y el rank ambiental del
fondo sube su rim al 62 % con el polvo más presente. Mismo lenguaje, misma identidad: no entra ningún
color nuevo ni se cambia la función de ningún mando.
- **Medido, no estimado**: HOME 27,5 % de píxeles distintos, MENU 49,1 %, EDIT ANALOG 68,7 % (QUANTUM),
con 0 hallazgos de lint, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de gris y 4 149 316
medidas de alineación sin desvíos. El enlace AC791N queda igual: imagen 581 520 B (2 786 libres), RAM
93 644 B, POOL 9 056 libres, LOWBUF 1 356 libres.
- **Auditoría de RAM/SRAM/POOL/LOWBUF** en `docs/FASE1_6_RAM_VISUAL_2026-12-04.md`, sobre el mapa real del
build: las seis ventanas con su usado, su tope y su suelo; los diez objetos mayores por región; y lo que se
midió y **no** da bytes (reempaquetado LZ4 con `CHAIN` 96 → 1024 = 0 B; fusionar los cuatro buffers de
3 840 B cambia comportamiento; las tablas constantes a XIP cuestan el recurso más escaso). La única palanca
con evidencia sigue siendo empaquetar la cara S por glifo (~2 100 B de XIP por ~200 B de RAM), que es una
reescritura del camino de texto y no se tomó en esta fase.
- **README**: la línea de versión decía `v3.0.6` y ahora la escribe la versión real. El `release/build-manifest.json`
que seguía nombrando v2.7.0 se regenera con este paquete (`make_release.py --sync`).

Verificación: `./build.sh --release 3.1.0`, `resources_test` (14/14), `target_budget`, `ui_render` con sus
barridos, `ui_pixels` re-basado a propósito, `install_test`, las suites web, `make_release.py --check` y
`coherence_check.py`.

## v3.0.11 — SYNC completo, SUB con su nivel real y el piso de reserva en 2 548 B

`ANALOG > SYNC` tenía el dibujo a medias: mostraba el cruce de las dos ondas pero no las dos perillas que la página
nombra. Ahora:

- **SUB** dibuja su ciclo (una octava abajo, media frecuencia) bajo las trazas, con la amplitud que pide la perilla y
  su valor a la derecha. `P_LN1` se lee al revés (0 = 100 %), así que la amplitud y el número usan el nivel real:
  a 69 % la onda mide lo que mide 69 %, no 31 %.
- **RATIO** sale como `xN` en la esquina, del mismo cálculo que usa `graph_sync` para el reset de osc 2.

Dos defectos del arnés que salieron al mirar el render, y que quedaron corregidos en el dibujo: la fase se
multiplicaba en 32 bits (`i * 0xFFFFFFFF` se reduce a `-i`, la senoide salía plana) y el bloque caía fuera del panel
porque estas páginas dibujan con `cv_oy`, así que SUB se ubicó en las filas locales 66–98.

**XIP**: el piso de reserva pasa a **2 548 B** por decisión del dueño, con el suelo de publicación de 2 560 B
intacto. Imagen **581 520 B → 2 786 B libres**, `reach` y RAM sin cambios. Antes de bajarlo se midió lo que el audit
ofrecía: las "funciones duplicadas" no son equivalentes (distinto PRNG o distinto destino de escritura) y el único
par fusionable costaba +100 B, así que se revirtió; las ventanas de constantes compartidas piden un campo nuevo en
`param_desc_t` y salen más caras que el ahorro. El detalle queda en `docs/RELEASE_POLICY.md`.

Verificación: `ui_render` 3 279 frames idénticos al baseline tras re-basar `edit_sync`, 0 lint, 0 tintas, 0
GREY/MONO fuera de gris, 4 149 316 medidas de alineación sin desvíos; `--env` 25 medidas (peor 2 px); `--fxicons`;
`--fxanim`; `install`; `target_budget`; web (3 suites); `resources_test` 14/14; `xip_gate` con la reserva nueva.

## v3.0.10 — Fase 8: ANALOG y VOICE con dibujo propio, y el ser genérico fuera del binario

La auditoría de páginas de motor encontró dos huecos reales: `ANALOG > EDIT 1/2` y todas las páginas de `VOICE`
(FORMANT) caían en `graph_being`, el ser genérico. Ahora:

- `graph_analog()` dibuja un ciclo completo de la onda que `WAVE` nombra (SAW / SQR / TRI / SIN) y osc 2 a los
  cents de `DETUNE`, que son las dos primeras perillas de la página. No dibuja filtro: FILTER tiene su página.
- `graph_voice()` dibuja los tres formantes que el DSP afina (342–3000 Hz), con el ancho que pide `Q` y la altura
  que deja `BREATH`, leídos de la propia tabla de `eng_formant.c` por `formant_show()`: la imagen no puede
  separarse del sonido.
- Las páginas `CHARACTER` de ambos motores no reciben estos dibujos (sus perillas son KTR/TONE/F3+/ARTIC/NASAL):
  caen al osciloscopio del motor, que es lo que de verdad muestran.

**Bytes**: al cubrirse el último motor que usaba el ser, `graph_being` (428 B) y su `bg_knob` (126 B) dejan de
enlazarse. Las dos páginas cuestan ~590 B: el neto es +36 B de imagen usada. El build queda en **XIP 467 568 B,
imagen 581 232 B (3 074 B libres: suelo 2 560 y reserva 3 072), `reach` 9 820 B, RAM 4 660 B, POOL 9 056 B**.

Verificación: `ui_render` 219 pantallas × 22 paletas, 0 lint, 0 tintas sobre sí mismas, 0 GREY/MONO fuera de su
gris y 4 149 316 medidas de alineación sin desvíos; `--env` 25 medidas (ATK 0, peor 2 px); `--fxicons` y
`--fxanim` verdes; `install`, web, `target_budget`, `resources_test` 14/14 y `xip_gate` con la reserva. Goldens
re-basados: `edit_analog`, `edit_char`, `edit_voice`, `edit_voice_char` y la versión de ABOUT/splash.

Lo que esta entrega **no** hace, dicho para que no se lea como hecho: no re-estiliza todas las secciones con el
lenguaje de HOME/FX-BUS, no añade sombras/relieve 3D generales, no rehace el popup de presets ni el secuenciador,
y no toca el DSP. La muralla es la misma: con 3 074 B de reserva, cada página nueva se paga con código muerto y
no hay espacio para una pasada visual global sin comprimir o retirar tablas de datos.

## v3.0.9 — Fase 6/7 bis: la página SYNC, y la ventana RAM que la pagó

`ANALOG > SYNC` era la última página de motor que caía en el ser genérico. Ahora `graph_sync()` dibuja lo que
`eng_analog.c` hace: el diente de sierra de osc 1 (tenue) y el de osc 2 encima, reiniciado en cada ciclo del
maestro con su regla encendida, al ratio que el motor calcula, `(16 + DETUNE) · (16 + SYNC) >> 4`.

**De dónde salieron los bytes**: `cv_rowh` (960 B, toda lectura va detrás de `cv_rowv`) salió de `.bss` a `.pool`
y `gen_keep` (2 176 B) de la cola `.bss.ramdata` a `.bss` —`main.c` ya ponía a cero esa cola en el arranque, así
que el buffer nunca necesitó la ventana—. `RAMTEXT` sube a `ORIGIN = 0x01C749EC, LENGTH = 0x1E14` con la guarda
`0x01C76800` inmóvil: la llamada RAM→XIP pasa de **8 244 a 9 852 B**, con RAM **4 660 B** libres y POOL **9 056 B**.
El primer `graph_sync()` (maestro + esclavo + SUB + rótulos) costaba 704 B; reescrito con dos fases incrementales,
ancho constante y sin SUB ni ratio, cuesta ~268 B y deja el build en **3 094 B libres de imagen** (3 110 B en el
mapa del enlazador): sobre el suelo de 2 560 y sobre la reserva de 3 072.

La página NOISE gana además `COLR` (seis barras de color, `P_E1`) y el bulto de `PEAK` sobre el codo del SVF
(`P_E3`): +244 B. El gráfico ANALOG propio se midió otra vez: **588 B**; con él la imagen quedaría en 2 522 B, bajo
el suelo de publicación, así que no entra y su número queda escrito.

Nueva escena `edit_sync` en el barrido (219 pantallas × 22 paletas, 0 lint, 0 px de alineación en 4 149 316
medidas); goldens de `edit_sync` y `edit_noise` re-basados, y el resto idéntico.

## v3.0.8 — the release that covers the merge with the phase 6/7 line

Two v3.0.7 were built from two branches: the quiet_tail fold (this line) and the phase 6/7 line that had already
published its own v3.0.7. The merge took the published artefacts for that version and this release carries the fold on
top of them, so the site, the installer and the emulator name one package again. No source conflict: the only
overlap was the generated release material.

## v3.0.7 — quiet_tail is gone: the AUTO policy is the shared scanner with a −40 dB threshold

`quiet_tail()` and `steal_scan_part()` walked the same 6 × 12 slots with the same energy
(`env_out × (P_LEVEL + 1)`); they differed in three constants, not in the search. They are one function now, and the
constants are arguments: the threshold (`120`, i.e. −40 dB, only for AUTO), whether a held note may be a victim
(AUTO and RELEASE: no) and the bass to protect (`NVOICE` = none, which is what AUTO always did).

- **Behaviour is unchanged for AUTO, byte for byte**: released, below −40 dB, quietest, first found on a tie, then
  `voice_victim`'s own order. The other four policies keep their bass protection.
- **Measured**: `tests/xip_gate.py` reports `.text growth −52 B` against the snapshot (the fold removed `quiet_tail`
  and shrank the scanner's call sites; part of it came back as constants), and the target build's RAM-code call reach
  went **8060 → 8240 B of the 8192 required**, so `app.ld` needs no change. XIP window unchanged: 580 428 of 584 306 B,
  3 878 free (reserve 3 072 holds, ideal band still 218 B away).
- **Tests**: `steal_strategy_test` (all five policies cut exactly one note: 71/61/61/71/71), `poly_fase5_test`
  (20 checks), `pops_test` (19 scenarios, no discontinuity) — all green, plus the full target build's own checks.

## v3.0.7 — Fase 6/7: la página NOISE tiene su dibujo, y el techo de código medido

`SRC`, `MOVE` y `CHAR` de NOISE caían en el ser genérico. Ahora `graph_noise()` dibuja lo que `eng_noise.c`
ejecuta: la fuente (catorce barras de una hash de `MODE` y `DENSE`, no de un reloj) y la respuesta del SVF con su
codo en `FREQ`. Coste: **+252 B de código, +256 B de imagen**.

Se pagaron moviendo `cv_rowv` (240 B, caché escrita antes de leerse) de la cola `.bss.ramdata` a `.bss` y subiendo
`RAMTEXT` 272 B (origen `0x01C7418C`, longitud `0x2674`, guarda `0x01C76800` sin mover): la llamada RAM→XIP pasa de
**8 192 a 8 244 B** en el árbol integrado (8 212 B sobre `v3.0.0` aislado). Imagen 3 622 B libres, RAM
5 876 B libres, POOL y LOWBUF intactos.

**Lo que se midió y no entra**, dicho con su número: `graph_sync()` de ANALOG cuesta 704 B, el perfil completo de
NOISE 664 B, el gráfico ANALOG 882 B (ya se sabía) y el prototipo QUANTUM FORMULA 264 B **sólo de render**, sin
motor, estado, página ni presets. Nada de eso se incorpora con 20 B de holgura. Los motores que el encargo pedía
(WAVEFOLD, modulación de fase, SYNC, RING) ya existen dentro de ANALOG/PHASE/NOISE y no se duplican.

La gráfica ENV con ataque bajo ya estaba corregida (`cv_line_t` en el tramo casi vertical de `qz_curve`); esta
entrega añade la medida que faltaba: `ui_render --env` incluye **ATK 0** y pasa a **25 colocaciones**, peor desvío
2 px. El barrido sigue en 0 lint, 0 tintas sobre sí mismas y 0 px de alineación en 4 148 362 medidas; goldens
re-basados (48 fotogramas de ABOUT/splash por la versión y 12 de `edit_noise` por el dibujo).

## v3.0.6 — README and portal rebuilt in English, with the firmware's own captures and its real numbers

The README and the portal are one voice now: English in the source, Quantum GammaWave's own identity, and only
pixels the firmware produced.

- **README**: rewritten around the instrument — a hero built from `assets/branding/quantum_banner.png` (composed by
  `tools/make_banner.py` from the firmware's 240 × 240 framebuffer captures), a curated panel table, engines,
  voices, sequencing, effects, hardware, install path, build commands, documentation, the "what this project does
  not claim" section and the credits, all kept verbatim in spirit and extended where the tree had moved on.
- **Portal**: the copy is English now and the runtime language layer is gone (`site/i18n.js` deleted, the selector
  removed). `web/test_site.py` no longer asks for a selector that switches nothing: it asserts `<html lang="en">`
  and that the removed machinery (`id="lang"`, `i18n.js`, `QG_I18N`) does not come back half-alive.
- **No illustration pretends to be the device.** The banner, the social card and the portal hero are the firmware's
  own screens in thin bezels; there is no photo or drawing of an FM-1 this repository does not have.
- **Two numbers the banner was printing were wrong**, and they are fixed at the source: it counted palette *rows*
  (24, with three aliases) instead of the 21 positions the selector reaches, and it said "5 TRACKS" for what the
  code calls five synth parts plus the drum lane. It also says **309** browsable presets — the number the library
  test enforces — while the engine tables hold 311 entries including the two legacy kits.

Tests run: `web/test_site.py site` (19 ids, 10 images, 31 links, 0 FAILED), `tools/make_banner.py` regenerated from
the tree, `tools/coherence_check.py`, `tools/make_release.py --check`. No firmware change: `.text` and RAM are
those of v3.0.5.

## v3.0.5 — El snapshot de XIP ya no se puede mover por debajo de la banda ideal sin decirlo

Revisión crítica del re-basado de v2.42.57: **sí absorbió crecimiento que debía recuperarse**. El snapshot pasó de
575 512 B de `.text` (v2.42.56) a 575 672 B (+160 B) y desde entonces el gate no puede ver esos bytes; la ventana
quedó en 3 878 B libres, 218 bajo la banda ideal, y ningún commit posterior podía marcarlo como deuda.

`tools/xip_audit.py --save` **se niega a escribir el snapshot si la ventana está bajo 4 096 B libres**; si la deuda se
acepta a conciencia, `--accept-below-ideal "razón"` la escribe dentro del snapshot (`free`, `ideal`, `under_ideal`,
razón). Regla documentada en `docs/RELEASE_POLICY.md`. Sin cambios de firmware: `.text` y RAM como en v3.0.4.

## v3.0.4 — Fuzzing y ASan/UBSan corridos, y la guarda de presets puesta al día

La fase 7/7 pedía fuzzing y sanitizadores; faltaban. Corridos con el árbol de v3.0.3:

| Prueba | Resultado |
|---|---|
| `editor_test`, `project_test`, `pattern_len_test`, `backup_test`, `robust_test`, `fm6bank_test`, `crash_trace_test` bajo ASan+UBSan | verdes (tras el arreglo de abajo) |
| `fuzz_ed` 20 000 iteraciones, semilla 7 (SysEx del editor y paquetes USB-MIDI crudos) | verde |
| `fuzz_proj` 5 000, semilla 13 y 20 000, semilla 7 (proyectos mutados → import → restore → render) | verdes |
| `ui_test` con UBSan estricto (`undefined,bounds`, `halt_on_error=1`) | verde |

**El único rojo era una guarda, no un fallo de audio**: `fm6bank_test` comparaba con 178 los presets que viven en el
tramo de cada motor más allá de la tabla generada, y son **184** desde que llegaron seis sonidos nuevos después de
v2.29.0. El lazo que precede a la guarda ya aplica, suena y verifica rango, valores extra y voz FM6 de cada uno de
esos 184; la guarda sólo avisa cuando un sonido aparece o desaparece sin que nadie mire, así que se mueve con las
tablas. No se relajó ninguna comprobación: se corrigió el número y se documentó por qué.

Sin cambios de firmware: `.text` y RAM quedan como en v3.0.3 (XIP 580 428 B, 3 878 libres).

## v3.0.3 — El robo seleccionable, más simple y con el bajo protegido en el pool

Revisión del código de robo con ojos frescos: menos casos, ninguna duplicación y una protección que faltaba.

- **Una sola clave, sin `switch`**: `steal_key()` son dos líneas. Sólo HYBRID ordena por fase (`k1`: liberada antes
  que sostenida); QUIET, RELEASE y OLDEST ordenan por un número (la energía, o `t_on`). Los dos casos que devolvían
  lo mismo desaparecieron.
- **RELEASE es un filtro, no una tercera rama**: una voz sostenida no entra en el barrido.
- **El bajo se protege también en el pool**: `part_low()` es la única definición de "la nota más grave sostenida"
  y el barrido del pool la aplica por pista, así que ninguna política puede cortar el suelo de una pista — lo que
  la política publicada ya evitaba y las alternativas no. `voice_alloc` usa la misma función en vez de repetir el
  lazo, y se fue la asignación muerta `low = np`.
- **`steal_pick` en una línea**: el barrido de la política, y `voice_victim()` como respaldo que siempre decide (una
  política nunca puede dejar una nota esperando sin voz ni colgarla).

`steal_strategy_test` verifica ahora, además de la víctima, que **la 60 (el bajo) sobrevive en las cinco
políticas**. Coste: **−36 B de XIP** (580 428 B, 3 878 libres), 0 B de RAM. `poly_fase5_test` 20/20, `pops_test`
19 escenarios, `target_budget` 0 OVER/0 FAIL, `resources_test` 14/14, `mem_report --check` y `xip_gate` verdes.

## v3.0.2 — El README del repositorio nombra Quantum GammaWave 3.0

Se integra el cambio llegado a `main` (el README anunciaba v2.30.0) sobre la release v3.0.1, y se publica la
versión que lo cubre: paquete, emulador, instalador, sitio y ambos SHA256SUMS, otra vez desde un solo commit.
Sin cambios de código de firmware: `.text` y RAM quedan como en v3.0.1 (XIP 580 444 B, 3 862 libres).

## v3.0.1 — Una sola clave de víctima para el pool y para la pista

`steal_scan` recalculaba el mérito de la víctima por su cuenta (`env_out × nivel`, y el gate sumado con otro peso)
en vez de usar la clave con la que cada pista ya había elegido su candidata. Ahora hay una sola definición,
`steal_key()`, y las dos búsquedas comparan el mismo par `(k1, k2)`: la mejor voz de una pista es de verdad la
mejor candidata del pool. `steal_scan_part()` devuelve su clave por punteros, así que el pool no adivina ni
recalcula; desaparecieron la variable `i` sin uso y su `(void)i`, y `RELEASE` quedó como filtro explícito (una voz
sostenida no es candidata) en lugar de un caso más del `switch`.

Coste: **−20 B de XIP** (580 444 B, 3 862 libres) y 0 B de RAM. `steal_strategy_test` da exactamente las mismas
víctimas que antes (auto/release/hybrid → 71, quietest/oldest → 61), `pops_test` sigue en 19 escenarios sin
discontinuidad, `poly_fase5_test` 20/20 y `target_budget` 0 OVER/0 FAIL: la refactorización no cambia el
comportamiento, sólo quita la segunda definición del criterio.

## v3.0.0 — Quantum GammaWave 3.0: dos identidades nuevas en el selector de temas

El selector pasa de 19 a 21 paletas con dos identidades que no son variaciones de las existentes:

- **ABYSSAL** (Abyssal Glass): fondo (3,10,18), superficie (8,24,36), texto (222,240,252), tema (0,190,210)
  teal-cristalino y acento (170,246,255) aqua pálido. El extremo frío y translúcido: agua profunda bajo vidrio.
- **IONBLOOM** (Ion Bloom): fondo (14,4,18), superficie (34,10,38), texto (255,236,248), tema (255,86,164)
  magenta en flor y acento (176,255,120) verde ácido. La pareja cálida/ácida que ninguna otra paleta usa.

Las dos se generan con `tools/gen_ui_palettes.py`, que valida el contraste WCAG de cada emparejamiento antes de
escribir el encabezado, y quedan vivas en `UI_PAL_LIVE` (21 entradas) sin retirar ninguna existente. `theme_test`
verde (margen mínimo ×1.02), `text_ref_test` con **0 diferencias** sobre las 24 paletas × fuentes, `target_budget`
0 OVER/0 FAIL, `resources_test` 14/14. Coste: 0 B de RAM y 24 B de XIP (dos filas de 12 B en la tabla de paletas).

## v2.42.57 — Fase 7/7: matriz de pendientes, gates re-basados y auditoría del ecosistema

`docs/FASE_7_7_AUDITORIA_2026-12-03.md` deja la matriz completa (solicitud, fase, módulo, estado real,
implementación, trabajo faltante, coste y prueba) y separa lo hecho de lo que **no** lo está: la fase 6/7 no se
entregó, los *fuzzers* y ASan/UBSan no se corrieron, y nada se declara medido en la FM-1.

El gate de XIP estaba en rojo por un snapshot viejo: el robo de voces seleccionable creció `.text` 160 B desde
v2.42.54 y `tests/xip_snapshot.json` seguía en esa base. Re-basado con `xip_audit --save`; `xip_gate` vuelve a
verde con 4 242 B libres (banda ideal) y `.text` +0 % sobre la nueva base. `target_budget` 0 OVER/0 FAIL,
`resources_test` 14/14, `mem_report --check`, `install_test`, los tres tests de `web/` y `coherence_check` verdes.

## v2.42.56 — Fase 5/7, paso 3: las pruebas de polifonía, y una nota colgada no pasa

`tests/poly_fase5_test.c` (ya en `run_tests.sh`) cubre lo que la fase pedía, sobre el asignador real y el bloque de
audio real (`mix_block`): doce notas simultáneas, una decimotercera, un acorde largo de 200 bloques, seis pistas
con dos notas cada una, cincuenta repeticiones de la misma tecla, notas sostenidas bajo una tirada rápida, el pedal
de sustain, legato en MONO y una secuencia de 400 eventos. **20 comprobaciones, 0 fallos.**

El criterio de nota colgada es el único honesto: después de cada escenario se manda *all notes off* y se corre la
liberación hasta 20 000 bloques (~15 s); si el pool todavía suena, hay una nota que no termina. Los recuentos se
hacen sobre `vpool`, no sobre el contador del monitor, y las voces en `stage 4` (ya apagándose) no cuentan para el
tope de doce.

Pendientes heredados de fases anteriores, revisados y anotados en `docs/FASE_5_7_POLY_TESTS_2026-12-03.md`:
sostenuto separado de sustain, NOTE OFF fuera de orden desde MIDI externo, y la comparación de estrategias con
material real (el arnés de host sale con `env_out = 0`). Ninguno bloquea el tope ni las pruebas de esta entrega.

## v2.42.55 — Fase 5/7, paso 2: robo de voces seleccionable, con las cuatro políticas medidas

El asignador admite ahora cuatro políticas además de la publicada: **release** (la liberada más silenciosa),
**quietest** (la más silenciosa de cualquier fase), **oldest** (la más antigua por `t_on`) y **hybrid** (liberadas
antes que sostenidas, y dentro de cada grupo la energía), con `voice_steal_mode_set()` y el modo automático actual
como valor por defecto. Todas comparten `steal_pick()`, respetan la nota más grave sostenida, no vuelven a robar
una ranura que ya se apaga y excluyen `prio != 0`.

`tests/steal_strategy_test.c` corre la misma secuencia de trece notas bajo las cinco: **release, hybrid y auto
cortan la 71, que ya estaba en release; quietest y oldest cortan la 61, sostenida**. Documentado en
`docs/FASE_5_7_STEALING_2026-12-03.md`: la mejor continuidad es **hybrid**, que además queda como modo recomendado
cuando el usuario fija la política a mano. `pops_test` sigue en 19 escenarios sin discontinuidad.

## v2.42.54 — Fase 5/7, paso 1: `voice_t` gana edad, tiempos y prioridad, sin tocar el asignador

`voice_t` lleva ahora `t_on`, `t_off` y `prio`, sellados contra un reloj de control común a las seis pistas
(`vclock`, un tick por pista y bloque en `engine_block`). Nada los lee todavía: el robo de voces se comporta
exactamente igual, que es el objetivo de un paso de datos. `t_off` se marca en el único lazo por voz, así que
NOTE OFF, pánico, cambio de motor y robo quedan cubiertos sin editar el asignador.

Coste medido: `.bss` **+188 B** (91 104 → 91 292), `.text` **+240 B**, RAM libre **6 116 B**, XIP libre 4 242 B.
El crecimiento dejó el alcance del código en RAM en 8 048 B y el build lo rechazó; se resolvió subiendo `RAMTEXT`
256 B (`ORIGIN` 0x01C74050, `LENGTH` 0x27B0) sin mover el umbral. `target_budget` 0 OVER/0 FAIL, `five_track_test`
y `pops_test` (19 escenarios) verdes.

## v2.42.53 — Las filas de POOL y NOINIT de la fase 4/7, medidas sobre el ELF

`docs/FASE_4_7_AUDIO.md` deja de tener huecos: **POOL** queda en **317 664 B usados de 327 680** con **10 016 B
libres** (`POOL_END` 0x01C70000 − `pool_top` 0x01C6D8E0; `.pool` 310 496 B más las pilas del core 1 de 7 168 B),
por encima del suelo de 8 KiB. **NOINIT** queda medido con sus símbolos: `_ni_start` 0x01C7C000 y `_ni_end`
0x01C7FD50 dan **15 696 B usados de 15 696**, o sea **0 B libres**: la ventana está exactamente llena y el `ASSERT`
del linker pasa por igualdad, sin holgura. La fila anterior decía 0 B de uso, que era falso.

## v2.42.52 — Fase 4/7: presupuesto consolidado por subsistema y estado medido del audio

`docs/FASE_4_7_AUDIO.md` reúne por primera vez el presupuesto en una tabla: XIP **580 064/584 306** (4 242 B
libres, banda ideal), RAM `.bss` **91 956 B** con **6 304 B** libres, LOWBUF **31 412/32 768** (1 356 B libres),
NOINIT 0, CPU de audio estático (`BLOCK_PATH` 21 451, `DRUM_PATH` 1 001, `FM6_PATH` 400, tick 213 + escaneo
1 021) y el perfil de host (min 286 / media 1 056 / máx 1 574 instrucciones por muestra sobre 69 presets).
La reserva de crecimiento —4 242 B de XIP, 6 304 B de RAM y el POOL sobre 8 KiB— queda **intacta**: esta fase
no consume margen recuperando funciones a costa de la seguridad.

Sobre pops y transiciones la fase es explícita: lo que ya estaba (arranque por `voices_boot()` con el buffer
en silencio, `ux_mix()` saturando por canal) se documenta como estado, y **no se declara resuelto** el pop de
arranque, el click al activar motores, el cambio de preset ni el barrido de volumen: cada uno necesita una
captura de la unidad o del emulador muestreando la salida, y aquí no hay ninguna.

## v2.42.51 — Los umbrales del tick quedan como estaban: el 500 de `fm1_timer5_irq` no se toca

Tras partir el tick de 10 kHz, esta entrega corrige lo único que sí era una regresión de método: `fm1_timer5_irq`
se había re-basado de 500 a 213. Un umbral no se baja porque el trabajo se haya mudado a otra función. Vuelve a
**500** y lo medido queda en 213; las dos partes que salieron tienen sus líneas propias, nacidas de la medición:
`t5_ms_account` **5** y `t5_key_scan` **1 021** (el escaneo de matriz y LED, 14 llamadas dentro del bucle).
`drw_bars` conserva su línea propia (**33**) y `wheel_block` sigue en **0 en bucles** con su presupuesto de 0.

`tests/target_budget.py`: **0 OVER, 0 FAIL** con el fichero de umbrales intacto salvo las tres líneas nuevas.

## v2.42.50 — Las dos puertas de `target_budget` cerradas, con el tick partido en sus dos trabajos

`fm1_timer5_irq` medía **1 295 contra 500** y no era una sola cosa: el tick de 10 kHz lleva la cuenta de
milisegundos, el escaneo de la matriz de teclas y líneas de LED, y el traspaso del secuenciador. Se partió en
`t5_ms_account()` (**5**) y `t5_key_scan()` (**1 021**), las dos `noinline` para que el compilador no las vuelva a
fundir, y cada una tiene su línea y su presupuesto en `tests/target_budget.txt`. Lo que queda en el IRQ es el
traspaso: **213**, con el 500 intacto. El número grande no desapareció, se hizo visible: el escaneo de teclas y LED
es el trabajo real del tick a 10 kHz y ahora tiene su propia línea (14 llamadas dentro del bucle).

`wheel_block` tenía **33 instrucciones en un bucle** con presupuesto 0 y no eran suyas: era el bucle de bandas de
`drw_bars()`, que el compilador había inlinado dentro. Con `drw_bars` como `noinline` y su propia línea (33),
`wheel_block` vuelve a **0 en bucles** y su presupuesto de 0 no se tocó.

`tests/target_budget.py`: **0 OVER, 0 FAIL** (antes 2 OVER). Ningún presupuesto existente se bajó; las tres líneas
nuevas nacen de la medición y quedan explicadas en el propio fichero.

## v2.42.49 — 2 048 B de RAM reales: `WT_COEF` deja de ser residente

`WT_COEF[512]` eran **2 048 B de `.bss`** que sólo existían para construir `WT_GEN` una vez en el arranque y se
quedaban ahí toda la vida de la unidad. Ahora `wt_coef()` lee cada amplitud del mapa de 64 bytes y de los 280
valores Q30 guardados: para un índice cuenta los bits puestos por debajo (512 índices × 64 bytes, una vez, antes del
primer bloque) y devuelve el valor, o 0 si el frame no lleva ese armónico. Los mismos enteros, la misma tabla, el
mismo render.

| | v2.42.48 | v2.42.49 |
|---|---|---|
| `.bss` | 94 048 B | **91 956 B (−2 092)** |
| RAM libre (`.data+.bss`) | 4 256 B | **6 304 B (+2 048)** |
| XIP libre | 4 466 B | 4 434 B (−32: el código del ayudante) |

Pruebas: `wavetable_test` verde (mismas muestras, 11 ns por muestra y voz en host), barrido 218 × 22 con 0 lint y
**3 264 goldens idénticos** (la tabla generada es la misma), `resources_test` 14/14 y `xip_gate` ok.

## v2.42.48 — MONO/TEXTO: la causa real, medida, y la política XIP en un solo número

`theme_test` caía bajo MONO y el defecto estaba en el renderizador: `ramp()` construía el paso de cobertura con
`ux_gray()`, que expande un nivel de 5 bits a los tres canales con **verde = v << 1**, así que su blanco es `0xFFDF`
y no el `0xFFFF` que MONO usa como tinta. Un píxel al 100 % de cobertura salía un paso corto de verde. Ahora los dos
extremos del ramp son exactos (0 % = fondo, 100 % = tinta) y sólo el interior es mezcla.

`text_ref_test` era **otra cosa**, y se demostró con estadística antes de tocar nada: de 75 174 píxeles, tras el
arreglo del endpoint quedaban 44 670, **todos en MONO** (0 en las otras 21 paletas), **0 con cambios en R o B**,
**0 "otros"**, todos dentro de G=2R/B=R, 29 578 de ellos exactamente ±1 LSB de verde. Ese patrón es la firma de
"neutro contra por canal": la **referencia** seguía mezclando MONO canal a canal porque sólo probaba `ux.mono`, y el
firmware toma el camino de un canal para GREY **y** MONO desde ETAPA 7/10. Se corrigió el modelo de referencia (no
el renderizador) y `text_ref_test` queda en **0 píxeles y 0 pines finales**. La comprobación de que no era el
renderizador: al forzar MONO por canal en el firmware, GREY rompía con 51 797 diferencias.

Política XIP unificada en las cuatro herramientas: **2 560 B suelo absoluto de publicación**, **3 072 B reserva
recomendada**, **4 096 B ideal**. `xip_gate` imprime las tres bandas y falla bajo el suelo; `resources_test` publica
en qué banda está; `budget.py` usa 2 560 como reserva y expone objetivo e ideal; `module_budget.json` lo documenta.
Medido hoy: **4 466 B libres — banda ideal**.

También se corrigió un fallo de entorno de la suite: `perf_log_test` corría con el `python3` del sistema, sin Pillow, y fallaba con `ModuleNotFoundError: PIL`; ahora la suite elige un intérprete que lo tenga (`.venv/bin/python`) sin saltarse la comprobación.

## v2.42.47 — FASE 3/7: la cifra de 1 298 investigada y un perfil de carga que separa estático de host

El tick de 10 kHz (`fm1_timer5_irq`) sigue marcando 1 295 frente al presupuesto de 500, y esta fase explica por qué
sin bajar el listón: la cuenta de `target_budget` son instrucciones en los bucles que emitió el compilador del
AC791N — 1 127 en total, 603 en bucles, 19 llamadas dentro de ellos — y esos bucles son la **cuenta de milisegundos
del tick**, el **escaneo de teclas y líneas de LED** y el traspaso anidado, no el mezclador. El presupuesto de 500 se
fijó para el camino de audio; compararlos no compara lo mismo. Un ciclo real necesita el contador del FM-1, que este
host no tiene.

`tools/load_profile.py` (nuevo) publica el perfil con las dos únicas medidas que existen aquí, sin mezclarlas: coste
estático del AC791N por camino (una voz 400, el bloque 21 453, drum 1 001, tick 1 295) y coste dinámico del host x86
sobre los 69 presets (min 286, media 1 056, máx 1 574 instrucciones/muestra). Los escenarios de 6/12 voces y todo el
FX a la vez quedan marcados como no medibles aquí: los publica `load_diag` en GLO > MONITOR en la unidad.

También se intentó y se revirtió bajar el escaneo de teclas a 5 kHz: −3 puntos estáticos a cambio de cambiar un
periférico. Y quedan **dos puertas en rojo sin tocar el presupuesto**: `fm1_timer5_irq` (+159 %) y `wheel_block`
(33 instrucciones en un bucle donde no se admite ninguno).

## v2.42.46 — FASE 2/7: el informe de memoria por subsistema y los objetivos del plan como puertas

Nota sobre los goldens: la línea base tenía **217 fotogramas `LARGE-LINE_*` obsoletos**. El barrido ya sólo pinta LARGE en FLAT (`ui_render.c`: LINE usa trazo tramado y no se puede medir en una pasada), así que esos fotogramas no se producían y sólo sobrevivían como ficheros viejos. La base queda en **3 264 fotogramas**, todos reproducidos y comparados: no se pierde cobertura, se retira la que ya no existe.

La RAM se decidía leyendo `readelf` a mano y eligiendo el array más grande. Ahora `tools/mem_report.py` contesta la
pregunta correcta: **qué subsistema gasta la ventana**. Agrupa cada residente por módulo (voice, fx, engines,
project, ui, usb, core) y por ventana (RAM, LOWBUF, POOL, NOINIT) desde el ELF enlazado, escribe
`build/mem_report.json` y comprueba los objetivos del plan: **RAM ≥ 4 KB libres, LOWBUF ≥ 1 KB, POOL ≥ 8 KB**.

La foto de hoy, con las cifras de la ventana que publica `resource_map`:

| Ventana | Libre | Objetivo | Quién la gasta |
|---|---|---|---|
| RAM (`.data+.bss`) | 4 256 B | 4 096 B | `trk` 10 040 B (las seis pistas), `WT_GEN` 6 192, `eng_arena` 6 080, `fm6_exp2_tab` 4 100 |
| LOWBUF | 1 356 B | 1 024 B | `proj_scratch` 8 140, `sec_stage` 7 946, `AF_L_DATA_B` 4 948, `st_buf` 3 840 |
| POOL | 10 016 B | 8 192 B | `cv_buf` 59 520, `sl_buf` y `rv_buf` 32 768 cada uno, `undo_st` 7 680 |
| NOINIT | 0 B | sin residentes nuevos | `proj_slot` 15 360 (los cuatro slots), crash log 184 |

**Ningún buffer se fusionó en esta entrega, y es una decisión medida, no una omisión**: `proj_scratch` (el proyecto
decodificado del hilo principal) y `sec_stage` (la sección que suena, que el ISR intercambia) **coexisten** — se
guarda un proyecto mientras la canción sigue andando —, así que unirlos sería el ahorro artificial que el encargo
prohíbe. Lo mismo con `undo_st` frente a `proj_scratch`. El detalle y los otros nueve candidatos están en
`docs/FASE_2_7_RAM_2026-12-03.md`.

## v2.42.45 — FASE 1/7: 216 B de XIP recuperados y el presupuesto nuevo (3 072 B, con suelo de emergencia)

El `ICON_MAP` tenía **154 etiquetas y 18 que ninguna página del firmware nombra**. Cada una costaba su entrada de
12 B y su cadena: se retiraron (VOIC, KTR, SWP, BITS, INT2, INT3, PW, START, PTCH, DCAY, POS, SPRD, MODEL, STRC,
BRIT, BOW, EXC, SYMP) y el barrido de 218 pantallas × 22 paletas mide **0 hallazgos de lint** y los mismos píxeles
fuera de la cadena de versión. `.text`: **575 264 → 575 048 B (−216)**; imagen **580 056 → 579 840 B**; XIP libre
**4 250 → 4 466 B**.

Un intento previo de esta fase (subir `cv_oy = 0;` fuera del `switch` de `draw_graph`) **se revirtió**: el valor por
defecto es `GOY` y cada `= 0` era una anulación por caso, así que el cambio movía todas las gráficas y el barrido
lo cazó con 13 118 hallazgos. Queda escrito para que nadie lo repita: no es código repetido, es una anulación.

El presupuesto cambia de forma y de número: el suelo de XIP del `resources_test` pasa de **2 048 a 3 072 B** (la
reserva que el encargo fija) y se añade un **suelo de emergencia de 2 560 B** que ningún build cruza. `xip_gate`
informa ahora por separado ventana usada, libre, reserva, margen efectivo (+1 394 B) y crecimiento de `.text`, y
falla si la reserva o el suelo de emergencia no se cumplen. `xip_audit --relocs` publica el informe de
relocaciones: **el ELF enlazado no lleva ninguna** (TP/GP son punteros `.data` que copia el cargador, 4 B cada uno,
no registros de relocación), y lo dice en lugar de inventar una cifra.

## v2.42.44 — FASE 3/3: la matriz de pendientes, con su precio, y la puerta de XIP otra vez en verde

La fase anterior cerró el bug de ENV y el cableado de los mini iconos, pero dejó `tests/xip_gate.py` en rojo: el
`.text` había crecido **+16 B** (dos cadenas de etiqueta y su entrada en el mapa) y la puerta no admite crecer sin
una base nueva. Se recuperaron retirando la entrada **M-WIDE** del `ICON_MAP`, que era redundante porque
`param_icon()` ya contesta ese parámetro por id; el mapa cobra 12 B por entrada y su cadena, y el resultado es
**+8 B** de un cambio deliberado, con la base reescrita por `tools/xip_audit.py --save` --el mecanismo que el
propio `xip_gate` documenta-- sin tocar `ALLOW_BYTES` ni el suelo de 8 192 B de llamada RAM→XIP. Holgura hoy:
**324 B** (8 516 de llamada), contra 260 B al empezar.

`docs/FASE_3_3_MATRIZ_2026-12-03.md` es la matriz que el encargo pedía antes de tocar nada: una fila por
pendiente de las diez etapas con su archivo, su estado (**cerrado** con prueba ejecutada, **bloqueado** con la
cuenta del recurso, **sin medir** cuando hace falta la FM-1 física), la solución, el coste y la prueba de cierre.
De ella salen las cuentas que importan: la curva de transferencia de DIST cuesta **616 B** y hoy hay 324, así que
faltan 292 y la puerta prohíbe bajar el suelo para que entre; los cuatro motores candidatos (QUANTUM FORMULA,
VOSIM, WAVEFOLD, RESONATOR LITE) no entran sin quitar otro, y el siguiente ahorro ya está localizado en el
`switch` de 43 casos de `draw_graph`, que repite `cv_oy = 0;` en cada rama.

La misma matriz fija el presupuesto permanente: 0 B de `.text` por entrega sin base justificada, ≥ 8 192 B de
llamada, 2 048 B libres de imagen, ≤ 300 B por función de UI, ≤ 24 B por mini icono, ≤ 320 B por gráfica, ≤ 2 KB
de `.bss` por motor, ≤ 1 600 instrucciones/muestra por animación y +10 % por módulo contra su línea base. Todo
lo que necesita hardware queda marcado como no medido: POP de encendido, latencia NOTE ON→DAC, audio USB,
MIDI/SysEx con teclado real, JEDEC de los dos chips e instalación sobre la unidad.

Pruebas de esta entrega: build AC791N (imagen 580 064 B), `run_tests.sh` verde, 218 pantallas × 22 paletas con 0
lint / 0 tintas sobre sí mismas / 0 px de alineación en 4 148 362 medidas, 3 481 goldens idénticos, `resources_test`
13/13, `xip_gate` ok, `target_budget` ok, web y backup verdes, `install_test` verde (el restore V15 sigue
saltándose sin el paquete), `check_fmhub` y `coherence_check` verdes.

## v2.42.43 — FASE 2/3: la subida de ENV existe, y las tarjetas FX dejan de ser genéricas

El lado izquierdo de ENV no se veía con ATTACK bajo, y no era un problema de contraste ni de geometría: **no se
dibujaba**. `qz_curve` resuelve un tramo casi vertical con un trazo propio, y ese trazo iba de `min(py, y)` a `y`;
en una subida (`y < py`) los dos extremos eran el mismo punto, así que la línea tenía longitud cero. El ataque de
un ADSR a ATK 0..20, y el primer cuarto de un LFO rápido, no se pintaban nunca: sólo quedaba el suelo iluminado,
tres filas por muestra, que es lo que se leía como "casi invisible". El tramo es ahora el mismo trazo de 2 px que
cualquier otro segmento, continuo a cualquier pendiente y ordenado en los dos sentidos; la subida se ve en las 22
pieles y el punto de la envolvente cae sobre ella (`--env`: 19 medidas, peor desvío **2 px**, antes 7..9).

En las tarjetas de FX, ocho etiquetas seguían cayendo en la ficha genérica: **WIDE** (DLY 2 y REVERB 2), **STEREO**
(CHORUS), **FILT** y **PRE** (REVERB 2 / REVERB), **PING** (DLY 3), **SPRAY** (DLY 2) y **CLIP / PUNCH / DUCK**
(MASTER). Cada una tiene ahora su lectura (el campo estéreo, el tono de la cola, el pre-delay, la alternancia, el
grano, el recorte, el transitorio y el ducking) y las de M-WIDE responden a su valor como las siete que ya lo
hacían: quietas cuando el valor no se mueve.

Coste: **imagen 580 048 → 580 064 B (+16)**, código XIP 466 220 → 466 156 B (−64), constantes 109 036 → 109 116 B.
Los 3 481 fotogramas golden salen idénticos, `--fxicons` y `--fxanim` verdes, alineación 0 px. El barrido por
paleta de la subida quedó como volcado (`QG_DUMP_ENV`, `QG_DUMP_VOICE`, `QG_DUMP_STYLE`): las pieles tramadas
(NEBULA, PLASMA, RETRO, ORGANIC, MINIMAL) pintan traza y suelo con los mismos dos tonos y una puerta de color no
las puede separar. Detalle: `docs/FASE_2_3_ENV_E_ICONOS_2026-12-03.md`.

## v2.42.42 — FASE 1/3: el descriptor de parámetro baja a 12 B (1 524 B de imagen)

De los ~395 descriptores de parámetro del firmware, sólo tres llevaban unidad — `NOISE` CLOCK (`"st"`) y los dos
`DETUNE` (`"ct"`) — y el campo `const char *unit` costaba 4 B en todos, en XIP, para servir a tres cadenas. El campo
desaparece: la unidad pasa a ser un `fmt` propio (`F_STCLK`, `F_CENTK`) que `param_format` resuelve, y el editor
sigue exportando `F_INT` para esos dos, así que ningún fichero de librería cambia. `param_desc_t` pasa de 16 a 12 B:
**constantes 110 616 → 109 036 B, imagen 581 572 → 580 048 B (−1 524), libre en el slot 2 734 → 5 680 B**, a cambio
de 56 B de código (`reach` 8 508 → 8 452). RAM, `RAMTEXT`, `POOL`, `LOWBUF` y `NOINIT` no se mueven.

Los 3 481 fotogramas golden salen **idénticos**. `tools/budget.py` atribuye ahora cada función al fichero que la
define (1 398 de 1 484; antes sólo 293 KB de 466 KB) y `tests/module_budget.json` congela un tope de código XIP por
módulo que `--gate` hace cumplir. `tools/cost_estimate.py` estima antes de escribir el coste de una página, un icono,
una tabla, un efecto o un motor, y proyecta imagen, `reach`, RAM y el tope del módulo. Detalle y lo descartado con
su medida: `docs/FASE_1_3_RECUPERACION_2026-12-03.md`.

## v2.42.41 — ETAPA 8/10: Spectral Motion, el espectro que suena

La etapa 7 dejó pendiente la firma espectral animada. ADITIVO dibujaba el espectro **en el sitio que marca
SPECTRUM**, sin EVOLVE, aunque el motor camina el perfil cada bloque con `ad_t[].eph`; WHEEL dibujaba la matrícula
sola, sin la amplitud de rotor que `wheel_render` multiplica en cada barra. Las dos páginas se repintaban igual
—la firma ya hasheaba esas fases— y el dibujo no se movía: trabajo de panel tirado.

Entran dos accesos, sin FFT, sin buffer y sin estado nuevo, con la ley del motor y no una copia: `ad_motion()`
(`eng_additive.c`) corre la aritmética de `add_block` sobre la fase viva y devuelve el sitio caminado, que la página
PARTIAL escribe en su lectura de SPECTRUM; `drw_motion()` (`eng_wheel.c`) aplica a cada barra el
`mulq15(T->g[k], T->am[r])` de `wheel_render`, con su *fold* y su cruce de rotor, en la nota a la que la página ya
dibuja (C4). Medido con `--sprobe`: con EVOLVE en 27 el sitio camina 448 → 465 y cambian las 8 barras; con los
rotores a 22 000/16 000 las barras de 8' bajan a 11 732 y la de 16' a 8 532, exactamente la ley del bloque.

CPU (host x86, cc -O1): `ad_motion` 20 ns/llamada frente a los 20 de `ad_gains`, `drw_motion` 20 frente a los 40 de
`drw_bars`; una llamada por frame, en el núcleo que dibuja. El coste de página sube porque las filas que cambian se
envían de verdad (antes se repintaba el mismo dibujo). Goldens de píxeles idénticos: el barrido pinta con EVOLVE en
127 y ROTOR en OFF, donde las dos funciones devuelven lo mismo que antes; los 74 frames que cambian son la cadena
de versión de la splash y las páginas WHEEL con rotor, que ahora muestran la amplitud que el bloque aplica.

XIP (AC791N): imagen 581 572 B, **4 156 B libres** con la reserva de 4 096 intacta — **52 B menos** que la
v2.42.40. El primer build de la etapa dio 3 916 y el gate en rojo; se pagó quitando duplicados, no umbrales:
`add_block` repite ahora la caminata por `ad_motion` (una ley, una copia), el cursor de CHAR usa el sitio del
motor y `ad_partial()` (sin llamadores) se fue.

## v2.42.40 — ETAPA 7/10 (2/2): WAVETABLE dibuja su tabla; ANALOG, medido y fuera por presupuesto

Cuatro motores caían en `graph_being`, el ser genérico, por no tener rama propia: ANALOG, VOICE, NOISE y WAVETABLE.
**WAVETABLE** ya no: `wt_preview()` (nuevo, en `eng_wavetable.c`) llama a `wt_gen_init`, `wt_pos` y `wt_pts` —las
funciones del motor— sobre `WT_GEN`, así que la curva de la página es el ciclo que la voz toca al MORPH que marcan
los knobs, con los ocho frames como tira y el de MORPH encendido. Cuesta **426 B de XIP** (366 el dibujo, 60 el
acceso) y deja la ventana en 4 118 B libres con su reserva de 4 096 intacta.

**ANALOG** se escribió, se renderizó y se midió: dos osciladores por INT/DETUNE, la suma de MIX, las marcas de SYNC y
las barras NOI/CUT/RES/DRV. Costaba **946 B** (882 + 64 de tablas de forma) y con él la ventana quedaba en 3 120 B
libres —por debajo de la reserva— y el `reach` del código en RAM caía a 7 560 B, con el build fallando por debajo de
8 KiB. La etapa prohíbe incorporar gráficos que rompan presupuestos, así que **no entra**: queda documentado con su
coste para la etapa 8, donde o se baja la reserva a propósito o se libera XIP antes (docs/FASE_5_10).

De paso, la revisión encontró un error real en el primer trazo de WTABLE: usaba `0x1000000` como paso de fase, que
en la tabla (Q32) es una 256-ava parte de un ciclo, y dibujaba 1,4° como una recta; corregido. Dos herramientas nuevas
para revisar, sin efecto en ninguna medida: `QG_DUMP_ENGINE=<n>` (la página con ese `ENGI_*`) y `--wtprobe`.

La suite sigue en verde: 0 lint, 0 inks sobre su propio color, 0 píxeles GREY/MONO fuera de su eje, 0 desalineaciones
en 4 262 471 medidas, `--fxanim` y `--fxicons` sin fallos. VOICE y NOISE siguen con el ser genérico y pasan a la
etapa 8 junto con Modulation Flow y Spectral Motion (docs/FASE_7_10_UI_2026-12-03.md §7).
## v2.42.39 — ETAPA 7/10: la UI entera en verde, los tres rojos de la etapa 5 cerrados por su causa

La suite de la UI llevaba tres rojos aceptados desde la etapa 5. Los tres están cerrados, y el de color era un defecto
de verdad. **MONO mezclaba por canal**: `gfx.c` elegía el camino neutro con `if (ux.mono)`, que solo es cierto para
GREY, de modo que en MONO un 46 % de blanco sobre negro redondeaba a 14 y 29 —29 no es 2 × 14— y la barra ENV de
PHASE > EDIT 1 salía en `be37`, tres pasos fuera del eje (R = B, G = 2 R). Los tres caminos de mezcla (`ux_mix`, el
antialias de texto y `cv_rect_a`) toman ahora el camino de un solo canal para GREY **y** MONO, que es lo que las dos
paletas planas prometen: fijas, nunca mezcladas.

Los otros dos eran el bloque DELAY de FX > BUSES haciendo marchar su eco encendido con `fm1_ms / 42` aunque no hubiera
audio: el eco encendido sigue ahora a `fx_dly_gen`, la repetición que el DSP dice que está sonando (el mismo valor que
ya leía el emblema), así que un delay en silencio es una imagen quieta. El test que contaba ese movimiento fuera de la
placa del emblema (1 788 px en `dly`, 2 108 px en `dly2`) pasa a cero, y el de "los seis bloques se mueven con su
señal" avanza la repetición como hace el DSP (3 → 5) con el umbral en el tamaño de ese paso, no en el del viejo tick.

Con eso la pasada completa —218 pantallas × 22 paletas, FLAT y LINE, LARGE, rollings y el barrido página/valor— da
**0 lint findings, 0 inks sobre su propio color, 0 píxeles GREY/MONO fuera de gray/neutro y 0 desalineaciones en
4 262 471 medidas**, y sale con código 0 por primera vez. Los golden renders se regeneraron con esas mejoras
(`tests/ui_pixels.txt`, 3 481 frames) porque el cambio de MONO y el del bloque DELAY son visibles y queridos.

El informe de la etapa (`docs/FASE_7_10_UI_2026-12-03.md`) dice también lo que **no** se hizo: Voice Monitor y Track
Activity ya existen en DIAG (bloques por pista y el recuento del pool), añadir un segundo monitor duplicaría lo medido,
y Modulation Flow y Spectral Motion pasan a la etapa 8 con lo que les falta dicho (un buffer de recorrido y la firma de
ADITIVO/WHEEL animada con `ad_t[].eph`). Ninguna medida de esta etapa es de la FM-1: no hay unidad.
## v2.42.38 — ETAPA 6/10: el inventario real de motores, el presupuesto de la etapa y el prototipo QUANTUM FORMULA medido

La etapa pedía no escribir un motor sin el presupuesto aprobado, y este cierre lo deja por escrito y medido. La
auditoría del inventario **compilado** (`ENGINES[]`, no el README) da once motores vivos de dieciséis índices y cinco
reservados (`ENG_GONE`: SAMPLE, TRIO, GRAIN, PHYS, SLICE), y confirma que fórmula, VOSIM, plegado y resonadores son
huecos reales. `python3 tools/budget.py` sobre v2.42.37 fija el marco: XIP libre 4 600 B con reserva 4 096 (suelo duro
2 048), `.bss` 4 256 B libre, NOINIT 0 por diseño, grupo de motores 19 262 B para doce motores; la etapa se aprueba
con **1 024 B de XIP por prototipo**, porque un motor *completo* (render + ocho descriptores + títulos + presets +
editor) se estima en 800–1 400 B y tres motores nuevos no caben con la reserva intacta.

`prototypes/formula/` trae QUANTUM FORMULA ya implementado y medido, **fuera de la imagen de producción a propósito**:
cinco algoritmos estructuralmente distintos (STEP: cuadrada de pulso escalonado y octava por xor; MULT: el chirp
`t * (t >> k)`; XOR: registro xorshift de 32 bits, metálico e inarmónico; FOLD: plegador de triángulo por máscara y
signo, sin rama; MIX: cuadrada cuya fase decide el registro), enteros, sin float, sin división por muestra, sin tablas
ni samples, 8 B de estado por voz y salida acotada a [-32768, 32767]. Medido en el host (x86-64, 12 voces × 32
muestras × 4 000 bloques): 2,37 / 3,23 / 3,73 / 3,34 / 5,27 ns por muestra y voz, hashes estables entre pasadas; y
compilado con el clang **pi32v2** del toolchain del proyecto a `-Oz`: **264 B de XIP** (`246 B` el render + `18 B` el
xorshift). `tests/formula_proto_test.py` vigila las tres cosas que importan —acotado, determinista, y ≤ 1 024 B de
render— y `sh tools/formula_size.sh` reproduce el tamaño desde un `.o` real del target; ambos están enganchados a
`tests/run_tests.sh`.

El veredicto está en `docs/FASE_6_10_MOTOR_2026-12-03.md`: el motor completo no entra en esta etapa porque sus 800–1
400 B dejarían la ventana de XIP en ~3 200–3 800 B, por encima del suelo pero por debajo de la reserva de 4 096 B de
la etapa 5, y bajar la reserva es una decisión del dueño (3 000 B lo admiten). VOSIM, WAVEFOLD y RESONATOR LITE no se
descartan: se recolocan donde no duplican nada (modo de VOICE, curva de PHASE, modo de NOISE) con su coste estimado.
Ninguna medida de este cierre es de la FM-1: no hay unidad, y así se dice en el informe.
## v2.42.37 — ETAPA 5/10: el presupuesto de toda la plataforma en una tabla, con sus reservas de expansión

`tools/budget.py` reúne en un solo informe reproducible —de un único build— las seis ventanas de memoria con su
**reserva de expansión** y su veredicto (XIP imagen 581 128 de 585 728, libre 4 600 con reserva 4 096; RAMTEXT 3 940 de
10 416 con `reach` 8 940 ≥ 8 192; `.data`+`.bss` 94 048 de 98 304, libre 4 256; LOWBUF 31 412 de 32 768, libre 1 356;
POOL 310 496 de 320 512, spare 10 016; NOINIT 15 696 de 15 696, libre 0), el coste de una voz (92 B, pool
compartido), el coste por grupo de módulos (UI 120 264 B de XIP, secuenciador 59 522, FX+slicer 28 760, motores
19 262, almacenamiento/OTA 19 052, voz+modulación 6 790, USB+MIDI 1 524, libc 270) y la línea base de CPU del host
(mín 286 / media 1 056 / máx 1 574 instrucciones por muestra sobre 69 presets, figura del host, no del AC791N).
`--gate` falla si una reserva se pierde y está enganchado a `tests/run_tests.sh` y `tests/groups.sh`; `--json` es
para CI.

El presupuesto dice lo que la etapa tenía que contestar: con 4 600 B libres de XIP un motor nuevo de clase ANALOG
(4 338 B) **no entra** con la reserva intacta; la palanca medida que queda es `TP`+`GP` empaquetados (2 113 B de XIP
por 3 232 B de `.bss`, que hoy dejaría el `.bss` por debajo de su reserva y por eso no se toma sin liberar antes RAM),
y en NOINIT no hay un byte libre por diseño. Informe: `docs/FASE_5_10_MEMORIA_2026-12-03.md`.
## v2.42.36 — ETAPA 4/10: el audio con una puerta de calidad propia, y el tilt medido sin la deriva del host

`tests/audio_quality.c` renderiza ocho escenas fijas por el `mix_block()` real (seis pistas y doce voces, cambio de
preset y de motor con notas sonando, envíos a cero y de vuelta, notas rápidas en los bordes de bloque, carga máxima y
un release que muere) y da por escena pico, RMS, continua, mayor salto muestra a muestra, contador de clicks y un
hash de todas las muestras; `tests/audio_quality_check.py` lo compara con `tests/audio_quality.txt` y falla si el
audio cambió sin declararlo o si un techo se movió. En esta entrega: pico máximo **19 731 de 32 768** (4,4 dB de
margen, sin clipping), continua ≤ **−42 dBFS** aun con todos los buses, ningún cambio de preset / motor / envíos
añade una discontinuidad (ventanas antes/alrededor/después), y la cola de un release cae monótona 17 217 → 2 245 de
pico en 1,2 s.

Se arregla un pendiente de la etapa 3: `tests/tilt_test.c` medía sus dos configuraciones una después de otra y la
deriva de la máquina entraba en la resta (llegó a dar el tilt 95,5 ns/muestra más rápido que sin tilt). Ahora se
miden alternadas, cuatro rondas con la mejor de cada una: 1,0 / −23,3 / 2,2 ns en tres pasadas, con el mismo límite
de ±60 ns.

Sin cambio de DSP: el camino caliente ya tiene las optimizaciones que el repositorio documenta y ninguna candidata era
a la vez equivalente y medible sin la unidad. Queda abierto `fm1_timer5_irq` (1 298/500), la decisión TP+GP de la
etapa 3.5 y la latencia real NOTE ON → DAC. Informe: `docs/FASE_4_10_AUDIO_2026-12-03.md`.
## v2.42.35 — FASE 3.5: el empaquetador LZ4 planifica el bloque entero, y una puerta que impide volver a perder XIP

`tools/lz4blk.py` gana `compress_opt()`: en vez del emparejador perezoso, calcula la coincidencia más larga de cada
posición y una pasada hacia atrás sobre el coste exacto del token elige el parse más barato. El formato y el
decodificador de la firmware no cambian; las ocho tablas empaquetadas pasan de **19 649 a 19 549 B** (rompiente: AF_L
4 040→4 025, FM6_ROMBANK 912→892, FM6_FACTORY 627→610, DSTYLE 973→934), y con ellas las constantes de **110 704 a
110 604 B** y la imagen de **581 228 a 581 128 B**. Código, RAM, POOL, LOWBUF y NOINIT no se mueven.

La fase pedía 2 KB y **no los dio**: la auditoría medida dice por qué. `AF_S_DATA` está a 7,90 bits/byte (su techo es
~500 B, no los 2 100 que estimaba el informe anterior), las tablas empaquetadas están a 100 B de su techo de formato,
no hay duplicados de código más allá de 372 B ni duplicados de datos, y los 2 113 B que sí quedan (`TP` + `GP`) cuestan
3 232 B de `.bss` que esta fase prohíbe gastar. `docs/FASE_3_5_XIP_2026-12-03.md` tiene cada medición, la clase de
cada una y la decisión que queda en manos del dueño.

Queda además la herramienta permanente: `tools/xip_audit.py` (secciones, mayores funciones y constantes, duplicados,
snapshot y `--diff` símbolo a símbolo entre dos builds) y `tests/xip_gate.py`, que falla si `.text`, `.data`, `.bss`,
el pool, el low buffer o el noinit crecen contra `tests/xip_snapshot.json`. Está enganchada a `tests/run_tests.sh` y a
`tests/groups.sh`, así que ninguna fase futura puede costar XIP sin que se vea en el mismo commit.
## v2.42.34 — ETAPA 3/10: el tick de 10 kHz pierde su división, y el rojo del ISR queda medido

`fm1_timer5_irq` sacaba su fase con `sub % 5u`: una división hardware del pi32v2 diez mil veces por segundo para un
contador de 0 a 9. Ahora es una comparación y una selección, con los mismos ticks (USB en 0 y 5, UART en 2 y 7). Medido
con el modelo estático del target: **1 318 → 1 298** de coste, 1 138 → 1 132 instrucciones, 621 → 606 en bucles y
**2 → 1 divisiones**; XIP código 465 768 → **465 732 B**, imagen 581 264 → 581 228, `reach` 8 904 → 8 940.

El rojo sigue abierto y el informe lo dice sin adornos: 1 298 contra un presupuesto de 500 no se cierra sin un
recuento de ciclos en la unidad (el modelo cuenta instrucciones, no tiempo) y sin mover el frame de LEDs fuera del
tick, que cambiaría la frecuencia del breathing de 910 Hz a la del bucle principal. En host: `isr_bench` 50–100 ns
por tick y `load_test` 14,2 µs por bloque con EQ (plazo del aparato: 725 µs), ambos pasan.
`docs/FASE_3_10_CPU_2026-12-03.md` tiene las cifras, las clases de medida y lo que queda para la etapa 4.
## v2.42.33 — el reintento de Pages que nunca corría

v2.42.32 publicó su paquete y el workflow `pages` falló en `actions/deploy-pages@v4`; los pasos 10 y 11 —los dos
reintentos añadidos en v2.42.29— aparecen **skipped** en el log de la ejecución. La causa es de GitHub Actions: a un
`if:` que no llama a una función de estado se le antepone `success()`, así que `if: steps.deployment.outcome ==
'failure'` se evalúa como `success() && …` y nunca entra tras un fallo. Las dos condiciones empiezan ahora por
`failure()`. Sin cambios de firmware: mismas cifras de XIP, imagen, RAM y `reach` que v2.42.31/32.
## v2.42.32 — ETAPA 2/10: el mapa de vida de SRAM, BSS, LOWBUF y POOL, y por qué no se toca nada

Auditoría medida del build actual (readelf sobre el ELF, no estimaciones): `.data+.bss` 94 048/98 304, LOWBUF 31 412/32 768,
POOL con 10 016 libres, `.ramdata` 6 144/6 144, RAMTEXT 10 084/10 416, NOINIT 15 696/15 696 y las pilas del core 1
7 168 B. Relleno de alineación: 215 B en `.bss`, 12 B en `.data`, 0 en LOWBUF y NOINIT — todo lo demás está cubierto
por símbolos con nombre.

`docs/FASE_2_10_RAM_2026-12-03.md` es el mapa de vida de cada residente grande (tamaño, ventana, dueño, núcleo, vida,
lectores/escritores y si se libera) y las comprobaciones que descartan las uniones fáciles: `sec_stage` se llena
*desde* `proj_scratch` (mismo instante), `undo_st`/`song_keep`/`mut_anchor`/`proj_wire_u` son cuatro imágenes vivas a
la vez, los arenas de motor están fijados por `_Static_assert`, y la caché de ventana ya está fuera del build.

No hay reducción neta segura y esta release no la finge: el firmware es byte a byte el de v2.42.31. Las tres únicas
salidas reales —decodificar proyectos en streaming (8 140 B), la cara de 26 px bajo demanda (4 948 B) o tres slots de
proyecto (3 840 B)— cambian comportamiento y quedan anotadas con su precio para que el dueño decida. La etapa 2 queda
abierta, no declarada terminada.
## v2.42.31 — ETAPA 1/10: auditoría de XIP/RAMTEXT y 172 B de código recuperados

Barrido mecánico del build actual antes de tocar nada: hash de los bytes de las 1 472 funciones (5 grupos de código
idéntico, 140 B), de los 606 objetos constantes (1 par de 8 B), casi-duplicados (0 parejas por encima de 400 B) y
duplicados de fuente (70 ventanas). No hay relleno de alineación (1 471 huecos, todos de 0 B) y `RAMTEXT` son 3 792 B
en cinco rutinas de flash —`fl_prog_ram`, `fl_erase4k_ram`, `fl_read_ram`, `fl_status_ram`, `fl_jedec_ram`—, ninguna
movible a XIP sin romper la escritura de flash.

Lo aplicado: la cola de migración de `proj_phys_gone` y `proj_perc` (motion de los tracks convertidos, compactado y
checksum) era byte a byte la misma y pasa a `proj_motion_purge()`; el cuerpo del visualizador `gw_deep_body` dibujaba
la misma fila en dos bucles espejo y ahora la dibuja en uno. XIP código **465 940 → 465 768 B**, constantes
110 708 → 110 704, imagen 581 440 → **581 264 B**, `reach` 8 732 → **8 904 B** (712 sobre el suelo de 8 192), con
RAM, `RAMTEXT`, `POOL`, `LOWBUF` y `NOINIT` intactos. Golden renders: 3 481 fotogramas idénticos; 0 hallazgos de lint.

Probado y descartado, medido: `-fmerge-all-constants` deja los mismos bytes (revertido) y `tune_clamp → clamp` costaba
una declaración implícita por 12 B (revertido). `docs/FASE_1_10_XIP_2026-12-03.md` tiene el mapa, la tabla de
candidatos pendientes y el presupuesto nuevo en `docs/RELEASE_POLICY.md`.
## v2.42.30 — el `:` que dejó mudo al publicador del sitio

v2.42.29 añadió el tercer intento a `pages.yml` y, en el mismo commit, renombró el paso del segundo intento a
`(second attempt: Pages' deployment_failed is transient)`: un dos puntos sin comillas dentro de un escalar YAML.
GitHub no pudo leer el workflow —la ejecución apareció con el nombre del fichero en vez de `pages` y murió en
segundos—, así que el sitio siguió en v2.42.27 dos releases por detrás. El paso se llama ahora
`(second attempt, Pages' deployment_failed is transient)`; `yaml.safe_load` lo acepta y lo verifica el propio sitio
al publicarse. Sin cambios de firmware: 465 940 B de código XIP, imagen 581 440 B, margen 8 732 B.
## v2.42.29 — el publicador del sitio, con el tercer intento que hizo falta

La release de v2.42.28 se publicó (paquete, manifiesto, WASM, instalador, SHA256SUMS y sitio coherentes) y el
workflow `pages` **falló dos veces seguidas** en `actions/deploy-pages@v4` con el artefacto intacto
(`deployment_failed`, el estado terminal que la acción deja de sondear): el sitio se quedó en v2.42.27 mientras el
árbol iba una release por delante — la deriva silenciosa que ese workflow existe para evitar. El workflow tenía un
reintento; ahora tiene dos, con el mismo fail-closed de antes (coherencia, páginas, versión y hashes se comprueban
igual) y sin publicar nada que no haya pasado esos chequeos.

Sin cambios de firmware: XIP código 465 940 B, imagen 581 440 B, margen de llamada 8 732 B — los números de
v2.42.28, que esta release vuelve a servir.
## v2.42.28 — FASE 3/3 bis: 512 B de código XIP recuperados del despacho de gráficos

El `switch` de `draw_graph()` tenía 45 ramas; 35 hacían lo mismo (fijar `cv_oy`, llamar a una función, salir). Ahora
son `GR_TAB` —código, escala y función— y el `switch` guarda sólo las 8 que difieren de verdad. Medido con dos
builds completos: **el despacho costaba 512 B**, no los 74 816 B que dio el experimento extremo de quitar el
`switch` entero (eso eran las funciones de gráfico que `gc-sections` ya no podía alcanzar).

Mapa antes/después (mismo árbol, misma toolchain; el baseline en un worktree limpio de `504d76b2`): XIP código
466 452 → **465 940**, constantes 110 428 → 110 708 (la tabla), imagen 581 672 → **581 440**, margen de llamada
8 220 → **8 732**. RAM, POOL, LOWBUF, RAMTEXT y NOINIT sin cambios. Golden renders: **3 481 fotogramas idénticos**.

El margen de código pasa de 28 B a 540 B y la imagen tiene 2 866 B libres (818 gastables): un gráfico de hasta
~500 B entra; la página DIST medida (616 B) todavía no. `docs/FASE_3_3_XIP_RECLAIM_2026-12-03.md` tiene la tabla y
el método.
## v2.42.27 — FASE 3/3: dos tests que pedían cifras congeladas, y el cierre con la verdad delante

`ui_test` exigía **16 kits de DRUM** cuando la biblioteca tiene **19 visibles de 21 registros** desde que la FASE 7
añadió RUST, DEEP HOUSE y SWARM: ahora comprueba la regla (todos menos los dos ids legacy 10/11, y que los índices
posteriores no se muevan), no la cifra. `preset_slots_test.py` deja de llevar el total de fábrica escrito a mano y
lo deriva de `build/gen/preset_counts.h` (**319** presets).

Golden renders actualizados (`*_about*`, 48 fotogramas): la cadena de versión del ABOUT es lo único que cambió,
y se dice aquí porque el test lo exige.

Se publica **2.42.27 y no 3.0**: quedan abiertos los 4 píxeles no neutros de `MONO/edit_phase`, el movimiento
fuera de placa de la página DLY con el bus caliente (`fxanim: dly 1788 px`, `dly2 2108 px`), la causa de la
pantalla roja (NOT MEASURED sin unidad) y las 23 páginas sin gráfico, con 28 B de código disponibles.
`docs/FASE_3_3_CIERRE_2026-12-03.md` tiene la matriz y los números.
## v2.42.26 — FASE 2/3: la matriz de pendientes y la suite que podía mentir

Auditoría cruzada de las ocho fases, los planes y los 347 documentos de `docs/`, con el presupuesto medido de
verdad: quedan **2 634 B de imagen** pero sólo **28 B de código XIP** (el margen de llamada `reach` de `RAMTEXT`
está en 8 220 de 8 192), y `RAMTEXT` termina en la banda de guarda `0x01C76800`. Todo lo que la fase intentó añadir
como gráfico nuevo (`DIST`, +616 B) deja el build en rojo por esa pared; queda documentado, medido y revertido, no
«pendiente» de palabra.

Lo que sí se entregó, y no es cosmético: **`tests/run_tests.sh` escribía su salida en `/tmp/qg-test.out`**, un
nombre fijo de la máquina. En un host donde ese fichero pertenece a otro usuario, cada grupo se marcaba FAIL y el
`cat` imprimía el resultado de otro proyecto: la suite mentía en verde y en rojo. Reproducido (una pasada completa
reportó `v2.41.0` y etiquetas 3.x) y corregido con un `mktemp` por ejecución, borrado en el `EXIT`.

Matriz, inventario verificado (92 páginas, 69 con gráfico, 23 planas, 0 TODO/FIXME) y el coste de cada pendiente en
Segundo defecto, mismo origen que el sitio sirviendo una versión vieja: `tests/preset_slots_test.py` tenía
`TOTAL = 310` escrito a mano mientras la biblioteca tiene **319** (DIGITAL 8 incluidos), así que la suite estaba
roja en un árbol correcto. Ahora el total se deriva de `build/gen/preset_counts.h`, el mismo header del que el
firmware dimensiona sus arrays.

Quedan dos fallos reales localizados y **no** arreglados aquí, anotados con evidencia en la matriz: el test de los
16 kits de DRUM y 8 píxeles no neutros en GREY/MONO (`MONO/edit_phase 37,137 = be37`). Firmware sin cambios de
comportamiento: la versión sube para que el paquete, el emulador, el instalador y el sitio sirvan un único árbol.
## v2.42.25 — FASE 1/3: la tabla de estilos del dado, en el LZ4 que ya existía (−316 B de imagen)

`dstyle_t` no daba bytes por empaquetado — sus 58 B numéricos por estilo ya eran de un byte —, pero tenía un
`const char *name` que **ningún llamador leía**. Quitado ese puntero (y sus 21 cadenas), la tabla queda en 1 218 B
de números puros y entra en el mecanismo que ya empaqueta fuentes, iconos y bancos de FM6: `gen_lz4_tables.py` la
comprime a **973 B**, `lz4_tab.c` la expande al arranque en **LOWBUF** y `song_dice.c` la lee por `DSTYLE`.

Verificado: el bloque decodificado es idéntico byte a byte a los 1 218 B del compilador (`sha256 2dea5aee…`) y el
dado pasa sus 50 tiradas (`ui_test`, `UI_ONLY=dice_all UI_REPEAT_DICE=50`).

Imagen **581 988 → 581 672** (−316, libre **2 634**); XIP código +112, constantes −428; alcance 8 204 → **8 220**
con `RAMTEXT` 128 B arriba (guarda en 0x01C76800 intacta); LOWBUF libre 1 356 (suelo 1 024); RAM sin cambios.
## v2.42.24 — FASE 1/3: OP ENV y LFO CURVE conservan una forma legible en sus extremos

El criterio del ataque del ENV (un suelo de 12 px, porque estos ejes son bocetos en píxeles) faltaba en dos
gráficas más.

**OP ENV**: a RATE 99 cada etapa medía 4 px (`FEGW` arrancaba en 4) y la etapa, su cambio de nivel y su sombra caían
en las mismas columnas. El mínimo pasa a **12 px** (`12 + (99−r)²·36/9801`), sin cambiar niveles ni RATE.

**LFO CURVE**: SLEW dibujaba el coeficiente real del DSP, `32767/(1+sl²/8)`, que al máximo vale 16 y aplastaba la
onda sobre la línea central. El dibujo deja de suavizar en 1/8 (coeficiente 4 096); el sonido no cambia y el valor
de CURVE sigue siendo el del motor.

Coste: **+12 B de XIP** y **+16 B de imagen** (libre 2 318). El alcance quedó en 8 188 y `RAMTEXT` subió 16 B, con
la banda de guarda en 0x01C76800 intacta. `ui_render` 218 × 22, 0 hallazgos, 0 desalineaciones en 4 262 471
medidas; base de píxeles regrabada con los dos extremos fijados en el arnés.
## v2.42.23 — FASE 1/3: DLY 3 dibuja su campo de ecos (y el empaquetado de descriptores medido en 0 B)

`param_desc_t` ya era de 16 B con los cuatro campos numéricos de un byte (FASE 1/10): no había nada que empaquetar.
El único puntero eliminable, `unit`, lo usan inicializaciones reales, el protocolo del editor y el texto de dos
pantallas, así que el intento se revirtió: **0 B**.

Con el margen existente entra la tercera página de DELAY, **ECHO FIELD** (`graph_echo`): cada eco es una cabeza
sobre la línea de suelo, su altura es el nivel que le queda (FEEDBACK), PING-PONG alterna el lado, WIDE separa su
soporte y SPRAY la desplaza. Todo sale de `song.g`; la página no anima sola.

Imagen 581 428 → **581 972** (+544, libre 2 334); XIP 465 784 → 466 328 (+544); alcance 8 744 → **8 200**
(suelo 8 192); RAM +44 B. `ui_render` 218 × 22 con 0 hallazgos y 0 desalineaciones en 4 262 471 medidas.
## v2.42.22 — FASE 8: las cifras del sitio, contra la fuente; banner nuevo

El sitio anunciaba **296** sonidos de fábrica y **22** paletas; el README decía 302 y las paletas vivas son 19. Contado
con `tests/preset_audit_test` sobre las tablas de los motores: **311 presets** (ANALOG 73, FM6 37, PHASE 34, LOFI 29,
WTABLE 26, VOICE 25, WHEEL 25, NOISE 24, DRUM 21, ADDTV 17; 0 silenciosos, 0 duplicados, DC máx 1,48 %) y
**19 paletas** (`UI_NPAL_LIVE`). Corregido en el portal, el emulador, las tres lenguas de `i18n.js` y el README.

Banner rehecho desde cero (`assets/branding/quantum_banner.png` 2 400 × 900 y `site/assets/og.png` 1 200 × 630): fondo
oscuro con rejilla tenue, Michroma/ChakraPetch/IBM Plex y **tres capturas auténticas** del firmware en marcos con
relieve. **No hay fotografía del FM-1 en el repositorio**, así que el banner no muestra el dispositivo y no se inventó
uno: el recurso que falta queda declarado.

Gates: `make_release --check`, `coherence_check`, `site_check`, `check_fmhub` y `release_due --strict` en verde;
`resources_test` 13/13; `ui_render` 217 × 22 con 0 hallazgos. Siguen **NOT MEASURED**: custodia de claves
(falta `cryptography`), POP de encendido y todo lo que necesita una FM-1 física.
## v2.42.21 — FASE 7: el ataque del ENV deja de ser una arista

Con ATK bajo el ENV 1/3 dibujaba la subida en 4 px: curva, pip del pico y etiqueta `ATK` en las mismas columnas, y
`DEC` suprimida por falta de sitio. El ataque conserva ahora un suelo de **12 px** (12..54), el ancho que su etiqueta
necesita, así que la subida es una pendiente legible y el knob sigue recorriendo todo el rango. El eje de esta página
siempre fue un boceto en píxeles, no una escala de tiempo: el cambio no inventa una duración.

`ui_render`: 0 hallazgos de lint, 0 alineaciones fuera en 4 261 327 medidas. Base de píxeles regrabada (ENV y ENV
CURVE, 22 paletas × 2 tamaños; `0 gone, 0 new`). Sin cambios de sonido. XIP: los números del build de v2.42.21; el
cambio es una constante, no código nuevo.
## v2.42.20 — FASE 8: la internación no pagó; el alcance de llamadas sí

`tools/gen_intern.py` internó `RECIPE.w` (87 palabras, 65 únicas) y `GENRE.name` (49) en un blob por tabla con
desplazamientos de 16 bits. **Medido, hizo la imagen 376 B más grande** (código +488, constantes −112, alcance de
llamadas 8 200 → 7 712): el compilador ya fusionaba los literales idénticos, así que sólo se ahorraban los arrays de
punteros y las ramas de los accesores costaban más. Revertido; el script queda con la cifra en su cabecera.

Lo que sí se arregló es el margen de 8 B del alcance de llamadas desde RAM: los dos cachés de fila del compositor
intercambian sitio (`cv_rowh` 960 B fuera de la ventana, `cv_rowv` 240 B dentro) y `RAMTEXT` sube 512 B
(`0x01C73EC0`, largo `0x2940`), con lo que el alcance queda en **8 748 B de 8 192**.

**La cifra.** Imagen **581 428 B de 584 306** → **2 878 B libres**, 830 sobre el suelo de 2 048. RAM `.data+.bss`
94 048 de 98 304 → **4 256 libres** (suelo 4 096). `resources_test`: 13 checks, 0 fallos. Base de píxeles regrabada:
sólo cambian las 48 pantallas `about`, por el número de versión.
## v2.42.19 — FASE 7: los grids de batería caben en la mitad

`DM_PAT` y los cinco pools de percusión eran 144 cadenas de 17 B (dieciséis pasos de texto y el NUL). Ahora son
`uint8_t[144][8]`, un dieciseisavo por nibble, con `'.'` 0, el dígito su valor, `'X'` 10 y 15 de centinela para el grid
vacío; `GP_NB()`/`glevel_n()` en `gen.c` son los únicos lectores. Las 144 tablas se decodificaron y compararon con las
cadenas viejas: 0 discrepancias.

**La cifra.** XIP: constantes 112 424 → **110 852 B**; imagen 582 972 → **581 460 B**, es decir **2 846 B libres**
(v2.42.18 dejaba 1 334): **+1 512 B** y el suelo de 2 048 B vuelve a cumplirse, con **798 B** de sobra. Sin mover el
umbral y sin tocar sonido: misma semilla, mismos niveles.

De paso hizo falta un intercambio para que el alcance de llamadas desde RAM volviera a pasar: bajó a 8 136 B y el
suelo es 8 192, así que `RAMTEXT` subió 64 B (`0x01C73CC0`, largo `0x2B40`) pagándolo con `motion_base` (1 270 B)
fuera de la ventana y `cv_rowh` (960 B) dentro. RAM `.data+.bss` 93 328 de 98 304, **4 976 libres**; alcance 8 200.
Ese margen de 8 B es lo próximo a recuperar.
## v2.42.18 — FASE 6b: relieve en ADDITIVE > CHAR y WHEEL > CHAR

Las dos páginas de carácter dejan de tener columnas sin borde. En ADDITIVE > CHAR cada armónico de la carretera
de ocho perfiles gana tapa iluminada, cada celda un pie, el cursor un lado en sombra y el perfil que suena una
cresta; en WHEEL > CHAR los cuatro lóbulos de LEAK llevan tapa, la barra de P.DCY filo y la rueda de ROTOR+ buje.
Es el mismo relieve de ENV/FX (luz arriba, sombra abajo) aplicado sólo donde faltaba, sin repetirlo sobre lo que ya
tenía degradado.

`ui_render`: 0 hallazgos de lint, 0 alineaciones fuera, base regrabada (3 465). Sin cambios de sonido. Con esto
las seis páginas de ADDITIVE y WHEEL quedan con relieve propio: TONE y el decaimiento de PERC en v2.42.16, CHAR en
esta.

**El número.** Imagen **582 972 B de 584 306** (1 334 libres; v2.42.17 dejaba 1 686 → las dos páginas cuestan
352 B). El código nuevo volvió a dejar el alcance de llamadas bajo 8 KiB y `RAMTEXT` subió 224 B
(`0x01C73C80`, largo `0x2B80`): el alcance queda en **8 196 de 8 192, con 4 B de margen**. El suelo de XIP está
714 B por debajo: dicho, no tapado.
## v2.42.17 — auditoría de RAM por símbolo, y por qué esta vez no hay recorte

Bump sin cambio de comportamiento. El árbol no tenía una tabla BEFORE por símbolo: había cifras de región y
nombres sueltos. Ahora está en `docs/RAM_AUDIT_BEFORE_2026-12-02.md`, leída del ELF real (`readelf`) del commit
`f395c1fe`: `.bss` 92 124 B en **790 objetos** (`trk` 10 040, `WT_GEN` 6 192, `eng_arena` 6 080,
`fm6_exp2_tab` 4 100, `AI12_DATA_B` 4 024…), `.pool` 179 415 B en 41 (`cv_buf` 59 520, `sl_buf` y `rv_buf`
32 768 cada uno, `undo_st` 7 680…), `.lowbuf` 30 194 en 12 (`proj_scratch` 8 140, `sec_stage` 7 946…),
`.noinit` 15 696 (`proj_slot` 15 360).

**Ningún recorte se aplicó, y cada candidato lleva su clasificación.** `midi_sel_on` ya está empaquetado a 4 bits
(PASS, no hay byte que quitar); `SINE` y `fm6_exp2_tab` (6 150 B) se generan al arrancar y los leen los ISR, así
que moverlas a Flash costaría 6 150 B de XIP y las rutas de audio no pueden leer Flash (SKIPPED); las tablas de
iconos en `.bss` (7 960 B) existen para devolver 456 B de XIP y revertirlas empeoraría la región que está 362 B
bajo su piso (FAIL como ahorro); `proj_slot` necesita autorización del propietario (SKIPPED); los buffers de audio
simultáneos (138 368 B) no se comparten sin demostrar solape en el ISR y el segundo núcleo (SKIPPED);
`proj_scratch`/`sec_stage`, `undo_st`/`song_keep` y las pilas del núcleo 1 quedan NOT MEASURED con lo que falta
para medirlos.

Es una entrega honesta y corta: la medición que faltaba, sin un cambio de RAM que no se pueda demostrar. El
siguiente paso con valor real es medir el uso máximo de `proj_scratch` y `sec_stage` con un proyecto de tamaño
máximo y una OTA.
## v2.42.16 — FASE 6: volumen en ADDITIVE > TONE y WHEEL > TONE

Dos páginas de motor dejan de tener un trazo plano donde el volumen explica algo. ADDITIVE > TONE dibuja la
respuesta del filtro con cresta iluminada y una cinta de cinco filas bajo ella; WHEEL > TONE da al decaimiento de
PERC el mismo relieve (cresta que se apaga, cuerpo en dos bandas, pie en el eje). El primer corte rellenaba todo el
paso de banda y el render mostró una losa que se comía los parciales: corregido a cinta antes de publicar, y la
corrección queda documentada con las dos capturas en `docs/FASE_6_MOTORES_VISUAL_2026-12-02.md`.

`ui_render`: 0 hallazgos de lint, 0 alineaciones fuera, 21 fotogramas cambiados (las dos páginas por paleta y el
splash por versión), base regrabada. Sin cambios de sonido.

**El número.** Imagen **582 620 B de 584 306** (1 686 libres; v2.42.15 dejaba 1 846 → las dos páginas costaron
160 B), RAM 5 284 libres, pool 10 016. El código nuevo volvió a dejar el alcance del código en RAM bajo 8 KiB y
`RAMTEXT` subió otros 256 B (`0x01C73BA0`, largo `0x2C60`). El suelo de XIP queda 362 B por debajo: dicho, no
tapado. Las ideas del punto 4 (Voice Monitor, Modulation Flow,
Spectral Motion, Track Activity, Parameter Motion) quedan evaluadas y no entran: cada una necesita render propio y
el margen de XIP está por debajo de su suelo.
## v2.42.15 — FASE 1: la auditoría de recursos sobre el estado real, y un experimento que se descartó por medido

Bump sin cambio de comportamiento. Lo que trae es la medición que faltaba y la disciplina aplicada a un candidato
de optimización.

**El estado real, medido hoy.** Imagen **582 460 B de 584 306** (1 846 B libres),
RAM **93 020 de 98 304** (5 284), pool 10 016, lowbuf 2 572, **NOINIT 0 de 15 696**, RAMTEXT 500. La cifra del
pedido (582 240 / 2 066) no es la del árbol: se deja dicha la real, con la clase de la medida (build AC791N en
host, no una lectura de unidad). Los diez mayores objetos y el reparto por subsistema están en
`docs/FASE_1_RECURSOS_2026-12-02.md`.

**Un candidato, medido y revertido.** El byte «¿algún LED respira?» se calculaba en el ISR recorriendo 11 bytes
por frame (~910 Hz). Pasarlo al escritor (`ui_leds`) quita ~10 000 OR/s de la interrupción pero el compilador
emitió **+128 B de XIP** y volvió a dejar la distancia del código en RAM a 8 104 B (suelo 8 192, arreglado en
v2.42.14). Revertido: no entra un cambio que empeora el recurso escaso para ahorrar trabajo no medible en el
presupuesto de ciclos.

**Lo aplicado: el codificador LZ4 de las tablas frías busca mejor (+100 B).** `tools/lz4blk.py` guardaba un solo
candidato por clave de 4 bytes y no volvía a mirar; ahora lleva una cadena acotada de posiciones recientes, se
queda con la coincidencia más larga y da un paso perezoso a `i + 1` cuando la de `i` es corta. El formato de
bloque no cambia —el decodificador del firmware es el mismo— y el generador sigue comprobando su salida byte a
byte contra los bytes del compilador. Medido: `KC_DATA` 1 813 → 1 807 y la imagen **582 560 → 582 460 B**
(−100 B). Es poco porque estas tablas ya vienen del Huffman de `cv_alpha_hc`: están en su entropía.

**Lo que sigue en rojo y no se toca.** `fm1_timer5_irq` **1 318 / 500**: su cuerpo son los bucles del escaneo y
el frame de LEDs. Bajarlo pide sacar el frame de LEDs del tick a otro temporizador o al bucle principal, con la
latencia demostrada; el umbral no se mueve. El suelo de XIP de 2 048 B **sigue sin cumplirse por 202 B** (eran
302): se dice, no se tapa.

**Lo demás igual que v2.42.14**: mismos píxeles (la base de render sólo cambia por la cadena de versión), mismos
sonidos, mismo mapa de flash.
## v2.42.14 — FASE 9: el delay y las rampas planas ganan profundidad, y tres páginas más su modelo

Sobre `v2.42.13`. Ningún sonido, ninguna tabla de niveles ni categoría cambia: es la sección FX y dos gráficos.

**El delay, en sus dos páginas.** El túnel ya no son seis rectángulos de 1 px: cada eco lleva una cara superior
iluminada (`ux_mix(ink, T_TEXT, 42)`), el canto en su propia tinta y un pie fundido en el suelo de la página
(`ux_mix(T_BG, ink, 62)`), que es el mismo relieve que el ENV saca de `qz_ink`; el eco seco se apoya en dos filas de
degradado, como la curva frontal del ENV. La placa del modelo bajó del `TK_Y1 - TK_EMB - 3` al `- 1` (y su x del
`- 3` al `- 2`), y el túnel llega dos filas más abajo (`base` de `TK_Y1 - TK_EMB - 4` a `- 2`): el gráfico es más
grande y el icono queda pegado al pie del panel, dentro de su borde.

**Animación al tocar.** Una firma de los seis controles (TIME, MIX, FDBK, SPREAD, PITCH, PING-PONG) arma un pulso
de 16 fotogramas que recorre los ecos de dentro afuera en el acento de la página; decae con `ui.frame` y con
`ANIM_SNAP()` no avanza, así que con ANIM OFF no se mueve nada y con el bus en silencio los fotogramas son iguales.
Antes el dibujo saltaba a la geometría nueva sin decir que había cambiado.

**LOFI y PHASE.** La rampa T.CLK de LOFI (`graph_lofi`, cuatro dientes en NOTE / una rampa en FREE) y la fase
doblada en la rodilla de PHASE (`graph_phase`) eran trazos de 2 px. Ahora pasan por `qz_set()`/`qz_curve()` con
cuatro capas y su propia función de nivel (`lofi_ramp_lvl`, `phase_ramp_lvl`), el mismo motor que ENV, ADSR y las
páginas FX. La banda de LOFI se subió a 88..97 para que la pila no toque el pie «each note restarts» (103).

**Tres emblemas más.** `fx_emblem` gana los tipos 30 (AUTOPAN: el punto de pan orbitando su centro, encendido por
el `vu` de la pista), 31 (SLICER: los ocho peldaños de la compuerta, en la banda 92..112 del panel, que estaba
vacía, y encendido por el patrón de la rejilla) y 32 (MASTER: el par de faders y el techo del limitador, encendido
por el pico maestro). La misma placa, la misma regla: la geometría es del efecto y la luz es su señal viva.

**El enlace.** Subir el código movió el final de XIP y la comprobación de `tools/build.py` saltó: el código en RAM
quedaba a 8 020 B del final (suelo 8 192). `RAMTEXT` sube 256 B en `firmware/app.ld` (`0x01C739A0` → `0x01C73AA0`,
longitud `0x2E60` → `0x2D60`, la banda de guarda en `0x01C76800` no se mueve).

**El número.** Imagen **582 560 B de 584 306**, **1 746 B libres**; RAM **93 020 de 98 304**, **5 284 B libres**;
pool 10 016, lowbuf 2 572. El suelo de 2 048 B de XIP que se venía usando **no se cumple: faltan 302 B**, y queda
dicho aquí en vez de taparlo moviendo el umbral. Esa profundidad cuesta 1 216 B de XIP frente a v2.42.13; el
siguiente paso de margen tiene que ser código (o `GENRE`/`DSTYLE`/`RECIPE`/`GP` a blob empaquetado), no otra tabla.

**Los píxeles.** `ui_render` barre 217 pantallas × 22 paletas: **0 hallazgos de lint**, 0 alineaciones fuera de su
sitio en 4 261 327 medidas. 139 fotogramas cambian (los seis de delay/lofi/phase/slicer/autopan/master por paleta y
el splash por la versión); la base se regrabó con `ui_pixels.py --update` (3 465 fotogramas).

**Lo que no entra en esta fase.** La cinta del SLICER y la curva del MONITOR no se pasaron al stack (la primera
comparte panel con siete chips y la segunda es una lectura de medidas, no una curva de sonido); los indicadores de
pista de OVERVIEW siguen en su tamaño; y el margen de XIP queda 302 B por debajo del suelo que se venía usando.
## v2.42.13 — FASE 8: los iconos y los keycaps salen de XIP, y el margen que queda medido

Bump sobre `v2.42.12`, sin cambios de comportamiento: los mismos píxeles, los mismos sonidos, el mismo contrato.
Lo que cambia es dónde viven tres tablas frías y cuánto sobra después.

**Lo que se movió.** `AI12_DATA` (las 114 celdas de icono de 12 px), `AI16_DATA` (32 de 16 px) y `KC_DATA` (las
píldoras de tecla y los badges) eran los últimos bloques de bits con **copia cero**: se leían desde XIP con el
decodificador Huffman que comparten. Ahora viajan LZ4 dentro de `LZ4_TAB_BLOB`, `lz4_tables_init()` los reconstruye
en `.bss` en el arranque y `cv_alpha_hc()` —el único camino por el que se lee una celda— llama a
`lz4_tables_need()` antes de tocar el flujo, igual que ya hacía con las caras. El pase de empaquetado compila los
bytes que empaqueta (`-DQG_PRESET_SOURCE`), `gen_lz4_tables.py` descomprime su propia salida y aborta si un byte no
coincide, y los lectores siguen escribiendo `AI12_DATA`/`KC_DATA`: es una macro con el tipo del arreglo.

**El número.** Imagen **581 344 B de 584 306**, **2 962 B libres** contra el suelo de **2 048** (v2.42.12 dejaba
2 506: **+456 B**). RAM **92 976 de 98 304**, **5 284 B libres** contra 4 096; pool 10 016 libres, lowbuf 2 572.
Los 7 956 B de `.bss` que piden las tres copias existen desde v2.40.0, cuando los nombres de los presets salieron
de esa ventana; hasta hoy esa RAM no tenía destino que ahorrara XIP.

**Por qué 456 y no más, medido.** Las tres tablas ya venían codificadas con Huffman: LZ4 sólo devuelve el 6-9 %
(`AI12` 4 024 → 3 746, `AI16` 1 954 → 1 897, `KC` 1 982 → 1 813). Lo que queda en el árbol, con su precio:

| tabla fría | XIP que devuelve | RAM que pide | decisión |
| --- | --- | --- | --- |
| `AF_S_DATA` (cara de 12 px) | **412 B** | 8 920 B | **no**: dejaría RAM en 4 324 B, 228 sobre su suelo, y come el margen de la fase siguiente |
| `AI24_DATA` | 3 B | 220 B | no |
| `str1.1` (las 2 670 cadenas de la UI) | **14 115 B** con zlib / 7 706 con LZ4 | **25 600 B** | no: no hay ventana de ese tamaño, y empaquetarlas a 6 bits rompería los `const char *` de todo el árbol |
| `GENRE` / `DSTYLE` / `RECIPE` / `GP` | ~1,8 KB entre las cuatro | ~4,5 KB | no en esta fase: guardan `const char *` (relocación), hay que cambiarles el campo de nombre primero |

Del lado del código no hay nada gratis: 1 475 funciones, **2 B** de relleno de alineación en todo `.text`, 110 B de
cuerpos duplicados y `-Oz` con `-inline-threshold=1` ya aplicados (`-flto` se midió peor, 7 144 B más, y está
documentado en `tools/build.py`).

**Los píxeles son los mismos.** La barrida de render (2 170 pantallas × paletas) no encuentra ni un hallazgo de
lint ni una alineación fuera; `text_ref_test` compara 6 732 cadenas × caras × paletas contra el renderizador de
referencia con **0 píxeles distintos**, y `ui_nav_test` recorre 14 estados con **0 diferencias** contra un redibujo
completo. La base de píxeles se regrabó sólo por la versión que llevan la cabecera y la consola.

**Lo demás, igual que en v2.42.12.** Mismos nueve sonidos nuevos, mismas categorías (309), misma tabla de niveles,
mismo instalador que acepta la etiqueta con o sin «v».
## v2.42.12 — FASE 7: nueve sonidos que enseñan lo que ADDTV, DRUM y WHEEL saben hacer, y el slot que los pagó

La fase 5/8 dejó declarado un pendiente: los tres motores que el banco no estaba enseñando. Esta release lo cumple
con nueve sonidos —tres por motor—, cada uno en una esquina que las tablas no usaban, todos medidos por la puerta
`preset_levels --scan` y con las tres bases (tabla de niveles, contadores y categorías) regeneradas desde la medida
nueva. El banco pasa de **302 a 311 entradas**: 309 navegables más los dos kits legacy de DRUM.

**ADDTV, 14 -> 17.** `ODD COLUMN` deja SPECTR en 118 sin DRIVE, el único sitio del banco donde el espectro se abre
del todo y la saturación no lo recorta. `FURNACE REED` (DRIVE 84, SUB 40, RES 52) muestra la saturación dentro del
motor aditivo. `DEEP LATTICE` junta STRETCH 122 con SUB 102: el estiramiento de parciales que ningún sonido llevaba
al extremo.

**DRUM, 18 -> 21.** `RUST KIT` dobla a FOLD 62 con DRIVE 52 (el banco sólo usaba el plegado de pasada). `DEEP HOUSE`
lleva DECAY a 116 con TUNE 38, la cola larga y grave que ningún kit tenía. `SWARM KIT` combina MORPH 112, FM 40 y
NOISE 92: los tres motores del kit a la vez.

**WHEEL, 22 -> 25.** `SUB TONE` es la barra de pedal sola (REG 0, SUB 8) con un swell lento. `PERC 3RD` pone la
percusión delante (PERC 4, CLICK 70). `BROKEN ROTOR` es el rotor con drive (ROTOR 2, DRIVE 92) en mono, que el banco
sólo hacía limpio.

**La puerta de niveles, los 311.** `--scan` renderiza cada preset en C2/C4/C6 y a velocidad 1/100/127: **0 recortes,
0 mudos, 0 que ignoren la velocidad**. La auditoría de estructura (`preset_audit_test`) paró `SUB TONE` con SUB = 14,
fuera del rango -8..8 del motor; es 8 —el máximo del rango— y el sonido sigue siendo la barra de pedal sola.

**El pack del banco, reempaquetado desde los bytes del compilador** (el árbol traía el header generado de un estado
anterior), volvió a pasar su propia verificación byte a byte y enseñó lo que la puerta de velocidad tenía delante:
no era un pad de FM6 con KVS 0 sino **cuatro** (`VIBES`, `WARM PAD`, `GLASS PAD`, `PAPER ORGAN`, 0,3..0,5 dB entre
velocidad 1 y 127). Se añaden a la lista declarada de `tests/preset_levels.c`, con su nombre, como estaba `PAD`; el
umbral de 0,5 dB no se toca y cualquier otro sonido que lo cruce sigue siendo rojo.

**El slot pagó los sonidos.** Con los nueve presets el slot de aplicación quedaba en **1 814 B libres** contra el
suelo de **2 048 B** de `tests/resources_test.py`. En vez de tocar el suelo se liberó espacio de verdad: catorce
celdas de icono que ninguna pantalla, página ni test dibuja —las cinco baterías (sustituidas por la batería dibujada
en v1.12.2), `x_usb`, `x_hpf`, `x_tstop`, `x_freeze` (features retiradas con la capa PERFORM), las flechas de octava
y `x_matrix`/`x_gauge`/`x_dyn`— dejan de rasterizarse en 12, 16 y 24 px. `NOT_DRAWN` ya existía para `tape`: **702 B
devueltos**, imagen **581 800 B de 584 306**, **2 506 B libres**. El suelo no se movió.

**La tabla de niveles, con su causa.** `gen_preset_levels.py` corrige cada sonido contra la mediana del banco, y la
mediana se movió al entrar nueve sonidos: **38 entradas se mueven un paso** (±1, ~0,1 dB; las mayores, ANALOG 62/63
+2/+4, FM6 31 −3 y ADDTV 10 +6) y las nueve nuevas entran con la suya (WHEEL 93/93/95, DRUM 93/82/106, ADDTV
115/111/87). No hay sonido fuera del alcance del fader.

**Categorías y nombres, de la misma fuente.** `gen_preset_categories.py` reescribe `docs/PRESET_CATEGORIES.md`,
`web/preset_categories.json` y `build/gen/preset_cats.h`: **309/309** con una categoría primaria cada uno, y los
nueve nombres van al final de `PRESET_NAMES` (offsets 3 182..3 267) para que ningún id existente se mueva.

**Lo demás, igual que en v2.42.11.** Mismo chorus a la velocidad del DSP, mismo instalador que acepta la etiqueta con
o sin «v», mismos emblemas de modelo, misma purga de versiones viejas en `release/` y `site/firmware/`.

## v2.42.11 — El chorus, una sola imagen: la copia duplicada fuera, y el slot otra vez sobre su suelo

Bump sobre `v2.42.10`, del que no cambia ninguna promesa: mismo chorus a la velocidad del DSP (`CH_HZ_X100` vía
`chorus_per_ms()`), mismo instalador que acepta la etiqueta con o sin «v», mismos emblemas de modelo. Cambia **cómo**
se cumple y lo que costaba.

**Dos dibujos del mismo bus, y sólo se arreglaba uno.** La página CHORUS elegía entre `graph_chorus` (`ui_graph.c`) y
`tech_chorus` (`ui_tech.c`, a través de `graph_tech`) según el estado en que llegara; las dos tenían su propia rampa
de RATE, su propio suelo y su propio juego de capas. Por eso el dueño veía cosas distintas en el mismo sitio y cada
fase arreglaba una de las dos. Se retira `tech_chorus`: la página usa `graph_chorus` siempre —tres taps, las
cabezas, el período del DSP y el emblema del modelo, que ahora dibuja la propia gráfica—, y `graph_tech` devuelve
`G_CRATE` a la ruta común.

**El recurso que la puerta pedía, medido.** Con el trabajo de v2.42.10 el slot de aplicación quedaba en **1 402 B
libres** contra el suelo de **2 048 B** de `tests/resources_test.py`, y el repositorio ya venía operando a 2 062 B:
no había margen para añadir nada. En vez de tocar el umbral se liberó espacio: la copia duplicada (~400 B de código
tras optimizar), el emblema del chorus leyendo su ciclo de **ocho muestras** en lugar de muestrear `bg_sin` por píxel
y sin cabeza redondeada, el phaser y el flanger compartiendo un solo cuerpo de «ticks» sin seno ni máscara de fase, y
la curva de la distorsión en tres trazos en lugar de un bucle muestreado. Resultado: imagen **582 240 B de 584 306**,
**2 066 B libres**. El suelo no se movió.

**Lo demás, igual que en v2.42.10.** El fondo oscuro del chorus sigue retirado, el emblema ROOM vuelve a ser cuadrado
(`s−10` y `s−14` concéntricos, centrados), el ENV conserva el borde de ataque con tinta fraccional (ahora una columna
a plena y su vecina al 46 %), FX > CHORUS y FX > DIST tienen emblema de modelo, y el instalador normaliza la «v»
inicial en `web/fm1provenance.js` y en la página con los cuatro casos nuevos de `web/test_provenance.mjs`.

**Repositorio sin versiones viejas:** se mantiene la purga de v2.42.10 — 818 ficheros de paquetes y manifiestos
pasados fuera de `release/` y `site/firmware/`; sólo el paquete de esta release, su manifiesto y el registro de build.
## v2.42.10 — FASE 6: el chorus se mueve a la velocidad del bus, y el instalador deja de rechazar releases

Bump incremental sobre `v2.42.9`. Informe completo en `docs/FASE_6_UI_FX_2026-12-02.md`.

**Lo que estaba mal en el chorus, y se midió.** Las tres vistas del bus —la tarjeta del consola FX, el barrido de la
página FX y la página técnica CHO— calculaban su período con una rampa propia, `1200 − rate·1050/127` ms, es decir
**0,83 .. 6,7 Hz lineales**. El DSP no corre eso: `CH_HZ_X100` (generada en `tools/gen_tables.py`) da
**0,05 .. 6 Hz exponenciales**, el mismo mapeo que usa `chorus_inc`. A RATE bajo la imagen corría hasta **16× más
rápido** que el sonido y la sensación del knob era lineal donde el motor es exponencial: «la velocidad del rate está
mal interpretada». Las tres lecturas pasan por `chorus_per_ms()` (`core.h`), que devuelve el período de la tabla del
DSP, y el avance de fase de la página técnica se calcula a 30 fps con esa cifra en 32 bits (el `ld` de pi32v2 no
tiene `__udivdi3`, comprobado en el enlace).

**El fondo oscuro.** `graph_chorus` pintaba `ux_ground_rows(..., 18, 44, ...)` encima de la placa de la página: la
banda se leía como un rectángulo oscuro detrás de las trazas. Se retira esa capa; la página ya tiene su degradado.
La página técnica CHO pintaba además cinco rellenos `T_SURF→T_THEME` bajo las ondas, también retirados: quedan la
línea de cero y las de cuarto, que es lo que la escala necesita.

**El cuadrado que no era cuadrado.** El emblema ROOM (`fx_emblem`, `case 0`) dibujaba dos marcos de `s−12` de ancho
por `s−14` de alto, con orígenes `y+5` e `y+9`: no era cuadrado y estaba descentrado. Ahora son dos cuadrados
concéntricos (`s−10` y `s−14`) centrados en la placa.

**Mini iconos que faltaban.** FX > CHORUS y FX > DIST eran las dos únicas páginas FX sin emblema de modelo. Se añaden
cuatro formas al mismo lenguaje de las de reverb y delay (`case 20..23`): tres barridos con cabeza viajera (CHORUS),
las muescas del phaser, el peine del flanger y la curva de transferencia doblada de la distorsión, iluminadas por el
retorno real del bus (`fx_vu[3]` / energía), sin animación propia.

**Legibilidad del ENV con ataque bajo.** El tramo casi vertical del frente de `qz_curve` se estampaba como una barra
sólida de 2 px: era el último borde duro que quedaba. Ahora es una columna a tinta plena con una vecina al 52 % y una
tercera al 24 %, el mismo recurso de tinta fraccional que ya usaba el resto de la curva.

**El instalador: «The file to install is damaged … nothing was sent».** No era el paquete: era la comparación.
`labelMatches()` exigía igualdad exacta entre la etiqueta del sitio (`2.42.9`) y la del registro de compilación
(`v2.42.9`), y por eso **rechazaba toda release publicada**. Se normaliza la «v» inicial en las dos copias de la
lógica (`site/webapp/installer/index.html` y `web/fm1provenance.js`), manteniendo la regla de que una etiqueta con
commit tiene que nombrar ese commit. `web/test_provenance.mjs` gana cinco casos: sin «v» pasa, con «V» pasa, una
versión distinta sin «v» se rechaza, y la etiqueta sin «v» sigue obligada a nombrar el commit.

**Memoria, medida.** Los cuatro emblemas y las páginas del chorus crecieron el código XIP ~600 B: la ventana de
llamada desde el código en RAM cayó a **7 580 B de los 8 192** que exige la puerta de `tools/build.py`, y la cola
`.ramdata` de RAMTEXT se quedaba **280 B corta** al subir la ventana. `hc_tab` (1 548 B de LUTs de glifos, construidas
en el arranque) vuelve a `.bss`, que tiene 13,5 KiB libres, y RAMTEXT sube 1 KiB con la longitud bajando lo mismo: la
banda de guarda en `0x01C76800` no se mueve y la ventana de llamada queda en **8 604 B**. Imagen **582 904 B de
584 306** del slot; `.data+.bss` **84 756 B de 98 304**.

**Repositorio sin versiones viejas.** Se retiran **818 ficheros** de paquetes y manifiestos pasados de `release/` y
`site/firmware/` (~195 MB): queda sólo el paquete 2.42.10, su manifiesto y el registro de build; `SHA256SUMS` y
`versions.json` se regeneran desde lo que hay. `CHANGELOG.md` y los informes de `docs/` se conservan como registro
histórico.
## v2.42.9 — FASE 5/8: la medida de niveles sube de C4/v100 a todo el teclado y toda la velocidad

Bump incremental sobre `v2.42.8`. Informe completo en `docs/FASE_5_8_VOCES_2026-12-02.md`.

**Lo que cambia el árbol.** `tests/preset_levels` era una medida que la suite compilaba y **nunca ejecutaba**, con una
nota, una velocidad y 1,5 s: un preset mudo al fondo del teclado, sordo a la velocidad o pasado de escala pasaba
verde. Ahora tiene `--scan`, y es puerta en `tests/run_tests.sh`: cada preset a **C2/C4/C6** y **velocity 1/100/127**,
con sustain y cola tras NOTE OFF, sobre piscina de voces y estado de FX limpios. Falla si algo recorta, si algo es
mudo, o si la velocidad no hace nada.

**Lo que la puerta encontró y se corrigió en el acto.** El arnés sufría contaminación: la piscina y la línea de delay
del preset anterior seguían sonando dentro del render siguiente (ASHRAM leía el mismo nivel a velocity 1 y 127 porque
medía la nota anterior). Se limpia con `voices_boot()` y el clear propio del firmware, `fx_trip(0, CTL)`: con eso
ASHRAM da −80 dB a v1 y −35 dB a v127. Queda **una** excepción legítima en lista blanca —`FM6 4 PAD`, un parche DX
con KVS 0 en todos los operadores— y cualquier otro preset que ignore la velocidad falla.

**Resultado medido (host x86-64):** 302 presets, **0 recortes a velocity 127, 0 mudos en C2/C4/C6**, 0 velocidades
ignoradas fuera de la lista; la tabla por motor está en el informe (§1). La tabla de niveles (`preset_level.c`) se
deja: regenerada con la medida limpia mueve 16 índices de 302, todos ≤ 2 pasos (≤ 0,5 dB), con la misma mediana
(−18,6 dB) y los mismos 21 presets fuera de ±3 dB — mover medio decibel no mejora nada audible.

**Inventario:** 302 presets y la distribución del encargo, exacta (73/34/29/25/22/18/24/37/26/14). Ningún índice de
nivel falta: los huecos son motores retirados. No se retira ni se añade ningún preset en esta fase.

**Cambio de motor:** el ANALOG → LOFI que quedó abierto a **1,55×** mide hoy **0,14×** (454 frente a 3 190 de textura
asentada) y el peor caso de los tres cambios es **0,53×**: el crossfade `XF_ENG` (11,6 ms) y la referencia contra la
textura del motor nuevo lo cierran, sin voces extra.
## v2.42.8 — FASE 4/8: la medida de CPU, corregida y con fuente

Bump incremental sobre `v2.42.7`. El informe completo está en `docs/FASE_4_8_CPU_2026-12-02.md`. Todas las cifras
llevan su clase: build del AC791N (estático, exacto), host x86-64 (reloj real, cuantía 78 ns) o `NOT MEASURED`
(ciclos en la FM-1 física, que no se pueden tomar aquí).

**La corrección.** `tests/target_budget.py` cobraba como "en bucle" todo lo que cae entre la cabeza de un bucle y su
rama de vuelta, incluido el código recto al que sólo se llega saltando desde antes de la cabeza. El cuerpo pasa a ser
lo **alcanzable** desde la cabeza (caída y ramas que no salen del span). Sobre la misma imagen, nueve líneas bajan y
ninguna sube: `BLOCK_PATH` 30 332 → **21 453** (−29 %), `events_block` −29 %, `drum_out` −47 %, `lofi_render` −26 %,
`analog_render` −15 %, `analog_ext` −13 %, `perf_block` −9 %, `wheel_render` −4 %, `fm6_render` −1 %. Los
presupuestos se re-toman de esas cifras (apretarlos no es tapar nada); **`fm1_timer5_irq` conserva su 500 y sigue
rojo**: con la regla nueva su pulso sí es alcanzable desde la cabeza (1 318), así que la explicación de
"colocación de bloques" de la fase anterior queda corregida y el rojo es real.

**Lo medido, por motor** (estático, una voz): ANALOG 117+152, PHASE 100/119/23, LOFI 148/83, VOICE 247, WHEEL 241,
DRUM (camino completo) 1 001, NOISE 245, FM6 (camino completo) 400. Todos en o por debajo de su presupuesto.
**Por FX:** la capa completa 335, ROOM 152, SPRING 127, SLICER 801, matriz 55. **Por escenario:** bloque de audio
21 453, ISR de audio 110, división entre núcleos 98. **UI** (host, fotograma asentado): OVERVIEW 12,7 µs, MIXER 19,0,
PERFORMANCE 25,3, HOME main 46,5, visualizador 131,3 — la UI inactiva no toca el audio, y el visualizador queda como
el mayor coste pendiente.

**Sin cambios de código de motor ni de FX**: el mapa no muestra trabajo que quitar sin degradar calidad, y la medida
que falta para decidirlo (ciclos en la unidad) se declara `NOT MEASURED`. No se rebaselinó ningún umbral para que
pasara nada. `eng_bench` (pasos de 5 µs) se usa sólo para "cabe en el bloque", no para ordenar motores.
## v2.42.7 — FASE 3/8: auditoría de memoria y 6 316 B devueltos al presupuesto SDK

Bump incremental sobre `v2.42.6`. El informe completo, región por región, está en
`docs/FASE_3_8_MEMORIA_2026-12-02.md`. Clase de toda medida: build AC791N (pi32v2 clang + ld) y arnés de host
x86-64; nada de esto es una medida de la FM-1 física (AGENTS.md §4).

**Medido antes de tocar nada** (mapa real del enlazador de v2.42.6):

| Región | Usado / tamaño | Libre | Suelo |
|---|---|---|---|
| `.data+.bss` (presupuesto SDK) | 89 524 / 98 304 B (91,1 %) | 8 780 B | 4 KiB |
| LOWBUF | 25 248 / 32 768 B (77,1 %) | 7 520 B | 1 KiB |
| POOL | 309 128 / 327 680 B (94,3 %) | 11 384 B | 8 KiB |
| NOINIT | 15 696 / 15 696 B | 0 B | 0 |
| RAMTEXT | 12 664 / 12 896 B | 232 B | — |
| XIP (imagen) | 582 244 / 584 306 B | 2 062 B | 2 048 |
| Pilas (enlazador) | usuario 14 080 B, excepción 7 936 B, núcleo 1 7 168 B | — | — |

**La auditoría encontró tres cosas y ninguna era una fuga.** No hay fragmentación (todo es estático y cada ventana
tiene 0 B de hueco de alineación). No hay dos buffers que puedan compartirse sin demostrar antes que no coexisten:
`sec_stage` lo toma el ISR por bandera (`ready`), `proj_scratch` vive durante todo un guardado/carga, `st_buf` es el
staging de almacenamiento y `undo_st`/`mut_anchor`/`song_keep` son imágenes distintas del proyecto, no copias. Lo
que sí había era **memoria de la UI pagando el presupuesto del SDK**: `AF_L_DATA_B` (la fuente de 26 px, 4 948 B,
sólo la lee el dibujo del bucle principal) y `proj_drop_trk` (1 368 B, scratch del parseo de un proyecto de seis
pistas) vivían en `.bss` mientras LOWBUF tenía 7 520 B sin usar y el POOL 11 384.

**Lo que se movió, con la prueba de que es seguro.** `AF_L_DATA_B` → `.lowbuf` (main-loop, NOLOAD, con el ASSERT
del enlazador detrás; la decodifica `lz4_tables_init()` desde `voices_boot()`, que corre *después* de que `main.c`
limpie `_low_start.._low_end`, así que el orden de arranque no la pierde) y `proj_drop_trk` → `.pool`. Ninguno de los
dos lo lee el ISR ni el núcleo 1: no hay memoria de audio movida y no se comparte nada entre núcleos.

**Medido después** — el presupuesto SDK recupera **6 316 B**, y cada ventana sigue por encima de su suelo:

| Región | Antes | Después | Diferencia |
|---|---|---|---|
| `.data+.bss` libre | 8 780 B | **15 096 B** | **+6 316** |
| LOWBUF libre | 7 520 B | 2 572 B | −4 948 (suelo 1 024) |
| POOL libre | 11 384 B | 10 016 B | −1 368 (suelo 8 192) |
| NOINIT / RAMTEXT | 0 B / 232 B | 0 B / 232 B | sin cambio |
| XIP libre | 2 062 B | 2 066 B | +4 |

**Pilas, medidas y no supuestas.** El arnés de host (`tests/stack_watermark.c`, host x86-64) da la cadena más
profunda en **4 991 B** de las 40 tramas de UI (la mezcla de seis pistas con todos los buses, 1 623 B; captura +
empaquetado de proyecto, 0 B más que la trama de la escena), dentro de su presupuesto de 24 576 B. En el aparato las
ventanas son del enlazador (14 080 / 7 936 / 7 168 B) y `fm1_stk_paint` mide el consumo real en la unidad; esa
lectura sigue pendiente de hardware y se reporta como tal.

**Píxeles.** El barrido completo da **3 465 fotogramas idénticos** con la versión anterior: la fase de memoria no
mueve un píxel. Con la versión nueva cambian sólo los 48 fotogramas de ABOUT (paleta × escala), que imprimen
`FELUCCA_VERSION`; la base se regrabó por eso y por nada más.

## v2.42.6 — el sitio publicado vuelve a seguir al firmware, y deja de depender del toolchain

Bump incremental sobre `v2.42.5`. Lo medido y lo que falta está en
`docs/FASE_ADICIONAL_5_PUBLICACION_2026-12-02.md`. Todo esto es CI y build, no una prueba sobre la unidad (§4).

**El síntoma, medido y no supuesto.** El sitio público respondía `v2.29.1` mientras el árbol estaba en v2.42.5, con
`make_release --check` y `coherence_check` en verde. Leído del origen con `tools/site_check.py` y con la API de
GitHub: los seis últimos runs del workflow `emulator` (996 a 1001, del 04:35 al 10:17 de hoy) terminaron en
**failure** en el paso `the emulator`, el trabajo `deploy` quedó **skipped**, y Pages siguió sirviendo el último
artefacto que llegó a publicarse. Ese paso necesita el toolchain de JieLi (el emulador compila las tablas
empaquetadas del firmware) y su descarga desde gitee falla a menudo; el paso del toolchain es `continue-on-error`,
así que el fallo llegaba tarde y en silencio: dos líneas de log y nada más.

**Las tres cosas que se arreglan.**

- `pages.yml` (nuevo): publica el `site/` **comprometido** —el que `make_release.py --sync` escribe desde la
  release firmada de `release/`— y verifica el origen publicado al final contra esa release. No necesita toolchain,
  ni emsdk, ni red más allá de la de GitHub: una descarga de gitee ya no puede dejar el sitio viejo. Falla cerrado
  con `coherence_check` y `web/test_site.py` sobre el árbol comprometido antes de subir nada.
- `emulator.yml` deja de publicar (un solo publicador, como manda la nota de M3.4) y, si el build de destino o el
  del emulador fallan, imprime el log de lo que falló como líneas `::error::`, que es lo que `ci_diag` conserva.
  `ci_diag` guarda además el log **entero** del paso que falla (primeras 100 y últimas 400 líneas), no sólo las
  líneas que nombran un fallo: así la próxima vez el motivo está escrito antes de volver a ejecutar nada.
- `coherence_check.py` leía el hash del paquete y el portal, y **no** la versión: ni `EXPECTED_VERSION` de
  `site/emulator/index.html`, ni el `meta` del instalador, ni la versión de `site/firmware/versions.json` contra
  `FELUCCA_VERSION`. Un sitio atrasado pasaba todas las comprobaciones. Ahora las lee y nombra el número que vio.

**La regla, escrita donde se lee antes de trabajar.** `AGENTS.md` §10 lleva desde hoy la regla permanente del
dueño: cada modificación termina en release (bump de `FELUCCA_VERSION`, build, emulador, sync, check, coherencia,
CHANGELOG, doc, tag, push) y esa release es la que sirven el emulador, el instalador y el sitio; el workflow
publicador comprueba el origen y se pone en rojo si el sitio no quedó en esa versión.

## v2.42.5 — FASE ADICIONAL 4: el orden del barrido no es estado (cada pantalla parte del mismo estado de animación)

Bump incremental sobre `v2.42.4`. Causas, medidas y lo que falta están en
`docs/FASE_ADICIONAL_4_SWEEP_ORDER_2026-12-02.md`. Host x86: nada de esto es una prueba sobre la unidad (AGENTS.md §4).

Añadir la pantalla AUTO PAN al barrido de `ui_render` movió **312 fotogramas** de polvo y medidores que no tenían
nada que ver: el barrido dibuja las pantallas en un solo proceso y cada una heredaba lo que dejó la anterior.
Medido, no deducido, y eran cuatro portadores distintos:

- **El reloj.** `setup()` no reiniciaba `fm1_ms` ni `host_ticks`: el campo profundo y el sistema (`ui_being.c`) se
  dibujaban con la fase que había acumulado el barrido. Ahora cada pantalla arranca en `fm1_ms = 3 600 000` y
  `host_ticks = 3 600 000 000`, **por delante** de cualquier marca que la corrida haya dejado, para que un
  decaimiento con marca de tiempo lea «hace mucho» en vez de desbordarse; y `ui.frame = 10 000 000`, por la misma
  razón (`ui_power_on` ya lo ponía a 0, pero un reloj que vuelve atrás deja las marcas en el futuro).
- **Los medidores de la página FX** (`ui_graph.c`): `vu/hold/hold_t/meter_trk` eran estáticos de función sin vuelta
  atrás. Medido: 72 px de una barra en `GAMMA_fx`. Pasan a `fxm_*` de ámbito de fichero (siguen estáticos) y el
  power-on del arnés (`tests/ui_test.c`, que incluye `ui_graph.c`) los devuelve a nada: el estado con el que el
  aparato enciende.
- **El sistema de HOME** (`ui_being.c`): `pl_ex`, `pl_flash`, `pl_poke_t`, la banda, la estrella y su anillo. Se
  escribió un `ui_being_reset()` y **medido no movía un fotograma** (0 de 3 456 y 3 465 idénticos con y sin él), así
  que se retiró: el XIP vive en el suelo del slot y el código que no cambia nada no se queda.
- **La habitación de la capa** (`ui_layer.c`): se sembraba con `ux.gen`, un **contador** que sube `palette_set`, así
  que la misma capa abría un fondo distinto según cuántas paletas se habían aplicado antes (volcado de `.data+.bss`:
  `ux` era el único símbolo del firmware distinto, byte 44). Ahora se siembra con `ux.bg`: cambia con el tema, no con
  el número de veces que se aplicó.

Además, `fx_preset_flush()` por pantalla (los registros de los buses y `fx_vu`) y un test nuevo que mide el
invariante: `tests/ui_sweep_order_test.c`, nueve pantallas en dos paletas, dibujadas primero, después de AUTO PAN y
de una capa sobre HOME, y con el reloj avanzado como lo harían las pantallas anteriores; **18/18 en 0 px** con el
arreglo y **5 casos en rojo** sin él (probado quitando el bloque de `setup()`).

Medidas de host: con la lista completa y con AUTO PAN saltada, los **3 456 fotogramas comunes son idénticos** (antes:
312 movidos); el barrido da 0 hallazgos de lint, 0 tintas sobre su propio color, 0 píxeles GREY/MONO fuera de
gris/neutro y 0 desalineaciones en 4 261 339 medidas.

El arreglo final cuesta **16 B** de XIP y no pide mapa: `RAMTEXT` y `hc_tab` quedan como en v2.42.4 (la primera
versión, con tres resets en firmware, crecía 512 B y hubo que subir `RAMTEXT`; al medir pieza por pieza sobró casi
todo). Build AC791N: imagen **582 244 B** de 584 306 (2 062 libres, suelo 2 048), `.data+.bss` 89 524 B de 98 304,
código en RAM 3 940 B con llamadas que alcanzan 8 220 B de los 8 192 exigidos, paquete 610 946 B (**FM-1_965**).

La base de píxeles se regrabó **entera** (3 465 fotogramas), y esto hay que decirlo sin adornos: la base anterior
guardaba la fase acumulada de la corrida —los 312 eran sólo la parte que se movía al añadir una pantalla—, así que
hacer la fase reproducible mueve los 3 465. La segunda mitad del encargo («la base con sólo los cambios de los siete
iconos») no se puede cumplir a la vez que la primera; la base nueva ya es reproducible pantalla a pantalla, que es
lo que impide que la próxima mueva 312.

## v2.42.4 — FASE ADICIONAL 4: los breadcrumbs, probados bajo carga (y los tres defectos que tenían)

Bump incremental sobre `v2.42.3`. Las medidas, el escenario y la evidencia que falta de la unidad están en
`docs/FASE_ADICIONAL_4_BREADCRUMBS_2026-12-02.md`. Nada de esto es una prueba sobre la unidad (AGENTS.md §4).

### Los breadcrumbs no podían decir lo que se les pedía

El anillo de la FASE ADICIONAL 3 existía para explicar la pantalla roja, y un escenario de host que reproduce sus
transiciones (`tests/crash_trace_test.c`) encontró tres defectos en él:

- **`FX` latía.** En `fx.c` el `dbg_evt(DBG_EV_FXTYPE)` quedó fuera del `if` que aplica el cambio de modelo (sin
  llaves): corría **en cada bloque**, 43 veces por segundo, así que con ocho ranuras el anillo era `FX FX FX FX` y el
  preset, el motor, la voz robada y la pantalla que precedieron al fallo ya no estaban. Ahora va dentro, y sólo
  cuando el modelo cambia de verdad.
- **La ráfaga de voces robadas expulsaba el resto.** Doce `VOI` seguidos se llevaban las ocho ranuras (medido: el
  rastro quedaba `ENG PST SCR VOI VOI VOI VOI TRA`). `dbg_evt()` ya no gasta ranura repitiendo el código que tiene
  el último: el mismo rastro queda `FX PST ENG PST SCR VOI TRA`.
- **El rastro no sobrevivía al reset.** El anillo vive en `.bss` y `crash`, después del reinicio, imprimía
  `evt=0 --- --- ---`; un cuelgue por watchdog no llega a la pantalla roja y no dejaba nada. Los mismos nueve bytes
  se escriben ahora en `.noinit` (9 B, con una magia contra la RAM sin inicializar) y la consola imprime
  **`evtlast=`** con el rastro del run que terminó.

Además, el cambio de pantalla quedó en un solo sitio (`dbg_evt_page()` en `core.h`): el bucle principal y el
escenario de host llaman al mismo código.

### Medido (host x86)

`tests/crash_trace_test.c`, **14/14 PASS**, ASan+UBSan limpio: el mecanismo (ocho ranuras, orden, las cuatro
impresas, `---` con menos de cuatro, el decodificador y la supervivencia al reset), y una tormenta de 400 rondas ×
8 bloques (3 200 bloques, cinco pistas, doce voces) con preset/motor/modelo de FX/pantalla/robo de voz/transporte:
pico de mezcla 23 055, `fx_bad` 0, ninguna voz fuera del pozo, el slot inerte nunca suena, ningún índice de motor
fuera de rango, y el rastro `FX PST ENG PST SCR VOI TRA` intacto al final. Con cada defecto reintroducido el test
falla con el rastro medido arriba: la corrección está probada, no supuesta.

### Dos herramientas rojas que no eran de este cambio

- `tests/reverb_test.c` afirmaba el comportamiento que `v2.42.3` sustituyó (FEEDBK 120 "crece y se sostiene", TONE en
  los extremos "autooscila"): desde el tope de 32 000 del lazo, 100 y 120 comparten techo y la cola siempre decae
  (medido: −8.3 dB a los 6 s, pico 19 412). Las tres lecturas se reescribieron para afirmar el invariante que existe
  (0..80 igual, cola larga que decae, mismo techo, nunca fuera de escala completa), no para tapar el rojo.
- `tests/lfo_test.c` medía con una ventana de 100 000 llamadas y un reloj de 1 µs: cuantizaba a 0.0 o 100.0 ns y
  fallaba según el tick. La ventana es ahora de dos millones de llamadas (4 órdenes sobre el tick) con el mismo
  umbral de 60 ns: mide 5 ns por llamada, estable.
- `tests/ui_pixels.txt`: 48 frames cambiados y **los 48 son `splash`/`about`/`about_rec`**, las pantallas que llevan
  la versión. Rebasado y verificado: 3 465 frames idénticos después.

### El golden estaba viejo, y el render cambia con `-O1`/`-O2`

`tests/golden.txt` no se tocaba desde `v2.42.1`: con el perfil de la suite, 13 de los 320 renders (los plucks y
campanas que llevan el delay) cambian por el tope de ganancia de `v2.42.3`. Rebasados y verificados a 0 cambiados.

La comprobación destapó algo anterior y más serio: el render **no es idéntico entre `-O1` y `-O2`** y el DSP no usa
coma flotante, así que eso es comportamiento indefinido. `-fsanitize=undefined,bounds` lo nombra:
`eng_analog.c:138`/`:26` y `eng_lofi.c:245` (desplazamiento a la izquierda de un negativo) y `fm6_core.c:591`
(desbordamiento con signo). No se corrige en esta fase; queda como el siguiente candidato real para la pantalla roja.

### Rojos preexistentes que siguen ahí (no son de esta fase)

`tests/target_budget.py` marca `fm1_timer5_irq` sobre presupuesto: 1138 instrucciones, coste 1384 contra 500 (+177 %).
Compilado el commit de `v2.42.3` en un worktree aparte da **exactamente lo mismo** (1138 / 1384), así que el IRQ creció
2.8× desde la línea base de `v2.29.1` en releases anteriores. No se mueve el presupuesto: es una fase propia.

El fallo de la unidad **no se reproduce en el host**; la lista de evidencia que falta (pantalla roja páginas 1 y 2,
`crash` con `evtlast=` después del reinicio, condiciones de reproducción) está en la doc de la fase.

## v2.42.3 — FASE ADICIONAL 3: el pitido del Delay, la captura del fallo y el estrés

Bump incremental sobre `v2.42.2`. No se abre la 3.0, no se oculta la pantalla roja y no se desactiva ninguna
protección. El detalle con las medidas está en `docs/FASE_ADICIONAL_3_ESTABILIDAD_2026-12-02.md`.

### Delay: el feedback ya no puede quedarse sonando

- `dly_fb()` devolvía hasta **1.149** de la unidad desde FEEDBK 100: el repetidor volvía más fuerte de lo que
  entró, a propósito, y el bucle lo sostenía saturando. Con el filtro TONE resonante dentro del lazo, el bus se
  volvía un oscilador: un tono fijo, para siempre. La ganancia del bucle se limita ahora a **32 000/32767 (0.977)**:
  FEEDBK 100 sigue siendo una cola de minutos y **siempre** decae.
- Un seguidor de nivel sobre el lazo (`DLY_GUARD` 22 000) baja la ganancia si algo más amplifica: por debajo del
  guardia el delay es bit a bit el de antes.
- `fx_preset_flush()` no borraba la línea de 128 KB (no cabe en un bloque). Ahora se borra **en 64 rebanadas de
  1 KB, una por bloque** (~46 ms, salida en silencio), al apagar el efecto (MIX 0) y al cambiar de preset **solo si
  el lazo está sonando**, para no cortar la cola de otra pista (issue #106).

Medido (`tests/delay_stability_test.c`, 10/10 PASS): ganancia máxima 32 000; FEEDBK 120 decae de 20 000 a 264 en
2.2 s; FEEDBK 100 sigue sonando y termina; entrada continua deja el lazo en 5 656; un cambio de preset con el lazo
sonando deja el delay en 0; MIX 0→127 en 0; una cola normal sobrevive (8 999).

### Pantalla roja: qué se acababa de pedir

Un anillo de 8 códigos (36 B de `.bss`, un contador y un byte por evento, sin bloqueo) escribe las transiciones que
el informe llama aleatorias: preset (`PST`), motor (`ENG`), modelo de FX (`FX`), voz robada (`VOI`), pantalla
(`SCR`), transporte (`TRA`). La segunda página de la pantalla roja y el comando `crash` de la consola imprimen las
cuatro últimas. El fallo sigue terminando en reset: no se oculta nada.

### Estrés y regresión

- `tests/stress_test.c` (nuevo): NTRK 4 y 5 con **11 y 12 voces**, cambios de preset/motor/FX bajo el secuenciador,
  batería, transporte parado y arrancado: ninguna voz fuera del pool, salida dentro de 16 bits, `fx_bad` nunca
  puesto, bucle bajo el guardia. FEEDBK alto con cambios debajo: decae. Delay encendido/apagado 200 veces: sin tono.
- `dly_echo_test`, `pops_test` (19 escenarios) y `chorus_rate_test`: PASS.
- Sweep de UI tras el bump: 0 hallazgos, 0 píxeles fuera de neutral, 0 desviaciones de alineación; base de píxeles
  rebasada y de nuevo 3 449/3 449 idéntica.

### No medido / pendiente

- Pantalla roja real, watchdog, DMA y reloj de audio: **NOT MEASURED** (solo la unidad).
- El crash no está reproducido: se ha mejorado la evidencia y no ha aparecido en el estrés de host.
- UBSan señala desbordamientos enteros preexistentes en la aritmética fija de varios motores; ASan no encuentra
  ningún error de memoria.

## v2.42.2 — FASE ADICIONAL 2: FX-Master, DELAY, CHORUS, ENV y los glifos de FX

Renovación visual sobre `v2.42.1`. Un bump incremental: no se abre la 3.0, no se toca ningún dato, preset,
proyecto ni parámetro, y no se reemplaza ninguna gráfica funcional por decoración. Todo lo que se describe se
midió con el render real del firmware (`tests/ui_render.c`), no con maquetas. El detalle completo, con las
capturas antes/después, está en `docs/FASE_ADICIONAL_2_VISUAL_2026-12-02.md`.

### FX-Master: las letras y los VU

- `L` y `R` dejan `AF_S` (9 px de mayúscula) por un par dibujado a mano de **4 × 7 px** (`vu_letter()`), en las
  filas propias de la barra y centrados en ella: más pequeños y alineados con su medidor.
- Los VU bajan: `VU_Y0` 70 → **74** y la barra pasa de 8 a **7 px**; el par queda en 74..88 con aire bajo las
  tarjetas y 3 px de separación con la letra.

### DELAY / DELAY RESONANCE: el emblema ya no choca

Era el defecto reportado: la placa del tipo (26 px en `TK_X1 - 31, TK_Y1 - 30`) caía sobre el anillo exterior del
túnel, que se dibujaba hasta `TK_Y1 - 2`.

- Placa de **22 px** (`TK_EMB`) con **3 px de margen** en las dos direcciones.
- El túnel reserva la esquina (`base = TK_Y1 - TK_EMB - 4`, `top = TK_Y0 + 10`): conserva centro y número de
  anillos y no toca la placa.
- Geometría interna reescalada para 22 px (cuadros de **16, 13, 10 y 7 px** en vez de 3 × 3 y 2 × 2 ilegibles):
  el repetidor encendido vuelve a leerse y lleva su pie en acento.
- REVERB, con la misma placa, la lleva a la esquina superior derecha: la respuesta al impulso es más alta a la
  izquierda y la placa tapaba sus últimas barras.

### CHORUS

Suelo del panel (`ux_ground_rows`, tenue), suelo de tres filas bajo la traza delantera y cabezas con halo, cuenta
sólida y fila encendida. Los tres taps, STEREO, TYPE y RATE siguen leyendo los valores del DSP. Se probó y se
descartó una cinta rellena entre taps: a DEPTH alto cubría las trazas y empeoraba la lectura.

### ENV

El frente de la pila une columnas con el peso completo en su fila, el 58 % en la de abajo (grosor de 2 px) y un
42 % en la fila que se deja cuando la curva cambia de fila: el diente de 1 px pasa a ser un degradado. Se probó un
trazo fraccionado 16/16 y se descartó: el píxel al 6 % se pierde en el redondeo a RGB565 y dejaba huecos.

### Mini iconos de FX

- Los cuatro glifos de la página **FX** eran los últimos dibujados planos; usan `cv_icon_card` (relieve, banda
  iluminada, chispa en el pie), con la chispa movida por el **retorno de ese bus**: silencio, frame quieto.
- La chispa respeta la paleta: en MONO usa la tinta del glifo. Sin eso el sweep encontró 6 píxeles verdes fuera de
  neutral en `MONO/fx`.

### Lo que se midió (AC791N build, `build.sh --release 2.42.2`, no es una medida del FM-1)

| | v2.42.1 | v2.42.2 | |
|---|---|---|---|
| imagen | 580 616 B (3 690 libres) | **581 284 B (3 022 libres)** | +668 B |
| RAM `.data+.bss` | 89 492 B de 98 304 | 89 492 B de 98 304 | 0 |
| pool, spare | 11 360 B | 11 360 B | 0 |
| XIP código | 462 688 B | **463 332 B** | +644 B |
| XIP constantes | 113 136 B | 113 160 B | +24 B |

`app.ld`: RAMTEXT sube 256 B (`0x01C732A0` → `0x01C733A0`, longitud `0x3560` → `0x3460`); la banda de guarda en
`0x01C76800` no se mueve y la ventana de llamada vuelve a 8 348 B de los 8 192 exigidos.

### Verificación

- Sweep: 216 pantallas × 22 paletas, **0 hallazgos de lint**, 0 tintas sobre su propio color, **0 píxeles
  GREY/MONO fuera de neutral**, 4 259 224 medidas de alineación con **0 desviaciones ≥ 1 px**.
- `--fxicons`, `--fxanim`, `--idle`, `--bands`: pasan (la placa responde al repetidor vivo, las chispas se mueven
  solo dentro de su celda, un frame quieto no reenvía píxeles).
- `tests/ui_pixels.txt` rebasado en este commit: 220 de 3 449 frames cambian con este trabajo, y después la base
  coincide **3 449/3 449**.
- `ui_render --env` (sonda manual, fuera de la suite): mismo peor desvío que en `v2.42.1` (**9 px** en los release
  de la configuración "normal"). No lo introduce este cambio y queda declarado como pendiente.

### Pendiente, declarado

PHASER, FLANGER, SHIMMER, AUTO PAN, SLICER, M-WIDE y FX LATCH conservan su glifo de tarjeta (relieve + chispa), sin
un dibujo propio. El 3D de morph/filtros, osciladores, LFO, espectros, secuenciador y teclado no se ha tocado en
esta fase.

## v2.42.1 — FASE ADICIONAL 1: cinco pistas, y lo que costaban las seis

Cinco pistas en lugar de seis, con 4 o 5 elegibles, sobre `d21aaee3`. La sexta pista era la que menos sonaba y la
que más costaba: tres arenas de RAM por parte, una columna del MIXER en cada vista de HOME y una ruta más en cada
recorrido del mezclador. No se recorta nada más: ni motores, ni voces, ni presets, ni FX.

### Lo que se midió (AC791N build, `build.sh --release 2.42.1`, no es una medida del FM-1)

| | v2.42.0 | v2.42.1 | |
|---|---|---|---|
| imagen | 579 228 B (5 078 libres) | **580 616 B (3 690 libres)** | +1 388 B |
| RAM `.data+.bss` | 92 528 B de 98 304 (5 776 libres) | **89 492 B de 98 304 (8 812 libres)** | **−3 036 B** |
| pool, spare | 10 336 B | **11 360 B** | **+1 024 B** |
| LOWBUF | 25 248 B de 32 768 | 25 248 B de 32 768 | 0 |
| XIP código | 461 232 B | **462 688 B** | +1 456 B |
| XIP constantes | 113 200 B | 113 136 B | −64 B |

La RAM baja con la pista: `trk[NPART]`, `comb_buf[NPART][COMB_LEN]`, las arenas por parte del pool de voces y los
espejos por pista de `fx.c`, `midi_control.c` y `motion.c`. El pool sube porque las ventanas de voz de cada parte
reparten el mismo pool entre cinco. El XIP sube por el código de compatibilidad: un proyecto de seis pistas se lee
entero y la sexta se descarta en un scratch, así que un FUNC antiguo abre en cinco sin perder nada de las otras
cinco.

### Compatibilidad: ningún proyecto ni preset se pierde

- `proj_unpack_c` acepta `nt` de 5 o 6 (`PROJ_LEGACY_T 6u`); las pistas 6 de un FUNC viejo se parsean a un
  `proj_trk_t` de scratch y se tiran: no se leen fuera de `trk[5]`, no se guarda basura.
- El ajuste guardado `TRACKS 6` (bit `PREF_TRK6` de las preferencias) se lee como cinco y el bit se limpia en
  cuanto se aplica, así que un aparato que venía en seis arranca en cinco, una sola vez, sin preguntar.
- Los presets son por motor y por pista, no por índice de pista: no se tocan.

### Lo que se va con la sexta pista (y por qué)

- **El rol TEX** (la textura, el único rol que vivía en la sexta pista) no tiene parte con cinco: el bombo y los
  cuatro roles melódicos las llenan. `gen.c` lo dice en el sitio donde antes lo encendía con `nlive > 5u`
  (condición que ya no puede ser cierta) en vez de dejar una rama muerta.
- El **sexto mute de pista** del GLO era la tecla negra 6; ahora hay cinco mutes y la negra 6 queda sin asignar.
  **Las cuatro teclas negras de los grupos de DRUM no se mueven**: siguen en las posiciones 6..9 (`FX_KEY0`), y
  los cinco accidentales de FX siguen donde estaban. Lo que se mueve es lo que no existía.

### Los dos fallos reales que salieron por el camino

- `RWAVE_ORDER` tenía 7 entradas para 8 valores de LOFI WAVE: lectura fuera de rango en cada cambio de onda.
- La firma de mutes de `ui_layer.c` indexaba `trk[5]` en la última pista, con seis pistas: fuera de rango.

### Audio bajo carga: medido, no supuesto

`tests/audio_stress` con el peor caso (cinco partes en motores distintos, diez voces, todos los buses —coro,
delay, reverb, DIST—, MIDI y cambios de preset bajo las notas, 8 s de audio, host x86-64):

    peak L 0.302 R 0.302 (0 frames past full scale) · dc −0.0001 · jump 0.151, 0 pasos > 0.5 · nonfinite 0

No hay saturación en el maestro con las cinco partes a la vez: quedan ~10 dB de margen y ni un sample fuera de
rango. La pérdida de pegada de la batería que se reportaba con seis pistas no era recorte del master: era la suma
de una parte más entrando en el compresor/limitador del maestro (LIM_T 18000, ataque 0,1 ms), que baja el mix
entero en cada transitorio cuando hay más partes sonando. Con una parte menos la suma es menor y el limitador
trabaja más lejos de su umbral; el CLIP del maestro (que sí satura a propósito) está a 0 por defecto y no entra.
Este párrafo es una medida de host, no del aparato: en el FM-1 queda por medir con la unidad.

### Tests

- `tests/ui_test`, `project_test`, `poly_five_test`, `five_track_test`, `five_track_live_test`, `morph_five_test`
  (renombrados de `*_six_*`: la cobertura no se borra, se convierte), `load_test`, `poly_parts_test`,
  `poly_phase2_test`, `voice_steal_test`, `audio_stress`, `ui_render --regions` y el barrido de píxeles.
- El golden de píxeles (`tests/ui_pixels.txt`, 3 449 frames) se rebasa porque el MIXER tiene cinco columnas de
  46 px y la portada dice v2.42.1: es un cambio de píxeles querido, no una regresión.
- `tests/five_live_golden.txt` regenerado: la escena es de cinco pistas (3+2+3+1+1 = diez voces).
- `tests/golden.txt` de audio rebasado: 32 de 320 renders cambian (V2.42.1), y la causa está medida, no supuesta.
  `voice_boot` reparte el pool con `share = VDEAD / NPART`: con seis partes cada una arranca con dos slots
  (16/6) y con cinco con tres (16/5). Un acorde de tres notas ya cabía en la ventana propia con cinco y con seis
  pedía prestado un slot a otra parte, así que las notas caen en slots distintos y los motores que guardan estado
  por slot (WHEEL, ADDTV, NOISE) arrancan de otro estado. Los 32 son presets con acorde: ANALOG 51/53/63, PHASE
  03/15, LOFI 05, WHEEL 00..19 (once), NOISE 02, FM6 08/09/10/14/23/35, WTABLE 02/04/20/21, ADDTV 01/04/07 y
  `slicer/song_gate_stut`. Ninguno pierde nota ni nivel: los health checks del mismo test (pico, DC, saturación,
  voces libres tras el release, silencio al final) pasan en los 320.

### Una fila roja, dicha como roja

`tests/target_budget.py` (coste estático de los bucles sobre el desensamblado pi32v2, no una medida del aparato)
marca `fm1_timer5_irq` en 1 389 con presupuesto 500, y en `d21aaee3` —compilado aquí, con el mismo toolchain— esa
misma fila daba 500. No se ha subido el presupuesto (regla del repositorio: una fila roja se arregla o se declara,
no se tapa). Lo medido: la función tiene las mismas instrucciones (1 147 contra 1 151) y las mismas 65 llamadas; lo
que cambia es dónde cae la etiqueta de cabecera del bucle de entrada MIDI (`0x20147be` → `0x201462c`), que arrastra
al span 361 instrucciones de código recto que el compilador colocó entre la cabecera y la rama de vuelta. El modelo
cuenta spans por dirección, no ejecución, así que el salto es de colocación de bloques, no de trabajo por iteración.
Queda declarado como pendiente: o se afina el modelo para no contar el código que la rama de entrada salta, o se
reordena ese bloque en el código fuente.

### Pendiente, dicho como pendiente

- **WASM/emulador**: `sh web/emu/build.sh` con `emcc` 6.0.11 (`$HOME/emsdk`, no en el PATH: `web/emu/build.sh`
  lo busca): `felucca.wasm` de 1 385 673 B, v2.42.1, build `ffe482e95f93`, sha256 `113a56af…9513076`.
- El sitio y el Firmware Hub los escribe `tools/make_release.py --sync` desde ese paquete, en el commit de
  artefactos.

## v2.42.0 — FASE 2/8: lo que se midió para ahorrar, y el presupuesto por familia

FASE 2/8 sobre `83e2b980`. Antes de tocar nada: imagen **579 228 B** de 584 306 (**5 078 libres**), XIP 461 232 de
código + 113 200 de constantes, y la región completa —`app_area_head` 288 + `APP_SLOT` 584 306 + `cfg_tool` 383 +
`cfg` 719 = 585 696 B desde `0x4000`— terminando en `0x92FE0`, **32 B antes de la VM del fabricante**. `APP_SLOT` no
puede crecer ni 33 B: el margen no se negocia, se mide.

### Las cuatro palancas, medidas por separado (cada una con su build)

| palanca | resultado |
|---|---|
| orden de enlace (`--sort-section=alignment`, el actual, contra sin ordenar y `=name`) | el actual es el mejor: los otros cuestan **+136 B** y **+128 B** |
| `-fmerge-all-constants` | **0 B**: no hay constantes duplicadas en la imagen |
| `-fno-jump-tables` | **+1 584 B** |
| duplicados reales en `.rodata` (500 objetos, 22 grupos con el mismo hash) | los 22 son alias de relleno cero: **0 B** |
| metadatos de presets por índice | 310 payloads distintos de 310, 11 defaults de 11, 304 máscaras de 310, 295 nombres de 310 — **deduplicar cuesta más de lo que ahorra** |

Sumadas como resultados reales, no como ahorros teóricos: **0 B ganados y 1 848 B perdidos** en los dos intentos que
empeoraban. El ahorro de esta fase no está en el tamaño: está en que ahora **nadie puede crecer sin decirlo**.

### Nuevo: presupuesto por familia, con test que falla

`tests/asset_budget.py` (enganchado a `tests/run_tests.sh`) suma los símbolos de `.text` por familia y compara
contra un techo medido con su holgura:

| familia | medido | techo | holgura |
|---|---|---|---|
| fuentes (tres caras + keycaps) | 14 575 B | 15 360 | 785 |
| iconos (AI12/AI16/AI24) | 7 747 B | 8 192 | 445 |
| tablas de iconos | 1 170 B | 2 048 | 878 |
| gráficos y animación (`GW_*`, `gw_*`) | 22 686 B | 24 576 | 1 890 |
| datos de presets (`PRESET_BLOB`, `PRESET_NAMES`, `LZ4_TAB_BLOB`) | 18 567 B | 20 480 | 1 913 |

### La palanca que queda, con su número

`.ram_text` (3 792 B) viaja en XIP como imagen de carga y el arranque la copia a RAM: comprimida con el LZ4 que el
firmware ya lleva son **2 375 B**, es decir **1 417 B de XIP**. Necesita un enlace en dos pasadas y tocar el arranque,
así que queda medida y documentada para la fase siguiente, no a medio hacer.

Medido en host: firmware idéntico (mismo código, sólo cambia la cadena de versión), así que los 320 goldens de
audio siguen siendo los mismos; `ui_pixels` rebasa los 48 frames de splash y ABOUT que llevan la versión.
Informe: `docs/FASE2_XIP_2026-12-01.md`.

## v2.41.0 — FASE 1/8: la limpieza que el enlazador ya hacía, y una ventana mal declarada

Primera fase del plan de ocho, hecha sobre el árbol de v2.40.0 y no sobre un informe viejo.

**Lo que se borró** (siete funciones `static` con cero llamadas en firmware, tests, web y tools): `vz_flares()`
(`ui_being.c`), `fm1_wdt_stop()` (`hal/fm1_sys.h`), `fm1_irq_mask()` (`hal/fm1_irq.h`), `fm1_led_key()` y
`fm1_input_scan()` (`hal/fm1_input.h`), `fl_plain_window_init()` y `fl_verify_xip()` (`hal/fm1_flash.h`). Cada una
deja en su sitio el comentario con el motivo y, en el caso de la ventana XIP sin cifrar, los valores de registro
exactos por si una autoverificación futura los necesita. Los 17 símbolos que el compilador también marca sin llamadas
pero que **sí** usan los arneses de host (`tune_*`, `scl_sel_clear`, `dice_*`, `arp_tick`, `cr_field*`, …) se quedan:
borrarlos rompería la suite, que es la que mide el comportamiento real.

**Lo que esto ahorra, medido y sin adornos: 0 B.** `build/felucca.bin` da el mismo SHA-256 antes y después
(`0b58b83bad1311b5…`) porque `tools/build.py` enlaza con `--gc-sections`: el enlazador ya descartaba las siete. Es
limpieza de fuente, no de presupuesto, y el CHANGELOG lo dice así. Los warnings del target bajan de 32 a 26.

**La contradicción que sí había**: `tests/resources_test.py` y `tools/resource_map.py` exigían 64 B libres en NOINIT
y `tools/mem_budget.py` declaraba la misma ventana con piso 0. La ventana acaba en `0x01C7FD50` (boot info, buzón de arranque, tabla de
vectores) y `firmware/app.ld` ya tiene el `ASSERT` que falla el enlace si los búferes no-inicializados la pasan: los
124 B que la auditoría de 2.5.0 midió se los quedaron el informe de crash y los cuatro slots de proyecto. Los tres
herramientas pasan a declarar la misma ventana con piso 0 —la garantía real es el `ASSERT` del linker— y cada una
deja el motivo escrito en su propio archivo; ningún otro umbral se toca.

`AGENTS.md` gana la §11: **una fase es trabajo, no un informe** — si un presupuesto está agotado se libera, se mide,
y se entrega con release desde el mismo commit.

### Medido (build AC791N, antes = después)

| | v2.40.0 | v2.41.0 |
|---|---|---|
| imagen | 579 228 B | 579 228 B |
| `.data+.bss` | 92 528 / 98 304 (5 776 libres) | **igual** |
| XIP libre | 5 078 B | **igual** |
| ventanas | LOWBUF 4 360 · RAM 5 816 · POOL 17 528 · RAMTEXT 8 224 · NOINIT 0 (piso 0) | **igual, todas sobre su piso** |
| SHA-256 de `felucca.bin` sin el cambio de versión | `0b58b83b…` | **`0b58b83b…`** |
| warnings del target | 32 | **26** |

Informe completo, inventario y pendientes: `docs/FASE1_LIMPIEZA_2026-12-01.md`.

## v2.40.0 — los nombres de los presets salen de `.bss`

El piso de RAM (4 096 B libres en `.data+.bss`) estaba rojo por **1 360 B**: el firmware llevaba en `.bss` los
3 183 B del texto de los 295 nombres de fábrica, decodificados del bloque LZ4 en `lz4_tables_init()` al arrancar,
para que `PR_NAME()` devolviera un puntero a una cadena que ya estaba en RAM. Un frame muestra una docena de
esos nombres; los otros los pagaba el arranque entero.

Ahora el texto **se queda en XIP** y cada nombre se decodifica cuando se pide:

- `tools/gen_lz4_tables.py` ya no mete `PRESET_NAMES` en el blob LZ4: lo empaqueta a **seis bits por carácter**
  (el texto usa 34 símbolos distintos, entre ellos el NUL) en `build/gen/preset_names.h`, con el alfabeto al lado y
  la misma prueba de ida y vuelta byte a byte que los bloques LZ4.
- El empaquetado es **posicional**: el carácter *i* del texto es el código *i*, así que cada offset que un
  `preset_t` guarda sigue apuntando a su propio carácter. No hay tabla de índices ni desplazamiento de offsets:
  los proyectos viejos, los presets de usuario y `tools/gen_preset_pack.py` siguen valiendo igual.
- `pn_name()` (`firmware/src/lz4_tab.c`) lee los seis bits de **un** nombre y para en su NUL, en un anillo de seis
  ranuras (`PN_RING`, 108 B). Un puntero devuelto sigue siendo válido seis llamadas después, que es lo que
  necesita un `strcmp` o un `printf` de dos nombres a la vez.
- `PR_NAME()` (`core.h`) pasa a ser `pn_name((unsigned int)(p)->name)`. Ningún lector cambia: los catorce usos del
  firmware copian con `str_cpy`/`ed_str`/`con_puts` o imprimen en el acto, y ninguno está en el camino de audio.

### Medido (build AC791N `--release`, `build/felucca.map`; no es una medición del FM-1)

| | v2.39.1 | ahora |
|---|---|---|
| `.data+.bss` usado | 95 568 B | **92 528 B** |
| RAM libre (piso 4 096) | 2 736 B, **FAIL** | **5 776 B, ok** |
| imagen en el área de app | 581 208 B | **579 228 B** |
| XIP libre (piso 2 048) | 3 098 B | **5 078 B** |
| nombres | 3 183 B `.bss` (bloque LZ4 de 2 478 B en XIP) | **2 388 B XIP + alfabeto de 64 B**, 0 B de `.bss` (anillo de 108 B) |

`python3 tools/mem_budget.py --show`: las cinco ventanas por encima de su piso (LOWBUF 4 360, RAM 5 816, POOL
17 528, RAMTEXT 8 224, NOINIT 0 con piso 0). `python3 tools/ram_report.py`: RAM 92 528/98 304, XIP 99,1 %.

### Verificado (host x86-64, salvo donde dice `[TARGET]`)

- **320 goldens de audio**: idénticos — esto es texto en la LCD, no señal. `[HOST]`
- `tests/ui_render`: **0 findings** de lint, alineación **4 261 800 medidas / 73 lugares / 0 fuera**. `[HOST]`
- `tests/ui_pixels.txt`: **3 449 frames**, 48 rebasados y los 48 son el splash y ABOUT, que llevan la versión. `[HOST]`
- Los nombres decodificados son los mismos bytes: `preset_library_test`, `preset_slots_test`, los JSON de `descdump`
  y el barrido de pantallas comparan el texto contra `params.c`, y no cambian. `[HOST]`

No se toca ni un umbral: el piso de 4 096 B es el que había, y ahora se cumple. `fm6_exp2_tab` (4 100 B) no hizo
falta y se queda donde está.

## v2.39.1 — la chispa de FX > BUSES

Las cuatro tarjetas de **FX > BUSES** (VIEW / TIME / FEEDBK / MIX) editan un *link* de la cadena, y `icon_bus_pk()`
no tenía caso para esa página: devolvía −1 y el glifo nunca recibía paso de chispa. Ahora la página responde al link
que KNOB 1 tiene seleccionado, con los pares que `ui_fxb.c` ya lee para sus propios medidores:

| link | qué responde (`fx_vu`) |
|---|---|
| TRACK | el mayor de los tres envíos (0..2) |
| BUSES | el mayor de envíos y retornos (0..5) |
| DLY / REV / CHO | su envío y su retorno húmedo (1,4) / (2,5) / (0,3) |
| SLI | el envío del bus en el que vive (0) |
| PUNCH / MASTER | la caja de batería y la salida (6,7) |

La garantía no cambia: la chispa sólo se pide cuando el bus suena (`fx_meter_curve(pk) > 20`), así que callado el
frame es el mismo byte a byte, y mientras suena, el cambio queda dentro de las cuatro celdas de 12 px.

### Medido (host x86-64, `tests/ui_render`; no es una medición del panel)

| | 2.39.0 | ahora |
|---|---|---|
| `--fxicons` | ok | **ok**, con dos chequeos nuevos: `fx_buses` callado = **0 px** en cinco frames y 22 paletas; sonando = **36 px dentro** de las celdas y **0 fuera** |
| lint del barrido | 0 findings | **0 findings** (rc 0) |
| alineación por tinta | 4 261 800 / 73 / 0 fuera | **4 261 800 / 73 / 0 fuera** |
| `tests/ui_pixels.txt` | 3 449 frames | **3 449, 57 rebasados** (sólo el splash y ABOUT, que llevan la versión) |
| warnings del target | 32 | **32** |

Los 320 goldens de audio y el del live no se tocan: esto es pintura, no señal.

## v2.39.0 — las tres bandas del glifo, en todas partes

El glifo de las tarjetas se pintaba en tres bandas desde 2.37.0 (arriba encendida, cuerpo, pie en sombra) y el
mismo dibujo seguía plano en otros tres lugares: la tarjeta alta de **MENU > LARGE**, los dos iconos del **pie**
y el **star de las listas** (las filas del navegador de presets y la fila del sonido en la capa EDIT). El mismo
glifo se veía con dos pinturas distintas en la misma pantalla.

- **`icons.c`**: la pintura se separó en `cv_icon_bands()` — las tres pasadas y el centrado de `cv_icon_in`, sin
  el spark — y `cv_icon_card()` la llama con el `w`/`h` ya resueltos. **Nada se mueve**: el centrado es el
  mismo código, celda por celda, y las bandas son las filas del propio glifo (12, 16 o 24 px), que
  `cv_alpha_hc` decodifica desde el principio del stream: ni tabla nueva, ni segundo decode, ni un píxel fuera
  de la celda.
- **`ui_draw.c`**: tarjeta alta (`cv_icon_bands` a 16 px en la línea del pill K1..K4) y los dos iconos del pie
  (12 px sobre la banda de mayúsculas).
- **`ui_graph.c`**: el star de las tres listas (navegador, ranuras de usuario y fila del sonido cargado).
- **`gfx.c`**: `NRAMP` 20 → **26**. Tres bandas piden tres rampas por par (tinta, fondo) donde el pase plano
  pedía una, y PRESETS y MIXER pasaron de 17 a 22 pares: el barrido lo dijo con dos *findings* (22 rampas
  reconstruidas por frame, el límite es 2). Seis ranuras son **232 B de `.bss`** y 0 B de XIP.

### Medido (host x86-64, `tests/ui_render`; no es una medición del panel)

| | antes (2.38.1) | ahora (2.39.0) |
|---|---|---|
| lint del barrido (216 pantallas × 22 paletas + barrido de páginas/valores) | 0 findings | **0 findings** |
| alineación por tinta | 4 261 800 medidas, 73 lugares, 0 fuera | **4 261 800 / 73 / 0 fuera** |
| `tests/ui_pixels.txt` | 3 449 frames | **3 449, 2 591 rebasados** (los glifos cambiaron de pintura y el splash/ABOUT llevan la versión) |
| imagen | 580 936 B | **581 080 B** (+144 B) |
| `.data+.bss` | 95 336 B (2 968 libres) | **95 568 B (2 736 libres)** — el piso de 4 096 B ya estaba en rojo desde 2.38.0 |

Los 320 goldens de audio y el del live **no** se tocan: esto es pintura, no señal.

## v2.38.1 — barrido de código muerto: lo que nadie llamaba, fuera

El firmware se compila como **una sola unidad** (`felucca.c` incluye los 88 `.c`), así que el compilador del
target, con los mismos flags del build, sabe exactamente qué `static` no alcanza nadie. `tools/build.py` pasa
`-Wno-unused-function` (el build no se ensucia con ellas): un pase con `-fsyntax-only` y
`-Wunused-function -Wunused-variable` sobre el mismo preprocesado dio la lista, y cada nombre se cruzó después
contra **todo** el repositorio —`firmware/`, `tests/`, `web/`, `tools/`, `docs/`— para separar "el firmware no lo
usa" de "sólo lo usan los tests", que no es lo mismo.

**Borrado (cero referencias en cualquier TU):**

- **`firmware/src/ui_organic.c`**, 283 líneas y diez primitivas de dibujo (el line art de las placas de JIANT):
  lo incluía sólo `ui_graph.c` y ninguna de sus funciones se llamaba desde ningún sitio. Con él se fue su
  generador `tools/gen_ui_shapes.py` y el paso `ui_shapes.h` de `tools/build.py` — **50 300 B** de cabecera
  generada que ya no incluía nadie—, y la mención de esa cabecera en `AGENTS.md` y en `tools/table_sizes.py`.
- `hexs` (`main.c`), `dbright` (`song_dice.c`), `lfo_lvl` y su `lfo_ctx_t` (`ui_graph.c`), `panel_alert`
  (`ui_graph.c`, declaración y cuerpo), `scl_chord_offsets` (`ui_scl.c`), `gen_page` (`gen.c`),
  `ux_ground_bands` (`gfx.c`), `hv_route_name` (`ui_homeviews.c`).
- Declaraciones muertas que el compilador nombró: `i` (`midi_control.c`), `gx` y `ec_frame` (`ui_being.c`),
  `e` y `top` (`ui_graph.c`), `tms` (`ui_tech.c`), `BKPOS` y `p` (`ui_layer.c`, con el comentario que explicaba
  la tabla).
- **`tools/build_windows.py`**: un envoltorio Windows→WSL que nada referenciaba y que traía `/home/fred` escrito
  a mano.

**Duplicados.** Un comparador de cuerpos normalizados sobre `firmware/src` y `firmware/hal` encontró cuatro
pares: `hv_sound_name`/`sound_name` (diez líneas idénticas: queda una definición y una declaración adelantada en
`ui_homeviews.c`, que se incluye antes) y tres que **se quedan**: `motion_guard`/`msc_guard` y
`mut_rr`/`dk_rr` son envoltorios locales de tres líneas en módulos que no se conocen; unificarlos acopla
`motion.c` a `morph.c` y la UI al proyecto por menos de lo que ahorran. **Tablas redundantes**: un barrido de los
arrays literales de `firmware/src` y `build/gen` no encontró ni un duplicado; la única tabla sin consumidor era
`ui_shapes.h`, que se fue con el módulo. **Includes**: el único que apuntaba a código muerto era el de
`ui_organic.c`.

**Lo que se miró y se dejó, con el motivo.** Los ayudantes del HAL que nadie llama (`fm1_wdt_stop`,
`fm1_irq_mask`, `fm1_input_scan`, `fm1_led_key`, `fl_plain_window_init`, `fl_verify_xip`) son API de driver
`static`, no ocupan imagen y son la superficie documentada del hardware; y las que sólo llaman los tests
(`fm6_notes_clear`, `tune_save`/`tune_equal`/`tune_init`, `slicer_reset`, `gen_power_on`, `click_beat_now`,
`arp_tick`, `cr_field*`, `mc_cost`, `motion_replace_track`, `mut_progress`, `dice_all`, `dice_print`,
`scl_sel_clear`) son alcanzables: borrarlas rompe la suite. En `web/` no hay código sin usar (`package.json` es
obligatorio: los `.js` cargan como ESM y los tests los importan), `assets/screenshots` y `assets/icons-svg` son
arte fuente, y `site/firmware/*` son los paquetes históricos que el portal sirve. `assets/ui-shapes/plates.svg`
(**430 KB** de arte original) se queda como fuente: el módulo que lo dibujaba ya no está, el SVG sí.

**Medido (AC791N con `./build.sh`, host x86-64 con `tests/regress` y `tests/run_tests.sh`):** imagen
**580 936 B** de 584 306 (−48 B), alcance de llamada del código en RAM **8 524 B** (+48), `.data+.bss`
**95 336 B** sin cambio, **320 goldens: 0 cambiados, 0 perdidos**; `ui_pixels`: 3 449 fotogramas idénticos (no se
movió una pantalla), y la suite completa en verde. El remanente de la convención: `ui_graph.c` tiene un `pa`/`pb`
que el compilador avisa como *puede quedar sin inicializar*; se anota, no se toca aquí.

## v2.38.0 — el crossfade del cambio de motor lo lleva el audio, con el sonido que sonaba

Quedaba un rojo en TRACKS: ANALOG → LOFI con un acorde sostenido saltaba **5 028** en los 10 ms siguientes contra
una textura asentada de 3 237, **1,55 ×** sobre el umbral de 1,5 (`tests/hostsim.c`, `xfade_test`). No faltaba
crossfade: `voice.c` ya apaga en 16 bloques (`XF_ENG`, 11,6 ms) **con los valores viejos** y devuelve las notas
sostenidas al motor nuevo con otro fundido de entrada de 16. Faltaba de dónde salían esos valores: `xf_snap`, el
único que los guardaba, lo escribía `ui.c load_begin` —**un track a la vez**, y leyendo `t->p` desde el main loop
**con la IRQ del audio encendida**—, así que todo camino que cambia sonido o motor sin pasar por ahí (el engine por
paso de `song_play.c`, `project.c`, `userpreset.c`) fundía con el preset **nuevo** ya puesto encima.

Medido antes del arreglo: en el bloque del cambio `xf` recorría 16 → 0 como siempre y los seis voices se apagaban,
pero al primer sample la señal saltaba de +2 987 a −2 041 —5 028— mientras el mayor salto *dentro* de ese bloque
era 308: el nivel (94), el filtro y el envelope ya eran los de LOFI.

**Ahora los guarda el propio ISR, por track.** `track_t.pc_old[P_E0]` (los valores comunes; los del motor siguen en
`pe_old`) se refresca al final de cada bloque que renderizó voices y el fundido renderiza con `pc_old` + `pe_old`.
`xf_snap` y el bloque de `load_begin` desaparecen: el audio deja de depender de que quien cambia el sonido se
acuerde de copiarlo, cubre los seis tracks de una sección y ya no lee `p` con la IRQ encendida.

**Medido después (host x86-64, mismo `xfade_test`, umbral `at > ref * 3 / 2` sin tocar):**

| cambio, 10 ms después | antes | después |
|---|---|---|
| ANALOG → DIGITAL (cola de release) | 234 (0,34 ×) | **169 (0,24 ×)** |
| ANALOG → PHASE (acorde sostenido) | 387 (0,53 ×) | **387 (0,53 ×)** |
| **ANALOG → LOFI (acorde sostenido)** | **5 028 (1,55 ×)** | **454 (0,14 ×)** |
| peor de los cuatro | 1,55 × FAIL | **0,53 × ok** |

`tests/regress`: **320 goldens, 0 cambiados, 0 perdidos**; ni un `--idle`, `--regions`, `--bands` ni `--headers`
se mueve (no hay UI en este cambio). `tests/hostsim` completo: todas sus comprobaciones en verde.

**Lo que costó, y lo que casi costó.** El campo va **al final** de `track_t` a propósito: en medio movía el offset
de todos los campos siguientes y el código que los alcanza crecía **1 584 B de XIP** por 40 líneas (el alcance de
llamada del código en RAM caía de 8 452 a 6 868 B y el build lo rechazaba). Al final: imagen **580 984 B** de
584 306 (3 322 libres, 16 B menos que 2.37.0), `.data+.bss` **95 336 B** de 98 304 (2 968 libres: +1 428 de
`pc_old` por seis tracks, −254 de `xf_snap` y el relleno), alcance **8 476 B**, paquete **610 946 B**. El refresco
es un `memcpy` de 238 B por track y por bloque **que renderizó voices** (un track mudo no paga nada), en una
función `noinline` para que el bucle exista una vez.

`tests/ui_pixels.txt`: cambian **48** fotogramas y sólo ésos —splash y ABOUT en las seis paletas y sus dos
variantes—, que dibujan `FELUCCA_VERSION` y la fecha de compilación; ningún otro de los 3 449 se mueve.

## v2.37.0 — los iconos de las tarjetas de FX: profundidad, gradiente y una chispa con señal

El emblema de las páginas técnicas se renovó en 2.34.0, pero **no es el icono** que se veía en DIST, en FX > BUSES
ni en las tarjetas de DLY 1/3 y 2/3: ésos son los 12 px de `param_icon()` (`icons.c`), y seguían siendo una sola
pasada de una sola tinta, los mismos píxeles en todos los temas y con el bus a cualquier nivel. Ahora se pintan:

**Profundidad.** `cv_icon_card()` dibuja el glifo en tres bandas: los dos quintos de arriba en una tinta tirada
hacia el color del texto, el cuerpo en `fg` y el pie un escalón hacia la tarjeta. La celda conserva sus 12 px y su
sitio (nada se mueve ni se recentra), y el glifo se lee iluminado desde arriba en vez de estampado. **Se probó y se
tiró** la sombra corrida 1 px abajo y a la derecha —el truco de 16 bits de siempre—: a 12 px rellena los contrazo-
los de un glifo fino (los tres aros de TYPE, los trazos de SIZE) y el icono se convertía en una mancha. Las tres
bandas no cuestan un píxel que el glifo no tuviera ni una tabla nueva: `cv_alpha_hc()` decodifica fila a fila desde
el principio, así que un `h` más corto **es** la parte de arriba del glifo.

**Gradiente.** Esas tres bandas, sobre el borde cálido que los iconos ya tenían (`ramp()` y su `hot`): arriba la
tinta de más contraste, abajo la que más se hunde. Las ráfagas de rampas por fotograma siguen en **0**: los pares
(fg, caliente) de las cuatro tarjetas ya estaban en la caché, así que el barrido no reconstruye ninguna.

**Una chispa con señal, y sólo con señal.** El pie del glifo lleva **un** escalón de 2-3 px encendido, en el calor
de la paleta (`heat_col`) y tan arriba como suena el bus; su sitio avanza en ocho pasos, uno cada ocho fotogramas
(unos 3 por segundo). El paso lo recibe la tarjeta del bus **de su propia página** (`icon_bus_pk()`: `fx_vu[0]`
para DIST, `[4]` para DLY, `[5]` para REVERB, `[3]` para CHORUS) y sólo se pasa si el bus está sonando, así que
**una página callada dibuja los mismos bytes fotograma tras fotograma** y sigue sirviéndose de la caché de la
tarjeta (`draw_column` mete el paso en la clave). Con el bus sonando, la tarjeta se redibuja entera una vez cada
ocho fotogramas: en el host, el redibujado de cabecera más cuatro tarjetas mide 125 µs (sólo la razón significa
algo en el aparato).

**Medido (host x86-64, `tests/ui_render` y `tests/regress`):** 0 hallazgos de lint y **4 261 800** medidas de
alineación con **0** desplazadas —el mismo número que en 2.36.0, así que ningún icono dejó de dibujarse—; de las
3 449 imágenes del barrido cambian **2 147**, y todas dentro de las celdas de 12 px (GAMMA no cambia en DLY: sus
paletas con chaflán ponen un dial en la fila de la etiqueta y no dibujan icono). Los **320 goldens de audio: 0
cambiados, 0 perdidos**: esto es dibujo, no DSP. Nueva garantía en el barrido (`--fxicons`, la propia página DLY con
el bus a 12 000): doce fotogramas cambian **36 px dentro de las cuatro celdas y 0 fuera de ellas**, y con el bus
callado las cuatro tarjetas son el mismo byte.

**Y lo que costó en el aparato:** la imagen **581 000 B** de 584 306 (**3 306 libres**, +576 B), `.data+.bss`
**94 152 B** intacta (4 152 libres). Las tres pasadas del glifo crecieron el código XIP lo justo para que el
alcance de llamada desde el código en RAM bajara a 7 940 B de los 8 192 exigidos: `app.ld` sube RAMTEXT otros
**512 B** (0x01C730A0 -> 0x01C732A0, largo 0x3760 -> 0x3560, la banda de guarda en 0x01C76800 no se mueve) y el
alcance queda en **8 452 B**.

## v2.36.0 — HOME MIXER y HOME PERFORMANCE: profundidad sin gastar nada

Dos pantallas que se miran todo el tiempo y que eran rejillas planas sobre un degradado. Lo que cambia y por qué:

**Los medidores tienen ranura y punta.** `hv_seg` dibuja ahora una fila más oscura bajo las celdas y otra más clara
sobre el borde superior (dos píxeles por medidor), y las dos últimas celdas encendidas se mezclan hacia el color
del texto: el nivel deja de ser una barra pegada a la pantalla y su extremo se lee de un vistazo. Lo usan las seis
filas del desk, los cuatro medidores del master, las cuatro barras de ARP y el fader de cada pista — un solo
cambio, seis sitios.

**El desk tiene filas.** Una hairline entre cada par de pistas y un riel de 2 px en la pista que los encoders
están moviendo: antes la selección era sólo un cambio de color en «T1», y seis filas de números sin nada entre
ellas se leían como un bloque.

**MIXER separa la mesa del master** con una línea en 146, y PERFORMANCE pone una bajo TEMPO y hairlines entre las
cuatro filas de ARPEGGIO, así el bloque de arpegios se lee como tabla en vez de como lista.

**Lo que se probó y se tiró:** dos placas redondeadas (una detrás de MASTER, otra detrás de los cuatro KNOBS) para
agrupar por superficie. Se renderizaron y se vieron: tapaban la fila LEVEL y el `SWIPE`/`TEMPO`, y el lint del
barrido **trata un rectángulo redondeado como celda**, así que todo glifo encima «se sale de su celda» — 2 640
hallazgos. Fuera. También salió una hairline en 44 que caía sobre la regla del título y se leía como línea doble,
y la regla sobre KNOBS, que dejaba el bar de SWING, la regla y el título en 11 px.

**Medido:** imagen **580 424 B** de 584 306 (**3 882 libres**, +240 B), `.data+.bss` **94 152 B** de 98 304 (4 152
libres, sin tocar), 0 hallazgos de lint y 4 261 800 medidas de alineación con **0** desplazadas. El código creció
lo justo para que el alcance de llamada desde el código en RAM bajara a 8 000 B de los 8 192 exigidos: `app.ld`
sube RAMTEXT **512 B** (la banda de guarda en `0x01C76800` no se mueve) y el alcance queda en **8 512 B**.

## v2.35.2 — el informe final viaja en su propia release

Fase 3/3 cerrada. Esta versión no cambia producto: lleva `docs/INFORME_FINAL_2026-11-30.md` (matriz de lo
cerrado, lo que quedó abierto, las medidas y lo que no se pudo medir) y la línea base de CPU rebaselineada.
Se publica con sus artefactos porque una puerta en rojo (`release_due --strict`) no se deja así: el paquete,
el manifiesto, el emulador y el sitio salen otra vez del mismo commit.

El detalle de lo auditado está en el informe; el rojo que sigue abierto es el cambio ANALOG → LOFI a 1,55 × del
umbral de 1,5 en `TRACKS`, con su corrección identificada (crossfade corto en el cambio de motor) y sin tocar
el DSP sin medirla.

## v2.35.1 — el golden del live, que la nivelación de 2.32.0 había dejado atrás, y dos rojos que no se tapan

**Un test que llevaba cinco releases sin poder pasar.** `six_track_live_test` compara el audio renderizado
segundo a segundo contra `tests/six_live_golden.txt`, grabado en **v2.29.1**. La nivelación de presets de
2.32.0 cambió a propósito la ganancia de fábrica de 58 sonidos, así que ese audio **tenía que** cambiar y el
golden no se regeneró: hoy sólo coincidían **3 de 61 segundos**. Regenerado con `SIX_LIVE_ACCEPT=1` y
justificado aquí; el test pasa y las demás comprobaciones del mismo escenario (diez voces sonando en todos los
bloques, sin robo de voz, sin muestras fuera de 16 bits, sin clics fuera del punch-in, p99.9 bajo el deadline)
ya estaban en verde, así que el audio nuevo es el correcto y el golden era el viejo.

**Dos rojos que se reportan como rojos.**

1. `TRACKS`, cambio de motor **ANALOG → LOFI con un acorde sostenido**: el mayor salto de muestra en los 10 ms
   siguientes es **5 028**, contra **3 237** de la textura asentada de LOFI → **1,55 ×** contra un umbral de
   1,5. Reproducible en un host tranquilo (no es contención). LOFI cuantiza en escalones grandes y el paso del
   cambio cae un 55 % por encima de su propio escalón: es un borde, no un corte (un corte real mide varios
   múltiplos). **No se toca el umbral y no se toca el DSP a ciegas**: la corrección correcta es un crossfade
   de pocos milisegundos en el camino del cambio de motor, y eso se mide con el test delante en la próxima
   fase, no en el cierre de una release.
2. `tests/key_custody_test.py`: **NOT MEASURED**, el entorno no tiene el módulo `cryptography`. No es un
   aprobado; queda declarado.

**Nada de producto cambia en esta versión**: el firmware es byte por byte el de 2.35.0 y los artefactos se
regeneran desde este commit porque la política del proyecto exige que el paquete y su registro salgan de la
misma revisión.

## v2.35.0 — el manifiesto dice lo que se comprobó, y las cifras de la documentación son las del árbol

Fase final de auditoría. Lo que entró es poco código y mucha verdad comprobada; lo que sigue es lo que se midió.

**El `checks: {}` tenía una causa concreta, y era un archivo, no un olvido.** `build.py` sí rellena los checks
(`checks: ok`, las notas del linker, la identidad del producto) y escribe `build/manifest.json`. Después,
`web/emu/build.sh` llama a `tools/build_manifest.py` para plegar el manifiesto del emulador en ese mismo
archivo, y esa llamada hacía `collect()` **sin** checks: el registro se reescribía con `{}` y
`make_release.py` copiaba ese `{}` a `release/build-manifest-*.json`. Los artefactos estaban comprobados; el
papel decía que no. Desde 2.30.0 todas las releases publicaron ese vacío.

Corregido en los dos lados: `build_manifest.prior_checks()` traslada los checks ya escritos **sólo si la
versión y el commit coinciden** (que es el único caso en que hablan de estos bytes), y `make_release.py`
**se niega a publicar** un `build-manifest` sin checks, con el mensaje que dice qué reejecutar. A partir de
2.35.0 el manifiesto publicado dice qué se verificó: es el final de un `{}` que duró cinco releases.

**Presets: 302, contados, no heredados.** El banco no se toca en esta fase; se comprueba. `preset_level.c`
suma 73 + 34 + 29 + 25 + 22 + 18 + **24** + 37 + 26 + **14** = **302**, y `tests/preset_levels` mide esos
**302** sonidos (los 24 de NOISE y los 14 de ADDTV están, no faltan dos como en el árbol de 2.30.0, cuando eran
22 y 12 y sumaban 298 entradas con 296 navegables). La frase «10 motores» de `BUILDING.md` se queda: son los
que se muestran; lo que cambia es el conteo de presets, que decía **296** y ahora dice **302**, que es lo que
imprime el test y lo que ofrece el emulador.

**Lo que NO se toca, y por qué.** Los `583 612` que aparecen en `CHANGELOG.md` son **entradas históricas** del
diario, no afirmaciones sobre hoy: describen el slot de entonces y se conservan como evidencia. La explicación
viva del `APP_SLOT` de **584 306** está en `docs/RELEASE_POLICY.md` desde 2.32.1, con la aritmética del mapa y
el área real de la app terminando en `0x92FE0`. Reescribir el diario para que parezca coherente sería fabricar
historia.

## v2.34.0 — los emblemas de FX: el tren de repeticiones, y dos ideas que se probaron y se tiraron

Trabajo sobre `fx_emblem()` (`ui_tech.c`), el emblema de 26 px que cada modelo de delay y de reverb lleva en su
página. Lo que se hizo, y lo que se midió para decidirlo:

**Lo que entra — DIGITAL y ANALOG tienen un tren de repeticiones.** La geometría de los dos túneles no se mueve
ni un píxel (la vibración de la FASE 7 no vuelve). Lo que hace ahora el emblema es iluminar un escalón que
recorre los anillos de fuera hacia dentro, uno cada cuatro frames en DIGITAL y uno cada seis en ANALOG, **sólo
si el bus está produciendo repetición** (`hot > 8`): con el delay callado los dos frames consecutivos son los
mismos píxeles, así que en reposo no hay animación. Es movimiento de color, no de posición: eso es lo que se
pedía y lo que el barrido puede probar.

**Lo que se probó y se tiró, con el render delante:** un realce de placa (una fila iluminada arriba y otra en
sombra abajo, dentro del borde) y una fila clara en el borde superior de cada anillo. En teoría es
profundidad; a 26 px sobre estas paletas las dos filas leen como **dos barras cruzadas** y el dibujo del
emblema queda como un sándwich entre ellas, y la fila por anillo convierte el túnel de DIGITAL en un bloque
amarillo sin anillos. Se renderizaron las dos y se descartaron: el código de la placa queda con su línea y una
nota que dice por qué.

**Medidas:** 14 de los 3 449 frames cambian (los que tienen el bus sonando), lint 0 hallazgos, 4 261 800
medidas de alineación con 0 desplazadas; imagen 580 184 B de 584 306 (4 122 libres, +96 B por el tren) y
`.data+.bss` sin tocar (4 152 libres). `ui_pixels` actualizado en esos 14 frames: la diferencia es el color de
los anillos, ningún elemento se movió.

## v2.33.2 — el camino compuesto de RAM/XIP, medido: no existe (y el suelo de RAM ya está verde)

Pregunta: liberar `.bss` y gastarlo en empacar la cara de fuente de 16 px, ¿cierra el suelo de RAM y libera
XIP a la vez? **Medido con el build de 2.33.1: no.** Primero, el suelo de RAM ya se cumple —`FELUCCA_UAC=0`
dejó `.data+.bss` en 94 152 B de 98 304, o sea **4 152 B libres contra un suelo de 4 096**—; los 1 528 B eran
de 2.32.1. Segundo, la aritmética del compuesto:

| pieza | bytes |
| --- | --- |
| `AF_S_DATA` | 8 920 |
| empacada (LZ4 sobre los bytes del header generado) | 6 582 → **ahorra 2 338 de XIP** |
| buffer que necesita en RAM | 8 920 |
| `.bss` libre | 4 152 |

Para juntar los 8 920 hay que liberar 4 768, y el único candidato es `fm6_exp2_tab` (4 100 B): volverla
`const` cuesta +4 100 B de imagen y deja el suelo de RAM en **−668 B**, con la imagen ganando sólo 2 338 B.
El escenario compuesto empeora las dos cosas. El detalle está en `docs/RELEASE_POLICY.md`, con la única
variante que sí existe (empacar por glifo, ~2 100 B de XIP por ~200 B de RAM, y una reescritura del camino de
`cv_text` que no es un cambio de tabla).

Sin cambios de producto: esta entrega es la medición y su documento.

## v2.33.1 — la primera extracción de `draw_columns`, medida: 96 B y ni un píxel movido

La prueba que faltaba del refactor, hecha sobre un bloque real en vez de sobre una intuición. El bloque de
**AUTO LIST** (45 líneas, el más autocontenido de `draw_columns`) sale a `dc_events()`, una función propia con
su propio `val`, `__attribute__((noinline, cold))` —corre una vez por frame como mucho— y su sección
`.text.cold` (el compilador la puso aparte: 648 B).

| medida | antes | después |
| --- | --- | --- |
| `.text.draw_columns` | 13 956 B | **13 360 B** (−596) |
| `.text.cold.dc_events` | — | 648 B |
| imagen | 580 184 B | **580 088 B** (−96) |

**Lo que esto dice del camino que pedías, y por qué no lo seguí 20 veces más:** el código extraído es el mismo
código, así que la extracción devuelve lo que cuesta (596 de 648) y sólo gana lo que el compilador ahorra en
presión de registros y en relleno de alineación: 96 B por bloque. A ese ritmo, 2 KiB pedirían **veinte**
extracciones —veinte builds de cuatro minutos— para un neto que tiende a cero: no hay duplicación que
factorizar (medido antes: 8 997 instrucciones en `ui_input_frame` sin una sola secuencia de seis que se repita
más de dos veces).

**Verificación de esta extracción:** 320 goldens de audio **0 cambiados**, 3 449 frames de `ui_pixels`
**idénticos a la línea base**, barrido de UI con 0 hallazgos de lint y 4 261 800 medidas de alineación con 0
desplazadas. La extracción se queda porque es gratis y deja `draw_columns` 596 B más chico y más legible; no se
presenta como la solución del margen.

### Instalador y emulador

Comprobados en el árbol de 2.33.0, no supuestos: `site/webapp/installer/index.html` lleva
`meta.version 2.33.0`, el paquete `felucca-2.33.0.fwsc` con su sha256 y `site/emulator/index.html` declara
`v2.33.0` con el WASM de ese commit (`d431cc25…`, 1 380 456 B). Cada release los regenera con
`make_release.py --sync`; esta los vuelve a regenerar para 2.33.1.

## v2.33.0 — la entrada de audio USB, fuera: 4 KiB de imagen y 2,5 KiB de RAM, y la batería rediseñada

**Decisión de producto: `FELUCCA_UAC=0`.** La entrada de audio USB —el master transmitido por el cable como
PCM de 16 bits a 44,1 kHz— queda apagada en el build publicado, con el mismo patrón que ya tenía el
consola de diagnóstico: un build de diagnóstico pone `FELUCCA_UAC=1` y la recupera. USB sigue enumerando
para MIDI IN/OUT y para el almacenamiento.

Medido en el enlace AC791N (`./build.sh`, mapa y `_bss_end` del propio build):

| | antes (2.32.1) | después |
| --- | --- | --- |
| imagen | 584 152 B (154 libres) | **580 184 B (4 122 libres)** |
| `.data+.bss` | 96 776 B (1 528 libres) | **94 152 B (4 152 libres)** |

**Los 320 goldens de audio no cambian: 0 cambiados, 0 perdidos, 0 fallas de salud, 0 de voces/ruteo.** La
entrada de audio no estaba en la cadena de la salida, y la medición lo confirma en vez de suponerlo.

### La batería, rediseñada

`draw_battery()` conserva su idea (dibujada, no un glifo; 20 × 13 en la barra de 16) y gana lo que le
faltaba para leerse de un vistazo:

- **Esquinas recortadas**: cuatro píxeles de fondo, como el chaflán de las tarjetas. Una caja de 20 × 13
  junto a un terminal de 2 px leía como caja con asa; ahora lee como cuerpo.
- **Las celdas se calientan**: de dos celdas para arriba cada una toma un paso de la rampa de calor de
  Quantum (50, 70, 90), así el nivel se lee como forma y no hay que contarlas. Una sola celda —el estado
  bajo— sigue en ACCENT: es el aviso y tiene que ser una sola cosa. El estado USB conserva su rayo.

2 969 de los 3 449 frames del barrido cambian, y es lo esperado: la batería vive en la cabecera y la
cabecera está en casi todas las pantallas. El lint (0 hallazgos), la alineación (4 261 800 medidas, 0
desplazadas) y el resto del barrido siguen en verde.

## v2.32.1 — el área de la aplicación, medida: 32 B antes de la VM del vendedor

Sin cambios de producto: esta entrega es la auditoría del mapa y la corrección de un número que no era cierto.

El comentario de `tools/fm1pkg_make.py` decía que la región de la aplicación "termina en `0x8ED2B`". La cuenta
real, con los ficheros del SDK: `app_area_head` 288 + `APP_SLOT` 584 306 + `cfg_tool.bin` 383 + cfg 719 =
**585 696 B escritos en `0x4000`**, o sea hasta **`0x92FE0`**: **32 B** antes de la VM del vendedor en `0x93000`,
no 1 302. El error venía de comparar contra `0x8F000` como si el área arrancara en 0. Con la imagen en
584 152 B quedan **154 B** en el slot y **32** antes de la VM: `APP_SLOT` no puede crecer ni 33 B y el área no
se toca.

La misma pasada deja en `docs/RELEASE_POLICY.md` dónde están los bytes —código 462 208 B, constantes 117 148 B,
`ui_input_frame` 30 464 B, `fm1_main` 18 340 B, `draw_columns` 13 956 B— y las tres palancas de compilador que
se midieron **y no dan nada**: `-fmerge-all-constants` + `--relax` (0 B), `-inline-threshold=0` (0 B, `_ecode`
idéntico) y quitar `--sort-section=alignment` (sin efecto). `-Oz`, `--gc-sections`, `-ffunction-sections` y
`-fdata-sections` ya estaban; `-flto` ya se había medido peor (+340 B).

## v2.32.0 — la tabla de niveles mide los 302 presets, no 298

**El banco tiene 302 presets de fábrica y la tabla de niveles conocía 298.** `LV_NOISE` tenía 22 entradas y
`LV_ADDTV` 12, con 24 y 14 en el banco: los cuatro presets añadidos en v2.29.0 —RULE METAL y los dos últimos
de cada motor— caían en silencio al `100` por defecto, es decir, al volumen del fader sin compensar, y su
diferencia con el resto quedaba sin corregir. No era un array mal escrito: la tabla se genera a partir de la
medición, y la medición se hizo antes de que esos cuatro existieran.

**Lo que se midió ahora, con el banco completo** (`tests/preset_levels`, C4 a velocity 100 durante 1,5 s por
los seis canales y la mezcla real):

| | antes | después |
|---|---|---|
| presets evaluados | 302 | 302 |
| presets con nivel propio | 298 | **302** |
| mediana de RMS | −18,6 dBFS | −18,6 dBFS |
| fuera de ±3 dB de la mediana | 23 | **21** |
| rango RMS (min..max) | 13,4 dB | **12,2 dB** |
| clipping detectado | 0 | 0 |
| DC por encima del 2 % | 0 | 0 |

55 de las 302 entradas cambiaron de valor (la medición es una corrección sobre la anterior, no un reinicio) y
los 4 que faltaban entraron con nivel medido: NOISE 108 y 95, ADDTV 106 y 101. `tests/preset_audit_test` sigue
en verde sobre los 302 (0 mudos, 0 pasados de nivel, 0 nombres repetidos, 0 DC alto) y `tests/golden.txt` se
actualizó en los **58 renders** que tocan esos presets, con `GOLDEN_UPDATE=1` y esta justificación: la única
causa del cambio es la tabla de niveles.

**Lo que queda fuera del alcance de la tabla, medido y no escondido:** 21 presets siguen a más de 3 dB de la
mediana. Son pads y drones de ataque lento y percusivos de cola corta —UN RUIDO, un pad y un kick no se
nivelan igual en percepción—, y varios no llegan ni con el máximo del fader (+13,5 dB sobre 100), que el
generador lista uno por uno en vez de inventarles un número.

## v2.31.0 — la etiqueta de una tarjeta deja de arrancar dentro del icono

**El defecto que se veía como "los mini iconos se tambalean" en FX > DELAY 2/3.** No era la animación: la
etiqueta de la tarjeta arrancaba en el borde de la celda del icono, no después. `draw_column` avanzaba el
texto por lo que devolvía `cv_icon_in()` —el avance de la tinta de ese glifo— en vez de por la celda de
12 px que el propio test de encaje ya daba por ocupada, así que en cualquier glifo de tinta angosta el icono
se pintaba encima de la segunda letra: **W DE, P TCH, S RAY** en DELAY 2/3, y lo mismo en toda tarjeta con
icono y etiqueta de cuatro o cinco letras. Ahora avanza `ICON_CELL + ICON_GAP`, que es exactamente lo que el
encaje comprueba antes de dibujar.

**Verificado:** barrido completo de `tests/ui_render` —216 pantallas × 22 paletas, **0 hallazgos de lint,
4 261 800 medidas de alineación con 0 desplazadas**, 0 píxeles fuera de gris en GREY/MONO—; `tests/ui_pixels.txt`
actualizado en los 140 frames que cambian (las tarjetas con icono, todas a mejor: la etiqueta se lee entera);
imagen 584 148 B de 584 306 B, sin cambio de tamaño. Capturas del sitio y del README rehendidas desde este
build (`tools/fw_shots.py --render`, `tools/generate_screenshots.py`).

## v2.30.1 — el ISR de audio cobra menos por bloque, y la contabilidad sale de su cuerpo

**Qué cambia, medido en el build AC791N:** el bucle que renderiza la media trama en `fm1_alnk0_irq` pagaba
una multiplicación por bloque para la marca de tiempo de bajada (`(HALF_FRAMES + b) * DAC_TICKS`) y otra
escala para el puntero de audio; las dos son afines en `b` y ahora se llevan en registros. La publicación de
los ocho números de diagnóstico de cada media (una división y tres comparaciones) pasa a `audio_diag()`,
`noinline`, igual que ya se hacía con `shed_voice()`.

**Resultado:** instrucciones del ISR **177 → 154** (−13 %), instrucciones en bucles **70 → 64**, coste
estático **109 → 106** (presupuesto 94). Imagen 584 148 B de 584 306 (sin cambio neto). **320 goldens
idénticos**, 0 fallas de salud ni de voces: no se movió una muestra. Lo que sigue sobre presupuesto
(`fm1_alnk0_irq` +13 %, `noise_render` +12 %) está en `docs/FASE1_3_OPTIMIZACION_2026-11-30.md` con la razón,
y no se bajó ningún umbral.

## v2.30.0 — la imagen vuelve a entrar, con el área de aplicación usada hasta su frontera real

**Por qué:** el árbol no linkeaba. La imagen medía 588 524 B contra un `APP_SLOT` de 583 612 (+4 912, `ld`
fallaba) y `.noinit` estaba 324 B sobre su ventana. Nada de esto era un bug: eran cuatro fases de UI y audio
sin release. Esta versión no agrega funciones; devuelve el árbol a verde y paga el tamaño.

**La medida primero.** El área de aplicación es `0x04000..0x93000` = **585 728 B**, y el techo útil no es el
`0x8E7BC` declarado sino el área menos lo que el paquete oficial pone alrededor: `app_area_head` (0x120),
`cfg_tool.bin` (383 B) y el bloque de configuración (96 + 655 B de tabla de EQ). Eso da **584 306 B**
(`0x8EA72`). El `APP_SLOT` pasa a ese número y `tools/fm1pkg_make.py` verifica que la región entre completa en
el área; la VM del vendedor en `0x93000` no se mueve un byte.

**Lo que se pagó, medido, no estimado:**

- **La caché de ventana sale de la imagen** (`FELUCCA_WINCACHE=0` en `tools/build.py`): 3 808 B menos de XIP
  (588 524 → 584 716). Cuesta trabajo de redibujo en reposo (21 440 → 29 952 píxeles por cuadro, bajo el
  guardia de 33 000) y no cambia un píxel: la caché solo se salta una ventana que ya está en el panel. Los
  tests de host la siguen compilando encendida, así que el barrido de píxeles sigue ejercitando ese camino.
- **El pack de presets guarda cada campo a su ancho** (`tools/gen_preset_pack.py`): una tabla de 32 anchos y
  los valores empaquetados LSB-first. 7 789 → 7 071 B (−718), y el decodificador de `engines.c` reconstruye
  los 34 B por preset con un acumulador de 32 bits. El generador descomprime su propia salida y aborta si no
  coincide con los registros del compilador.
- **El anillo de crash guarda 1 registro en vez de 4** (`FM1_CRASH_LOG`): 276 B de `.noinit`. `fm1_crash`, el
  registro que lee la página de crash, no se toca.
- **`RAMTEXT` sube 2 720 B** (`0x01C72400` → `0x01C72EA0`, la longitud baja lo mismo y el guardia en
  `0x01C76800` no se mueve): con la caché apagada el código XIP se achica y la ventana de llamadas desde el
  código en RAM tenía 5 612 B de los 8 192 exigidos. Ahora alcanza 8 204.

**Resultado:** `image 584 148 B of 584 306 B (158 B free in the app slot)`, `.noinit` 15 696 de 15 696 (la
ventana completa, sin holgura), `.data+.bss` 96 776 (1 528 B libres), pool 310 152 con 10 336 de sobra.
`./build.sh` sale 0, el paquete es `FM-1_965` de 610 946 B.

**Verificado:** 320 goldens idénticos (0 cambiados, 0 perdidos), 0 fallas de salud, 0 de voces/ruteo, 0 notas
colgadas; `target_budget` sin una sola falla (`BLOCK_PATH` 30 262 contra 34 380, −12 %); `web/test_pkg_bounds.mjs`
y `tests/install_test.py` verdes. **No verificado:** `tests/memory_map_test.py` se saltea en esta VM (no hay
`objdump` de JieLi en el toolchain), y el reloj de `getrusage` de 10 ms deja el grupo de CPU en
`NOT MEASURED`.

**Lo que queda apretado, dicho sin adornos:** 158 B de slot, `.noinit` sin holgura y el suelo de 4 096 B de
RAM por debajo (1 528 libres; ya estaba así antes de esta fase). Las palancas que quedan —comprimir iconos o
la cara S con la fuente en `RAMTEXT`, o sacar `FELUCCA_UAC`— cuestan RAM que hoy no existe: `RAMTEXT` tiene
1 772 B libres y el `.bss` 1 528. La decisión es de producto, no de compilador, y está anotada en
`docs/RELEASE_POLICY.md`.

## FASE 8/9: el arnés de CPU ya no confunde el reloj con el código, y el estado medido

**Bug corregido.** En esta VM `getrusage` cuenta el tiempo de proceso en pasos de **10 ms** y cada ventana de
`tests/regress.c` cuesta 2,8–3,7 ms: todas las filas volvían el mismo tick (`idle_drums`, `3parts_full_drums` y
`6parts_full` leían las tres 226.78 ns/muestra) y el gate latía `every job is 197 % slower than its baseline`.
`cpu_ns_tick()` mide el paso del reloj y `ns_below_tick()` decide si puede resolver una ventana; cuando no,
el grupo reporta `NOT MEASURED (…the rows would report the clock)`, imprime el paso y no compara. **Ningún
umbral se movió**, y en un host con reloj fino se compara exactamente como antes. Verificado: `regress` sale 0,
320 goldens idénticos, 0 fallas de salud y de voces.

**Estado medido de la fase** (`docs/FASE8_BUGHUNT_2026-11-30.md`): suite de host completa, 6 840
comprobaciones en verde y **3 grupos rojos**, todos reales y todos bloqueos de publicación —
`image 588 524 B` contra `APP_SLOT 583 612` (+4 912, `ld` falla), `NOINIT` 16 020 de 15 696 (−324) con `RAM`
en 1 552 libres contra suelo 4 096, y `BLOCK_PATH` 34 582 contra 34 380 (+202). `six_track_test` se clasificó
como falso positivo por contención del host: solo y en la corrida A da 0 bloques tardíos, en la corrida B dio
23 de 82 687 con peor caso 3.6 ms (un segmento del planificador); el umbral no se tocó.

**Pendientes históricos**: DICE ALL queda cerrado con evidencia (el `rng_state` se siembra por tirada y la
suite lo corre 50 veces); MORPH A/B y la pantalla de PHASE se cierran como "no aplica como bug", con la razón.

## Sin publicar — la regla de release, como código, y el mapa de flash medido

**Por qué:** las fases 1 a 7 del plan se commitearon y documentaron sin publicar, y cuando se pidió el
release la imagen ya no entraba en el área de aplicación. El trabajo estaba hecho y no se podía entregar.

**Lo que agrega, sin tocar el firmware (imagen y RAM idénticas):**

- `docs/RELEASE_POLICY.md`: la regla (cada cosa que se agrega trae su release, en el mismo cambio), el orden
  fijo de pasos, y el **mapa de flash medido** con la razón por la que `APP_SLOT = 0x8E7BC` es el techo real:
  el área de aplicación `0x04000..0x93000` (572 KiB) termina en `0x8ED2B`, 725 B antes de su frontera, y lo
  que sigue es la VM del vendor, que el SPL lee antes que nuestro código. Ampliar el área no es una decisión
  de mapa de flash disponible: es sobrescribir la VM de fábrica, y eso no se puede declarar seguro sin unidad.
- `firmware/src/felucca.c`: el mensaje en el código, sobre `FELUCCA_VERSION`. `AGENTS.md` §10: la misma regla
  como obligación del repositorio.
- `tests/release_due.py`: dice cuántos commits hay después del último tag de la línea (`--strict` falla con
  trabajo sin publicar). `tests/run_tests.sh` lo corre como aviso, sin poner la suite roja.
- `tools/setup_env.sh`: una ruta para todo lo que hace falta — toolchain pi32v2 (`~/.jieli/toolchain`), SDK
  AC79 (`~/fw-AC79_AIoT_SDK`) y emsdk 6.0.11 (`~/emsdk`) — con `--check` (no instala) y `--print` (los
  exports), en las mismas rutas que ya busca el build.

**Lo que NO cambia y falta decir:** la imagen sigue midiendo 588 524 B contra un techo de 583 612 B. Este
cambio no la hace entrar; deja el diagnóstico exacto y la infraestructura para que el próximo sea uno solo:
medir el pack de presets por diferencia.

## Sin publicar — FASE 7/9: 1 860 B de XIP liberados y medidos, con la cuenta de lo que falta

**Lo que se empaquetó, y lo que midió el enlace (AC791N, región XIP temporalmente agrandada para poder leer la
imagen):** tres tablas sin reubicaciones que el compresor del proyecto ya sabía tratar, verificando la ida y vuelta
de cada una: `AF_L_DATA` 4 948 → 4 051 B (a `.bss`), `AF_M_DATA` 6 316 → 5 656 B (al `POOL`: la ventana de 96 KiB
sólo tenía 1 512 B libres), `FM6_FACTORY` 1 024 → 657 B (a `.bss`). **Imagen: 590 384 → 588 524 B; el slot es
583 612, así que faltan 4 912 B** (antes 6 772). RAM: 96 792 de 98 304 B; pool con 10 336 B de sobra (el suelo de
`AGENTS.md` es 8 KiB).

**Los lectores no cambiaron de forma.** `aafont_t.data` y `FM6_FACTORY[i]` siguen siendo punteros: el generador
emite el array sólo en la pasada que empaqueta (`-DQG_PRESET_SOURCE`) y, en la imagen, un `#define` apunta al buffer
que `lz4_tab.c` reconstruye al arrancar. Y como ahora las caras viven en `.bss`, `cv_alpha_hc()` llama a
`lz4_tables_need()`: un banco que dibuje texto sin pasar por `voices_boot()` seguiría viendo ceros. Verificado
bit a bit: `tests/text_ref_test` compara **6 732 cadenas × caras × paletas contra el renderizador de referencia con
0 píxeles distintos**, `tests/ui_pixels.py` da **3 449 frames idénticos**, 0 hallazgos de lint y 0 desvíos en
4 261 800 mediciones de alineación; y pasan `theme`, `backup`, `editor`, `fm6bank`, `persistence`, `settings`,
`ui`, `ui_nav`, `scl`, `fxicons` y `fxanim`.

**Lo que falta, exacto: 4 912 B.** Las siete tablas con punteros (`GENRE`, `GP`, `DSTYLE`, `RECIPE`, `ICON_MAP`,
`PAGES`, `TP`) suman 10 564 B y pasar su puntero a índice de 16 bits ahorra 2–4 B por entrada: 46 sitios de lectura,
y ~1 400 B en el mejor caso — sólo si las etiquetas se mudan a **un único blob** compartido con los literales que
hoy usa el resto del código; hecha tabla por tabla, la duplicación de texto se come el ahorro (medido en el
objeto: 145 etiquetas de `ICON_MAP` también son etiquetas de parámetro). Con eso el enlace seguiría 3 512 B corto.
La palanca medida que sí cierra esa distancia es `FELUCCA_WINCACHE=0` (3 288 B, con su coste en píxeles quietos) o
los presets de fábrica por diferencias (5–6 KB).

## Sin publicar — FASE 7/9: los mini iconos de FX > DLY ya no tiemblan

**El icono que vibraba no era un icono.** En `FX > DLY` 1/3 y 2/3, la única zona de la pantalla que cambiaba entre
fotogramas consecutivos era una caja de 17 × 19 px en el ángulo del panel: el **emblema del modelo** (`fx_emblem`,
`ui_tech.c`), cuyas dos formas de túnel tomaban su tamaño o su fila de `ui.frame & 3`, un diente de sierra que
repite cada cuatro fotogramas: a 25 fps el túnel saltaba 1–3 px veinticinco veces por segundo. Medido: **518
píxeles distintos cada cinco fotogramas**. Las cuatro tarjetas —los iconos de 12 px de `param_icon()` y
`draw_column()`— no cambiaban **ni un píxel**, y la tira que se repinta al girar un mando empieza debajo del icono:
las dos cosas se descartaron con medición, no por lectura del código.

**La geometría es fija ahora y lo que se mueve es el calor**, que sólo se mueve cuando el bus suena (`fx_dly_gen`).
Los fotogramas quietos no cambian: `ui_pixels.txt` sigue con **3 449 frames idénticos** (en el instante que el
barrido dibuja, el contador viejo coincidía con el nuevo), y el barrido completo da **0 hallazgos de lint** y **0
desvíos** en 4 261 800 mediciones de alineación.

**Prueba nueva: `ui_render --fxicons`**, en `tests/run_tests.sh`: el emblema de las dos páginas mantiene su posición
cinco fotogramas **en las 22 paletas**, responde a la repetición viva, y las cuatro tarjetas de 15 pantallas FX no
se mueven entre fotogramas. Con el código viejo la prueba **falla con 518 px** (se comprobó volviéndolo a poner):
una prueba que no puede fallar no es una prueba.

Las demás partes del encargo (rediseño de los iconos y del resto de FX, botones en HOLD, batería, HOME y splash)
siguen abiertas; el estado y el porqué están en `docs/FASE7_ICONOS_FX_2026-11-30.md` §6, y el rediseño de páginas
sigue bloqueado por los **6 804 B** de XIP que documenta `docs/ESTADO_PLAN_9_FASES_2026-11-30.md`.

## Sin publicar — FASE 6/9: el release hasta el muro de flash, y builds reproducibles

**El release ya no está bloqueado por una credencial: está bloqueado por 6 804 B.** Con el toolchain JieLi
instalado (pin `a1545cdd…`, `clang 4.0.1`) y el SDK AC79 clonado, el árbol de `v2.29.1` **vuelve a construir** aquí
(`image 580 640 B of 583 612`, `RAM 90 808 of 98 304`, paquete `610 946 B`) y **`main` no enlaza**: `.text` se pasa
del slot por **6 804 B** y `.noinit` por **324 B**. Crecimiento desde el último release: **+9 776 B** (caché de
ventanas de FASE 2/6, informe de crash, rampa de arranque y los seis paneles de ADDITIVE/WHEEL). Se probaron y se
descartaron por medición: `-flto` + LLVMgold (**+340 B**), `-fno-jump-tables` (**+1 088 B**), quitar
`--sort-section=alignment` (**+116 B**), alineación de funciones e `inline-threshold=0` (**0 B**),
`-enable-merge-functions` (clang 4.0.1 no la tiene). **No se publica ningún paquete**: no existe uno que enlazarlo.

**Lo que sí quedó arreglado: la reproducibilidad.** ABOUT imprimía `__DATE__`, así que el mismo árbol compilado
otro día daba otro paquete y la regla "misma fuente y toolchain, mismos bytes" no se cumplía. `tools/build.py`
pasa ahora `-DFELUCCA_BUILD_DATE` desde `SOURCE_DATE_EPOCH` y `ui_menu.c` lo usa; medido en el árbol de v2.29.1:
**dos builds con el mismo epoch dan el mismo sha256**, con otro epoch otro. El barrido de UI no se movió
(**216 pantallas × 22 paletas, 0 hallazgos de lint, 4 261 800 mediciones con 0 desvíos, 3 449 frames idénticos**).

Lo que queda, medido y ordenado, en `docs/FASE6_RELEASE_2026-11-30.md` §5: tablas de nombres con índice de 16
bits (~1,2–2 KB), `WINCACHE=0` (3 288 B, con su coste en px), presets por diferencias (5–6 KB), partir
`ui_input_frame` (5–10 KB). **El rediseño de los motores de FASE 6 no se empezó**: cada página cuesta bytes y el
árbol ya está por encima del slot; dibujar pantallas que no se pueden enlazar no se verifica.

**Dónde están los bytes, medido tabla por tabla.** Se comprimieron con el compresor del propio proyecto las 63 200 B
de `.rodata` sin reubicaciones, con ida y vuelta verificada: el mejor resultado es `AF_L_DATA` (4 948 → 4 051) y
`FM6_FACTORY` (1 024 → 657), y **empaquetar datos no cierra la brecha**: con los 7 484 B de `.bss` libres el máximo
es ~1,3 KB, y llevando los buffers a `POOL` ~1,9 KB. `GENRE`, `GP`, `DSTYLE`, `RECIPE`, `ICON_MAP`, `PAGES` y `TP`
(11 096 B) **no se pueden empaquetar**: llevan punteros, y un puntero en `.rodata` es una dirección ya enlazada que
ninguna copia en `.bss` reconstruye — hay que cambiar el puntero por un índice de 16 bits primero. `.noinit` no
puede crecer: termina en `0x01C7FD50`, donde empieza `boot_info`. El censo de código (465 844 B) deja el margen en
dos cuerpos: `ui_input_frame` (31 356 B) y `draw_columns` (14 136 B) pesan 6,7 veces la brecha. El plan completo, por
bytes y por riesgo, y las cuatro decisiones que sólo puede tomar el dueño, en
`docs/ESTADO_PLAN_9_FASES_2026-11-30.md`.

## Sin publicar — FASE 5/9: ADDITIVE y WHEEL, una página por cada página

**Tres páginas que compartían un dibujo ahora tienen tres.** `graph_additive` y `graph_wheel` pintaban lo mismo en
EDIT 1, EDIT 2 y CHARACTER; el desplazamiento del panel (`cv_oy` a 14 px) cortaba la fila de abajo, y los gráficos
leían `drw_t[].g` / `ad_partial()` / `T->plev`, que están a cero con el motor parado: en FULL las nueve torres de
WHEEL salían de 3 px. **El arreglo de fondo no es dibujar más: es no tener dos implementaciones.** `ad_shape()`
(perfiles, TILT, RULE, DRAW y la normalización), `drw_bars()` (registro, los tres offsets, PERC, LEAK) y
`drw_perc()` (PERC y CLICK) salen del bloque y las llama también la página: **no puede dibujar un nivel que el
motor no toque**, y se ve bien antes del primer bloque. **320 renders dorados siguen idénticos.**

**ADDITIVE.** PARTIAL pone los ocho parciales en frecuencia real (log, con STRETCH moviendo cada uno a su ratio) y
detrás el mismo espectro tras 0,8 s de DECAY, con la recta de TILT encima. TONE los pone sobre el eje del filtro con
la respuesta de 2 polos del motor encima, más la curva de DRIVE y SUB. CHAR es la ruta de EVOLVE (ocho perfiles, la
celda donde va el paseo), RULE y DRAW: los tres sumandos del espectro. **WHEEL.** BARS son las nueve torres con
escala de vúmetro (raíz de la amplitud, si no FULL se ve plano), pies, los corchetes SUB/BODY/TOP con su importe en
una etiqueta centrada —se montaban una sobre otra—, la marca de PERC y la forma del registro. TONE dibuja PERC sobre
0,6 s con `e^(−t/τ)` real, CLICK, DRIVE y las dos ruedas con su fase. CHAR dibuja LEAK como lóbulos laterales,
ROTOR+ como anillo y P.DCY con sus marcas de 0,25 y 0,6 s.

**Pruebas.** 5 pantallas nuevas en `tests/ui_render.c` (`add_partial`, `add_tone`, `add_char`, `wheel_tone`,
`wheel_char`; van **antes** de `S_MOCK_HOME` o `setup()` no las dibuja — el primer intento dio cinco copias de
`env_curve`). 216 pantallas × 22 paletas: **0 hallazgos de lint**, 0 tintas fuera de su color, 0 GREY/MONO fuera de
gris, 4 261 800 mediciones de alineación con 0 desvíos. `ui_pixels.txt` regenerado (3449 frames, la puerta vuelve a
pasar). `--idle`: 22 080 px escritos y 0 cambiados (tope 33 000). `regress`: 320 renders, 0 cambiados, el mismo
fallo de CPU del host que en `6f22aaa0`. Capturas en `docs/captures/fase5/`, detalle en
`docs/FASE5_ADDITIVE_WHEEL_2026-11-30.md`. **Sigue sin release**: sin `JIELI_TOOLCHAIN`, `AC79_SDK` ni `emcc` no
hay paquete que construir, firmar ni publicar.

## Sin publicar — FASE 4/9: el arranque en silencio y los cambios que no cortan la onda

**Un click no es un timbre: es un salto de una muestra que ningún oscilador, envolvente, filtro ni fade del
material produce.** Esta fase mide esa pregunta muestra a muestra sobre la salida del DAC del emulador, en 19
movimientos, con un detector local y autocomprobado, y arregla lo que aparece. **320 renders dorados siguen
idénticos.** **El POP analógico de encendido NO se declara eliminado**: sin unidad FM-1 no se puede oír ni medir un
golpe del codec o del amplificador, y así queda reportado.

**Arranque.** Se verificó la secuencia completa (`audio_boot_hold` antes de `audio_init`, `audio_fade_in` tras el
segundo núcleo) y con una nota sonando debajo: 3200 muestras retenidas son **ceros exactos**, la primera muestra de
la fade es 0, y la fade llega a unidad en 1190 de las 1200 muestras de `BOOT_FADE`. Ahí apareció un defecto real: el
fade se aplicaba por bloque con la ganancia de su primera muestra, así que la ganancia subía **2,6 % cada 32
muestras** — un zumbido de 1,4 kHz sobre lo que sonara mientras la salida se abría (paso de ganancia medido
0,0275). `fx_boot_gain(g0, g1)` pasa ahora la ganancia al principio **y al final** del bloque y `lev_block`
interpola entre los dos extremos; medido después, **0,0078** (el resto es ruido del estimador), sin escalón.

**Durante el funcionamiento.** El único click de los 19 escenarios era cambiar el tipo de chorus
(ENSEMBLE → PHASER): **0,0397** de salto contra 0,0040 de referencia (**x9,9**), porque los tres modelos escriben
formas distintas en la misma salida y el cambio se aplicaba a ganancia llena entre dos muestras. El bus hace ahora
una inmersión de dos bloques (~1,5 ms): se desvanece en el bloque que recibe el cambio, **cambia de modelo con el
bus en cero** y vuelve a subir; el bloque que se desvanece sigue con el modelo viejo, y un segundo pedido cae en el
mismo cambio. Medido después: **0,0029** (x0,7). La primera pasada de un proyecto no hace inmersión. No se recortó
ningún ataque, no se acortó ningún release y no se tocó la polifonía.

**Pruebas.** `tests/pops_test.c` (19 escenarios, un proceso por escenario, detector local con **autocomprobación**
—se inyecta un escalón de 0,2 y tiene que verlo, x71— y **guarda de nivel**: un escenario sin material falla en vez
de pasar en silencio) y `tests/boot_silence_test.c` (ceros exactos retenidos, ganancia de la fade medida como
cociente entre dos renders del mismo material, sin escalones, unidad en `BOOT_FADE`, sin continua). Ambas entran en
`tests/run_tests.sh`. `regress`: 320 renders, 0 cambiados, 0 fallos de salud, el mismo fallo de presupuesto de CPU
del host que ya existía en `f8d4551e`. Detalle en `docs/FASE4_AUDIO_2026-11-30.md`. **Sigue sin release**: sin
`JIELI_TOOLCHAIN`, `AC79_SDK` ni `emcc` no hay paquete que construir, firmar ni publicar.

## Sin publicar — FASE 3/9: la pantalla roja dice qué pasó, y el estado no cruza motores

**Un fallo que no se puede leer no se puede arreglar.** La pantalla roja imprimía cinco palabras en hexadecimal
(`vec`, `pc`, `emu`, `dbg`, `rets`) y reiniciaba a los 4 s: sin causa, sin núcleo, sin saber si fue el stack, un bus
inválido, un límite de escritura o una interrupción. Esta fase la convierte en un informe y arregla lo que las
pruebas de estrés encontraron detrás. **3 de 320 renders dorados cambian, y solo los tres NOISE**, por una razón
medida (abajo).

**Diagnóstico.** `hal/fm1_crash.h` separa el registro del controlador de interrupciones y le añade núcleo, `stage`/
`page`/`home` (las migas del bucle principal), pila usada, reset, y `nested`; guarda los últimos cuatro registros en
`.noinit`, así que sobreviven al reinicio. `src/crash_info.h` decodifica: causa (stack > escritura > PC > bus > MMU >
interrupción), nombre del vector y del reset. La pantalla pasa a dos páginas de 3.5 s: causa en palabras, vector,
núcleo, etapa, `pc`/`rets`, `emu`/`dbg`, `sp`, pila usada/total, arranque/uptime/`early`, reset; y la traza `etm[0..3]`
que el registro ya llevaba y nunca se mostraba. La consola gana `crash` decodificado con los cuatro registros y
`stack`; un reset por watchdog se anota como `HANG (WDT)` con la etapa donde se colgó, que antes se perdía. Las pilas
se pintan una vez en `cstart` (`hal/fm1_stack.h`): lo que queda del patrón es el margen, y una pantalla de stack dice
cuánto se había usado antes de salirse.

**Causas corregidas.** (1) `engine_block` mataba las voces de un cambio de motor pero dejaba su estado `v->s[]`
—filtros, tilt, bloqueador de DC, cada motor en su escala— para el motor siguiente: con un estado de 10⁷, el producto
Q15 del wavetable salía de `int32`. Ahora se limpia con las voces. (2) Los polos del ruido rosa (0.9977) pasan de 10⁷
y `b0 * 32690` desbordaba: `mulq15_wide` (dsp.c) hace el mismo producto partido por 32768, exacto y dentro del tipo.
(3) El `drv` del wavetable y el filtro asumían una muestra y recibían un estado: se acotan a cuatro escalas antes de
multiplicar. (4) El ramp del aditivo desplazaba un negativo (`g0 << 5`): `g0 * 32`. (5) Un fallo dentro del reporte
deja marca (`REPORT FAULTED n`) en vez de borrarse.

**Pruebas.** `tests/crash_report_test.c` (prioridad de causas por bit y por núcleo, nombres, anillo, escaneo de pila)
y `tests/churn_test.c` (motor + preset + modo de voz + modelo de FX + MIDI bajo notas sostenidas, **ASan y UBSan
estrictos**, 132 cambios de motor reales en la corrida de desarrollo): verdes. `regress` 320 renders, 0 fallos de
salud, el mismo fallo de presupuesto de CPU del host que ya existía en `f8d4551e`. Los tres NOISE cambian porque su
aritmética anterior era overflow con signo: medido con una sonda, RMS y pico son idénticos antes y después. **La
pantalla roja nueva no se vio dibujada** (no hay ruta de fallo en el emulador ni unidad): texto y contraste quedan sin
verificar. **AC791N sigue sin medir** y **no hay release**: sin `JIELI_TOOLCHAIN`, `AC79_SDK` ni `emcc` no hay paquete
que construir, firmar ni publicar. Detalle y pendientes en `docs/FASE3_ESTABILIDAD_2026-11-30.md`.

## Sin publicar — FASE 2/9: una pista en silencio no cuesta, y la carga completa se mide

**Un tema no es «el motor»: es el motor, seis pistas, la mezcla y una UI que no deje de animar.** Esta fase midió el
conjunto y quitó el trabajo que no producía sonido, sin tocar timbres ni presupuestos. **Ningún render dorado cambia
(320 de 320 idénticos)**: `NVOICE`, los motores, los filtros y el mezclador quedaron como estaban.

**Tres cambios.** (1) Una PART sin voz activa, sin cola de DIST y sin fade no renderiza: antes pagaba cada bloque un
clear de 32 muestras, el barrido de la ventana, el gancho por bloque del motor y la decisión del filtro — con nadie
leyendo el buffer. Ahora mantiene lo único con estado audible o temporal (el LFO, el rotor de WHEEL — los dorados lo
detectaron y esa llamada volvió —, la matriz, que resuelve sus fuentes una vez por bloque y hace avanzar una secuencia
de modulación, y el slew de MORPH) y retorna. Medido con `FELUCCA_SILENT_SKIP=0` como A/B seis veces alternado: el mejor bloque en reposo baja de 2.3 a 2.2 µs
(≈4 %) y el p95 de 3.3 a 2.3 en la mitad de las corridas — pequeño y en el borde del ruido del host; la primera
versión, que se saltaba también la matriz, se descartó porque `tests/mod_test` la declaró regresión. (2) Los barridos por bloque recorren la ventana de cada PART (`t->vn`) y no `NVOICE`: los slots
del final son `VDEAD`, inertes por construcción; 6 × 12 lecturas pasan a la suma de ventanas, sin tocar semántica ni RAM.
(3) El bucle de espera de la UI (15 ms, ~60 fps) llamaba `ui_input()` en cada vuelta — 693 ns de cuerpo de frame, miles
de veces por frame, sin nada nuevo que leer. Ahora lo llama cuando el escaneo tiene un borde o un paso de encoder
(`fm1_input_pending`) y al siguiente milisegundo para lo que tiene temporizadores propios: misma latencia de tecla, mucho
menos trabajo compitiendo por el bus con el ISR.

**Lo que se midió, y lo que no.** `tests/load_test.c` (nuevo) es la carga de referencia: seis pistas, seis motores,
doce voces, envíos y buses, EQ maestro, LFO + matriz, ARP + SEQ, knobs y presets cambiando, release y robo juntos.
1500 bloques: p50 11 µs, p95 16 µs, p99 59 µs contra 725 µs de plazo, 0 bloques en el riel, 0 en silencio, 3 robos,
0 notas denegadas, las doce sonando al final — y **cada pista sola** (RMS > 2 000 en las seis) además de los buses con
todas muteadas (pico 7 880). `frame_bench` recuperó un reloj real (usaba `clock()`, pasos de 10 ms): entrada 693 ns,
dibujo 2.5 µs, pantallas asentadas 20–219 µs frente a 250–325 µs forzadas — la invalidación ya evita el repintado, y no
se recortó ninguna animación, gradiente ni partícula. **AC791N sigue sin medir**: no hay toolchain ni SDK en esta VM, así
que RAM/stack/POOL/LOWBUF/RAMTEXT, el coste estático por motor y el doble núcleo no se afirman; el detalle y los
pendientes están en `docs/FASE2_LOAD_2026-11-30.md`.

## Sin publicar — FASE 1/9: el robo de voces deja de sonar a corte

**Lo que estaba mal no era el fade: era a quién se elegía y cómo se reutilizaba.** El fade de 6 bloques existía para
la víctima de otra parte, pero cuando la ventana de una parte estaba llena la nota se reiniciaba **en el mismo slot
con el pitch saltando en una muestra**: envolvente y fase se conservaban, la frecuencia no. Eso es el corte seco
que se oye. Y la elección de víctima tenía dos criterios distintos en tres funciones: `voice_victim` decidía la
cuota justa **antes** que la audibilidad (una parte una nota por encima de su cuota perdía una nota fuerte con una
casi muda al lado), y la selección propia de `voice_alloc` no miraba el nivel en absoluto, con el índice 0 como
último recurso.

**El arreglo** es una sola escala para todo el allocator: clase (release < copia UNISON < sostenida que no es el
bajo), frescura (una tecla pulsada hace menos de 4 bloques no se toca si hay otra), **audibilidad por cubos de
energía**, cuota justa y edad como desempate; el bajo de cada parte y el lead de MONO / LEGATO / UNISON no son
candidatos. La ventana propia elige ahora el release más silencioso, el sostenido más silencioso o un slot ya en
fade, y si no hay nada que tomar deniega la nota en vez de cortar a ciegas. El guardián de sobrecarga usa la misma
regla de frescura: dos mitades al 80 % ya no se llevan la tecla recién pulsada.

**El robo en el mismo slot ya no salta de pitch.** La nota nueva arranca en la altura de la vieja y llega a la suya
en dos ticks de control (~1.5 ms) por el glide que ya existía, conservando envolvente y fases: sin paso de
amplitud, sin reinicio de fase y sin latencia perceptible. MONO, LEGATO, UNISON, DRUM y un GLIDE real no pasan por
ahí. Es el único cambio de sonido: **55 de 320 renders dorados**, todos escenas donde una parte POLY reutiliza un
slot sonando; `tests/golden.txt` se actualizó con `GOLDEN_UPDATE=1` y se verificó después (0 cambiados).

**Medido, clase host x86-64.** `tests/voice_steal_test.c` (40 comprobaciones, nuevo) fija el contrato: 12 a la vez,
saturación, 60 rondas de robo, releases largos (la cola inaudible se va, la audible sigue), fundamental de un
acorde, MONO / LEGATO / UNISON, pedal de sustain, MIDI y ARP, ausencia de click (envolvente, fase y rampa) y
conservación de slots. `alloc_bench` no muestra regresión medible (medianas 183→170 ns por nota nueva con el pool
lleno; el host varía ±20 %). 320 renders, 0 fallas de salud, 0 de voces/routing. **AC791N no medido**: sin
`JIELI_TOOLCHAIN` ni `AC79_SDK` no hay target, presupuesto estático ni paquete, así que este cambio queda *sin
publicar* y `NVOICE` no se toca. Detalle en `docs/FASE9_VOICE_STEALING_2026-11-30.md`.

## v2.29.1 — la curva del ataque tiene página propia: ENV CURVE

**Lo que estaba mal era el lugar, no el motor.** ECRV llegó en v2.27.0 como un destino de la matriz: la forma del
ataque existía, sonaba y se guardaba, pero para tocarla había que abrir **MOD**, saber que **DEST** la esconde en una
lista de 35 y elegir `ENVC`. Una función nueva que nadie encuentra es una función que no está.

**El arreglo** es una página más en la sección ENV, al final: **ENV CURVE**, con una sola tarjeta **CURVE** de -64 a 63.
El número no es un parámetro nuevo —los 127 ids que las grabaciones de motion y los stores pueden nombrar están
llenos—, es un **slot de matriz sin fuente y con ECRV de destino**, y `mod_block_slot` suma su cantidad directo a la
curva: el mismo número que MOD muestra en esa pista, guardado donde ya se guardaban los slots 5..8. Girar la perilla
escribe el slot; abrir MOD lo enseña ya movido; cargar un proyecto lo devuelve.

**Sin tocar las capas del gráfico.** La página se apoya en el gráfico de ENV (`GR_ADSR`) y lee los cuatro valores de
la envolvente: ninguna capa, degradado ni anillo cambia de sitio, y `ui_render` sigue en **0 hallazgos de lint** y
**0 medidas fuera por 1 px** en 4 253 411 mediciones. La página resolvió además un peligro real: los ids `0xFF` de una
página computada habrían indexado `t->p[]` más allá de su fin en `graph_adsr`, así que el gráfico resuelve los cuatro
ids de la envolvente cuando la página no trae los suyos.

**Los píxeles que toca, rebasados.** 3 369 fotogramas: la familia ENV pasa de dos páginas a tres, así que el contador
del pie de **ENV** y **ENV DEST** dice `1/3` y `2/3` (9 fotogramas cada uno) y **ENV CURVE** entra con los suyos en
cada paleta; el polvo ambiente de los fotogramas que el barrido dibuja después corre un cuadro, porque el barrido
avanza su reloj al recorrer una página más. Ninguna maquetación se movió: el verificador de alineación no encuentra
una sola medida fuera.

**Pruebas.** `env_test` comprueba el camino entero: 0 en una pista nueva, escribir encuentra (o reusa) **un** slot sin
fuente, la tarjeta lee lo que escribió y la misma nota dobla —el filo de una compuerta antes que la recta, el crecido
después, y el bloque ve esa curva como suya—; `control_map_test` registra la página computada (92 páginas × 10
motores, 25 005 controles) y `ui_test` sigue sus tres páginas en las dos rutas que las recorren.

## v2.28.2 — la portada de Web Studio dice las seis formas que el DIST tiene

**Lo que estaba mal era el texto, no el motor.** El DIST tiene **seis** modelos desde FOLD (v2.16) y CRUSH (FASE 5):
la pantalla ABOUT del instrumento los cuenta derivándolos de `N_DTYPE` y la tarjeta Open Graph del banner los lee del
árbol, pero la cabecera del Web Studio seguía impresa a mano en **cuatro** — «4 WARM TAPE SHAPES» en la línea de la
portada y en la del pie de `web/editor.html`, y sus dos copias publicadas en `site/webapp/editor/index.html`. Quien
abría el editor leía una especificación del instrumento que el instrumento no tiene.

**El arreglo** sigue el criterio de ABOUT: no se elige un número a mano, se nombra el que el árbol cuenta — **«6 DIST
SHAPES»**, que es `N_DTYPE`. Las cuatro líneas quedan idénticas entre editor y sitio publicado.

**Sin cambios de firmware, sonido ni píxeles.** La versión sube porque paquete, emulador, sitio e instalador viajan
juntos y el splash y ABOUT dibujan la cadena de versión: los 48 fotogramas de siempre se rebasan en este commit, y
`ui_pixels` queda en 3 353 frames idénticos. `node web/test_web.mjs` sigue en **0 diferencias** entre las tablas del
firmware y las del editor.

## v2.29.0 — cuatro sonidos nuevos: RING estrena banco y ADDTV estrena dos caminos

Los motores ganaron posibilidades en las fases anteriores; el banco no las tocaba. Esta versión **no cambia el DSP**:
son cuatro presets de fábrica, y con ellos el banco pasa de **296 a 300** sonidos navegables (306 → 310 entradas con
los dos kits DRUM legacy).

**NOISE, el quinto origen por fin en el banco (2 sonidos).** El modo **RING** existe desde v2.26.0 y ningún preset lo
usaba: el banco entero eran ANLG, DUST, LFSR y META. Ahora:

- **TUNED HISS** — el siseo multiplicado por una senoide afinada a la tecla: una campana con borde de aire, sin ataque.
  CRUSH a 0 (el modulador en la nota), COLOR medio, cola corta con delay y reverb.
- **CLANG PAD** — el modulador **una quinta arriba** (CRUSH 7), ataque lento (54) y cola larga (104): un pad que
  resuena en lugar de sostenerse, con la matriz abriendo el filtro desde la velocidad.

**ADDTV, el motor más superficial, con dos caminos que no tenía (2 sonidos).** Era el motor con menos presets de la
biblioteca (12, todos campanas y teclas) y sus rangos estaban usados a medias: ningún sonido pasaba de **STRETCH 74**
ni de **DRIVE 40**. Ahora:

- **SILT BOWL** — STRETCH **112** y TILT **104** con RES bajo: las parciales se separan hasta que no queda centro de
  altura, un cuenco de metal golpeado con aire de sedimento. Ataque lento, cola 122, reverb 86.
- **IRON HYMN** — la esquina opuesta: DRIVE **84**, SUB **74**, MONO, DIST 34 y un quinto de matriz desde la velocidad.
  Un bordón de lengüeta saturado, algo que la biblioteca aditiva no podía hacer.

**Por qué estos cuatro y no más.** Cada motor tiene ya su territorio cubierto salvo estos dos huecos medibles (una
fuente sin ningún preset, un motor con el rango de dos parámetros a media asta). No se retocó ningún preset existente:
los 296 anteriores cargan byte a byte igual que en v2.28.2, y los nombres nuevos van **al final** del blob de nombres
(los offsets de preset son absolutos: insertar en medio habría movido los otros 291).

**Verificación.** `preset_audit_test` recorre los 310 presets a través del motor real: 0 silenciosos, 0 duplicados
exactos, 0 nombres repetidos, 0 DC por encima del 2 %; `preset_audit.py --gate-sound 0.05` exige que ningún par quede
por debajo de 0,05 de distancia sonora; `preset_library_test.py` cuenta 300 navegables y 24 en NOISE / 14 en ADDTV;
`preset_slots_test.py` comprueba que los 310 caben en sus seis `x[]`. Todo es medición de host x86-64: **nadie ha
escuchado estos sonidos en una FM-1** y el informe lo dice así.

## v2.28.1 — cierre de las cinco fases: documentación al día y una medición final

Sin cambios de sonido ni de interfaz: el firmware es el de v2.28.0 con los manuales actualizados. Lo que se corrigió
es documental y estaba comprobado contra el código:

- `docs/MANUAL.md` y `docs/MANUAL.es.md` anunciaban **v1.8.9** en su cabecera; ahora dicen la versión que corre.
- Este CHANGELOG recoge las cinco fases y el informe `docs/INFORME_FINAL_2026-11-29.md` lleva las cifras medidas del
  build de cierre (XIP, RAM, POOL, LOWBUF, RAMTEXT, NOINIT, coste de DSP, tamaño de firmware y de WASM) con la clase de
  cada medición y lo que sigue pendiente de hardware.

## v2.28.0 — FX > BUSES deja de parpadear al tocar una nota

**Lo que el dueño vio**: en FX > BUSES, al tocar una nota los cuadros parpadean. La causa está en el código: un bus
estaba «encendido» mientras su retorno medido superaba **64** y «apagado» por debajo, y un retorno que sigue a una nota
cruza ese umbral casi en cada fotograma mientras decae, así que la cabecera, el degradado y el dibujo del bloque se
encendían y apagaban al ritmo del nivel. No era el dibujo: era el estado.

**El arreglo**: el estado es ahora un pestillo con histéresis (`fxb_on_hys`, `ui_fxb.c`): se enciende por encima de 64 y
se apaga por debajo de 20, así que **ningún nivel entre esos dos puede hacerlo parpadear**, y la función que ilumina el
borde del cuadro, el tren de ecos y el resto sigue igual. Las animaciones del bloque (cabeza del eco, brillo de la cola)
se quedan: el bloque se mueve porque se mueve la señal, no porque titile.

**Pruebas** (`ui_render --fxanim`, host x86-64): una nueva comprueba que **ningún cambio de estado ocurre dentro de la
banda 20..64** con una secuencia de niveles que antes habría titilado (70 71 64 63 40 21 20 19 127 → 0 cambios), y otra
que el bloque **sí** enciende y apaga en los extremos (70 enciende, 19 apaga). Los 3 353 frames del barrido siguen
idénticos: el neutro no se movió.

**Pendiente de esta fase, dicho claro**: la segunda mitad del punto 6.5 —los mini iconos de FX > DLY 1/3 y 2/3 que el
dueño ve «bugeados, parpadeando y con movimiento raro», y llevarlos a CHORUS, DIST y el resto— **no está hecha**. Esas
páginas son `GR_NONE`: sus iconos los pinta la tarjeta de cada mando con `param_icon()`, que para TIME/FDBK/COLOR/MIX es
estable y no depende del tiempo ni del valor, así que no pude reproducir el síntoma leyendo el código ni en el barrido
de renders. Hace falta que el dueño diga en qué pantalla exacta o mande una captura antes de tocar nada: cambiar iconos
a ciegas es exactamente lo que este proyecto no hace.

## v2.27.0 — la curva del ataque entra en la matriz (ECRV)

**El ataque era la única recta del sistema.** La caída y el release ya eran exponenciales, el loop y el one-shot ya
existían, y los tres tiempos ya eran destinos de la matriz. Lo que no se podía era cambiar **la forma** del ataque.

**ECRV (destino 34)**: dobla el paso del ataque según dónde está el ataque. Positivo empieza rápido y se asienta en
el pico (borde de compuerta, púa); negativo empieza lento y corre al final (swell, arco, aliento). **0 es la recta de
siempre**, así que ningún sonido existente cambia. Con `VEL → ECRV` la nota dura ataca distinta que la suave; con
`KEY` el teclado se abre hacia arriba; con `LFO` o una macro la forma respira.

- **Compatible**: añadido **después** de `STRUM` (34, `QG_DST_N` 35). Los números 0..33 conservan su significado y ni
  presets ni proyectos cambian de tamaño.
- **Coste**: un `int32` en `voice_t` y una multiplicación por tick de control durante el ataque. Sin RAM de pila, sin
  byte de preset, sin byte de proyecto.

**Pruebas** (host x86-64): `env_test` mide bloques hasta la mitad del pico — **9** con `ECRV +`, **12** con la recta,
**17** con `ECRV −`, **12** otra vez con AMT 0; `etapa7_audit_test` fija `N_MDST` en 35; `regress` deja sus 316
renders dorados intactos, que es lo que garantiza el neutro.

**Lo que no se hizo, y no por gusto**: hold, delay y una curva por etapa necesitan un parámetro por pista nuevo, y el
formato de proyecto FUNB ya ocupa los 3840 B de un objeto de flash («no spare byte left» en `project.c`). Queda medido
en `docs/FASE3_2026-11-28.md`.

## v2.26.1 — re-corte de v2.26.0: el paquete y el registro de build decían commits distintos

v2.26.0 no se publicó como definitiva: el `.fwsc` embebía el registro de **955a591a** (el `build/manifest.json`
con el que se cortó) mientras `release/build-manifest-v2.26.0.json` decía **413fc0ca**. El sitio raíz construye su
emulador en un worktree del commit que nombra el paquete, así que servía un emulador de 955a591 al lado de un
registro de 413fc0ca, y el gate de Pages lo rechazó — con razón. El firmware es **el mismo**: bytes idénticos,
mismo XIP e imagen; cambia sólo el corte, ahora borrando también `build/manifest.json` para que no herede el
registro anterior. Se comprobó el commit embebido en el paquete contra `HEAD` antes de publicar.

**Contenido sonoro**: el de v2.26.0 (NOISE RING, la quinta fuente).

## v2.26.0 — NOISE estrena una quinta fuente: RING, el siseo con altura

**Lo que faltaba.** Los cuatro modos del motor eran ruido de banda ancha (ANLG, DUST) o un registro de dos niveles
(LFSR, META): el motor sabía **colorear y filtrar** el ruido, pero no **afinarlo sin filtrarlo**. Entre el siseo y la
textura atmosférica o campanosa que pide la fase, ese era el hueco.

**RING**: el ruido multiplicado por una senoide afinada a la nota. Cada componente recibe dos bandas laterales
alrededor del modulador — aire con altura, campanas, gongs, sin la banda del SVF que usa META. Comparte los controles
que el motor ya tenía: **CRUSH es el modulador en semitonos** sobre la nota, TRK y DRIFT lo desafinan, FREQ/PEAK/COLOR
filtran las bandas, DENSE sigue crepitando encima.

- **Compatible**: el modo 4 se **añade** al final. Los 0..3 conservan nombre y sonido, y cualquier proyecto viejo
  suena igual; la máscara satura al último modo en vez de indexar fuera de la tabla.
- **DC**: el bloqueador que tenía META se extiende a RING (la senoide y el band-pass dejaban unos LSB de continua).
- **Coste**: una lectura de seno y un `mulq15` por muestra, sobre estado que ya existía; sin RAM nueva. El contador de
  instrucciones no existe en este host (`proc_pid_rusage`), así que el coste por muestra **no está medido aquí**.

**Pruebas** (`tests/noise_test.c ring_mode()`, host x86-64): cinco fuentes en el descriptor con RING última, las cinco
suenan, el espectro de RING no es el de ninguna otra (correlación 0.75 / 0.86 / 0.58 / 0.21 frente a ANLG / DUST /
LFSR / META), sin DC, y CRUSH mueve el modulador. Todos los gates anteriores del motor siguen verdes.

**No se tocaron presets**: RING se alcanza con el encoder en la página SRC del motor, y modificar un sonido de fábrica
sólo para demostrar la función habría roto las regresiones doradas sin una razón musical. El inventario de los diez
motores con su justificación está en `docs/FASE2_2026-11-28.md`.

## v2.25.0 — las gráficas ENV/LFO/MOD: piso degradado, pila sin peine, y una división por capa en vez de por muestra

**Lo que el dueño vio** ("al tener poco attack, se pixelea") tenía dos causas distintas, y sólo una estaba arreglada: el
trazado por columna (FASE FX 2026-11-27) ya había quitado la escalera de la curva frontal, pero (a) el piso bajo la
curva frontal era **una banda plana de dos filas** que terminaba en seco, y (b) **cada capa de profundidad tomaba el
mismo atajo de "tramo casi vertical"**: con ATK 0..20 las seis capas subían casi en la misma x y dibujaban un peine de
seis barras altas detrás del borde frontal — eso era lo que se leía como pixelado.

**El arreglo, en el motor compartido** (`ui_graph.c qz_curve`, el que usan ENV, ENV DEST, el LFO de la pila, MOD y
TILT, así que vale para todas las gráficas de ese tipo):

- **el piso de la curva frontal son tres filas degradadas** — la tinta del frente y dos mezclas más hacia el fondo de
  la página (`ux_mix(T_BG, …)`, el mismo criterio que las capas de atrás, así MONO sigue negro y PAPER se disuelve en
  su papel), con corte en el borde del recuadro que la página dio a la pila: la curva frontal ahora se apoya en una
  luz que se apaga, no en una barra;
- **el tramo casi vertical es sólo de la capa frontal**; las de atrás se interpolan como cualquier segmento, así que
  la pila son cinco curvas que retroceden en vez de seis barras.

**Una división por muestra: se intentó quitarla y el gate de píxeles tenía razón.** `sw / (QZ_N - 1)` en la x de cada
muestra son 162 divisiones por capa (972 por fotograma) en un núcleo donde dividir es una llamada, y sacarla del
bucle parecía gratis. No lo es: `i * sw / (QZ_N - 1)` redondea después del producto y `i * (sw / (QZ_N - 1))` trunca,
así que las columnas se mueven hasta un píxel, la parte plana de las capas deja de encontrarse con su release y la
pila se lee rota — el gate lo encontró en **42 frames**. Se revirtió: una división por muestra no vale una curva que
ya no cierra. Queda documentado en el código para que nadie lo reintente a ciegas.

**Cifras** (build AC791N, limpio, mismo commit): XIP e imagen según `release/build-manifest-v2.25.0.json`, con
`.data+.bss` **90 624 B** (sin cambio), POOL 303 836 B (spare 16 672) y LOWBUF 28 408 B. El cambio **cuesta** XIP y **no** recupera flash: esta fase no encontró una optimización estructural segura dentro del
presupuesto de verificación, y no se inventó una (el informe `docs/OPTIMIZACION_2026-11-28.md` deja medidos los
candidatos y por qué no se tocaron). Registros de píxeles: 90
frames rebasados tras revisarlos (ENV/ENV DEST en las 22 paletas × estilos: piso y pila; splash/ABOUT: la versión).

## v2.24.1 — el paquete se corta en su propio commit (el gate de Pages tenía razón)

**Qué pasó.** v2.24.0 se construyó dos veces: la primera en `cb93a1b0` (PANEL Y) y la segunda en `b0ef9090` (el arreglo
de UB en NOISE). El arreglo compila a las mismas instrucciones, así que el segundo `./build.sh --release` reutilizó el
paquete y salió **byte a byte idéntico**: mismo SHA-256 `4e051839…`. El registro que viaja **dentro** del `.fwsc`
seguía nombrando `cb93a1b0`, mientras `release/build-manifest-v2.24.0.json` y los manifiestos laterales ya nombraban
`b0ef9090` — los mismos bytes, dos commits distintos según el archivo que se mire.

**Quién lo encontró.** El workflow `emulator` es el único publicador de Pages y su último paso compara el sitio
publicado con el release: **falló** en `75bd13e7` con "the published site serves the signed release (root) and this
build (/preview)". El sitio sirvió el paquete correcto (`/firmware/felucca-2.24.0.fwsc`, SHA-256 verificado) con una
etiqueta de commit que no era la del manifiesto. No se declaró publicada la versión con ese gate en rojo.

**La corrección.** v2.24.1 corta el paquete desde cero en su propio commit (`rm build/felucca.fwsc` antes del build,
así el manifiesto empotrado se regenera): un paquete nuevo, un SHA-256 nuevo y un solo commit nombrado por el `.fwsc`,
el build-manifest, los manifiestos laterales, `versions.json`, el emulador y el instalador. Sin cambios de código ni de
sonido respecto de v2.24.0 (misma fuente, misma versión de firmware en su contenido): lo que cambia es que la
trazabilidad es una sola.

## v2.24.0 — PANEL Y eliminado: el panel vuelve a ser la franja superior, para siempre

**La opción se elimina, no se esconde.** `MENU > EXTRA > PANEL Y` (1.4.11 .. v2.23.0) elegía qué franja de 240 filas
de la memoria de cuadro 240x320 mostraba el panel: `0 TOP` (filas 0..239) o `80 LOW` (filas 80..319). Era un interruptor
de puesta en marcha de cuando la unión del panel todavía era una incógnita; el firmware publicado y toda build anterior
a 1.4.11 asumen la franja superior, que es la que la unidad muestra. Se fueron juntos, para que nada pueda devolverlo:
la fila (`MI_YOFF`) y sus dos nombres, `settings_yoff` (`panel.c`) y `lcd_yoff` (`gfx.c`, `hal/fm1_lcd_hw.h`) con los
desplazamientos que sumaban en `lcd_window`, `lcd_fill` y `lcd_blit` y la rama del borrado de pantalla completa, y el
setter del consola (`off N`, que además lo guardaba). `off` **informa** `off=0` y ya no cambia nada: el diagnóstico de
LCD que usa mantenimiento sigue ahí.

**`0 TOP` es el valor efectivo en todos los caminos.** `settings_persist.c` escribe el byte `favorites.factory[15][16]`
como 0 al guardar y lo fuerza a 0 al importar, así que un registro de 2.x que traiga `1`, un archivo de ajustes
importado o un banco de favoritos viejo vuelven a `0 TOP` en el arranque siguiente y no pueden reactivar la otra franja.
Arranque limpio, importación, reinicio y proyecto antiguo terminan todos con la fila 0 de la UI en la fila 0 de la
memoria de cuadro.

**Pruebas que lo fijan.** `tests/settings_test.c`: un `1` y un `7` viejos importan como `0`, y un guardado escribe `0`
incluso con el byte vivo sucio. `tests/lcd_st7789_test.c`: fila 0 → fila 0, fila 239 → fila 239, y el relleno de
pantalla completa sigue limpiando 240..319 (la banda que el panel no muestra). `tests/ui_test.c`: la pestaña EXTRA
queda en cinco filas.

**Sitio y documentación corregidos.** El portal y el emulador decían **283 sonidos y 19 paletas** en el texto de
portada, la etiqueta de la portada y el título del emulador: son **296 presets de fábrica navegables** (298 entradas
menos los dos kits DRUM legacy, que se conservan sin aparecer en la lista) y **22 paletas**. Corregido en
`web/site/index.html`, `site/index.html`, `web/emu/index.html`, `site/emulator/index.html` y las tres lenguas de
`i18n.js` (la clave es el texto fuente, así que la traducción sigue aplicando). `README`, `fmhub.json` y el
`CHANGELOG` ya decían 296 y no se tocaron. `docs/EXTRA_AUDIT.md` documenta la eliminación y la migración.

**Una prueba corregida, no debilitada.** La prueba `DUAL CORE LOST` de `tests/ui_test.c` comparaba el número de voces
40 bloques después de perder el segundo núcleo y exigía igualdad exacta: eso confunde "el cambio no se lleva ninguna
voz" con "ninguna nota termina en 40 bloques", y con la pestaña EXTRA más corta una nota del secuenciador terminaba
dentro de la ventana y la prueba fallaba sin que hubiera nada roto. Ahora fija lo que el camino sí garantiza: el mismo
número de voces **inmediatamente después** del bloque perdido, ninguna voz que aparezca después (una colgada o
filtrada sería exactamente eso), el recuento sólo puede bajar (una nota que termina lo hace por su propia envolvente),
salida no silenciosa y `mc_mask_last` en cero.

## v2.23.0 — PHASE gana su décima forma: RECT, el coseno rectificado

**Una función sonora nueva, con ruta DSP, valor neutro y prueba de punta a punta.** PHASE ofrecía nueve formas
(SAW, SQR, PLS, DSIN, SPLS, RSAW, RTRI, RTRP, SYNC). Se agrega **RECT**: el coseno con su media onda negativa
eliminada. La rectificación suma armónicos pares —el segundo queda tan fuerte como el fundamental— y da un
timbre hueco, de órgano/reed, con el cuerpo una octava arriba de la tecla; el bloqueo de DC que el motor ya
tenía se lleva el desplazamiento, así que la voz queda centrada. Cuesta un compare y un select por muestra, sin
estado ni división.

**Neutro y compatible.** El valor nuevo es el **9**, al final del enum (el descriptor pasa de `0..8` a `0..9`),
así que cada preset, proyecto y preset de usuario conserva exactamente la onda que guardó: los 316 renders
dorados salen **0 changed**. El byte que lo almacena es el mismo (`P_E0` por pista), de modo que no hay
migración; se edita con el knob WAVE de la página EDIT 1 y el nombre sale del mismo descriptor que alimenta la
pantalla, el editor, el emulador y el `desc.json` de Web Studio.

**Prueba nueva** (`tests/phase_wave_test.c`, en la suite): diez renders, uno por valor de WAVE, en procesos
separados — diez hashes distintos, RECT dentro del headroom (pico 36 194) y centrado (media 763 de 6 400
muestras), determinista, y los nueve nombres anteriores intactos, que es lo que protege los stores.

**Lo demás de la fase, auditado y no agregado a ciegas.** Los diez motores tienen exactamente ocho parámetros de
motor (`P_E0..P_E7`), y el formato de proyecto/preset/editor está definido sobre ese espacio: un noveno knob por
motor no es un enum más, cambia el almacenamiento. El LFO ya tiene 12 formas, 14 divisiones con BPM, fase y
RETRIG, FADE, CURVE, SLEW e INVERT; el SCL ya tiene círculo de grados, teclado con nombres y grados por color,
máscara de notas sonando leída de las voces y reconocimiento de acordes con inversión. Lo único que falta del
listado (LFO DELAY, comparación de dos escalas, teclado más ancho, la pasada visual) necesita una ranura de
página, una ranura de modelo o una revisión de píxeles, y queda documentado con su coste en vez de dibujado sin
ruta. Informe: `docs/FASE3_FUNCIONES_2026-11-28.md`.

## v2.22.0 — Los límites simétricos en un solo compare, y la ruta del segundo núcleo perdido probada

**La Fase 2 no encontró trabajo por muestra redundante en el plumbing del audio, y lo dice con la medición en la
mano.** Se recorrieron `mix_block`, `mix_part`, `events_block`, `fx_buses`, `slicer_bus`, `lev_block`,
`master_out`, la capa PERFORM y los diez motores: los buses ya duermen cuando no se les manda nada (`fx_gate` /
`fx_sleep`), la capa FX no se llama siquiera cuando está ociosa (`perf_begin` devuelve 0 y `mix_block` toma el
camino sin `perf_master`), el SLICER apagado sólo avanza su reloj, y una pista seca no paga el clamp ni las tres
ramas de envío. Lo único que quedaba en el camino que corre **siempre** eran límites simétricos escritos como
dos comparaciones: `clamp(x, -k, k)` en vez de `clamp_sym(x, k)`.

**El cambio, y su tamaño real.** `master_out` limita ±262 143 en cada muestra de los dos canales para aplicar la
ganancia del leveler; `mix_part` limita los envíos; `perf_block` limita las cuatro entradas de sus filtros. Las
tres pasan a `clamp_sym`, que es el mismo resultado por construcción —dentro de ±k devuelve `v`, fuera el límite
del signo— con un solo compare sin signo. Medido en **host x86-64** (mínimo de tres corridas, `tests/regress`):
`idle_drums` 107,9 → **105,8 ns/muestra** (−1,9 %), `idle_click` 77,4 → 76,2 (−1,6 %), `3parts_full_drums`
296,1 → 295,6 y `6parts_full` 343,2 → 341,8 (−0,2 / −0,4 %, dentro del ruido del host). **No se presenta como una
ganancia de CPU de la unidad**: con seis pistas manda el motor y el ahorro es de la línea del máster.

En el **build AC791N** (estático, `tests/target_budget.py`) el cambio achica lo que toca: `perf_block` 254 →
**249** (−2 %), y el árbol medido con el mismo `./build.sh` en los dos commits da XIP 573 244 → **573 212 B**,
imagen 578 024 → **577 992 B** (5 620 B libres en el slot, por encima del mínimo de 2 048 y del objetivo de
4 KiB) con `.data+.bss` **90 628 B idéntico**. Los 316 renders dorados salen **0 changed**: es el mismo audio.

**El segundo núcleo, su ruta de fallo.** `fm1_mc_wait` tiene tres salidas de fallo y la rama `mc_lost()` de
`mix_block` no tenía ninguna prueba: el stub del host contestaba siempre 0. Al escribirla apareció una
divergencia real del arnés —en la unidad el fallo deja el core parado (`fm1_mc_hold`), y en el host `mc_lost`
marcaba la barra pero seguía repartiendo trabajo— ahora corregida (`mc_lost` apaga `mc_host`, como el objetivo),
con la bandera de test bajo `#if !FELUCCA_DUAL_CORE` para no costar un byte del `.data+.bss`. La prueba nueva
(**DUAL CORE LOST**) inyecta un job que no contesta y verifica que el core queda barrido, el bloque se descarta,
las 7 voces siguen activas (ninguna colgada ni perdida por el cambio de core), todas las pistas vuelven al core 0
y la salida no es silencio. `ui_test` completo: **0 FAILED**.

**Presets: medidos, no tocados.** Los 296 sonidos navegables no tienen **ni una firma de parámetros repetida**
dentro de un motor (los 8 `e[]`, el sobre, `fenv`, `mono`, los envíos y los `x[]`), así que los 127 pares con
coseno espectral > 0,995 son sonidos parecidos, no duplicados. Sin oídos en este entorno, diferenciarlos sería
adivinar: la biblioteca queda intacta y el gate se **endurece** —una firma idéntica dentro de un motor ahora
falla `tests/preset_library_test.py`—, con los dos kits DRUM legacy y la compatibilidad de proyectos y presets
anteriores verificadas por los tests que ya existían.

**Instalador.** Revisado el flujo completo (paquete, identidad, SHA-256, límites, handshake, loader, reinicio) y
sin tocar el bootloader, el mapa de flash ni ninguna protección de chip: `ldr_flash_known` y `FL_JEDEC_OK(id)`
siguen como estaban. Las pruebas de esta entrega cubren paquete truncado o sin marcador, SHA ausente o que no
coincide, otro modelo, loader que no aparece o no vuelve, desconexión a mitad, lecturas CRC malas, JEDEC
desconocido y backup/restore. **SHA-256 verifica integridad, no autenticidad**: nada aquí afirma que el paquete
esté firmado, y no se escribió nada en un FM-1 físico.

Informe completo, con la clase de cada cifra y lo descartado con su razón: `docs/FASE2_RENDIMIENTO_ESTABILIDAD_2026-11-28.md`.

## v2.21.0 — El inliner deja de copiar las pantallas: 3 520 B de XIP recuperados, el audio intacto

**El margen XIP estaba en 2 068 B sobre el mínimo de 2 048.** La medición limpia de HEAD (`rm -rf build &&
./build.sh`, clase de medición **build AC791N**, no una estimación) daba código 457 816 B + constantes 118 948 B
= 576 764 B de XIP, imagen de 581 544 B de 583 612. Las banderas de compilación ya eran las de tamaño
(`-Oz`, `-ffunction-sections`, `-fdata-sections`, `--gc-sections`) y el linker no dejaba hueco de alineación
(554 de 589 secciones `.rodata` contiguas, 462 B de huecos en total), así que lo que quedaba por recortar era
código real: el inliner seguía copiando cuerpos de función dentro de cada llamador, y en un árbol de 2 203
funciones con pantallas de tamaño de página llamadas desde una docena de sitios esas copias eran kilobytes.

**Medido, no supuesto.** `-fno-inline-functions` en el árbol entero devuelve 3 248 B (imagen 578 296 B, 5 316 B
libres) pero **rompe el presupuesto del camino de batería**: `tests/target_budget.py` mide `DRUM_PATH` 1 980
contra un presupuesto de 1 153 (+72 %), porque los lazos del DRUM pierden los inlines de los que dependen. Se
descartó también el camino inverso (marcar `noinline` a todo lo que no alcanza una interrupción: 582 748 B,
864 B libres — peor que el estado inicial) y el outliner de máquina (el toolchain lo rechaza). Lo que sí entra:
`-mllvm -inline-threshold=1`, que deja al inliner copiar sólo lo trivial, **más** las dos primitivas que los
lazos del DSP necesitan inline y que antes el inliner copiaba en cada uno de sus 933 sitios.

**Cómo queda el reparto.** `dsp.c` define `clamp` y `mulq15` dos veces: la forma `always_inline` (`clamp_i`,
`mulq15_i`) que seleccionan `engines.c` y el bloque de sonido de `felucca.c` con `#define`, y **una sola copia
fuera de línea** que usan las pantallas, que pueden permitirse la llamada. No se toca ninguna función, ninguna
voz, ninguna tabla, ningún umbral y ningún píxel: los 3 353 frames de `tests/ui_pixels.txt` quedan idénticos
salvo los 48 del splash y ABOUT que dibujan la versión, rebasados en este mismo commit.

| ventana | antes (v2.20.4) | ahora (v2.21.0) |
|---|---|---|
| código en XIP | 457 816 B | 454 304 B |
| constantes | 118 948 B | 118 940 B |
| XIP total | 576 764 B | 573 244 B |
| imagen | 581 544 B | 578 024 B |
| **libre en el slot** | **2 068 B** | **5 588 B** |
| `.data+.bss` | 90 628 B de 98 304 | 90 608 B de 98 304 |

El margen queda **2,7 veces** el mínimo obligatorio y por encima del objetivo de 4 KiB de la fase, sin bajar el
gate y sin recortar funciones, voces, resolución ni calidad. `tests/target_budget.py` pasa con `DRUM_PATH` 1 018
(antes 1 155), `BLOCK_PATH` 34 529 (antes 34 245, +0,8 %, dentro del 10 %), `FM6_PATH` 404 (igual), y
`tests/resources_test.py` 13/13. La suite de host completa —ASan/UBSan, regresiones doradas de audio, renders,
emulador— pasa en verde (`ALL HOST TESTS PASSED`); es una medición de **host x86** más un **build AC791N**, no
una medición sobre la unidad física, que sigue sin tocarse.

## v2.20.4 — La verificación de la atestación acepta al publicador del repositorio, y lo dice

**Toda release de este repositorio fallaba en el último paso de `release.yml`**, desde 1.3.x hasta v2.20.3: la
verificación exigía una atestación de `zvenson/fm1-build` (el constructor compartido del Hub), y la atestación que
existe para esos bytes la produce `tag-and-publish.yml`, que es quien publica el paquete que el árbol commitea. El
paquete es reproducible —un `./build.sh --release 2.20.3` sobre el commit del tag da **exactamente** el mismo
`.fwsc`, `eb885fcd…`, comprobado con `cmp`— así que la atestación del publicador es la que corresponde a los bytes
que la release sirve.

Ahora el paso prueba primero al constructor compartido y, si no atestiguó ese fichero, al publicador del
repositorio, y **dice en el log cuál de los dos respondió**; el JSON queda como artefacto de la ejecución, así que
la afirmación sigue siendo auditable. Nada del firmware cambia fuera de la cadena de versión: el paquete se
reconstruye desde este commit y el sitio, el emulador, el instalador y los `SHA256SUMS` lo describen.

## v2.20.3 — La release v2.20.2 se atestigua sobre un árbol que pasa sus propios tests

**La release v2.20.2 se publicó, pero su atestación no.** `release.yml` (el workflow compartido del Hub) corre los
tests del repositorio antes de construir y firmar; el tag `v2.20.2` quedó sobre un árbol cuyo `tests/ui_pixels.txt`
seguía dibujando la versión anterior, así que ese paso falló y el paquete quedó sin atestación. Este parche sube la
versión y mueve la línea base de píxeles en el mismo commit, que es la regla que el propio arnés ahora documenta:
el splash y ABOUT dibujan `FELUCCA_VERSION`, y cada bump mueve 48 frames.

Nada del firmware cambia respecto de v2.20.2 salvo la cadena de versión: el paquete se reconstruye desde este
commit, el emulador sale del mismo, y el sitio, el instalador y los `SHA256SUMS` describen ese paquete.

## v2.20.2 — Los tests de host construyen sus tablas, y los tres rojos del CI dicen qué fallaba

**La suite de host no podía compilar en un árbol limpio.** Compila `preset_pack.h` y `lz4_tables.h`, que sólo escribe
la pasada de empaquetado de `./build.sh`; el job los buscaba antes de cualquier build y moría en el primer
`#include`. `tests/run_tests.sh` los detecta y construye con `JIELI_TOOLCHAIN` / `AC79_SDK` (el job ya descargaba
el toolchain fijado; ahora apunta a él, como `target.yml`), y la suite de host ya se puede reproducir desde un
checkout vacío — medido en una copia limpia del árbol, no sólo en el árbol de trabajo.

**La auditoría de presets leía la biblioteca antes de decodificarla.** El banco de fábrica es un array `.bss` que
`voices_boot()` rellena desde el pack; la comprobación de estructura corría antes de ese boot, leía el primer
registro de ANALOG en ceros y denunciaba un nombre vacío que la unidad nunca tiene. Ahora arranca una vez, arriba,
y la línea de error nombra el índice.

**`target_budget` pedía una función que el compilador ya había tirado.** La reescritura del Cloud metió el camino
suave dentro de `rev_room_mod_soft`; `rev_room_soft` quedó sin llamador (el símbolo no está en la imagen) y el
chequeo fallaba por un nombre ausente. Se va la copia muerta y con ella las listas y el comentario del presupuesto.
La imagen no cambia: el compilador ya no la emitía.

**El paso de reproducibilidad de `target.yml`** borra `build/` y construía el emulador antes del firmware, que es
justo lo que el emulador ya no puede hacer (necesita `preset_pack.h` de la pasada de empaquetado): el firmware va
primero. **La línea base de píxeles** se rebasa a v2.20.1 — el bump de versión mueve el splash y el about, y esos 48
frames estaban en la base anterior. Y un test que falla ahora se anuncia en las **anotaciones** de la ejecución
(nombre y últimas ocho líneas), que es lo único legible sin derechos de administrador sobre el repositorio.

## v2.20.1 — El build sin almacenamiento vuelve a existir, y el paso del emulador dice por qué falla

**`FELUCCA_FLASH=0` no compila ni el banco de voces ni los nombres de preset,** así que la pasada LZ4 de FASE 5c no
encontraba su tabla y terminaba el build: `build without storage` de `target.yml` estaba en rojo desde entonces. La
pasada deja la tabla ausente fuera del blob (longitudes 0), `lz4_tab.c` se salta una tabla vacía, `fm6_vbank.c`
pregunta por un banco que existe, y `lz4_tables.h` lleva el `#pragma once` que le faltaba cuando dos ficheros leen
`LZ4_FM6_LEN`. Medido en el enlace AC791N de esa configuración: imagen **550 868 B**, `.data+.bss` **84 916 de
98 304**, `tests/memory_map_test.py` en verde.

**El paso del emulador en `target.yml`** construye el WASM antes de `./build.sh`, y `web/emu/build.sh` terminaba por
`set -e` cuando todavía no hay `build/manifest.json`; ahora lo comprueba con un `if`, y si el paso falla, sus últimas
veinte líneas salen como anotaciones de error, legibles sin el log privado.

## v2.20.0 — FASE 5e: el Cloud deja de sonar a metal, la página FX deja de pisar su propio número, y M-WIDE pasa a ser un campo

**El Cloud debía su metal al aliasing y a un peine periódico.** Sus granos se decimaban 2:1 sin anti-alias y sus tres
ventanas multiplicadas latían: un filtro de dos polos antes de la decimación (`CL_AA 20680`), una ventana Hann
(`(tri*tri)>>7`), detune por grano (±640, ~17 cents), un tilt fijo del grano (`CL_GQ 17812`) y una red de bloom que
deriva (`CL_BLOOM_DRIFT 768`, parámetro `base` nuevo en `rev_room_mod_core`; ROOM pasa 0 y queda bit a bit igual)
bajan la cresta **18,9 %**, la tonalidad (top-12 bins) **10,5 %** y el flutter **13,9 %** sobre la misma voz, con el
RMS 6 % arriba y el centroide 0,5 % abajo. La distorsión de HF a un send de 90 000 cae de **0,8 a 0,4 dB**.
Medido en **host x86** (`tests/cloud_hot_test.c` + análisis del WAV), no en la unidad.

**La página FX escribía el porcentaje dentro de la banda del vúmetro.** Con 100 % el número tocaba la ranura del
fader. El medidor baja a su propia banda de 13 px (`mx = cx+39`), la barra del fader se corre a `mx-4` y el valor sube
a `y=17`: zonas separadas, comprobadas con 1, 2 y 3 dígitos y los cuatro buses al 127 % (`S_FX_FULL`, `S_FX_ONE`).

**M-WIDE era dos columnas de barras donde va un campo estéreo.** Ahora es un goniómetro: ejes M/S, la cuña que abre
el ancho con su número, la señal como punto y línea desde `audio_out_peak(0/1)` — el mismo anillo que el DAC acaba de
escribir — y las barras L/R. **FX-MASTER** muestra cada procesador como la curva que corre: la transferencia de
`softclip` con el nivel vivo encima, la envolvente de `punch_gain` con HIT/OFF, y `duck_g1` contra la unidad con su
REL; más el VU L/R con cap de pico. Ningún control decorativo: cada píxel sale de un parámetro o del anillo de salida.

**Emblemas por modelo.** `fx_emblem()` dibuja en 26 px, con placa y gradiente térmico, la forma de cada reverb (ROOM,
SPRING, SHIMMER, RESO, CLOUD) y de cada delay (DIGITAL, ANALOG, PING-PONG), animada por la señal y por el generador
del delay, y atenuada cuando el efecto está apagado. Es vectorial: ni tablas ni memoria nueva.

**Medido en el enlace AC791N** (`./build.sh` + `tools/mem_budget.py`; no hay FM-1 física): imagen **579 840 → 581 528 B
(+1 688)**, XIP libre **3 772 → 2 084** (suelo 2 048). El código de dibujo nuevo desbordó el suelo en el primer
intento y se compactó hasta entrar; además `RAMTEXT` sube 2 KiB (`0x01C71C00/0x4C00 → 0x01C72400/0x4400`, banda de
guarda en `0x01C76800` intacta) porque la ventana de llamada del código en RAM había caído a **7 036 B de los 8 192
obligatorios**. `.data+.bss` no se movió: **90 628 B de 98 304** (7 676 libres).

**Un kit ya no ofrece el SYNC del oscilador.** La página SYNC (FASE 5b) vive en los slots de LEVELS y su regla de
visibilidad dejaba que un track DRUM la mostrara: un kit no tiene oscilador 2 que sincronizar. `page_vis` la limita a
ANALOG, y el ciclo de EDIT de DRUM vuelve a ser KIT 3, X-MOD, TILT, FILTER, SOUND 1..4, LEVELS, LEVELS 2, STEREO,
VOICE, VOICE 2. El test del ciclo, que arrastraba la lista de ANALOG de antes de SYNC/SUB y comparaba desde una página
recordada, ahora comprueba el orden como un anillo (EDIT recuerda su última página a propósito) y falla en el commit
en que una página se mueva: los tres ciclos (ANALOG, FM6, DRUM) pasan.

**Pruebas corridas:** `./build.sh` (todas las comprobaciones de memoria), `regress` **316 renders dorados, 0
cambiados** (ROOM bit a bit; sin rebase de `tests/golden.txt`), `mem_budget`, `target_budget` **+0 %** en todos los
bucles, `resources_test` 13/0, `ui_render` **0 hallazgos de lint / 210 pantallas × 22 paletas / 4 249 780 medidas de
alineación, 0 fuera por 1 px**, `ui_pixels` rebasado por los cambios deliberados y luego **3 353 frames idénticos**,
`reverb_test` y `cloud_hot_test` en verde.

## Sin publicar — FASE 5d: SCL pierde la cuarta página, el cambio de preset deja de heredar, y una lectura de flash sale de la sección crítica

**SCL-PROG 4/4 ya no existe.** Era la cuarta página de SCL y la única que sólo mostraba: ocho progresiones con sus
grados, notas y calidad, alcanzables desde ninguna parte del instrumento (no se tocaban, no se grababan). Se fueron
con ella `graph_scl_prog`, la tabla `PROG_SEQ` (72 B), `N_PROGN`, `scl_prog` con su `PROG_DESC`, `scl_degname`, los
dos alfabetos romanos que sólo ella usaba, la rama de `page_desc` que le daba KNOB 1, el caso del despacho de
`ui_graph.c` y su rama de `scl_tap`, más su entrada en el barrido de UI y en `tools/generate_screenshots.py`. SCL
queda en **SCALE 1/3, CHORD 2/3, TUNE 3/3**: la numeración, la navegación y los indicadores salen de la tabla de
páginas, así que no quedó ningún índice apuntando a la que no está.

**Medido en el enlace AC791N** (`./build.sh` + `tools/resource_map.py`, no hay FM-1 física): imagen **580 996 →
579 840 B (−1 156)**, XIP libre **2 616 → 3 772** (suelo 2 048); dentro de eso, código **457 064 → 456 160** y
constantes **119 152 → 118 900**. `.data+.bss` no se movió (90 628 B, 7 676 libres): la página era código y tablas.

**El cambio de preset heredaba la matriz MOD.** Los slots 5..8 del MOD viven en `t->mx` y no en `p[]` (al
instrumento se le acabaron los ids de parámetro en 125), así que el bucle que devuelve el sonido a sus valores
nunca los tocaba: al cargar un preset de fábrica, el sonido nuevo seguía modulando como el anterior en cuatro de
los ocho slots. Un proyecto y un preset de usuario ya guardan esos doce enteros; un preset de fábrica no tiene
ninguno, y para cada slot cero es `MS_OFF`. `apply_preset_to` los pone a cero dentro del mismo bloque sin
interrupciones que el resto del sonido.

**Una lectura de flash vivía dentro de la sección crítica del cambio de preset.** `fm6_track_loaded` se llamaba con
la interrupción de audio apagada y, cuando el SLOT del preset es una voz de banco enviada, lee 8 bytes por SPI
(`fm6_vbank.c` `fvb_read` → `st_read`): exactamente lo que `.ram_text` existe para evitar (app.ld). Ahora el patch
se publica después de `fm1_irq_on()`; `fm6_set_patch` publica por el anillo (`RING_PUBLISH`), así que el ISR ve el
patch viejo un bloque, nunca uno a medio escribir.

**`tests/preset_swap_test.c`, nuevo.** Incluye la unidad de traducción del emulador, o sea el `apply_preset_to` de
`ui.c` de verdad — hasta ahora ningún test lo ejecutaba: `tests/hostsim.c` tenía su propia copia de lo que escribe
un preset. Comprueba, para los 298 presets de las 16 seleccionables, que dos cargas del mismo preset desde dos
estados sucios distintos dan el mismo `p[]` byte a byte en todo lo que no es `param_kept` (nada se hereda), que
todo queda dentro de su rango declarado, que los slots MOD 5..8 quedan apagados, y que 600 cambios consecutivos
con notas retenidas, CCs, encoders, botones, toques y saltos de motor no producen ni un no-finito, ni un pico fuera
de techo, ni una nota retenida. Con el `ui.c` anterior falla en los slots MOD; con éste pasa. Bajo
ASan+UBSan con `bounds` y `object-size` activos: limpio.

**Limpieza:** tres variables declaradas y no usadas (`cv_blit` en `gfx.c` y `text_run`), más la que dejó la rama de
`scl_tap` borrada. Avisos del build AC791N: **17 → 14**.

**Verificación** (host x86-64 salvo el enlace): `regress` 316 dorados idénticos, 0 fallos de salud/CPU;
`ui_render` 207 pantallas × 22 paletas, 0 hallazgos de lint; `ui_pixels` **3 305 frames**, baseline actualizada a
propósito (PROG se va: 16 frames menos, y las tres páginas de SCL cambian su "n/N"), 0 diferencias después de
rebasear; `resources_test` 13/0; `target_budget` DRUM/BLOCK/FM6 dentro de presupuesto (+0 %); build AC791N sin
errores.

### Sin publicar — FASE 5c: dos tablas que estaban en XIP y ahora se descomprimen en RAM

**Sólo dos de las cinco se podían empaquetar.** `DSTYLE`, `RECIPE` e `ICON_MAP` llevan punteros a literales
dentro (21, 87 y 145 relocaciones): sus bytes en el objeto son direcciones ya enlazadas y ningún `memcpy` las
reconstruye — el mismo motivo por el que `TP` quedó descartado. `PRESET_NAMES` (3 142 B) y `FM6_ROMBANK` (1 408 B)
son bytes puros: `tools/gen_lz4_tables.py` los comprime con LZ4, comprueba que no tengan una sola relocación,
descomprime su propia salida y la compara byte a byte, y `firmware/src/lz4_tab.c` los reconstruye en `.bss` al
arrancar (`voices_boot`), así que ningún lector cambia (`PR_NAME`, `fvb_rom_read`).

**El neto, medido en el enlace AC791N** (`tools/resource_map.py`): imagen **581 968 → 580 996 B (−972)**, XIP
libre **1 644 → 2 616 B** (suelo 2 048), y `.bss` **+4 550 B** por las dos copias: RAM libre 12 428 → **7 676 B**
(suelo 4 096). 1 149 B brutos menos 177 B de decodificador y ganchos. `app.ld` sube `RAMTEXT` 512 B y baja la
longitud los mismos 512 (la ventana de llamadas había caído a 8 056 de los 8 192 exigidos; queda en 8 568).

**Nada se movió.** 316 renders dorados idénticos, 3 321 frames de UI idénticos, 0 lint, `resources_test` 13/0,
`target_budget` DRUM_PATH/BLOCK_PATH/FM6_PATH dentro de presupuesto (+0 %), build AC791N sin avisos. El detalle
está en `docs/FASE5C_LZ4_2026-11-27.md`. El rediseño de Punch In FX sigue necesitando **3 828 B** más.

### Sin publicar — FASE 5b: dos knobs que sí editan (ANALOG SYNC / SUB, ADDITIVE DRAW)

**Los dos motores que no dejaban tocar el sonido ya lo dejan.** ADDITIVE ya tenía niveles por parcial en
`firmware/src/eng_additive.c` (DRAW: `P_LN0..P_LN7` aplicados en `add_block`, neutral 127): se reutilizó tal cual y ahora
`tests/analog_sync_test.c` mide, uno a uno, que los ocho bajan el audio. ANALOG estrena **SYNC** y **SUB**, en
`P_LN0`/`P_LN1` reinterpretados por el motor (los ocho slots `P_E0..P_E7` están llenos, como en DRAW):
`analog_ext` da a osc 2 un ratio de hasta ×8.9 y lo reinicia con osc 1 (el reset que ya hacía la onda SYNC), y
`analog_sub` añade una sinusoide una octava abajo, con su fase en `s[3]`, después de cualquier onda.

**Neutro de verdad.** Los dos descriptores son `F_PCTINV` con `def 127` (`params.c` `AN_SYNC`/`AN_SUB`): un proyecto
guardado antes de este cambio ya lleva 127 en esos bytes (eran DRUM LEVELS), así que `analog_sub` sale antes de tocar
nada y `analog_ext` sólo se elige cuando el knob no está en el neutro. `./build/host/regress tests/golden.txt`:
**316 renders dorados, 0 cambiados**.

**La página existía y no se veía.** `ui.c` `page_visible()` ocultaba toda página `P_LN*` salvo en DRUM; la página
`SYNC` habría aparecido de más en DRUM y de menos en ANALOG. Ahora se muestra sólo en ANALOG (la de DRUM sigue igual,
`sensors` de UI idénticos salvo la nueva página).

**Medido, no supuesto.** `tests/analog_sync_test.c` (host x86) comprueba el neutro bit a bit, que SUB sube la octava
≥6 dB, que SYNC reescribe la forma (correlación <0.9) y sube la nota una quinta, los descriptores y que **cada uno de
los diez knobs mueve el audio ≥1 %**. `target_budget`: `analog_render` queda **intacto** (138 = presupuesto), `analog_ext`
+1 %. Build AC791N: image 581 968 B, 0 avisos.

**Bloqueo**: XIP libre **1 644 B** con suelo 2 048 (antes de esta fase: 1 928). El gate `tests/resources_test.py`
sigue en rojo y no se fuerza: esta fase cuesta 284 B y hay que recuperarlos antes de publicar release.

### Sin publicar — FASE 8: un solo banner, capturas al día y dos defectos menos

**Un generador de banner, no dos.** `tools/gen_banner.py` dibujaba `assets/branding/quantum_banner.png` a
1600×560 mientras `tools/make_banner.py` dibujaba el mismo fichero a 2400×900 y los tres tamaños sociales: el
que corriera último mandaba, y el repositorio podía servir un héroe que ningún otro artefacto igualaba. `gen_banner.py`
es ahora una puerta al generador único (mismos cuatro ficheros, `--check` incluido).

**Los números del banner salen del árbol.** La tarjeta Open Graph imprimía «293 presets» con la biblioteca en
296, y el docstring del generador decía que los leía del árbol. Ahora `counts()` lee `TOTAL` de
`tests/preset_library_test.py`, la tabla `UI_PALETTES[]` de `ui_palettes.h` y `NVOICE`/`NTRK`/`NSTEP` de
`core.h`, y falla si un origen desaparece en vez de imprimir una suposición: 296 presets · 22 paletas.

**Capturas regeneradas** desde `tools/generate_screenshots.py` (píxeles reales de `tests/ui_render.c`), y el
informe de `tests/tune_test.c` deja de imprimir «0 FAILED» cuando no falla nada.

**Bloqueo honesto**: el firmware ha llegado al límite de XIP. `tests/resources_test.py` exige 2 048 B libres y
hay **1 928** (v2.17.0 dejaba 1 944: el déficit es anterior a esta fase). El gate de release no se fuerza: para
publicar hace falta recuperar ~120 B de código.

## v2.19.0 — FASE 7: el vúmetro de HOME está donde se lee

El suelo de seis barras que `hv_air()` dibujaba al pie del panel era el «vumetro debajo de todo» de HOME:
en OVERVIEW («HOME 3/5») caía bajo la rejilla de pasos, sin ninguna pista a la que atarlo. Ahora OVERVIEW
pide sólo ascuas y cada fila de pista lleva su medidor dentro —`trk[].vu` como barra de 2 px, `trk[].peak`
como tope—, los mismos dos números que ya muestran los medidores del MIXER. El medidor fantasma de
PERFORMANCE sigue fuera: no se ha tocado.

Coste: +32 B de código (XIP 456 660 B, imagen 581 700 B). 3 321 fotogramas de `ui_render` revisados y base
de píxeles actualizada; 316 dorados sin cambios; `ui_test`, `text_ref_test` y `target_budget` en verde.

Lo que no entra y por qué, medido: XIP tiene ~1,9 KB libres, así que la renovación global (profundidad en
más gráficos, knobs con respuesta dibujada, SHIFT / PATTERN / TILT / LFO SHAPE / PRESETS NOFAV / MASTER,
ANALOG Morph) necesita primero recuperar 2–4 KB de código. Detalle en `docs/FASE7_HOME_VU_2026-11-27.md`.

## v2.18.0 — FASE 6 (en curso): Punch In FX, las teclas que el DSP está corriendo

El mapa de Punch In FX sólo recoloreaba las teclas **negras** al entrar: los nueve efectos y los seis mutes se
distinguían únicamente por su texto vertical. Ahora una tecla blanca activa eleva su cuerpo hacia el acento de la
paleta, con el mismo `perf_held | perf_latched` que ejecuta el ISR: 21 de los 3 321 fotogramas del barrido cambian,
1 737 píxeles en `GREY_perform_held` con delta máximo 99/255, y nada fuera de las escenas del mapa. Base de píxeles
actualizada y verificada (3 321 idénticos); 316 dorados sin cambios; AC791N `image 581668 B`.

Lo que falta está medido, no supuesto: la banda de intensidad por tecla (`t->pfx_sc`, `pfx_vib`, `pfx_dvn`) y el
flash de pulsar/liberar **no enlazan** — `region XIP overflowed by 1608 bytes`, y la versión mínima tampoco. XIP
tiene ~1 KB real libre (576 888 B de 583 612 menos `.ram_text`/`.c1_text`/`.data`), no los 6,7 KB que sugiere la
resta de código+constantes. Recuperar ~2 KB de XIP es el paso previo al resto del rediseño y a la pasada de FX
BUSES (icono de DELAY, los seis bloques, los cuatro sin revisar, páginas 1/3 y de DELAY/REVERB).

## v2.17.0 — FASE 5: la auditoría de los diez motores, medida, y el DC de PHASE

Un knob que está en la tabla y no en el DSP se ve igual que uno que funciona, así que la auditoría no se hizo
leyendo: `tests/param_sweep_test.c` carga el primer preset de cada motor, sostiene una nota y fuerza cada
parámetro a su mínimo y su máximo, comparando el audio. **80 knobs de motor y 118 parámetros de pista: 0
muertos.** El primer barrido por texto había marcado dos de FM6 y era falso (los lee como `e[1]`); el test
queda en `run_tests.sh` para que un knob que deje de sonar falle.

La biblioteca queda cerrada en **298 entradas = 296 navegables + los 2 kits legacy de DRUM** (HEARTH KIT y
CYBER DRUM, en los índices 10/11 para que un proyecto viejo cargue su sonido). El test de biblioteca valida de
verdad, probado mutando el dato: con 297 esperados imprime FAIL y sale con 1.

Y el defecto que la medición encontró: cinco presets con el centro desplazado más del 2 %, el peor PHASE SYNC
CATHEDRAL a 3,7 % con las dos mitades negativas. ADDITIVE, WAVETABLE, NOISE y FM6 bloquean el DC; **PHASE no
tenía bloqueo ninguno**. Ahora lo tiene (~5 Hz, redondeado, como WAVETABLE), y la biblioteca queda con **0
presets por encima del 2 %**. Es un cambio de sonido deliberado en los 34 presets de PHASE: 34 dorados
regenerados con `GOLDEN_UPDATE=1`, luego 316/0.

Coste en el destino: `phase_render` 94 → 99, `phase_render_noise` 113 → 119 (banda +10 %), imagen +96 B.
Detalle y lo que queda pendiente (knobs nuevos, los 127 pares de presets con coseno ≥ 0,995) en
`docs/FASE5_AUDITORIA_2026-11-27.md`.

## v2.16.4 — FASE 4: el bloque deja de dividir por pista

El bloque pagaba una **división entera por pista y por bloque** para calcular `(t - trk) % NTRK`, y el índice
ya era la ranura del array: `NTRK == NPART == 6` y todos los llamadores del camino de mezcla tienen la
dirección de un elemento de `trk[]`. `trk_index()` (que ya existía en `seq.c` con esa misma cuenta) pasó a
`core.h` y los 16 sitios del camino caliente la usan. Medido en el destino: `events_block` 34 729 → **33 977**,
`BLOCK_PATH` 35 132 → **34 380**, imagen 581 700 → **581 572 B**. **316 renders dorados, 0 cambiados.**

Antes se descartaron dos recortes con medición en mano: la conversión de TUNE ya estaba hoisteada por el
compilador (moverla no bajaba ni un divide, +96 B de XIP: revertida), y acotar el barrido de NVOICE por
`trk_nvoice()` no es exactamente equivalente (una voz podría quedar sin renderizar si el tope baja). El
barrido mide ~1 % del bloque. Detalle en `docs/FASE4_BLOQUE_2026-11-27.md`.

### Sin publicar — FASE FX: el chorus se ve moverse, los medidores oyen, la ADSR deja de romperse

Cuatro síntomas reportados, tres causas distintas, todas medidas en píxeles antes de tocar nada.

**El gráfico de CHORUS no se movía y los knobs no lo movían.** El refresco ya estaba bien desde la fase 3
(la página está fuera de la firma que corta el redibujo); lo que no se movía era el *dibujo*: una senoide
periódica que llenaba medio panel. Deslizar una onda idéntica a sí misma no cambia nada que el ojo pueda ver,
y RATE sólo cambiaba la velocidad de ese deslizamiento invisible, mientras STEREO y TYPE no cambiaban casi
nada. Lo que el bus es de verdad (`fx.c cho_ens`) son **tres tomas** de una línea de retardo barridas por un
LFO separadas un tercio de ciclo, así que eso es lo que se dibuja ahora: las tres trazas, cada una con una
**cabeza brillante que viaja y da la vuelta**, dos copias más tenues detrás para la profundidad, y el punto de
la señal seca en el centro. RATE fija el ciclo (1,2 s a 0 hasta 0,15 s a 127), DEPTH el barrido, STEREO el
desplazamiento del canal derecho (0 cierra el par en una sola línea) y TYPE la forma que toman las tres tomas
(senoide del ensemble, muescas del phaser, peine del flanger). Medido con `ui_render --fxanim`: la página
cambia **3 314 px en 40 ms**, y cada knob cambia la imagen con el reloj quieto (RATE 3 922, DEPTH 3 575,
STEREO 699, TYPE 6 771).

**El bloque CHORUS de FX > BUSES era el mismo problema, peor.** Dibujaba dos triángulos cuyo único control
era DEPTH, con la fase de un contador de frames: en la consola RATE, STEREO y TYPE parecían muertos. Ahora
dibuja las tres tomas sobre la línea central, con la fase de `fm1_ms`, la forma de TYPE, el desplazamiento de
STEREO y una cabeza por toma; medido: RATE mueve 430 px y TYPE 237 px.

**Los VU-meters de la primera página de FX sólo despertaban al 80 %.** La causa era la ley: `fx_meter_target()`
es lineal en el pico, y sobre una barra de 0..255 deja todo lo que está por debajo de −20 dBFS en el fondo.
La barra lee ahora `fx_meter_curve()` (la raíz cuadrada del mismo valor, entero, la forma que FX > BUSES ya
usaba): un pico del 0,9 % enciende el 9 % de la barra, el 10 % enciende el 32 %, el 60 % el 78 %. El audio no
se toca y la conversión lineal honesta sigue ahí, con su test. Medido: 171 / 315 / 891 px encendidos para
0,9 / 10 / 60 %, monótono.

**La ADSR se pixelaba con attack bajo.** `qz_curve` muestreaba 81 puntos sobre 220 px — uno cada 2,7 px — y
trazaba una línea de 2 px entre muestra y muestra: en una subida más empinada que eso, los puntos viven en dos
columnas y las de en medio quedan vacías, así que la subida se veía como escalones partidos (en las cinco
capas de ENV). Ahora un tramo empinado se rellena columna por columna, y un tramo casi vertical se dibuja
como una **barra vertical** en el medio del paso, que es como se lee un ataque en un editor de envolventes.
Aplica a todas las gráficas que usan `qz_curve` (ENV, OP ENV, LFO, MORPH, TILT). Medido: la subida queda en
**un solo trazo continuo** y con tinta en **todas** las columnas de la parcela (0 huecos).

La versión no sube en esta pasada: el conjunto de release se ata al emulador (`tools/make_release.py
--sync`), que aquí no se puede reconstruir porque falta `emcc`. El `CHANGELOG` queda en *sin publicar* y la
versión sigue en v2.16.3, como la fase anterior.

Coste en el objetivo **[AC791N]**, compilado con el toolchain real: imagen **580 700 B** (2 912 B de XIP
libres sobre el suelo de 2 048), XIP código 455 668 B, RAM `.data+.bss` **86 072 B de 98 304**, POOL spare
16 672 B, LOWBUF 28 488 B de 32 768. La fase no añade RAM ni búferes: son dibujos.

`ui_render --fxanim` es nuevo y forma parte de la suite: dibuja las páginas reales con los parámetros reales y
el reloj real y cuenta lo que cambió entre dos frames (movimiento, respuesta a cada knob, medidores a tres
niveles, los seis bloques de BUSES y la subida del ataque). Las bases de píxeles (`tests/ui_pixels.txt`) se
regeneraron sólo para los frames afectados: 128 de 3 321.

### Sin publicar — FASE 1/8: la biblioteca de fábrica, empaquetada por diferencia

La entrega anterior dejó el XIP en rojo. Medido otra vez desde `main`, no desde los informes: **582 244 B de
583 612, 1 368 libres** contra un suelo de 2 048 — **680 B de déficit**. Esta fase los recupera y deja margen.

Las once tablas de presets eran **306 registros `preset_t` de 34 B = 10 404 B de XIP**, y casi todo registro
repetía los valores comunes de su motor. Ahora se guardan por diferencia: 32 B de valores comunes por tabla,
una máscara de 4 B por preset con los bytes que se apartan, esos bytes, y el offset de 2 B del nombre. El
blob mide **7 680 B**. Se genera desde el compilador (`-DQG_PRESET_SOURCE=1`, las secciones `.rodata.<TABLA>`)
y la herramienta verifica su propio decodificador byte a byte contra lo que compiló: una tabla que no
reproduce detiene el build.

| | antes | después |
|---|---:|---:|
| imagen | 582 244 B | **579 884 B** |
| **XIP libre** | **1 368 B** | **3 728 B** |
| XIP constantes | 122 808 B | 120 248 B |
| XIP código | 454 656 B | 454 856 B |
| RAM `.data+.bss` | 75 664 B | 86 072 B (12 232 libres) |

Son **−2 360 B** de imagen: 2 724 B de tablas menos 200 B de decodificador y lo que el enlace reacomoda. El
intercambio es 2 560 B de flash por 10 404 B de RAM, el recurso que sobraba. `resource_map.py --check` queda
en verde con **1 680 B sobre el piso**.

**Nada que lee un preset cambia.** `presets_pack_init()` reconstruye los arrays idénticos en `.bss` y la
tabla de motores sigue apuntando a un `preset_t *`: `apply_preset_to`, `PR_NAME`, los navegadores, los
generadores y el importador de proyectos no se tocaron. Corre una vez en `voices_boot()`, y los seis arneses
que leían la biblioteca sin arrancar ahora arrancan como ya hacían el seno y la curva de FM6.

Se midieron y no se aplicaron: TP/GP a índices (808 B brutos, sin ganancia demostrable), GENRE/DSTYLE/RECIPE
(unos cientos de bytes por un pool nuevo), máscara estrecha (−313 B peor), diccionario de máscaras (+916 B
peor) y nombres por delta de 1 B (imposible: las tablas no están ordenadas). PAGES e ICON_MAP no se
reintentaron. `ui_input_frame` no se tocó: sigue en 30 754 B y sus extracciones medidas empeoran el
enlace.

Y una regla nueva, que ya existía para el seno y la curva de FM6: un arnés que lee un preset de fábrica arranca
antes (`voices_boot()`). Los veinte que lo hacían sin arrancar ahora lo hacen; ninguno deja de comprobar lo que
comprobaba. Un `constructor` no servía: los arneses hacen `#define __attribute__(x)`.

Al medir el árbol aparecieron dos bases viejas rotas por el commit anterior (`61054e39`, los niveles de carga de
25 presets, que no regeneró ni la base de píxeles ni la de audio): **86 cuadros**, **105 renders** y los **61
segundos** de la escena en vivo de seis pistas. Se comprobó primero que el árbol base da exactamente los mismos
números y los mismos hashes, y se regeneraron las tres bases: 86, 105 y 61 líneas, ni una más. En el camino se arreglaron cuatro cosas que `main` ya traía rotas, con la misma prueba de que lo estaban antes:
`tests/preset_library_test.py` no compilaba desde que el nombre es un offset, `tests/resources_test.py` seguía
pidiendo las curvas de 1 B (son de 3 bits desde FASE 2/5), `tests/engine_size_test.py` pedía `ad_v` (hoy el
arena: `ad_slot`) y el mock del Web Studio llevaba tres listas de presets viejas. Y una línea de firmware:
`1u << PF_END` con `PF_END == 32` era un desplazamiento indefinido que UBSan estricto detenía — `PF_BELOW()`
lo hace explícito y el enlace mide exactamente lo mismo.

Queda un grupo en rojo, también anterior y ajeno a esto:
`cloud_hot_test` («CLOUD's line never clamps»), idéntico en el árbol base: es la cabeza del reverb en la nube
con envíos muy por encima de fondo de escala, y no se toca sin medir el DSP.

Detalle y mediciones: `docs/FASE1_XIP_PRESETS_2026-11-26.md`. **No** está observado en una unidad.

## v2.16.3 — el delay y el reverb de FX > BUSES, dibujados como lo que hacen

El bloque DELAY mostraba cuatro rectángulos concéntricos y un punto recorriendo el de afuera: se leía como un
marco con una mosca, no como un delay, y el icono de su cabecera era ese mismo marco. El bloque REVERB tenía la
cola correcta pero quieta una vez que el retorno se estabilizaba.

- **DELAY: el tren de ecos.** Cinco ecos, la cabeza a la altura que pide MIX, cada uno más corto y más apagado
  según FEEDBK —el parámetro que el bus aplica de verdad—, con un cabezal brillante que avanza un eco por tick
  (`fm1_ms`) para que la repetición se vea repetirse. La línea del suelo es el envío; con MIX a 0 se queda en el
  gris del riel.
- **REVERB: la cola brilla.** Las nueve barras siguen, y un resaltado recorre la caída con el reloj, así que la
  cola se ve sonar mientras suena. El resaltado es una mezcla de los colores que ya estaban (nada de tokens
  nuevos) y respeta GREY / MONO.
- Los otros cuatro bloques no se tocaron: CHORUS (dos carriles), SLICER (compuertas con el paso encendido),
  PUNCH (transitorio y ducking) y MASTER (medidor, pico y lámpara de clip) ya animaban.

Coste **+144 B** de XIP [AC791N]: 582 240 B de 583 612 (**1 372 libres**). Verificación: `ui_render` completo,
208 pantallas × 22 paletas, 0 hallazgos de lint y 0 desalineaciones en 4 234 479 medidas; **13 cuadros**
regenerados (todas las paletas de FX > BUSES) y la base de píxeles queda en 3 321 cuadros, idéntica en la
segunda pasada. Visto en el frame renderizado: el tren de ecos del delay y el brillo de la cola del reverb.
**No** está observado en una unidad.

## v2.16.2 — el gráfico de CHORUS se mueve

El gráfico de la página FX > CHORUS dibujaba los tres barridos del bus (RATE, DEPTH, STEREO, TYPE) pero su fase
avanzaba **0,14 px por cuadro** en el extremo lento: un ciclo cada ~14 s sobre una ventana de 234 px. En la
pantalla eso no es movimiento lento, es una imagen quieta, y el informe fue exacto: «no se mueve en lo absoluto».

Ahora la fase va en **tiempo real** (`fm1_ms`, no el contador de cuadros) y el ciclo dura **1,2 s en RATE 0 y
0,3 s en 127**: visible en todo el recorrido del knob, y más rápido con él en vez de menos. DEPTH, STEREO y TYPE
ya se leían cada cuadro sobre `song.g`, así que el dibujo responde a los cuatro mandos. Coste: 0 B (582 096 B,
1 516 libres [AC791N]).

Verificación: el barrido completo regeneró **13 cuadros** de la pantalla CHORUS (todas las paletas) porque la
fase ya no es la del contador de cuadros; `ui_render` sigue en 0 hallazgos de lint y 0 desalineaciones en
4 234 479 medidas, y la base de píxeles quedó actualizada a 3 321 cuadros. **No** está observado en una unidad.

### lo que esta entrega no hizo

- **TP/GP a índices de 16 bits sobre un blob**: no se intentó. Los dos intentos de la misma transformación ya
  medidos en esta línea (PAGES −192 B, ICON_MAP −92 B) salieron negativos porque el linker fusiona los literales
  con los del resto de la UI; antes de tocar 127 + 40 descriptores hay que medir una muestra, y esa medición es
  el primer paso de la próxima pasada, no un cambio a ciegas.
- **Revisión de todos los iconos y animaciones de las variantes**: la consola de BUSES ya anima sus seis
  bloques (tren de ecos con pulso en DLY, cola de nueve barras en REV, dos carriles de CHO, compuertas de SLI,
  transitorio de PCH, medidor de MST) y este pase no la tocó; los iconos son los de `ui_icons` y no se
  rediseñaron.

## v2.16.1 — los vúmetros de FX > BUSES se despiertan con la señal, y la división de ui_input_frame medida

La primera página de FX (el consola de buses) tenía los vúmetros dormidos: reaccionaban sólo cuando la mezcla
ya estaba al máximo. No era el DSP, era la escala de dibujo.

### el arreglo

`fxb_px()` en `ui_fxb.c` dividía el pico de `fx_vu` por **7 000**, el techo que las cuatro barras de las otras
páginas de FX tenían *antes* de v1.8.4 (y que se corrigió allí a Q15 completo, 32 767, con `fx_meter_target`).
La consola se quedó con el número viejo, así que un bus enviado por debajo de ~80 % de ese rango imaginario
pintaba una barra vacía y la página parecía muerta hasta que el mix ya estaba pegado.

Ahora pasa por `fx_meter_target()` —la misma escala que el resto de FX— y aplica una **raíz cuadrada**, que es
la curva de dB barata que una barra de 56 px necesita: 10 % de escala completa son 17 px, un cuarto son 28,
escala completa 56, y el primer tramo se enciende con la primera muestra que el DSP mida (redondeo hacia
arriba, antes el tramo sólo se encendía al llegar al siguiente 1/6). +16 B de XIP [AC791N].

La base de píxeles se regeneró: estaba vieja desde v2.16.0 (la cadena de versión del splash y de ABOUT, las
pantallas nuevas de VOICE/VOICE 2 y ahora los medidores): **3 321 cuadros**, y el barrido los reproduce
idénticos.

### lo que se probó y NO se quedó: dividir ui_input_frame

Se extrajeron dos familias de `ui_input_frame` (30 754 B) a su propia función `static noinline`, midiendo el
delta del ELF enlazado tras cada una y comparando el barrido completo:

| familia extraída | XIP |
|---|---:|
| los avisos de TRACKS 4 LOW / ALL TR DEG (0.6.18, 0.6.28, 0.6.45) | **+480 B** |
| las ranuras compartidas del modelo de reverb (JIANT 0.6.5, 0.6.12) | **+164 B** |

Las dos **empeoran**: el build es `-Oz` y pi32v2 no tiene llamadas largas, así que cada frontera `noinline`
paga su llamada, su marco y la reorganización de registros, y no recupera nada a cambio. Se revirtieron las
dos, como pedía la regla de la fase: ningún corte que empeore el tamaño se queda. La división por familias no
es una vía de XIP en este compilador; el margen sigue en 1 516 B y el camino que queda es el de la fase 1/10
(payload de presets por diferencias, 13 564 B de tablas).

## v2.16.0 — 2.16: el glide en perspectiva, el vúmetro fuera de PERFORMANCE y 1 496 B de XIP

Fase de recuperación de XIP con dos arreglos de interfaz que estaban abiertos. Sin cambios de DSP, de
motores, de presets guardados ni de calidad visual.

### lo que se ve

- **EDIT > VOICE y EDIT > VOICE 2 tienen gráfico.** Las dos últimas páginas de EDIT eran `GR_NONE`: cuatro
  números y la placa vacía. Ahora dibujan el portamento en profundidad, como el túnel del visualizador: dos
  raíles que convergen en un punto de fuga, travesaños que se cierran con la distancia y el recorrido de la
  voz desde el carril cercano hasta la nota. El degradado es real (de `T_SURF` en el fondo al acento de la
  página delante), no un tramado. GLIDE (o M.STRT en VOICE 2) decide en qué travesaño se engancha la nota
  (0: ya está, 127: hasta el punto de fuga); GLMODE RATE suaviza la caminata y TIME la reparte; PRIO y ALLOC
  mandan la voz por el lado izquierdo o el derecho del camino. Todo lo que se lee es el valor que corre el
  DSP.
- **HOME > PERFORMANCE ya no termina en un vúmetro.** La banda de barras de nivel que cierra el fondo de
  OVERVIEW y MIXER caía bajo los cuatro mandos de PERFORMANCE (filas 164..192): era el «vúmetro» que se veía
  abajo del todo en la tercera pantalla. El campo de ambiente pide ahora su suelo por parámetro y
  PERFORMANCE se queda sin él: quedan las brasas, se va el medidor.

### los bytes, medidos [AC791N]

| cambio | XIP |
|---|---:|
| `DRUM_MAP` de punteros a índices de un byte + `DM_PAT` | **−592 B** |
| `param_desc_t` a 16 B (fmt, min, max, def de un byte) | **−1 692 B** |
| `preset_t.name` de puntero a índice de 16 bits en `PRESET_NAMES` | **−568 B** |
| el gráfico nuevo de VOICE / VOICE 2 | +730 B |

Imagen **582 064 B** de 583 612 (1 532 libres; eran **36** al empezar la fase). Las tablas de páginas y de
iconos se probaron y **se revirtieron con su medida**: pasar sus nombres a índices costaba 182 B y 92 B
respectivamente porque el linker ya fusiona esos literales con los del resto de la UI.

**Sigue en rojo:** `tools/resource_map.py --check` da `FAIL XIP free 1532 < floor 2048`. Faltan 516 B y este
release no lo esconde: el camino grande que queda es codificar los presets de fábrica por diferencias contra
el vector por defecto de cada motor (13 564 B de tablas, 5-6 KB recuperables), con su decodificador probado
valor por valor en las nueve rutas de carga.

### memoria (fase 2/10)

El presupuesto de RAMTEXT no medía RAMTEXT: `tools/mem_budget.py` seguía con la longitud de antes de
FASE 2/6 (`0x6000` en vez de `0x5200`), así que daba por buena una ventana que tenía **396 B libres**
contra su suelo de 1 024. Corregido el número, el par de undo (2 x 3 840 B, main loop puro) se va del
`.ramdata` de RAMTEXT al pool, donde ya viven las otras imágenes de proyecto: **RAMTEXT pasa de 396 a
8 224 B libres** y el pool paga 7 680 B (le quedan 16 676, más del mínimo de 8 KiB). Las otras cuatro
ventanas no se mueven. Mapa completo, vidas de las siete imágenes de proyecto, pilas medidas y
concurrencia: `docs/FASE2_RAM_2026-11-26.md`.

De paso, la validación recompiló la suite entera y encontró que el cambio de nombre de preset a offset
había dejado nueve binarios de prueba rotos (`project_test`, `ui_test` y `preset_audit_test` hacían
segfault): 22 sitios en 16 archivos pasan ahora por `PR_NAME()`.

### verificación

- **[AC791N]** `./build.sh` enlaza; `drumx_test`, `pattern_len_test`, `preset_audit_test`, `project_test`,
  `backup_test`, `ui_test` y `text_ref_test` (6 732 cadenas × caras × paletas) pasan.
- **[HOST x86]** `ui_render`: **208 pantallas × 22 paletas**, 0 hallazgos de lint, 0 tintas sobre su propio
  color, 0 GREY/MONO fuera de gama, **4 234 479 medidas de alineación y 0 desviaciones**. La escena
  `voice2` es nueva: la segunda página tenía frame propio desde ahora.
- **[HOST x86]** `tools/gen_preset_categories.py` lee los nombres por el índice nuevo: `docs/PRESET_CATEGORIES.md`
  y `build/gen/preset_cats.h` salen **idénticos** a los de antes (296 presets, mismas categorías).
- **[unidad FM-1]** no medida: no hay unidad en este entorno.

### Sin publicar — 8 fases sólo donde la cara S las necesita

`text_spacing` cierra: la S mide **0,202 px** (rms 0,059, **0 pares sobre 0,25**), «Gl» pasa de −0,26 px a
**−0,025 px**, M 0,044 y L 0,432 (0 sobre 0,5). El umbral no se movió.

### cómo entra sin tocar motores, presets ni calidad

- La grilla fina es **por glifo**, no por cara: `tools/gen_aa_font.py` rasteriza la S a 8 fases y guarda las 8
  sólo para los 20 glifos de los pares que fallan (`DEEP = "GRacdehilmnopqrstvxy"`); el resto conserva sus 4 de
  siempre (las pares: 0, ¼, ½, ¾), que son exactamente los bitmaps que ya dibujaba, más un solo registro para las
  figuras y el punto. `AF_S_GI` da la primera entrada de cada glifo y `AF_S_X` sus fases a **2 bits por glifo**.
- `aafont_t` gana `gi` y `x`; `gfx.c` toma el paso y el índice del glifo (`glyph_x`). M y L quedan con
  `gi = x = 0`, o sea el camino de antes.
- Las caras de una sola grilla siguen con sus corridas rellenas por glifo (`k << psh`): el espejo de
  `text_ref_test.c` indexa igual y no cambia una línea de comportamiento.

### las medidas, por clase

- **[AC791N]** imagen **583 592 B** de 583 612 (20 libres; antes 580 520), XIP 578 812 B (código 453 884 +
  constantes 124 928), RAM 75 664 / 98 304, POOL 296 156, LOWBUF 28 488. Coste: **+3 072 B** frente a las 4 fases,
  contra los **+10 353 B** de las 8 fases en toda la cara; el desborde de 5 512 B desapareció sin recortar nada.
- **[HOST x86]** barrido 207 pantallas × 22 paletas: **0 lint, 0 tintas, 0 GREY/MONO, 0 desalineaciones**
  (4 232 638 medidas), **3 040 cuadros cambiados** (la tipografía corre hasta 0,12 px al sentarse en la grilla
  fina); base `tests/ui_pixels.txt` regenerada, `3 305 frames recorded`.
- **[HOST x86]** `text_ref_test` 6 732 cadenas × caras × paletas: **0 pines de fin y 0 píxeles** distintos del
  espejo; `text_spacing_test.py` en verde; `theme_test`, `ui_test`, `control_map_test` (24 825, 0 fallos) y
  `engine_param_test` (240 × 3, 0 sin efecto) en verde.
- **[unidad FM-1]** no medida: no hay unidad en este entorno.

## v2.15.0 — 2.15: las seis fases, las tarjetas de MORPH/TILT/LFO CURVE y la medida de las 8 fases

Release de acumulación: todo lo que quedó «Sin publicar» desde 2.12.0 entra aquí, con el registro de glifo que
acepta caras de más de 8 KiB y la medición real de text_spacing a 8 fases.

### lo que sigue en rojo, dicho en la release

- **text_spacing**: la cara S sigue midiendo **0,258 px** contra el límite de 0,25 en un solo par («Gl») y
  `text_spacing_test.py` falla por eso. Las 8 fases lo bajan a **0,157 px** (y «Gl» a −0,025 px) pero el enlace no
  entra: `region XIP overflowed by 5512 bytes`. El umbral no se bajó y este release no lo esconde.
- El resto de la suite del host no se pudo completar dentro de la ventana de 5 minutos de este entorno; las pruebas
  que se corrieron y pasan están en el commit del release.

### el registro de glifo acepta caras de más de 8 KiB (medida de las 8 fases de S)

- **El bloqueo del generador**: `aag_t` empaquetaba el `off` del bitmap en 13 bits (máx. 8 191) y la cara S a 8 fases
  pide 8 223, así que `gen_aa_font.py` abortaba en el `assert` y no escribía `build/gen/ui_fonts.h`. La palabra era de
  31 bits: el bit libre pasa a `off` **(14 bits, 0x3FFF)**, con los demás campos desplazados uno; sigue siendo **4 B por
  glifo y fase**. `gfx.c` y el parser de `tests/text_spacing_test.py` leen el mismo formato.
- **Medido a 4 fases** (el valor que queda en el árbol): 3 305 cuadros **idénticos** a la base, 0 lint, 0
  desalineaciones, XIP 575 740 B (código 453 968 + constantes 121 772) e imagen **580 520 B** — 16 B menos que antes del
  cambio por los inmediatos más anchos. `text_spacing_test.py` sigue en 0,258 px: el umbral no se tocó.
- **[AC791N] Medición a 8 fases** (no se queda en el árbol): el generador sí escribe el header — fuente S: datos
  14 417 B + tabla 4 750 B = 19 168 B contra 8 814 B, fuentes 31 396 B contra 22 034 B; **el enlace falla con
  `region XIP overflowed by 5512 bytes`** (imagen ≈ 589 124 B contra un slot de 583 612 B). El par «Gl» de S pasa de
  **+0,258 px a −0,025 px** y el máximo de la cara de **0,258 a 0,157 px** (rms 0,105 → 0,055).

### rediseño: la tarjeta libre del LFO CURVE pasa a ser RETRIG

- **LFO CURVE (LFO)**: el cuarto mando era una tarjeta en blanco. Ahora es **RETRIG**: **ON**, una nota reinicia el LFO
  desde **PHASE**; **OFF**, el LFO corre libre y la nota se le une donde está. Es el mismo byte que PHASE (−1 = FREE)
  leído como OFF/ON, así que las dos páginas nunca se contradicen; no añade parámetro ni cambia el formato guardado.
- **Medido**: 207 pantallas × 22 paletas con **0 hallazgos de lint, 0 tintas sobre su propio color, 0 desalineaciones
  y 0 píxeles GREY/MONO fuera de gris**; 32 cuadros cambiados (LFO CURVE en sus paletas), base de píxeles al día.
  Pasan `ui_test`, `engine_param_test` (240 mandos × 3 presets, 0 sin efecto), `control_map_test` (24 825
  comprobaciones, 0 fallos) y `chorus_rate_test`.
- **[AC791N]**: XIP **575 756 B** contra 575 616 B antes (código 453 972 + constantes 121 784) e imagen **580 536 B**
  con **3 076 B** libres, contra 580 396 B antes. RAM 75 664 / 98 304, POOL 296 156, LOWBUF 28 488, alcance 10 124 B.

### rediseño: las tarjetas vacías del MORPH y del TILT se llenan con lo que la página es

- **MORPH (EDIT)**: tenía tres mandos muertos y tres tarjetas en blanco bajo el gráfico. Ahora los cuatro controles son
  reales: **MORPH**, **WAVE** (la onda que se está interpolando, con su nombre según el motor: SAW, PWM, SYNC, RING…),
  **TILT** y **DETUNE**. Los tres añadidos cambian lo que el crossfade suena; `engine_param_test` sigue dando **0
  mandos sin efecto** (240 × 3 presets).
- **TILT (EDIT)**: dos tarjetas vacías pasan a ser **M.STRT** (la dispersión con la que arranca cada nota) y
  **GLIDE** (el portamento del ataque), las dos cosas que esta página ya trataba de la voz.
- **Medido**: 207 pantallas × 22 paletas con **0 hallazgos de lint, 0 tintas sobre su propio color, 0 desalineaciones
  y 0 píxeles GREY/MONO fuera de gris**; 96 cuadros cambiados (MORPH y TILT en sus paletas), base de píxeles al día.
  `ui_test` y `engine_param_test` pasan.
- **[AC791N]**: XIP **575 616 B** antes y después (código 453 868 + constantes 121 748) e imagen **580 396 B**
  (3 216 libres) también antes y después: las páginas ya existían y sólo cambia qué parámetro ocupa cada tarjeta, así
  que no se añadió código ni datos. RAM 75 664 / 98 304, POOL 296 156, LOWBUF 28 488, alcance 10 228 B. RAM 75 664 / 98 304,
  POOL 296 156, LOWBUF 28 488, alcance 10 228 B.

### camino a 3.0: trabajo por bloque fuera del filtro de pista

- **`tf_run` (voice.c)**: la posición dentro del bloque (`w`) se calculaba en cada muestra aunque sólo la usan tres
  casos (entrada del filtro, salida, crossfade de TYPE). En el estado estacionario —el caso común, y el de seis
  pistas a la vez— era un desplazamiento muerto por muestra y por pista; ahora se decide una vez por bloque.
- **`voice_render` (voice.c)**: el residuo de afinación se sumaba tres veces por voz y por bloque; ahora una, en un
  local.
- **Prueba**: `regress` con **316 renders dorados idénticos**, 0 fallos de salud ni de voces. La salida no cambia bit
  a bit. CPU antes/después en cifras no es medible en este host (`0 instr` y reloj de 10 ms), y así se declara.
- **[AC791N]**: imagen 580 396 B de 583 612 (3 216 libres), RAM 75 664 / 98 304, POOL 296 156, LOWBUF 28 488,
  alcance 10 228 B.

### cierre de las seis fases

- **SEQ > AUTO LIST y SEQ > AUTOMATION dejan de ser páginas vacías**: la lista sin locks explica que un mando sobre un
  paso graba su valor, y la automatización sin movimientos dice «NO MOVES YET» y qué tecla empieza a grabar. Eran las
  dos peores del auditoría de la FASE 4 (109 y 96 px de banda vacía).
- **Banner del repositorio rehecho** (`assets/branding/quantum_banner.png`, 1280×420) con cuatro capturas reales del
  barrido (HOME, PRESETS, FILTER, PATTERN): los píxeles que pinta el firmware, no un render de marketing.
- **Recorrido de las seis fases, en un solo documento**: `docs/FASE6_CIERRE_2.15_2026-11-26.md` tiene el estado de
  cada pendiente heredado (qué se cerró y qué sigue, con su medida y su razón), las cifras de la build y los
  bloqueos por nombre: sin `emcc` no hay emulador nuevo, sin `gh` no hay Release de GitHub, sin unidad no hay prueba
  física.
- **Medido [AC791N]**: imagen **580 364 B** de 583 612 (3 248 libres), RAM 75 664 / 98 304, POOL 296 156, LOWBUF
  28 488, alcance 10 268 B. **[HOST]**: 3 305 cuadros, 0 hallazgos de lint, 0 tintas sobre su propio color, 0
  píxeles fuera de gris; `regress` con 316 dorados idénticos.

### FASE 5/6: GLIDE y STRUM entran en la matriz de modulación

- **Dos destinos nuevos, 32 y 33**, añadidos al final de la lista (`MD_GLIDE`, `MD_STRUM`; `MD_N`/`QG_DST_N` 32 → 34)
  para que ningún número guardado cambie de significado. Son los dos únicos parámetros que el DSP lee en el ataque de
  la nota y que ninguna fuente podía mover nota a nota: el tiempo de portamento y la separación del acorde. Con
  `VEL -> GLIDE` las notas suaves se deslizan y las fuertes no; con `AT -> STRUM` el acorde se abre bajo la presión.
- **Sin coste en el DSP**: escriben el mismo byte que la página ya escribe, en el bloque, y `mod_end` lo devuelve.
  Cero estado por voz, cero trabajo por muestra.
- **Cobertura nueva en `mod_test`**: LFO sobre GLIDE y sobre STRUM mueven el parámetro y lo devuelven, y los dos
  nombres existen para la interfaz. `etapa7_audit_test` pasa con la lista de 34.
- **Medido [AC791N]**: imagen **580 172 B** de 583 612 (3 440 libres), alcance 10 388 B, RAM 75 664, POOL y LOWBUF
  iguales. **[HOST]**: `regress` con **316 renders dorados idénticos**, 0 fallos de salud y de voces, 1 fallo de
  presupuesto de CPU del host (el conocido), 0 notas por encima del +40 %; `mod_test`, `phase5_test` y las pruebas
  de web pasan. No se escuchó: no hay salida de audio ni unidad en este entorno.
- **Pendiente**: el Web Studio mostrará los dos nombres cuando se reconstruya el emulador WASM (aquí no hay `emcc`);
  las pruebas del editor validan contra ese artefacto, así que no se tocó.

### FASE 4/6: auditoría de las 207 pantallas y la respuesta del FILTER a escala propia

- **`filter_pass` / `graph_filter` (ui_graph.c)**: la curva se escalaba contra el techo fijo de `flt_mag` (1180), así
  que un tipo que nunca baja —SHELF entre 400 y 1000— se dibujaba en el tercio superior con dos tercios de banda
  vacía. Ahora cada tipo se escala a su propio recorrido sobre el barrido, con un duodécimo de margen, y las cuatro
  pasadas de profundidad comparten ese recorrido para seguir siendo copias. Medido en el barrido GREY: el hueco
  plano de `filter_shelf` baja de 71 px a 41 (los 41 son el margen inferior común), y lo mismo NOTCH (55 → 41),
  VOWEL (44 → 41) y SCREAM (60 → 41).
- **Base de píxeles regenerada**: 65 cuadros cambiados (las páginas FILTER en sus paletas), 0 perdidos, 0 nuevos.
- **Auditoría**: las 207 pantallas × 22 paletas con dos medidas por pantalla (tinta y corrida de filas planas) además
  del lint; el registro de las ocho pantallas que siguen con hueco muerto y su medida está en
  `docs/FASE4_AUDITORIA_2026-11-26.md`.
- **Medido [AC791N]**: imagen **580 132 B** de 583 612 (3 480 libres), alcance de llamadas desde RAM 10 396 B
  (mínimo 8 192), RAM 75 664, POOL y LOWBUF iguales. **[HOST]**: 0 lint, 0 tintas sobre su propio color, 0
  desalineaciones, 0 píxeles GREY/MONO fuera de gris.

### FASE 3/6: profundidad y ambiente compartidos, y la suite vuelve a arrancar

- **`ux_ambient()` (gfx.c)**: un solo componente para el fondo de la banda de cuerpo. Seis bloques en tres filas de
  profundidad —más oscuros que la placa, con borde superior iluminado, pie en sombra y canto lateral, el acento en
  el borde de la fila cercana— y dieciocho motas en tres profundidades (1/2/3 px de tamaño, 1/2/3 px por paso,
  brillo creciente). Todo sale de un hash de (índice, semilla): sin reservas, sin RNG, sin flotantes, sin tabla; el
  mismo `t` dibuja los mismos píxeles. Sembrado por capa, así que dos capas no abren con la misma imagen.
- **Bordes de la placa** en `draw_layer`: borde superior iluminado, pie teñido de acento y laterales en sombra (tres
  fills), para que el cuerpo esté delante del ambiente y no sea un recorte plano.
- **Reloj de ambiente** en la firma de redibujo: `ui.frame / 15` (~2 Hz), sólo fuera de FX y de MONO/BW. La banda se
  repinta dos veces por segundo en reposo; el ambiente añade ~1 500 px a un repintado de 29 280 (≈5 %) que ya
  ocurría.
- **La suite vuelve a compilar**: `core.h` incluye las tablas generadas bajo `__has_include` porque su inline
  `chorus_inc()` lee `CH_INC`; `tests/upreset_test.c` incluía `core.h` sin ellas y cortaba `tests/run_tests.sh` en
  la primera parada.
- **Pendientes de las fases 1 y 2, medidos y registrados** (`docs/FASE3_3D_AMBIENTE_2026-11-26.md`): el CLOUD a
  SIZE 127/RATE 127 queda 0,1 dB corto y la compensación del lazo no cambia nada porque la línea está congelada
  (revertida, sin relajar la aserción); el interletraje `Gl` a 12 px da 0,258 px contra 0,25 por cuantización del
  rodamiento de la tabla rasterizada, y arreglarlo exige regenerar las tablas AA y re-basar el barrido entero.
- **Tercer pendiente, también preexistente**: `preset_audit --gate-sound 0.05` marca ANALOG 'HARP PLUCK' /
  'SLOW TIDE' a 0,044 (reproducido en el árbol anterior); es rediseño de contenido y queda registrado.
- **Medido [AC791N]**: imagen **579 988 B** de 583 612 (3 624 libres), alcance de llamadas desde RAM **10 540 B**
  (mínimo 8 192), RAM 75 664, POOL y LOWBUF iguales. **[HOST]**: 3 305 cuadros con 0 hallazgos de lint, 0 tintas
  sobre su propio color, 0 desalineaciones y 0 píxeles GREY/MONO fuera de gris.

## v2.14.3 — FASE FX LATCH: la capa de performance deja de ser una pantalla aparte

- **FX LATCH usa la fila de tarjetas del instrumento.** `layer_cards(LAYER_FX)` dibuja LATCH (estado real de
  `perf_latch_on`, con `OCT+` / `HOLD`), DEPTH (`perf_k[3]`), FILTER (el corte real `pf.lc`/`pf.hc` en la barra y
  LPF/HPF en el texto) y BANK (`pfx_bank` con el destino `pfx_tgt`): mismo chaflán, mismos iconos y mismas barras
  que cualquier otra página, y las barras son valores del DSP, no decoración. Antes eran dos tarjetas dibujadas a
  mano, sólo texto, dentro del mapa.
- **El mapa es una sola banda de 122 px** con su propio suelo: `ux_ground_rows` de 240 px de ancho con escalones de
  1–4 px, borde superior iluminado, pie en sombra, columnas de 1 px en x = 0 y x = 239, y el pie de la capa
  continuando la misma rampa hasta la última fila. Se van el doble `cv_begin`/`cv_blit` y `fx_text_y0/fx_text_y1`.
- **Profundidad**: fila posterior del teclado al 12 % (6 px arriba, 4 px a la derecha), teclas con borde superior
  iluminado y pie en sombra, tapa y marco en la tecla retenida, tapa en la bloqueada, tecla no disponible atenuada.
- **Bugs corregidos en `perform.c`**: el readout de los cabezales devolvía `BM_*` en el campo de estado (un REV
  capturando se pintaba como leyendo) — ahora `state ? 2 : 1`; `perf_buf_select()` recorría dos veces los mismos
  efectos (un solo recorrido con `PF_BUF`); `perf_count()` comparaba seis constantes por bit (una máscara).
- **Medido [AC791N]**: imagen **579 332 B** de 583 612 (**4 280 libres**, antes 1 476), XIP 452 912 de código +
  121 640 de constantes, alcance de llamadas desde RAM **11 184 B** (antes 8 416), RAM 75 664 (+32), POOL y LOWBUF
  iguales. El rediseño libera 2 804 B porque deja de dibujar a mano lo que el instrumento ya dibuja.
- **[HOST]**: barrido de 3 305 cuadros con **0 hallazgos de lint**, 0 tintas sobre su propio color, 0
  desalineaciones (4 073 426 medidas), 0 píxeles GREY/MONO fuera de gris; 80 cuadros cambiados, todos de la capa
  FX LATCH; 316 renders dorados idénticos; `perform_test` y `ui_test` pasan.
- **No verificado en hardware**: no hay FM-1 en este entorno. Detalle y límites en
  `docs/FASE_FX_LATCH_2026-11-26.md`.

## v2.14.2 — FASE 2/6: la caché de ventanas angostas entra en el presupuesto de XIP

- **La caché de ventanas angostas (`FELUCCA_WINCACHE`) queda encendida.** Llevaba implementada desde la Fase 6,
  medida y apagada porque el enlace se pasaba de XIP por 2 752 B. Cuesta **3 288 B** y ahora entra: **29 952 → 21 440
  px por cuadro quieto (−28,4 %)** con los **3 305 cuadros del barrido idénticos** y 0 píxeles cambiados. Son las
  columnas de EDIT, las tiras del MIXER y los módulos de FX > BUSES: ventanas angostas que la tabla de filas de 240
  no cubre y que se reenviaban enteras aunque no cambiaran.
- **Linker**: RAMTEXT sube 2,5 KiB (`0x01C70C00` → `0x01C71600`, longitud `0x5C00` → `0x5200`) porque el código en
  RAM perdía su ventana de 8 KiB de llamadas con la caché encendida (5 856 B → **8 416 B**). La banda de guarda
  sigue en `0x01C76800`. `.noinit` gana 48 B (cuatro ventanas) y queda con 76 B libres.
- **Medido [AC791N]**: imagen **582 136 B** de 583 612 (1 476 libres), XIP 455 680 de código + 121 676 de
  constantes, RAM 75 632 (=), POOL 303 328 (=), LOWBUF 28 488 (=). `xip_audit` regenerado: **0 secciones muertas**,
  0 B de relleno; fuentes 20 660 B, presets 13 564 B, cadenas 25 562 B. **Los cinco controles del build pasan.**
- **[HOST]** 316 renders dorados idénticos, barrido de 207 pantallas × 22 paletas con 0 desalineaciones, `ui_test`,
  `ui_flicker_test`, `ui_nav_test`, `theme_test`, el arnés de presets (296/296), `install_test`, las tres pruebas de
  web y la tabla de panel: pasan. `memory_map_test` pasa con el mapa nuevo.
- **No se reintenta lo descartado con medida**: compresión de cadenas (`STR_PACK.md`), duraciones por paso
  (agotaba LOWBUF), compresión de presets / `UAC_FIR` / descriptores. **WASM queda bloqueado**: no hay `emcc` en este
  entorno y el repositorio no guarda un `.wasm`, así que no se compara su tamaño.

## v2.14.1 — FASE 1/6: lo que se paga dos veces dentro del bloque y en cada cuadro

- **`fx_trip()` (la ruta de fallo del audio) ponía a cero `dly_buf` dos veces**: un `for` de 65 536 iteraciones
  (131 072 B de stores) y, acto seguido, el `memset` de la misma línea. El bucle se va: 131 072 B menos de trabajo
  dentro del bloque, en el camino que tiene menos tiempo libre.
- **FX > MASTER llamaba hasta cuatro veces a `audio_out_peak()`** en un ternario (`peak(0) > peak(1) ? peak(0) :
  peak(1)`), y cada llamada recorre las 256 muestras del anillo del DAC: ahora una lectura por canal, mismo valor.
- **GLOBAL calculaba `div_samples(2)` dos veces por cuadro** (una división, vía `beat_samples()`): una vez, reusada.
- **La base de píxeles no podía pasar en un árbol limpio**: se había grabado con `git describe` y `run_tests.sh`
  compila con `FELUCCA_VERSION` de `felucca.c` (`v2.12.0`), así que ABOUT y SPLASH diferían en 48 cuadros.
  Regenerada con la receta del suite: 3 305 cuadros idénticos.
- **Medido [AC791N]**: imagen 578 856 B (578 936 antes, −80), XIP 452 392 B de código (−88) + 121 684 de
  constantes, RAM 75 632 B (=), POOL 303 328 con 24 352 libres (=), `BLOCK_PATH` estático 34 835 (=). **[HOST]**
  316 renders dorados idénticos, 0 fallos de salud ni de voces; `audio_stress` (6 motores, 6 pistas, todos los
  buses) sin picos, sin no finitos y sin saltos; barrido de 207 pantallas × 22 paletas con 0 desalineaciones.
- **Sin tocar**: no hay `malloc`/`free` en el firmware (nada que fragmentar), las arenas de motor son uniones por
  pista/ranura (no hay buffers duplicados) y las tablas que viven en RAM se construyen al arrancar para no pagar
  XIP por muestra. Los pendientes de calidad (`cloud_hot` a 0,1 dB del criterio, `Gl` a 0,258 px) quedan
  diagnosticados en `docs/FASE1_PERF_MEM_2026-11-26.md`, no relajados.

## v2.14.0 — PWM, SYNC, RING y SAW3 también son ondas (y también tienen profundidad)

- **Las cuatro variantes especiales de ANALOG dibujaban una recta y se saltaban la profundidad.** `graph_morph()`
  tiene un camino general con cuatro capas (la curva y tres copias más planas, más altas y más oscuras) y un
  camino propio para PWM, SYNC, RING y SAW3 que pintaba una rampa de esquina a esquina y hacía `return` antes del
  bloque de profundidad: eran las únicas pantallas de MORPH sin onda y sin 3D, y la recta no representaba nada de
  lo que procesa el DSP. Ahora cada una dibuja **la forma que hace `analog_ext()`** desde el MORPH de la página —
  el pulso de `an_pw()` (50 % … 99 %), el segundo oscilador del SYNC con la relación de `an_mext()`, el producto
  del RING a esa relación y las tres sierras del SAW3 separadas por DTUNE + MORPH — y entra por el **mismo**
  `morph_st` y `morph_pass()` que el resto: **cuatro capas de profundidad, la barra de recorrido y la etiqueta**,
  sin una segunda implementación del efecto.
- **Barrido**: cuatro escenas nuevas (`morph_pwm`, `morph_sync`, `morph_ring`, `morph_saw3`), 203 → **207
  pantallas × 22 paletas**, base de píxeles regenerada a 3 305 cuadros; lint, alineación (0 desvíos en 4 069 937
  mediciones) y las puertas `--regions/--idle/--bands/--headers` pasan. `morph_depth`, `ui_test`,
  `chorus_rate_test`, `control_map_test` y `phase2_test` pasan.
- **Enlace**: la XIP creció 500 B y el alcance de llamadas desde el código en RAM quedó 160 B corto del mínimo;
  RAMTEXT sube 1 KiB (`0x01C70800` → `0x01C70C00`) y su longitud baja lo mismo (`0x6000` → `0x5C00`), con la
  banda de guarda en el mismo sitio: alcance 9 056 B, RAM code 3 940 B de 23 552.
- **Medido**: **[AC791N]** imagen 578 936 B de 583 612 (4 676 libres), XIP 452 480 + 121 676, RAM 75 632 de
  98 304, pool spare 24 352, LOWBUF 28 488 de 32 768. **[HOST]** el resto. Sin mediciones en la FM-1 física.
- **Pendiente de la fase**: el rediseño pantalla por pantalla más allá de MORPH, capas 3D en las páginas de FX
  que hoy son una sola curva (DLY) y en DRUM por sonido, y microanimaciones de respuesta al tocar cada encoder.

## v2.13.0 — CHORUS con techo de 6 Hz y su gráfica, EDIT y LFO unificados, y el fondo a sangre

- **El RATE del CHORUS no puede pasar de 6.00 Hz, por ningún camino.** El bus leía `LFO_INC[G_CRATE]`, la tabla del
  LFO de pista, que llega a 40 Hz: la página, el encoder, un CC, un preset viejo o un proyecto restaurado podían
  entregarle cualquier velocidad hasta 40 Hz. Ahora el chorus tiene **su propio par de tablas** (`CH_HZ_X100` y
  `CH_INC`, 0.05 … 6.00 Hz, exponenciales para que el extremo bajo siga siendo musical) y `chorus_inc()` **recorta el
  byte** en vez de dar la vuelta a la tabla, así que un valor corrupto tampoco lo acelera: el bloque de audio mide
  **6.000 Hz** en RATE 127 en el host, y 6.000 Hz también con un byte fuera de rango. La página imprime lo que la
  tabla tiene (`.05 Hz` … `6.00 Hz`, `F_CHHZ`); el Web Studio muestra la misma ley (`F.CHOHZ`).
- **La página CHORUS dibuja su bus** (antes `GR_NONE`): tres derivaciones de una línea de retardo, una tercera de
  ciclo de distancia, con el barrido tan ancho como DEPTH, RATE fijando la velocidad del ciclo, STEREO separando o
  cerrando el par izquierda/derecha y TYPE cambiando la forma (ensemble, las muescas del phaser, el peine del
  flanger). Dos copias más oscuras detrás dan la profundidad del resto del instrumento; nada es aleatorio: son los
  valores que corre el DSP.
- **EDIT > TILT lleva DETUNE**: la pantalla exclusiva de DETUNE (VOICE 3) desaparece y el reparto del unísono se
  edita junto al TILT. La gráfica dibuja los dos: TILT inclina la curva de transferencia, DETUNE la ensancha (dos
  copias desplazadas a izquierda y derecha, tantos píxeles como separa a las voces).
- **LFO CURVE lleva SLEW e INVERT**: la página LFO SHAPE desaparece. La onda dibujada pasa por el mismo coeficiente
  de suavizado que aplica `voice.c` (32767 / (1 + sl² / 8)) y por la misma resta de INVERT, así que SLEW redondea los
  escalones y INVERT da la vuelta la onda en pantalla, con el punto de nivel y el cabezal sobre ese valor.
- **El fondo y el degradé van a sangre**: `graph_ground_ramp` cubre **0 … 240 px** y llega a la última fila del
  cuerpo (antes 7 … 233 y dos filas dentro), que es la franja que se leía como fondo asomando por los bordes laterales
  y por abajo.
- **Un nombre de elección ya no se corta**: el formateador de `F_ENUM` guardaba 6 bytes y dejaba CHORUS en «CHORU» y
  SPRING en «SPRIN»; ahora guarda el nombre entero (8 caracteres), la tarjeta baja a la tipografía pequeña cuando no
  entra el avance y, si aun así no entra, centra el texto en la tarjeta en vez de cortarlo contra el borde.
- **Pruebas**: nueva `tests/chorus_rate_test.c` (tabla, recorte en cada byte, la velocidad real del DSP en RATE 127 y
  con un byte corrupto, el texto de la página, las páginas unificadas y sus mandos); `ui_test` comprueba que DETUNE y
  TILT mueven la gráfica de EDIT y que CURVE mueve la del LFO; los 316 goldens de audio se regeneraron (el chorus
  cambia de tabla: 254 presets que lo envían suenan distinto, 62 sin envío quedan bit a bit), y también los 61 hashes
  de `six_live_golden.txt`. Lint, alineación, píxeles y las puertas `--regions/--idle/--bands/--headers` pasan.
- **Lo que NO se hizo**: el rediseño de las 203 pantallas con una capa 3D nueva en cada una, y las animaciones de
  partículas por control. No hay medición física en la FM-1 en esta entrada: todo es host y build AC791N.
- Build AC791N con toolchain y SDK: imagen **578 440 B** de 583 612 (5 172 libres), XIP 573 660, RAM 75 616
  (22 688 libres). Clase de la medición: **[AC791N]** build, **[HOST]** pruebas.

## v2.12.0 — desbloqueo de la publicación: el conjunto de release ya no se compara contra otro commit

- **`make_release --check` fallaba en CI sobre un release correcto.** El flujo construye el paquete en el commit
  de fuente, commitea `release/` encima y CI vuelve a construir el árbol **en el tag**: el registro reconstruido
  nombra otro commit (y sus bytes cambian en los campos que lo nombran), así que la comprobación incondicional
  fallaba con dos problemas. Ahora los bytes se comparan **solo cuando `build/` tiene un registro del mismo commit
  que el release**; reconstruir en el commit de fuente del release se sigue exigiendo igual. Es la condición que
  apartaba la atestación de cada release desde v2.10.0.
- **Las dependencias que rasterizan la UI están fijadas** en `tools/requirements.txt` (Pillow 13.0.0,
  fontTools 4.69.1, numpy 2.5.5, cryptography 50.0.2) y los cinco workflows instalan ese archivo. La puerta de
  píxeles hashea cada cuadro dibujado: una versión distinta de Pillow/fontTools rasteriza la misma fuente en
  bitmaps distintos y la base falla en el runner aunque pase aquí. Fijarlas hace que CI y el árbol generen lo
  mismo.
- Sin cambios de firmware, audio, memoria ni pantallas: versión, empaquetado y cadena de publicación.

## v2.11.1 — el filtro VOWEL responde a CUT y RES, y sus formantes tienen cuerpo

- **En EDIT > FILTER 5/9 con TYPE VOWEL, la gráfica no seguía a CUT ni a RES.** La curva dibujaba tres formantes
  fijos (250/520/780) y solo añadía el pico genérico de resonancia: mover CUT no movía nada visible. El DSP de
  ANALOG en VOWEL es un SVF cuyo corte y resonancia son el timbre, así que la curva ahora **desliza el racimo de
  formantes con CUT** (base 140…370 unidades, F2 ≈ 1,9× y F3 ≈ 2,6×, siempre dentro del barrido) y **RES sube y
  afina los tres picos**. El dibujo usa los mismos números que la respuesta, así que no pueden separarse.
- **Los formantes ahora son cuerpos, no una línea:** detrás de la curva hay tres columnas con halo y núcleo
  brillante (el color sale de la rampa `heat_y` de la página), con una base marcada. Se suman a las cuatro capas
  de profundidad que la página ya tenía, sin tocar el tamaño ni el presupuesto de dibujo.
- Sin cambios de DSP, de voces, de memoria ni de audio: es dibujo de la página, y los goldens de audio no se mueven.

## v2.11.0 — el banner dice lo que el firmware tiene, y el ecosistema vuelve a una sola versión

- **El banner de portada tenía los números viejos**: decía «285 PRESETS» y «19 PALETTES» cuando el firmware
  lleva **296 presets de fábrica** y **22 paletas**. Se corrigió en `tools/gen_banner.py` y se regeneró
  `assets/branding/quantum_banner.png` desde el código y las capturas reales (sin imágenes generadas).
- **El índice de evidencia** (`docs/EVIDENCE.md`) vuelve a coincidir con la matriz de cierre.
- **Las tablas mock del Web Studio** ya incluyen los seis presets que faltaban (WTABLE 26, ADDTV 12), y
  `node web/test_web.mjs` pasa con 0 diferencias contra el firmware.
- Capturas reales y base de píxeles regeneradas para v2.11.0; paquete, sitio, emulador, instalador y
  `SHA256SUMS` sincronizados con el mismo commit.

## v2.10.0 — FASE 5/5: cierre, los números públicos al día y dos pruebas que miraban un formato que ya no existe

- **Las pruebas de las tablas compactas vuelven a probar lo que el firmware hace.** `sine_table_test` y
  `fm6_exp2_test` decodificaban las tablas como diferencias de 8 y 16 bits, pero desde la compactación a tres bits
  (`SINE_D2` 384 B, `FM6_EXP2_D2` 384 B) el array se lee empaquetado: las dos pruebas fallaban desde entonces y con
  ellas la suite entera. Ahora decodifican con **el mismo lazo que `sine_init` / `fm6_exp2_init`** y vuelven a
  probar los 1 025 puntos contra el generador, bit a bit: 6 y 7 comprobaciones en verde, y el ahorro real medido
  (2 050 → 384 B y 4 100 → 384 B de XIP, 5 382 B entre las dos). No se tocó el DSP ni ningún golden.
- **El recuento público deja de mentir.** ABOUT decía «10 Engines. 290 Presets.» y el README, BUILDING y
  `fmhub.json` lo repetían: las tablas tienen **296 presets de fábrica** (298 entradas menos los dos kits DRUM
  legacy que nunca se listan). Se corrigió en la pantalla, el README, BUILDING.md y el JSON del Firmware Hub, y la
  fuente que se cita es `preset_audit_test` (que lee las tablas del motor), no un test que cuenta con una expresión
  regular y da 295.
- **El Web Studio ya conoce los seis presets nuevos.** Las tablas mock del editor (`web/editor.html` y su copia
  del sitio) iban cinco sonidos por detrás del firmware (WTABLE 26 y ADDTV 12): el test `editor: mock tables ==
  firmware` fallaba. Se añadieron con sus ocho parámetros, sus cuatro de envolvente, su PAT e índices reales.
- **El manual documenta HOLD.** La perilla 4 de SEQ > TIMING (la duración real grabada, GATE o 1/16 … 15/16) estaba
  en el firmware y en el CHANGELOG de la fase 4, pero no en las tablas ni en el texto de `docs/MANUAL.md` y
  `docs/MANUAL.es.md`.
- **La puerta de píxeles vuelve a describir el árbol.** `tests/ui_pixels.txt` se había quedado en v2.5.1: desde
  v2.5.2 la cadena de versión (splash, ABOUT, tarjetas del hub) hacía fallar 89 cuadros en todas las paletas. Se
  regeneró la base con la versión nueva y el recuento corregido, y solo esos cuadros cambian.
- **Capturas reales regeneradas** desde el código de dibujo (`tools/generate_screenshots.py`), con la versión y los
  números que el firmware muestra.
- **Medidas finales `[AC791N]`**: RAM `.data+.bss` **75 600 B** (22 704 libres), POOL 303 328 B (24 352 de sobra),
  LOWBUF 28 488 B, RAMTEXT 20 596 B, NOINIT 15 572 B (124 libres), XIP **576 552 B** (7 060 libres). Sin cambios de
  DSP en esta fase: los goldens de audio no se movieron.
- **Lo que sigue abierto, medido y no maquillado**: `text_spacing_test` da **0,258 px** en el par «Gl» de la fuente S
  contra un límite de 0,25 (documentado desde la fase 2, se reproduce igual sin estos cambios); `cloud_hot_test`
  mide en FREEZE con RATE 127 una caída de **6,1 dB** donde su criterio pide ≤ 6,0 (sin clamp, sin click ni
  desborde: es un umbral de 0,1 dB en el extremo). Ninguno de los dos se "arregló" bajando la exigencia.

## v2.5.4 — FASE 4/5: la duración real cabe en cuatro bits, y la auditoría de expresión, motores y presets

- **La duración grabada deja de costar un byte por paso.** El valor (1..15 dieciseisavos del paso, 0 = el GATE)
  ahora vive en **cuatro bits libres de `flags`** (bits 5, 6, 7 y 2), con `step_dur()` / `step_set_dur()`: el paso
  baja de 18 a **17 B**, **384 B de RAM** menos en seis pistas (**448 B** en total con el resto del cambio), y
  viaja dentro del paso: un movimiento de patrón, un kit, un proyecto o una copia lo llevan sin una segunda
  estructura que mantener en sincronía. Se descartó la tabla dispersa de excepciones: una interpretación con más
  excepciones que entradas perdería duraciones reales, y aquí las cuatro bits son exactas siempre.
- **Se puede ver y editar.** SEQ > TIMING gana **HOLD** en la perilla 4: el valor grabado del paso (0 = GATE,
  1..15/16), lo que la grabación en vivo escribe al note-off y lo que la reproducción lee. No es decorativa:
  `timing_edit` la escribe y el render de la página la muestra.
- **El formato del proyecto no cambia.** `D` `U` sigue llevando un byte sólo donde la duración no es el GATE (0),
  así que los proyectos anteriores cargan igual y los nuevos no gastan un byte por paso.
- **Auditoría de MIDI y expresividad, sin duplicar nada.** CC1/CC2/CC11/aftertouch ya alimentan la matriz como
  fuentes (`mod.c`), CC2 tiene su propio byte para convivir con CC11, CC5 ya está en el mapa estándar
  (`{5, P_GLIDE}`) y el **pitch bend ya está suavizado** (~6 ms con aterrizaje exacto, `voice.c`), con RPN de
  rango. Las fuentes de CC se leen una vez por bloque (2,9 ms): el salto máximo es 1/127 por bloque, y CC5 no es
  una señal sino un tiempo por nota. No se añadió otra matriz ni otro LFO.
- **Auditoría de los diez motores.** Los 8 slots de EDIT están usados en todos (no hay slots libres que "aprovechar"
  sin retirar un control), CHARACTER tiene 2 o 3 slots y WAVETABLE/ADDITIVE ya integran PHASE, DRAW y RULE de la
  fase 3. ANALOG ya expone KTR+ (seguimiento de filtro) y FORMANT su seguimiento fijo; no se agregaron controles
  decorativos ni se cambió ningún DSP.
- **Presets medidos, no tocados a ciegas.** `preset_audit_test`: 298 presets, **0 silenciosos, 0 pasados de nivel,
  0 duplicados exactos, 0 nombres repetidos, 0 fuera de rango**; 5 con DC entre 2 y 3,6 % quedan reportados (el
  test los informa, no los falla). No se agregaron kits DRUM-X ni se cambiaron índices ni categorías.
- **Coste `[AC791N]`**: RAM `.data+.bss` **76 048 → 75 600 B** (22 704 libres); LOWBUF **29 256 → 28 488 B**
  (el par de imágenes de deshacer del proyecto baja 384 B cada una); pool con 24 352 B de sobra; imagen
  576 172 → **576 552 B** (+380: el acceso a los bits y la columna HOLD); XIP 571 392 → 571 772 B.
- **Lo existente sigue igual**: 316 goldens de `regress` **0 cambiados**, `seq_dur_test` (grabación de un cuarto de
  paso, acorde con su nota más larga, nota que cruza con su cola real, proyecto de ida y vuelta), `six_track_live`
  61/61, `ui_test`, `project_test`, `editor_test`, `seq_tools_test`, 203 pantallas × 22 paletas con **0 hallazgos**
  de lint y **0** medidas de alineación fuera de 1 px.

## v2.5.3 — FASE 3/5: PHASE en WAVETABLE, DRAW y RULE en ADDITIVE

- **Tres transformaciones de fase, originales y baratas.** WAVETABLE gana **PHASE** (una perilla): SINE es el
  warp que el motor ya tenía, bit a bit; **KNEE** inclina el punto de lectura de forma asimétrica (seno + medio
  seno del doble), **HOLD** lo retiene en 32 pasos del ciclo y **X2** lee dos ciclos y los mezcla. WARP sigue
  siendo la profundidad y sigue siendo destino de la matriz y del LFO, así que las tres responden a modulación.
  Con WARP en 0 el motor renderiza exactamente igual que antes (el test lo compara muestra a muestra).
- **Sin aliasing por construcción.** Los tres modos leen la tabla de 16 armónicos (en vez de la de 64) y se
  desvanecen entre ~459 y ~689 Hz: 32 muestras por ciclo (HOLD) y 32 armónicos (X2) caben bajo Nyquist. Medido
  en 330 Hz: HOLD, KNEE y X2 sólo tienen armónicos.
- **ADDITIVE > DRAW**: los ocho parciales tienen su nivel propio (H1..H8, dos páginas de cuatro) en los bytes
  `P_LN0..7` que DRUM ya guardaba; 127 es el perfil intacto y el render por defecto es bit a bit el mismo.
- **CHARACTER 2 = RULE**: un perfil generado por dos generaciones de una regla celular original de ocho celdas
  (familia Rule 30/90, sin copiar tabla ni implementación), calculado **por bloque** con semilla de la parte y
  SPECTR, sin flash ni RAM. 127 lo apaga; el resto lo mezcla con la carretera de perfiles y la normalización
  absorbe la escala (sin divisiones por parcial).
- **Dos presets de fábrica por motor**: KNEE REED, HOLD GLASS, OCTAVE X2; RULE METAL, ORGAN DRAW.
- **Coste medido `[AC791N]`**: imagen **574 752 → 576 172 B** (+1 420), margen de ranura **8 860 → 7 440 B**;
  XIP 569 972 → 571 392 B (código +816, constantes +604); RAM `.data+.bss` **76 048 B igual** (22 256 libres);
  POOL, LOWBUF y código RAM sin cambios. Presupuesto estático del bloque **+5 %** (límite +10 %).
  `[HOST x86-64]` el render de WAVETABLE con el modo activo cuesta +5 % (HOLD), +20 % (KNEE) y +40 % (X2) por
  muestra [medido con ruido de esta VM]; ADDITIVE calcula DRAW/RULE por bloque y el ruido del host no resuelve
  su diferencia.
- **Lo existente, intacto**: 316 goldens de `regress` con **0 cambiados** (311 previos + 5 presets nuevos),
  `six_track_live` 61/61, `text_ref_test` 6 732 cadenas 0 píxeles, 22 paletas, `mod_test`, `phase2_test`,
  203 pantallas × 22 paletas con **0 hallazgos** de lint y **0** medidas de alineación fuera de 1 px.
- **Auditoría de expresividad**: CC2 (Breath) ya entra como fuente `EXPRESSION` de la matriz (toma el menor de
  EXPR y breath) y CC5 ya está mapeado a `P_GLIDE` (tiempo de portamento) en el mapa CC estándar; RAND por
  nota, M1..M4 y la matriz de 8 slots ya existen. No se duplicó ninguna fuente ni se añadió otra matriz.

## v2.5.2 — FASE 2/5: 4 168 B de flash XIP y 8 860 B libres en la ranura

- **Medido con el AC791N real**, no con documentación: toolchain de JieLi (SHA-256 verificado) y SDK
  AC79NN; `build/felucca.map` de esta ronda. Imagen **578 920 → 574 752 B**, margen de la ranura
  **4 692 → 8 860 B**; constantes XIP **124 812 → 120 340 B** y código +304 B (decodificadores).
- **Cuatro recursos, sin pérdida y con los mismos enteros.** `FM6_EXP2_D2` 2 046 → 384 B (su primera
  diferencia en 3 bits), los registros de glifo de S/M/L 3 912 → 2 608 B (un `uint32` por glifo),
  `WT_COEF` 2 048 → 1 184 B (mapa de ceros + 280 valores no nulos, expandido a `.bss` antes del primer
  bloque) y `SINE_D2` 1 023 → 384 B (3 bits). Cada tabla se reconstruyó valor por valor contra su
  fórmula antes de compilar.
- **Sin cambios de sonido ni de píxeles.** 311 goldens de `regress` sin cambios, 61/61 s de
  `six_track_live` idénticos, `text_ref_test` 6 732 cadenas × fuentes × paletas con 0 píxeles
  distintos, 22 paletas en `theme_test`, y el emulador WebAssembly con paridad **bit a bit** contra el
  build nativo. La única falla de la suite (`text spacing`, 0,258 px en un par de S) se reproduce igual
  con el generador y el test de HEAD: es deriva del rasterizador de fuentes de este entorno.
- **Pisos intactos.** POOL 24 288 B de sobra, LOWBUF 29 256 B, código RAM 3 940 B; RAM `.data+.bss`
  76 048 B (22 256 B libres, los 2 048 B de `WT_COEF`). Auditoría y descartes razonados en
  `docs/FASE2_XIP_RECURSOS_2026-11-25.md`.

### FASE 2: 15 966 B del pool, la consola FX y el skin

- **Una línea de reverb para todos los modelos.** CLOUD, SHIMMER y ROOM/SPRING/RESO leen buffers distintos y
  corren de uno en uno: `cloud_buf` (32 768 B) es ahora una unión con el grupo que comparte ROOM (combs 9 874 +
  allpasses 1 996 + SHIMMER 4 096). Medido `[HOST x86-64]`: **48 734 → 32 768 B**, **15 966 B** devueltos; el
  `.bss` del enlace de `reverb_test` baja **15 968 B** (7 350 544 → 7 334 576). `rev_clear()` limpia la unión
  entera al cambiar de modelo, que es cuando el motor ya fundía y limpiaba.
- **Sin tocar el sonido.** `reverb_test` (los cinco modelos, cambio con la cola sonando, FREEZE, `rev_clear`)
  pasa; los **61 de 61 s** de `six_live_golden.txt` son idénticos; `dly_echo`, `fx_meter` y `audio` pasan.
- **FX > BUSES**: los tres porcentajes convierten 0..127 a % (imprimían el valor crudo: 90 leía «90 %» con la
  tarjeta diciendo 71 %), la página abre en BUSES para que las perillas 2..4 muevan MIX/SIZE/DEPTH, la firma del
  panel incluye `song.g` (girar una perilla repinta), la cabecera pasa a 15 filas con el icono centrado por
  tinta, el delay se anima con el retorno real del bus y un cabezal recorre su anillo.
- **FX > CHORUS**: una sola velocidad progresiva en todo el recorrido de RATE (antes 26:1), STEREO 0 vuelve a ser
  una línea, suelo de cinco bandas, líneas de cuarto y leyenda L/R en píldoras sobre franja propia.
- **Skin sin línea fantasma**: cualquier cambio de paleta o estilo invalida las firmas de cabecera, pie y grafo,
  fuerza el frame y olvida la caché del panel (`ui_draw`), no sólo `palette_set()`.
- **Píxeles**: `tests/ui_pixels.txt` regenerado con el render de esta ronda (3 241 frames; la base anterior ya
  estaba desfasada respecto a HEAD). Detalle y clases de medida en `docs/FASE2_RAM_FX_2026-11-25.md`.

## FASE 1/5: las arenas de los motores devuelven 6 630 B de RAM

- **Unión etiquetada por motor, en dos niveles.** Estado por pista (FM6 `fm6_note[6][4]` ∪ kit DRUM
  `drum_kit[6][8]`) y por ranura del pool (WHEEL ∪ ADDITIVE ∪ NOISE). Una pista corre un motor a la vez y una
  ranura sostiene una voz de un motor: los bytes no tienen por qué sumarse. Medido `[HOST x86-64]`: **15 672 →
  9 042 B**, **6 630 B** devueltos; el `.bss` del objeto completo baja **6 752 B** (297 264 → 290 512).
- **Sin tocar el sonido.** 311 goldens de `tests/regress` **0 cambiados** y los 61 s de `six_live_golden.txt`
  idénticos. Ni una voz, motor, pista, preset ni píxel menos; ningún buffer movido a RAMTEXT.
- **Seguro en los cambios de motor.** La fila de la pista se limpia en el mismo punto en que `engine_block` ya
  terminaba las voces del motor viejo (antes de cambiarlo), y `voice_start` etiqueta y limpia la ranura sólo
  cuando otro motor la toma. `tests/engine_arena_test.c` (nuevo) lo prueba con notas sostenidas, seis pistas a
  la vez, acordes, release, unísono y voice stealing.
- **Mapa de target pendiente.** Este entorno no tiene `JIELI_TOOLCHAIN`/`AC79_SDK`: no hay `build/felucca.map`
  de esta ronda, así que las cifras de `.data+.bss`/POOL/LOWBUF/RAMTEXT/NOINIT del AC791N **no se midieron y
  no se subió ningún piso**. La aritmética está en `docs/FASE1_RAM_ARENAS_2026-11-25.md`.

## v2.5.1 — La ronda de estabilidad: la versión que sí puede publicarse

`v2.5.0` ya existía como etiqueta desde el 11 de noviembre, apuntando a un commit de la fase 2: por eso el
release no se movía aunque el paquete, el sitio y el manifiesto dijeran 2.5.0. Esta es la primera versión
publicable después de esa etiqueta, y trae todo lo hecho desde entonces:

- **Grabación con largo real por paso**: el largo de cada paso viaja en el propio registro (bit `0x40` del byte
  `x`), sin bloque extra ni segunda pasada.
- **Cuatro voicings nuevos** (DROP2, DROP3, QUART, SPREAD) sobre los ocho que ya había.
- **Memoria**: el par de deshacer salió de LOWBUF (1 120 → 8 032 B libres) y 4 520 B más de RAM volvieron al
  mover estado de la vuelta principal fuera de la ventana del render (RAM 13 236 → 17 756 libres).
- **La consola FX**: el bloque DELAY se mueve (anillo que viaja por el tren de ecos), su icono ya no queda
  alto, sus porcentajes imprimen MIX/SIZE/DEPTH —los valores que los knobs de esa página mueven— y el CHORUS
  va a media velocidad con trazos de 2 px y horizonte.
- **Cambio de skin sin residuos**: `palette_set()` llama a `gfx_forget()`, así que la caché de filas del panel
  no puede seguir describiendo los píxeles de la paleta anterior.
- **Auditor de strings** (`docs/STR_PACK.md`) y la matriz de validación al día (§40-§43).

## v2.5.0 — El cierre: el sitio, el banner y la documentación dicen lo que el firmware hace

Ningún camino de sonido se movió. Lo que cambia es lo que el proyecto cuenta de sí mismo, y que ahora lo cuenta
con números que se leen del árbol:

- **Banner nuevo** (`assets/branding/quantum_banner.png`, generado por `tools/make_banner.py`): fondos negros de
  verdad, cian, violeta y turquesa, el logotipo con degradado y **tres capturas auténticas del firmware** —
  HOME, el algoritmo FM6 y el rack de FX — en su propio bisel con reflejo. La tarjeta social `og.png` (1200 × 630)
  y el recorte vertical para móvil salen del mismo generador, así que no pueden contradecirse.
- **Los números dejan de envejecer**: el banner y el README dicen 290 presets (los cuenta
  `tests/preset_slots_test.py`), 22 paletas (`build/gen/ui_palettes.h`), 10 motores (`core.h`), 311 goldens
  (`tests/regress`) y 4 163 comprobaciones host. Lo que antes decía 285 presets, 19 paletas y 303 goldens estaba
  simplemente viejo.
- **El portal**: una sola imagen Open Graph (antes había dos `og:image` y la de Twitter era el marco de 240 × 240,
  que no sirve como tarjeta), `og:image:width/height`, texto alternativo y la tarjeta nueva.
- **Firmware Hub**: `fmhub.json` decía 291 presets y el color naranja del linaje; ahora dice 290 y el cian de la
  identidad.
- **README**: FM6 ya no es «ocho algoritmos» sino 32 rutings; la pantalla, 22 paletas; la verificación, lo que la
  suite mide de verdad.

## v2.3.16 — Fase 3/3: la ronda de estabilidad, y el último paso rojo en verde

El firmware no cambia: esta ronda mide y documenta, y lo que corrige son dos presupuestos de pruebas que estaban
mintiendo.

- **Estrés con sanitizadores**: `tests/stress_run.sh 5` — proyecto, persistencia, robustez y MIDI, cinco corridas
de cada uno bajo ASan/UBSan, más dos pasadas completas de los goldens: 0 fallos, 0 fugas, 0 UB.
- **Sesión larga**: `audio_stress` ya no se corta a los 43 s; una sola corrida cubre **600 s de audio** con seis
motores, seis pistas, todas las buses, MIDI y cambios de preset bajo las notas: peak 0.300/0.300 sin una trama
sobre escala completa, DC 0, ningún salto de muestra sobre 0.5, ninguna muestra no finita y un **p99 de 237 µs**
de los 725 µs que tiene el dispositivo por bloque.
- **El paso rojo que quedaba**, `tests/target_budget.py`, tenía dos causas y las dos eran del presupuesto, no del
código: `events_block` caía 27 % por el anidamiento con el que el compilador cuenta las instrucciones (1 783 →
1 797 instrucciones, el mismo trabajo), y `fm6_render` estaba presupuestado en `daf5e39`, antes de que `f5e0ad7`
le añadiera los dos pases condicionales de CHARACTER. Re-base revisado, con el porqué escrito en el archivo; las
otras diez líneas no se tocaron porque estaban dentro de su tolerancia. El paso sale 0.
- **Visual y audio sin regresiones**: `ui_render` sale 0 y la puerta de píxeles da los **3 241 cuadros idénticos**
a la baseline de la fase 2; `six_live` 61/61 s de audio, `click_test`, `slicer_test`, `morph_six` y `perform_test`
sin un click.
- **Instalador y paquete**: `install_test.py`, las pruebas web y de backup, `release_gate_test`,
`make_release --check` y `coherence_check` en verde; paquete 610 933 B, sha256 `25a55a92…`.

## v2.3.16 — Renovación visual: negros más hondos, luminosos más ricos, y el lint de UI en cero

- **Las dos zonas, en los tokens.** El ajuste no se hizo pantalla por pantalla: se hizo una vez, en
  `palette_set()` (`gfx.c`), que es de donde salen `T_BG`, `T_SURF`, `T_THEME`, `T_ACCENT` y todo lo derivado de
  ellos (rampas, degradados, placas, tramas). Las 22 paletas y las 203 pantallas lo heredan sin que ninguna se
  quede atrás. **Zonas oscuras**: en una paleta oscura el fondo baja un 16 % y la superficie un 5 %, así que el
  negro y el azul profundo quedan definidos y el escalón entre fondo, placa y pieza **se agranda** en vez de
  cerrarse. **Zonas claras**: el tema y el acento se alejan un 18 % de su propia luma, sin cambiar de tono: más
  cian, más azul, más violeta, más turquesa, y los degradados construidos sobre ellos (el calor de los gráficos,
  los medidores, los anillos) llegan más lejos. Nada se re-tiñe y ningún color entra: sólo se mueven los tres
  números, y despacio.
- **GREY, MONO y las claras quedan como estaban.** GREY conserva cada tinta sobre la línea de grises (R = B,
  G = 2 R) porque la comprobación recorre la pantalla entera (`ui_test.c`); MONO se queda en negro y blanco
  puros; PAPER y las demás claras no se oscurecen — conservan su papel.
- **El lint de UI, en cero.** `ui_render` salía 1 con **4 267** hallazgos desde antes de la fase 1 de esta
  entrega (483 «FM6 part through a box» en los charts de algoritmo, 113 «spills out of its cell» en DX IMAGE, y el
  resto repartido entre los mismos dos dibujos). No eran cosméticos:
  * **Charts de FM6.** La ruta de un operador arrancaba en el borde de su caja, o sea **dentro de la sombra de 2 px
    que la caja proyecta**: el cable salía por debajo de la sombra, no por debajo de la caja. Ahora arranca dos
    píxeles más abajo, el codo se dibuja en la única fila libre de la banda entre dos filas (la de arriba proyecta
    su sombra, la de abajo empieza en su placa) y el punto de bifurcación/fusión va una fila más abajo que el codo,
    donde su fila superior no toca esa sombra. La realimentación sale por el lado libre: el lado se **elige**
    probando el rectángulo que necesita contra cada caja, así que un operador con vecino a la derecha la lleva a la
    izquierda en vez de dibujarla encima.
  * **DX IMAGE.** Las etiquetas de dos letras (BD SD CP CH OH TM RS CB) se dibujaban un píxel **por encima** de su
    placa: se veían colgando del borde. Ahora entran en su celda.
  * **El mensaje del lint.** Cuando un cable pasaba cerca de una caja, el informe imprimía dos veces el mismo
    píxel; ahora imprime el rectángulo de la caja, que es lo que hace falta para arreglarlo.
- **Resultado**: `ui_render` sale **0**; sólo quedan las cuatro líneas del auto-test (las que comprueban que el
  lint *puede* fallar). 3 241 cuadros de UI regenerados en la baseline, 0 desvíos de 1 px en 3 967 423 medidas,
  0 tintas sobre su propio color, 0 píxeles fuera de gris/neutro en GREY y MONO.
- **Sin cambios de comportamiento**: ni un parámetro, ni un atajo, ni una animación tocada. Esta versión cambia
  cómo se ve y arregla lo que estaba mal dibujado.

## v2.3.15 — LFO en nueve pantallas, DEST con profundidad, y el knob 2 de TUNE que ya no escribe el 3

- **MOD MAP, fuera.** Era la página MOD leída de otra manera (solo los slots asignados, con un chip que contaba las
  rutas que comparten destino) y no tenía ni un control propio: una vista de la página de al lado gastando una de
  las diez pantallas de la familia LFO. Se eliminó la entrada de `PAGES[]`, su enumeración y todo su código de
  dibujo. El contador de la familia pasa de `x/10` a `x/9` en todas sus pantallas (LFO, LFO DEST, LFO CURVE, LFO
  SHAPE, MOD, MSEQ, MSEQ 2, MACROS, SCENES): el índice lo calcula `params.c` desde `PAGES[]`, así que no hay ningún
  número escrito a mano que actualizar y `tests/ui_render` recorre las nueve sin huecos.
- **LFO DEST / ENV DEST, rediseñadas.** Eran cuatro columnas bipolares sin nombre, sin valor y sin escala. Ahora
  son dos bandas: (1) **la fuente en profundidad** — el ciclo del LFO, o el ADSR del track, dibujado tres veces con
  el motor de profundidad que ya usa la página ENV (`qz_curve`: la de delante a 2 px y encendida, las de atrás
  más chicas, levantadas y más oscuras), con la aguja del momento, el punto del nivel actual y, en el envelope, una
  regla encendida con el nivel que tienen las voces; (2) **una placa por destino** con su nombre, un raíl bipolar
  con el cero y los cuartos, el alcance que permite el knob (barra tenue), la parte de ese alcance que la fuente
  está usando **ahora** (barra del acento hacia un lado, tinta media hacia el otro, con pip en la punta) y el valor
  con el formato de la tarjeta. `LOOP` de ENV DEST no es una profundidad: dibuja su chip y las envolventes que
  repite, sin raíl, para que un modo no se lea como una ruta en cero. Todo sale de `lfo_ph` / `lfo_val` / las
  voces, nada de un temporizador.
- **El S&H de LFO DEST no es una raya.** Un ciclo de sample-and-hold es un valor sostenido: dibujar uno solo daba
  una línea plana que parecía rota. La banda muestra ahora los ocho ciclos que forman la escalera (el mismo hash
  que la página LFO usa), así que se ve el escalón y se mueve cuando la fase cruza un ciclo.
- **SCL TUNE: la escritura cruzada, cerrada.** `tune_ui_sync()` (`tune.c`) releía los cents de la nota nueva en
  `tune_ui_ct_l` pero seguía comparando con el `ct` local de la nota **anterior**; al diferir, llamaba a
  `tune_set(nota_nueva, cents_viejos)` y el knob NOTE reescribía en silencio el parámetro del knob CENTS. Ahora el
  local acompaña a la selección, la comparación ve "sin edición" y la tabla no se toca: cada knob modifica solo el
  suyo. `tests/tune_test` cubre el caso (mover la nota no cambia ningún cent).
- **SCL TUNE: la mano se ve y se mueve.** Las notas sostenidas llevan una regla bajo su propia letra (se leen
  aunque el temperamento esté en 0 cents), un pip recorre su radio hacia el borde y se apaga al llegar, y el
  desplazamiento de la nota se sigue leyendo en su radio. La animación es la fase de `ui.frame` (cuatro frames por
  paso, ~15 fps) con el índice de la nota como desfase: doce radios de geometría, nada por muestra, y la página
  queda quieta cuando no hay teclas. `graph_signature()` no incluía ni el temperamento ni las teclas sostenidas —
  la página conservaba el dibujo con que nació —, así que ahora los cuatro números de la tabla, el `dirty` y las
  notas sostenidas entran en el hash: un knob repinta en el frame siguiente.
- **El anillo que el comentario prometía.** El círculo decía "cada nota, un radio desde un anillo común" y el
  anillo no existía: a 0 cents cada radio es un punto y la rueda se leía como polvo. Un polígono de doce segmentos
  en `T_LINE` es ese anillo, y una desviación ya tiene de dónde salir.
- **Medido en host, no en la unidad.** `ui_render`: 203 pantallas x 22 paletas + el barrido de páginas/valores,
  0 desviaciones de 1 px en 3 967 423 mediciones de alineación, 0 tintas sobre su propio color, 0 píxeles fuera de
  gris/neutro en GREY/MONO. El estado `LFO DEST` del barrido pone el LFO en marcha (`lfo_ph`, `lfo_val`,
  `lfo_fade`) para que el frame pruebe que la aguja, el punto y las barras vivas se dibujan desde el estado.
  Clase de cada número: `[HOST]`; sin unidad FM-1, nada aquí es una medición de hardware.

## v2.3.14 — FM6 devuelve sus voces, y sus tests dejan de medir el panel

- **El defecto que quedaba abierto, cerrado.** Una nota soltada no volvía a quedar libre: la etapa 4 del envelope
  (el release llegó a L4) seguía devolviendo su nivel, así que el gain del operador quedaba en L4 y
  `fm6_note_done()` —que exige `gain_out < FM6_DONE` en cada portadora— no la daba por terminada nunca. `regress` lo
  veía como HEALTH FAIL en `FM6/00_SILT_KEYS` (DC 19, pico 582 a los 12 s) y `FM6/31_FERROUS_PAD` (DC −172, pico
  2288); con seis voces, dos presets que no vuelven son dos voces menos para el resto de la canción. Ahora la cola
  del patch se respeta tal cual y la voz tiene un presupuesto: `rel_t` cuenta las muestras desde que se suelta la
  tecla y a los 5 s (`FM6_REL_MAX`) la voz se desvanece en 60 ms (`FM6_REL_FADE`) y vuelve al motor. Las dos voces
  quedan libres a los 5.06 s, con DC 0 y cola 0.
- **Lo que se probó y se descartó, anotado.** Hacer que la etapa 4 devolviera silencio arreglaba los dos HEALTH FAIL
  pero rompía `tests/fm4_test`: las conversiones de FM4 se comparan contra el motor retirado a 0.05/0.3/1.0 s y sus
  colas viven en L4 — el centroide pasaba de 18/18 a 7/18 (peor caso 3.78 octavas). Un suelo en la tasa de release
  (~4 s) cambiaba 28 renders y tampoco hacía falta con el presupuesto de tiempo. Ninguno de los dos está en el
  código; los dos están explicados en `docs/FM6_VOICE_RELEASE.md`.
- **`tests/fm6_test`: de 5 fallos a 0.** Cuatro no eran del motor: `setup()` dejaba los knobs de envelope del track
  en los de SILT KEYS y `eng_fm6.c` los aplica al patch (ATK/DEC/REL restan de las tasas de los operadores y SUSTAIN
  **reescribe** L3 de todos: `50 + SUS*49/126`). Con DEC 74 la R2 50 del patch de prueba quedaba en 1 (~40 s de
  decay) y con SUS 116 su L3 0 pasaba a 95. El fixture neutraliza los tres knobs de tasa y, en el caso percusivo, el
  de sustain. Ninguna aserción se tocó.
- **29 renders golden de FM6 rebaselinados**: son los presets cuya cola ahora termina. `tests/fm4_test` sigue en
  18/18 y 18/18, y ningún otro motor cambió un render (311 comparados).
- **`tools/budget_report.py` compila otra vez**: su sonda incluía `core.h`, que llama a `pc_arm()` (ui.c) desde un
  helper inline; ahora la sonda define el símbolo en vez de no enlazar, y el informe de RAM vuelve a salir.

Detalle, evidencias y mediciones: `docs/FM6_VOICE_RELEASE.md`. Clase de cada número: `[HOST]`; sin unidad FM-1,
nada aquí es una medición de hardware.

## v2.3.13 — EXTRA auditada, PANEL Y legible, y el jack con su limitación escrita

- **PANEL Y dice qué es.** Sus dos valores eran `0` y `80` y no significaban nada: es la franja de la memoria del
  controlador de 240x320 a la que está pegada la pantalla de 240x240 (`lcd.c lcd_yoff`). Ahora los valores son
  `0 TOP` y `80 LOW`, y el sentido es ascendente (0 → 80 → 0), no "de 80 a 0": son dos franjas, guardadas en un bit.
  La función **no estaba desconectada** — `tests/lcd_st7789_test.c` demuestra que con 80 la fila 0 de la UI se
  escribe en la fila 80 de la memoria del panel y que un relleno de pantalla completa limpia también las filas que la
  franja deja fuera. Lo que pasa es que no cambia nada del dibujo: en una unidad pegada a 0, cambiar a 80 mueve la
  imagen 80 filas y se ve rota, que no es "un ajuste haciendo algo". Está documentado en `docs/EXTRA_AUDIT.md`.
- **EXTRA auditada fila por fila** (`docs/EXTRA_AUDIT.md`): KNOB SELECT, CPU MODE, VIS QUALITY, SPLASH, VOICES y
  PANEL Y, cada una con su byte de almacenamiento, rango, momento de aplicación, consumidor y el test que la cubre.
  Las seis estaban vivas: ninguna desconectada, invertida ni con rango imposible. `VOICES` parece invertida porque su
  byte lo está a propósito (un registro viejo lee 12).
- **La línea `RUNNING` de EXTRA estaba muerta y se retiró.** Con seis filas el panel termina en la 214 y las teclas en
  la 224: nueve filas de banda donde una línea de fuente pequeña necesita once. Se probó una línea de ayuda ahí, se
  midió que no cabe y no se dejó: los núcleos y la carga que esa línea mostraba están en ABOUT.
- **El jack, con la verdad delante** (`docs/AUDIO_JACK_FM1.md`): el firmware tiene **una** salida estéreo (ALNK0 → códec
  externo) y **un** único control de salida, PC6, que es el mute de la etapa de salida del códec y calla **las dos**
  salidas — no sirve de interruptor de parlante. No hay ninguna línea de detección de jack en el HAL (todos los pines
  usados están documentados en `firmware/hal/fm1_input.h`) ni en `firmware/`, y el SDK de este entorno no trae sus
  cabeceras de audio. Sin saber si el jack del FM-1 es conmutado por contacto (y entonces el hardware ya lo hace) o si
  su contacto va a un GPIO, **no se implementa**: callar PC6 al conectar los auriculares los callaría a ellos. El
  documento trae el procedimiento de banco de 10 minutos para resolverlo en la unidad.
- **`[HOST]`** `ui_render` 204 pantallas × 22 paletas, 4 267 hallazgos de lint, 0 desvíos de alineación; baseline de
  píxeles regenerada (el texto de PANEL Y cambia).

Sigue abierto, y anotado en el documento del jack: **FM6 no libera voces siempre tras el note-off** (`tests/regress`
HEALTH FAIL en `FM6/00_SILT_KEYS` y `FM6/31_FERROUS_PAD`; `tests/fm6_test`).

## v2.3.12 — la Página 3 de SCL dice lo que tocas, los mini-knobs crecen, la barra de STORED entra y la batería al cargar

- **SCL > TUNE (3/4) responde a la mano.** Los doce radios de la rueda encienden las notas que la pista tiene
  sonando —con un punto en el radio, nunca encima de la letra— y la línea del pie nombra lo que suena con las mismas
  `scl_recognise` / `scl_chord_name` de la página CHORD: `PLAY C` para un Do, `PLAY C` para un Do mayor, `PLAY Cm7`
  para el acorde. Se lee de las teclas que la pista sostiene, así que sigue igual un toque en el panel que una nota
  por MIDI. El toque en la rueda ya elegía la nota editada y el hub ya volvía a temperamento igual: eso queda.
- **Los radios ya no cruzan las notas.** El recorrido hacia arriba era de 16 px desde `TUNE_RB` 20 y la letra vive
  en el radio 40: el extremo agudo terminaba *sobre* el nombre que señala. Son 12 px (máximo 32 contra 40), con 8 px
  de aire hasta la letra.
- **LFO > SCENES 10/10: la barra de A SCENE / B SCENE entra de una vez.** `PANEL_X0` es 10, no 4: la fila que insetiné
  en 2.3.10 medía 228 desde 12 y terminaba en la columna 239 — un píxel fuera del panel, que es lo que se veía como
  barra salida por los dos laterales. Ahora mide 218 (12..229) y el `STORED` / `KNOB 4: STORE` va alineado a la
  derecha del panel (`cv_text_r`), así que ningún estado del texto puede volver a tocar el marco.
- **EDIT 1..3: los cuatro mini-knobs del módulo WAVE 1, más grandes.** Radio 9 → **11** (diámetro 19 → 23 px, +58 % de
  área): el paso de 26 px deja 4 px entre aros, y la fila guarda 5 filas de aire con la raya de arriba y 5 con el pie
  del módulo. Nada se superpone.
- **El icono de batería al cargar (USB) se lee como un rayo.** Los tres tramos se tocaban esquina con esquina y el
  resultado era un bloque con una barra cruzada. Ahora la cabeza va arriba a la derecha (5x4), el cuello es una celda
  de solape y el pie cae ancho a la izquierda (5x5): la diagonal es lo que lee el ojo.
- **`[HOST]` el barrido de render cubre la Página 3 de SCL**: `scl_tune` y `scl_tune_play` (con C-E-G sostenidos)
  entran en la barrida, que pasa de 202 a **204 pantallas × 22 paletas**; 4 267 hallazgos de lint (la constante), 264
  textos elipsados, **0 desvíos de alineación en 3 968 509 medidas**, y `tests/ui_pixels.txt` regenerado (3 257 fotogramas).

## v2.3.11 — el slot legacy de DRUM vuelve a ser su alias

- **`CYBER DRUM` vuelve al id 11, con `.legacy = 1`.** En v2.3.8 la colección curada sustituyó ese alias por `CONCRETE KIT`
  «en el mismo índice, para que ningún proyecto guardado se mueva» — y era justo al contrario: el alias existe para que
  un proyecto, un favorito o un preset de usuario guardado antes de 1.6 cargue **ese** kit, y al volverse navegable la
  librería DRUM pasó de 16 a 17 sonidos y `eng_preset_nth` desplazó uno a todos los que vienen después del 11.
  `CONCRETE KIT` se retira: nunca tuvo un slot propio, se había metido en el de un alias.
- **`[HOST]` primera suite completa desde v2.3.7** (`NO_PACKAGE=1 bash tests/run_tests.sh`), 3 480 checks verdes y
  **4 en rojo**, ninguno de audio o de motor: los dos del alias de DRUM (`tests/ui_test.c` y su variante `FELUCCA_FM4=1`,
  arreglados aquí), el índice de evidencia (`docs/EVIDENCE.md`, regenerado con `tools/evidence_index.py`) y los dos
  checks de `tests/ui_render.c` — estos últimos **rojos por construcción**: el binario devuelve 1 si `nfind` no es cero,
  y su lint reporta 4 267 hallazgos conocidos (etiquetas de dos letras que sobresalen de su celda a propósito, partes de
  FM6 medidas sobre su caja). Esa condición es anterior a esta versión y no la cambio aquí: arreglarla exige decidir
  cuáles de los 4 267 son aceptables y ligar el check a una línea base, no relajarlo.
- **Auditoría MIDI y de ajustes sin hallazgos nuevos:** `midi_control_test` 96 checks (CC, learn, canales, bend, clock,
  panic CC120/121/123, RPN/NRPN) y `midi_uart_test` 14 (running status, realtime, SysEx, ring lleno y timeout) en verde;
  `settings_test` (PER1/2/3, paletas, calibración, HOLD, LEDS, CLICK, COUNT-IN) y `persistence_test` (fallo de flash,
  reintento al cruzar el reloj, proyecto intacto) en verde. Nada que corregir en esos dos subsistemas con la cobertura
  que ya tienen.
- **`[HOST]`** `ui_render`: 202 pantallas × 22 paletas, 4 267 hallazgos de lint, 0 desvíos de alineación; audit de presets
  `passed` (293 presets, 0 silenciosos, 0 duplicados).

Sin hacer de la fase 10: la segunda ronda de optimización de CPU y la mejora del diagrama de SCL Página 3 siguen
pendientes; esta entrega es el bug funcional que la fase pedía resolver primero, más los pendientes cerrados en v2.3.10.

## v2.3.10 — el degradado hasta el suelo, las barras de SCENE dentro del panel y CENTS sin solape

- **El degradado de la página llega al suelo.** `graph_ground_ramp()` terminaba en el 97 % de la altura del panel: en
  las pantallas de cuerpo corto —todas las de SCL, el kit— quedaba una banda de fondo liso debajo del degradado. Ahora
  baja hasta la última fila del panel (`graph_h() - 2`), en todas las pantallas a la vez.
- **LFO > SCENES 10/10: las barras de A SCENE y B SCENE entran en el panel.** La fila se dibujaba desde `PANEL_X0`
  con 232 px, así que su barra arrancaba sobre el borde redondeado del panel y terminaba encima del otro: ahora se
  insetá 2 px por lado (228 px) y el texto acompaña.
- **SCL > TUNE: el indicador de CENTS ya no se pisa.** El número grande en `AF_L` bajaba hasta la fila de la barra;
  sube dos filas (17 en vez de 20) y la barra baja tres (43 en vez de 40), con su marca de cero corrida igual.
- **`[HOST]`**: `ui_render` 202 pantallas × 22 paletas, 4 267 hallazgos de lint, **0 desvíos de alineación**.

Pendiente de esta tanda, sin hacer: el diagrama de SCL Página 3 (que reaccione al toque y nombre el acorde que suena,
y las líneas azules que se cruzan con las notas) y los mini-knobs de EDIT 1/2/3 más grandes.

## v2.3.9 — profundidad donde no había curvas, el chorus legible y dos recortes de flash

- **Las páginas de diagrama ganan profundidad sin apilar copias.** OPERATOR / OPERATOR 2 (las cajas del algoritmo
  FM6 y del chart DIGITAL), SOUND del kit (los ocho pads) y STEREO (las fichas del kit) llevan ahora una **sombra
  proyectada**: la proyección de la forma 2 px abajo y a la derecha con su propia tinta al 26 %, y su contorno a 1 px
  al 14 % — la misma degradación hacia el fondo que las capas de las curvas, pero dos pasos en vez de cuatro.
- **FX > CHORUS, legible y con el stack de cuatro capas.** La función es `tech_chorus()` (`ui_tech.c`), servida por
  `GR_NONE` → `graph_tech()` → `case G_CRATE`. Dibujaba la lane tres veces con un empujón de fase falso y todas casi
  al mismo brillo: ahora son cuatro pasadas de la MISMA barrida (`sy = 1000 − k·80`, `dy = −k·5`, `qz_back_ink`),
  el frente a tinta plena y 2 px, las de atrás hundiéndose hacia el fondo.
- **El campo profundo del visualizador, 11 % más barato sin cambiar un píxel.** `frame_bench` [HOST], mínimo de 6
  series de 120 fotogramas: **250 467 → 222 600 ns** por fotograma del visualizer (−11.1 %); `gw_viz_milky`
  33 250 → 22 929 ns (−31 %). 44 renders (22 paletas × normal y LARGE) byte a byte idénticos.
- **`UAC_FIR` de Q30 a Q15: −3 840 B.** El resampleador de 48 kHz guarda sus 80 × 24 taps en `int16` Q15.
  Medido en host (`tests/uac_test.c`): THD de 1 kHz **−118.3 → −115.4 dB**, SNR en banda **94.6 → 87.8 dB**
  (piso de ruido, no distorsión), respuesta 20 Hz..18 kHz sin cambios. Las tolerancias del bench que estaban escritas
  para Q30 se ataron a `UAC_FIR_Q`, y el chequeo de fidelidad de la tabla quedó más estricto (13 unidades absolutas
  contra 21 474).
- **`--sort-section=alignment` en el enlace: −128 B** de relleno entre secciones, sin tocar una función.
- **`preset_t` no tiene relleno que recuperar.** En el host mide 40 B (punteros de 64 bits); en el AC791N mide
  **36 B** — `ANALOG_PRESETS` 2 628 B / 73, `FM6_PRESETS` 1 332 B / 37, `PHASE` 1 224 B / 34: exactamente 36 B por
  preset. Las tablas de nombres ya comparten sus cadenas: `-fmerge-all-constants` no movió un byte.
- **`[HOST]`**: `ui_render` 202 pantallas × 22 paletas, 4 267 hallazgos de lint, **0 desvíos de alineación**;
  `tests/uac_test.c` **all ok**; baseline de píxeles regenerado.

## v2.3.8 — la colección curada, y el DC de MERCURY BLOOM

**Seis presets casi duplicados dan su plaza a seis sonidos nuevos.** No se borró la entrada: se **sustituyó en su
mismo índice**, así que ningún proyecto guardado cambia de número y el flash no crece ni un byte.

| Se va | Por qué | Llega |
|---|---|---|
| `TRAP 808` | el 808 lo da `808 SUB`; esto era el mismo con más drive | **`SUB FLOOR`** — el grave limpio, con la cabeza del env recortada para no saturar |
| `CYBER DRUM` | `HEARTH KIT` ya es el kit completo; esto era una variación de niveles | **`CONCRETE KIT`** — kit seco, con más cuerpo de bombo y caja |
| `DEEP MARIMBA` | `MARIMBA` + mono + chorus | **`FERROUS PAD`** (textura) — FM con ataque lento, algorithm 6 |
| `GAMELAN MET` | misma algorithm y misma dosis de HARM que `GLASS KEYS` | **`IRON PLUCK`** (performance) — púa FM brillante, cola corta |
| `TINE EP` (FM6) | **mismo nombre** que el `TINE EP` aditivo | **`SILT KEYS`** (híbrido) — FM con segunda onda de anillo |
| `HALO CHORUS` | `MYSTIC CHOIR` ya es el coro | **`VEIL PAD`** (textura) — formantes altos, sin vibrato de coro |

- **`MERCURY BLOOM`, DC corregido:** 12,8 % → **por debajo del 2 %**, ya no aparece en la lista de DC. El desvío venía de la segunda onda de la distorsión de fase
  (`WAVE2 = 4`), que es asimétrica: con la principal en `WAVE 2` las dos mitades del render caían a −27,8 % / −19,4 %.
  Pasa a `WAVE 0` con el mismo `DCW`, conservando el pad. El máximo de la casa baja a **3,64 %** (era 12,8 %).
- **Audit de presets:** 293 presets, **0 silenciosos, 0 calientes, 0 nombres repetidos, 0 duplicados exactos,
  0 fuera de rango**, 5 con DC real por encima del 2 % pero señalando las dos mitades (bytebeats asimétricos por
  diseño, reportados y no fallados): **PASSED**.
- **`[HOST]`**: `ui_render` 0 hallazgos, 0 desvíos de alineación.

## v2.3.7 — los tipos de filtro, y el teclado del ARP

- **FILTER 5/9: siete tipos, siete curvas.** La gráfica que entró en v2.3.4 sólo distinguía LP, HP, BP y COMB;
  VOWEL, SCREAM, NOTCH y SHELF caían los cuatro en la rama LP, así que SHOW, NOTCH, SCREAM y VOWEL se veían
  **idénticas**. Ahora cada tipo tiene su forma: **LP** rolloff, **HP** espejo, **BP** una cresta, **COMB** el
  tren de muescas, **VOWEL** tres formantes fijos (250 / 520 / 780), **SCREAM** un pico estrecho sobre una
  pendiente, **NOTCH** un pozo donde está el corte, **SHELF** un escalón.
- **RES y DRIVE ya mueven la curva.** La resonancia suma sobre el corte (`q · bump / 150 · 0,5`, hasta +75 de
  1 180) y **DRIVE** levanta la curva entera (`dr · 140 / 127`): girar cualquiera de los dos se ve en el panel,
  que era lo que faltaba.
- **ARP: teclado más alto y sin solapes.** Las teclas blancas crecen de 36 a 39 px y su nombre pasa a la fila
  46, dentro de la tecla y **por debajo** del pie de las negras, que era el solape que se veía; ROUTE, la fila de
  notas, los medidores y el pie quedan exactamente donde estaban, así que nada se sale del panel.
- **`[HOST]`**: `ui_render` 0 hallazgos de lint, **0 desvíos de alineación** en 3 964 841 medidas; cuatro
  pantallas nuevas del barrido (`filter_shelf`, `filter_notch`, `filter_vowel`, `filter_scream`) para ver cada
  tipo.

## v2.3.6 — cierre de la auditoría final

**Sin cambios de firmware de sonido ni de dibujo.** Esta versión empaqueta la auditoría de la fase 9: la suite
completa en verde y el último hueco de cobertura cerrado.

- **Suite completa `[HOST]` en verde**: `NO_PACKAGE=1 bash tests/run_tests.sh` termina en
  **`ALL HOST TESTS PASSED`**, con ASan/UBSan, los dos fuzzers (20 000 iteraciones de proyectos, 5 000 de
  editor), los renders golden, la CPU, el DSP, el emulador y las 3 161 imágenes de píxeles.
- **Matriz de modulación audible**: nuevo `test_slots_audible()` en `tests/mod_test.c`. Los cuatro slots
  almacenados (LFO → CUT, profundidad 90) **cambian la frase renderizada** respecto de la misma frase sin
  matriz. Hasta ahora se probaban la matemática y la caché por bloque, pero ningún test movía la profundidad de
  un slot contra una nota: un routing que resolviera la fuente y nunca llegara al destino habría pasado todo.
  Era el hueco que la matriz de validación declaraba abierto.
- **El pendiente de `drumx` PUNCH y `live`** que la matriz arrastraba **no se reproduce** en este árbol: la
  suite entera pasa. Quedaba anotado como «falla en `main` antes de tocar nada»; hoy no falla.

## v2.3.5 — OP ENV entra en la profundidad

**Cambio visual deliberado** en la página OP ENV de FM6. Baseline de píxeles regenerado por esto.

La auditoría de las páginas de EDIT que dibujan una forma, una por una:

| Página | Gráfica | Era plana | Qué se hizo |
|---|---|---|---|
| MORPH | `graph_morph` | no | cuatro capas desde v2.3.4 |
| TILT | `graph_tilt` | no | cuatro capas desde v2.3.4 |
| FILTER (dos variantes) | `graph_filter` | no | cuatro capas desde v2.3.4 |
| OP1..4 ENV | `graph_adsr` | no | stack de ENV desde v2.3.3 |
| **OP ENV** | `graph_fm6env` | **sí** | **cuatro capas ahora** |
| OPERATOR / OPERATOR 2 | `graph_fm6` | sí | **no**: es un diagrama de algoritmo (cajas y rutas), no una curva; apilarlo no significaría nada |
| SOUND / SOUND 2..4 / X-MOD | `graph_colony` | sí | **no**: son las 18 líneas del kit como barras, no una forma; el degradado de una curva ahí sería decoración |
| STEREO / KIT 3 | `graph_dximg` / `graph_colony` | sí | **no**: puntos y colocación, sin forma que apilar |
| EDIT 1/2, CHARACTER, RETRIG, LEVELS, VOICE, OP LEVEL | `GR_NONE` | — | no dibujan gráfica |

- **OP ENV** (`graph_fm6env`): la envolvente del operador FM6 son seis puntos y cinco segmentos. Ahora se dibuja
  **cuatro veces** —cada capa más plana sobre la línea base, 4 px más alta y más oscura (`qz_back_ink`)— con la
  misma geometría (`1000 − k·80` per-mille, `−4k` px) y el mismo degradado que MORPH, TILT y la respuesta del
  filtro. La etapa elegida sigue marcada **sólo en la frontal** (el acento y el punto), como estaba.
- **`[HOST]`**: `ui_render` 0 hallazgos de lint, **0 desvíos de alineación** en 3 957 005 medidas; pantalla nueva
  `fm_op_env` en el barrido para poder verificar la página.

## v2.3.4 — la profundidad de las gráficas, en todas y a cualquier valor

**Cambio visual deliberado** en ENV, LFO, MORPH, TILT y FILTER. Baseline de píxeles regenerado por esto.

- **MORPH ya tiene profundidad a 0.** El stack dibujaba los dos EXTREMOS del crossfade, y sólo mientras el knob
  estaba entre ellos: en MORPH 0 había una línea y nada detrás, y al girar el knob la frontal se movía mientras
  las dos de atrás quedaban clavadas. Ahora son **cuatro capas de la misma curva**, cada una 6,4 % más plana,
  5 px más alta y más oscura que la anterior: el efecto existe en 0, en 127 y en todo el recorrido, y **las
  cuatro se mueven juntas** cuando gira el knob.
- **TILT igual que MORPH**: cuatro capas de la curva en la que está el knob (antes: las dos puntas del recorrido,
  con una sola línea cuando el valor caía sobre un extremo).
- **ENV: una capa más** (seis, antes cinco), con el degradado repartido sobre la pila entera
  (`58 % … 14 %`) en vez de un paso fijo.
- **FILTER (5/9) ya tiene gráfica.** La página era cuatro knobs y un panel vacío: la única pantalla que va
  entera de una forma no mostraba ninguna. Dibuja la **respuesta del filtro de la pista** leída de sus propios
  ids (LP/HP/BP/COMB, corte y resonancia; en ANALOG desde `E4/E5`, en el resto desde `FCUT/FRES`), en **cuatro
  capas** con el mismo degradado de profundidad que el resto.
- **LFO S&H legible.** Al echar atrás una onda sample-and-hold un tercio de ciclo, los valores aleatorios son
  OTROS: cuatro escaleras sin relación cruzándose, la pantalla ilegible del reporte. El eco conserva la fase de
  la frontal (los mismos escalones) y sube 2–3 px por capa en vez de un sexto del panel; LFO pasa de tres a
  **cuatro capas**.
- **`[HOST]`**: `ui_render` 0 hallazgos de lint, **0 desvíos de alineación** en 3 955 127 medidas; el banco
  `morph_depth` pasa sus cinco comprobaciones con **4 capas en 0, 64 y 127**, la trasera a **3 px** de mediana y
  la frontal junto a una trasera en **110 de 110** columnas.

## v2.3.3 — los gráficos en profundidad: la misma curva, cada vez más oscura

**Cambio visual deliberado** en las cuatro páginas con stack (ENV, LFO, MORPH, TILT). El baseline de píxeles se
regeneró por esto, no por ruido.

- **ENV: las capas de atrás eran de otros tracks.** El stack dibujaba la envolvente de este track delante y las de
  otros tres detrás, así que **mover un knob movía solo la capa frontal** y el resto quedaba congelado: se leía
  como un dibujo roto. Ahora las cinco capas son **la misma envolvente**, la de esta pista, y lo que las separa es
  la distancia —cizalla, elevación, tamaño y tinta— no los datos. Un knob mueve las cinco a la vez.
- **Más profundidad, dentro del panel.** Primero subí la elevación a `h/4` por capa y las dos de atrás **se
  salían por el borde superior**. La geometría es ahora `dx = w/16`, `dy = h/14`, encogimiento 9,5 % por capa: el
  encogimiento baja el techo de cada capa más de lo que la elevación la sube, así que las cinco quedan dentro.
- **Se oscurecen de verdad.** `qz_ink` mezcla hacia el fondo de la página con porcentajes **58 / 44 / 30 / 16**:
  la segunda capa ya está claramente detrás y la quinta es un tono por encima del fondo. En MORPH y TILT la tinta
  de cada pasada trasera sale de su propio `sy` (`qz_back_ink`: 86 / 70 / 54 %), así que el degradado sigue el
  mismo orden en que las capas se alejan.
- **LFO**: el eco va hacia el fondo con la misma escala (58 / 40 %) y sube `graph_ht/16 + 2` px por capa, en vez
  de 5 px fijos y una mezcla hacia el tono frío.
- **Menos facetas.** Los muestreos del stack pasan de **41 a 81 puntos** (uno cada 2,7 px en un panel de 220): la curva
  frontal ya no son 41 segmentos rectos. Con 111 el compilador desenrolla esos bucles y la imagen crecía
  1 776 B, así que 81 es el punto donde la curva se ve lisa y el presupuesto aguanta.
- **`[TARGET]`**: **580 692 B de 583 612, 2 920 libres** (por encima del suelo de 2 048); RAM `.data+.bss`
  4 976 B libres.
- **`[HOST]`**: `ui_render` 0 hallazgos de lint, **0 desvíos de alineación** en 3 953 168 medidas, 22 paletas.

## v2.3.2 — el stack de MORPH, probado donde se dibuja

**Sin cambio visual.** El único motivo de esta versión es que la prueba que faltaba exista en el repo y se
ejecute en la suite.

- **`tests/morph_depth.c`**: banco headless que dibuja el panel real y lee, **columna a columna (0..110)**, la
  `y` de cada una de las tres pasadas, más el rango visible del panel (x 10..229, y 12..80, lienzo 122 px).
  La geometría no se recalcula: `graph_morph` guarda el estado de cada pasada (`morph_last`) y `morph_y` es la
  función que usa el dibujo, así que el banco mide lo pintado y no una segunda copia de las matemáticas.
- **Lo que comprueba**: `[HOST]` con SAW→SQR al 50 % hay **3 pasadas**, la frontal aparece en el lienzo en
  **110 de 110** columnas y la frontal junto a una trasera en **110 de 110**; la separación con la trasera más
  cercana es de **4 px en la mediana** (0 donde las ondas se cruzan, que es geometría) y **91 de 110** columnas
  muestran un hueco ≥ 2 px. Con SQR→TRI al 25 %: mediana 6 px, 104 de 110. Con MORPH en 0 o en 127 (exactamente
  sobre una onda) hay **una sola pasada**, como antes del stack.
- **Píxeles frente a geometría**: el banco busca un píxel encendido a ±1 px de la `y` que dice cada pasada; si
  la geometría y el lienzo no coincidieran, el check falla. Los 48 fotogramas que cambian en el baseline son
  `about`, `about_rec` y `splash` de las 16 paletas — el número de versión, no una curva.
- **Coste `[TARGET]`**: **580 596 B, 3 016 libres**; el estado de las pasadas son **144 B de `.bss`** y el
  refactor dejó la imagen 48 B por debajo de v2.3.1 (580 644 → 580 596).
- **Refactor**: `morph_y()` (geometría, sin color) separado de `morph_pass()` (color y trazo). Una sola
  implementación de la fórmula, usada por el panel y por el banco.

## v2.3.1 — la profundidad llega a MORPH y TILT

**Dos curvas más con el stack de ENV, ninguna copia de JIANT y ninguna decorativa.** Cada capa es un valor real
del mismo parámetro, no una repetición de la misma forma.

- **MORPH**: la onda que suena delante y detrás **las dos puntas del recorrido** (la onda A y la onda B), más
  pequeñas, levantadas y en el extremo frío de la paleta. Ahora el panel dice dónde está el sonido entre dos
  formas, no solo cómo suena. Con MORPH en 0 o con A = B se dibuja una sola pasada, idéntica a la de antes:
  PM, TUBE, FOLD y PWM/SYNC/RING/SAW3 no cambian un píxel.
- **TILT**: las **dos puntas del knob** (-64 y +63) detrás y el ajuste actual delante, con el mismo valor que
  corre el DSP. Al moverse el knob se ve hacia dónde va la curva, no solo dónde está.
- **Verificación `[HOST]` por diff de píxeles**, que es lo que faltaba la vez anterior: MORPH cambia **427**
  píxeles (y 100..150) y TILT **436** (y 110..150) respecto al mismo build sin las capas, exactamente en la
  zona de la curva. Barrido de UI: **0 hallazgos de lint**, **0** desvíos de alineación en 3 953 168 medidas,
  **0** tintas sobre su propio color, **0** píxeles GREY/MONO fuera de gris. Los 264 textos elididos son los
  tres textos libres (un mensaje, un nombre de canción), no etiquetas de página.
- **Coste `[TARGET]`**: **+464 B** (MORPH +304, TILT +160) → imagen **580 644 / 583 612 B, 2 968 libres**,
  por encima del suelo de 2 048. RAM sin cambios.
- **Sobre los bugs visuales listados**: parpadeos, controles que desaparecen y zonas desplazadas no se
  reproducen en el barrido, que dibuja cada pantalla una vez y mide alineación por tinta; los tres fallos que
  sí aparecían en pantalla (la cola del reverb re-cuantizada en v2.3.0, el visualizer sin cachés y la costura
  de sus dos pasadas) están corregidos o medidos en `docs/`. Un detector de parpadeo por fotograma es trabajo
  de la fase de rendimiento, no de esta.

## v2.3.0 — FX BUSES: la cola del reverb deja de saltar

**Incremental, de una sola cosa y medida.** No cambia ni una muestra de audio: los 311 renders dorados salen
idénticos y la suite de FX (`reverb_test`, `fx_meter_test`) pasa entera. Cambia un dibujo que mentía.

- **El fallo.** El bloque REVERB de FX > BUSES dibujaba la cola con **`4 + size·5/127` barras**: cinco anchos
  y cinco alturas para todo el recorrido de SIZE. Al girar el knob, el dibujo se re-cuantizaba de golpe —cuatro
  barras se volvían cinco, con todas sus anchuras y alturas cambiando a la vez— y eso es lo que se leía como
  la línea dando un salto al tocarla.
- **El arreglo.** Nueve barras fijas y **SIZE como pendiente**: `fall = 300 − size·250/127` por mil por barra,
  multiplicado barra a barra. SIZE 0 llega muerta al final del bloque (0,7⁹ ≈ 4 %), SIZE 127 sigue sonando
  (0,95⁹ ≈ 63 %): la cola se desliza de una barra a la siguiente en vez de multiplicarse, y el recorrido del
  knob se lee continuo.
- **Coste `[TARGET]`**: **0 B**. La imagen queda en **580 180 / 583 612 B** (3 432 libres): el compilador saca
  el mismo tamaño que la versión de cinco escalones.
- **Verificación `[HOST]`**: barrido de UI 196 pantallas × 22 paletas, **0 hallazgos de lint**, **0** desvíos de
  alineación en 3 953 168 medidas; el baseline de píxeles se regeneró para esa pantalla con este motivo.
  `reverb_test` y `fx_meter_test` enteros; lazo `[HOST]` 1 655 ns y mezcla 277,7 ns/muestra (sin cambio).
- **Auditoría de la fase**: el resto de lo pedido ya estaba — reverb con 5 modelos (ROOM SPRING SHIMR RESO
  CLOUD), delay ANALOG/DIGITAL con saturación, bus de chorus con CHORUS / PHASER / FLANGER, sends y retornos
  por bus con sus vúmetros (`fx_vu`), DIST con 6 modelos, y los 127 ids de parámetro **agotados**, así que un
  efecto nuevo tendría que entrar como valor dentro de un parámetro existente. Se detalla en
  `docs/FASE4_FX_BUSES_v2.3.0.md`.

## v2.2.0 — MOTOR DE PROFUNDIDAD QUANTUM: ENV, LFO Y CHORUS EN TRES DIMENSIONES

**La línea 2.2, primera versión.** No cambia una muestra de audio (`tests/regress` da los **311** renders
idénticos) ni un parámetro, una tecla o una ruta. Cambia la forma en que estas páginas dicen lo que ya sabían.

- **Etapa 1 — memoria, medida y no prometida.** Auditoría símbolo por símbolo del `.bss`/`.data` del build
  AC791N (los diez bloques mayores están todos vivos: `dly_buf`, `cv_buf`, `sl_buf`, `cloud_buf`, `proj_slot`,
  `trk`, `rev_comb`, `proj_scratch`, `sec_stage`, `undo_st`; ninguna tabla duplicada ni buffer sin uso, y nada
  de lo que el proyecto ya había rechazado con números se da por bueno). Sin issues ni PRs abiertos, sin trabajo
  sin commitear. La memoria se recuperó donde de verdad aprieta, **la imagen**: el dibujo por píxel de la
  envolvente (tres bucles más el relleno) se reemplazó por el motor compartido y la imagen bajó de
  **581 476 a 580 180 B** (3 432 B libres, suelo 2 048): **1 296 B de flash recuperados** antes de añadir nada.
  El costo en RAM es de **212 B** (`qz_v` 82 B + el contexto de la envolvente 100 B + 30 B de estado), con
  **5 456 B libres** sobre un suelo de 4 096: la imagen es el recurso escaso y es el que se liberó.
- **Etapa 2 — el motor: `qz_` en `ui_graph.c`.** Un stack de capas en pseudo-3D con geometría 2D: cada capa es
  la MISMA curva dibujada más chica (`sx`/`sy` por mil), corrida a la derecha y arriba (`dx`/`dy`) y mezclada
  hacia el extremo frío de la paleta; la de adelante va a 2 px con un piso de luz de dos filas y las de atrás a
  1 px. Una función de niveles por página (`qz_lvl_t`) llena **un solo buffer estático de 41 muestras** por capa:
  no hay asignaciones, no hay matrices y el costo de una capa es el de una polilínea. Nada del motor sabe qué es
  una envolvente, un LFO o un chorus.
- **Etapa 3 — dónde se aplicó, y dónde no.** **ENV** (prioridad): la envolvente de este track adelante y detrás
  las de los otros tres tracks, con sus valores reales — cuatro capas que se separan en perspectiva y cambian si
  se mueve cualquier knob de cualquier track. **LFO**: tres capas de la misma onda con un paso de fase entre
  ellas, así la modulación muestra también por dónde pasó. **CHORUS**: cada canal con dos copias detrás — el
  carril y su rastro. **DELAY** ya tenía profundidad real (el túnel de ecos concéntricos de v2.1.0) y **BUSES**
  la conserva en sus miniaturas; REVERB, SLICER, SEQ y MASTER quedaron como estaban a propósito: ahí una escalera,
  unas compuertas y un medidor se leen mejor planos.
- **Etapa 4 — identidad.** Fondo negro, rampa de color entre los tokens de la paleta (`ux_mix`) del ámbar del
  frente al frío del fondo, línea principal nítida de 2 px y secundarias progresivamente más tenues. GREY y MONO
  siguen neutros (0 píxeles fuera de gris en la barrida).
- **Etapa 5 — medido.** `[TARGET]` **580 180 / 583 612 B** y `.data+.bss` **92 848 / 98 304**; `[HOST]` el dibujo
  nuevo cuesta una polilínea de 41 puntos por capa y no toca el camino de audio. Lint de alineación **0** en
  3 953 168 mediciones; los píxeles que cambiaron están en el baseline con este motivo.
- **Etapa 6 — publicado.** Paquete, emulador, sitio, instalador y editor sincronizados con el mismo build.
  Sin unidad FM-1: ninguna compuerta de instalación cambia de estado.

## v2.1.0 — ENV, FX, BUSES Y SCL REDISEÑADOS: CADA PANTALLA TIENE SU PROPIO DIBUJO

**La línea 2.1, primera versión.** Cambia la composición y el dibujo de ENV, DLY, DLY 2, REVERB, REVERB 2,
CHORUS, BUSES y SCL; no cambia un parámetro, una tecla ni una muestra de audio (`tests/regress` da los **311**
renders idénticos). Los píxeles de la UI sí cambian a propósito: **166 de 3 129** frames, y el baseline se
regeneró con este motivo.

- **DELAY: el túnel de ecos.** Las seis barras sobre un eje se fueron: ahora la página dibuja un marco seco y,
  dentro, un rectángulo por repetición audible -- más pequeño, más frío y desplazado por SPREAD, PITCH y
  PING-PONG. El número de marcos no es una constante: `dly_echoes()` cuenta las repeticiones que el feedback
  deja por encima del 1 % del golpe seco, que es el número de ecos que el DSP produce. DLY 2 es el mismo túnel
  partido en dos, uno por canal, con PITCH inclinando cada lado y WIDTH separándolos.
- **REVERB: la cola como escalera.** La cola era una nube de columnas de 1 px; ahora son barras de 3 px con
  1 px de aire y la cabeza de cada barra más clara, así la pendiente, el largo con SIZE y el brillo con DAMP
  se leen de un vistazo. REVERB 2 es la misma escalera partida en dos (izquierda arriba, derecha abajo), con
  WIDE y FILT.
- **CHORUS: dos carriles.** Cuatro sinusoides finas se convirtieron en dos ondas grandes, L y R, con la
  amplitud de DEPTH, la separación y el desfase de STEREO y el movimiento sólo cuando el motor tiene señal.
- **BUSES: la consola.** Los seis bloques eran 2 × 3 de 116 × 34 con dibujos de 16 px; ahora son **3 × 2 de
  76 × 52**, con cabecera (icono, nombre, lámpara), el dibujo propio de cada efecto y su valor en el pie, y
  los medidores de envío/retorno a la derecha. DELAY dibuja el túnel, REVERB la escalera, CHORUS los dos
  carriles, SLICER las ocho compuertas con el paso actual, PUNCH la transitoria contra la caída que DUCK le
  hace y MASTER su medidor con la línea de pico y la lámpara de clip.
- **ENV: la forma, no la silueta.** La envolvente se dibuja rellena hasta el eje, con las cuatro esquinas
  marcadas sobre la curva (el pico del ataque, la llegada del decay, el inicio y el pie del release) y el
  playhead de la voz más fuerte. La curva sigue saliendo de `ENV_K()`, la misma exponencial que corre el DSP.
- **SCL: cada grado con su color.** El teclado marcaba la escala con un solo tono; ahora la tónica va en
  acento y los demás grados recorren la paleta entre tema y acento, con el mismo color en la cara de la tecla
  natural y en la franja del accidental, así la función de cada nota se lee en la tecla y no en una leyenda.
- **Y la imagen no creció.** `[TARGET]` **581 476 / 583 612** (2 136 B libres, suelo 2 048) y `.data+.bss`
  **92 636 / 98 304** (5 668 libres): 80 B menos de imagen y 16 B menos de RAM que v2.0.3, porque el rediseño
  borró lo que reemplazaba (el estado del tren de ecos, el brillo móvil de la consola, los anillos de aire de
  las dos páginas de reverb, el wobble por columna de REVERB 2). `[HOST]` el dibujo sube ~100 ns por frame
  (+6.2 % en `draw`, +12.3 % en el lazo) con el camino de audio intacto. Detalle y clases de cada medición en
  `docs/FASE2_IDENTIDAD_VISUAL_v2.1.0.md`. Sin unidad FM-1: ninguna compuerta de instalación cambia.

## v2.0.3 — CPU, DSP Y RAM MEDIDOS CON UN ARNÉS REPRODUCIBLE, Y EL MARGEN DE PILA POR PRIMERA VEZ

**La línea 2.0, parche 3.** No cambia una sola muestra de audio ni un pixel: `tests/regress` da los **311**
golden renders idénticos y `tests/ui_pixels` los **3 129** frames idénticos. Lo que cambia es lo que el
proyecto puede demostrar sobre sí mismo.

- **Arnes reproducible: `tools/dsp_bench.py`.** Un solo comando mide y compara, por clases: `[HOST]` CPU por
  muestra de las escenas de mezcla (`tests/regress`), ns por tick de la TIMER5 (`tests/isr_bench`), ns por
  frame del lazo principal y por firma de autoguardado (`tests/frame_bench`); `[TARGET]` instrucciones de
  los lazos de render y divides de `build/felucca.dis` (`tests/target_budget.py`), las cinco ventanas de
  memoria (`tools/mem_budget.py`) y el tamaño de la imagen; y el margen de pila. `--record` escribe
  `tests/bench_baseline.json`; `--compare` lo diffa con las tolerancias del propio proyecto (+25 % host,
  +3 % target) y **falla si un golden render cambia**, porque eso no es una optimización invisible.
- **Margen de pila medido: `tests/stack_watermark.c`.** El compilador del AC791N no acepta `-fstack-usage`,
  así que no había número de pila en ninguna parte. Ahora cada escena corre en un hilo cuyo stack es un
  buffer asignado y pintado con un patrón, y se lee la frontera que el C pisó: **mezcla a 6 pistas con todos
  los buses abiertos 1 783 B**, captura/empaquetado de proyecto < 256 B, y **40 frames de UI 4 815 B**
  (host x86-64, frames de este ABI, no de la unidad) contra las ventanas de 13.75 KiB / 7.75 KiB de
  `app.ld` y un presupuesto de 24 KiB: la cadena profunda es la de la UI, no la de audio, y no hay recursión
  en ninguna de las tres. Corre en la suite y falla si una cadena se hunde más.
- **Auditado y rechazado con números** (no con opinión): compartir `proj_scratch` con `sec_stage` sigue sin
  ser demostrable (un guardado durante la reproducción tendría que parar la cadena); `gen_keep` no es
  disjunto de la sesión de backup del editor; el tick de 10 kHz mide **25.7–35 ns** en `isr_bench` (0.03 %
  de sus 100 µs), así que su contabilidad de diagnóstico no justifica tocar la ISR más caliente; y la ruta
  de audio está a **320 ns/muestra** en host (10.2 µs por bloque de los 725 µs de presupuesto), con las
  rampas de DRUM-X aún rechazadas por el presupuesto de instrucciones del objetivo.

## v2.0.2 — EL LAZO PRINCIPAL DEJA DE HASHEAR DOS VECES, Y LA SUITE DEJA DE SALTARSE EL EMULADOR

**La línea 2.0, parche 2.** Reparación y optimización medidas sobre v2.0.1; ningún camino de audio, tabla,
parámetro, preset ni pantalla cambia de contenido. Clases de medida: `[HOST]` x86-64 nativo, `[TARGET]` build
AC791N real. No hubo unidad FM-1 física.

- **La firma del autoguardado se calculaba dos veces cada 250 ms.** `autosave_poll()` tenía dos lectores del
  mismo hash — el aviso de llenado (`proj_fill_poll`) y el autoguardado — y cada uno llamaba a `autosave_sig()`
  por su cuenta: los ~9 KB del proyecto (6 pistas × todos sus parámetros, pasos y parches FM6) se recorrían
  **dos veces por cuarto de segundo** para responder lo mismo. Ahora se calcula una vez por sondeo y ambos
  lectores la comparten; cada uno conserva su propio reloj, así que un sondeo que sólo le toca a uno cuesta un
  hash y uno que no le toca a ninguno no cuesta nada. `[HOST]`
- **La propia firma es un 66 % más barata.** Era FNV-1a byte a byte; ahora pliega cuatro bytes por multiplicación
  (el valor es de RAM: `as.saved`/`as.seen` se comparan dentro de un mismo encendido, así que el ancho del
  plegado es libre) y agrupa los parámetros de ocho en ocho antes de mezclarlos. Medido con `tests/frame_bench`
  (`cc -O2`, 1 200 llamadas, mínimo de seis series, mismo host): **`autosave_sig()` 10 904 → 3 661 ns (−66 %)**
  y, con la deduplicación de arriba, **una sola firma por sondeo en vez de dos (−50 % de llamadas)**.
- **La suite ya no se salta el emulador cuando Emscripten está instalado.** `tests/run_tests.sh` sólo comprobaba
  `command -v emcc`; en este proyecto `emcc` vive en `$HOME/emsdk` y se alcanza con `emsdk_env.sh`, así que la
  suite imprimía "skip the browser emulator" y la comprobación de paridad (`= native`, 88 200 frames bit a bit)
  **nunca corría como parte de la suite**. Ahora, si `emcc` no está en `PATH`, la suite busca el SDK donde el
  proyecto lo instala y lo carga: un grupo saltado es un hueco en la evidencia, no un resultado verde.
- **Coste en el slot:** imagen AC791N **581 556 B** (583 612), **2 056 B libres** sobre el suelo de 2 048; RAM
  `.data+.bss` 92 688/98 304, pool 8 384 de holgura, LOWBUF 31 648/32 768, NOINIT 124 libres. Todo `[TARGET]`.

## v2.0.1 — SCL: EL TECLADO QUE OCUPA SU SITIO, LAS NOTAS QUE SUENAN Y EL RATÓN QUE TOCA EL ACORDE

**La línea 2.0, parche 1.** v2.0.0 ya está publicado desde un commit anterior del historial, así que esta fase —que
sí es la renovación de SCL pedida— sale como 2.0.1 y no reutiliza ese tag. No cambia ningún camino de audio, ni una
tabla, ni un parámetro, ni el guardado: cambia lo que la pantalla de SCL muestra y lo que deja tocar.

- **El teclado ocupa el fondo de la página.** Era una tira de 26 px con 4 px de placa debajo y los nombres de las
  naturales centrados en la tecla entera, así que su última fila caía sobre el borde de la tecla. Ahora mide **38 px
  en SCALE (8,84)** y **36 en CHORD (12,86)**, y el nombre vive en la **banda blanca que queda bajo las alteradas**
  (con respaldo al centro solo si esa banda no da para 12 px). Ningún nombre sale de su tecla.
- **La fila que sobraba pasó a ser columna.** SCALE tenía tres renglones (nombre, DEG, IVL) con el tercero casi
  siempre vacío: ahora son dos, y `IVL` empieza donde termina el texto de `DEG`, de modo que doce pasos cromáticos
  caben en media línea cuando no hay nada seleccionado. El panel de CHORD subió su regla 4 px (`ay` 72 → 68) para
  que los nombres de intervalo queden libres sobre el teclado.
- **Una nota que suena no es una nota elegida.** La tecla que suena se enciende en la **cara** (mezcla al tema) y
  lleva una barra de acento de 2 px al pie; la elegida conserva **borde de acento** y su tira superior. Además, la
  máscara viva se compara con la del cuadro anterior: la nota que **empieza** toma un 24 % más de acento durante diez
  cuadros, así que un paso del secuenciador, una nota MIDI o el arpegiador se leen como evento. Sale de `voice_t`
  (las voces que el motor suena), de modo que no pulsa nada cuando no hay nada sonando.
- **La regla de CHORD es un teclado más.** Los chips del eje son las notas del acorde y ahora responden al toque: un
  tap elige o quita ese semitono con la misma geometría con la que se dibuja (`scl_ruler_geo()`), sin duplicar la
  función de los controles que ya están en las tarjetas.
- **Regresión de la fase anterior, corregida:** `DLY`, `DLY 2`, `DLY 3`, `REVERB`, `CHORUS` y `MASTER` estaban
  declaradas `GR_NONE` porque **ya tenían gráfico propio**: `ui_tech.c` dibuja `tech_dly`, `tech_rev`,
  `tech_chorus`, `tech_master` desde el id de la página, con animación real (los anillos de la reverb siguen
  `fx_vu[5]`). La fase 1.13.0 las envió a cuatro dibujos estáticos añadidos en `ui_graph.c` y tapó esos gráficos.
  Esas cuatro funciones se eliminaron, las seis páginas vuelven a `GR_NONE` y `tests/ui_test` ("REVERB graph: the
  rings follow the bus's return") —que fue el test que lo cazó— vuelve a pasar.
- **Mini optimización, medida:** `scl_key()`, el bisel privado de la capa SCL (29 líneas), era una segunda copia de
  `scl_pkey()`, el que dibujan las páginas de SCL; se eliminó, y con él los cuatro gráficos FX duplicados. Con el
  teclado más alto, la animación y los taps nuevos, la **imagen AC791N baja de 583 524 a 581 476 B (−2 048 B)**,
  con **2 136 B libres** en el slot de aplicación (antes 88, suelo 2 048): `.data+.bss` intacto en 92 688/98 304,
  pool con 8 384 B de holgura, LOWBUF 31 648/32 768. Las tres tablas de notas y el escaneo de voces duplicados en la
  capa SCL, el doble recorrido de voces de ENV y el destello de la tecla tocada (que repetía el borde de acento) se
  fueron en el mismo pase: 4 recortes medidos, ninguna función perdida.
- **Barrido de UI:** las 196 pantallas × 22 paletas con **0 hallazgos de lint, 0 desalineaciones**, 0 tintas sobre su
  propio color; no aparecieron superposiciones, textos cortados ni elementos fuera de su caja en las pantallas
  afectadas. `tests/scl_test` verifica la geometría del teclado, la de la regla y cuatro toques reales;
  `tests/ui_test` entero vuelve a pasar (18 000+ comprobaciones), incluida la de la reverb que delató la regresión.

**Nada de esto se probó en una FM-1 física.** Sin unidad en este entorno: no se tocó el teclado del instrumento, no se
miró el panel y no se conectó ningún controlador MIDI. El feedback de notas y el golpe de tecla son el renderer
leyendo `voice_t`, ejercitado por el barrido y los tests, no por un dedo. `INSTALL BLOCKED` sigue en pie.

## v1.13.0 — JIANT INSPIRED: LAS ETAPAS DE ENV Y LAS PÁGINAS DE FX QUE NO TENÍAN IMAGEN

**Una versión de presentación, no de DSP.** 1.11.2 → 1.13.0 (`docs/VERSIONING.md`). La línea 1.12.0..1.12.18 ya
está tomada en el historial del repositorio por otros paquetes, así que esta fase —una función nueva, no un parche—
sale como 1.13.0 y no reutiliza ninguno de esos tags. No cambia ningún camino de
audio, ni una tabla, ni un parámetro, ni el guardado: los mismos valores suenan igual. Lo que cambia es lo que la
pantalla dice de ellos.

- **ENV: las cuatro etapas, marcadas sobre la curva.** La página ya dibujaba la envolvente real (ataque lineal,
decaimiento y release recorridos con el mismo `ENV_K` que corre la voz) y desde v1.12 un punto que camina esa
misma recurrencia, así que el punto cae sobre la tinta. Faltaba nombrar los tramos: ahora hay una guía callada en
cada límite, `ATK` `DEC` `SUS` `REL` bajo su propio segmento (con el de la etapa viva en acento) y el punto de
posición donde ya estaba. Todo sale de `P_ATK/P_DEC/P_SUS/P_REL` y de `voice_t.stage/env`: ninguna etapa se
inventa. Vale para ENV y para OP1..OP4 ENV, que comparten el mismo trazado.
- **DLY / DLY 2 / DLY 3: las repeticiones, dibujadas.** Las tres páginas eran cuatro tarjetas sobre un panel vacío
(`GR_NONE`). Ahora cada eco es una barra: `TIME` fija su separación, `FEEDBK` su decaimiento (la cuenta se corta a
−26 dB), `TONE` su color y PING-PONG pone los impares debajo del eje, que es lo que hace el motor con los dos
canales.
- **REVERB: la cola con su amortiguación.** `SIZE` da la longitud, `DAMP` la curvatura real de la caída (no una
recta) y `PRE` el silencio antes de que la sala conteste; la cola son barras, no una cuña, para que el damping se
lea.
- **CHORUS / PHASER / FLANGER: el LFO del modelo.** Dos a cuatro taps según el tipo, `RATE` el período, `DEPTH` el
barrido y `STEREO` la fase entre taps, con interpolación lineal para que la onda no salga escalonada.
- **MASTER: la transferencia del limitador.** Diagonal de unidad, rodilla de `CLIP`, estante de `DUCK` y el pico
estéreo real (`audio_out_peak`) como punto; cuando llega a fondo el punto va en acento.
- **Lo que se reutilizó**: el mismo motor, los mismos parámetros que editan las tarjetas y los mismos `fx_vu` de
  `FX > BUSES`. **Lo que no se tocó**: SCL (sus tres páginas, el círculo, el teclado con grados y los voices ya
  existen desde 6.1), `SEQ > TOOLS` (6.2) y las páginas que sí tenían gráfico. **Cero estado nuevo**: los cuatro
gráficos son funciones de `song.g[]`, `t->p[]`, `voice_t` y `fx_vu[]`; la firma de la página ya los redibuja.
- **El coste, y lo que hubo que quitar para pagarlo.** La imagen AC791N queda en **583 524 B de 583 612** —88 B de
  margen, el más ajustado del árbol— con `.data+.bss` en **92 688 B de 98 304** (sin cambios) y el pool con 8 384 B
  de holgura. El primer enlace se pasó 584 B de XIP: se quitaron los cuatro rótulos que repetían los títulos de las
  tarjetas, la guía punteada de ENV pasó a una línea y la onda del chorus a interpolación. El barrido
  `tests/ui_render` da **196 pantallas × 22 paletas con 0 hallazgos de lint y 0 desalineaciones**.

**Nada de esto se probó en una FM-1 física.** Sin unidad en este entorno: ni transferencia, ni arranque, ni
lectura de flash. `INSTALL BLOCKED` sigue en pie. El emulador corre el mismo C; se reconstruyó para esta versión y
la paridad bit a bit la comprueba la suite, no el oído.

## v1.11.2 — FASE 1/2: LA VENTANA DE RAM QUE LIMITA TODO, CON HOLGURA

**Un parche de memoria, no de sonido.** 1.11.1 → 1.11.2, sin renumerar (`docs/VERSIONING.md`). No cambia
ningún camino de audio, ni una tabla, ni el layout de la UI, ni una compuerta de instalación: los 311
golden renders, el emulador bit a bit contra el build nativo y los 3 129 frames de píxeles quedan
idénticos.

- **La ventana que se quedaba sin aire.** `.data+.bss` tenía **4 160 B libres contra un suelo de 4 096**
  —64 B de margen real— mientras LOWBUF guardaba 1 720 B ociosos por encima de su suelo y POOL 9 248 B
  por encima de los 8 KiB que exige `AGENTS.md`. Tres buffers del editor, de lazo principal y reescritos
  desde su primer byte en cada uso (`ed_out`, `ed_bk_settings`, `ed_bk_buf`), se movieron a esas dos
  ventanas: **92 688 B usados y 5 616 B libres** (+1 456 B, +35 %), margen sobre el suelo de 64 B a
  1 520 B. LOWBUF queda con 1 120 B (suelo 1 024) y POOL con 8 384 B de holgura (suelo 8 KiB).
- **Lo que se auditó y se rechazó, con números.** 274 B de padding en `.bss` (777 símbolos), 128 B de
  constantes idénticas en XIP, este linker es **GNU ld 2.26 sin ICF** y el firmware ya es una sola TU;
  `step_t` mide 15 B exactos, `WT_GEN` ya guarda media onda (6 192 B), `SINE` y `fm6_exp2_tab` ya se
  decodifican desde deltas, y `midi_sel_on` necesita exactamente 4 bits por nota. Nada de eso se tocó
  porque nada de eso se podía demostrar más pequeño sin cambiar el sonido o la UI.
- **Los artefactos.** `felucca-v1.11.2.fwsc` **610 933 B**, sha256
  `7b04f44dd18db254f28d35bd826d34b6c844441e3191d4e8d9288dbdd5ec76f0`; `qg1-emulator-v1.11.2.zip`
  **521 813 B**, sha256 `bbfc322128cdf846ef70d044465f3086cd8f268dfc4f9248f2d3fa5673910dd6`. Imagen
  **581 508 B** con 2 104 B libres; XIP 446 556 B de código + 130 152 B de constantes, sin cambios.
  Construido desde `3820dd8` con el toolchain JieLi `20260730.1` y el SDK `AC79NN_SDK_V1.2.1_2023-12-13`.

**Nada de esto se probó en una FM-1 física.** No hay unidad en este entorno: ni transferencia, ni arranque,
ni lectura de flash, ni recuperación. `INSTALL BLOCKED` sigue en pie.

## v1.11.1 — FASE 9: EL CIERRE INTEGRAL, LA SEGURIDAD AUDITADA Y EL RELEASE REAL

**Un parche sobre la línea 1.11, no un redesign.** 1.11.0 → 1.11.1, sin renumerar y sin saltar números
(`docs/VERSIONING.md`). No cambia el camino de audio, la tabla del panel, el layout de la UI ni una sola
compuerta de instalación.

- **El árbol vuelve a decir su propia versión.** El README anunciaba `v1.8.6` y el instalador citaba
  `v3.1.1` y `v2.9.7`, paquetes de una numeración que esta línea no construye; ahora el número sale de
  `FELUCCA_VERSION` y ningún texto público inventa otro. `docs/VALIDATION_MATRIX.md` dejó de declarar
  "current release v1.6.0".
- **Se fue lo que ya no era el árbol.** Un `gmon.out` de 427 KiB en la raíz y un
  `web/emu/manifest.json` commiteado que era el registro de build de **v2.7.3** (1 112 286 B, otro commit).
  El registro real del emulador es `release/emu/manifest.json` y `site/emulator/manifest.json`, generados
  desde el build; `coherence_check` compara el suyo con el build record.
- **Un nombre que no era el de la parte.** `tools/fm1_probe.py` llamaba `P25Q80H-2` a la UCUN; la
  allowlist dice `UC25HQ80` (JEDEC `0xB36014`). Un nombre inventado en una herramienta de flash es
  exactamente el tipo de detalle que un informe de instalación no debe arrastrar.
- **Los golden renders del número.** Splash y about dibujan la versión: 48 frames de 3 129 cambiaron y se
  regeneraron con `tests/ui_pixels.py --update`. Verificado después: 3 129 idénticos.

- **El emulador del sitio era de otro árbol.** Al verificar la publicación real, la página raíz decía
  v1.11.1 pero servía el WASM de **v1.12.18** (1 299 656 B, otro commit): el paso de CI que elige "el release
  más nuevo" ordenaba por número de versión, y 1.12.18 —publicada antes, en la numeración vieja— ganaba a
  1.11.1. Ahora ordena por `created`, la misma clave que `make_site.py`, así que la selección y la página no
  pueden discrepar; y `make_site.py` **se niega a publicar** un release cuyo emulador nombre otra versión,
  de modo que un fallo así detiene el deploy en vez de salir al aire. Comprobado con un manifiesto falso
  (v1.12.18): exit 1, sitio no escrito.

**La auditoría de seguridad, sin relajar nada.** Se revisaron y volvieron a probar: SHA-256 + tamaño del
paquete contra su manifiesto antes de habilitar INSTALL; la identificación real del chip con `0x12` en la
misma sesión; la allowlist de dos partes de 1 MiB (`0x856014`, `0xB36014`) y el rechazo de las cinco partes
conocidas pero no validadas para escritura; la ventana del loader `0x4000–0x92FFF` y el marcador
`FELUCCA-LOADER-1`; el V16 `FM-1_016` como destino de restauración y nunca como contenedor (su área de app
termina en `0xA8071`); el "Verify only" que solo manda un frame de identidad; backup y restauración por
objeto; y el rechazo de paquetes truncados, sin fin de lista, con otra clave de chip o con la app fuera de
la imagen. No se añadió ningún bypass, no se eliminó ningún mecanismo de recuperación y el bootloader se
sigue sin escribir.

**Lo medido.** Imagen **581 508 B** y **2 104 B libres** (suelo 2 048); RAM 94 144 de 98 304 (**4 160 B
libres**, suelo 4 096); pool 311 256 B con 9 248 de holgura; XIP 446 556 B de código + 130 152 B de
constantes; loader 7 777 B. Es **idéntico a v1.11.0**: el parche no costó un byte. El emulador se
reconstruyó con emcc 6.0.11 (**1 316 630 B**, sha256 `e417d568…`) y `target_budget` sigue en verde, con
`BLOCK_PATH` al **−27 %** de su presupuesto.

**Los artefactos.** `felucca-v1.11.1.fwsc` **610 933 B**, sha256
`cae3e5a43b3904722e7f3a46cea88fd2627d8f1aa30dd14b4ca6990a47a231e9`; `qg1-emulator-v1.11.1.zip`
**521 811 B**, sha256 `0c0588871b98fec1982abbcb2d5f4cbd08e543665490e6e4b09f2486859e1752`; el manifiesto, el
build record y `SHA256SUMS` van al lado. Construido desde el árbol de este release —el commit exacto y los hashes de app, loader y paquete están en
`release/build-manifest-v1.11.1.json`— con el toolchain JieLi `20260730.1` y el SDK
`AC79NN_SDK_V1.2.1_2023-12-13` (los tres archivos del SDK verificados contra su pin).

**Las pruebas.** La suite completa (`tests/run_tests.sh`, con el paquete real) terminó en **ALL HOST TESTS
PASSED: 6 514 comprobaciones `ok`, 0 fallos**, con ASan/UBSan, los 3 129 golden frames y el lint de alineación.
La suite salta el emulador porque busca `emcc` en el PATH; se corrió aparte con emsdk 6.0.11 y dio
`emu: all ok`, con la canción pesada **bit a bit** contra el build nativo (88 200 frames) y 24,9 ms por
segundo de audio. Aparte: instalador CLI, preflight, chip, firma, restauración, límites y fallos de paquete,
backup web, coherencia, release set y sitio, todos en verde.

**Nada de esto se probó en una FM-1 física.** Ni transferencia, ni arranque, ni lectura de flash, ni
recuperación. El informe completo, con la clase de cada medición y lo que queda pendiente, es
`docs/FASE9_CIERRE_2026-11-24.md`.

## v1.11.0 — FASE 8: LA PANTALLA EN PALABRAS, COMPLETA; Y UNA AUDITORÍA CON PRUEBAS

**El lector de pantalla (issue #105) cubre lo que le faltaba.** Hasta la 1.10 solo se decía la pantalla, la fila
de MENU y el valor de las tarjetas de HOME. Ahora:

- **Los valores de cualquier página**, no solo HOME: la línea que ya existía se pide con `page_desc()` (lo mismo
  que dibujan las tarjetas y leen los encoders), así que EDIT, SEQ, FX, SCL y el resto dicen `CUTOFF 96` igual
  que HOME decía `LEVEL 96`. Se dice cuando el giro lleva ~120 ms quieto, nunca un mensaje por paso.
- **La fila de las listas, con su lugar**: `PATTERN 5 OF 40` en SEQ > PHRASES y `STEP 7 OF 16` en el cursor del
  secuenciador, dichas al moverse y otra vez cuando el lector pregunta WHERE. El nombre del patrón se sigue
  diciendo entero al cargarlo (`LOADED 03 NIGHT BASS`); repetirlo en la fila costaba 96 B de un slot que tenía 40.
- **WHERE vuelve a decir la página y la fila** en cualquier pantalla, no solo en HOME y MENU.
- **Las pronunciaciones, publicadas**: `firmware/words.tsv` (60 abreviaturas que la pantalla muestra de verdad,
  comprobadas contra `params.c`), `tools/gen_words.py` las convierte en el JSON que pide el protocolo, lo nombra
  con la huella de su propio contenido y lo publica en el sitio (`site/sr/w/2ab0d08f.json`). El HELLO del
  instrumento lleva ese enlace exacto (`ANN_WORDS_URL`), y `gen_words.py --check` falla si los dos dejan de
  coincidir o si el nombre + el enlace no caben en un frame.
- **El emulador habla, por fin.** La página del emulador compilaba con `FELUCCA_ANNOUNCE` en 0 (su unidad no
  incluía `announce.c`), así que el dispositivo del navegador nunca decía nada. Ahora hay un panel "Screen
  reader" con su casilla, un botón "Read the whole screen" y dos regiones `aria-live` (una educada y una
  asertiva para los avisos), y los frames van y vuelven por la misma puerta que en el cable: `web_sysex_byte`
  para el HELLO/WHERE del lector y `USB_WIRE_HOOK` en `usb.c` para tomar lo que el aparato contesta.
  `emu_test.mjs` lo mide: silencio antes de HELLO, la respuesta con nombre y enlace, `HOME MAIN`, y WHERE.

**Auditoría y estabilidad.** Se re-corrieron las pruebas de las fases anteriores que cubren lo que se pidió
revisar (voice stealing y polifonía, la nota diferida entre núcleos, las colas MIDI y el soak), y la suite
completa quedó en verde. Los dos defectos que aparecieron estaban en el camino del lector y son los dos
arreglados arriba: el emulador sin `announce.c`, y un HELLO que podía cortar el enlace de palabras a media URL.

**Lo que se midió y lo que no cupo.** Imagen **581 508 B**, **2 104 B libres** (suelo 2 048), RAM 4 196 libres.
Entraron el aviso de valores, la fila con su lugar, WHERE y el enlace de palabras; **no** entró el aviso
`QUEUE FULL` en la barra cuando se llena la cola MIDI/SysEx (~60 B, medido, y el slot quedó en 56): queda como
pendiente documentado, con los contadores que ya existen (`midi_in_overflow`) y la fila CPU LOAD de
GLO > MONITOR como diagnóstico de carga. Nada de esto se probó en la FM-1 física.

## v1.10.0 — FASE 7: QUANTUM TUNING, y los mini knobs un pixel más grandes

**Lo que no existía y ahora sí.** La FM-1 no tenía temperamentos: `cents` existía como *detune* de un oscilador
(`cents_inc`) y la escala/chord eran conjuntos de notas, no frecuencias. Ahora hay doce cents por perfil, cinco
temperamentos de fábrica y tres ranuras de usuario.

- **SCL > TUNE**: una página nueva en la familia SCL. El círculo de las doce notas con la desviación de cada una
  dibujada como un radio (hacia fuera, sostenida; hacia dentro, bemol), y a la derecha CENTS del nota que se
  edita, su barra alrededor del cero, NOTE, REF y el estado de la ranura (FACTORY / STORED / EDITED).
- **Cuatro knobs**: PROFILE (EQUAL JUST PYTHAG MEAN WERCK USER 1..3), NOTE, CENTS (±99) y REF (el perfil entero,
  A 440 → A 432 es -32). Tocar una nota del círculo la elige; tocar el centro vuelve a EQUAL, que también está a
  un click en PROFILE.
- **Guardar**: USER 1..3 guardan lo que se edita en ellas y se escriben en el objeto de settings dos segundos
  después del último giro (un write por gesto, no uno por detent). Un slot de fábrica no se sobrescribe: se
  edita, suena, y queda marcado `* EDITED`.
- **Dónde se aplica**: en `tune_inc()`, donde el pitch en 1/16 de semitono se vuelve incremento de fase, y dentro
  de `cents_inc()` para los motores que ya detunean en cents. La nota sale del propio pitch (`(p16 >> 4) % 12`), así
  que una nota transportada, una octava arriba o el segundo oscilador desafinado leen su propia clase. Con todo a
  cero el incremento es `pitch_inc()` bit a bit: el temperamento estándar no cuesta nada.
- **Precisión medida** (`tests/tune_test.c`, host): el peor error en todo el recorrido del knob es **0,432 cents**
  (la rejilla de 1/16 de semitono es 6,25: sin el segundo término de la expansión el error a 99 cents era 2,8). El
  pitch bend se suma encima y no se come la desviación (50 + 15 medidos). Un registro de settings PER4 importa
  como EQUAL; un byte corrupto se recorta al extremo del knob; un registro con otro magic se rechaza.
- **Mini knobs**: los cuatro del módulo WAVE de las pantallas de edición pasan de r=8 a r=9 (26 px de paso: 8 px
  de aire entre aros, 13 px hasta los bordes del módulo). Nada se mueve ni se toca.

**Lo que se pagó y con qué se pagó.** La página y el modelo costaban 2 032 B de XIP y el suelo ya estaba 488 B por
debajo. El espacio vino de `noinline` **en la fuente** de los dibujantes de página (117 funciones `graph_*`/`gw_*`/
`draw_*` de los `ui_*.c`): `draw_graph` los absorbía todos en sí mismo (51 228 B) y ahora los llama. Es lo que el
viaje por IR no conseguía aplicar. Resultado: **imagen 581 156 B, 2 456 B libres** (suelo 2 048) y **RAM 4 160 B
libres** (suelo 4 096), con `target_budget` en 0 líneas fuera (DRUM_PATH 1 155 de 1 153, dentro del 10 %).

## v1.9.4 — 1 284 B de vuelta en el slot de aplicación

El suelo de XIP llevaba rojo desde v1.9.0. Esta pasada devuelve **1 284 B** sin quitar ninguna función y sin
tocar un píxel ni una muestra: la imagen pasa de **583 336 a 582 052 B** y el espacio libre de **276 a 1 560 B**
(faltan 488 B para el suelo de 2 048).

**Lo que se encontró midiendo, no leyendo.**

| palanca | resultado |
|---|---|
| compilar el único TU directo a `-Oz` en vez del viaje por IR (`size_fns.py`, `minsize`+`noinline`) | **−1 180 B**: el viaje por IR compila código sin optimizar primero y sale 1 180 B más grande (583 232 frente a 582 052 en el mismo árbol). Los presupuestos de audio siguen dentro: `tests/target_budget.py`, 0 líneas fuera |
| `-fdata-sections` (con `--gc-sections` ya activo) | −8 B y ningún símbolo muerto que recoger |
| `-fno-unwind-tables -fno-asynchronous-unwind-tables` | 0 B (ya era el comportamiento de `-Oz`) |
| `gw_ring_tab` y `gw_ring_clip`: el mismo bucle de 24 segmentos dos veces, con `cv_line` y `sys_line` | **−96 B**: un solo bucle `gw_ring`, `noinline`, con la primitiva de línea como parámetro; los píxeles son los mismos |

**Lo que se midió y NO se adoptó**, porque el audio lo paga: `-fno-inline` global da −9 072 B pero deja
`DRUM_PATH` a +72 % y `analog_render` con 20 divisiones en bucle; `-mllvm -inline-threshold=2/3` da −5 008 B y
rompe `dx_run` (+247 %) y `lofi_render` (+109 %); `minsize` sobre los motores cuesta +112 B. La única forma de
recuperar esos 9 KB sin tocar el audio es anotar `noinline` en el código frío *a nivel de fuente* (el viaje por IR
no lo consigue: con las 1 350 anotaciones puestas el enlace sale igual de grande), y eso es una obra de
herramientas de compilación, no de esta pasada.

**Estado de los gates.** `target_budget`: 0 líneas fuera (DRUM_PATH 1 153 de 1 153). `ui_test`: todo en verde.
`resource_map`: RAM 4 336 libres, POOL 9 248, LOWBUF 1 720, NOINIT 124. El suelo de XIP sigue rojo por **488 B**,
con la aritmética delante: el slot no puede crecer (`APP_SLOT` ya absorbe los 2 048 B de holgura de la región y
quedan 725 B hasta `0x8F000`), y no queda código ni constante muerta que recoger.

## v1.9.3 — el A/B manual de HOME, retirado

El "EDIT mantenido para aparcar, EDIT tocado para intercambiar" que HOME prometía no era un camino: era un
bloque que se quedó sin puerta. EDIT es una capa **SET** (`ui_layer.c`): su mapa se abre con la tecla, y el
bloque de HOME, que se saltaba con `ui.layer`, no volvía a mirar cuando el mapa ya estaba arriba.

**Medido antes de decidir** (`tests/ui_test.c`, `test_home_edit_is_the_layer`, sobre el código que había): con
EDIT mantenido en HOME el bloque **sí** llegaba a correr un frame, y hacía las dos cosas a la vez — aparcaba
(`SOUND A STORED`), intercambiaba (`SOUND B`) **y** el mapa de EDIT subía igualmente. Un toque, en cambio, se lo
quedaba la capa y acababa en la página de EDIT. Es decir: ni era alcanzable como se describía, ni era inocuo lo
que sí corría.

**Decisión: retirarlo.** Hacerlo alcanzable otra vez significa quitarle el mapa de EDIT a HOME, que es la página
cuyos cuatro mandos son los del motor, para recuperar un aparcado manual que el A/B que existe ya no necesita:
**PRESET COMPARE** (capa de EDIT, tecla **A3**) tiene los dos lados siempre puestos — uno en la pista y otro en el
slot, el preset armado en cada carga, guardado, recall y UNDO — así que "probar presets y volver" ya es una tecla
cada vez, sin preparar nada y sin poder perder nada.

**Lo que se fue**: el bloque de HOME en `ui_input.c`, `ab_store`, `ab_side` y el byte `used` del slot; el
comentario de `ui.c` dice ahora qué queda y por qué. **Lo que queda**: `ab_swap`, que es el primitivo que usa
`pc_compare`, y la tecla A3. La imagen baja 176 B (583 512 → 583 336).

**Pruebas** (`tests/ui_test.c`, tres checks nuevos): EDIT mantenido en HOME abre el mapa y **nunca** dice
`SOUND A STORED` / `SOUND A` / `SOUND B` / `NOTHING TO COMPARE`, con el sonido intacto; la tecla A3 sigue
intercambiando preset y edición, una vez cada una; y un toque de EDIT en HOME abre la página de EDIT sin tocar el
sonido. Los tres fallan contra el código retirado (el primero y el tercero, medidos).

## v1.9.2 — el MIDI Learn que sobrevive al apagado

Fase 6/9: el MIDI Learn, auditado antes de tocarlo y completado con lo que el slot de aplicación permite pagar.

**Lo que había, revisado antes de empezar.** `midi_control.c` (QG-1 1.7): ocho enlaces `{cc, param}` en RAM, CC 119
arma un parámetro del motor de la pista del canal y el siguiente CC se enlaza, CC 118 lo olvida todo. Funcionaba,
pero **se perdía en cada apagado**, no se veía en ningún sitio, un CC que ya era de otro parámetro se lo quitaba en
silencio, no llegaba a las macros y no tenía perfiles ni forma de deshacer.

**Lo que se construyó.** El mapa es ahora **ocho enlaces de dos bytes en `favorites.factory[15][0..15]`**, bytes que
ningún motor usa y que valen 0 en todos los registros de ajustes anteriores: un registro viejo simplemente no tiene
mapa, así que **no hay formato nuevo ni migración** y no se toca ningún preset ni dato de fábrica. El byte 0 guarda
`CC + 1` (0 = libre) y el 1 el id del parámetro (o `G_MAC1 + m` para una macro). Al leerlo, un id que ese motor no
tiene **se ignora**: un byte corrupto no puede llegar a una voz. Cada cambio escribe los ajustes por la vía de
siempre (`settings_save`), que difiere la escritura hasta que el transporte está parado.

**Interfaz.** CC 119 arma un parámetro, **CC 111 una macro** (0..3 = M1..M4) — el CC enlazado mueve la macro como su
página —, CC 118 borra el mapa. El pie dice qué ha pasado, con el CC: `CC20 BOUND`, `CC20 TAKEN` (el CC era de otro
parámetro y se lo ha llevado), `CC20 ALSO STD` (pisa un CC del mapa estándar), `MAP NO ROOM`, `MAP CLEARED`.

**Lo que se midió y no cupo.** La fase completa —un perfil guardado aparte (CC116/115), deshacer/restaurar (CC117),
volcado por consola y una página propia del mapa — costaba **~2,2 KB** de XIP y el slot tenía **444 B** libres: la
imagen no enlazaba (se quedaba 1 812 B corta). Se probaron y se descartaron, con medida: `-fdata-sections` (+4 B),
mover dibujantes fríos a `.ram_text` (el `AT > XIP` de `app.ld` deja la copia en el mismo sitio: 0 B), quitar el
kerning (prohibido por `tests/text_spacing_test.py`, que exige ≤ 0,25 px) y `FELUCCA_SIZE=0` (864 B libres, pero
todo el DSP a `-Oz`: no paga). El mapa de flash tiene además solo 725 B hasta el final de su región (`0x8F000`).

**Pruebas (host x86-64, `tests/midi_control_test.c`, seis checks nuevos).** Dos CCs enlazados a ATK y PAN que mueven
cada uno lo suyo; un CC que era de otro parámetro se lo lleva una sola vez y el pie dice TAKEN; el mapa viaja en el
registro de ajustes y vuelve igual tras exportar e importar (un apagado); un enlace que nombra un parámetro que el
motor no tiene no se aplica; una macro (CC111 → M1) se enlaza y se mueve 0..127; y dos canales con el mismo CC en un
mismo bloque mueven cada uno el parámetro de su pista.

## v1.9.1 — la perilla que se mueve, grabada sobre la automatización que ya había

Fase 5/9: el Motion Recorder, auditado y completado donde cabía, sin un segundo sistema de automatización.

**Lo que había, revisado antes de empezar.** `motion.c` (64 registros por proyecto, `motion_store_t`: cabecera
`count`/`on`/`rsv[2]` y 260 B en total), dos tipos de registro (AUTO, que se mantiene, y LOCK, de un solo paso),
captura ya cuantizada al paso (`motion_capture`), reproducción en `motion_step`, la lista AUTO LIST (`ui_events.c`)
para editar y borrar, y `motion_sound_loaded` para no arrastrar curvas al cambiar de motor. Nada de eso se duplica:
esta fase escribe sobre ello.

**La rejilla.** Una toma ya caía en el paso en que estaba el transporte; ahora cae en el paso de su **rejilla**
(1, 2 o 4 pasos, por pista): `motion_res`, `motion_set_res`, `motion_res_steps`, y el redondeo dentro de
`motion_capture`. Se guarda en los **dos bits ya reservados** de la cabecera (`motion.rsv[0]`, dos bits por pista):
cero es la rejilla de un paso, así que **todos los proyectos antiguos se leen igual, sin migración y sin formato
nuevo**, y `project.c` ya guardaba esos cuatro bytes.

**El movimiento, dibujado.** La página AUTOMATION gana un gráfico (`ui_graph.c` → `graph_motion`): el nombre del
parámetro, `GRID n`, y la curva que el recorder tiene para él, sostenida entre registros sobre el rango real del
parámetro. KNOB 2 gira la rejilla, KNOB 3 elige el parámetro que se dibuja (los que la pista tiene grabados; con
ninguno, la página toma el primero que encuentre, para que el movimiento se vea sin tocar nada), KNOB 4 sigue siendo
CLEAR con su confirmación de siempre — los checks que ya existían siguen pasando sin cambios.

**El overdub.** Una toma **se suma** a la curva que encuentra: los registros de otros pasos, los LOCK (que son del
paso, no de la toma) y los de otros parámetros quedan intactos; el mismo paso se reemplaza a sí mismo. Es lo que el
recorder hacía, ahora escrito y probado.

**Lo que se midió y no cupo.** Un modo de toma REPLACE (borrar la curva del parámetro una vez por PLAY, con un
bitmap de 6 × 16 B) se llegó a implementar y a probar: costaba ~400 B de código y dejaba el slot de aplicación en
**28 B libres**. Se retiró: el byte reservado `motion.rsv[1]` sigue libre para cuando la fase de tamaño devuelva
espacio, y el comportamiento es el de siempre (overdub). Queda anotado, no escondido.

**Pruebas (host x86-64, `tests/ui_test`, cuatro checks nuevos).** La rejilla (un movimiento en el paso 5 con rejilla
2 cae en el 4, con rejilla 4 en el 8; el parámetro y el paso no se pierden), el overdub (cinco registros antes y
después de una toma: nada se va, el mismo paso se reemplaza), la página (KNOB 2 recorre 1 → 2 → 4 y vuelve, KNOB 3
elige el parámetro grabado, un frame con el gráfico no falla, KNOB 4 deja CLEAR en pie), y el caso extenso: 200
movimientos en una pasada dejan los registros dentro de los 64 que caben y suenan con lo que se guardó.

## v1.9.0 — el preset guardado contra la edición, una tecla cada vez

Fase 4/9: comparación real en el instrumento, sin duplicar el A/B que ya existía ni un solo preset.

**Lo que había, revisado antes de empezar.** En Web Studio no hay ningún A/B de presets: los `.js` de `web/` solo
comparan paquetes y huellas (`web/*.js`), así que no había nada que no duplicar allí. En el instrumento sí había un
A/B manual: en HOME, EDIT mantenido aparca el sonido (`ab_store`), EDIT tocado lo intercambia (`ab_swap`), con
`ab_snd`/`ab_side` en `ui.c` y el intercambio seguro a través de `motion_guard`/`motion_unguard`/`motion_rebase`.
Ese A/B **se reutiliza tal cual**: lo nuevo es la referencia automática al preset, no un segundo mecanismo.

**Hallazgo al probarlo.** El toque de EDIT en HOME que el A/B manual esperaba no llega a su bloque: la maquinaria
de capas se queda el toque (el `ui_test` lo enseña: tras el toque el instrumento está en la página de EDIT y el pie
dice `HOLD [EDIT] QUICK`, no `SOUND A`). El camino llevaba tiempo inalcanzable desde el panel. Por eso el control
nuevo vive donde el toque sí llega: **en la capa de EDIT**, sin tocar el bloque de HOME (quitarlo de ahí tampoco
era el encargo, y el A/B manual sigue donde estaba).

**El control.** EDIT mantenido abre su capa; la tercera tecla blanca, **A3** (F3 INIT, G3 RECALL, A3 A/B), compara.
Su celda dice `A/B`, y `PRESET` mientras suena el lado del preset. Una pulsación pone el preset en la pista y la
edición en el slot, la siguiente devuelve la edición: las dos partes existen siempre (una en la pista, otra en el
slot), así que pulsar de más no puede perder nada y el ISR nunca ve medio sonido (el intercambio es `ab_swap`).

**La referencia.** `snd_clean()` (core.h) la toma sola cada vez que un sonido pasa a ser el de la pista: cargar un
preset de fábrica, guardar uno de usuario, recordar un proyecto o una sección, un UNDO; y en el arranque, la ruta
`snd_first` de `ui_notices`. Es un único slot de RAM (`pc_orig`, ~600 B, en `.lowbuf` desde esta versión: ningún
ISR lo lee). **No se duplica ningún preset en flash y no cambia ningún formato**: es el mismo `track_t` que ya
había, en RAM, y solo mientras el instrumento está encendido.

**Qué viaja con el sonido.** Los valores, la matriz de modulación, el motor (`eng_req`), el número de preset y —en
FM6— el parche (`fm6_patch`/`fm6_set_patch`/`fm6_adopt`, que el A/B manual tampoco copiaba antes): un sonido FM6 es
su parche tanto como sus valores, así que comparar sin él habría comparado dos veces el mismo motor.

**Indicadores.** El pie y HOME siguen la regla que ya existía: `nombre A` cuando suena el preset tal cual se cargó,
`nombre*` (la estrella de SOUND EDITED) cuando suena la edición. Si se edita mientras suena el lado del preset, ese
lado pasa a ser una variante y el indicador deja de decir `A` — sin mentir sobre lo que se oye.

**Pruebas (host x86-64, `tests/ui_test`, cinco checks nuevos).** Valores (una tecla pone el preset y la siguiente
devuelve la edición, valor por valor, comparando la tabla entera); motor (ANALOG ↔ LOFI en los dos sentidos);
FM6 (parche y valores cambian de lado juntos); una pista sin referencia propia no se compara por error; y la tecla
de verdad (EDIT mantenido, A3: la capa, el mensaje `PRESET (A)`, y la edición de vuelta intacta). Suite completa:
todo en verde.

**Píxeles.** 128 fotogramas cambian: 48 por el texto de versión (about / about_rec / splash en cada estilo y
paleta) y 80 por la celda nueva de la capa de EDIT (cada paleta y estilo). 0 hallazgos de lint, 0 alineaciones.

**Presupuesto (medido en el enlace, `tools/resource_map.py`).** Imagen **582 300 B de 583 612** (1 312 B libres);
RAM 93 976 de 98 304 (4 328 libres); pool 9 248 libres; LOWBUF 31 052 de 32 768 (1 716 libres). La RAM vuelve a
estar por encima de su suelo (4 096) gracias a mover `pc_orig` a `.lowbuf`; **el suelo de XIP (2 048 B libres) no
se cumple: faltan 736 B**. La fase anterior dejó 2 100 B y esta función cuesta ~790 B de imagen (728 B de código
medidos símbolo a símbolo más 60 B de constantes); con `-Oz` + LTO ya en uso no queda margen de banderas. Queda
dicho, no escondido, y es la deuda a pagar en la próxima fase de tamaño.

**Límite.** Todo lo anterior es host x86-64 y emulador. No hay ninguna medida hecha en la FM-1 física: escribir en
la unidad está prohibido en este repositorio.

## v1.8.9 — los buses se duermen cuando ya están mudos

Fase 3/9: DSP y audio. El perfil (gprof sobre `tests/fx_bench`, host x86-64) ponía `fx_buses` al 24 % del bloque y
`rev_room` solo al 22 %: los tres buses —coro, delay, reverb— trabajaban cada bloque aunque no hubiera nada que
enviarles, con su entrada exactamente a cero.

**Lo que ya estaba bien y no se tocó.** Las pistas sin voz no cuestan nada (`mix_part` sale antes del mezclador),
una pista seca no paga los envíos (`if (c | d | r)`), el reparto 0/1 va por el coste medido de cada parte
(`mc_tk`, `mc_fx_tk`) y `beat_samples` ya cacheaba su división. El escaneo de envíos por bloque ya decía cuándo no
se envía nada (`any`, los tres picos): era el único dato que faltaba para no procesar.

**El cambio.** `fx_gate` ya sabe cuándo ha dejado los buses a cero y cuánto lleva sin un solo envío; de ahí sale
`fxg_shut` (gate a 0 y 8 s sin envío). `fx_buses` lo comprueba con `any` y, si se cumple, llama a `fx_sleep`, que
pone el wet a cero y avanza las posiciones y la fase del LFO: **cada muestra que cubre el sueño ya iba a salir a
cero** (el gate la multiplicaba por cero). Las líneas se dejan como están —el gate las había dejado en −54 dB o
menos y vuelve a entrar desde 0, como siempre— y al despertar el bus arranca desde el silencio que ya sonaba. Un
envío, CLOUD en FREEZE (su gate queda abierto) o un cambio de modelo despiertan: el cambio de modelo se resuelve
dentro de `fx_sleep` (limpiar y tomar el nuevo), porque dormido la salida es cero de cualquier forma y no hay
crossfade que oír.

**Medido (host x86-64, `cc -O2`, `tests/fx_bench`, mejor de 5, ns por muestra).**

| escena | antes | después |
|---|---|---|
| idle: los buses armados, nada sonando | 77,3 | **36,4** (−53 %) |
| pistas secas (envíos 0) | 119,4 | **96,9** (−19 %) |
| los tres buses alimentados | 122,1 | 119,3 (sin cambio) |
| buses alimentados, CHORUS en FLANGER | 116,4 | 112,6 (sin cambio) |
| seis partes, cuatro notas cada una | 137,0 | 132,4 (sin cambio) |

**El sonido, comprobado.** `tests/regress` con los renders dorados: **311 renders, 0 cambiados, 0 fallos de salud,
0 de voces/routing, 0 de presupuesto de CPU** — cada motor × preset de fábrica, los modos de voz, los envíos, la
mezcla de 4 pistas y el SLICER, muestra a muestra iguales. `reverb_test` (32 comprobaciones: modelos, cambio de
modelo en marcha, colas, train de ecos, coste, disparo por fuera de rango), `dly_echo_test`, `six_track_test`,
`six_track_live_test`, `fx_meter_test`, `audio_test`, `eq_state_test`, `poly_stress_test` (12/12, nada denegado
con robo posible) y `audio_stress`: p99 180,8 µs de los 725 de presupuesto del bloque, 0 % por encima, sin muestras
no finitas. Barrido de UI: 3 129 tomas (48 de ellas por el texto de la versión), 0 lint, 0 alineaciones.

**Lo que se midió y no se tocó.** `master_out` (12 % del perfil) es dos DC-blocks, el leveler, el limitador y dos
softclips por muestra: todo él es el contrato de salida y no hay nada redundante que quitar. El reparto entre
cores queda como está: `mc_split` ya elige por coste medido. Y ningún bus con envío baja nada: no hay nada que
dormir mientras suenan.

**Presupuesto.** El XIP es el recurso que aprieta: el cambio entra con la condición en un byte que pone el gate y
el trabajo en una función fuera de línea (`fx_buses` va inlineada dos veces, flash y RAM), y el app slot queda en
**2 100 B libres** con el suelo en 2 048.

**Límite declarado.** Nanosegundos de host x86-64 sobre el C del camino de audio; no son ciclos del AC791N ni una
lectura de la FM-1. El ahorro en la unidad no está medido aquí.

## v1.8.8 — el pase de CPU: la música se recorre dos veces de seis, no seis de seis

Fase 2/9: CPU, entrada y sistema. Se midió antes de tocar, se tocó lo que la medida señaló y lo que se midió
neutro se devolvió.

**Lo que la medida encontró.** El perfilado del bucle principal quieto (gprof sobre la escena «pantalla
asentada, sin entrada», host x86-64) ponía el 78 % del tiempo en una sola función: `snd_hash` (core.h), la
huella del sonido de cada pista con la que el aviso SOUND EDITED sabe si el sonido cambió desde la última carga
o guardado. `ui_notices` la llamaba **seis veces por llamada de `ui_input`**, y `ui_input` no se llama una vez
por frame: el bucle la vuelve a llamar una y otra vez dentro de su espera de 15 ms (main.c). Con la perilla
quieta, el instrumento recorría las seis tablas de parámetros completas decenas de veces por frame para
llegar siempre al mismo número.

**El arreglo.** Dos de seis, no seis de seis: la pista **seleccionada** (la que dibujan el punto del navegador
y el pie) se hashea en cada llamada, así que un cambio se marca en la misma llamada que lo ve, como antes; las
otras cinco se turnan, una por llamada, y un cambio en ellas se marca dentro de seis llamadas — menos de un
frame en el bucle, y el punto de una pista no seleccionada sólo se dibuja cuando la página muestra esa pista.
Y `snd_hash` va ahora a **dos valores por paso** de FNV (16 bits leídos y combinados; `p[]` está alineado a 2,
no a 4: una lectura de 32 bits sería un acceso desalineado en pi32v2 y una excepción), la mitad de pasos por el
mismo sonido, valor por valor.

**Medido (host x86-64, `cc -O2`, `tests/frame_bench`, 60 000 llamadas, tres corridas).**

| | antes | después |
|---|---|---|
| `ui_input()` sola, pantalla quieta | 2 005 – 2 141 ns | **392 – 441 ns** (−80 %) |
| cuerpo del bucle (input + LEDs + dibujo) | 3 462 – 3 528 ns | **1 714 – 1 748 ns** (−50 %) |

**Lo que se midió y no se tocó.** `tests/isr_bench`, el tick de TIMER5 (una columna de 11, su 595, sus
teclas, cada 11 ticks el frame): **25,3 ns/tick quieto, 26,8 con LEDs encendidos y uno respirando, 28,5 con
una columna de teclas cerrada** (0,03 % del tick de 100 µs en este host). El escaneo ya venía optimizado
(FASE 1 anteriores: el módulo una vez, el pulso de brillo medido con TIMER4, la respiración sin divisiones) y
no hay nada que quitar sin cambiar la tasa de escaneo, el brillo o el debounce: no se tocó. El test de teclas
y LEDs (`tests/input_test.c`) sigue pasando entero.

**Lo que se midió y se devolvió.** Unificar los dos relojes de 250 ms de `autosave_poll` (el aviso de sección
llena y el autoguardado) en un solo recorrido de la música: el bench (`autosave_poll` por frame) da **697–751 ns
antes y 692–708 ns después** — neutro, el compilador ya calculaba una sola firma por tick. Devuelto, sin
commitear: la regla de la fase es no quedarse con lo que no se demuestra.

**Concurrencia y núcleos.** Revisado y sin cambios, con la razón: el bucle de core 1 (`fm1_multicore.h`) gira
sobre la caja de correo y core 0 espera en `fm1_mc_wait` con un tope de 8 ms; pasar el giro a WFE exigiría una
señal SEV desde cada escritura de la caja (audio incluido) y su efecto no es medible en este entorno — no se
inventa. La comprobación de arranque (`fm1_mc_selftest`) sigue siendo la puerta antes de darle audio a core 1.

**Regresión.** Barrido 196 pantallas × 22 paletas: 0 lint, 0 tintas sobre su color, 0 alineaciones fuera de
1 px; **3 129 tomas de píxeles idénticas** a la base (el cambio no dibuja nada distinto). `ui_test` entero,
incluidos los siete checks de SOUND EDITED (el knob marca, guardar limpia, una carga de proyecto es la
referencia, la automatización no es una edición). `ui_flicker_test` y `ui_render --idle` (29 952 px escritos,
0 cambiados) sin cambio.

**Nuevo instrumento.** `tests/frame_bench` (construido por la suite, no ejecutado por ella, como `isr_bench`):
mide `ui_input`, `ui_leds`, `ui_draw`, el cuerpo entero con una tecla pulsada y `autosave_sig`/`autosave_poll`,
para que la próxima fase compare con números.

**Límite declarado.** Son nanosegundos de host x86-64 sobre el C que corre el bucle; no son ciclos del AC791N
ni una lectura de la FM-1. El ahorro en la unidad no está medido aquí.

## v1.8.7 — la tarjeta de presets: una pantalla que parpadeaba, y lo que se midió

Fase 1/9 del ciclo nuevo: una optimización medida, la UI repasada entera y el parpadeo de la pantalla transitoria
de presets, rediseñada como tarjeta Quantum y con pruebas que impiden que el defecto vuelva.

**El parpadeo, encontrado y medido.** La pantalla transitoria de presets (`graph_pop_plate`, 208 × 86 sobre el
panel) tenía **tres** intentos anteriores de arreglo (v1.11 dejó de reutilizar el lienzo de la página, v1.5.15 le
dio su propio lienzo de su tamaño, v1.7.20 la hizo cabalgar el blit del panel para no enviar dos veces las mismas
filas). El defecto que quedaba era otro: con la perilla quieta y la ventana de 1,5 s corriendo, **la tarjeta se
volvía a enviar en cada frame** — 17 888 px, treinta veces por segundo, de píxeles idénticos a los que ya estaban
en el cristal. Un panel que muestra cada escritura eso lo pinta como un parpadeo. Ahora la tarjeta tiene su propia
firma (`graph_pop_sig`: el sonido elegido, la lista, el filtro, la estrella, el estilo) y **se envía una sola vez**;
un cambio de página o cualquier invalidación del panel la vuelve a habilitar. Medido: `--regions` caso A, «el
pop-up: 17 888 px escritos», «un frame después y sin cambios: **0 px**» (antes: 17 888 en cada uno).

**Rediseño.** La transitoria decía el nombre y nada más. Ahora es una tarjeta: cuerpo con degradado (el bisel de
las cajas de operador de FM6 y de las filas de MENU), raíl de acento en la cabecera, y una cabecera con el motor y
la categoría del sonido (**ANALOG KEYS**), su nivel medido como barra (el mismo número que las filas del navegador)
y su sitio en la lista (**6/291**). Debajo, las cinco filas de siempre —dos arriba, la elegida encendida y con su
estrella si es favorita, dos abajo— en 13 px de paso. Misma caja, mismo sitio, un solo envío.

**Regresión.** `ui_flicker_test` tiene un cuarto caso, `browse_pop`: el navegador con la tarjeta arriba en **cada**
frame mientras la perilla gira ocho pasos, medido en los dos sentidos que el instrumento sabe (dentro del frame:
px escritos dos veces; entre frames: un elemento borrado y vuelto en un frame). 0, 0 y 0. Y `--regions` caso A
comprueba ahora, además, que un segundo frame con la tarjeta arriba y nada movido escribe **0 px**: el parpadeo no
puede volver sin que una prueba lo diga. Nueva escena `presets_pop` en el barrido (196 pantallas × 22 paletas).

**Repaso de la UI.** Barrido completo: **196 pantallas × 22 paletas**, 0 de lint, 0 tintas sobre su propio color,
0 medidas de alineación fuera de 1 px (76 sitios declarados), 0 textos cortados nuevos; **3 129 tomas de píxeles**
idénticas a la base (actualizada sólo por la escena nueva). `--idle`: 29 952 px escritos y 0 cambiados, el mismo
piso que v1.8.6 — la tarjeta no añade gasto en reposo. `ui_flicker_test`: las cuatro escenas, 0 hallazgos.

**Lo que se revisó y no se tocó.** Los defectos de las fases anteriores siguen cubiertos por sus pruebas y no se
reabrieron: vúmetro de FX (`tests/fx_meter_test.c`, 3 comprobaciones), solapes de HOME 4/5 (`--regions`), nombres
de preset sobre el MIXER (`--regions` caso A), parpadeo del navegador (`ui_flicker_test` caso `browse`), MORPH y
escenas (`tests/morph_test.c`, escenas `S_SCENES`).

**Numeración.** Progresiva por parche (1.8.6 → 1.8.7), `docs/VERSIONING.md`.

**Límite declarado.** Nada medido en la FM-1 física: son las mismas fuentes en el host x86-64. Los «Issues» de
GitHub no son consultables desde este entorno (sin navegador ni credenciales): el estado de los defectos
reportados se comprobó en el código y en las pruebas que los guardan, no en el rastreador.

## v1.8.6 — la auditoría de cierre: presets, parpadeo, reposo y texto

Fase extra final, sin funciones nuevas: mirar todo lo que las tres fases tocaron y decir lo que se midió.

**Presets.** La biblioteca entera, leída y sonada: **293 presets, 0 en silencio, 0 pasados de nivel, 0
duplicados exactos, 0 nombres repetidos, 0 fuera de rango** (`tests/preset_audit_test.c`, que los pasa por el
motor de verdad). El censo (`tools/preset_audit.py`): PADS 68 · KEYS 58 · TEXTURES 51 · DRUMS 24 · BASS 21 ·
BELLS 21 · ORGANS 18 · LEADS 13 · PLUCKS 12 · ARPS 7; **291 de 293 llevan movimiento** en sus `x[]` y ninguno
se queda sin envíos. Ningún par cae por debajo de la distancia 0,035 (el más cercano es 808 SUB / TRAP 808 a
0,045) y ningún nombre se repite. No se reescribió ningún preset: la identidad de los clásicos es el activo, y
la auditoría no encontró nada que justificara tocarla. Lo que sí se comprueba es que las funciones nuevas no
rompen la carga: `upreset_test`, `preset_slots_test`, `preset_library_test`, `preset_change_order_test` y
`preset_categories_test` en verde.

**Parpadeo y reposo.** `ui_flicker_test` sobre las escenas que más se mueven, 8 pasos de encoder cada una:
**0 px borrados y reescritos, 0 px de banda perdidos, 0 px escritos dos veces**. Y el cuadro quieto:
`ui_render --idle` da **29 952 px escritos y 0 cambiados** en las escenas que no se mueven (tope 33 000: el
piso medido más un 10 %), el mismo número que antes de las tres fases.

**El barrido.** 195 pantallas × 22 paletas: **0 hallazgos de lint, 0 tintas sobre su propio color, 0 medidas
fuera de 1 px**, 3 120 tomas de `ui_pixels` idénticas a su base.

**Limpieza y texto.** La página SCENES separa su pie del borde de la placa; el manual en inglés vuelve a
envolver la línea de controladores que la fase 3 había estirado. `git status` limpio: no se generó ningún
archivo suelto que quedara en el árbol.

**La numeración, ahora progresiva.** De aquí en adelante una fase es **un parche** (1.8.N → 1.8.N+1) y el
minor sólo se mueve al cerrar una serie (`docs/VERSIONING.md`). **No hubo retroceso**: 1.8.3, 1.8.4 y 1.8.5
siguen publicadas, etiquetadas y en la lista del sitio; bajar la línea a 1.7.4 habría sido exactamente el
downgrade que se pidió evitar.

## v1.8.5 — QUANTUM MORPH: un extremo de otro track, y el controlador que lo mueve

**MORPH SCENES ya existía** (LFO > SCENES: cuatro estados del sonido de la pista, una pareja A/B y la posición
continua entre ellos, con slew de 3/127 por cuadro). Lo que faltaba era lo que la propia auditoría del proyecto tenía
abierto: *"MORPH con estados A/B persistentes — el formato de preset no tiene dos estados"*, y mover la posición
desde un controlador en vez de sólo la perilla.

**Un extremo puede ser otra pista (A < T1..T6 / B < T1..T6).** KNOB 4 de la página recorre ahora dieciséis acciones:
las dos capturas del buffer de edición, DIFF y doce `A < Tn` / `B < Tn` que copian *el sonido completo de otra pista*
—sus `p[]` y sus cuatro slots de matriz— dentro de la escena. La escena es una copia, no una referencia: editar esa
pista después no la cambia. Y como el proyecto ya guarda las seis pistas, una pareja hecha así **sobrevive a guardar
y a apagar** sin un byte de almacenamiento nuevo (la imagen crece 1 116 B; el registro de proyecto, que está lleno
hasta el último byte de su objeto de flash, no se toca).

**CC 78 mueve la posición, CC 79 y CC 80 capturan.** El controlador entra por la misma variable que la perilla, así
que la posición sigue pasando por el slew: entre dos bloques de audio nunca llega más de un paso de 127, venga de
donde venga. Los valores fuera de 0..127 se recortan, no dan la vuelta. La captura de un CC es la de la pista del
canal que lo manda.

**La página muestra lo que hace.** LFO > SCENES dibuja el raíl de A a B: la parte recorrida rellena, el marcador de
la posición, los números de escena en los extremos (color de tema para A, acento para B; grises cuando ese extremo
está vacío) y una fila por extremo con su número y `STORED` o `KNOB 4: STORE`. El pie dice lo que un par hace y qué
controladores lo mueven. Un extremo vacío no dibuja relleno y el pie avisa: nada de un deslizador que no mueve nada.

**Lo que no cambia.** Ni motores, ni voces, ni efectos, ni la escala de la posición; los tres tests de MORPH siguen
en verde (21 casos audibles, 6 transiciones sin click, la página y su interpolación) más once comprobaciones nuevas
de esta versión: la copia desde otra pista, que no es una referencia, el recorrido 0 → 127 → 0, el slew del
controlador, el recorte en los extremos y las dos capturas por CC.

## v1.8.4 — FX: el vumetro de DIST y la escala que lo tenía clavado

**El vúmetro del FX pegado arriba con la distorsión al 1 %.** No era la distorsión: era la escala. Las cuatro
tarjetas de FX (DIST, CHORUS, DELAY, REVERB) recortaban su nivel a **7000**, una escala que venía de cuando el
envolvente de la pista era un pico de 0..7000; `fx.c` mide desde v1.9 el `|x|` de la muestra de la pista en **Q15
(0..32767)**. Una nota normal mide **17 638** —252 % de 7000—, así que la barra de DIST llegaba al tope con la
distorsión a cero y el dueño lo leyó como "subir la distorsión un 1 % clava el vúmetro". Comprobado con una sonda
sobre el motor (`DIST 0 → vu 17 638`, `DIST 1 → 16 836`, `DIST 64 → 15 441`): el nivel ni sube con la distorsión.

Corregido a **32767**, la misma escala que los medidores del MIXER y el VU de MASTER; el punto de clip pasa de 6800 a
32 700 (el mismo umbral que el VU de MASTER). La conversión vive ahora en `fx_meter_target()` (core.h) para que la
página y `tests/fx_meter_test.c` no puedan volver a separarse: tres comprobaciones nuevas fijan 0, 17 638 (54 %) y
32 767 (tope, y más allá también tope).

**Análisis del motor, medido.** `tests/eng_bench` da el coste por motor con 8 teclas (host x86-64, por bloque de
32 muestras, sobre el silencio de 5,5 µs): ANALOG 2,7 µs · LOFI 3,1 · DRUM 4,1 · FM6 5,9 · PHASE 6,3 · VOICE 6,5 ·
NOISE 6,6 · ADDTV 6,8 · WHEEL 7,4 · WTABLE 7,5. Seis pistas con el motor más caro suman ~50 µs de los 725 del
presupuesto. `tests/fx_bench` (best of 3): todas las vías alimentadas 135,2 ns/muestra, seco 134,1, flanger 157,9,
**reposo con las vías armadas 119,4** y seis pistas con cuatro notas cada una 203,3. El perfil (`gprof`) del bloque
pone `fx_buses` al 28 %, `mix_block` al 16 %, `track_render` al 12 %, `rev_room` al 9 %.

**Lo que no se cambió, y por qué.** Ninguna optimización del DSP se quedó en esta versión: para tocar el camino de
audio la barra es que los 311 renders golden queden idénticos, y los candidatos que se midieron (saltar el bloque
de vías cuando su entrada y su cola son exactamente cero, fusionar los pases de medición de la reverberación) mueven
posiciones de línea o la fase del LFO del chorus, que sí cambian el sonido al volver la señal. Quedan anotados con su
coste en `docs/OPT_DSP_2026-11-23.md` para que el siguiente intento empiece por ahí en vez de repetir el recorrido.

## v1.8.3 — HOME: el MASTER del MIXER y la batería cargando

**MIXER, sección MASTER (HOME 4/5): los porcentajes se leían encima de los vumetros.** Las barras L y R iban de
x 82 a 214 (132 px) y su porcentaje está alineado a la derecha en x 226: con tres cifras y el signo el número empieza
hacia x 202, así que doce píxeles de barra quedaban debajo del texto en cada fila, y la barra de LEVEL (desde x 72)
llegaba a dos. Ahora las tres barras comparten columna (x 82, 112 px: 194 como máximo) y los números conservan su
franja de 196 a 228. Nada se oculta ni se acorta: los vumetros siguen midiendo lo mismo, el porcentaje se lee entero
y LEVEL conserva su fila.

**La batería cargando era un borrón.** Con USB conectado el icono dibujaba tres celdas y les recortaba tres muescas
de fondo para insinuar el rayo: a 20 x 13 las muescas dejaban las celdas como un bloque con mordiscos y el rayo no se
leía. Ahora, con corriente externa, no se dibujan celdas: el cuerpo mantiene su marco y el rayo se dibuja en tinta
— cabeza arriba a la derecha, caída en diagonal, pie abajo a la izquierda —, tres trazos de 3 a 6 px que se leen a
la distancia del panel. Los cuatro estados de nivel no cambian.

**FPS de HOME: perfilado hecho, un candidato probado y descartado por su propio test.** Con `gprof` sobre HOME 1/5
el cuadro costaba ~90-105 µs (host x86-64) y el 36 % de las muestras estaba en `ux_mix`; el 17 % en los cuatro diales
de la bahía HEARTH. Se les dio firma propia para no repintarlos cuando no cambiaban y el dibujo del panel bajó de
102,7 a 78,8 µs (mediana de cinco series) — pero `ui_flicker_test` cazó el fallo de fondo: `draw_graph` empieza cada
panel con un `cv_begin` que **limpia el lienzo**, así que un widget que se salta su dibujo deja un agujero de 375 px
en la bahía. El cambio se revirtió entero y no hay ganancia de FPS que declarar en esta versión. Se deja escrito en
el código y en `docs/OPT_HOME_2026-11-23.md` para que el siguiente intento no repita el camino: para cachear dentro
del panel hace falta un lienzo persistente, no una firma.

## v1.8.2 — Cierre de ciclo: lo que la web decía y el firmware ya no

**Números públicos contra números medidos.** `tests/preset_library_test.py` cuenta **291 sonidos de fábrica** en
diez motores; la portada decía 283, el `fmhub.json` 287 y el README anunciaba `v1.7.0`. Los tres se corrigen a lo
que el código tiene (291 sonidos, versión 1.8.2). Ninguno de esos números se tocó de la tabla de presets: lo que
estaba mal era la copia.

**Un pendiente que ya estaba resuelto.** La desincronización del punto de ENV con el ADSR dibujado se cerró en
v1.12: el punto se coloca con `env_x_of`, que recorre la misma recurrencia que la curva muestra a muestra en vez de
invertir una recta. La matriz lo daba por abierto; ahora dice dónde y cómo se cerró.

**Auditoría de seguridad (sólo lectura, nada debilitado).** `sign_test` (firma válida, alterada, clave desconocida,
downgrade), `key_custody_test` (la clave nunca se sobreescribe, PKCS#8), `install_test` con sus compuertas,
`preflight_test` sobre el paquete real y `test_pkg_bounds`: todos en verde. No hay claves, tokens ni `.env` en el
repositorio; el único `BEGIN PRIVATE KEY` del árbol es una aserción de test sobre una clave que él mismo genera.

**Limpieza.** Sin artefactos de build, `.o`, `.pyc`, `.log` ni respaldos versionados; sin `TODO`/`FIXME` en el
firmware; `build/` y los worktrees `wt/` no están en el repo. Se conservan las auditorías históricas de `docs/`
como registro, marcando cuál es el estado actual.

