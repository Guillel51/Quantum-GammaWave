# FASE 4 — seis pistas: el intento, y el bloqueo medido (2026-12-20)

Clases: `[ELF]` símbolos y ventanas del ELF AC791N de CI (run 50607685807, commit `39949707`), más
`tools/part_cost.py --parts 6` corrido sobre ese mismo ELF; `[STATIC]` lectura de `project.c` / `core.h`;
`[HOST]` lo que corre en este equipo. **No hay `[UNIT]`**: no se midió ni se flasheó la FM-1.

## 1. Lo que dijo la herramienta del repositorio

`python3 tools/part_cost.py --elf felucca.elf --parts 6`:

```
una parte más, hoy: 4248 B (estructuras) + 200 B (un slot de pool por parte) = 4448 B
con 6 partes: RAM .data+.bss 92076 de 98304 (piso 4096), pool 318816 de 327680 (piso 8192), lowbuf 26840 de 32768
entra: quedan 2132 en ram, 672 en pool, 4904 en lowbuf B de margen por encima de los pisos
```

Es decir: **las estructuras de audio de seis pistas entran**, pero el pool queda con **672 B** por encima de su
piso. Ese margen no es operativo: cualquier preset que pida una arena más grande lo consume.

## 2. El bloqueo que la herramienta no mira: el registro del proyecto

`project.c` serializa el proyecto en un buffer fijo de **3 840 B** (`PROJ_STORE_SIZE`), y ese buffer vive en
`.noinit` cuatro veces (`proj_slot[4]` = 15 360 B) dentro de una ventana que está **exacta**: 15 696 de 15 696,
medido símbolo por símbolo en el ELF (`proj_slot` 15 360 + `fm1_crash_log`/`fm1_crash` 92+92 + `felucca_dbg` 76
+ `panel` 32 + `settings` 16 + `bootguard` 12 + `fm1_mc_bar` 8 + dos de 4).

La parte serializada de un proyecto son, por pista, `P_COUNT` parámetros en byte + 2 + `NSTEP`(64) pasos de
9 B = **701 B por pista** como mínimo, más 68 B de cabecera, la cadena y el movimiento:

| Proyecto | Bytes serializados | Cabe en 3 840 |
|---|---:|---|
| 5 pistas (hoy) | ≈ 3 573 | sí, con ~270 B de holgura |
| 6 pistas | ≈ 4 274 | **no**: 434 B por encima |

Y `.noinit` no puede crecer: la ventana termina en `0x01C7FD50` porque arriba están la info de arranque, el
mailbox y los vectores, que el guard protege. Subir `NTRK` a 6 hoy rompe el build en el registro del proyecto,
no en el audio.

## 3. Los otros dos límites, ya medidos

- **Presupuesto de bloque**: 8 270 de 8 305 instrucciones (`[ELF]`, `target_budget`). Una sexta pista activa
  no cabe sin bajar el coste por voz o por pista.
- **Reparto entre núcleos**: `mc_split()` decide por índice de parte; con seis hay que volver a medirlo, y esa
  medida es de la unidad.

## 4. Decisión de la fase

**No se habilitaron las seis pistas.** No es que falte un retoque: el registro del proyecto no admite la sexta
pista y su ventana de memoria está llena al byte. Habilitarla exigiría escribir proyectos que no caben en su
propio buffer, y eso es corrupción silenciosa, no una función.

## 5. La salida, concreta

El paso de cada paso ocupa **9 B** (`note[4]`, `n`, `time`, `flags`, `vel`, `hit`, `acc`) y hay 64 por pista:
**576 B por pista**, el 80 % del registro. Empacar el paso a 6 B (nota 4 + 1 de tiempo/duración + 1 de
banderas) libera **192 B por pista**; con eso seis pistas caben en los 3 840 B actuales sin tocar `.noinit`:

- formato nuevo (`PROJ_MAGIC` → `FUND`), lectura de `FUNC` y anteriores conservada;
- `proj_pack`/`proj_import` con el paso de 6 B y su `_Static_assert` de tamaño;
- el `hit`/`acc` del paso de batería van a las banderas, que hoy ya llevan acento y slide.

Eso, más bajar el coste por voz de la fase 1 y volver a medir `mc_split`, es lo que falta. Ninguna de esas
cosas es un cambio de umbral: son bytes que hoy se escriben dos veces.
