/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (c) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* WHAT A FORCED REPAINT OF HOME'S BODY ASKS THE COMPOSITOR TO DO, counted instead of timed.
 *
 *   tests/ui_work            (built by the suite, not run by it)
 *
 * (FASE 5/8 2026-12-28) The render cost was being read off `frame_bench`'s wall clock, and that clock is not fit
 * for an A/B on this host: the same binary, same scene and same iteration count answered 6 004 us and 2 852 us
 * for PERFORMANCE's forced repaint in two runs ten minutes apart -- a 2.1x swing with no code change -- so the
 * 8.7 ms the phase's antecedent quotes, and any "gain" measured against it, is partly the host's mood. These
 * counters come from the harness itself (ui_render's GFX_HOOK_FILL: `n_fill` counts cv_rect calls, `px_fill`
 * the pixels they paint after clipping) and do not move between runs, so a change to how much a screen asks for
 * can be compared without a clock at all.
 *
 * What it answers, per screen, for one forced body repaint (ui.force set, the body drawn into a canvas):
 *   calls     cv_rect calls the body asks for
 *   px        pixels those calls paint (the work that reaches the canvas)
 *   draw px   the same for the whole ui_draw(), body and page
 *
 * The pixels are the load-bearing number: a change meant to be invisible must keep `px` and `draw px` identical
 * while `calls` falls. tests/ui_pixels.py is the other half -- it proves the frames themselves are unchanged.
 *
 * Host x86-64, the compositor's own arithmetic: not a cycle count of the AC791N and not a reading from an FM-1.
 */
#include "../build/capture/ui_render_nomain.c"

int main(void)
{
    FILE *sink = fopen("/dev/null", "w");
    uint32_t k;

    rep = sink;
    al_rep = sink;
    aud = sink;
    state();
    pal(UI_QUANTUM_INDEX);
    fm1_ms = 10000u;
    printf("ui_work: what one forced repaint asks a home screen to draw (host x86, counted, not timed)\n");
    printf("  %-12s %8s %10s %10s\n", "screen", "calls", "px", "draw px");
    for (k = 0; k < 3u; k++) {
        uint64_t calls, px, whole;
        setup(k == 0 ? S_HOME_OVERVIEW : k == 1 ? S_HOME_MIX : S_HOME_PERF);
        frames(6);                                  /* the screen settled: holds and envelopes at rest */
        ui.frame = 10000000u;                       /* the same phase in every run */
        n_fill = 0;
        px_fill = 0;
        ui.force = 1;
        graph_home_view(ACC);
        calls = n_fill;
        px = px_fill;
        px_fill = 0;
        ui.force = 1;
        ui_draw();
        whole = px_fill;
        printf("  %-12s %8llu %10llu %10llu\n", k == 0 ? "overview" : k == 1 ? "mixer" : "performance",
               (unsigned long long)calls, (unsigned long long)px, (unsigned long long)whole);
    }
    return 0;
}
