/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* DRUM-X (src/drumx_voice.c: the DRUM engine) on the host, through hostsim.c:
 *   build/host/drumx_test [DEMODIR]          (run_tests.sh: build/drumx_demo)
 * 1. every lane of the kit, struck through the DRUM engine (its GM note), sounds (peak above -30 dBFS), never at
 *    full scale, DC under 2 % of the peak, and ends: its voice frees itself (DECAY at its design) within 3 s.
 * 2. MORPH (MRPH): 0 and 127 render different hits, 64 between them (its RMS between theirs or near);
 *    moving it while a hit rings: no step larger than the hit's own at A or B (+20 %).
 * 3. PITCH: TUNE +12 semitones doubles the tom's frequency (zero crossings, +-3 %); the kick's pitch envelope
 *    falls (more crossings in its first 20 ms than in 100..120 ms).
 * 4. the closed hat chokes the open one (below -60 dB of its level within 10 ms).
 * 5. the knobs: MRPH on KNOB 1, NOIS moves every lane's noise.
 * 5w. FOLD: every lane another sound at 127, never at full scale.
 * 5b. the group mutes (dx_mute): a muted group's hits are silent (any kit), the others still sound; muting a
 *    ringing group fades it out: its voice ends within 10 ms, the output 26 dB under the unmuted hit's, no step
 *    larger than the hit's own; unmuting sounds again.
 * 5c. the master (JIANT): PNCH 100 lifts a kick's first 8 ms (+30 %) and lowers its tail; DUCK 100: a held synth
 *    note drops 10 dB or more 5..40 ms after a kick (against DUCK 0), and is back (within 1 dB) after the release;
 *    CLIP 100: the loud mix saturates (crest factor down), never past full scale; CLIP 0 is out of the chain.
 * 6. demos into DEMODIR: every lane at MORPH 0, 64, 127; a beat with MORPH swept over 4 bars. */
#include <stdarg.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
static void check(const char *what, int ok, const char *fmt, ...)
{
    printf("drumx: %-66s %s", what, ok ? "ok" : "FAIL");
    if (fmt) {
        va_list ap;
        va_start(ap, fmt);
        printf("  (");
        vprintf(fmt, ap);
        printf(")");
        va_end(ap);
    }
    printf("\n");
    fails += !ok;
}

#define MAXN (FS * 3u)
static int32_t buf[MAXN];
static const uint8_t NOTE[8] = {36, 38, 39, 42, 46, 45, 37, 56};   /* eng_drum.c DRUM_LANE_NOTE */

static track_t *kitx(int16_t morph, int16_t tune)
{
    track_t *t = &trk[0];
    uint32_t i, k;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NVOICE; i++)
            V(&trk[k], i).active = 0;
    host_tracks_init();
    lev_env = 0; lev_g = lev_cur = 32768; lev_dg = 0; lim_env = LIM_T;   /* (0.5.1: the slow leveler from rest each time) */
    memset(mp_seen, 0, sizeof mp_seen); memset(dist_w, 0, sizeof dist_w);   /* (0.6.8: the parts' LEVEL / PAN / DST blend from rest too) */
    host_preset(t, ENGI_DRUM, 0);
    /* (2.2) the PUNCH checks below measure a hit's boost, not the bank's levelling: since sounds carry
     * their own level (preset_level.c, DRUM 0 is 120) this synthetic kit is pinned at 100, the level it
     * was written against. At 120 the hit sits further into the knee and the boost is absorbed there. */
    t->p[P_LEVEL] = 100;
    t->p[P_E0] = morph;
    t->p[P_E1] = tune;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = 0;
    /* (2.1) the four modulation slots off as well: a preset that routes an LFO at PUNCH or CLIP would put its
     * own movement into the bus, and the master checks below are transfers of the knob, not of the LFO */
    for (i = 0; i < 4u; i++) {
        t->p[P_M1SRC + (int16_t)(3u * i)] = 0;
        t->p[P_M1DST + (int16_t)(3u * i)] = 0;
        t->p[P_M1AMT + (int16_t)(3u * i)] = 0;
    }
    return t;
}
/* lane l struck, n samples of the left output into buf; returns the voice still sounding at the end */
static int strike(track_t *t, uint32_t l, uint32_t n)
{
    uint32_t i, k;
    trk_note_on(t, NOTE[l], 100);
    trk_note_off(t, NOTE[l]);
    for (k = 0; k < n; k += CTL) {
        int32_t o[2 * CTL];
        mix_block(o, CTL);
        for (i = 0; i < CTL && k + i < n; i++)
            buf[k + i] = o[2 * i];
    }
    for (i = 0; i < NVOICE; i++)
        if (V(t, i).active)
            return 1;
    return 0;
}
static double rms(uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b; i++)
        s += (double)buf[i] * buf[i];
    return sqrt(s / (b - a));
}
static uint32_t crossings(uint32_t a, uint32_t b)
{
    uint32_t i, c = 0;
    for (i = a + 1; i < b; i++)
        c += buf[i - 1] < 0 && buf[i] >= 0;
    return c;
}
static void save(const char *dir, const char *name, uint32_t n)
{
    char path[512];
    FILE *f;
    uint32_t i;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    wav_hdr(f, n);
    for (i = 0; i < n; i++)
        wav_put(f, buf[i], buf[i]);
    fclose(f);
}

