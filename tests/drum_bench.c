/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* DRUM's cost per block, on the host, one lane at a time and all eight together.
 *
 *   build/host/drum_bench [blocks]          (default 4 s of blocks)
 *
 * `tests/target_budget.py` counts instructions statically and `drumx_test` says whether a hit sounds; neither
 * says what a ringing kit costs per block. This does: it hosts the real firmware through `hostsim.c`, puts DRUM
 * on part 4, strikes one lane (or all eight) on every 16th at 120 BPM and times `mix_block` over the last three
 * quarters of the run, reporting the fastest quarter so the host's own noise only ever adds. Class of the
 * measurement: HOST x86-64, this compiler, this machine. It orders two versions of the same code; it does not
 * predict the FM-1.
 *
 * The number to compare between two builds is `ns/block` for the same row: the drum code is the only thing that
 * changes, so the difference is that code's cost.
 *   cc -O2 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/drum_bench tests/drum_bench.c -lm
 */
#include "host_clock.h"          /* llvm-mingw's UCRT has no clock_gettime: the suite's own shim */
#define main hostsim_main
#include "hostsim.c"
#undef main

static double cpu_s(void)
{
#ifdef CLOCK_PROCESS_CPUTIME_ID
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#else
    return (double)clock() / (double)CLOCKS_PER_SEC;
#endif
}

/* GM notes of the eight lanes, as drumx_test strikes them */
static const uint8_t LANE_NOTE[8] = {36, 38, 39, 42, 46, 45, 37, 56};

static void strike(uint32_t lane)
{
    trk_note_on(&trk[3], LANE_NOTE[lane], 100);
}

/* one row: `blocks` blocks, a hit on every 16th (all lanes round-robin, or one lane if `lane` < 8), the fastest
 * quarter of the measured part in ns per block */
static double row(uint32_t blocks, int lane, uint32_t *busy)
{
    int32_t o[2 * CTL];
    uint32_t k, bm = 0, seg = blocks / 4u, n = 0, i;
    double best = 1e30, t0, dt;
    host_tracks_init();
    host_drums(&trk[3]);
    for (i = 0; i < NVOICE; i++)
        V(&trk[3], i).active = 0;
    t0 = 0.0;
    for (k = 0; k < blocks + 2u * FS / CTL; k++) {
        if ((k * CTL) % (FS / 8u) < CTL) {                /* a 16th: 120 BPM */
            if (lane >= 0)
                strike((uint32_t)lane);
            else
                for (i = 0; i < 8u; i++)
                    strike(i);
        }
        if (k == 2u * FS / CTL)                           /* let the first hits settle before measuring */
            t0 = cpu_s();
        mix_block(o, CTL);
        if (busy_now() > bm)
            bm = busy_now();
        if (k >= 2u * FS / CTL) {
            dt = cpu_s();
            if (++n % seg == 0u) {
                double per = (dt - t0) / (double)seg;
                best = per < best ? per : best;
                t0 = dt;
            }
        }
    }
    *busy = bm;
    return best;
}

int main(int argc, char **argv)
{
    static const char *const NAME[8] = {"kick", "snare", "clap", "hat cl", "hat op", "tom", "rim", "bell"};
    uint32_t blocks = argc > 1 ? (uint32_t)atoi(argv[1]) : 4u * FS / CTL, busy, l;
    double ns;
    printf("drum bench: %u blocks, %u samples each, HOST x86-64\n", blocks, (unsigned)CTL);
    for (l = 0; l < 8u; l++) {
        ns = row(blocks, (int)l, &busy);
        printf("  %-7s %8.1f ns/block  %7.2f us per 32 samples  (%u voices busy)\n", NAME[l], ns * 1e9,
               ns * 1e6, busy);
    }
    ns = row(blocks, -1, &busy);
    printf("  %-7s %8.1f ns/block  %7.2f us per 32 samples  (%u voices busy)\n", "all", ns * 1e9, ns * 1e6, busy);
    return 0;
}
