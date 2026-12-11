/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* THE WAVETABLE'S ROWS ARE SHARED, AND THIS IS THE PROOF THEY STILL ARE.
 *
 * (v3.4.4) WT_GEN keeps 21 rows instead of 24 because three of the 24 frames are the same bytes: the first
 * frame carries no harmonic past level 2's limit, so L0 F0, L1 F0 and L2 F0 come out identical, and L0 F6
 * and L1 F6 too. wt_gen_init() builds a row, compares it with the ones already there and points the frame at
 * the first equal one; wt_pts() reads through WT_ROW.
 *
 * The hash of the render (tests/wt_equiv_test.c, 105387DD) proves the sound did not change. This test proves
 * the reason it cannot: exactly 21 different rows exist, every frame points inside them, and the two groups
 * are the expected ones. If the harmonic table ever changes so the count is not 21, this fails before the
 * firmware writes a row it has no room for. */
#define main hostsim_main
#include "hostsim.c"
#undef main

#include <stdio.h>

int main(void)
{
    int bad = 0;
    uint32_t l, f, i, k, j, rows = 0, seen[3 * WT_FRAMES];
    lz4_tables_need();
    sine_init();
    wt_gen_init();
    for (k = 0; k < 3u * WT_FRAMES; k++) {
        if (WT_ROW[k] >= WT_ROWS) {
            printf("wt rows: frame %u points at row %u, past %u\n", k, WT_ROW[k], (unsigned)WT_ROWS);
            bad++;
        }
    }
    /* every row the map uses, and only those */
    for (k = 0; k < 3u * WT_FRAMES; k++) {
        uint32_t first = 1;
        for (j = 0; j < k; j++)
            if (WT_ROW[j] == WT_ROW[k])
                first = 0;
        if (first)
            seen[rows++] = WT_ROW[k];
    }
    if (rows != WT_ROWS) {
        printf("wt rows: %u different rows, WT_ROWS is %u (re-derive it in tools/gen_tables.py)\n", rows,
               (unsigned)WT_ROWS);
        bad++;
    }
    /* two rows that are not the same pointer must not be the same bytes, or the map lost a share */
    for (l = 0; l < WT_ROWS; l++)
        for (f = l + 1u; f < WT_ROWS; f++) {
            int same = 1;
            for (i = 0; i < WT_PTS_H; i++)
                if (WT_GEN[l * WT_PTS_H + i] != WT_GEN[f * WT_PTS_H + i])
                    same = 0;
            if (same) {
                printf("wt rows: rows %u and %u are the same bytes and are kept twice\n", l, f);
                bad++;
            }
        }
    /* the known groups: the first frame of every level is one row, and F6 in levels 0 and 1 */
    if (WT_ROW[0] != WT_ROW[WT_FRAMES] || WT_ROW[0] != WT_ROW[2 * WT_FRAMES]) {
        printf("wt rows: the first frame is not shared by the three levels\n");
        bad++;
    }
    if (WT_ROW[6] != WT_ROW[WT_FRAMES + 6]) {
        printf("wt rows: frame 6 is not shared between levels 0 and 1\n");
        bad++;
    }
    if (!bad)
        printf("wt rows: %u rows for %u frames, all shared where they are equal, none twice   ok\n", rows,
               (unsigned)(3 * WT_FRAMES));
    return bad ? 1 : 0;
}
