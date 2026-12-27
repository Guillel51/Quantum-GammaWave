# FASE 3/7 — RECURSOS, STACK Y P0: QUÉ SE MIDIÓ Y QUÉ SE DESCARTA (2026-12-27)

Base: `main` con `ecbb50a4` + los commits de esta fase. Esta fase **intentó** los cambios que pedía, los midió
en el build AC791N y **revirtió** los que no pasan sus topes. Ningún tope, suelo ni reserva se movió.

## 1. NOINIT: la composición real, medida del MAP (AC791N, v3.5.100)

| Símbolo | Bytes | Qué es |
|---|---|---|
| `fm1_crash` | 96 | el registro del incidente (0x14) |
| `felucca_dbg` | 92 | latidos, etapa, página, mitades |
| `fm1_cr_marks` | 4 | marcas de la ventana de flash / IRQ |
| `bootguard` | 12 | el guardián de arranque |
| `fm1_crash_log_ord` | 4 | ordinal del log de registros |
| `fm1_crash_in_fault` | 4 | "estoy en el tail del fallo" |
| `fm1_mc_bar` | 8 | el barrado de core 1 |
| `panel` | 32 | la tabla aprendida del panel |
| `settings` | 16 | preferencias persistentes |
| **`proj_slot[4]`** | **15 376** | **la caché en RAM de los cuatro proyectos** |
| total | 15 644 | de 15 696 (52 libres) |

**Un solo objeto es el 98,3 % de la ventana.** No hay campos redundantes, ni registros duplicados, ni copias
temporales: `proj_slot` es 4 × 3 840 B (`project_store_t`, el tamaño exacto del objeto de flash de un proyecto).

## 2. Los 1 000 B de NOINIT: por qué no salen hoy, con números

Los cuatro slots se conservan a la vez porque el backup al editor (SysEx, `editor_backup.c`) entrega punteros a
`proj_slot[0..3]` sin volver a la flash, y SAVE/LOAD los usan como caché. Moverlos pide una de estas cosas:

| Alternativa | Coste | Resultado |
|---|---|---|
| A. `proj_slot` a `.bss` | +15 376 B en `.data+.bss` | **no entra**: hay 9 652 libres → faltan 5 724 |
| B. `proj_slot` prestado del POOL | 15 376 B del POOL | **no entra**: libre 16 032, suelo 8 192 → faltan 656 |
| C. dos slots residentes + dos leídos de flash | −7 688 B de NOINIT, +7 688 de `.bss` | **entra por ambos lados**, pero cambia el protocolo del editor (una lectura de flash por objeto, unos ms) |
| D. bajar el suelo del POOL | — | prohibido por la fase y por AGENTS §8 |

**Estado: PARCIALMENTE RESUELTO / PENDIENTE DE DISEÑO.** La alternativa C es la única que encaja sin mover topes
y está cuantificada; no se implementó en esta fase porque toca el protocolo de backup y su test de integridad, y
un cambio así sin su prueba completa sería el tipo de parche que esta fase prohíbe.

## 3. El frame de `edit_param`: se intentó, se midió y se revirtió

Qué se hizo (commits `0e156d5d`, `19759410`, `59af75d7`): los manejadores estáticos que el compilador fundía en
el frame de `edit_param` pasaron a `noinline` (`tracks_edit`, `step_edit`, `preset_step`, y primero también
`dx_knob` y `fop_knob`).

Medido en el ELF del artefacto `ac791n` del run `52137063050` (`stack_worst.py`, clase AC791N):

| | antes | después |
|---|---|---|
| frame de `edit_param` | 3 608 B | **3 564 B** (−44) |
| frame de `step_edit` | (fundido) | 1 180 B propio |
| XIP | 580 808 | 580 824 (+16) |
| `graph (the pages)` | 116 984 | 116 984 con los dos primeros fuera; **117 888 con ellos** (cap 117 020) |
| `ui (the rest)` | 132 888 (2 libres) | **132 894** (cap 132 890) |

