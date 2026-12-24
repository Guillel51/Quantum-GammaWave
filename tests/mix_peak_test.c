/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* HOME > MIXER: the peak's tick says WHERE the level reached, not only THAT it peaked.
 *
 * The desk's meters (firmware/src/ui_homeviews.c hv_mix) draw each track's level as nine cells and the
 * block's peak (trk[].peak, the number fx.c publishes) as a tick. The tick used to sit at one fixed x past
 * the meter, so the screen could say "something peaked" -- and only the accent, at 97 %, said how hard --
 * but never at what level, while OVERVIEW's cap placed the same number on its bar. Two screens, one datum,
 * two meanings. The tick is on the meter now, at the level it reached.
 *
 * What this checks, on the drawn pixels of T4's row (the harness' host_screen, no hardware):
 *   - a peak of 50 % puts the tick at the meter's half way mark (x 92..93) and nowhere else;
 *   - a peak of 88 % puts it further along (x 115..116), i.e. the x carries the value;
 *   - nothing is drawn at x 127..128, where the fixed dot used to be, with or without a peak;
 *   - both are 2 x 4 px, inside the band the level's cells occupy (rows y + 2..y + 5).
 * ANIM OFF keeps the embers still, so the only pixels that may differ between the two peaks are the tick's.
 * tests/run_tests.sh runs it as "HOME > MIXER: the peak tick stands at the level it reached".
 */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

#define MP_X0 56                      /* the band under test: the meter (62..125) and the old dot (127..128) */
#define MP_ROW_Y (HV_MIX_ROW(3))    /* (FASE 1/10 2026-12-24) T4's row, from the view's own row macro. It used to be
                                       * HV_MIX_ROW_Y0 + 3 * HV_MIX_ROW_PITCH, and with six tracks the pitch is 18, not
                                       * 22: the test read a row two pixels above T4's and the tick read empty. That is
                                       * the third time this file copied the view's arithmetic instead of calling it
                                       * (12 -> 22 -> 18); HV_MIX_ROW() is the view's number now. */
#define MP_TICK_Y0 (MP_ROW_Y + 2)     /* the tick: cv_rect(62 + pk * 61 / 100, y + 2, 2, 4) */
#define MP_TICK_Y1 (MP_ROW_Y + 5)
#define MP_Y0 (MP_ROW_Y + 1)          /* the band: the meter's own six rows, hv_seg(62, y + 1, 62, 6, ...). It used to
                                       * start two rows above the tick; with the row at 13 px that upper margin reaches a
                                       * highlight row (y - 1) that the peak also touches, and this test does not judge
                                       * it: it measures the tick on the meter. */
#define MP_W  76
#define MP_H  6

static void mp_snap(uint16_t *dst)
{
    int32_t x, y;
    for (y = 0; y < MP_H; y++)
        for (x = 0; x < MP_W; x++)
            dst[y * MP_W + x] = host_screen[(MP_Y0 + y) * 240u + (MP_X0 + x)];
}

/* the box (in MP_ coordinates) where a and b differ; 0 when they are the same everywhere */
static int mp_diff(const uint16_t *a, const uint16_t *b, int32_t *x0, int32_t *x1, int32_t *y0, int32_t *y1, uint32_t *n)
{
    int32_t x, y;
    *x0 = MP_W; *y0 = MP_H; *x1 = -1; *y1 = -1; *n = 0;
    for (y = 0; y < MP_H; y++)
        for (x = 0; x < MP_W; x++)
            if (a[y * MP_W + x] != b[y * MP_W + x]) {
                *n += 1;
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
            }
    return *n != 0;
}

/* the panel settled on MIXER with T4's peak at `pk` (trk[].peak, 0..32767): its row as drawn */
static void mp_row(uint16_t *dst, int32_t pk)
{
    ui.force = 1;
    trk[3].peak = (int16_t)pk;
    frames(64);
    mp_snap(dst);
}

static int test_mix_peak_tick(void)
{
    static uint16_t none[MP_W * MP_H], half[MP_W * MP_H], high[MP_W * MP_H], old[MP_W * MP_H];
    int32_t x0, x1, y0, y1;
    uint32_t n;
    int ok = 1;
    uint32_t p0 = ui_prefs;
    ui_power_on();
    ui.home = 1;
    ui.home_viz = 0;
    ui.home_view = HV_MIX;
    sys_load = LOAD_FULL;
    ui_prefs |= PREF_ANIM_OFF;                     /* the embers stay still: only the tick may differ */
    trk[3].p[P_LEVEL] = 100;
    trk[3].vu = 0;                                 /* no level: the tick is the only thing in the band */
    trk[3].peak = 0;
    ui.force = 1;
    frames(64);
    mp_snap(none);
    mp_row(half, 16384);                           /* 50 %: x = 62 + 50 * 61 / 100 = 92 */
    ok &= mp_diff(none, half, &x0, &x1, &y0, &y1, &n);
    ok &= x0 + MP_X0 == 92 && x1 + MP_X0 == 93;    /* the tick is where the level reached */
    ok &= y0 + MP_Y0 == MP_TICK_Y0 && y1 + MP_Y0 == MP_TICK_Y1;    /* 2 x 4 px, on the meter's own rows */
    ok &= n == 8u;                                 /* and nothing else moved */
    mp_row(high, 28835);                           /* 88 %: x = 62 + 88 * 61 / 100 = 115 */
    ok &= mp_diff(none, high, &x0, &x1, &y0, &y1, &n);
    ok &= x0 + MP_X0 == 115 && x1 + MP_X0 == 116;  /* the same number, further along: x carries the value */
    ok &= y0 + MP_Y0 == MP_TICK_Y0 && y1 + MP_Y0 == MP_TICK_Y1;
    ok &= n == 8u;
    /* the fixed dot the desk used to draw past the meter (x 127..128) is gone: neither peak leaves a pixel
     * there, and the band it occupied is the panel's own background in both */
    {   int32_t i;
        ok &= half[(MP_TICK_Y0 - MP_Y0) * MP_W + (127 - MP_X0)] == none[(MP_TICK_Y0 - MP_Y0) * MP_W + (127 - MP_X0)];
        ok &= high[(MP_TICK_Y0 - MP_Y0) * MP_W + (127 - MP_X0)] == none[(MP_TICK_Y0 - MP_Y0) * MP_W + (127 - MP_X0)];
        for (i = 0; i < MP_H; i++)
            ok &= half[i * MP_W + (128 - MP_X0)] == none[i * MP_W + (128 - MP_X0)];
    }
    /* the accent at the top: 100 % is still marked, as it was */
    mp_row(old, 32767);
    ok &= mp_diff(none, old, &x0, &x1, &y0, &y1, &n);
    ok &= x0 + MP_X0 == 123 && x1 + MP_X0 == 124;  /* the meter's last cell */
    ui_prefs = p0;
    ui.home = 0;
    ui.force = 1;
    return check("HOME > MIXER: the peak tick stands at the level it reached (50 % and 88 % in different places, "
                 "nothing left at the old fixed dot)", ok);
}

int main(void)
{
    return test_mix_peak_tick();
}
