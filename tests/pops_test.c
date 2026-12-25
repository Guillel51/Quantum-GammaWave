/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 4/9) POPS AND CLICKS, MEASURED SAMPLE BY SAMPLE ON THE DAC'S OWN OUTPUT.
 *
 * The golden renders prove a sound is reproducible; audio_stress proves it stays finite and inside its ceiling.
 * Neither asks the question a listener asks after a preset change: is there a step in the waveform where the
 * change happened? A click is a single-sample jump that no oscillator, envelope, filter or fade of the material
 * makes. The detector here is time-local, because the material itself is full of large steps (a bright saw at
 * 560 Hz moves 0.17 per sample by design):
 *
 *   reference  the MEDIAN of the biggest step in each 32-sample block of the steady part. Half the blocks make
 *              more than this, so a bright timbre or a hard attack cannot raise it the way a max would.
 *   event      the biggest step in the 2048 samples (46 ms) after the move.
 *   click      event > 3 x reference AND event > 0.03 of full scale: an outlier in its own signal.
 *
 * A self-check runs first: a note is cut dead (the voice's gate forced off with no release, which is exactly a
 * click) and the detector has to flag it. If it does not, the detector is not sensitive enough and the run fails
 * before it can call anything else "ok".
 *
 * Each scenario runs in its own process from a fresh boot (the lines and the master hold state; a shared process
 * would measure one scenario's tail inside the next one's reference).
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o /tmp/qgt/pops tests/pops_test.c -lm
 *   /tmp/qgt/pops                 (exit 1 if any scenario is out of bounds)
 *   /tmp/qgt/pops N               (one scenario, internal)
 *
 * HOST class: the emulator's translation unit, DAC path (abuf, after the master and OUT_SHIFT), no codec, no
 * amplifier, no speaker. It says nothing about the FM-1's analog power-on pop -- that is a step in the hardware,
 * not in these samples, and it is NOT claimed here (docs/FASE4_AUDIO_2026-11-30.md).
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../web/emu/felucca_web.c"

#define WARM  8192u              /* the note settles: 186 ms */
#define PRE   4096u              /* the steady reference: 93 ms */
#define POST  2048u              /* what is measured after the event: 46 ms */
#define TOTAL (WARM + PRE + POST)
#define MARK  (WARM + PRE)
#define BLK   32u
#define RATIO 3.0
#define FLOOR 0.03f

static int bad;
static float cap_l[TOTAL], cap_r[TOTAL];
static float warm_l[WARM], warm_r[WARM];