**Conclusión medida: el cambio cuesta 6 B en la ventana que tenía 2, y gana sólo 44 B de stack.** El frame de
3,5 KB **no son esas ramas**: sigue siendo 3 564 B con ellas separadas. Se revirtió entero (commit `59af75d7` y
`2eed9b2d`) y ningún tope se tocó. Lo que falta para el frame es encontrar el local que sí lo ocupa, y eso pide
una lectura del desensamblado de `edit_param` con el mapa de pilas del compilador, no otra prueba a ciegas.

## 4. Recursos: comparación con números reales de build

| Ventana | v3.5.100 (referencia) | Fase 2 (`f5aa3af9`) | Esta fase (`19759410`, medido) |
|---|---|---|---|
| XIP imagen | 580 804 · 3 502 libres | 580 808 · 3 498 | 580 824 · 3 482 |
| `.data+.bss` | — | 88 652 / 98 304 | sin cambio |
| POOL | — | 311 648 / 327 680 (16 032) | sin cambio |
| LOWBUF | — | 26 840 / 32 768 (5 928) | sin cambio |
| NOINIT | 15 644 / 15 696 (52) | 15 644 (52) | sin cambio |
| RAMTEXT | — | 3 732 / 5 008 (1 276) | sin cambio |
| stack usuario (estático) | 4 288 B de 14 080 | igual | 4 288 (frame de `edit_param` 3 564 en el intento, revertido) |
| stack core 1 | — | 7 168 B (6 KiB trabajo + 1 KiB excepción) | sin cambio |

**Bytes liberados en esta fase: 0.** Los dos cambios de firmware se midieron y se revirtieron porque no pasaban
sus topes; publicarlos habría dejado el gate rojo o habría movido un límite, y las dos cosas están prohibidas.

## 5. Instrumentación del watchdog: no entra, y por qué

Lo pedido en §6 (latido de TIMER5, subpaso del DRAW, estado de core 1, PC/RET/SP de la excepción previa,
contador de incidencias) son entre 5 y 10 palabras nuevas: 20–40 B de NOINIT. **NOINIT tiene 52 B libres**, así
que el espacio existe para las palabras; lo que no existe es sitio para el *código* que las escribe en
`core + unattributed` (52 B libres) y en `ui (the rest)` (2 B). El instrumento necesita, además, liberar la
ventana de XIP que hoy no hay.

Orden correcto, y es lo que queda de esta fase: liberar NOINIT con la alternativa C de §2 (que además da 7 688 B
de margen) y liberar ~200 B de XIP, y recién entonces escribir las palabras.

## 6. Estados finales

| Objetivo | Estado |
|---|---|
| Liberar ≥1 000 B de NOINIT | **PARCIALMENTE RESUELTO**: causa demostrada (`proj_slot` = 98,3 %), alternativa C cuantificada, no implementada |
| Reducir el frame de `edit_param` | **NO REPRODUCIDO**: el intento ganó 44 B y rompió un cap; el local culpable sigue sin identificar |
| Liberar ≥2 KB de XIP | **PENDIENTE DE EVIDENCIA**: las funciones duplicadas ya son 0 B y las ventanas de constantes duplicadas, un falso positivo (`N_BYTE` vs `N_FM6_PATCH`) |
| NOINIT, POOL, LOWBUF, RAM | sin cambio: no se movió ningún límite |
| Instrumentación del watchdog | **BLOQUEADA** por lo anterior, con el orden dicho |
| Causa raíz del cuelgue | **PENDIENTE DE EVIDENCIA**: 7 incidentes nuevos de la Fase 3, todos iguales |

## 7. Commits de la fase

- `0e156d5d` — split de frames en los cinco manejadores.
- `19759410` — el split se queda sólo donde no cuesta XIP (dos vuelven a inline).
- `59af75d7` — revert completo del split, con la medición del run `52137063050`.
- `2eed9b2d` — retiro del test que guardaba el split revertido.
