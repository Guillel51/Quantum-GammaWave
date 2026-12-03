# Fase 5/7, paso 2 — Voice stealing seleccionable (2026-12-03)

Cuatro políticas conviven con la que ya estaba, en `firmware/src/voice.c`:

| Modo | Nombre | Elige |
|---|---|---|
| 0 | **auto** (la que se publica) | `quiet_tail()` (cola de release por debajo de −40 dB) y, si no hay, el orden de `voice_victim()` |
| 1 | release | una voz ya liberada (`gate = 0`), la más silenciosa |
| 2 | quietest | la voz más silenciosa de cualquier fase (`env_out × nivel de la pista`) |
| 3 | oldest | la más antigua por `t_on` |
| 4 | hybrid | liberadas antes que sostenidas, y dentro de cada grupo la más silenciosa |

`voice_steal_mode_set(m)` / `voice_steal_mode_get()` las seleccionan; `steal_pick()` es el único punto de
decisión para las dos vías del asignador (el pool lleno y la ventana de la propia pista). Protecciones que
valen para todas: la nota más grave sostenida no se toca, una ranura que ya se está apagando (`stage 4`) no se
vuelve a robar, y `prio != 0` la excluye.

## Medición: la misma secuencia, cinco políticas

`tests/steal_strategy_test.c` (host x86-64, asignador real): doce notas 60..71 en una pista POLY con la ventana
en 12 — 60 la más grave y la más fuerte, 65 la más suave, 71 la más nueva y liberada — y después la 13.ª, 72.

| Política | Nota que se corta |
|---|---|
| auto (publicada) | **71** |
| release | **71** |
| quietest | **61** |
| oldest | **61** |
| hybrid | **71** |

Lo que dice la tabla: **release y hybrid cortan la nota que ya estaba soltándose** (71), que es lo que el oído
no echa de menos; **quietest y oldest cortan una nota sostenida** (61 — la 60 queda protegida por ser la más
grave), que es exactamente el corte que se percibe. Con niveles de envolvente iguales en este arnés (las notas
sintéticas del host salen con `env_out` en 0 y `quietest` empata, cayendo al orden de barrido igual que
`oldest`), la energía no puede separarlas aquí; en material real es el criterio que las distingue.

**Mejor continuidad musical: `hybrid`** — coincide con la política publicada en esta secuencia, añade la energía
como segundo criterio y respeta `prio`. Por eso `auto` sigue siendo el valor por defecto y `hybrid` es el modo
recomendado para el usuario que quiera fijarla a mano; `release` es su versión mínima, y `oldest`/`quietest` se
quedan como modos de comparación, no como recomendación.

## Verificado

`tests/steal_strategy_test.c` (las cinco cortan exactamente una nota) y `tests/pops_test.c` (19 escenarios, 0
fuera de límites) tras el cambio. Clase: host x86-64; ninguna medición de la FM-1.
