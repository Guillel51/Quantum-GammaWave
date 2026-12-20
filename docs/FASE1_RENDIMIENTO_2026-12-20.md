# FASE 1 (nueva) — rendimiento: dos cálculos que se repetían (2026-12-20)

Clase de lo medido: `[ELF]` recuentos estáticos del ELF AC791N de CI; `[HOST]` el suite nativo. **Sin
`[UNIT]`**: no se midió ni se flasheó la FM-1.

## 1. `engine_block()`: ocho llamadas indirectas por pista y bloque para nada

`voice.c` pregunta a cada pista, **en cada bloque**, si alguno de sus ocho valores de motor (`P_E0..P_E7`)
cambió y necesita un «dip». La pregunta se hacía así:

```c
for (i = 0; i < 8u; i++) {
    const param_desc_t *d = e->desc ? e->desc(t, i) : 0;     /* llamada indirecta */
    ...
}
```

Los descriptores se pedían **antes** de saber si algo había cambiado. En reposo —el caso normal— no cambia
nada, así que el resultado era siempre el mismo: 8 llamadas indirectas por pista y bloque, tiradas.

Ahora hay una comparación de bytes primero:

```c
if (memcmp(&t->p[P_E0], t->pe_old, 8u * sizeof t->pe_old[0]))
    for (i = 0; i < 8u; i++) { ... }
else
    i = 8u;                                  /* nada cambió: no hay dip que arrancar */
```

Es exacto, no una heurística: el bucle sólo puede salir por un valor que **difiere** de `pe_old`, así que con
los ocho iguales no hay nada que encontrar. A 44,1 kHz y 32 muestras por bloque son 1 378 bloques por
segundo: con cinco pistas, **~55 000 llamadas indirectas por segundo** que ya no se hacen.

## 2. `voice_victim()`: tres recorridos del pool para decidir una voz

Para elegir qué voz ceder, se contaban las voces ocupadas de las cinco partes (60 slots), después se llamaba
`lowest_held()` en cada parte POLY (12 más) y después se recorrían otra vez todas las partes buscando el
candidato. El conteo y el bajo sólo se leen para la parte cuyo candidato se está pesando, así que ahora se
toman en el mismo recorrido que lee sus slots: **los mismos valores, el mismo orden de comparación**, y una
parte que `soft` descarta ni se cuenta.

De ~60 + 12·partes + 60 lecturas de slot por nota, a 24 por parte (12 para contar, 12 para elegir).

Este camino sólo corre cuando el pool está lleno y hay que quitar una voz (`steal_scan` decide antes), así que
su efecto es el de una nota en un pasaje denso, no el de cada nota.

## 3. Qué se comprobó

- `tests/preset_levels.c` (incluye `hostsim.c` y con él `voice.c`) compila sin avisos nuevos; el
  `-Wuninitialized` que salió en la primera versión del cambio era un `over` sombreado y está corregido: ahora
  el candidato usa el `over` de su parte, no una copia sin inicializar.
- El suite nativo completo corre sobre el árbol cambiado. No altera valores: no hay cambio de sonido, de
  reparto ni de orden de víctimas que medir.
