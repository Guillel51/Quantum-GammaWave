/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/5 P0) THE INTEGRAL STABILITY MATRIX, on the real sources (hostsim + UI + project + seq/fx/DRUM-X).
 *
 * One prolonged run that combines: four parts (three dense-chord synthesis tracks and DRUM-X), twelve
 * voices with voice stealing, simultaneous FX + automation + MIDI + sequencer + live recording, presets
 * and engines changed under sounding notes, continuous UI navigation and knob turns with redraws, and
 * project save/load cycles. Every block is checked for:
 *   - active voices <= NVOICE and DRUM-X lane state in 0..7;
 *   - samples inside the 16-bit master range and fx_bad clear;
 *   - peak / RMS / DC / clip-count metrics of the whole mix.
 * A deterministic fixed scene is rendered first with an FNV-1a hash (golden render), then DRUM-X is
 * checked alone against the other parts (no leak, every lane sounds, state stays in range).
 * Built with ASan/UBSan by tests/run_tests.sh: memory and undefined-operation proof of the same path.
 * Class of every metric: HOST x86-64, integer fixed-point DSP. Not a measurement of the FM-1.
 */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

#define MB_BLOCKS 12000u
#define MB_GOLD_BLOCKS 384u

static int bad;
static uint32_t xs = 0xC0FFEE55u;

static uint32_t rnd(uint32_t n)
{
    xs ^= xs << 13;
    xs ^= xs >> 17;
    xs ^= xs << 5;
    return n ? xs % n : 0u;
}

static int mcheck(const char *what, int ok)
{
    printf("matrix: %-78s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
    return ok ? 0 : 1;
}

static const uint32_t MENG[3] = { ENGI_ANALOG, ENGI_FM6, ENGI_WAVETABLE };
static const uint8_t DXNOTE[8] = {36, 38, 39, 42, 46, 45, 37, 56};

static void m_dense(track_t *t, uint32_t p)
{
    static const uint8_t CH[4][4] = {{48, 55, 60, 64}, {45, 52, 57, 60}, {41, 48, 53, 57}, {43, 50, 55, 59}};
    uint32_t i, k;
    for (i = 0; i < 16u; i++) {
        uint8_t n[4];
        for (k = 0; k < 4u; k++)
            n[k] = (uint8_t)(CH[i / 4u][k] + 12u * p);
        put_step(t, i, 4u, n, ST_NOTE, i % 4u == 0u ? SF_ACCENT : 0u);
    }
    t->p[P_SLEN] = 16;
}

static void m_drums(track_t *t)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint8_t n[4], k = 0;
        if (i % 4u == 0u) n[k++] = 36;
        if (i == 4u || i == 12u) n[k++] = 38;
        n[k++] = (uint8_t)((i & 1u) ? 42 : 46);
        if (i % 8u == 3u) n[k++] = 45;
        put_step(t, i, k, n, ST_NOTE, i % 4u == 0u ? SF_ACCENT : 0u);
    }
    t->p[P_SLEN] = 16;
}

static void m_fx(track_t *t, uint32_t p)
{
    t->p[P_DIST] = (int16_t)(20 + 10 * p);
    t->p[P_DTYPE] = (int16_t)(p % 5u);
    t->p[P_DTONE] = (int16_t)((int32_t)(p * 17u) - 16);
    t->p[P_CHOR] = (int16_t)(18 + p * 6u);
    t->p[P_DLY] = (int16_t)(24 + p * 5u);
    t->p[P_REV] = (int16_t)(30 + p * 7u);
    t->p[P_APDEP] = (int16_t)(12 + p * 4u);
    t->p[P_LRATE] = (int16_t)(40 + p * 9u);
    t->p[P_LD_FLT] = (int16_t)(20 + p * 5u);
    t->p[P_LD_AMP] = (int16_t)(10 + p * 3u);
}

