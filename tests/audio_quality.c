/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (ETAPA 4/10) THE AUDIO QUALITY BENCH: the real block renderer, fixed scenes, metrics instead of adjectives.
 *
 * tests/fx_bench.c answers "how long"; this one answers "what comes out". It drives the same firmware sources
 * (engines, params, mod, voice, slicer, fx, seq) through mix_block() with material that is the same every run, so
 * two builds can be compared sample by sample, and it reports for each scene:
 *
 *   peak    the largest |sample| in Q15 units (32768 = full scale) -- a ceiling, not a loudness
 *   rms     the RMS of both channels
 *   dc      the mean of both channels: an offset is a pop waiting to happen and a headroom thief
 *   step    the largest |x[n] - x[n-1]| inside a channel (the discontinuity the ear calls a click)
 *   hits    how many sample steps exceed a quarter of full scale (8192): the click counter
 *   hash    FNV-1a over every sample, so "the same audio" is a number and not an impression
 *
 * Scenes: a held ANALOG note; six parts with twelve voices; a preset change under sounding notes; an engine change
 * under sounding notes; the sends taken to zero and back under notes; rapid notes on block boundaries; and the
 * maximum load (every bus fed, twelve voices). The class of every number is host x86-64 in integer maths: the DSP is
 * fixed point, so a scene and a build fix the samples exactly and the hash is reproducible. Nothing here is a
 * measurement of the FM-1, and no metric is a claim about how it sounds.
 *
 *   tests/audio_quality            prints the table
 *   tests/audio_quality --nometa   (the same; kept for symmetry with the other benches)
 *
 * tests/audio_quality.txt holds the reference hashes and thresholds for the suite.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define __attribute__(x)
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#include "felucca_tables.h"
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
static struct { volatile uint32_t notes, buttons; } fm1_in;
#include "../firmware/src/core.h"
#include "../firmware/src/engines.c"
#include "../firmware/src/morph.c"
#include "../firmware/src/params.c"
#include "../firmware/src/mod.c"
#include "../firmware/src/voice.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#include "../firmware/src/usb.c"
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/song_chain.c"
#include "../firmware/src/seq.c"

#ifndef HOSTSIM_FLASH_ID
#define HOSTSIM_FLASH_ID 1
static uint32_t fl_jedec_ram(void) { return 0x856014u; }
static uint32_t fl_status_ram(void) { return 0u; }
#endif

static void host_tracks_init(void)
{
    uint32_t i, k;
    voices_boot();
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (k = 0; k < NTRK; k++) {
        for (i = 0; i < P_E0; i++)
            trk[k].p[i] = TP[i].def;
        for (i = 0; i < NSTEP; i++)
            trk[k].step[i].time = ST_REST;
    }
    song.master_q12 = 4096;
    trk_live = NTRK;
}
static int host_rom_read(uint32_t k, uint8_t *pk)
{
    if (k >= FM6_ROMBANK_N) return 1;
    memcpy(pk, FM6_ROMBANK[k], FM6_PACKED);
    return 0;
}
static preset_t host_rec_ring[4];
static uint32_t host_rec_at;
static preset_t *host_rec(const engine_t *en, uint32_t i)
{
    preset_t *p = &host_rec_ring[host_rec_at++ & 3u];
    preset_take(p, en, i);
    return p;
}
static void host_preset(track_t *t, uint32_t e, uint32_t pi)
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
    const engine_t *en = ENGINES[e];
    const preset_t *p;
    uint32_t i, n = en->npresets;
    t->eng_req = (uint8_t)e;
    if (!n) {
        for (i = 0; i < 8u; i++)
            t->p[P_E0 + i] = en->edit[i].def;
        t->engine = t->eng_req;
        return;
    }
    pi %= n;
    p = host_rec(en, pi);
    t->preset = (uint8_t)pi;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = p->e[i];
    t->p[P_ATK] = p->env[0];
    t->p[P_DEC] = p->env[1];
    t->p[P_SUS] = p->env[2];
    t->p[P_REL] = p->env[3];
    t->p[P_ED_FLT] = p->fenv;
    t->p[P_VOICE] = p->mono ? V_LEGATO : V_POLY;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = (int16_t)(p->fx[i] ? p->fx[i] - 1 : FX_DEF[i]);
    if (!fm6_bank_read) {
        fm6_bank_used = (1u << FM6_ROMBANK_N) - 1u;
        fm6_bank_read = host_rom_read;
    }
    fm6_track_loaded(t);
    t->engine = t->eng_req;
}

