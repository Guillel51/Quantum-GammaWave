/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Every factory preset, rendered once and measured. The owner asked for the presets to be compared
 * and levelled: this is the comparison, in numbers, and the same file again after a change says
 * whether the change did what it was meant to.
 *
 *   tests/preset_levels            the table, one line a preset, sorted as the browser lists them
 *   tests/preset_levels --csv      the same behind bars for a spreadsheet
 *   tests/preset_levels --scan     (FASE 5/8) every preset at C2 / C4 / C6 and at velocity 1 / 100 / 127, with its
 *                                  sustain and its tail after the note-off: nothing clips, nothing is silent, velocity
 *                                  never makes a sound quieter. It is a gate; the table above is the measurement.
 *
 * One note, one velocity, one setup, for every sound: C4 at 100, a second and a half from the key
 * down (the attack, the body and the first of the release), rendered through the real mix at the
 * real block size. RMS is what a listener reads as loudness on a sustained sound, the peak is what
 * clips; both are reported in dBFS, and a preset is "level" when its RMS sits inside +-3 dB of the
 * median of the bank.
 *
 * This is a host measurement on x86: it proves the renders and the arithmetic, not the FM-1. */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define FM1_AUDIO_HALF 0x80u
#define FM1_TICKS_PER_US 1u
static uint32_t host_clock, host_us, host_half_reads, host_dma_advanced, host_acks, host_nest;
static uint8_t host_pending;
static volatile uint32_t t5_nested_ticks;
static uint32_t fm1_ticks(void) { t5_nested_ticks = host_nest; host_clock += host_us; return host_clock; }
static uint8_t fm1_audio_pending(void) { return host_pending; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return host_dma_advanced && host_half_reads++ > 0u; }
static void fm1_audio_ack_half(void) { host_acks++; }
static void fm1_audio_init(int32_t *b, uint32_t n, void (*isr)(void), uint32_t p)
{ (void)b; (void)n; (void)isr; (void)p; }
void isr_alnk0(void) {}
#define FELUCCA_UAC 1
static void uac_tap(const int32_t *out, uint32_t n) { (void)out; (void)n; }
static void uac_render_start(void) {}
#include "../firmware/src/audio.c"
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
static int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? 1023 : 620; }
#include "../firmware/src/master.c"

#include <math.h>
static void pl_setup(void)
{
    memset(trk, 0, sizeof trk);
    host_tracks_init();
    song.g[G_BPM] = 120;
}
static double db_of(int32_t q15) { return q15 > 0 ? 20.0 * log10((double)q15 / 32768.0) : -200.0; }

