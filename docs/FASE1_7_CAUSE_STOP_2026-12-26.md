# Fase 1/7 (2026-12-26) — la fila CAUSE nombra los cuatro paros

## Qué faltaba

La página roja tenía dos vocabularios en la misma fila. Para los tres paros de alimentación decía el riel
(`CAUSE VDDIO LOW`), porque desde v3.5.72 la condición era:

```c
(kind == CR_K_HANG && !(c->reset & CR_RST_WDT)) ? rn : cr_kind_name(kind)
```

El vigilante caía en el segundo lado y la fila decía la **clase**, `HANG (WDT)`. §20 de
`docs/MASTER_CRASH_RECOVERY.md` dejó el nombre del paro anotado como pendiente de 4 B en `graph (the pages)`
(116 998 de 117 000).

## Qué se hizo

```c
(kind == CR_K_HANG) ? rn : cr_kind_name(kind)
```

La fila imprime el nombre que ya estaba calculado (`rn`, `cr_reset_name(c->reset)`), el mismo que imprime la fila
ID dos líneas más abajo:

| registro | fila CAUSE antes | fila CAUSE ahora |
|---|---|---|
| reset VDDIO | `VDDIO LOW` | `VDDIO LOW` |
| reset VCM | `VCM` | `VCM` |
| reset 1V2 | `1V2` | `1V2` |
| reset del vigilante | `HANG (WDT)` | **`WATCHDOG`** |
| fallo con vector (p. ej. PC fuera de rango) | `PC OUT OF RANGE` | `PC OUT OF RANGE` (sin cambio) |

El registro de un fallo no es un paro: conserva la violación. El consola tampoco cambia (`cr_kind_name` sigue
diciendo `HANG (WDT)`); lo que cambia es la pantalla.

**Los 4 B salieron del mismo módulo.** El test `!(c->reset & CR_RST_WDT)` era el gasto: al quitarlo la fila queda
en un solo test, y no se tocó ningún tope de `tests/module_budget.json`. `cr_reset_name` sigue con **un único sitio
de llamada** (una segunda copia fuera de línea costó 90 B en `86e8b188`, medido), así que el nombre no se pide dos
veces.

## Pruebas (clase HOST, corridas en esta PC)

- `tests/crash_reset_test.c`: los cuatro paros dibujan la página y su fila CAUSE dice `VDDIO LOW`, `VCM`, `1V2` y
  `WATCHDOG`; **y además** la fila CAUSE es la palabra de la fila ID. Un fallo con vector sigue leyendo
  `PC OUT OF RANGE`. Verde.
- `tests/crash_stability_test.py`: guardas de la forma nueva (falla si vuelve la excepción del vigilante) y de un
  solo sitio de llamada. Verde.
- `tests/crash_stability_test.py` estaba **rojo por otra razón** y se arregló aquí: seis comprobaciones seguían
  buscando `h.stk_used = …` cuando FASE 6/6 pasó a llenar el registro en el lugar (`fm1_crash_t *const h = &fm1_crash;`,
  o sea `h->stk_used = …`). La suite host habría fallado en la release por una ortografía, no por un hecho. Ahora
  acepta las dos formas y sigue exigiendo el mismo hecho.

## Medida (clase CI, build AC791N)

Job `AC791N build + memory budgets + manifest`, run 51947523571, commit `a9fb7345`:

| ventana | antes (build `a8c4f2a7`) | después (`a9fb7345`) |
|---|---|---|
| `graph (the pages)` | 116 986 / 117 020 B (+34) | **116 972 / 117 020 B (+48)** |
| `core + unattributed` | 60 586 / 60 700 B (+114) | 60 586 / 60 700 B (+114), sin cambio |
| imagen `build/felucca.bin` | 580 932 B | **580 916 B** (−16) |

La fila no creció: **devolvió 14 B al módulo** y 16 B a la imagen. Ningún tope se movió: `graph (the pages)`
termina 48 B por debajo del suyo, con la fila nombrando los cuatro paros.

## Pendiente

La unidad no enumera en esta PC, así que no hay foto real de la página con `CAUSE WATCHDOG`: lo verificado es el
host (la página dibujada y su texto) y el ELF AC791N (los bytes). Falta la foto del aparato.
