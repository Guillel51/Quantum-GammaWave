# FM-1 — INFORME FINAL DE ESTABILIDAD Y ENTREGA (campaña de 10 fases)

Fecha: 2026-12-28. Commit del árbol: **`feedd094`** (más el de este documento). Versión del árbol: **3.6.8**.
Última release publicada: **v3.6.3**.

## 0. Condición final, en una línea

**El firmware no está establecido como estable.** Hay una instrumentación integrada, medidas reales del ELF y
pruebas verdes en HOST y en CI, y **no hay una sola lectura física**. El watchdog no tiene causa raíz demostrada, y
el build de target está rojo por 78 B en un módulo: mientras eso siga así, la campaña **no se publica**.

---

## 1. Qué se puede afirmar y con qué clase de evidencia

| Afirmación | Clase | Estado |
|---|---|---|
| El firmware enlaza y cabe en la ventana de aplicación | AC791N (CI, ELF) | XIP 580 980 / 584 306, 3 326 B libres |
| El contador de máscara IRQ es único y anidado | HOST + AC791N | `irq_guard`, `irq_pairs`, `irq_cross_tu`, `xip_off` verdes |
| Las 12 voces, 6 pistas, motores, FX y presets siguen ahí | HOST | suites de audio y voz verdes; 319 presets en sus ranuras |
| La página de cuelgue nombra la clase solo con un registro válido | HOST + golden UI | `crash_boot_states` verde, 32 frames mirados a ojo |
| El soak cuenta incidentes sin perder saltos | HOST | `soak_count_test`, 29 comprobaciones |
| El backup es de solo lectura, dos pasadas, SHA-256 | HOST | `chip_test` y `fm1_backup.py` |
| El watchdog tiene causa raíz | **nada** | **no demostrada** |
| El FM-1 no se cuelga | **nada** | **sin evidencia física** |

---

## 2. Causa raíz del watchdog

### 2.1 Lo demostrado

1. **Máscara IRQ contada en un solo lugar.** Un `static` del contador en un encabezado daba una copia por unidad de
   compilación; el par `irq_save`/`irq_restore` dejaba de anidar entre módulos y una lectura de storage dentro de
   una sección volvía a habilitar la interrupción de audio. Corregido, con test que lo reproduce (`irq_cross_tu`:
   el `static` de encabezado es el defecto, dos definiciones no enlazan) y con la puerta `xip_off`.
2. **`fm1_irq_restore` liberaba el nivel completo.** Un handle viejo podía abrir una sección anidada. Corregido:
   libera un nivel; el contador satura en 255 y no envuelve (`irq_restore_test`).
3. **Frontera multicore.** `fm1_mc_max_ticks` se registraba solo en la rama buena; el acuse se hacía sin fijar el
   estado. Corregido (`mc_wait_bound`, `mc_box`, `mc_join`).
4. **UB real en `fm6_note_init`.** `clamp(ol, 0, 127) << 5` con `ol` negativo desplazaba a la izquierda un valor
   negativo: encontrado por `fuzz_proj` con UBSan (−7 y −124). Corregido; 80 000 iteraciones limpias después.
5. **La página de cuelgue nombraba una clase desde un registro sin comprobar** (magic ausente o `emu =
   0xFFFFFFFF`). Corregido; es el cambio que movió 32 frames del golden.

### 2.2 Lo descartado, con la medida que lo descarta

- **El stack de `edit_param` no es el cuelgue.** El marco era 3 608 B; separar `comp_knob`/`shape_knob` lo bajaba,
  pero costaba 46 B de XIP y ponía `ui (the rest)` 8 B sobre su tope. Revertido, medido.
- **La unión de los locales de `edit_param`** (3 608 B) no son los locales de una rama: son las ramas inlineadas.
- **`fm1_top_stack_used` recortado**: +2 B en el ELF. Revertido.
- **`section_store` movido a `song_play.c`**: no compila (orden del build unidad por unidad).
- **El síntoma del propietario** (notas cortas, acordes arpegiados) **no se reprodujo** en HOST.
- **La grabación de audio, el timing del secuenciador y el microtiming** se revisaron: el microtiming es por paso,
  no por nota; no hay defecto demostrable.

### 2.3 Qué evidencia falta

