/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 6/P1 2026-12-10) DOS BLOBOS, UN ARENA, Y NINGUN BYTE DE XIP DE MAS.
 *
 * FM6_FACTORY (1 024 B) y DM_PAT (928 B) se expandian al arrancar y se quedaban en .bss para siempre: 1 952 B. Los
 * dos se leen igual -- copiar un registro y analizarlo, en el lazo principal, nunca uno dentro de otro -- asi que
 * comparten un arena de 1 024 B y el que llega segundo pisa al primero.
 *
 * Por que el acceso es una funcion inline y no una llamada: `core + unattributed` y `storage + ota` estan en su
 * cap (60400 y 19600 B). Con la llamada normal el build quedaba 8 y 6 B por encima; con el test inline y una
 * llamada fria solo cuando el blob no esta, entra. `lz4_arena_fill` es la unica parte con codigo propio.
 */
#pragma once
#include <stdint.h>

#if defined(LZ4_ARENA_LEN)            /* the translation unit that owns the arena (lz4_tab.c) */
#else
#define LZ4_ARENA_LEN 1024u           /* the largest of the two blobs (FM6_FACTORY) */
#endif

extern uint8_t lz4_arena[LZ4_ARENA_LEN];
extern uint8_t lz4_arena_has;         /* which blob is inside: 0 none, 1 factory, 2 drum grids */
void lz4_arena_fill(uint32_t which);  /* the cold path: expand `which` into the arena */

static inline uint8_t *lz4_arena_get(uint32_t which)
{
    if (lz4_arena_has != which)
        lz4_arena_fill(which);
    return lz4_arena;
}
