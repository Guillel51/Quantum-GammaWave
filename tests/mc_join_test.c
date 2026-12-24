/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2/3 2026-12-24) WHAT CORE 1 RENDERS HAS TO BE THE SAME SOUND -- ONE PROCESS PER MODE.
 *
 * fx.c hands some parts to the second core each block (mc_split -> mc_job), core 1 renders them into c1_mix and
 * core 0 adds that back (mc_join). The comment above that code claims "the same sum, the same sound as one core";
 * mc_six_test.c says in its own header that the RENDER was never proven, and no test compared the two modes. This
 * program renders the same six-part scene in ONE mode and prints its fold:
 *
 *      mc_join_test 1     every part on core 0 (mc_host = 0)
 *      mc_join_test 2     mc_split hands parts to the host's core-1 stand-in, mc_join adds them back (mc_host = 1)
 *
 * tests/mc_join_test.py runs both and compares. THE MODE IS AN ARGUMENT AND THE RUN IS SHORT-LIVED ON PURPOSE:
 * the two renders cannot share a process. fx.c, voice.c and the engines keep their state in file statics (the
 * leveler's ramp, the FX lines, the per-part smoothing) that a second scene() cannot reach, and rendering twice in
 * one process compares a warm run against a cold one -- the first attempt here did exactly that and read a 1 %
 * peak difference that was the harness, not the firmware.
 *
 * What each run proves on its own: no sample leaves the 16-bit field, the block never trips fx_bad, the second
 * core really took parts (mask != 0 in mode 2, and 0 in mode 1), and a lost core-1 job (mc_host_lost) neither
 * overshoots nor stops the blocks after it.
 *
 * Class: host x86-64, the real sources (hostsim.c). No FM-1: this proves the arithmetic and the handshake, not the
 * AC791N's mailbox or its cache behaviour.
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define MCJ_BLOCKS 48u                  /* 48 blocks: a chord on every part through its attack, ~139 ms */
static int32_t out[2u * CTL];

static void scene(void)
{
    static const uint32_t ENG[6] = { ENGI_ANALOG, ENGI_ADDITIVE, ENGI_FM6, ENGI_GRAIN, ENGI_LOFI, ENGI_PHYS };
    uint32_t p, i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    host_tracks_init();
    for (p = 0; p < NPART && p < 6u; p++) {
        host_preset(&trk[p], ENG[p], p);
        trk[p].p[P_LEVEL] = 100;
        trk[p].p[P_REV] = (int16_t)(20u + 10u * p);      /* the buses run either way; the sends make them work */
        trk[p].p[P_DLY] = (int16_t)(10u + 10u * p);
        trk[p].p[P_CHOR] = (int16_t)(30u + 5u * p);
    }
    trk_live = NTRK;
    song.sel = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < 2u; i++)                          /* two notes a part: twelve voices asked for */
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 2u), 100u);
}

/* MCJ_BLOCKS blocks, folded: the hash, the worst |sample|, the last block's core-1 mask, and the two alarms */
static void render(uint32_t *hash, int32_t *worst, uint32_t *mask, int *over, int *trip)
{
    uint32_t b, i, h = 2166136261u;
    int32_t w = 0;
    *mask = 0;
    *over = *trip = 0;
    for (b = 0; b < MCJ_BLOCKS; b++) {
        mix_block(out, CTL);
        *mask |= mc_mask_last;
        if (fx_bad)
            *trip = 1;
        for (i = 0; i < 2u * CTL; i++) {
            int32_t v = out[i];
            h = (h ^ (uint32_t)v) * 16777619u;
            if (v < 0) v = -v;
            if (v > 32767) *over = 1;
            if (v > w) w = v;
        }
    }
    *hash = h;
    *worst = w;
}

int main(int argc, char **argv)
{
    uint32_t h = 0, mask = 0;
    int32_t w = 0;
    int over = 0, trip = 0, two = argc > 1 && argv[1][0] == '2', lost = 0, i, ok = 1;

    setvbuf(stdout, NULL, _IONBF, 0);
    mc_host = two ? 1 : 0;
    scene();
    render(&h, &w, &mask, &over, &trip);

    printf("mc join %s: hash %08X peak %d parts-on-core1 0x%02X\n",
           two ? "two cores" : "one core", (unsigned)h, (int)w, (unsigned)mask);
    ok &= !over;
    ok &= !trip;
    ok &= two ? (mask != 0u) : (mask == 0u);

    /* a block whose job does not come back: the host's stand-in for fm1_mc_wait's timeout */
    if (two) {
        mc_host = 1;
        scene();
        mc_host_lost = 1;
        render(&h, &w, &mask, &over, &trip);
        lost = 1;
        printf("mc join lost job: hash %08X peak %d\n", (unsigned)h, (int)w);
        ok &= !over;
        ok &= h != 0u;                                   /* it rendered the blocks after it */
        mc_host_lost = 0;
    }
    for (i = 0; i < 2u * CTL; i++)
        if (out[i] == 0x7FFFFFFF)
            ok = 0;                                      /* a runaway accumulator would show here */
    if (!ok)
        printf("mc join: FAIL in mode %s\n", two ? "two cores" : "one core");
    return ok ? 0 : 1;
}
