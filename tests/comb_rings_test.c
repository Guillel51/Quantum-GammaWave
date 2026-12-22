/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3 seis pistas) THE COMB'S LAZY RINGS SAY NOTHING NEW UP TO THREE PARTS.
 *
 * comb_buf was NTRK fixed lines in .pool (1 024 B a part, used or not). It is now COMB_RINGS lines taken when a part's
 * TYPE goes to COMB and given back when it leaves. This test renders the COMB preset (ANALOG 36_COMB_PLUCK) on one, two
 * and three parts and holds the samples to the hash of the fixed-line build: identical, bit for bit, as long as no more
 * than COMB_RINGS parts ask at once. The last line renders every part on the COMB -- more parts than rings -- and only
 * asks that it stays a signal: no silence and no run-away level, because from there the policy is the dry fallback and
 * the samples are meant to differ.
 *
 * Class: host x86-64, the real sources (hostsim.c includes voice.c and fx.c). No FM-1 here. */

#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t out[2 * 4096];
static int bad;

static void check(const char *what, int ok, uint32_t parts)
{
    printf("COMB RINGS: %-58s parts %u %s\n", what, (unsigned)parts, ok ? "ok" : "FAIL");
    bad += !ok;
}

static uint32_t comb_preset(void)
{
    uint32_t i;
    for (i = 0; i < ENGINES[ENGI_ANALOG]->npresets; i++)
        if (!strcmp(PRN_OFS(ENGINES[ENGI_ANALOG], i), "36_COMB_PLUCK"))
            return i;
    return 0;
}

/* the samples of a scene, hashed: `parts` parts, every one of them on the COMB, one note each */
static void render(uint32_t parts, uint64_t *hash, int32_t *peak_out)
{
    uint32_t b, i, k;
    uint64_t h = 1469598103934665603ull;
    int32_t peak = 0;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    for (i = 0; i < NPART; i++) {
        host_preset(&trk[i], ENGI_ANALOG, comb_preset());
        trk[i].p[P_FTYPE] = FT_COMB;
        trk[i].p[P_VOICE] = V_POLY;
        trk[i].p[P_SUS] = 110;
    }
    trk_live = parts < (uint32_t)NTRK ? parts : (uint32_t)NTRK;
    song.sel = 0;
    for (k = 0; k < parts && k < (uint32_t)NTRK; k++)
        trk_note_on(&trk[k], 48u + 5u * k, 100);
    for (b = 0; b < 400u; b++) {
        mix_block(out, 32);
        for (i = 0; i < 64u; i++) {
            int32_t s = out[i] > 0 ? out[i] : -out[i];
            if (s > peak)
                peak = s;
            h = (h ^ (uint32_t)out[i]) * 1099511628211ull;
        }
    }
    *hash = h;
    *peak_out = peak;
}

/* each render's hash on the fixed-line build: measured before the rings went lazy, and held from here on */
static const uint64_t BEFORE[3] = {0x25e9a92b10b940bdull, 0xd7ba0e63d474f5d3ull, 0x6ba2e05cdf53723cull};

int main(void)
{
    uint64_t h;
    int32_t peak;
    uint32_t i;
    for (i = 1; i <= 3u; i++) {
        render(i, &h, &peak);
        check("the samples are the fixed-line build's, bit for bit", i <= 3u && h == BEFORE[i - 1u], i);
    }
    render((uint32_t)NPART, &h, &peak);
    check("more parts than rings: still a signal, no silence and no runaway", peak > 2000 && peak < 30000,
          (uint32_t)NPART);
    return bad != 0;
}
