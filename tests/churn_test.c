/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/9) CHURN: THE MOVES THAT MAKE A UNIT REBOOT, MADE ON PURPOSE AND FAST.
 *
 * audio_stress holds one song and switches an engine every 46 ms. This one is the opposite shape: the user
 * with both hands, at an impossible speed -- an engine switch under a note that is still sounding, then a
 * different preset of the new engine, a voice mode, an FX model, bend, sustain and a program change, every
 * one of them before the block that follows is rendered. Each iteration renders 32 samples, so the state the
 * engines see is the one a switch leaves half-built: the window the crash report was about.
 *
 * It is a host build with ASan and UBSan (see the command below): the point is not a sound, it is a read or
 * a write outside an object, an index left over from the engine that was there a block ago, or a signed
 * overflow in the pitch maths of an engine that just changed under a held note. The firmware's own guards
 * (hal/fm1_guard.h) are the unit's version of the same question; this is the version that can run here.
 *
 * Also checked every iteration, because the report should not have to guess:
 *   structure   each track's engine and its requested engine are indexes of ENGINES, its preset is inside
 *               that engine's library, its voice mode and pan are in range
 *   output      every sample finite, and the peak below a broken-gain ceiling
 *
 *   cc -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -w -Ibuild/gen -Ifirmware/src \
 *      -o /tmp/qgt/churn tests/churn_test.c -lm
 *   /tmp/qgt/churn [iterations]        (default 400)
 *
 * HOST class: the emulator's translation unit (web/emu/felucca_web.c), no second core, no interrupts: it
 * proves the state machine and the tables, not the timing on an AC791N and not a unit.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "../web/emu/felucca_web.c"

static uint32_t rs;
static uint32_t rnd(uint32_t n)
{
    rs = rs * 1664525u + 1013904223u;
    return (rs >> 8) % (n ? n : 1u);
}

int main(int argc, char **argv)
{
    uint32_t iters = argc > 1 ? (uint32_t)atoi(argv[1]) : 400u, i, k, fails = 0, switches = 0;
    uint8_t prev_eng[NTRK];
    const uint32_t ntrk = (uint32_t)(sizeof trk / sizeof trk[0]);
    if (!iters)
        iters = 1u;
    rs = 0xC0FFEEu;
    web_seed(11u);
    web_boot();
    web_keys(0u);
    web_render(4096u);
    web_test_heavy();                                    /* three tracks playing, the sequencer's material */
    for (k = 0; k < ntrk; k++)
        prev_eng[k] = trk[k].engine;

    for (i = 0; i < iters; i++) {
        uint32_t t = rnd(ntrk), note = 36u + rnd(52u);
        track_t *tr = &trk[t];
        uint32_t e = rnd(NENGINES);

        /* a note sounding, then the switch under it: the engine changes while the voice holds the note */
        web_midi(0x90u | (t + 1u), note, 80u + rnd(48u));
        if (eng_ok(e)) {
            set_engine_of(tr, e);                       /* the request the audio ISR applies (eng_req) */
            if (ENGINES[e]->npresets)
                host_preset_req(tr, e, rnd(ENGINES[e]->npresets));   /* a preset of it, as PRESETS does */
            tr->p[P_VOICE] = (uint8_t)rnd(4u);
            tr->p[P_GLIDE] = (uint8_t)rnd(128u);
            tr->p[P_PAN] = (uint8_t)rnd(128u);
            tr->p[P_MUTE] = (uint8_t)(rnd(8u) == 0u);
        }
        /* the global FX, one block after another: a model change clears the bus it leaves */
        song.g[G_RTYPE] = (uint8_t)rnd(5u);
        song.g[G_DTYPE] = (uint8_t)(song.g[G_DTYPE] ? 0u : 1u);
        song.g[G_CTYPE] = (uint8_t)(song.g[G_CTYPE] ? 0u : 1u);
        song.g[G_DPING] = (uint8_t)rnd(2u);
        song.g[G_RSIZE] = (uint8_t)rnd(128u);
        song.g[G_RPRE] = (uint8_t)rnd(128u);
        fx_rev_service();                                /* main.c calls this off the ISR, every loop */
        /* and the controller moves that arrive with it */
        web_midi(0xE0u | (t + 1u), rnd(128u), rnd(128u));
        web_midi(0xB0u | (t + 1u), 64u, rnd(2u) ? 127u : 0u);        /* sustain */
        web_midi(0xB0u | (t + 1u), 1u, rnd(128u));                  /* modulation */
        web_midi(0xC0u | (t + 1u), rnd(NENGINES), 0u);              /* a program change on the same part */
        web_render(32u);
        if ((i & 7u) == 7u)
            web_render(512u);                           /* 16 blocks: the engine fade reaches its switch */
        if (rnd(2u))
            web_midi(0x80u | (t + 1u), note, 0u);

        /* the report's invariants: nothing may point outside its table */
        for (k = 0; k < ntrk; k++) {
            const track_t *q = &trk[k];
            const engine_t *eng = q->engine < NENGINES ? ENGINES[q->engine] : 0;
            if (!eng) {
                printf("FAIL iter %u seed 0x%08X: track %u engine %u outside ENGINES\n", i, rs, k, q->engine);
                fails++;
                continue;
            }
            if (q->eng_req >= NENGINES) {
                printf("FAIL iter %u seed 0x%08X: track %u requested engine %u\n", i, rs, k, q->eng_req);
                fails++;
            }
            /* the preset belongs to the engine the UI asked for (eng_req); `engine` is what the ISR still renders
             * until the fade ends, and that pair is meant to differ for those blocks */
            if (q->eng_req < NENGINES && q->preset >= ENGINES[q->eng_req]->npresets &&
                ENGINES[q->eng_req]->npresets) {
                printf("FAIL iter %u seed 0x%08X: track %u preset %u outside %u of engine %u\n", i, rs, k,
                       q->preset, ENGINES[q->eng_req]->npresets, q->eng_req);
                fails++;
            }
            if (q->p[P_VOICE] > 3u || q->p[P_PAN] > 127u) {
                printf("FAIL iter %u seed 0x%08X: track %u voice %u pan %u\n", i, rs, k, q->p[P_VOICE], q->p[P_PAN]);
                fails++;
            }
        }
        for (k = 0; k < ntrk; k++) {                     /* evidence that the fade really reached its switch */
            if (trk[k].engine != prev_eng[k]) {
                switches++;
                prev_eng[k] = trk[k].engine;
            }
        }
        {   /* the samples this state produced */
            uint32_t n = 32u;
            float *l = web_out_l(), *r = web_out_r();
            for (k = 0; k < n; k++) {
                if (!isfinite(l[k]) || !isfinite(r[k])) {
                    printf("FAIL iter %u seed 0x%08X: sample %u not finite\n", i, rs, k);
                    fails++;
                    break;
                }
                if (fabsf(l[k]) > 8.0f || fabsf(r[k]) > 8.0f) {
                    printf("FAIL iter %u seed 0x%08X: sample %u past the ceiling (%.2f, %.2f)\n", i, rs, k,
                           (double)l[k], (double)r[k]);
                    fails++;
                    break;
                }
            }
        }
        if (fails > 8u) {
            printf("churn: stopping at iteration %u, %u failures\n", i, fails);
            break;
        }
    }
    if (fails) {
        printf("churn: FAILED (%u), %u iterations\n", fails, iters);
        return 1;
    }
    printf("churn: ok, %u iterations of engine + preset + FX + MIDI churn under held notes (%u engine switches)\n",
           iters, switches);
    return 0;
}