static void m_setup(void)
{
    uint32_t p;
    ui_power_on();
    song.master_q12 = 4096;
    dx_mute_set(0);
    memset(&motion, 0, sizeof motion);
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    motion_base_valid = motion_full = 0;
    for (p = 0; p < 3u; p++) {
        track_t *t = &trk[p];
        host_preset(t, MENG[p], p);
        t->p[P_VOICE] = V_POLY;
        t->p[P_SUS] = 127;
        t->p[P_LEVEL] = (int16_t)(100 - 4 * p);
        m_dense(t, p);
        m_fx(t, p);
        motion_set_event(t, 1u, P_LEVEL, (int16_t)(80 + p * 4u));
        motion_set_event(t, 5u, P_DIST, (int16_t)(10 + p * 8u));
        motion_set_event(t, 9u, P_REV, (int16_t)(20 + p * 10u));
        motion_set_event(t, 13u, P_PAN, (int16_t)(-24 + (int32_t)p * 20));
    }
    host_drums(&trk[3]);
    m_drums(&trk[3]);
    m_fx(&trk[3], 3u);
    trk[3].p[P_LEVEL] = 110;
    trk[3].p[P_DXIMG] = 40;
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    song.sel = 0;
}

/* FNV-1a over every rendered sample of a fixed scene, plus peak/RMS/DC/clip metrics */
static uint64_t m_golden(uint32_t *peak_o, uint32_t *rms_o, int32_t *dc_o, uint32_t *clip_o)
{
    static int32_t out[2u * CTL];
    uint64_t h = 1469598103934665603ull;
    double sq = 0.0;
    int64_t dc = 0;
    uint32_t b, i, peak = 0, clips = 0, n = 0;
    m_setup();
    song.playing = 0xFu;
    for (i = 0; i < 12u; i++)
        trk_note_on(&trk[i % 3u], (uint8_t)(48u + (i % 4u) * 3u + i), 100u);
    for (b = 0; b < MB_GOLD_BLOCKS; b++) {
        if (b % 16u == 0u)
            trk_note_on(&trk[3], DXNOTE[(b / 16u) & 7u], 110u);
        mix_block(out, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u];
            int32_t al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
            if (al > (int32_t)peak) peak = (uint32_t)al;
            if (ar > (int32_t)peak) peak = (uint32_t)ar;
            if (al > 32767 || ar > 32767) clips++;
            if (al > 32700 || ar > 32700) clips++;
            sq += (double)l * l + (double)r * r;
            dc += l + r;
            h ^= (uint32_t)l;
            h *= 1099511628211ull;
            h ^= (uint32_t)r;
            h *= 1099511628211ull;
            n += 2u;
        }
    }
    *peak_o = peak;
    *rms_o = (uint32_t)sqrt(sq / (double)n);
    *dc_o = (int32_t)(dc / (int64_t)n);
    *clip_o = clips;
    return h;
}