#define BLK CTL
#define NBLK 1400u                                   /* 1 s of 32-sample blocks, ~34.5 ms over */
static int32_t out[2 * CTL];
static int32_t pcm[2 * BLK * NBLK];
static uint32_t pcm_n;

typedef struct { uint32_t peak, dc, rms, step, hits; uint64_t hash; } qm_t;

static qm_t measure(uint32_t from, uint32_t to)
{
    qm_t q = {0, 0, 0, 0, 0, 1469598103934665603ull};
    uint64_t acc = 0;
    int32_t prevl = 0, prevr = 0;
    uint32_t n = 0, i;
    uint32_t end = to ? to * 2u * BLK : pcm_n;
    if (end > pcm_n) end = pcm_n;
    for (i = from * 2u * BLK; i + 1u < end; i += 2u) {
        int32_t l = pcm[i], r = pcm[i + 1u];
        uint32_t al = (uint32_t)(l < 0 ? -l : l), ar = (uint32_t)(r < 0 ? -r : r);
        uint32_t dl, dr;
        if (al > q.peak) q.peak = al;
        if (ar > q.peak) q.peak = ar;
        q.dc += (uint32_t)(l + r + 0x8000);
        acc += (uint64_t)((int64_t)l * l + (int64_t)r * r);
        if (n) {
            dl = (uint32_t)(l - prevl), dr = (uint32_t)(r - prevr);
            dl = dl < 0x80000000u ? dl : (uint32_t)(-(int32_t)dl);
            dr = dr < 0x80000000u ? dr : (uint32_t)(-(int32_t)dr);
            if (dl > q.step) q.step = dl;
            if (dr > q.step) q.step = dr;
            if (dl > 8192u) q.hits++;
            if (dr > 8192u) q.hits++;
        }
        prevl = l, prevr = r;
        q.hash = (q.hash ^ (uint32_t)l) * 1099511628211ull;
        q.hash = (q.hash ^ (uint32_t)r) * 1099511628211ull;
        n++;
    }
    if (n) {
        q.dc = (uint32_t)(((int64_t)q.dc - (int64_t)n * 0x8000) / (int64_t)n);
        q.rms = (uint32_t)sqrt((double)acc / (double)(2u * n));
    }
    return q;
}