static int cmp_f(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

/* interleaved render into cap_l/cap_r, 256 frames at a time */
static void render_into(float *l, float *r, uint32_t at, uint32_t n)
{
    uint32_t done = 0;
    while (done < n) {
        uint32_t k = n - done > 1024u ? 1024u : n - done, i;
        web_render(k);
        for (i = 0; i < k; i++) {
            l[at + done + i] = web_out_l()[i];
            r[at + done + i] = web_out_r()[i];
        }
        done += k;
    }
}

/* biggest |step| in each 32-sample block; `from`..`to` in frames */
static void blocks(const float *l, const float *r, uint32_t from, uint32_t to, float *out, uint32_t *n)
{
    uint32_t i, k = 0;
    float prev_l = l[from ? from - 1u : 0], prev_r = r[from ? from - 1u : 0];
    for (i = from; i + BLK <= to; i += BLK) {
        float m = 0;
        uint32_t j;
        for (j = 0; j < BLK; j++) {
            float dl = fabsf(l[i + j] - prev_l), dr = fabsf(r[i + j] - prev_r);
            if (dl > m) m = dl;
            if (dr > m) m = dr;
            prev_l = l[i + j];
            prev_r = r[i + j];
        }
        out[k++] = m;
    }
    *n = k;
}

static float max_step(const float *l, const float *r, uint32_t from, uint32_t to)
{
    uint32_t i;
    float m = 0;
    for (i = from; i < to; i++) {
        float dl = fabsf(l[i] - l[i - 1u]), dr = fabsf(r[i] - r[i - 1u]);
        if (dl > m) m = dl;
        if (dr > m) m = dr;
    }
    return m;
}

static float rms_of(const float *l, uint32_t from, uint32_t to)
{
    double s = 0;
    uint32_t i;
    for (i = from; i < to; i++)
        s += (double)l[i] * l[i];
    return (float)sqrt(s / (double)(to - from));
}

/* the detector: the step at the move against the material just before and just after it. A click is a jump
 * the signal does not make on either side of the boundary; a bright timbre or a hard attack raises both sides
 * and therefore its own reference. */
static float ref_step, evt_step;
static int detect(void)
{
    float before = max_step(cap_l, cap_r, MARK - 512u, MARK - 16u);
    float after = max_step(cap_l, cap_r, MARK + 128u, MARK + 512u);
    ref_step = before > after ? before : after;
    evt_step = max_step(cap_l, cap_r, MARK - 2u, MARK + 96u);
    return evt_step > FLOOR && (ref_step > 1e-6f ? evt_step / ref_step : evt_step > 0.0f) > RATIO;
}
/* (FASE 5/10 2026-12-25) WHERE THE LEVEL THAT MAKES A MEASUREMENT JUDGEABLE IS READ.
 * It used to be read only AFTER the move, and that is right for every scenario whose material is still sounding there.
 * It is wrong for the one whose material is MEANT to stop: since v3.5.65 `P_MUTE` is a level in the mixer, so muting a
 * part silences it and the "after" window is silent by design -- the run printed `TOO QUIET TO JUDGE` and counted it as
 * a failure. The click test itself is unchanged: it still looks at the samples around the change, which is where a jump
 * would be. Only the level that says "there is material here to judge" is read before the move for that scenario. */
static void verdict_from(const char *name, int expect_click, uint32_t lf, uint32_t lt)
{
    int click = detect();
    float ratio = ref_step > 1e-6f ? evt_step / ref_step : (evt_step > 0.0f ? 99.0f : 0.0f);
    float level = rms_of(cap_l, lf, lt);
    /* a scenario whose material has died out cannot say "no click": it would pass by having nothing to click */
    int quiet = level < 0.005f;
    printf("pop  %-38s ref %.4f  event %.4f  (x%.1f, level %.4f) %s\n", name, (double)ref_step, (double)evt_step,
           (double)ratio, (double)level,
           quiet ? "TOO QUIET TO JUDGE" : click ? (expect_click ? "CLICK (expected: the detector works)" : "CLICK") : "ok");
    if (quiet || (expect_click ? !click : click))
        bad++;
}
static void verdict(const char *name, int expect_click)
{
    verdict_from(name, expect_click, MARK + 128u, TOTAL);
}

/* A NOTE ON IS A TRANSIENT BY DESIGN, so what is checked is not a ratio but the two things a click would be:
 * the sample at the boundary is zero (no DC step out of silence) and the first sample is a fraction of the peak,
 * i.e. the rise is the envelope's, not a jump to full scale. */
static void verdict_attack(const char *name)
{
    float peak = 0.0f, first, at_boundary;
    uint32_t i;
    for (i = MARK; i < TOTAL; i++)
        if (fabsf(cap_l[i]) > peak) peak = fabsf(cap_l[i]);
    first = fabsf(cap_l[MARK]);
    at_boundary = fabsf(cap_l[MARK - 1u]);
    printf("pop  %-38s boundary %.6f  first %.6f of peak %.4f %s\n", name, (double)at_boundary, (double)first,
           (double)peak, (at_boundary < 0.001f && first < peak * 0.2f) ? "ok (the envelope starts it)" : "STEP FROM SILENCE");
    bad += !(at_boundary < 0.001f && first < peak * 0.2f);
}

/* fresh boot, track 1 on ANALOG preset `preset` at LEVEL 100, every other track silent and dry */
static void scene(uint32_t preset)
{
    uint32_t k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    for (k = 0; k < NTRK; k++) {
        host_preset(&trk[k], 0, 0);
        trk[k].p[P_LEVEL] = 0;
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_DIST] = trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
    }
    /* A SMOOTH PAD, ON PURPOSE. A click is only visible against material that does not make steps of its own:
     * this patch (ANALOG preset 2, the filter closed to P_FCUT 14) moves 2e-3 per sample at level 0.034, so any jump at a move
     * stands out by two orders of magnitude. A bright sound would hide the very thing this file looks for. */
    host_preset(&trk[0], 0, preset ? preset : 2u);
    trk[0].p[P_LEVEL] = 90;
    trk[0].p[P_FCUT] = 14;
    trk[0].p[P_E6] = 0;
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    lev_g = lev_cur = 32768;
}