No existe hoy ninguna captura de la unidad del propietario en esta campaña: ni un `0x14`, ni un registro de cuelgue,
ni un backup. **Sin eso no hay causa raíz posible**, solo hipótesis. El diagnóstico está integrado y listo para
recibir esas capturas (§7).

---

## 3. Correcciones de firmware de la campaña

| Commit | Qué | Medida |
|---|---|---|
| `b5a894a0` | máscara IRQ única, D1/D2 | XIP −110 B (graph+seq −38, ui −34, storage −38) |
| `ec41681e` → **revertido** | marcos propios de `comp_knob`/`shape_knob` | +46 B, ui +8 sobre el tope: fuera |
| `2dd007cf` | `clamp` antes del desplazamiento en FM6 | UB cerrado |
| `2379f109` | `cr_stop_class()` pide el magic | 2 FAILED antes, `passed` después |
| `4b3ed0ec` | soak modular, JSONL, clasificación | 29 comprobaciones |
| `804f0193` | tres grupos rojos de la CI | ver §5 |
| `c2507548` | `xip_off` al día con el `extern` | puerta roja desde la fase 1 |
| FASE 10 | `core.h` incluye `<string.h>`: `voices_clear()` llama a `memset()` y el encabezado no lo declaraba; compilaba solo porque el build unido lo alcanza después de un archivo que ya lo incluyó. `tests/fx_meter_test.c` fallaba en clang 23 | `fx_meter_test`: compila y pasa |

## 4. Instrumentación que queda en el firmware

- Registro de cuelgue con magic, clase, vector, pc, rets, sp, psr, stack usado, página, motor, audio.
- Testigo de la máscara en `.noinit`, leído por una función en `.ram_text` antes del barrido de `.bss`.
- Guardia de arranque: `pending`, `crash_rounds`, `boot_safe` (dos vueltas y sube sin pantalla).
- Contador `felucca_dbg` y `fm1_dbg_pack()`.
- Lectura `0x14` por USB-MIDI (`tools/fm1_crash.py`), solo lectura.
- Soak con conteo modular (`tools/fm1_soak.py`).

## 5. Pruebas

HOST, Windows, clang 23 (`tests/run_tests.sh`, `NO_PACKAGE=1`): la corrida completa siguió tras un fallo y llegó al
final de sus secciones; **1 781 comprobaciones `ok`**, 2 grupos rojos (los dos corregidos después: `xip_off` y el
registro partido de `run_tests.sh`) y un archivo de prueba que no compilaba (`fx_meter_test.c`, por el `memset` de
`core.h`; corregido). Las sesiones POSIX (ASan de UI, `ui_test`) se reportan **bloqueadas** en este host por falta
de `<sys/wait.h>`.

CI, Linux (`host tests` de `aa003ecb`): **7 412 `ok`** y **3 grupos rojos**:

1. `UI pixels`: 32 frames `*_crash_hang` (consecuencia de §2.1.5). Referencia re-generada solo para esos nombres,
   previa inspección de `GREY_crash_hang` y `ABYSSAL_crash_hang`.
2. `IRQ CROSS TU`: la prueba pasaba `CC` como `argv[0]`; `run_tests.sh` exporta `CC` con flags. Corregido con
   `shlex.split`.
3. `IRQ DEPTH WITNESS` y `C1 STACK PAINT`: sus registros tenían un `\n` literal y la suite ejecutaba `n python3 ...`.
   Corregido; las dos corren y pasan.

Otras suites ejecutadas en este host: `crash_boot_states`, `crash_stability`, `persistence`, `storage_cut` (40 objetos,
160 cortes), `hang_family`, `mc_box`, `mc_selftest`, `mc_join`, `audio_sup` (55 628 comprobaciones), `chord_voicing`,
`audio_test`, `fuzz_ed` (18 777 frames), `fuzz_proj` (80 000 iteraciones), `irq_guard/priority/restore/depth_boot`,
`irq_pairs`, `chip_test`, `soak_count`, `xip_off`, `irq_cross_tu`, `c1_stack_paint`, `release_due`, `coherence`.

## 6. Recursos (ELF del AC791N de `feedd094`)