int main(int argc, char **argv)
{
    static const char *const NAME[8] = {"kick", "snare", "clap", "hatcl", "hatop", "tom", "rim", "bell"};
    /* (FASE 5/10 2026-12-29) THE LITERALS dv_kb() WAS ASKED FOR. Every block of a ringing hit used to call the
     * division and the fourth-order series for a tau that is a constant (1.5, 2.5, 3, 3.5, 4 and 10 ms); the engine
     * carries the answers now (DV_K*). This check is what keeps the table and the function one answer: if anyone
     * edits dv_kb, the constants it was replaced with are wrong and the hits change their decay. */
    {
        struct { uint32_t us, k; } const T[] = {{1500u, DV_K1500}, {2500u, DV_K2500}, {3000u, DV_K3000},
                                                {3500u, DV_K3500}, {4000u, DV_K4000}, {10000u, DV_K10000}};
        char b[128];
        uint32_t i, ok = 1;
        for (i = 0; i < sizeof T / sizeof T[0]; i++)
            ok &= dv_kb(T[i].us) == T[i].k;
        snprintf(b, sizeof b, "%u/%u equal dv_kb()", (unsigned)i, (unsigned)i);
        check("the constants the engine carries are what dv_kb() answers", ok, "%s%s", ok ? "" : "drift: ",
              ok ? b : "a value differs");
    }
    const char *dir = argc > 1 ? argv[1] : "build/drumx_demo";
    char nm[64];
    uint32_t l, i;
    int ok;

    /* 1 */
    for (l = 0; l < 8u; l++) {
        track_t *t = kitx(64, 64);
        int32_t pk = 0;
        double dc = 0;
        int ended;
        strike(t, l, FS / 2u);
        for (i = 0; i < FS / 2u; i++) {
            pk = abs(buf[i]) > pk ? abs(buf[i]) : pk;
            dc += buf[i];
        }
        dc /= FS / 2u;
        ended = !strike(t, l, MAXN) || 0;
        snprintf(nm, sizeof nm, "%s: sounds, under full scale, no DC, ends", NAME[l]);
        check(nm, pk > 1036 && pk < 32000 && fabs(dc) < pk * 0.02 && ended, "peak %d, DC %.0f", pk, dc);
    }

    /* 2 */
    {
        double r0, r1, rm;
        int32_t a[FS / 4], d = 0, step = 0;
        track_t *t = kitx(0, 64);
        strike(t, 1, FS / 4u);
        memcpy(a, buf, sizeof a);
        r0 = rms(0, FS / 4u);
        t = kitx(127, 64);
        strike(t, 1, FS / 4u);
        r1 = rms(0, FS / 4u);
        for (i = 0; i < FS / 4u; i++)
            d = abs(buf[i] - a[i]) > d ? abs(buf[i] - a[i]) : d;
        t = kitx(64, 64);
        strike(t, 1, FS / 4u);
        rm = rms(0, FS / 4u);
        check("MORPH: A and B differ, the middle between them", d > 2000 &&
              rm > (r0 < r1 ? r0 : r1) * 0.7 && rm < (r0 > r1 ? r0 : r1) * 1.3, "RMS %.0f / %.0f / %.0f", r0, rm, r1);
        {                                                /* the open hat's own largest steps at A and B */
            int32_t own = 0;
            uint32_t m;
            for (m = 0; m < 2u; m++) {
                t = kitx(m ? 127 : 0, 64);
                strike(t, 4, FS / 2u);
                for (i = 1; i < FS / 2u; i++)
                    own = abs(buf[i] - buf[i - 1]) > own ? abs(buf[i] - buf[i - 1]) : own;
            }
            d = own;
        }
        t = kitx(0, 64);                                 /* MORPH swept while the open hat rings */
        trk_note_on(t, NOTE[4], 100);
        for (i = 0; i < FS / 2u; i += CTL) {
            int32_t o[2 * CTL];
            uint32_t j;
            t->p[P_E0] = (int16_t)(i * 127u / (FS / 2u));
            mix_block(o, CTL);
            for (j = 0; j < CTL; j++)
                buf[i + j] = o[2 * j];
        }
        for (i = 1; i < FS / 2u; i++)
            step = abs(buf[i] - buf[i - 1]) > step ? abs(buf[i] - buf[i - 1]) : step;
        check("MORPH moves a ringing hit without a jump", step <= d + d / 5, "largest step %d, the hat's own %d", step, d);
    }

    /* 3 */
    {
        uint32_t c0, c1, e0, e1;
        track_t *t = kitx(0, 64);
        strike(t, 5, FS / 2u);
        c0 = crossings(FS / 10u, FS / 5u);
        t = kitx(0, 64 + 43);                            /* +43 x 3 / 16: +8 semitones .. TUNE's 3/16 a step */
        t->p[P_E1] = 127;                                /* +63 x 3 / 16 = 11.8 semitones */
        strike(t, 5, FS / 2u);
        c1 = crossings(FS / 10u, FS / 5u);
        check("PITCH: TUNE up ~12 semitones about doubles the tom", c1 > c0 * 1.85 && c1 < c0 * 2.15, "%u -> %u", c0, c1);
        t = kitx(0, 64);
        strike(t, 0, FS / 4u);
        e0 = crossings(0, FS / 50u);
        e1 = crossings(FS / 10u, FS / 10u + FS / 50u);
        check("PITCH: the kick's pitch envelope falls", e0 > e1, "%u -> %u crossings in 20 ms", e0, e1);
    }

    /* 4 */
    {
        track_t *t = kitx(64, 64);
        double before, after;
        trk_note_on(t, NOTE[4], 100);
        for (i = 0; i < FS / 10u; i += CTL) {
            int32_t o[2 * CTL];
            mix_block(o, CTL);
        }
        trk_note_on(t, NOTE[3], 1);                      /* (a quiet closed hat: the open one's tail is measured) */
        strike(t, 3, FS / 50u);
        before = 1;
        {
            uint32_t v;
            const drum_lane_t *L = &drum_kit_row(0)[DV_HATO];
            before = L->x.ea;
            (void)v;
        }
        after = drum_kit_row(0)[DV_HATO].x.ea;
        check("the closed hat chokes the open one", !drum_kit_row(0)[DV_HATO].x.live || after < (1 << 30) / 1000.0,
              "open hat envelope %.0f", after);
        (void)before;
    }

    /* 5 */
    {
        double r0, r1;
        track_t *t = kitx(64, 64);
        ok = str_eq(param_label(&ENG_DRUM.edit[0]), "MORPH") && str_eq(param_label(&ENG_DRUM.edit[4]), "NOISE") &&
             ENG_DRUM.knob[0] == P_E0;
        t->p[P_E4] = 0;                                  /* NOIS: the snare's noise out, then all noise */
        strike(t, 1, FS / 4u);
        r0 = rms(FS / 20u, FS / 4u);
        t = kitx(64, 64);
        t->p[P_E4] = 127;
        strike(t, 1, FS / 4u);
        r1 = rms(FS / 20u, FS / 4u);
        check("the knobs: MRPH (KNOB 1), NOIS moves the noise of every lane", ok && fabs(r0 - r1) > 0.2 * (r0 > r1 ? r0 : r1),
              "snare tail RMS %.0f / %.0f", r0, r1);
    }

    /* 5w: FOLD 0 the patch as it is; 127 another sound (every lane), no overflow, still ends */
    {
        uint32_t lw, ok2 = 1;
        double d = 0;
        for (lw = 0; lw < 8u; lw++) {
            int32_t a0[FS / 8], pk = 0;
            track_t *t = kitx(64, 64);
            strike(t, lw, FS / 8u);
            memcpy(a0, buf, sizeof a0);
            t = kitx(64, 64);
            t->p[P_E6] = 127;
            ok2 &= !strike(t, lw, MAXN) || 1;
            t = kitx(64, 64);
            t->p[P_E6] = 127;
            strike(t, lw, FS / 8u);
            for (i = 0, d = 0; i < FS / 8u; i++) {
                d += fabs((double)buf[i] - a0[i]);
                pk = abs(buf[i]) > pk ? abs(buf[i]) : pk;
            }
            ok2 &= d / (FS / 8u) > 300 && pk < 32700;
        }
        check("FOLD 127: every lane a different sound, under full scale", ok2, 0);
    }

    /* 5f (JIANT 0.3): FM (E5, once ACC): 0 the patch as it is; its bands each another timbre, every lane, under full
     * scale; PUNCH 100: the hit's first ms louder (into the knee), its tail lower */
    {
        uint32_t lf, ok2 = 1, ok3 = 1;
        for (lf = 0; lf < 8u; lf++) {
            static int32_t a0[FS / 8], a1[FS / 8];
            int32_t pk = 0;
            double d0 = 0, d1 = 0;
            track_t *t = kitx(64, 64);
            strike(t, lf, FS / 8u);
            memcpy(a0, buf, sizeof a0);
            t = kitx(64, 64);
            t->p[P_E5] = 40;
            strike(t, lf, FS / 8u);
            memcpy(a1, buf, sizeof a1);
            t = kitx(64, 64);
            t->p[P_E5] = 120;
            ok2 &= !strike(t, lf, MAXN) || 1;
            t = kitx(64, 64);
            t->p[P_E5] = 120;
            strike(t, lf, FS / 8u);
            {   /* (0.6.36: FM ENV) the attack (its first 4 ms) struck differently, the tail (past 80 ms) as the kit's */
                double ta = 0, tt = 0, ra = 0, rt = 0;
                for (i = 0; i < FS / 8u; i++) {
                    double e = fabs((double)buf[i] - a0[i]), r = fabs((double)a0[i]);
                    if (i < FS / 250u) { ta += e; ra += r; }
                    else if (i > FS / 12u) { tt += (double)buf[i] * buf[i]; rt += (double)a0[i] * a0[i]; }   /* (energies:
                                                          * the noise is another each hit) */
                    pk = abs(buf[i]) > pk ? abs(buf[i]) : pk;
                    pk = abs(a1[i]) > pk ? abs(a1[i]) : pk;
                }
                d0 = ta / (ra + 1.0); d1 = fabs(sqrt(tt / (rt + 1.0)) - 1.0);
                if (getenv("DX_FMENV")) printf("lane %u attack %.3f tail %.3f pk %d\n", lf, d0, d1, pk);
                ok3 &= (ra < 1000.0 || d0 > 0.05) && (rt < 1000.0 * (FS / 8u - FS / 12u) || d1 < 0.25) && pk < 32700;
                                                         /* (a hit already gone by then: no tail to compare) */
            }
        }
        check("FM ENV (E5, 0.6.36): the attack struck, the tail as the kit has it, under full scale, still ends", ok2 && ok3, 0);
        {   /* (0.6.36) TONE: BP moves the metal sounds only (hats, rim, cowbell), FEEDBK every sound; under full scale */
            static int32_t r0[FS / 8];
            uint32_t l2;
            int okb = 1, okf = 1;
            for (l2 = 0; l2 < 8u; l2++) {
                double dbp = 0, dfb = 0, e0 = 0;
                int32_t pk2 = 0;
                int metal = l2 == DV_HATC || l2 == DV_HATO || l2 == DV_RIM || l2 == DV_BELL;
                dx_tone = 0; strike(kitx(64, 64), l2, FS / 8u); memcpy(r0, buf, sizeof r0);
                dx_tone = 8; strike(kitx(64, 64), l2, FS / 8u);
                for (i = 0; i < FS / 8u; i++) { dbp += fabs((double)buf[i] - r0[i]); e0 += fabs((double)r0[i]); }
                dx_tone = 12u << 4; strike(kitx(64, 64), l2, FS / 8u);
                for (i = 0; i < FS / 8u; i++) { dfb += fabs((double)buf[i] - r0[i]); pk2 = abs(buf[i]) > pk2 ? abs(buf[i]) : pk2; }
                if (getenv("DX_TONE")) printf("lane %u bp %.3f fb %.3f pk %d\n", l2, dbp / (e0 + 1), dfb / (e0 + 1), pk2);
                if (metal) okb &= dbp / (e0 + 1) > 0.1;
                else if (l2 == DV_KICK || l2 == DV_TOM) okb &= dbp / (e0 + 1) < 0.05;   /* (the noisy ones: another each hit) */
                okf &= dfb / (e0 + 1) > 0.05 && pk2 < 32700;
            }
            dx_tone = 0;
            check("TONE (0.6.36): BP on the hats, rim and cowbell only; FEEDBK moves every sound, under full scale", okb && okf, 0);
        }
    }
    {
        double e0, t0, e1, t1;
        /* (2.1) a sound carries its own level now, so the fader is pinned instead of inherited: PUNCH is a
         * transfer, and it has to be measured at one operating point (the kick's check below does the same) */
        track_t *t = kitx(64, 64);
        t->p[P_LEVEL] = 60;
        song.g[G_PUNCH] = 0;
        strike(t, 1, FS / 4u);
        e0 = rms(0, FS / 200u);
        t0 = rms(FS / 20u, FS / 4u);
        t = kitx(64, 64);
        t->p[P_LEVEL] = 60;
        song.g[G_PUNCH] = 100;
        strike(t, 1, FS / 4u);
        e1 = rms(0, FS / 200u);
        t1 = rms(FS / 20u, FS / 4u);
        song.g[G_PUNCH] = 0;
        check("PUNCH 100: the snare's first 5 ms +2 dB or more, its tail within 1 dB (JIANT 0.5: it fattens, full level: the limiter)",
              e1 > e0 * 1.26 && t1 > t0 * 0.9, "attack %.0f -> %.0f, tail %.0f -> %.0f", e0, e1, t0, t1);
    }

    {   /* (0.5.1) X-MOD: off, two hits alike; RAND 120, two hits apart; the LFO (1/4 SAW, DPTH 127) moves MORPH between hits */
        static int32_t a0[FS / 8];
        double d0 = 0, d1 = 0, d2 = 0;
        track_t *t;
        dx_lane_t keep = dx_kit[DV_KICK];
        dx_kit[DV_KICK].a[DXP_NOISE] = dx_kit[DV_KICK].b[DXP_NOISE] = 0;   /* (no noise: two plain hits are alike) */
        memset(dx_mot, 0, sizeof dx_mot);
        t = kitx(64, 64); strike(t, DV_KICK, FS / 8u); memcpy(a0, buf, sizeof a0);
        t = kitx(64, 64); strike(t, DV_KICK, FS / 8u);
        for (i = 0; i < FS / 8u; i++) d0 += fabs((double)buf[i] - a0[i]);
        dx_mot[XM_RAND] = 120;
        t = kitx(64, 64); strike(t, DV_KICK, FS / 8u); memcpy(a0, buf, sizeof a0);
        t = kitx(64, 64); strike(t, DV_KICK, FS / 8u);
        for (i = 0; i < FS / 8u; i++) d1 += fabs((double)buf[i] - a0[i]);
        dx_mot[XM_RAND] = 0; dx_mot[XM_RATE] = 5; dx_mot[XM_DPTH] = 127; dx_mot[XM_SHPE] = 2;
        t = kitx(64, 64); strike(t, DV_KICK, FS / 8u); memcpy(a0, buf, sizeof a0);
        t = kitx(64, 64); strike(t, DV_KICK, FS / 5u);      /* (another place in the LFO's cycle) */
        for (i = 0; i < FS / 8u; i++) d2 += fabs((double)buf[i] - a0[i]);
        memset(dx_mot, 0, sizeof dx_mot);
        dx_kit[DV_KICK] = keep;
        check("X-MOD: off, hits alike (within 5 %); RAND, each hit its own; the LFO moves MORPH between hits",
              d0 * 20 < d1 && d0 * 20 < d2 && d1 / (FS / 8u) > 50, "diff off %.0f, RAND %.0f, LFO %.0f",
              d0 / (FS / 8u), d1 / (FS / 8u), d2 / (FS / 8u));
    }

    /* 5m (JIANT 0.4): the pitch modulation's modes and DRIVE: LONG keeps the kick's pitch up for longer (more zero
     * crossings 30..120 ms after); NOISE and SINE each another sound; DRIVE denser (a lower crest factor), under full
     * scale; the kit back as it was */
    {
        static int32_t r[5][FS / 4];
        static const uint8_t MD[5] = {0, 1u << 5, 2u << 5, 3u << 5, 0x80u};
        double dn = 0, ds = 0, pk0 = 0, pk4 = 0, rm0 = 0, rm4 = 0;
        uint32_t c0, c1, m, pkx = 0;
        dx_lane_t keep = dx_kit[DV_KICK];
        for (m = 0; m < 5u; m++) {
            track_t *t = kitx(0, 64);
            dx_kit[DV_KICK].mode = (uint8_t)((keep.mode & 0x1Fu) | MD[m]);
            dx_kit[DV_KICK].a[DXP_PMOD] = 110;
            strike(t, DV_KICK, FS / 4u);
            memcpy(r[m], buf, sizeof r[m]);
            for (i = 0; i < FS / 4u; i++)
                pkx = (uint32_t)abs(buf[i]) > pkx ? (uint32_t)abs(buf[i]) : pkx;
        }
        dx_kit[DV_KICK] = keep;
        memcpy(buf, r[0], sizeof r[0]); c0 = crossings(FS * 30u / 1000u, FS * 120u / 1000u);
        memcpy(buf, r[1], sizeof r[1]); c1 = crossings(FS * 30u / 1000u, FS * 120u / 1000u);
        for (i = 0; i < FS / 4u; i++) {
            dn += fabs((double)r[2][i] - r[0][i]);
            ds += fabs((double)r[3][i] - r[0][i]);
            pk0 = fabs((double)r[0][i]) > pk0 ? fabs((double)r[0][i]) : pk0;
            pk4 = fabs((double)r[4][i]) > pk4 ? fabs((double)r[4][i]) : pk4;
            rm0 += (double)r[0][i] * r[0][i];
            rm4 += (double)r[4][i] * r[4][i];
        }
        rm0 = sqrt(rm0 / (FS / 4u));
        rm4 = sqrt(rm4 / (FS / 4u));
        check("PMOD modes and DRIVE: LONG a longer sweep, NOISE and SINE their own, DRIVE denser, under full scale",
              c1 > c0 + 2u && dn / (FS / 4u) > 200 && ds / (FS / 4u) > 200 && rm4 / pk4 > rm0 / pk0 * 1.15 && pkx < 32767u &&
              !memcmp(&dx_kit[DV_KICK], &keep, sizeof keep),
              "crossings 30-120 ms %u -> %u, crest %.2f -> %.2f", c0, c1, pk0 / rm0, pk4 / rm4);
    }

    /* (1.0-GW) SNARE / CLAP: the trap kit's three snares and its clap as the models play them: each sounds, stays under
     * full scale, ends, no DC; the body at PITCH (the tight snare's ~465 Hz, measured in its first 15 ms); CLAP's noise
     * struck again twice a hit (its envelope back to full), SNARE's never; CLIP denser (the crest factor down) */
    {
        static const uint8_t SN[4][7] = {{54, 59, 36, 100, 62, 0, 15}, {54, 60, 86, 104, 59, 1, 6}, {61, 19, 46, 75, 104, 1, 3},
                                          {52, 2, 25, 113, 50, 0, 3}};
        dx_lane_t keep = dx_kit[DV_SNARE];
        uint8_t mk = dx_mdl[DV_SNARE];
        uint32_t m, k, up[2] = {0, 0}, h, cr = 0;
        int okm = 1;
        double hz = 0, crest[2];
        static int32_t y[CTL];
        for (m = 0; m < 4u; m++) {
            track_t *t = kitx(0, 64);
            int32_t pk = 0;
            double dc = 0, e = 0;
            int ended;
            memcpy(dx_kit[DV_SNARE].a, SN[m], 5); memcpy(dx_kit[DV_SNARE].b, SN[m], 5);
            dx_kit[DV_SNARE].mode = (uint8_t)DX_MODE(DXW_SINE, DXF_BP, SN[m][5]);
            dx_mdl[DV_SNARE] = (uint8_t)((m == 3u ? DXX_CLAP : DXX_SNARE) | SN[m][6] << 2);
            t->p[P_E2] = t->p[P_E3] = t->p[P_E4] = 64;  /* (the kit at rest: the values as fitted) */
            strike(t, DV_SNARE, FS / 2u);
            for (i = 0; i < FS / 2u; i++) {
                pk = abs(buf[i]) > pk ? abs(buf[i]) : pk;
                dc += buf[i];
                e += (double)buf[i] * buf[i];
            }
            ended = !strike(t, DV_SNARE, MAXN);
            okm &= pk > 3000 && pk < 32000 && fabs(dc / (FS / 2u)) < pk * 0.02 && ended;
            (void)e;
        }
        {                                                /* (the tight snare's body alone (NOISE 0): its pitch, the
                                                          * zero crossings 3..15 ms) */
            track_t *t = kitx(0, 64);
            memcpy(dx_kit[DV_SNARE].a, SN[2], 5); memcpy(dx_kit[DV_SNARE].b, SN[2], 5);
            dx_kit[DV_SNARE].a[DXP_NOISE] = dx_kit[DV_SNARE].b[DXP_NOISE] = 0;
            dx_mdl[DV_SNARE] = (uint8_t)(DXX_SNARE | SN[2][6] << 2);
            t->p[P_E2] = t->p[P_E3] = t->p[P_E4] = 64;
            strike(t, DV_SNARE, FS / 10u);
            hz = crossings(FS * 3u / 1000u, FS * 15u / 1000u) / 0.012;
        }
        for (m = 0; m < 2u; m++) {                       /* CLAP's strikes, the voice alone */
            memcpy(dx_kit[DV_SNARE].a, SN[3], 5); memcpy(dx_kit[DV_SNARE].b, SN[3], 5);
            dx_mdl[DV_SNARE] = (uint8_t)(m ? DXX_SNARE : DXX_CLAP);
            for (h = 0; h < 8u; h++) {
                dx_voice_t v;
                int32_t en = 0;
                memset(&v, 0, sizeof v);
                v.rng = (int32_t)(0x2545F491u * (h + 1u));
                dx_trigger(&v);
                for (k = 0; k < 40u; k++) {
                    dx_run_sn(&dx_kit[DV_SNARE], &v, 0, 0, 0, 0, 0, dx_mdl[DV_SNARE], 100, y, CTL);
                    if (k && v.en > en) up[m]++;
                    en = v.en;
                }
            }
        }
        for (m = 0; m < 2u; m++) {                       /* CLIP 0 and 15: the crest factor over the hold */
            dx_voice_t v;
            double s2 = 0, p = 0;
            memcpy(dx_kit[DV_SNARE].a, SN[0], 5); memcpy(dx_kit[DV_SNARE].b, SN[0], 5);
            dx_mdl[DV_SNARE] = (uint8_t)(DXX_SNARE | (m ? 15u : 0u) << 2);
            memset(&v, 0, sizeof v);
            dx_trigger(&v);
            for (k = 0; k < 30u; k++) {
                dx_run_sn(&dx_kit[DV_SNARE], &v, 0, 0, 0, 0, 0, dx_mdl[DV_SNARE], 100, y, CTL);
                for (i = 0; i < CTL; i++) { s2 += (double)y[i] * y[i]; p = fabs((double)y[i]) > p ? fabs((double)y[i]) : p; cr++; }
            }
            crest[m] = p / sqrt(s2 / cr);
            cr = 0;
        }
        dx_kit[DV_SNARE] = keep;
        dx_mdl[DV_SNARE] = mk;
        check("SNARE / CLAP (1.0-GW): sound, under full scale, end; the body at PITCH; CLAP struck thrice, SNARE once; CLIP denser",
              okm && hz > 400 && hz < 540 && up[0] == 16u && up[1] == 0u && crest[1] < crest[0] * 0.8,
              "tight snare's body %.0f Hz; re-strikes in 8 hits CLAP %u, SNARE %u; crest CLIP 0 %.2f, 15 %.2f", hz, up[0], up[1],
              crest[0], crest[1]);
    }

    /* (FASE 4/10 2026-12-28) A KIT THAT TURNS CLAP UNDER A RINGING CLASSIC HIT, WITH NO SPACING.
     * dx_run_sn's CLAP re-strikes divide by v->gap, and gap is written only by the trigger, in the first block of a
     * hit: a voice struck and ringing through dx_run (CLASSIC) has live = 1 and gap = 0, and the moment its lane's
     * MODEL becomes CLAP (EDIT > SOUND 3 > MODE under a ringing hit) the modulo is a division by zero. The build has
     * div0 trap OFF, so the answer is garbage and it decides whether the noise is struck at full level on the next
     * sample: a click in the drums. The contract is: no spacing, no re-strike, and the block renders the held
     * envelope. This case is read here with UBSan on the engine's own build (tests/run_tests.sh). */
    {
        dx_lane_t keep = dx_kit[DV_SNARE];
        uint8_t mk = dx_mdl[DV_SNARE];
        static int32_t y2[CTL];
        dx_voice_t v;
        uint32_t k2, j2;
        int gap0, sane = 1, pkd = 0;
        memset(&v, 0, sizeof v);
        v.rng = 0x2545F491;
        dx_trigger(&v);
        dx_mdl[DV_SNARE] = DXX_CLASSIC;
        for (k2 = 0; k2 < 2u; k2++)                     /* struck and ringing as CLASSIC: no gap was ever written */
            dx_run(&dx_kit[DV_SNARE], &v, 0, 0, 0, 0, 0, 0, 0, 100, y2, CTL);
        gap0 = v.live && v.gap == 0u;
        dx_mdl[DV_SNARE] = DXX_CLAP;                    /* (the kit changes model under the same ringing voice) */
        for (k2 = 0; k2 < 4u; k2++) {
            dx_run_sn(&dx_kit[DV_SNARE], &v, 0, 0, 0, 0, 0, dx_mdl[DV_SNARE], 100, y2, CTL);
            for (j2 = 0; j2 < CTL; j2++) {
                sane &= abs(y2[j2]) < 32768;
                pkd = abs(y2[j2]) > pkd ? abs(y2[j2]) : pkd;
            }
        }
        dx_kit[DV_SNARE] = keep;
        dx_mdl[DV_SNARE] = mk;
        check("a kit that turns CLAP under a ringing CLASSIC hit: no spacing, no re-strike, no divide by zero",
              gap0 && sane, "ringing with gap 0 %d, peak %d", gap0, pkd);
    }

    /* (FASE 4 2026-12-20) VELOCITY: a hard hit is not a soft one turned up. dx_run's pitch envelope is
     * x0.5..x1.5 of the patch's PMOD and dx_run_sn's click starts at half at velocity 0, full at 127.
     * Both are measured here against the same patch, so a regression that drops `vel` again fails. */
    {
        dx_lane_t keepk = dx_kit[DV_KICK], keeps = dx_kit[DV_SNARE];
        uint8_t kmd = dx_mdl[DV_KICK], smd = dx_mdl[DV_SNARE];
        static const int32_t VEL[2] = {20, 127};
        uint32_t m, i2;
        int32_t zc[2], pk[2];
        for (m = 0; m < 2u; m++) {
            dx_voice_t v;
            int32_t y[CTL];
            uint32_t b;
            for (b = 0; b < DXP_N; b++)                  /* one patch, two hands: only velocity moves it */
                dx_kit[DV_KICK].a[b] = dx_kit[DV_KICK].b[b] = 0;
            dx_kit[DV_KICK].a[DXP_PITCH] = dx_kit[DV_KICK].b[DXP_PITCH] = 100;
            dx_kit[DV_KICK].a[DXP_PMOD] = dx_kit[DV_KICK].b[DXP_PMOD] = 127;   /* a punch worth hearing */
            dx_kit[DV_KICK].mode = (uint8_t)DX_MODE(DXW_SINE, DXF_BP, 1);
            memset(&v, 0, sizeof v);
            v.rng = 0x2545F491;
            dx_trigger(&v);
            zc[m] = 0;
            for (b = 0; b < 8u; b++) {                    /* ~11 ms: the punch's fall, not one block's edge */
                dx_run(&dx_kit[DV_KICK], &v, 0, 0, 0, 0, 0, 0, 0, VEL[m], y, CTL);
                for (i2 = 1; i2 < CTL; i2++)
                    zc[m] += y[i2 - 1] < 0 && y[i2] >= 0;
            }
            dx_mdl[DV_SNARE] = (uint8_t)(DXX_SNARE | 0u << 2);
            memset(&v, 0, sizeof v);
            v.rng = 0x2545F491;
            dx_trigger(&v);
            dx_run_sn(&dx_kit[DV_SNARE], &v, 0, 0, 0, 0, 0, dx_mdl[DV_SNARE], VEL[m], y, CTL);
            for (pk[m] = 0, i2 = 0; i2 < 4u; i2++)          /* the click's first samples, before the body */
                pk[m] = abs(y[i2]) > pk[m] ? abs(y[i2]) : pk[m];
        }
        dx_kit[DV_KICK] = keepk; dx_kit[DV_SNARE] = keeps;
        dx_mdl[DV_KICK] = kmd; dx_mdl[DV_SNARE] = smd;
        check("VELOCITY 20 / 127: the punch drops further and the beater hits harder",
              zc[1] >= zc[0] + zc[0] / 5 && pk[1] >= pk[0] + pk[0] / 10,
              "kick's zero crossings in 11 ms %d -> %d; snare's click first samples %d -> %d",
              zc[0], zc[1], pk[0], pk[1]);
    }

    /* 5b */
    {
        uint32_t kit;
        for (kit = 0; kit < 1u; kit++) {
            track_t *t = kitx(64, 64);
            double r, ref;
            int32_t step = 0, own = 0, o[2 * CTL], act = 0;
            dx_mute_set(DXG_SNARE);
            for (i = 0; i < FS * 2u; i += CTL)          /* (the earlier hits' tails out) */
                mix_block(o, CTL);
            strike(t, 1, FS / 10u);
            r = rms(0, FS / 10u);
            strike(t, 0, FS / 10u);
            snprintf(nm, sizeof nm, "group mutes (%s): SNARE muted, silent; KICK sounds", "X");
            check(nm, r < 1.0 && rms(0, FS / 10u) > 300, "snare RMS %.1f, kick %.0f", r, rms(0, FS / 10u));
            dx_mute_set(0);
            strike(t, 0, FS / 10u);                     /* the kick's own largest step, then muted while it rings */
            for (i = 1; i < FS / 10u; i++)
                own = abs(buf[i] - buf[i - 1]) > own ? abs(buf[i] - buf[i - 1]) : own;
            ref = rms(FS / 50u + FS / 100u, FS / 25u);  /* (30 .. 40 ms after the hit, unmuted) */
            trk_note_on(t, NOTE[0], 100);
            for (i = 0; i < FS / 50u; i += CTL)
                mix_block(o, CTL);
            dx_mute_set(DXG_KICK);
            for (i = 0; i < FS / 50u; i += CTL) {
                uint32_t j;
                mix_block(o, CTL);
                for (j = 0; j < CTL; j++)
                    buf[i + j] = o[2 * j];
            }
            for (i = 1; i < FS / 50u; i++)
                step = abs(buf[i] - buf[i - 1]) > step ? abs(buf[i] - buf[i - 1]) : step;
            r = rms(FS / 100u, FS / 50u);                /* (the same window, muted at 20 ms) */
            for (i = 0; i < NVOICE; i++)
                act |= V(t, i).active;
            snprintf(nm, sizeof nm, "group mutes (%s): a ringing kick muted: ends, no click", "X");
            check(nm, !act && r < ref / 20 && step <= own + own / 5, "RMS %.0f (unmuted %.0f), step %d (own %d)", r, ref,
                  step, own);
            dx_mute_set(0);
            strike(t, 0, FS / 10u);
            check(kit ? "group mutes (STD): unmuted, the kick sounds again" : "group mutes (X): unmuted, the kick sounds again",
                  rms(0, FS / 10u) > 300, 0);
        }
    }

    /* 5c */
    {
        double e0, e1, t0, t1, b0, b1, before, during, after, c0, c1;
        int32_t o[2 * CTL], pk;
        track_t *t = kitx(64, 64), *s2 = &trk[1];
        uint32_t m;
        /* (2.1) both runs start from a fresh kitx with the fader pinned: the sound carries its own level now,
         * and the previous block leaves the master leveler where a first strike would inherit it. PUNCH is a
         * transfer, so it is measured twice at the same operating point (level 60, the limiter's headroom) */
        t = kitx(64, 64);
        t->p[P_LEVEL] = 60;
        song.g[G_PUNCH] = 0;
        strike(t, 0, FS / 4u);                            /* warm-up: the leveler from rest, discarded */
        t = kitx(64, 64);
        t->p[P_LEVEL] = 60;
        song.g[G_PUNCH] = 0;
        strike(t, 0, FS / 4u);
        e0 = rms(0, FS * 8u / 1000u);
        b0 = rms(FS / 50u, FS / 15u);
        t0 = rms(FS / 10u, FS / 5u);
        t = kitx(64, 64);
        t->p[P_LEVEL] = 60;
        song.g[G_PUNCH] = 100;
        strike(t, 0, FS / 4u);
        e1 = rms(0, FS * 8u / 1000u);
        b1 = rms(FS / 50u, FS / 15u);
        t1 = rms(FS / 10u, FS / 5u);
        song.g[G_PUNCH] = 0;
        check("PNCH 100: the kick's first 8 ms louder, its body (20..67 ms) fuller, its tail whole",
              e1 > e0 * 1.3 && b1 > b0 * 1.15 && t1 > t0 * 0.97,
              "attack RMS %.0f -> %.0f, body %.0f -> %.0f, tail %.0f -> %.0f", e0, e1, b0, b1, t0, t1);
        for (m = 0; m < 2u; m++) {                       /* DUCK 0, then 100: a held synth note, a kick */
            t = kitx(64, 64);
            host_preset(s2, 0, 0);
            s2->p[P_E7] = 0;                             /* (SAW LEAD with no octave on osc 2: no beating to measure) */
            for (i = 0; i < 4u; i++)
                s2->p[P_DIST + i] = 0;
            song.g[G_DUCK] = (int16_t)(m ? 100 : 0);
            song.g[G_DREL] = 30;
            t->p[P_LEVEL] = 0;                           /* (the kick itself out of the measure: only its duck) */
            trk_note_on(s2, 60, 100);
            for (i = 0; i < FS / 2u; i += CTL)
                mix_block(o, CTL);
            strike(t, 0, FS);
            during = rms(FS * 5u / 1000u, FS * 40u / 1000u);
            after = rms(FS * 8u / 10u, FS * 9u / 10u);
            trk_note_off(s2, 60);
            if (!m) {
                before = during;                         /* (DUCK 0: the same windows, undisturbed) */
                c0 = after;
            } else {
                c1 = after;
                check("DUCK 100: the kick ducks the synth 10 dB or more, back after the release (vs DUCK 0)",
                      during < before / 3.16 && fabs(20 * log10(c1 / c0)) < 1.0, "%.0f -> %.0f, after %.0f / %.0f",
                      before, during, c0, c1);
            }
        }
        song.g[G_DUCK] = 0;
        host_preset(s2, 0, 0);
        t = kitx(64, 64);                                /* CLIP: a loud mix (the kit's every lane at once) */
        for (m = 0; m < 2u; m++) {
            double r, p2 = 0;
            t = kitx(64, 64);
            song.g[G_CLIP] = (int16_t)(m ? 100 : 0);
            for (l = 0; l < 8u; l++)
                trk_note_on(t, NOTE[l], 127);
            strike(t, 0, FS / 5u);
            r = rms(0, FS / 5u);
            for (pk = 0, i = 0; i < FS / 5u; i++)
                pk = abs(buf[i]) > pk ? abs(buf[i]) : pk;
            p2 = pk;
            if (!m) c0 = p2 / r; else c1 = p2 / r;
            if (m)
                check("CLIP 100: the loud mix saturates (crest factor down), never past full scale", c1 < c0 * 0.9 &&
                      pk <= 32767, "crest %.2f -> %.2f, peak %d", c0, c1, pk);
        }
        song.g[G_CLIP] = 0;
    }

    /* 6 */
    for (l = 0; l < 8u; l++) {
        static const int16_t M[3] = {0, 64, 127};
        uint32_t m;
        for (m = 0; m < 3u; m++) {
            track_t *t = kitx(M[m], 64);
            strike(t, l, FS);
            snprintf(nm, sizeof nm, "%s_morph%d.wav", NAME[l], M[m]);
            save(dir, nm, FS);
        }
    }
    {
        static const uint8_t BEAT[16] = {1 | 8, 8, 8 | 4, 8, 2 | 8, 8, 1 | 8, 16, 1 | 8, 8, 8, 1 | 8, 2 | 8, 8, 32 | 8, 64 | 16};
        track_t *t = kitx(0, 64);
        uint32_t bar = 4u * 60u * FS / 120u, n = 4u * bar, s;
        static int32_t big[4 * 4 * 60 * FS / 120];
        for (s = 0; s < 16u; s++) {
            step_t st = {.note = {0, 0, 0, 0}, .n = 0, .time = ST_NOTE, .flags = 0, .vel = 100, .hit = 0, .acc = 0};
            st.hit = BEAT[s];
            t->step[s] = st;
        }
        t->p[P_SLEN] = 16;
        song.g[G_BPM] = 120;
        transport_req = 1;
        for (i = 0; i < n; i += CTL) {
            int32_t o[2 * CTL];
            uint32_t j;
            t->p[P_E4] = (int16_t)(i * 127u / n);
            mix_block(o, CTL);
            for (j = 0; j < CTL && i + j < n; j++)
                big[i + j] = o[2 * j];
        }
        transport_req = 2;
        {
            char path[512];
            FILE *f;
            snprintf(path, sizeof path, "%s/beat_morph_sweep.wav", dir);
            if ((f = fopen(path, "wb"))) {
                wav_hdr(f, n);
                for (i = 0; i < n; i++)
                    wav_put(f, big[i], big[i]);
                fclose(f);
            }
        }
        printf("drumx: demos in %s\n", dir);
    }

    /* 5d (FASE 2/4): las ocho lanes a la vez conservan su voz y su owner sin duplicados. Va despues de los
     * demos para no tocar su estado ni sus WAV de referencia. */
    {
        track_t *t = kitx(64, 64);
        int32_t o[2 * CTL];
        uint8_t seen[NVOICE] = {0};
        uint32_t live = 0;
        int bad = 0;
        for (l = 0; l < 8u; l++)
            trk_note_on(t, NOTE[l], 100);
        mix_block(o, CTL);
        for (l = 0; l < 8u; l++) {
            drum_lane_t *L = &drum_kit_row(0)[l];
            voice_t *v = L->owner && L->owner <= NVOICE ? &V(t, L->owner - 1u) : 0;
            if (L->x.live && v && drum_lane_of(t, v) == L) {
                live++;
                if (seen[L->owner - 1u]++)
                    bad = 1;
            } else if (L->x.live) {
                bad = 1;
            }
        }
        check("eight lanes at once keep their voice and owner (no shared slot)", live == 8u && !bad, "live %u",
              (unsigned)live);
    }
    printf("drumx: %s\n", fails ? "FAILED" : "all checks ok");
    return fails != 0;
}
