# Informe final de estabilidad y publicación — v3.6.9

Fecha: 2026-12-28. Línea: 3.6.x. Línea 3.7.x: no se abrió y no se abre sin autorización expresa.

## 0. Identidad

| qué | valor |
|---|---|
| commit del firmware publicado | `aba0f9cc` (paquete, sitio y manifiestos) construido del commit `1bd05228` |
| tag | `v3.6.9` → objeto de tag `a8b8690e` → commit `aba0f9cc` |
| `main` al cerrar este informe | `180d4fff` (solo documentación posterior; `firmware/` sin cambios) |
| release | v3.6.9, publicada 2026-12-28T16:57:20Z, 5 assets |
| imagen | 580 964 B de 584 306 (XIP), cinco partes |

## 1. Validación física

**No se ejecutó.** No hay unidad conectada a este host, no hay autorización expresa para escribir en el FM-1
y no hay backup verificable de la unidad. Con esa combinación no se flashea: la regla es del propietario y
no se negocia.

Lo que sí está listo para el día que haya unidad, autorización y backup:

1. el candidato con su hash: `felucca-v3.6.9.fwsc`, 610 572 B, y su línea en `SHA256SUMS`;
2. el procedimiento de recuperación documentado en `docs/` (instalador con Verify Only, botón de boot,
   rescate por USB);
3. la compatibilidad declarada por el repositorio: JEDEC `0x856014` (P25Q80H) y `0xB36014` (UC25HQ80), ambos
   de 1 MiB, con allowlist explícita; ninguno de los dos ID se leyó de una unidad física en este host.

No se afirma nada sobre la unidad. Todo lo de abajo es host, CI o lectura de ELF.

## 2. Soak test

**No ejecutado**, por lo mismo: el firmware no está instalado en ninguna unidad y no hay unidad conectada.
No se declara estabilidad física por unos minutos sin fallos, ni por horas de CI.

La matriz que queda preparada para cuando se corra, con lo que hay que registrar en cada corrida:

| eje | qué se registra |
|---|---|
| uptime y watchdog | `uptime_ms` por latido, resets por WDT y su causa |
| loop / TIMER5 / audio / core 1 | contadores de `felucca_dbg` (`halves`, latido, ticks, `fm1_c1_beat`), congelamiento de cada uno |
| DMA | mitades y, cuando exista, el registro de progreso del periférico (§4.3 de la fase 3) |
| IRQ y stack | `/IRQ` de la captura y `stk_used`; `fm1_irq_depth` tras un reset |
| recursos | ventanas del ELF en uso, y `c1stack` / `ustack` / `sstack` de la consola |
| incidents | cada captura nueva: `tools/fm1_crash.py`, sin sobrescribir las anteriores |
| proyecto y storage | ida y vuelta de los cuatro slots, `storage_cut_test` ya cubre los cortes en host |
| matriz | reposo largo, actividad normal, audio, cinco partes, voces, FX, MIDI, secuenciador, grabación, save/load, cambio de engine, UI, ciclos de power |

Ninguno de esos ejes se ejecutó en la unidad.

## 3. Incidentes conocidos (capturas guardadas, no sobrescritas)

| captura | clase | estado |
|---|---|---|
| v3.6.3, reset WDT | cuelgue: bucle, TIMER5 (15 ticks) y audio parados juntos, `VEC FFFFFFFF`, `DBG 0` | **pendiente**: la instrumentación `/IRQ` + `fm1_irq_depth` está en el firmware desde v3.6.6; falta una captura de la unidad con el firmware actual y su sha |
| v3.6.0, `VEC 1` | excepción de CPU: `pc 020591C0` cae en una etiqueta de tabla de saltos (`GJT`), `rets` en `ramp_at +86` al resolverlo contra v3.6.9 | **parcial**: se sabe que es un salto calculado que tomó un dato como dirección; no se sabe qué dato, porque la dirección solo vale contra el ELF de su propio build |

No se propuso ninguna corrección de estos dos incidentes: sin causa demostrada, un cambio es una adivinanza.
Las capturas no se tocaron.

## 4. Clasificación de cada problema del recorrido