| Medida | Valor | Libre | Suelo / reserva |
|---|---|---|---|
| XIP total | 580 980 / 584 306 | 3 326 | suelo 2 304 · reserva 1 024 |
| `.data` + `.bss` | 88 648 / 98 304 | 9 656 | suelo 4 096 |
| POOL | 311 648 / 327 680 | 16 032 | suelo 8 192 |
| LOWBUF | 26 840 / 32 768 | 5 928 | suelo 1 024 |
| NOINIT | 15 652 / 15 696 | **44** | reserva 1 024 → **aviso** |
| RAMTEXT | 3 848 / 5 008 | 1 160 | — |
| Pila más profunda (medida) | 4 288 B | — | pilas de core 1: 7 188 B |

Módulos (XIP / tope):

| módulo | XIP | tope | libre |
|---|---|---|---|
| **core + unattributed** | **60 778** | **60 700** | **−78** |
| ui (the rest) | 132 852 | 132 890 | 38 |
| graph (the pages) | 117 020 | 117 020 | **0** |
| usb + midi | 4 142 | 4 204 | 62 |
| voice + mod | 15 336 | 15 400 | 64 |
| storage + ota | 19 552 | 19 600 | 48 |
| libc | 330 | 334 | 4 |
| engines | 28 026 | 28 300 | 274 |
| fx + slicer | 26 390 | 26 500 | 110 |
| graph + sequencer | 66 784 | 67 200 | 416 |

`margin gate` sobre el mismo ELF: **1 fallo**, y es el mismo módulo (`core + unattributed 60 778 > 60 700`). Las
otras seis ventanas están `ok`; dos llevan aviso (NOINIT 44 B de reserva, XIP 1 022 B de reserva sobre 1 024).

SHA-256 del artefacto medido (`ac791n-feedd094…`):

```
9f3089a69e1fb382f45c48c281aa9bd715ff0f7f2e94b53842890377988f70e4  felucca.elf
41bc227e4ec4f24ba27102ef377f43a0d791cf524704492bb9f973fa77bae280  felucca.bin
a7e868bc6cdc3d55fcc68443904cce0f2e1a1a87b68d4aeb83f092a7827ef4a8  felucca.fwsc
```

## 7. La entrega: por qué no hay release de esta campaña

- **Publicado:** `v3.6.3` (2026-12-28T02:26Z), con `.fwsc`, manifiesto, emulador QG1, `SHA256SUMS` y
  `build-manifest`. `site/firmware/versions.json` nombra 3.6.3 con `felucca-3.6.3.fwsc` de 610 572 B y SHA-256
  `744e332f…`. `v3.6.0`, `v3.6.2` y `v3.5.100` también están publicados con sus artefactos.
- **Verificado hoy, contra los artefactos publicados** (no contra un workflow iniciado):
  `SHA256SUMS` de `v3.6.3` lista `felucca-v3.6.3.fwsc` = `744e332f…cedae3`; `site/firmware/versions.json`
  dice el mismo hash y el mismo tamaño (610 572 B); el manifiesto del paquete repite ese hash y nombra
  **commit `b0428575da59521e5a5d27a254661c05d7a32026`** y versión `v3.6.3`; `felucca.bin` = `69eb1c37…`.
  La release publicada es coherente consigo misma y con el sitio.
- **El árbol:** versión 3.6.8, **sin tag**, 44 commits después de `v3.6.3` (27 tocan firmware). Es decir: **lo
  publicado no es este árbol**, y el `felucca.fwsc` de este árbol (`a7e868bc…`, 610 572 B) no es el de la
  release (`744e332f…`).
- **Bloqueo:** el paso obligatorio `per-module XIP caps` está rojo por 78 B. La política prohíbe publicar con un gate
  obligatorio en rojo, y las instrucciones de esta fase prohíben tocar topes. Las tres salidas, con su coste medido:

 1. **Borrar un campo del registro de cuelgue.** Libera ~40 B; pierde diagnóstico en la pantalla roja.
 2. **Subir el tope de `core + unattributed` de 60 700 a 60 700 + 78.** Cabe: la ventana XIP conserva 3 326 B
    (reserva preventiva 1 022 B). Es una decisión escrita, con medida, en `module_budget.json`.
 3. **Arreglar la atribución y re-basar los topes.** El medidor carga a `core` funciones `noinline` de archivos que
    sí tienen módulo (`seq_step` 4 496 B de `seq.c`, `dx_run_sn` 2 044 B de `drumx_voice.c`): al corregirlo,
    `graph + sequencer` pasa a 71 280 y `fx + slicer` sube. Es el arreglo correcto y es el más caro.

  Ninguna de las tres se tomó: la decisión es del propietario.