/* the same six-part setup fx_bench uses, so the two benches describe the same instrument */
static void scene_parts(uint32_t sends)
{
    uint32_t i;
    host_tracks_init();
    host_preset(&trk[0], 0, 0);
    host_preset(&trk[1], ENGI_FM6, 0);
    host_preset(&trk[2], ENGI_DRUM, 0);
    for (i = 0; i < 6u; i++) {
        if (i >= 3u) {
            host_preset(&trk[i], i == 3u ? ENGI_DRUM : (i == 4u ? 2u : 7u), 0);
        }
        trk[i].p[P_VOICE] = V_POLY;
        trk[i].p[P_SUS] = 120;
        trk[i].p[P_DIST] = 40;
        trk[i].p[P_CHOR] = sends ? 60 : 0;
        trk[i].p[P_DLY] = sends ? 70 : 0;
        trk[i].p[P_REV] = sends ? 80 : 0;
    }
    song.g[G_DMIX] = 80;
    song.g[G_CDEPTH] = 100;
}
static void chord(void)
{
    uint32_t i;
    for (i = 0; i < 6u; i++) {
        trk_note_on(&trk[i], 48u + i * 3u, 100);
        trk_note_on(&trk[i], 55u + i * 3u, 90);
    }
}
static void render(uint32_t blocks, void (*at)(uint32_t))
{
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        if (at) at(b);
        mix_block(out, BLK);
        for (i = 0; i < 2u * BLK && pcm_n < sizeof pcm / sizeof pcm[0]; i++)
            pcm[pcm_n++] = out[i];
    }
}
static void at_none(uint32_t b) { (void)b; }
static void at_preset(uint32_t b) { if (b == 400u) host_preset(&trk[0], 0, 7); }
static void at_engine(uint32_t b) { if (b == 400u) host_preset(&trk[0], ENGI_FM6, 0); }
static void at_sends(uint32_t b)
{
    if (b == 300u) { trk[0].p[P_CHOR] = 0; trk[0].p[P_DLY] = 0; trk[0].p[P_REV] = 0; }
    if (b == 700u) { trk[0].p[P_CHOR] = 60; trk[0].p[P_DLY] = 70; trk[0].p[P_REV] = 80; }
}
static void at_release(uint32_t b)                 /* (ETAPA 4) the stuck-note check: everything let go at 200 */
{
    uint32_t i;
    if (b == 200u)
        for (i = 0; i < 6u; i++) {
            trk_note_off(&trk[i], 48u + i * 3u);
            trk_note_off(&trk[i], 55u + i * 3u);
        }
}
static void at_steps(uint32_t b)
{
    if (b % 2u == 0u) trk_note_on(&trk[0], (uint32_t)(48u + (b / 2u) % 12u), 100);
    else trk_note_off(&trk[0], (uint32_t)(48u + ((b - 1u) / 2u) % 12u));
}

int main(void)
{
    static const char *const NAME[8] = {
        "one ANALOG note, held", "six parts, twelve voices", "preset change under notes",
        "engine change under notes", "sends to zero and back under notes", "rapid notes on block boundaries",
        "maximum load: every bus fed, twelve voices",
        "everything released at 200 (REL 20): the tail dies"};
    uint32_t sc;
    printf("audio_quality: host x86-64, %u Hz, %u blocks of %u samples, Q15 samples (32768 = full scale)\n",
           (unsigned)FS, NBLK, (unsigned)BLK);
    printf("  scene                                       peak    rms     dc    step  hits  hash\n");
    for (sc = 0; sc < 8u; sc++) {
        qm_t q;
        pcm_n = 0;
        scene_parts(sc != 3u);
        switch (sc) {
        case 0: trk_note_on(&trk[0], 60, 100); render(NBLK, at_none); break;
        case 1: chord(); render(NBLK, at_none); break;
        case 2: chord(); render(NBLK, at_preset); break;
        case 3: chord(); render(NBLK, at_engine); break;
        case 4: chord(); render(NBLK, at_sends); break;
        case 5: render(NBLK, at_steps); break;
        case 6: chord(); render(NBLK, at_none); break;
        default: { uint32_t z; for (z = 0; z < 6u; z++) trk[z].p[P_REL] = 20; chord(); render(NBLK, at_release); } break;
        }
        q = measure(sc == 0 ? 200u : (sc == 7u ? 1000u : 0u), 0u);
        printf("  %-42s %6u %6u %6d %6u %5u  %016llx\n", NAME[sc], q.peak, q.rms, (int)q.dc, q.step, q.hits,
               (unsigned long long)q.hash);
        if (sc >= 2u && sc <= 5u) {                 /* (ETAPA 4) the change itself: a pop is a step the steady
                                                     * scene does not already have, so the windows are compared */
            uint32_t c = sc == 5u ? 400u : 400u;
            qm_t b = measure(100u, 300u), a = measure(500u, 700u), w = measure(c - 8u, c + 8u);
            printf("      windows: before step %6u / around the change %6u / after %6u   (peak around %u)\n",
                   b.step, w.step, a.step, w.peak);
        }
    }
    return 0;
}