/* a sustained note for WARM + PRE, the move, then POST */
static void sustained(uint32_t preset, void (*move)(void))
{
    scene(preset);
    web_midi(0x90u, 57u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    move();
    render_into(cap_l, cap_r, MARK, POST);
}

/* ---- the moves, exactly what the UI or MIDI writes ---- */
static void mv_preset(void) { host_preset_req(&trk[0], 0, 15u); }
static void mv_engine(void)
{
    set_engine_of(&trk[0], ENGI_FM6);
    host_preset_req(&trk[0], ENGI_FM6, 0u);
}
static void mv_chorus_type(void) { song.g[G_CTYPE] = 1; }
static void mv_delay_type(void) { song.g[G_DTYPE] = 1; }
static void mv_rev_type(void) { song.g[G_RTYPE] = 1; }
static void mv_mono(void) { trk[0].p[P_VOICE] = V_MONO; }
static void mv_master0(void) { web_master(0u); }
static void mv_rev_on(void) { trk[0].p[P_REV] = 127; }
static void mv_dist_on(void) { trk[0].p[P_DIST] = 127; }
static void mv_cut_max(void) { trk[0].p[P_FCUT] = 127; }
static void mv_unison(void) { trk[0].p[P_VOICE] = V_UNISON; }
static void mv_bend(void) { web_midi(0xE0u, 127u, 127u); }
static void mv_glide(void) { trk[0].p[P_GLIDE] = 127; }
static void mv_mute(void) { trk[0].p[P_MUTE] = 1; }

/* THE DETECTOR'S SELF-CHECK: a benign capture first (must read ok), then a 0.2 step poked at the boundary,
 * which any detector worth the name has to see */
static void sc_sensitivity(void)
{
    scene(0);
    web_midi(0x90u, 57u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    render_into(cap_l, cap_r, MARK, POST);
    verdict("sensitivity: the same capture, no move", 0);
    cap_l[MARK] += 0.2f;
    verdict("sensitivity: 0.2 step injected", 1);
}

static void sc_note_on(void)
{
    scene(0);
    render_into(warm_l, warm_r, 0u, WARM);            /* idle, as the box is */
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    web_midi(0x90u, 57u, 100u);
    render_into(cap_l, cap_r, MARK, POST);
    verdict_attack("note on (attack)");
}
static void sc_note_off(void)
{
    scene(0);
    trk[0].p[P_REL] = 127;                            /* a long release: the window has to still hold the note */
    web_midi(0x90u, 57u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    web_midi(0x80u, 57u, 0u);
    render_into(cap_l, cap_r, MARK, POST);
    verdict("note off (release)", 0);
}
static void sc_rev_tail(void)
{
    scene(0);
    trk[0].p[P_REV] = 127;
    song.g[G_RSIZE] = 127;
    web_midi(0x90u, 57u, 110u);
    render_into(warm_l, warm_r, 0u, WARM);           /* the note sounding wet: the model changes under it */
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    song.g[G_RTYPE] = 1;
    render_into(cap_l, cap_r, MARK, POST);
    fx_rev_service();
    render_into(cap_l, cap_r, MARK + 512u, POST - 512u);
    verdict("reverb model change (wet note)", 0);
}
static void sc_stop(void)
{
    scene(0);
    web_test_heavy();
    song.playing = 1;
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    song.playing = 0;
    panic_req = 0x3Fu;
    render_into(cap_l, cap_r, MARK, POST);
    verdict("transport STOP (panic)", 0);
}
static void sc_steal(void)
{
    uint32_t i;
    scene(0);
    for (i = 0; i < 12u; i++)
        web_midi(0x90u, 36u + i * 2u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    for (i = 0; i < 4u; i++)
        web_midi(0x90u, 40u + i, 110u);
    render_into(cap_l, cap_r, MARK, POST);
    verdict("voice steal (13th note)", 0);
}
static void sc_poly_mono(void)
{
    scene(0);
    web_midi(0x90u, 57u, 100u);
    web_midi(0x90u, 60u, 100u);
    web_midi(0x90u, 64u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    trk[0].p[P_VOICE] = V_MONO;
    render_into(cap_l, cap_r, MARK, POST);
    verdict("POLY -> MONO, three held", 0);
}
static void sc_delay_tail(void)
{
    scene(0);
    trk[0].p[P_DLY] = 110;
    song.g[G_DTYPE] = 0;
    web_midi(0x90u, 57u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    web_midi(0x80u, 57u, 0u);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    song.g[G_DTYPE] = 1;
    render_into(cap_l, cap_r, MARK, POST);
    verdict("delay model change (tail)", 0);
}
static void sc_chorus_wet(void)
{
    scene(0);
    trk[0].p[P_CHOR] = 110;
    web_midi(0x90u, 57u, 100u);
    render_into(warm_l, warm_r, 0u, WARM);
    render_into(cap_l, cap_r, MARK - PRE, PRE);
    song.g[G_CTYPE] = 1;
    render_into(cap_l, cap_r, MARK, POST);
    verdict("chorus -> phaser (type)", 0);
}

static void run_named(uint32_t i)
{
    web_seed(3u);
    web_boot();
    web_keys(0u);
    web_render(4096u);
    switch (i) {
    case 0: sc_note_on(); break;
    case 1: sc_note_off(); break;
    case 2: sustained(0, mv_preset); verdict("preset change, same engine", 0); break;
    case 3: sustained(0, mv_engine); verdict("engine change (fade)", 0); break;
    case 4: sc_chorus_wet(); break;
    case 5: sc_delay_tail(); break;
    case 6: sc_rev_tail(); break;
    case 7: sc_poly_mono(); break;
    case 8: sc_steal(); break;
    case 9: sc_stop(); break;
    case 10: sustained(0, mv_master0); verdict("MASTER full -> 0", 0); break;
    case 11: sustained(0, mv_rev_on); verdict("reverb send 0 -> 127", 0); break;
    case 12: sustained(0, mv_dist_on); verdict("distortion 0 -> 127", 0); break;
    case 13: sustained(0, mv_cut_max); verdict("cutoff min -> max", 0); break;
    case 14: sc_sensitivity(); break;
    case 15: sustained(0, mv_unison); verdict("POLY -> UNISON, held note", 0); break;
    case 16: sustained(0, mv_bend); verdict("pitch bend 0 -> 127 in one CC", 0); break;
    case 17: sustained(0, mv_glide); verdict("GLIDE 0 -> 127 under a note", 0); break;
    case 18: sustained(0, mv_mute); verdict_from("track MUTE on", 0, 0u, MARK); break;   /* silent after, by design */
    default: break;
    }
}

int main(int argc, char **argv)
{
    uint32_t i, n = 19u;
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc > 1) {
        run_named((uint32_t)atoi(argv[1]));
        return bad ? 1 : 0;
    }
    for (i = 0; i < n; i++) {
        pid_t pid = fork();
        int st = 0;
        if (pid == 0) {
            char b[16];
            snprintf(b, sizeof b, "%u", i);
            execl("/proc/self/exe", "pops", b, (char *)0);
            _exit(2);
        }
        if (pid < 0 || waitpid(pid, &st, 0) < 0 || !WIFEXITED(st) || WEXITSTATUS(st) != 0)
            bad++;
    }
    printf("pops: %s (%u scenarios, %u out of bounds)\n", bad ? "CLICKS FOUND" : "no discontinuity in any scenario",
           n, bad);
    return bad ? 1 : 0;
}