## 8. Validación física (pendiente, y preparada)

Ninguna lectura física existe en esta campaña. Nada de lo que sigue se ejecutó.

### 8.1 Matriz

| # | Escenario | Cómo se mide | Evidencia | Estado |
|---|---|---|---|---|
| A | Reposo 10 min tras encendido | sondeo `0x14` cada 60 s | JSONL del soak, `incidents_min` | pendiente |
| B | Reposo tras sesión (recuperación de estado) | sondeo antes/después, sin tocar | JSONL | pendiente |
| C | Reproducción continua 30 min | sondeo + `felucca_dbg` | JSONL | pendiente |
| D | UI (páginas, editor, temas, animaciones) | recorrido guiado + sondeo | notas + JSONL | pendiente |
| E | Cambios de preset (todos los motores) | 50 cambios por motor | JSONL | pendiente |
| F | MIDI IN (notas, CC, clock externo) | secuencia desde un host MIDI | JSONL | pendiente |
| G | Secuenciador (6 pistas, microtiming) | patrón a 120 BPM, 20 min | JSONL | pendiente |
| H | Grabación de audio | grabar y reproducir | JSONL + WAV | pendiente |
| I | Multipista (6 pistas + FX) | todas sonando | JSONL | pendiente |
| J | FX (cada uno, bypass y wet) | recorrido | JSONL | pendiente |
| K | Soak 1 h (reposo/actividad alternos) | sondeo cada 60 s | JSONL | pendiente |
| L | Soak 3 h | sondeo cada 60 s | JSONL | pendiente |
| M | Backup completo 1 MiB | `fm1_backup.py`, dos pasadas | manifiesto `completo` | pendiente |

### 8.2 Cómo se ejecuta (para el propietario, cuando corresponda)

1. `python3 tools/fm1_crash.py --port COMx` — una lectura `0x14` de diagnóstico; no escribe nada.
2. `python3 tools/fm1_soak.py --port COMx --scenario A --minutes 60 --out soak-A.jsonl` — un sondeo por minuto;
   cada fila lleva hora, escenario, `count`, `delta`, `incidents_min` y la clase de fallo.
3. `python3 tools/fm1_soak.py --summary soak-A.jsonl` — incidentes mínimos, ventanas ambiguas y clases.
4. `python3 tools/fm1_backup.py --out backup/` — 1 MiB, dos pasadas, SHA-256, manifiesto `completo` solo si lo prueba.
5. Si aparece una pantalla roja: anotar la hora y leer `0x14` al arrancar. La clase, el vector y la página ya están
   en el registro.

**Regla:** una sesión sin lectura `0x14` al final no cuenta como sesión. Un sondeo que no responde no borra la línea
base; el soak mide todo el hueco y lo marca `exact_time: false`.

## 9. Riesgos y pendientes reales

1. **Sin lecturas físicas no hay estabilidad declarada.** Es el riesgo principal y no se puede cerrar desde aquí.
2. **`core + unattributed` +78 B**: bloquea el release y el `margin gate` (§7).
3. **NOINIT con 44 B** de reserva: es la región más ajustada; dos campos más no caben.
4. **`graph (the pages)` en 0 B y `libc` en 4 B**: cualquier cambio en esos módulos necesita compensar en el mismo
   archivo.
5. **27 commits de firmware sin publicar**: la regla de una release por cambio está rota desde la fase 1.
6. **El síntoma de notas cortas / acordes arpegiados** sigue sin reproducirse y sin explicación.
7. **La CI cancela `host tests` con cada push** (`concurrency: cancel-in-progress`); una corrida solo termina si no
   hay pushes en ~30 min.
8. **Windows no puede correr las sesiones ASan de UI** ni el `ui_test`: eso lo cubre la CI.

## 10. Conclusión

Lo que está **resuelto**: las causas de bloqueo demostrables en software (máscara IRQ, anidamiento, frontera
multicore, UB del operador FM6, clase de cuelgue sin registro), la instrumentación, y el conteo del soak. Lo que
está **medido**: el ELF del AC791N, sus ventanas y su margen. Lo que está **probado**: HOST y CI, con las pruebas
que este host puede correr.

Lo que **no** está resuelto: el watchdog no tiene causa raíz, el target build está 78 B sobre un tope, y el FM-1 no
tiene una sola lectura física en esta campaña. **No se declara estable.**
