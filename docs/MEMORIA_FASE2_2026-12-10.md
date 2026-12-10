# Fase 2: estado real de RAM, POOL y LOWBUF (medido en el ELF de AC791N)

Clase: build de AC791N de `target.yml` sobre `bd594373` (el HEAD de `main`). No es host.

## Ventanas del build real

| Ventana | Usado | Presupuesto | Libre | Piso | Margen sobre el piso |
|---|---:|---:|---:|---:|---:|
| XIP | 578 600 B | 584 306 B | 5 706 B | 2 304 B | +3 402 B |
| **RAM .data+.bss** | **94 080 B** | 98 304 B | **4 224 B** | 4 096 B | **+128 B** |
| POOL | 311 200 B | 320 512 B | 9 312 B | 8 192 B | +1 120 B |
| LOWBUF | 29 144 B | 32 768 B | 3 624 B | 1 024 B | +2 600 B |
| NOINIT | 15 696 B | 15 696 B | 0 | — | 0 (protegido) |
| RAMTEXT | 3 940 B | 5 988 B | 2 048 B | — | — |
| REACH | 8 448 B | 8 192 B | — | 8 192 B | +256 B |

**RAM es la ventana más apretada del firmware: 128 B sobre su piso.** No es XIP, no es POOL: es `.data+.bss`.
Cualquier función nueva que reserve un byte en `.bss` sin devolver otro deja el build por debajo del piso.

## Dónde está la RAM (símbolos reales del ELF)

| Símbolo | Bytes | Región | Se puede tocar |
|---|---:|---|---|
| `dly_buf` | 131 072 | NOINIT | no (protegido) |
| `cv_buf` | 59 520 | `.bss` | no: la pantalla es 240×124×2 |
| `trk` | 10 040 | `.bss` | solo reordenando campos (6 pistas × 1 673 B) |
| `qg_scratch` | 8 140 | LOWBUF | ya es el scratch compartido (st_buf y proj_scratch) |
| `sec_stage` | 7 946 | LOWBUF | ya comparte con undo según core.h |
| `undo_st` | 7 680 | LOWBUF | no (profundidad de undo protegida) |
| `WT_GEN` | 6 192 | `.bss` | es un buffer de generación (candidato a revisar sus usos reales) |
| `comb_buf` | 5 120 | `.bss` | línea de efecto, en uso |
| `reel` | 4 992 | `.bss` | tomas del GEN |
| `rpre_buf`, `cho_buf` | 4 096 + 4 096 | `.bss` | líneas de efecto, en uso |
| `song_keep`, `mut_anchor`, `proj_wire` | 3 840 + 3 840 + 3 840 | POOL | ver abajo |

## Lo que ya está compartido (no repetir)

- `proj_scratch` **es** `qg_scratch.b`, igual que `st_buf` (fase 3 de diciembre): 3 840 B que ya se liberaron.
- `sec_stage`/`undo_st` ya viven en LOWBUF con reglas de vida documentadas.

## Lo que NO se puede unir, y por qué

`song_keep` (la música antes de PLAY), `mut_anchor` (el ancla de dice/mutación) y `proj_wire` (el formato de
alambre del proyecto) son tres `project_store_t` de 3 840 B en POOL. Parecen candidatos a un `union`, pero sus
vidas se solapan: el usuario puede tirar un dado, y después arrancar una canción; ambas copias tienen que
sobrevivir hasta que terminen sus respectivas acciones. Unirlos perdería una de las dos y rompería "undo" o
"volver la música". `proj_wire` sí es transitorio, pero convive en la misma llamada con `proj_scratch`
(decodificado y serializado a la vez), así que tampoco entra ahí.

## Lo que queda por medir en la próxima sesión

1. `WT_GEN` (6 192 B): confirmar si todos sus usos son del lazo principal y si su tamaño real usado es menor.
2. `reel` (4 992 B): `take_t` guarda secciones completas; revisar si algún campo es de 32 bits donde alcanza 16.
3. `trk` (10 040 B): reordenar `track_t` para quitar relleno de alineación, con `_Static_assert` de tamaño.
4. RAM está a 128 B del piso: cualquier ahorro cuenta el doble aquí, y se mide en la misma línea del log
   (`RAM .data+.bss N B of 98304`).