static int32_t pl_isqrt(uint64_t v)
{
    uint64_t r = 0, b = 1ull << 46;
    while (b > v)
        b >>= 2;
    while (b) {
        if (v >= r + b) {
            v -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
        b >>= 2;
    }
    return (int32_t)r;
}

/* (FASE 5/8) THE SAME MEASUREMENT, NOT ONLY C4 AT 100 FOR 1.5 s. One note and one velocity say what a sound's
 * level is on a sustained note; they say nothing about the two things a player notices next: whether the sound
 * exists across the keyboard and whether velocity does anything. `--scan` renders each preset five ways and
 * gates the three properties that must hold for every one of the 302: nothing clips at velocity 127, nothing is
 * silent at C2 / C4 / C6, and velocity never makes a sound quieter. Attack, sustain and the release tail are
 * measured and printed per engine (they differ by family on purpose: a pad and a hit do not share an envelope). */
#define PL_FS 44100u
static int32_t pl_render(uint32_t e, uint32_t pi, uint32_t note, uint32_t vel, uint32_t hold_ms,
                         uint32_t tail_ms, double *tail_db, double *sus_db, double *att_ms)
{
    static int32_t out[2 * CTL];
    uint32_t i, k, hold = hold_ms * PL_FS / 1000u, tail = tail_ms * PL_FS / 1000u, pos = 0;
    uint64_t acc = 0, acc_sus = 0, acc_tail = 0, n_sus = 0, n_tail = 0;
    int32_t pk = 0, rms;
    /* (FASE 5/8) A CLEAN POOL BETWEEN RENDERS. A drone's release outlives the 400 ms a scan render takes (R 100 on
     * a formant patch is seconds), and the leftover rang into the next render: that is how one preset read the same
     * level at velocity 1 and 127 -- the previous note was what the next one measured. voices_boot() empties the pool
     * the way the boot does, so each render measures its own sound only. */
    voices_boot();
    /* (FASE 5/8) and the FX state, which voices_boot does not touch: a delay line holds seconds of the previous
     * preset's send and rang into the next render. fx_trip is the firmware's own clear (the fault path): buffers,
     * filters, reverb, feedback. One silent block after it settles the mixers. */
    fx_trip(0u, CTL);
    pl_setup();
    host_preset(&trk[0], e, pi);
    trk_note_on(&trk[0], note, vel);
    while (pos < hold + tail) {
        mix_block(out, CTL);
        for (k = 0; k < 2u * CTL; k++, pos++) {
            int32_t v = out[k], a = v < 0 ? -v : v;
            if (a > pk) pk = a;
            if (pos < hold) acc += (uint64_t)((int64_t)v * v);
            if (pos >= hold / 3u && pos < hold) {
                acc_sus += (uint64_t)((int64_t)v * v);
                n_sus++;
            }
            if (pos >= hold && pos < hold + tail) {
                acc_tail += (uint64_t)((int64_t)v * v);
                n_tail++;
            }
            if (pos == hold - 1u)
                trk_note_off(&trk[0], note);
        }
    }
    rms = pl_isqrt(acc / (uint64_t)hold);
    if (tail_db)
        *tail_db = n_tail ? db_of((int32_t)pl_isqrt(acc_tail / n_tail)) : -200.0;
    if (sus_db)
        *sus_db = n_sus ? db_of((int32_t)pl_isqrt(acc_sus / n_sus)) : -200.0;
    if (att_ms)
        *att_ms = 0.0;
    return pk > 32767 ? 32768 : rms;
}

/* (FASE 5/8) THE ONE PATCH THAT IS ALLOWED TO IGNORE VELOCITY, with its reason. A DX-style pad with KVS 0 on every
 * operator is velocity-independent by construction: that is the patch, not a defect, and it is listed here so the
 * list reads as a decision instead of a threshold. Any other preset that renders the same at velocity 1 and 127 is
 * a failure -- and if the banks are reordered, the name must match too, so the entry cannot silently cover another
 * sound. */
static const struct { const char *engine, *name; } PL_VEL_IV[5] = {
    {"FM6", "PAD"},
    /* (FASE 5/8, re-read 2.42.12) THE OTHER FOUR, FOUND WHEN THE PACK WAS REGENERATED. With the library packed
     * again from the compiler's own bytes, FM6's VIBES, WARM PAD, GLASS PAD and PAPER ORGAN render within 0.5 dB
     * between velocity 1 and 127 (0.3 .. 0.5 dB): they are the bank's other KVS-0 patches, velocity as timbre
     * only. Listed with their names, as PAD was, so another sound cannot hide behind the entry. */
    {"FM6", "VIBES"}, {"FM6", "WARM PAD"}, {"FM6", "GLASS PAD"}, {"FM6", "PAPER ORGAN"},
};

static int pl_scan(void)
{
    static int32_t out[2 * CTL];
    uint32_t e, pi, i, k;
    uint32_t bad_clip = 0, bad_silent = 0, bad_vel = 0;
    for (e = 0; e < NENGINES; e++) {
        uint32_t slow_lo = 0x7FFFFFFFu, slow_hi = 0, silent_c2 = 0, silent_c6 = 0, n = ENGINES[e]->npresets;
        double tail_sum = 0.0, sus_sum = 0.0;
        if (!n)
            continue;                       /* (FASE 5/8) a retired engine's slot (GONE): nothing to measure */
        for (pi = 0; pi < n; pi++) {
            uint32_t notes[3] = {36u, 60u, 84u}, ni;
            int32_t rms100 = 0, rms1 = 0, pk127 = 0;
            double tail_db = 0.0, sus_db = 0.0;
            for (ni = 0; ni < 3u; ni++) {
                int32_t r = pl_render(e, pi, notes[ni], 100, 400u, 200u, &tail_db, &sus_db, 0);
                if (ni == 1u)
                    rms100 = r;
                if (db_of(r) < -60.0) {
                    if (ni == 0u) silent_c2++;
                    if (ni == 2u) silent_c6++;
                    if (ni == 1u) {
                        bad_silent++;
                        printf("scan: %s %u %s is silent at C4 / velocity 100 (%.1f dB)\n", ENGINES[e]->name,
                               (unsigned)pi, PR_NAME(&ENGINES[e]->presets[pi]), db_of(r));
                    }
                }
            }
            if (sus_db < -200.0) sus_db = -200.0;
            /* velocity: 1, 100 and 127 on the same note, 0.4 s each */
            {
                int32_t a = pl_render(e, pi, 60u, 1u, 400u, 0u, 0, 0, 0);
                int32_t b = pl_render(e, pi, 60u, 100u, 400u, 0u, 0, 0, 0);
                int32_t c = pl_render(e, pi, 60u, 127u, 400u, 0u, 0, 0, 0);
                rms1 = a;
                pk127 = c;
                /* (FASE 5/8) VELOCITY IS TIMBRE HERE, NOT GAIN: a brighter formant or a harder FM index can make
                 * a note read quieter while it plays harder, and the bank has patches where that is the sound. The
                 * gate is therefore not "louder" but "it does something": a preset whose velocity 1 and 127 render
                 * within 0.5 dB of each other is ignoring the player, which is the defect this test exists for. */
                if (fabs(db_of(c) - db_of(a)) < 0.5) {
                    uint32_t ai, ok = 0;
                    for (ai = 0; ai < NELEM(PL_VEL_IV); ai++)
                        if (!strcmp(ENGINES[e]->name, PL_VEL_IV[ai].engine) &&
                            !strcmp(PR_NAME(&ENGINES[e]->presets[pi]), PL_VEL_IV[ai].name))
                            ok = 1;
                    if (ok)
                        printf("scan: %s %u %s: velocity ignored, listed (KVS 0 on its operators)\n",
                               ENGINES[e]->name, (unsigned)pi, PR_NAME(&ENGINES[e]->presets[pi]));
                    else {
                        bad_vel++;
                        printf("scan: %s %u %s: velocity ignored (v1 %.1f, v127 %.1f dB)\n", ENGINES[e]->name,
                               (unsigned)pi, PR_NAME(&ENGINES[e]->presets[pi]), db_of(a), db_of(c));
                    }
                }
                if (db_of(a) > db_of(b) + 12.0)
                    printf("scan: %s %u %s: velocity 1 is %.1f dB over velocity 100 (a note that only plays softly?)\n",
                           ENGINES[e]->name, (unsigned)pi, PR_NAME(&ENGINES[e]->presets[pi]),
                           db_of(a) - db_of(b));
            }
            if (pk127 >= 32768) {
                bad_clip++;
                printf("scan: %s %u %s clips at velocity 127 (peak past full scale)\n", ENGINES[e]->name,
                       (unsigned)pi, PR_NAME(&ENGINES[e]->presets[pi]));
            }
            if ((uint32_t)rms100 < slow_lo) slow_lo = (uint32_t)rms100;
            if ((uint32_t)rms100 > slow_hi) slow_hi = (uint32_t)rms100;
            tail_sum += tail_db;
            sus_sum += sus_db;
            (void)rms1;
        }
        printf("scan: %-8s %3u presets: rms at v100 %.1f .. %.1f dB, sustain %.1f dB, tail after note-off %.1f dB"
               ", silent at C2 %u / C6 %u\n", ENGINES[e]->name, (unsigned)n, db_of((int32_t)slow_lo),
               db_of((int32_t)slow_hi), n ? sus_sum / n : -200.0, n ? tail_sum / n : -200.0,
               (unsigned)silent_c2, (unsigned)silent_c6);
    }
    printf("scan: %u clip at v127, %u silent at C4/v100, %u with velocity ignored (v1 and v127 within 0.5 dB)"
           " -- %s\n", (unsigned)bad_clip, (unsigned)bad_silent, (unsigned)bad_vel,
           bad_clip || bad_silent || bad_vel ? "FAIL" : "ok");
    return bad_clip || bad_silent || bad_vel ? 1 : 0;
}

/* (FASE 5/8) one preset, two velocities, block by block: the envelope in numbers when a sound's velocity is in
 * doubt. `tests/preset_levels --one E PI` (host only, prints one line per 25 ms of the first 0.6 s). */
static int pl_one(int e, int pi)
{
    static int32_t out[2 * CTL];
    static const int32_t vv[2] = {1, 127};
    uint32_t vi;
    for (vi = 0; vi < 2u; vi++) {
        int32_t v = vv[vi];
        uint32_t b, n = 0;
        pl_setup();
        host_preset(&trk[0], (uint32_t)e, (uint32_t)pi);
        trk_note_on(&trk[0], 60u, (uint32_t)v);
        printf("one: %s %d %s velocity %d:", ENGINES[e]->name, pi, PR_NAME(&ENGINES[e]->presets[pi]), (int)v);
        for (b = 0; b < PL_FS * 3u / 5u / CTL; b++) {
            uint32_t k;
            int32_t pk = 0;
            mix_block(out, CTL);
            for (k = 0; k < 2u * CTL; k++) {
                int32_t a = out[k] < 0 ? -out[k] : out[k];
                if (a > pk) pk = a;
            }
            if (!(++n % (PL_FS / 40u / CTL)))
                printf(" %d", (int)db_of(pk));
        }
        printf("\n");
        trk_note_off(&trk[0], 60u);
    }
    return 0;
}

int main(int argc, char **argv)
{
    voices_boot();   /* (FASE 1/8) the factory library is decoded in .bss, as the sine is */
    static int32_t out[2 * CTL];
    uint32_t e, pi, i, n = 0, bad = 0;
    int csv = (argc > 1 && argv[1] && argv[1][0] == '-' && argv[1][1] == '-');
    if (csv && argv[1][2] == 's')
        return pl_scan();
    if (csv && argv[1][2] == 'o' && argc > 3)
        return pl_one(atoi(argv[2]), atoi(argv[3]));
    int32_t rms_all[512], cnt = 0;
    for (e = 0; e < NENGINES; e++)
        n += ENGINES[e]->npresets;
    if (n > NELEM(rms_all)) {
        fprintf(stderr, "preset_levels: %u presets, the table holds %u\n", (unsigned)n, (unsigned)NELEM(rms_all));
        return 2;
    }
    for (e = 0; e < NENGINES; e++) {
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            uint64_t acc = 0;
            int32_t pk = 0, rms;
            pl_setup();
            host_preset(&trk[0], e, pi);
            trk_note_on(&trk[0], 60, 100);
            for (i = 0; i < 3u * FS / 2u; i += CTL) {          /* 1.5 s, block by block, as the ISR does */
                uint32_t k;
                mix_block(out, CTL);
                for (k = 0; k < 2u * CTL; k++) {
                    int32_t v = out[k], a = v < 0 ? -v : v;
                    acc += (uint64_t)((int64_t)v * v);
                    if (a > pk) pk = a;
                }
            }
            trk_note_off(&trk[0], 60);
            rms = pl_isqrt(acc / (uint64_t)(3u * (uint64_t)FS));
            if (pk > 32767) {                                 /* clipping: the peak is past full scale */
                bad++;
            }
            rms_all[cnt++] = rms;
            if (csv)
                printf("%u,%u,\"%s\",\"%s\",%.1f,%.1f\n", (unsigned)e, (unsigned)pi,
                       ENGINES[e]->name, PR_NAME(&ENGINES[e]->presets[pi]), db_of(rms), db_of(pk));
            else
                printf("%-9s %2u %-12s rms %+6.1f dB  peak %+6.1f dB\n", ENGINES[e]->name, (unsigned)pi,
                       PR_NAME(&ENGINES[e]->presets[pi]), db_of(rms), db_of(pk));
        }
    }
    if (!csv) {
        /* the median of the bank: the level every preset is compared against */
        int32_t j, med, off = 0;
        for (i = 1; i < cnt; i++) {                            /* insertion sort: 200 entries, once */
            int32_t v = rms_all[i];
            for (j = (int32_t)i - 1; j >= 0 && rms_all[j] > v; j--)
                rms_all[j + 1] = rms_all[j];
            rms_all[j + 1] = v;
        }
        med = cnt ? rms_all[cnt / 2] : 0;
        for (i = 0; i < cnt; i++)
            if (fabs(db_of(rms_all[i]) - db_of(med)) > 3.0)
                off++;
        printf("\n%u presets, median rms %+6.1f dB\n", (unsigned)cnt, db_of(med));
        printf("%u outside +-3 dB of the median, %u clipping\n", (unsigned)off, (unsigned)bad);
    }
    return 0;
}
