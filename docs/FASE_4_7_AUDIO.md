# Fase 4/7 — Audio, buffers, latencia y presupuesto consolidado (2026-12-03)

Medido sobre el ELF de `build/` (clase: **estático, compilador AC791N pi32v2**), más el perfil de CPU de
host x86. **Nada aquí es una medición de la unidad FM-1**: no hay ciclos reales, ni POP, ni latencia
NOTE ON→DAC, ni tiempo de bloque del DMA.

## 4. Presupuesto consolidado por subsistema

| Recurso | Uso | Capacidad | Libre | Reserva que se mantiene |
|---|---|---|---|---|
| XIP (`.text`) | 580 064 B | 584 306 B | **4 242 B** | ideal 4 096 ✔, suelo 2 560 |
| RAM `.data+.bss` (96 KiB) | 91 956 B de `.bss` | 98 304 B | **6 304 B** | suelo 4 KiB ✔ |
| LOWBUF | 31 412 B | 32 768 B | **1 356 B** | sin reserva: es la ventana que primero se llena |
| POOL | 317 664 B (`.pool` 310 496 + pilas del core 1 7 168) | 327 680 B | **10 016 B** | `POOL_END - pool_top` = 0x01C70000 − 0x01C6D8E0, por encima del suelo de 8 KiB ✔ |
| NOINIT | **15 696 B** (`_ni_end` − `_ni_start`) | 15 696 B | **0 B** | ventana exactamente llena: el `ASSERT` del linker pasa por igualdad, sin holgura |
| CPU audio (estático) | BLOCK_PATH 21 451 · DRUM_PATH 1 001 · FM6_PATH 400 | 21 451 / 21 451 (baseline) | +10 % por puerta | 0 % consumido del margen |
| CPU tick | `fm1_timer5_irq` 213 · `t5_key_scan` 1 021 | 500 / 1 021 | — | 0 % del margen |
| CPU host (x86) | instrucciones/muestra sobre 69 presets: min 286, media 1 056, máx 1 574 | — | — | figura de host, no del AC791N |

**Margen de crecimiento reservado**: 4 242 B de XIP, 6 304 B de RAM y 10 016 B de POOL. NOINIT no tiene margen (0 B libres). Esta
fase **no los consume**: no se recuperan funciones nuevas a costa de la reserva.

## 1. Audio y buffers — inventario medido

- Bloques de 32 muestras a 44,1 kHz (≈725 µs por bloque), comprobado por `tests/target_budget.py`.
- Doble buffer de audio con el índice del DMA; `audio.c` cuenta los bloques tarde (`felucca_dbg.late`) —
  ese contador, leído en `GLO > MONITOR` en la unidad, es la única evidencia válida de un pop por
  sobrecarga. Aquí no se puede leer.
- `abuf` 2 048 B y `SINE` 2 050 B residentes; `cv_buf` 59 520 B y los dos buffers de efecto
  (`sl_buf`, `rv_buf`) 32 768 B cada uno en el POOL.
- Sincronización entre núcleos: mailbox no bloqueante; el tick de 10 kHz quedó partido (v2.42.50) para
  poder atribuir su coste.

## 2. Pop, transiciones y DC — estado

Ya en el árbol, anterior a esta fase: el arranque pasa por `voices_boot()` (expansión de tablas antes
del primer bloque), las rampas de mezcla pasan por `ux_mix()` con saturación por canal y el motor de
audio arranca con el buffer en silencio antes de habilitar el DMA.

**Pendiente y no afirmado**: no hay aquí evidencia de que no exista un pop al activar motores, al cambiar
de preset o al mover el volumen maestro. Cada uno de esos casos necesita una captura de la unidad (o del
emulador WASM muestreando la salida) antes de declararlo resuelto; sin eso, esta fase no firma el punto 2.

## 3. Funciones recuperadas

Las recuperaciones que dependían de memoria se hicieron en las fases 2/7 y 3/7 con medición:
`WT_COEF[512]` eliminado (2 048 B, amplitudes derivadas de máscaras residentes), el tick partido en dos
funciones medibles y el bucle de bandas sacado de `wheel_block`. En esta fase **no se recupera ninguna
función nueva**: la reserva de XIP (4 242 B) y la de RAM (6 304 B) quedan intactas para la próxima.

## Lo que esta fase no puede probar

Ciclos reales, POP del códec, latencia NOTE ON→DAC, JEDEC y audio USB. Cualquier afirmación sobre ellos
requiere la FM-1 física, que estas herramientas no tienen.
