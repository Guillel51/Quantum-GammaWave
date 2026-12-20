/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2, 2026-12-20) params_by_count() MUST SURVIVE EVERY np A RECORD CAN HOLD.
 *
 * It maps a stored parameter block of `np` values onto today's P_* order: the common ones by place, the eight
 * engine ones (P_E0..) at the end. `nc = np - 8u` was unsigned, so a record with fewer than eight parameters
 * wrapped it to ~4.29e9 and the second loop read in[nc + i], far outside the caller's array: up_params() reads
 * a user preset's record and gives it a stack array of UP_PMAX * 2 values, so np = 0..7 from a corrupt or
 * hand-made bank was an out-of-bounds read on the host and a bus fault on a unit. The fix sends such a record
 * to the defaults, because a block that small has no engine parameters at all.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o /tmp/qgt/params_count tests/params_count_test.c -lm
 *   /tmp/qgt/params_count
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../firmware/src/core.h"

static int fails;
static void eq(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

int main(void)
{
    int16_t in[P_COUNT], def[P_COUNT], out[P_COUNT];
    uint32_t i, np;

    for (i = 0; i < P_COUNT; i++) {
        in[i] = (int16_t)(i + 1);
        def[i] = (int16_t)(-(int32_t)i - 1);
    }

    /* np = 0..7: no engine block, every value its default, and not one byte outside `in` is read */
    for (np = 0; np < 8u; np++) {
        char what[72];
        memset(out, 0x55, sizeof out);
        params_by_count(out, in, np, def);
        snprintf(what, sizeof what, "np=%u: all %u values are the defaults", (unsigned)np, (unsigned)P_COUNT);
        int ok = 1;
        for (i = 0; i < P_COUNT; i++)
            ok = ok && out[i] == def[i];
        eq(what, ok);
    }

    /* np = 8: the eight engine parameters are the record's 0..7, everything else is a default */
    params_by_count(out, in, 8u, def);
    eq("np=8: the engine block is in[0..7]", out[P_E0] == 1 && out[P_E0 + 7] == 8);
    eq("np=8: the common parameters are the defaults", out[0] == def[0] && out[P_E0 - 1] == def[P_E0 - 1]);

    /* np = P_COUNT: identity, the case every current record uses */
    for (i = 0; i < P_COUNT; i++)
        in[i] = (int16_t)(1000 + i);
    params_by_count(out, in, P_COUNT, def);
    eq("np=P_COUNT: identity", memcmp(out, in, sizeof out) == 0);

    /* np = 69 (a FUN5 project): the first 61 are its own, the rest are defaults, the engine block is in[61..68] */
    params_by_count(out, in, 69u, def);
    eq("np=69: common by place", out[0] == 1000 && out[60] == 1060);
    eq("np=69: the rest are defaults", out[61] == def[61]);
    eq("np=69: the engine block is in[61..68]", out[P_E0] == 1061 && out[P_E0 + 7] == 1068);

    if (fails)
        printf("params_count: %d FAIL\n", fails);
    else
        printf("params_count: ok (np 0..7 defaults, 8, 69 and P_COUNT)\n");
    return fails != 0;
}
