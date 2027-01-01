/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/5) HOME > MIXER: the voice load and the master limiter feedback come from real measurements.
 *
 * hv_mix draws the pool's active voices (all parts, /12) and a LIM mark that lights when fx_lim_env()
 * is above FX_LIM_T, in the MIXER title row. This test uses its drawn pixels:
 *   - with no active voices the title shows 0/12; activating real voices changes it in that row;
 *   - with the limiter open (lim_env == LIM_T) the LIM mark is absent; a real envelope above the threshold
 *     adds and lights it, and hv_view_sig() notices the change without ui.force;
 *   - the audio path is untouched: these are reads of voice.active and the fx.c envelope.
 */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

#define FB_X0 10
#define FB_Y0 24
#define FB_W  150
#define FB_H  20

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
    voice_live = 0;
    ui.force = 1;
    frames(64);
    fb_snap(base);

    /* real voice load: 5 active voices in the pool -> 5/12 */
    for (i = 0; i < 5u; i++)
        V(&trk[i < 3u ? 0u : 1u], i < 3u ? i : i - 3u).active = 1;
    voice_live = 5;
    ui.force = 1;
    frames(64);
    fb_snap(shot);
    ok = fb_diff(base, shot, &x0, &x1, &y0, &y1, &n);
    ok &= x0 + FB_X0 >= 10 && x1 + FB_X0 <= 159 && y0 + FB_Y0 >= 24 && y1 + FB_Y0 <= 43;
    ok &= x1 + FB_X0 >= 50;                         /* the "5" digit follows "MIXER " in the title */
    bad += mfcheck("MIXER title shows the real pool load (0/12 -> 5/12) in its row", ok);

    /* limiter opens: the LIM mark lights from the real fx_lim_env() threshold */
    for (p = 0; p < NTRK; p++)
        for (v = 0; v < NVOICE; v++)
            V(&trk[p], v).active = 0;
    voice_live = 0;
    ui.force = 1;
    frames(64);
    fb_snap(base);
    lim_env = FX_LIM_T + 4096;
    ui.force = 0;                                   /* no forced redraw: hv_view_sig must see it */
    frames(64);
    fb_snap(shot);
    ok = fb_diff(base, shot, &x0, &x1, &y0, &y1, &n);
    ok &= y0 + FB_Y0 >= 24 && y1 + FB_Y0 <= 43;
    ok &= x1 + FB_X0 >= 90;                         /* the LIM mark extends the title past "MIXER 0/12" */
    bad += mfcheck("MIXER lights LIM from a real limiter envelope above FX_LIM_T (sig redraw, no force)", ok);

    lim_env = FX_LIM_T;
    ui.force = 0;
    frames(64);
    ok = 1;
    for (y0 = 0; y0 < FB_H; y0++)
        for (x0 = 0; x0 < FB_W; x0++)
            ok &= host_screen[(FB_Y0 + y0) * 240u + (uint32_t)(FB_X0 + x0)] == base[y0 * FB_W + x0];
    bad += mfcheck("MIXER removes LIM when the limiter envelope is open again (sig redraw)", ok);

    printf("mixfb: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
