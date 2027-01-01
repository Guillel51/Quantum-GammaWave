/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/5) HOME > MIXER: the voice load and the master limiter feedback come from real measurements.
 *
 * hv_mix draws the pool's active voices (all parts, /12) and a LIM mark that lights when fx_lim_env()
 * is above FX_LIM_T. This test uses the drawn pixels of the last row:
 *   - with no active voices the row shows 0/12; activating real voices changes it (and only that row);
 *   - with the limiter open (lim_env == LIM_T) the LIM mark is dim; a real envelope above the threshold
 *     lights it, and hv_view_sig() notices the change without ui.force;
 *   - the audio path is untouched: these are reads of voice.active and the fx.c envelope.
 */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

#define FB_X0 10
#define FB_Y0 188
#define FB_W  220
#define FB_H  16

static void fb_snap(uint16_t *dst)
{
    int32_t x, y;
    for (y = 0; y < FB_H; y++)
        for (x = 0; x < FB_W; x++)
            dst[y * FB_W + x] = host_screen[(FB_Y0 + y) * 240u + (FB_X0 + x)];
}

static int fb_diff(const uint16_t *a, const uint16_t *b, int32_t *x0, int32_t *x1, int32_t *y0, int32_t *y1,
                   uint32_t *n)
{
    int32_t x, y;
    *x0 = FB_W; *y0 = FB_H; *x1 = -1; *y1 = -1; *n = 0;
    for (y = 0; y < FB_H; y++)
        for (x = 0; x < FB_W; x++)
            if (a[y * FB_W + x] != b[y * FB_W + x]) {
                *n += 1;
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
            }
    return *n != 0;
}

static int mfcheck(const char *what, int ok)
{
    printf("mixfb: %-76s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

int main(void)
{
    static uint16_t base[FB_W * FB_H], shot[FB_W * FB_H];
    int32_t x0, x1, y0, y1;
    uint32_t n, i, p, v;
    int bad = 0, ok;

    setvbuf(stdout, NULL, _IONBF, 0);
    ui_power_on();
    ui.home = 1;
    ui.home_viz = 0;
    ui.home_view = HV_MIX;
    sys_load = LOAD_FULL;
    ui_prefs |= PREF_ANIM_OFF;
    for (p = 0; p < NTRK; p++) {
        trk[p].vu = 0;
        trk[p].peak = 0;
        for (v = 0; v < NVOICE; v++)
            V(&trk[p], v).active = 0;
    }
    lim_env = FX_LIM_T;
    ui.force = 1;
    frames(64);
    fb_snap(base);

    /* real voice load: 5 active voices in the pool -> 5/12 */
    for (i = 0; i < 5u; i++)
        V(&trk[i < 3u ? 0u : 1u], i < 3u ? i : i - 3u).active = 1;
    ui.force = 1;
    frames(64);
    fb_snap(shot);
    ok = fb_diff(base, shot, &x0, &x1, &y0, &y1, &n);
    ok &= x0 + FB_X0 >= 10 && x0 + FB_X0 <= 130 && y0 + FB_Y0 >= 192 && y1 + FB_Y0 <= 203;
    ok &= x1 + FB_X0 >= 62;                         /* the "5" digit is drawn at x 62 */
    bad += mfcheck("MIXER last row shows the real pool load (0/12 -> 5/12), only in that row", ok);

    /* limiter opens: the LIM mark lights from the real fx_lim_env() threshold */
    for (p = 0; p < NTRK; p++)
        for (v = 0; v < NVOICE; v++)
            V(&trk[p], v).active = 0;
    ui.force = 1;
    frames(64);
    fb_snap(base);
    lim_env = FX_LIM_T + 4096;
    ui.force = 0;                                   /* no forced redraw: hv_view_sig must see it */
    frames(64);
    fb_snap(shot);
    ok = fb_diff(base, shot, &x0, &x1, &y0, &y1, &n);
    ok &= x0 + FB_X0 >= 170 && y0 + FB_Y0 >= 192 && y1 + FB_Y0 <= 203;
    bad += mfcheck("MIXER lights LIM from a real limiter envelope above FX_LIM_T (sig redraw, no force)", ok);

    lim_env = FX_LIM_T;
    ui.force = 0;
    frames(64);
    fb_snap(shot);
    ok = 1;
    for (y0 = 194; y0 <= 203; y0++)
        for (x0 = 176; x0 <= 229; x0++)
            ok &= host_screen[y0 * 240u + (uint32_t)x0] == base[(y0 - FB_Y0) * FB_W + (x0 - FB_X0)];
    bad += mfcheck("MIXER returns LIM to dim when the limiter envelope is open again", ok);

    printf("mixfb: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