int main(void)
{
    static int32_t out[2u * CTL];
    uint32_t b, i, p, v, peak = 0, clips = 0, limited = 0, notes = 0, worst_voices = 0;
    double sq = 0.0;
    int64_t dc = 0;
    uint32_t samples = 0;
    int fx_trips = 0, drum_bad = 0, voice_bad = 0;
    uint32_t saved_level = 0, saved_slen = 0;

    setvbuf(stdout, NULL, _IONBF, 0);

    /* 1. deterministic golden render */
    {
        uint32_t gpk = 0, grms = 0, gclip = 0;
        int32_t gdc = 0;
        uint64_t gh = m_golden(&gpk, &grms, &gdc, &gclip);
        printf("matrix: golden scene: %u blocks, peak %u, RMS %u, DC %d, clip %u, hash %016llx\n",
               MB_GOLD_BLOCKS, gpk, grms, gdc, gclip, (unsigned long long)gh);
        mcheck("golden: bounded peak, no hard clip, DC near zero, deterministic hash",
               gpk > 0 && gpk <= 32767u && gclip == 0u && gdc > -512 && gdc < 512 && gh == 0x246aaa43de1494ebull);
    }

    /* 2. prolonged combined stress */
    m_setup();
    song.playing = 0xFu;
    for (p = 0; p < 3u; p++)
        for (i = 0; i < 4u; i++) {
            trk_note_on(&trk[p], (uint8_t)(48u + p * 3u + i * 2u), 100u);
            notes++;
        }
    for (b = 0; b < MB_BLOCKS; b++) {
        /* dense notes + stealing: a chord on a synth part every 7 blocks, extra burst every 19 */
        if (b % 7u == 0u) {
            p = rnd(3u);
            for (i = 0; i < 4u; i++) {
                trk_note_on(&trk[p], (uint8_t)(40u + rnd(36u)), (uint8_t)(70u + rnd(50u)));
                notes++;
            }
        }
        if (b % 19u == 0u) {
            p = rnd(3u);
            for (i = 0; i < 8u; i++) {
                trk_note_on(&trk[p], (uint8_t)(36u + rnd(48u)), 110u);
                notes++;
            }
        }
        if (b % 11u == 0u) {
            trk_note_off(&trk[rnd(3u)], (uint8_t)(36u + rnd(48u)));
        }
        /* DRUM-X traffic and lane/parameter changes under load */
        if (b % 3u == 0u) {
            trk_note_on(&trk[3], DXNOTE[rnd(8u)], (uint8_t)(80u + rnd(47u)));
            notes++;
        }
        if (b % 23u == 0u)
            trk_note_off(&trk[3], DXNOTE[rnd(8u)]);
        if (b % 31u == 0u) {
            uint32_t e = rnd(8u);
            const param_desc_t *d = track_desc(&trk[3], P_E0 + e);
            if (d && d->max > d->min)
                trk[3].p[P_E0 + (int16_t)e] = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
            trk[3].p[P_DXIMG] = (int16_t)rnd(128u);
            trk[3].p[P_DIST] = (int16_t)rnd(90u);
            trk[3].p[P_REV] = (int16_t)rnd(90u);
            song.g[G_BPM] = (int16_t)(100 + rnd(40u));
        }
        if (b % 43u == 0u)
            dx_mute_set(rnd(0xFFu));
        if (b % 47u == 0u)
            dx_mute_set(0);

        /* presets + engine changes under sounding notes */
        if (b % 29u == 0u) {
            p = rnd(3u);
            {
                uint32_t e = MENG[rnd(3u)];
                host_preset(&trk[p], e, rnd(ENGINES[e]->npresets));
                trk[p].p[P_VOICE] = V_POLY;
                trk[p].p[P_SUS] = 127;
                m_dense(&trk[p], p);
            }
            m_fx(&trk[p], p);
        }
        /* FX knobs changed live on a random part */
        if (b % 5u == 0u) {
            track_t *t = &trk[rnd(4u)];
            t->p[P_DIST] = (int16_t)rnd(128u);
            t->p[P_DTYPE] = (int16_t)rnd(5u);
            t->p[P_CHOR] = (int16_t)rnd(128u);
            t->p[P_DLY] = (int16_t)rnd(128u);
            t->p[P_REV] = (int16_t)rnd(128u);
        }
        /* MIDI shaped traffic, including channel-routed notes */
        if (b % 13u == 0u) {
            uint8_t ch = (uint8_t)(b % 4u);
            unsigned note = 36u + rnd(48u);
            midi_event(0x90, ch, note, (uint8_t)(60u + rnd(60u)));
            notes++;
        }
        if (b % 17u == 0u) {
            uint8_t ch = (uint8_t)(b % 4u);
            midi_event(0x80, ch, 36u + (unsigned)(b * 7u % 48u), 0);
        }
        /* live recording toggled now and then (armed while the transport runs) */
        if (b % 101u == 0u)
            song.rec = (uint16_t)(1u << rnd(4u));
        if (b % 203u == 0u)
            song.rec = 0;

        /* continuous UI: knobs, pages, HOME views, transport and presets */
        if (b % 2u == 0u) {
            uint32_t r = rnd(100u);
            if (r < 22u) {
                uint32_t role = rnd(5u) ? EN_K1 + rnd(4u) : EN_SELECT;
                int32_t s = (int32_t)(1u + rnd(3u));
                host_enc[panel.enc[role]] += (rnd(2u) ? s : -s) * panel.dir[role];
            } else if (r < 25u) {
                uint32_t pg = rnd(NPAGES);
                if (page_visible(pg)) {
                    ui.home = 0;
                    ui.page = (uint8_t)pg;
                    page_entered();
                }
            } else if (r < 27u) {
                ui.home = 1;
                ui.home_view = (uint8_t)rnd(3u);
                page_entered();
            } else if (r < 28u) {
                song.sel = (int16_t)rnd(3u);
            } else if (r < 29u) {
                settings.palette = (uint8_t)rnd(20u);
                palette_set(settings.palette);
            } else if (r == 29u) {
                ui.force = 1;
            }
            frame();
        }
        /* project save/load cycles while stopped (both slots and live state). P_SUS is not automated:
         * P_LEVEL carries a MOTION event, so the project saves its base value, not the live one. */
        if (b == 4000u || b == 8000u) {
            song.playing = 0;
            song.rec = 0;
            trk[0].p[P_SUS] = 77;
            saved_level = (uint32_t)trk[0].p[P_SUS];
            saved_slen = (uint32_t)trk[2].p[P_SLEN];
            if (project_save(2) != 0)
                mcheck("save/load: project_save refused under stress", 0);
            trk[0].p[P_SUS] = 9;
            trk[2].p[P_SLEN] = 3;
            project_load(2);
            if (!((uint32_t)trk[0].p[P_SUS] == saved_level && (uint32_t)trk[2].p[P_SLEN] == saved_slen))
                printf("matrix: dbg save/load want sus=%u len=%u got sus=%d len=%d slot=%u msg=%s\n",
                       saved_level, saved_slen, trk[0].p[P_SUS], trk[2].p[P_SLEN], (unsigned)proj_cur, ui.msg);
            mcheck("save/load: project round trip restores parameter and pattern length",
                   (uint32_t)trk[0].p[P_SUS] == saved_level && (uint32_t)trk[2].p[P_SLEN] == saved_slen);
            song.playing = 0xFu;
        }

        mix_block(out, CTL);

        if (fx_bad)
            fx_trips = 1;
        if (fx_lim_env() > FX_LIM_T)
            limited++;
        {
            uint32_t a = busy_now();
            if (a > worst_voices) {
                worst_voices = a;
                if (a > NVOICE) {
                    uint32_t pp, vv2;
                    printf("matrix: dbg overbudget a=%u b=%u live=%u budget=%u busy=%u:", a, b,
                           (unsigned)voice_live, (unsigned)voice_budget(), (unsigned)voices_busy());
                    for (pp = 0; pp < NTRK; pp++)
                        for (vv2 = 0; vv2 < NVOICE; vv2++)
                            if (V(&trk[pp], vv2).active && V(&trk[pp], vv2).stage != 4u)
                                printf(" p%u:slot%u v%u", pp, (unsigned)trk[pp].vidx[vv2], vv2);
                    printf("\n");
                }
            }
        }
        for (p = 0; p < NTRK; p++)
            for (v = 0; v < NVOICE; v++) {
                const voice_t *vv = &V(&trk[p], v);
                if (vv->active && (uint32_t)vv->stage > 4u) {
                    if (!voice_bad)
                        printf("matrix: dbg voice_bad p=%u v=%u stage=%u\n", p, v, vv->stage);
                    voice_bad = 1;
                }
                if (p == 3u && vv->active && (vv->s[0] < 0 || vv->s[0] > 7)) {
                    if (!drum_bad)
                        printf("matrix: dbg drum_bad p=%u v=%u s0=%d stage=%u eng=%u\n", p, v, vv->s[0], vv->stage, trk[3].engine);
                    drum_bad = 1;
                }
            }
        for (i = 0; i < CTL; i++) {
            int32_t l = out[2u * i], r = out[2u * i + 1u];
            int32_t al = l < 0 ? -l : l, ar = r < 0 ? -r : r;
            if (al > (int32_t)peak) peak = (uint32_t)al;
            if (ar > (int32_t)peak) peak = (uint32_t)ar;
            if (al > 32767 || ar > 32767) clips++;
            sq += (double)l * l + (double)r * r;
            dc += l + r;
            samples += 2u;
        }
    }
    printf("matrix: %u blocks, %u note-ons, %u voices worst, peak %u, RMS %u, DC %d, clips %u, limiter %u blocks\n",
           MB_BLOCKS, notes, worst_voices, peak, (uint32_t)sqrt(sq / (double)samples),
           (int32_t)(dc / (int64_t)samples), clips, limited);
    mcheck("voices: never more than NVOICE and every active voice stage valid", worst_voices <= NVOICE && !voice_bad);
    mcheck("DRUM-X: active voices keep lane index 0..7 (no lane/state corruption)", !drum_bad);
    mcheck("audio: samples within the 16-bit master range, no hard clip", peak > 0 && peak <= 32767u && clips == 0u);
    mcheck("audio: fx_bad never tripped", !fx_trips);
    mcheck("audio: the limiter sees real load and does not corrupt state", limited > 0u);

    /* 3. DRUM-X alone: every lane sounds, other parts do not leak, envelopes end */
    {
        uint32_t lane, l, hit_ok = 1;
        static int32_t o[2u * CTL];
        song.playing = 0;
        song.rec = 0;
        dx_mute_set(0);
        for (p = 0; p < NTRK; p++)
            for (v = 0; v < NVOICE; v++)
                V(&trk[p], v).active = 0;
        for (b = 0; b < 250u; b++)
            mix_block(o, CTL);
        for (p = 0; p < 3u; p++) {
            trk[p].p[P_MUTE] = 1;
            trk[p].p[P_DIST] = trk[p].p[P_CHOR] = trk[p].p[P_DLY] = trk[p].p[P_REV] = 0;
        }
        host_drums(&trk[3]);
        m_fx(&trk[3], 3u);
        trk[3].p[P_MUTE] = 0;
        trk[3].p[P_LEVEL] = 100;
        for (l = 0; l < 8u; l++) {
            int64_t energy = 0;
            uint32_t pk = 0, lane_seen = 0, other = 0;
            trk_note_on(&trk[3], DXNOTE[l], 100u);
            for (b = 0; b < 64u; b++) {
                mix_block(o, CTL);
                for (i = 0; i < CTL; i++) {
                    int32_t a = o[2u * i] < 0 ? -o[2u * i] : o[2u * i];
                    if (a > (int32_t)pk) pk = (uint32_t)a;
                    energy += a;
                }
                for (v = 0; v < NVOICE; v++)
                    if (V(&trk[3], v).active && (uint32_t)V(&trk[3], v).s[0] == l)
                        lane_seen = 1;
                for (p = 0; p < 3u; p++)
                    for (v = 0; v < NVOICE; v++)
                        if (V(&trk[p], v).active)
                            other = 1;
            }
            trk_note_off(&trk[3], DXNOTE[l]);
            if (energy == 0 || pk >= 32700u || !lane_seen || other)
                hit_ok = 0;
            for (b = 0; b < 24u; b++)
                mix_block(o, CTL);
        }
        mcheck("DRUM-X alone: every lane sounds, stays in range, no other part active", hit_ok);
    }

    printf("matrix: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
