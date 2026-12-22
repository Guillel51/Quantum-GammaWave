# Fase 1 — coste por pista y por voz (medido sobre el ELF del corredor)

Estado de este documento: mediciones tomadas del ELF de `30ea6365` (`ac791n-30ea6365…`), la compilación que el
corredor hizo de ese commit. Clase de la medición: **AC791N, estático**. No hay ninguna cifra de la unidad física
en este documento: no se midió ciclos, ni carga por núcleo, ni FPS.

## Memoria, por unidad (`tools/part_cost.py`)

| concepto | bytes | dónde |
|---|---|---|
| `trk` (la estructura de una pista) | 2 008 | RAM |
| `eng_arena` (el estado del motor de una pista) | 1 216 | RAM |
| `comb_buf` (el COMB de una pista) | 1 024 | POOL |
| `vpool` (una voz del pool) | 104 | RAM |
| `slot_arena` (el estado de motor de una voz) | 96 | RAM |

Constantes del árbol: `NPART 5`, `NTRK 5`, `NVOICE 12`, `VPOOLN 17`.

Una pista más cuesta hoy **4 448 B**: 4 248 B de estructuras (RAM) y 200 B de pool.

## Lo que falta para seis pistas, y qué recurso se aprieta primero

`tools/part_cost.py --parts 6`:

```
con 6 partes: RAM .data+.bss 92076 de 98304 (piso 4096), pool 318816 de 327680 (piso 8192), lowbuf 26840 de 32768
entra: quedan 2132 en ram, 672 en pool, 4904 en lowbuf B de margen por encima de los pisos
```

**Entra, y con poco aire.** El límite no es la RAM sino el **POOL**: 672 B por encima de su piso, porque cada pista
pide 1 024 B de `comb_buf` más 200 B de slot. Antes de encender la sexta pista, el trabajo es ese buffer: hacerlo
compartido entre pistas que no usan COMB, o perezoso, es lo único que devuelve kilobytes al pool sin tocar la RAM.

## CPU por motor (`tests/target_budget.py`, coste del bucle por muestra)

| motor / ruta | coste | presupuesto |
|---|---|---|
| FM6 (`fm6_render`) | 301 | 301 |
| WHEEL (`wheel_render`) | 237 | 236 |
| NOISE (`noise_render`) | 233 | 245 |
| PHASE (`phase_render_impl`) | 129 | 127 |
| ANALOG (`analog_render`) | 117 | 117 |
| LOFI (`lofi_byte_render`) | 84 | 83 |
| DRUM (`drum_render` / `drum_out`) | 10 / 18 | 10 / 17 |
| `mod_voice` (matriz, por voz) | 18 | 18 |
| `BLOCK_PATH` (el bloque de mezcla) | 8 246 | 8 305 |
| `DRUM_PATH` | 1 000 | 1 001 |

## Lo que el sistema ya no paga

`mix_part()` salta una pista sin voces, sin cola de DIST y sin fundido en curso (`FELUCCA_SILENT_SKIP`, encendido):
no paga el buffer de 32 muestras, ni el recorrido de la ventana de voces, ni la decisión del filtro. Sí mantiene el
reloj del LFO, la matriz y el `block()` del motor, porque su fase se escucha en la siguiente nota. La nota del código
dice que seis pistas inactivas eran un quinto del trabajo de una escena llena, medido en `tests/load_test.c`.

## Esta fase no cambió ninguna fórmula de motor

Sin poder medir ciclos en la unidad, tocar osciladores, filtros o envolventes es cambiar el sonido por una
corazonada, y la fase lo prohíbe. Lo que queda por hacer, en orden de ganancia:
1. `comb_buf` compartido o perezoso (pool, ~1 KB por pista).
2. Las siete páginas FX sin gráfico y la cinta del SLICER: necesitan bytes de `graph`, no de aquí.
3. `ui_input_frame` (19 730 B de XIP, la función más grande del firmware) por tabla de despacho.
