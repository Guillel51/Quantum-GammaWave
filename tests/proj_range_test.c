/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2, 2026-12-20) A PROJECT RECORD CANNOT DELIVER A PARAMETER OUTSIDE ITS RANGE.
 *
 * The old project formats keep each parameter as a raw int16 and format 7+ as one byte with a 64 offset, and
 * neither path checked the descriptor's [min, max] on the way in. Dozens of reads index a table with a stored
 * parameter directly -- RATIO_Q8[p[P_E1]], WRAM[p[P_E2]], DRW_REG[p[P_E0]], LEVEL_DB_X10[lvl] -- so such a
 * record read past the table's end in the engine and in the pages. proj_params_clamp() clamps every parameter
 * of every track to its own engine's descriptor right after the import, before the sum is taken.
 *
 * This test builds a V5 record whose five tracks carry -30000 and 30000 in every slot, imports it through
 * proj_import (the same call a load makes), and fails if one parameter on any track is outside its range.
 *
 * build: cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests tests/proj_range_test.c -lm
 */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"                                 /* hostsim, the stubs, RAM flash, project.c */

static int fails, checked;

static void check_rec(const project_t *q, const char *what)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        const uint8_t e = q->t[t].engine;
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(e, i);
            int32_t v = q->t[t].p[i];
            checked++;
            if (v < d->min || v > d->max) {
                if (fails++ < 10)
                    printf("FAIL %s: track %u engine %u param %u (%s) = %d, range %d..%d\n", what, (unsigned)t,
                           (unsigned)e, (unsigned)i, d->label ? d->label : "?", (int)v, (int)d->min, (int)d->max);
            }
        }
    }
}

int main(void)
{
    static project_v5_t v5;
    project_t q;
    uint32_t t, i, n;

    memset(&v5, 0, sizeof v5);
    v5.magic = PROJ_MAGIC_V5;
    v5.size = sizeof v5;
    /* a V5 track stores 69 raw int16 parameters: the whole store, not today's 127 */
    for (t = 0; t < PROJ_LT; t++) {
        v5.t[t].engine = (uint8_t)(t % NENGINES);
        for (i = 0; i < 69u; i++)
            v5.t[t].p[i] = (int16_t)((i & 1u) ? 30000 : -30000);
    }
    ((uint32_t *)(void *)&v5)[sizeof v5 / 4u - 1u] = proj_hash(&v5, sizeof v5 - 4u);

    /* the record really carries the extremes before the import */
    n = 0;
    for (t = 0; t < PROJ_LT; t++)
        for (i = 0; i < 69u; i++) {
            const param_desc_t *d = param_desc_of(v5.t[t].engine, i);
            if (v5.t[t].p[i] < d->min || v5.t[t].p[i] > d->max)
                n++;
        }
    if (!n) {
        printf("FAIL setup: the V5 record has no out-of-range value\n");
        return 1;
    }
    printf("V5 record: %u of %u stored values are outside their descriptor's range before the import\n",
           (unsigned)n, (unsigned)(PROJ_LT * 69u));

    if (!proj_import(&q, &v5, sizeof v5)) {
        printf("FAIL: proj_import refused the V5 record\n");
        return 1;
    }
    check_rec(&q, "V5 import");

    /* the user preset path, the same rule (upreset.c up_params): a version-3 record keeps raw int16 values */
    {
        up_rec_t r;
        int16_t out[P_COUNT], def[P_COUNT];
        uint32_t i, bad = 0;
        memset(&r, 0, sizeof r);
        r.used = UP_USED;
        r.ver = 3u;
        r.engine = 0u;
        r.np = 69u;
        r.name[0] = 'X';
        for (i = 0; i < 69u; i++)
            r.p[i] = (int16_t)((i & 1u) ? 30000 : -30000);
        for (i = 0; i < P_COUNT; i++)
            def[i] = param_desc_of(0u, i)->def;
        up_params(&r, out, def);
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(0u, i);
            if (out[i] < d->min || out[i] > d->max) {
                if (fails++ < 20)
                    printf("FAIL UP import: param %u (%s) = %d, range %d..%d\n", (unsigned)i,
                           d->label ? d->label : "?", (int)out[i], (int)d->min, (int)d->max);
                bad++;
            }
        }
        checked += (int)P_COUNT;
        if (!bad)
            printf("UP record: every one of the %u parameters is inside its range after the load\n",
                   (unsigned)P_COUNT);
    }
    if (fails)
        printf("proj_range: %d FAIL of %d checks\n", fails, (int)checked);
    else
        printf("proj_range: ok (%d parameters of 6 tracks inside their range after the import)\n", (int)checked);
    return fails != 0;
}
