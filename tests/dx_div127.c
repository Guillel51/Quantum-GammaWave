/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 5/10) dx_blend() against the division it replaced, over its WHOLE input domain.
 *
 * The morph loop asks for `a + (b - a) * m / 127` with a, b and m in 0..127 -- every value a patch value
 * and a MORPH setting can hold -- so 128 x 128 x 128 = 2 097 152 cases, all of them, and each one has to
 * give the same integer the division gave, sign and truncation included. A magic multiply that is off by
 * one at an exact multiple (127, 254, 16129) is exactly the failure this catches and a spot check does
 * not: half the domain is negative when b < a.
 *
 * The second half walks the dividend itself, positive and negative, with a = 0, b = x, m = 1, which reaches
 * every |x| <= 16 129 (the product's whole range) through the real function, not through a copy of the formula.
 *
 * Convention of the other tests/ files: include the firmware once, call what the engines call. */
#include <stdio.h>

#include "../web/emu/felucca_web.c"

int main(void)
{
    long n = 0;
    int a, b, m, bad = 0;
    for (a = 0; a <= 127; a++)
        for (b = 0; b <= 127; b++)
            for (m = 0; m <= 127; m++) {
                int32_t want = a + ((b - a) * m) / 127, got = dx_blend(a, b, m);
                n++;
                if (want != got) {
                    if (bad++ < 8)
                        printf("dx_div127: a %d b %d m %d: division %d, dx_blend %d\n", a, b, m, (int)want, (int)got);
                }
            }
    printf("dx_div127: %ld blends of a patch value (a, b, m in 0..127): %d differ\n", n, bad);
    for (b = -16129; b <= 16129; b++) {
        int32_t want = b / 127, got = dx_blend(0, b, 1);
        if (want != got) {
            if (bad++ < 16)
                printf("dx_div127: x %d: division %d, dx_blend %d\n", b, (int)want, (int)got);
        }
    }
    printf("dx_div127: the dividend from -16129 to 16129: %s\n", bad ? "DIFFERS" : "exact, both signs");
    return bad ? 1 : 0;
}
