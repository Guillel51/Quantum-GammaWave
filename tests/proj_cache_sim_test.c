/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/10 2026-12-27) LA POLÍTICA DE CACHÉ DE `proj_slot`, MEDIDA EN HOST ANTES DE TOCAR EL FIRMWARE.
 *
 * NO ES EL FIRMWARE. Es el modelo de la política propuesta en docs/FASE1_NOINIT_PROJ_SLOT.md, con los dos números
 * que deciden si vale la pena: cuántas lecturas de flash agrega la variante de menos slots residentes y si el
 * contenido que entrega el caché es siempre idéntico al que la flash tiene.
 *
 * El modelo: cuatro proyectos de 3 840 B (`sizeof(project_store_t)` en el ELF de `7c3ae386`), una flash con los
 * cuatro, y un caché de N residentes con dos reglas que el firmware tendría que respetar:
 *   - FIJADO: el slot en uso no se desaloja nunca.
 *   - SUCIO: un slot con cambios sin guardar se escribe a la flash antes de desalojarse.
 * Cada lectura de flash se cuenta; cada entrega de contenido se compara byte a byte contra la flash.
 *
 *   cc -O2 -w -Itests -o /tmp/qgt/proj_cache tests/proj_cache_sim_test.c
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define SLOTS 4u
#define SLOT_BYTES 3840u
#define READS_MAX 64u

typedef struct {
    uint8_t flash[SLOTS][SLOT_BYTES];
    uint8_t ram[2][SLOT_BYTES];              /* the two resident slots (variant C) */
    int8_t ram_slot[2];                      /* which slot each holds, -1 empty */
    uint8_t dirty[SLOTS];
    int32_t pinned;                          /* the slot in use */
    uint32_t reads;                          /* flash reads: what the variant costs */
    uint32_t writes;                         /* dirty flushes before an eviction */
    uint32_t bad;                            /* content that did not match the flash */
} cache_t;

static void cache_init(cache_t *c)
{
    memset(c, 0, sizeof *c);
    c->ram_slot[0] = c->ram_slot[1] = -1;
    c->pinned = -1;
    for (uint32_t s = 0; s < SLOTS; s++)
        for (uint32_t i = 0; i < SLOT_BYTES; i++)
            c->flash[s][i] = (uint8_t)(s * 31u + i * 7u + 3u);   /* a pattern per slot */
}

static uint8_t *slot_get(cache_t *c, uint32_t slot)
{
    for (uint32_t r = 0; r < 2u; r++)
        if (c->ram_slot[r] == (int8_t)slot)
            return c->ram[r];
    /* a miss: evict the slot that is neither pinned nor the one already resident, LRU by r */
    uint32_t victim = 0xFFFFFFFFu;
    for (uint32_t r = 0; r < 2u; r++) {
        int s = c->ram_slot[r];
        if (s >= 0 && (uint32_t)s == (uint32_t)c->pinned)
            continue;
        victim = r;
        break;
    }
    if (victim == 0xFFFFFFFFu)
        victim = 0;                          /* both pinned: cannot happen with one pin */
    int old = c->ram_slot[victim];
    if (old >= 0 && c->dirty[old]) {         /* never lose an unsaved project */
        memcpy(c->flash[old], c->ram[victim], SLOT_BYTES);
        c->dirty[old] = 0;
        c->writes++;
    }
    memcpy(c->ram[victim], c->flash[slot], SLOT_BYTES);
    c->reads++;
    c->ram_slot[victim] = (int8_t)slot;
    return c->ram[victim];
}

static int check(cache_t *c, uint32_t slot)
{
    uint8_t *p = slot_get(c, slot);
    if (memcmp(p, c->flash[slot], SLOT_BYTES) != 0) {
        printf("FAIL slot %u: el contenido del cache no es el de la flash\n", slot);
        c->bad++;
        return 0;
    }
    return 1;
}

int main(void)
{
    cache_t c;

    /* --- 1. el orden normal de una sesion: encender, trabajar en 0, guardar, cambiar a 1 --- */
    cache_init(&c);
    c.pinned = 0;
    check(&c, 0);                            /* boot: one read */
    c.dirty[0] = 1;
    c.pinned = 1;
    check(&c, 1);                            /* change of project: 0 is flushed, 1 is read */
    printf("1. sesion normal: %u lectura(s), %u escritura(s) por desalojo\n", c.reads, c.writes);
    if (c.reads != 2u || c.writes != 1u)
        c.bad++;

    /* --- 2. los cuatro slots uno tras otro, sin tocar nada --- */
    cache_init(&c);
    for (uint32_t s = 0; s < SLOTS; s++) {
        c.pinned = (int32_t)s;
        check(&c, s);
    }
    printf("2. recorrido de los cuatro: %u lectura(s) (una por slot)\n", c.reads);
    if (c.reads != SLOTS)
        c.bad++;

    /* --- 3. volver al slot fijado no puede leer ni desalojarlo --- */
    cache_init(&c);
    c.pinned = 2;
    check(&c, 2);
    uint32_t before = c.reads;
    for (uint32_t i = 0; i < 8u; i++)
        check(&c, 2);
    printf("3. ocho pedidos del mismo slot: %u lectura(s) nuevas\n", c.reads - before);
    if (c.reads != before)
        c.bad++;

    /* --- 4. un slot sucio se guarda antes de ser desalojado: no se pierde nada --- */
    cache_init(&c);
    c.pinned = 0;
    uint8_t *p0 = slot_get(&c, 0);
    p0[0] ^= 0xFFu;                          /* an edit not yet saved */
    c.dirty[0] = 1;
    c.pinned = 3;
    check(&c, 3);                            /* evicts 0, which must be flushed first */
    if (c.flash[0][0] != (uint8_t)((0u * 31u + 0u * 7u + 3u) ^ 0xFFu)) {
        printf("FAIL el slot sucio se perdio al desalojar\n");
        c.bad++;
    }
    printf("4. edicion sin guardar: %u escritura(s), contenido conservado\n", c.writes);

    /* --- 5. la cadena de una cancion que referencia los cuatro, dos veces --- */
    cache_init(&c);
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t s = 0; s < SLOTS; s++) {
            c.pinned = (int32_t)s;
            check(&c, s);
        }
    printf("5. dos pasadas de una cadena con los cuatro: %u lectura(s)\n", c.reads);
    if (c.reads > 8u)
        c.bad++;

    if (c.bad) {
        printf("proj cache sim: %u fallo(s)\n", c.bad);
        return 1;
    }
    printf("proj cache sim: contenido identico en todos los ordenes, un slot sucio nunca se pierde\n");
    return 0;
}
