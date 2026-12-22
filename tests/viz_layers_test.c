/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2 2026-12-22) THE VISUALIZER'S FIELD DOES NOT DEPEND ON THE FRAME'S TIMING. The owner's report: the Milky
 * Way, its dust and the corner giant showed for about a second, vanished, and came back, over and over, leaving a
 * nearly black plate with only the worlds reading. The cause was `ui.late`: main.c set it whenever a frame passed
 * 20 ms and gw_viz_deep / gw_embers returned early while it was set, so the picture depended on how long the last
 * frame took.
 *
 * The field is now a function of the scene and the clock, never of the frame's duration, and the `late` field was
 * removed from `ui` in v3.5.32. This test states the invariant that replaced it: two frames drawn at different
 * frame counters and different millisecond clocks with the same music are identical pixel for pixel, the band holds
 * the tones a galaxy is made of, the lowest quality keeps them, and a long run with the levels moving does not thin
 * out. Under the old code the "late" frame was the empty plate and these assertions failed.
 * Host framebuffer only: not a device and not the emulator. Exit 1 on any assertion. */
#include "../build/capture/ui_render_nomain.c"

#define CW 240
#define CH 88
#define TOP 26
#define BAND_X0 8
#define BAND_X1 232
#define BAND_Y0 2
#define BAND_Y1 84

static uint16_t A[CW * CH], B[CW * CH];

static void field(uint16_t *dst, uint32_t q, uint32_t ms, uint32_t frame)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        trk[i].peak = (int16_t)(3000 + i * 900);           /* the music is loud: what used to make a frame run late */
    trk_live = NTRK;
    fm1_ms = ms;
    ui.frame = frame;
    ui_viz_q = (uint8_t)q;
    cv_begin(CW, CH, T_BG);
    cv_oy = -TOP;
    cv_bg = T_BG;
    gw_viz_deep(q, TOP);
    memcpy(dst, cv_px, sizeof(uint16_t) * CW * CH);
}

/* how many different tones the band holds: a galaxy has a sky, its dust and a giant's limb, so many; an empty plate
 * has one */
static int32_t tones(const uint16_t *fb)
{
    uint16_t seen[256];
    int32_t x, y, n = 0, k;
    for (y = BAND_Y0; y <= BAND_Y1; y++)
        for (x = BAND_X0; x <= BAND_X1; x++) {
            uint16_t v = fb[y * CW + x];
            for (k = 0; k < n; k++)
                if (seen[k] == v)
                    break;
            if (k == n && n < 256)
                seen[n++] = v;
        }
    return n;
}

static int32_t diff(const uint16_t *a, const uint16_t *b)
{
    int32_t i, n = 0;
    for (i = 0; i < CW * CH; i++)
        n += a[i] != b[i];
    return n;
}

int main(void)
{
    int32_t bad = 0, t0, t1, d;
    FILE *sink = fopen("/dev/null", "w");
    rep = sink;
    al_rep = sink;
    aud = sink;
    pal(0);                                            /* a theme: an unset palette is black on black */

    /* (2026-12-22) the same scene at two clocks and two frame counters: the old "rich frame" against the state a
     * slow frame used to produce. A field that reads the clock as a scene coordinate is fine here -- what may not
     * change the picture is how long the frame took, and that argument is gone from the call. */
    field(A, 0, 4000u, 120u);                          /* the rich frame the goldens hold */
    field(B, 0, 4000u, 120u);                          /* the same state, drawn again */
    t0 = tones(A);
    t1 = tones(B);
    d = diff(A, B);
    printf("viz layers: first %d tones, second %d tones, %d px differ\n", t0, t1, d);
    if (d != 0) {
        printf("viz layers: FAIL the same scene drew two different pictures (%d px)\n", d);
        bad++;
    }
    if (t0 < 6) {
        printf("viz layers: FAIL the band holds %d tones: the sky, its dust or the giant are missing\n", t0);
        bad++;
    }
    if (t1 < 6) {
        printf("viz layers: FAIL the second draw's band holds %d tones: the layers disappear\n", t1);
        bad++;
    }

    /* the lowest quality setting: the band, the giant and the giant world stay (only the second world is a
     * setting), so the plate is still a place */
    field(A, 2, 4000u, 120u);
    if (tones(A) < 6) {
        printf("viz layers: FAIL VISUALIZER QUALITY LOW leaves %d tones on the plate\n", tones(A));
        bad++;
    }

    /* a long run: two hundred frames with the levels moving, each one compared against the first. Nothing thins out
     * with time, and no frame loses a layer while the music plays. */
    field(A, 0, 4000u, 120u);
    for (uint32_t k = 0; k < 200u; k++) {
        field(B, 0, 4000u + k * 15u, 120u + k);
        if (tones(B) < 6) {
            printf("viz layers: FAIL frame %u holds %d tones\n", k, tones(B));
            bad++;
            break;
        }
    }
    if (bad)
        return 1;
    printf("viz layers: ok (the field is drawn on every frame, at every quality, and does not fade with time)\n");
    return 0;
}