| problema | clasificación |
|---|---|
| atribución por módulo del medidor (`core + unattributed` falsamente +78 B) | **resuelto y probado en host**; publicado en v3.6.9 |
| topes por módulo desalineados de la medida real | **resuelto y probado en host**; re-basados con la medida del ELF |
| gate del libro de píxeles (`runner` nombraba Windows) | **resuelto y probado en host**; CI verde |
| test de IRQ pidiendo una función que pasó a alias | **resuelto y probado en host** |
| snapshot de XIP sin reescribir desde v3.6.5 | **resuelto y probado en host**; reescrito desde el ELF |
| `tools/budget.py` lento (35 s) y `dup_code.py` sin terminar | **resuelto y probado en host**: 2,9 s, y 0 B duplicados |
| `storage_cut_test` cortando solo entre operaciones | **resuelto y probado en host**: 600 cortes, también dentro de la página |
| `regress` / golden renders / audio quality / stress live | **resuelto en target build / CI**: verdes en el commit del firmware |
| margen preventivo (ideal de XIP 754 B corto; `graph` +6 B, `core` +26 B) | **pendiente**, con palanca medida (`param_desc_t` 12→8 B, 1 408 B) |
| `edit_param` con marco de 3 608 B | **pendiente**, con la vía nombrada (buffer compartido, no `noinline`) |
| `tools/dup_code.py` en CI | **parcial**: terminado en este host (35 s); falta su lugar en un workflow |
| watchdog #113 y excepción v3.6.0 | **pendiente de hardware** |
| soak y validación física | **pendiente**, sin unidad ni autorización |
| bajar `.noinit` de 44 B libres | **descartado con evidencia**: `panel` y `settings` no pueden salir de `.noinit` porque `FELUCCA_FLASH` puede ser 0 y ahí `.noinit` es la única persistencia |
| reactivar seis partes en el firmware distribuible | **descartado con evidencia**: no entra en XIP y queda en cuarentena |

## 5. Tests corridos y dónde

Host (este equipo): `budget --gate` (0 fallos), `margin_gate` (0 fallos), `xip_gate` (ok), `margin_gate_test`,
`ui_baseline_test` (7 601 cuadros), `irq_guard`, `irq_pairs`, `irq_priority`, `mc_busy`, `mc_wait_bound`,
`audio_supervisor`, `storage_cut_test` (40 objetos, 600 cortes), `storage_test`, `timing_fidelity_test`,
`voice_steal_test`, `note_duration_test`, `seq_dur_test`, `six_parts_quarantine_test`, `coherence_check`,
`make_release --check`, `site_check`.

CI, commit del firmware `1bd05228`: host tests completos con ASan/UBSan, concurrencia `mc_*`, audio quality,
stress live, renders dorados, emulador, target build con `parts 5`, `margin gate: 0 fallo(s)`, package.

No se corrió: `tests/regress.c` (no compila en Windows), la unidad física, el soak.

## 6. Recursos al cerrar

| ventana | libre | piso |
|---|---:|---:|
| XIP | 3 342 | 2 304 (ideal 4 096) |
| POOL | 16 032 | 8 192 |
| RAM | 9 656 | 4 096 |
| LOWBUF | 5 928 | 1 024 |
| NOINIT | 44 | 0 |
| RAMTEXT | 1 160 | — |

Módulos con menos de 100 B de margen: `graph` (+6) y `core + unattributed` (+26). Ningún módulo sobre su
tope; ningún piso, tope ni reserva movido en toda la campaña salvo el re-basado autorizado de v3.6.9.

## 7. Publicación

**La versión publicada es v3.6.9 y ya estaba publicada antes de esta fase.** Verificado en este host y
contra la API:

- 5 assets en la release: `felucca-v3.6.9.fwsc` (610 572 B), su manifiesto (3 105 B),
  `build-manifest-v3.6.9.json` (2 549 B), `qg1-emulator-v3.6.9.zip` (579 649 B), `SHA256SUMS` (51 607 B);
- `make_release --check`: release, sitio, instalador, editor y los dos `SHA256SUMS` describen un solo
  paquete; `coherence: ok — v3.6.9`; `site: all checks passed` sobre el origen vivo;
- el firmware del árbol (`main` = `180d4fff`) es byte a byte el de `aba0f9cc`: la release corresponde al
  mismo binario, y lo único que se agregó después es documentación y dos cambios de herramienta/test;
- no se creó ningún tag nuevo: `v3.6.9` ya existía y `tag and publish` es idempotente.

No se publicó una v3.6.10 porque no hay firmware nuevo que empaquetar. Un número nuevo sin binario nuevo es
un número que miente.

## 8. Limitaciones que quedan escritas

1. Sin unidad física no hay validación ni soak: la estabilidad física no está declarada.
2. El margen preventivo real es el pendiente grande: `param_desc_t` es la única palanca medida que llega.
3. `edit_param` (3 608 B de marco) sigue como está.
4. `NOINIT` con 44 B libres: cualquier testigo nuevo tiene que entrar sacando otro.
5. La causa raíz del watchdog #113 no está demostrada; la próxima captura con el firmware actual dirá si
   murió con la máscara puesta o con el chip detenido.
