# FASE 3 — recursos, medidos en el build de destino (2026-12-23)

Clase: **build AC791N de CI** (run 51371963849, rama desechable `measure3`, commit `dfa9bccd`). El `budget.json`
de su artefacto es la fuente; no es una estimación y no es este host.

## Estado del build

| Ventana | Usado | Presupuesto | Libre | Reserva | Estado |
|---|---:|---:|---:|---:|---|
| XIP (app) | 580 528 | 584 306 | **3 778** | 2 304 | reserva cumplida, 318 B bajo la banda ideal (4 096) |
| RAMTEXT (+reach) | 3 984 | 10 416 | 6 432 | 8 192 | ok |
| `.data+.bss` | 88 660 | 98 304 | 9 644 | 4 096 | ok |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 | ok |
| POOL | 304 460 | 320 512 | 16 052 | 8 192 | ok |
| NOINIT | 15 632 | 15 696 | **64** | — | ok |

Ningún módulo pasa su tope: `ui (the rest)` 132 790/132 800 (+10), `graph (the pages)` 116 964/117 000 (+36),
`core` +30, `engines` +34, `voice + mod` +8, `libc` +4.

El cambio de esta fase (`crash_hold` con cota) cuesta **+16 B** de imagen: 580 512 → 580 528.

## Dónde está el margen que no hay

1. **NOINIT, 64 B.** Un solo símbolo ocupa 15 360 de los 15 696: `proj_slot`. Recuperar margen ahí es cambiar el
   formato del registro de proyecto (versión + migración), no recortar un buffer.
2. **Módulos pegados.** Cuatro módulos están a 4–10 B de su tope. Cualquier cambio de UI cae primero en
   `ui (the rest)`.
3. **La banda ideal de XIP.** Faltan 318 B para que `tools/xip_audit.py --save` acepte el sello sin una excusa
   escrita. La reserva real (2 304 B) sí se cumple: el gate de XIP no está en rojo por bytes, está en rojo por el
   sello viejo (`.text grew +96 B` del build de host).

## Lo que se probó para liberar bytes, y no dio

- **Recompresión del blob LZ4** (`LZ4_TAB_BLOB`, 29 479 B = los 10 bloques de fuentes, iconos y bitmaps). Se
  decodificó el blob del ELF, se recodificó cada bloque con `tools/lz4blk.compress_opt` (la búsqueda con cadena y
  el paso perezoso) y se comparó con lo que ya está en el binario: **0 B en los diez bloques**. El artefacto ya
  se generó con ese codificador; no hay nada que ganar por esta vía.
- **Funciones duplicadas byte a byte** en la imagen: 0 grupos. El linker ya fusiona lo idéntico.
- **Ventanas de constantes duplicadas**: una, 64 B (`N_FM6_PATCH` <-> `N_BYTE`), y son dos arrays de punteros a
  cadenas distintas: fusionarlas cambiaría nombres de parámetros, no es un ahorro limpio.
- **Ganchos de alineación** (`GFX_HOOK_ALIGN`): ya compilan a nada en el build de destino.

## Una medición que este host hizo mal, y queda anotada

`python3 tools/budget.py --elf <elf descargado>` en esta máquina informó `ui (the rest)` a −64 B y XIP en FAIL
para el mismo commit. La causa: lee `build/felucca.bin` del árbol, que aquí está viejo, y atribuye por símbolos de
un ELF que no es el que midió CI. **La medición válida es el `budget.json` del artefacto**, no este comando en este
host. Queda escrito para que nadie repita el número equivocado.

## Pendiente nombrado

Los 318 B de la banda ideal piden código nuevo, no una recompresión: el candidato medido y descartado está arriba.
El siguiente paso es un recorte de función en `ui (the rest)` (el módulo más pegado) medido con un build de
destino, o aceptar la banda con `--accept-below-ideal` y la razón escrita.
