# FASE 3 — memoria: qué cuesta una sexta pista y qué margen queda (2026-12-20)

Clases: `[ELF]` tamaños de símbolo y ventanas del ELF AC791N de CI (run 50607685807, commit `39949707`,
`llvm-nm --print-size` y `tools/resource_map.py`); `[STATIC]` lectura de fuente. **No hay `[UNIT]`**: no se
midió la FM-1 física.

## 1. Ventanas, medidas

| Ventana | Usado | Ventana | Libre | Piso |
|---|---:|---:|---:|---:|
| XIP | 580 172 | 584 306 | 4 134 | 2 304 |
| RAM `.data+.bss` | 88 656 | 98 304 | 9 648 | 4 096 |
| POOL | 317 792 | 327 680 | 9 888 | 8 192 |
| LOWBUF | 26 840 | 32 768 | 5 928 | 1 024 |
| RAMTEXT | 3 940 | 5 988 | 2 048 | — |
| **NOINIT** | **15 696** | **15 696** | **0** | — |

## 2. Qué crece con cada pista (símbolos del ELF, divididos por 5)

| Recurso | Total | Por pista | Ventana |
|---|---:|---:|---|
| `trk[]` (`track_t` completo) | 10 040 | **2 008** | `.bss` |
| `eng_arena[]` (arena del motor) | 6 080 | **1 216** | `.bss`/POOL |
| `comb_buf[]` (comb por parte) | 5 120 | **1 024** | POOL |
| `fm6_eff[]`, `fm6_own[]`, `fm6_patch[]`, `fm6_lfo[]` | 1 040 + 640 + 780 + 288 | ≈ 550 | LOWBUF/`.bss` |
| `dx_pcur[]`, `pfx_keep[]`, `tf_side[]`, `tf_ic1[]`, `scl_selm[]`, `scl_selb[]` | 64 + 64 + 128 + 32 + 16 + 5 | ≈ 62 | `.bss` |
| `proj_slot` (registro del proyecto) | 15 360 | ≈ **768** | **NOINIT** |
| `undo_st` + `song_keep` (dos copias del proyecto) | 3 840 + 3 840 | ≈ **1 536** | POOL |

**Coste total de una sexta pista: ≈ 6,4 KiB**, repartidos así: ≈ 2,0 KiB de `.bss` para la pista, ≈ 1,2 KiB
de arena, ≈ 1,0 KiB de comb, ≈ 0,6 KiB de estado FM6 y ≈ 2,3 KiB en los tres registros de proyecto
(`proj_slot`, `undo_st`, `song_keep`).

## 3. ¿Cabe?

| Ventana | Libre hoy | Sexta pista | Queda | Piso | Veredicto |
|---|---:|---:|---:|---:|---|
| `.bss` | 9 648 | ≈ 2 072 | ≈ 7 576 | 4 096 | cabe |
| POOL | 9 888 | ≈ 2 768 | ≈ 7 120 | 8 192 | **no cabe** (bajo el piso) |
| LOWBUF | 5 928 | ≈ 156 | ≈ 5 772 | 1 024 | cabe |
| **NOINIT** | **0** | ≈ 768 | **−768** | — | **imposible sin recortar** |

Dos bloqueos duros, no estimaciones:

1. **NOINIT está exacto.** `proj_slot` (15 360 B) llena la ventana entera (15 696 B) junto a los diagnósticos
   (336 B). Un registro de seis pistas no entra: hay que liberar antes ~768 B dentro de NOINIT o cambiar el
   formato para no crecer (por ejemplo, serializar la sexta pista fuera del registro caliente).
2. **POOL queda bajo su piso de 8 192 B.** La arena, el comb y las dos copias del proyecto suman más de lo
   que hay por encima del piso. Hay que recuperar ~2,8 KiB en POOL o mover el comb de una pista a otra
   región con una razón medida, no para maquillar el número.

## 4. Qué se comprobó y qué NO se tocó

- **No se movió ningún buffer entre ventanas.** Mover `cv_buf` (59 520 B, `.pool`) a `.bss` o al revés
  cambiaría los números sin liberar nada real, y el pedido lo prohíbe.
- **Uniones ya hechas**: `qg_scratch` comparte memoria con `proj_scratch` (project.c). `undo_st` y
  `song_keep` **no** se pueden unir: el UNDO existe mientras el SONG suena.
- **Candidatos vivos para la próxima pasada**, con su condición de seguridad: `WT_GEN` (6 192 B, generación
  de wavetables) y `cv_buf` (59 520 B, el strip de dibujo) son los dos de bucle principal; unirlos exige
  probar que la generación termina antes de que se pinte el strip y que ningún callback del generador dibuja.

## 5. Evaluación objetiva (lo que pide el cierre de la fase)

- **Memoria por pista**: ≈ 6,4 KiB; de eso 768 B caen en la única ventana sin margen.
- **CPU por pista**: el render ya salta pistas dormidas (`trk_live`), y el bloque completo está en 8 270 de
  8 305 de presupuesto (`[ELF]`): **no hay margen para una sexta pista activa sin bajar el coste por voz o
  por pista**, que es justo lo que la fase 1 dejó medido y no implementado.
- **Núcleo con menos margen**: el reparto lo decide `mc_split()` por índice de parte y hoy está validado para
  cinco; con seis hay que volver a medirlo en la unidad.
- **Riesgos abiertos**: NOINIT lleno, POOL bajo el piso, presupuesto de bloque casi agotado y reparto entre
  núcleos sin medir. **La arquitectura no está lista para seis pistas** y no se activó.
- **Condiciones que faltan para probar seis pistas de producción**: liberar ≥768 B en NOINIT, ≥2,8 KiB en
  POOL, bajar el coste del bloque o del reparto de voces, y medir `mc_split` y la pila en la unidad.
