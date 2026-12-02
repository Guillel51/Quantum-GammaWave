/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* THE SWEEP'S ORDER IS NOT STATE (FASE ADICIONAL 4).
 *
 * The render sweep draws its screens one after the other in the same process, so anything a screen leaves behind --
 * a clock, a decay stamped in frames, a meter's hold, a counter used as a seed -- was being drawn by every screen
 * after it. Adding the AUTO PAN page at the end of the list moved 312 frames of dust and meters that had nothing to
 * do with it, and the pixel baseline recorded that moved phase as if the drawing had changed.
 *
 * This test pins the property the sweep needs: a screen's picture is a function of the screen and the palette, and
 * of nothing that came before. Each case draws the screen first (its reference), then draws S_FX_APAN -- a real page
 * whose scene plays audio, lights meters and opens a layer -- and then draws the same screen again: every pixel must
 * be the one the reference had, in two palettes (GREY, MONO's set colours, and GAMMA, the default theme).
 *
 *   cc -O1 -w -DUI_NO_DRIFT=1 -DFELUCCA_VERSION=... -Ibuild/gen -Ifirmware/src -Itests \
 *      -o build/host/ui_sweep_order tests/ui_sweep_order_test.c -lm
 *
 * Not a device and not the emulator: tests/ui_render.c's harness drawing into its 240x240 framebuffer. Exit 1 if any
 * screen comes back different, and the count names how many pixels moved.
 */
#include "../build/capture/ui_render_nomain.c"

static uint16_t ref_fb[240 * 240];

static int32_t fb_diff(const uint16_t *a, const uint16_t *b)
{
    int32_t i, n = 0;
    for (i = 0; i < 240 * 240; i++)
        n += a[i] != b[i];
    return n;
}

static const struct { int s; const char *name; } CASES[] = {
    { S_HOME,            "home" },
    { S_HOME_MIX,        "home_mix" },
    { S_HOME_VIZ,        "home_viz" },
    { S_FX,              "fx" },
    { S_MIXER,           "mixer" },
    { S_ROLL_PLAYING,    "roll_playing" },
    { S_LAYER_LOCK,      "layer_lock" },
    { S_EDIT_PEEK,       "layer_edit_peek" },
    { S_HEAD_GLO_TURN,   "head_glo_turn" },
};

int main(void)
{
    static const uint32_t pals[] = { UI_GREY_INDEX, UI_GAMMA_INDEX };
    uint32_t p;
    size_t i;
    int bad = 0;

    for (p = 0; p < sizeof pals / sizeof pals[0]; p++)
        for (i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
            int s = CASES[i].s;
            int32_t moved;

            pal(pals[p]);                        /* the reference: the screen drawn first, in this palette */
            setup(s);
            draw(s);
            memcpy(ref_fb, host_screen, sizeof ref_fb);

            pal(pals[p]);                        /* then a neighbour that does everything a neighbour can do */
            setup(S_FX_APAN);
            draw(S_FX_APAN);
            pal(pals[p]);
            setup(S_HEAD_GLO_TURN);              /* and one that opens a layer over HOME, the two carriers there were */
            draw(S_HEAD_GLO_TURN);
            /* .. and the clock the screens before it in the sweep leave: the scenes advance fm1_ms and ui.frame as
             * they draw (the sweep reaches a screen with the millisecond clock and the frame counter of every screen
             * before it). A per-screen reset has to undo exactly this, so the test does it on purpose: without the
             * reset the screen below is drawn at a different phase and the dust and the meters move. */
            fm1_ms += 320u;
            host_ticks += 320000u;
            ui.frame += 20u;

            pal(pals[p]);                        /* and the screen again: it must be the picture it was */
            setup(s);
            draw(s);
            moved = fb_diff(ref_fb, host_screen);
            printf("ui order: %-22s %-6s %s (%d px moved)\n", CASES[i].name,
                   pals[p] == UI_GREY_INDEX ? "GREY" : "GAMMA", moved ? "FAIL" : "ok", (int)moved);
            if (moved)
                bad++;
        }
    printf("ui order: %s\n", bad ? "FAILED" : "each screen's pixels depend on the screen and the palette only");
    return bad ? 1 : 0;
}
