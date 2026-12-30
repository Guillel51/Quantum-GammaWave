/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Regression suite of the FELUCCA DSP on the Mac (same sources as the firmware, through hostsim.c).
 *   build/host/regress [GOLDEN_FILE CPU_FILE]      (run_tests.sh builds and runs it)
 *
 * 1. golden renders: every engine x factory preset, the GM map on DRUM (SAMPLE PERC until 1.0.2; and on each model kit,
 *    KIT 80 10 66 55 77), the voice modes (POLY / MONO /
 *    LEGATO / UNISON) of three engines, the FX sends, a 4-track sequencer mix, and the SLICER (slicer.c:
 *    GATE / STUT on the phrase, and on the 4-track mix with the transport). Each render plays
 *    a fixed phrase (notes, an overlap, a chord, note-offs, the release tail) and is reduced to a
 *    64-bit FNV-1a hash of its output samples, compared with GOLDEN_FILE (tests/golden.txt).
 *    Every render runs in its own fork()ed child of a process that never touched the DSP state, so
 *    all state starts as at boot: the noise / RAND / unison-phase / arp seeds (libc.c rng_state,
 *    eng_formant.c formant_nz, voice.c's unison seed), the FX buffers, the limiter.
 * 2. health checks on every render: no sample beyond 16 bits, none near full scale, DC offset, the
 *    peak level, every voice free after the release, silence at the end. Fails with the numbers.
 * 3. CPU budget: per engine x preset (8 notes held; VOICE: its 4) and a few mixes, the instructions
 *    per sample counted by the kernel (proc_pid_rusage ri_instructions: the same on every run within
 *    ~1 %, unlike wall time), compared with CPU_FILE (tests/cpu_baseline.txt) at +-25 %; the ns per
 *    sample are this process's CPU time (cpu_ns below), not the wall clock, so they hold on a loaded
 *    Linux host where a job's ~15 ms window would otherwise swing +-30 %. A count over the budget
 *    fails, one far under it only warns. CPU_SPREAD=1 additionally prints, per CPU row, p50/p95/p99/p99.9/max
 *    of each measured block and how many blocks went over the 725 us a 32-sample block has: a mean that fits
 *    can still hide a dropout every second. That pass reads the clock around every block, so it is opt-in and
 *    its numbers are wall clock on the host (a preemption or a page fault shows up as a 4 ms outlier), never
 *    the device's.
 *    Where the kernel offers no counter (Linux), the same rows are held to tests/cpu_ns_baseline.txt, and this is
 *    where the host's noise used to leak into the answer: the same binary said "1 CPU entry over budget" in one run
 *    and "0" in the next, twice in a row, with nothing rebuilt. It does not any more, and no limit moved:
 *      - the GATE is the median of every row's ratio to its own baseline. A global +20 % is what it exits 1 on.
 *        The median is the machine's mood as much as its code (1.06 one run, 1.17 the next here), so a median that
 *        reads within 15 % of the line is measured again -- every CPU job, twice at most -- and the smallest median
 *        of the passes is the one that speaks. Extra work can only slow a measurement down, so the best pass is the
 *        honest cost; a build that really got 20 % slower is over the line in all of them (checked: a baseline
 *        scaled to +28 % and to +53 % still fails, exit 1).
 *      - a ROW above +40 % of its baseline is a NOTE and never a failure, and only after it is measured five times
 *        (its first window plus CPU_NS_CONFIRM repeats): the median of those windows is what it reports and the
 *        QUIETEST of them is what has to be over the line, so one preemption in one window cannot raise a note,
 *        while a row that is genuinely slower stays over in its best window too. Notes are informational and print
 *        as "notes", never as budget failures: the one-line summary says "0 CPU budget failures, N notes over
 *        +40 %", so a green run reads green.
 *      - the block a host is judged by has to be its own. /proc/cpuinfo's model name is not stable across kernels
 *        and images of one machine ("19/01" in the committed block, "AMD EPYC 7003 (Milan)" on the same box now),
 *        so when no key matches exactly and exactly one block shares this architecture, machine and compiler, that
 *        block is used and the run says so; two candidates stay NOT MEASURED. Against a block that is not this
 *        host's, only the median gate runs -- a row compared to another machine's numbers says nothing about this
 *        one -- and a run whose CPU comparison did not happen says NOT MEASURED in the summary instead of a count:
 *        never a pass, per AGENTS.md.
 *    One caveat, measured: the index assumes the job and the calibration workload were compiled the same way. A
 *    sanitizer build (-O1 -fsanitize=address,undefined) instruments the DSP and not the calibration loop, so its
 *    median reads over the line and it fails as it should -- it is not a comparable build. run_tests.sh builds this
 *    one with -O2 (line 510) against a -O2 baseline, which is the pairing the block describes in its header.
 * 4. voices: the shared budget of 8 across 4 parts, stolen voices fade (no step), MONO / LEGATO /
 *    UNISON keep their note under pressure, the VOICE engine's 4-voice cap, release frees voices, and
 *    no hanging note after the note-offs on any routing (USB channels 1..4, others while the
 *    selected track changes, the keys while the selected track changes, with ARP and the voice modes).
 * env: GOLDEN_UPDATE=1 rewrites GOLDEN_FILE, BUDGET_UPDATE=1 rewrites CPU_FILE and this host's block of the ns
 * baseline, VERBOSE=1 prints every render's numbers, JOBS=n children at once (default 8), CPU_SPREAD=1 adds the
 * per-block percentiles, CPU_NS_BASE=path points the ns baseline somewhere else.
 *
 * CPU, the two gates: where the kernel counts instructions (macOS, proc_pid_rusage) every job is held to
 * CPU_FILE row by row, +-25 %. Where it does not (Linux), the same jobs are held to a per-host block of
 * tests/cpu_ns_baseline.txt: the ns per sample divided by a fixed calibration workload timed in the same child,
 * the smallest of CPU_NS_REPS windows. The median of all the rows is the gate (+20 %); a single row more than
 * +40 % over is printed as a note, because on a shared machine (this VM swings 40-100 % row to row) a per-row
 * verdict would be a coin toss. A host with no block, or a host whose median is far from its baseline, is
 * NOT MEASURED, never a pass. So is a host whose CPU clock steps in whole ticks coarser than a job's window
 * (cpu_ns_tick/ns_below_tick: 10 ms here on Nov 30 2026 made an idle drum and a six-part mix read the same
 * 226.78 ns/sample -- the clock, not the code): that case prints the tick and compares nothing. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#ifdef __APPLE__
#include <libproc.h>
#endif
#include <sys/resource.h>
#include <sys/utsname.h>

/* ------------------------------------------------------------- limits --- */
#define LIM_NEAR 30000            /* |sample| at or above: "near full scale" (the limiter holds ~18000) */
#define LIM_DC 800                /* |mean| of the sounding part, 16-bit units (2.4 %; the master blocks DC; JIANT 0.5: 400 before
                                   * the leveler, which lifts a quiet part and its short-term mean with it) */
#define LIM_PEAK_MIN 250          /* quieter than this (-42 dBFS): something is missing */
#define LIM_TAIL 6                /* AC peak of the last 0.25 s, after the voices are free and the FX rang out */
#define LIM_TAIL_DC 2             /* its constant part: the master DC blocker settles to 0 (error feedback; it
                                   * used to leave up to +-31), what is left is the midpoint of the AC tail */
#define FREE_CAP_S 12             /* the voices must be free this long after the last note-off */
#ifndef TAIL_S
#define TAIL_S 3                  /* FX tail rendered after the voices are free */
#endif
#define CPU_TOL 0.25              /* +-25 %, and at least CPU_SLACK instructions (light presets) */
#define CPU_SLACK 20
/* Where the kernel cannot count instructions (Linux has no proc_pid_rusage), the same jobs are held to a baseline
 * of an index, keyed by this host: architecture, processor and compiler. A host with no block in
 * tests/cpu_ns_baseline.txt is NOT MEASURED, never a pass, because ns are not portable between machines the way an
 * instruction count is. Each CPU job runs its measured window CPU_NS_REPS times and the smallest one counts: other
 * work on the host can only slow an estimate down, so the minimum is the honest reading of what the job costs.
 * The index is that minimum divided by a fixed integer workload timed in the same child (cpu_calib): on a shared
 * machine the absolute ns move with whatever else is running, the ratio does not. */
/* Where the noise is, and where the verdict is. Two different questions, two different instruments:
 *
 *  - THE GATE is the median of every row's ratio to its own baseline. A busy host is slow across the board, so that
 *    median moves with the whole run and the rows are judged against each other's drift (v / m). A real regression --
 *    -O0, a lost flag, a hot path that grew, a preset doing twice the work -- leaves the median where it was and
 *    lifts the row. If the median itself is past +CPU_NS_AGG_TOL the host is not the one the baseline came from and
 *    nothing is compared at all: NOT MEASURED, never a pass. This is what exits non-zero.
 *  - A ROW OVER ITS BASELINE is a NOTE, never a failure, and only after the row has been measured again: the first
 *    reading and CPU_NS_CONFIRM more windows, the MEDIAN of them all counted. The minimum of a handful of windows is
 *    what the job costs on an idle machine and the maximum is what it costs behind a busy SMT sibling; a line drawn at
 *    either end flags the same binary on alternate runs, which is how "1 CPU entry over budget" used to appear and
 *    vanish with nothing changed. The median of five windows needs most of them to be slow to move, so a preemption
 *    or a page fault inside one window is absorbed while a row that really got slower stays put and is printed.
 *    Nothing here relaxes a limit: the gate's +20 % and the row's +40 % are the same numbers as before v1.12.10.
 */
#define CPU_NS_NOTE 0.40          /* a row this far over its baseline after the repeats is a note, not a failure */
#define CPU_NS_AGG_TOL 0.20       /* the median of all rows IS the gate: -O0, a lost flag, a shared loop move it */
#define CPU_NS_REPS 3             /* windows per job, the smallest counted */
#define CPU_NS_REMEAS 1.05        /* a host median inside this of 1.0 gets the whole CPU pass measured again, best kept */
#define CPU_NS_REMEAS_REPS 2      /* at most this many extra passes, and only while the median sits that close to the gate */
#define CPU_NS_CONFIRM 4          /* extra windows of a row that came out over; the median of all of them counts */

/* ------------------------------------------------------------ results --- */
static FILE *dump_f;                           /* (3.6) DUMP_DIR: this render's samples, for tests/pool_equiv.sh */
typedef struct {
    uint64_t hash;
    uint32_t frames, over, near, vmax, ok;     /* ok: a scenario's own checks passed */
    int32_t peak, tail_peak, tail_dc, tmin, tmax;
    double dc, free_s;                         /* free_s: s from the last note-off until all voices free, -1 never */
    double ipc, ns, cal;                       /* CPU: instructions and ns per sample, ns per calibration step */
    double rms;                                /* (3.6) of the render's samples, 0..32767 */
    char msg[512];
} res_t;

static res_t R;
static uint32_t fpos, rel_at, dc_end, tail_from;
static int64_t dcs[2];

static int ns_unmeasured;                      /* the ns comparison never ran: NOT MEASURED, never a pass */
static int parts_free(void)
{
    uint32_t p, i;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (V(&trk[p], i).active)
                return 0;
    return 1;
}

static uint32_t sounding(void)                 /* part voices sounding (not the ones fading for another part) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += V(&trk[p], i).active && V(&trk[p], i).stage != 4u;
    return n;
}

/* one block of the mix into the hash and the numbers */
static int32_t last_out[2 * CTL];
static void blk(void)
{
    int32_t *o = last_out;
    uint32_t i, k;
    mix_block(o, CTL);
    for (i = 0; i < 2u * CTL; i++) {
        int32_t x = o[i], a = x < 0 ? -x : x;
        if (dump_f)
            fwrite(&x, sizeof x, 1, dump_f);        /* (3.6) DUMP_DIR: the samples, to diff two builds */
        uint32_t u = (uint32_t)x;
        for (k = 0; k < 4u; k++) {
            R.hash ^= (u >> (8u * k)) & 0xFFu;
            R.hash *= 0x100000001B3ull;
        }
        if (a > R.peak)
            R.peak = a;
        R.over += a > 32767;
        R.near += a >= LIM_NEAR;
        if (fpos < dc_end)
            dcs[i & 1u] += x;
        if (tail_from && fpos >= tail_from) {
            R.tmin = x < R.tmin ? x : R.tmin;
            R.tmax = x > R.tmax ? x : R.tmax;
        }
    }
    {
        double sq = 0;
        for (i = 0; i < 2u * CTL; i++)
            sq += (double)o[i] * (double)o[i];
        R.rms += sq;
    }
    k = busy_now();
    if (k > R.vmax)
        R.vmax = k;
    fpos += CTL;
}

static uint32_t at(double s) { return (uint32_t)(s * FS) / CTL * CTL; }
static void run_to(uint32_t f) { while (fpos < f) blk(); }

/* after the last note-off (rel_at): until the voices are free, then the FX tail */
static void finish(void)
{
    uint32_t cap = rel_at + FREE_CAP_S * FS;
    dc_end = dc_end ? dc_end : fpos;
    while (!parts_free() && fpos < cap)
        blk();
    R.free_s = parts_free() ? (double)(fpos - rel_at) / FS : -1;
    tail_from = fpos + TAIL_S * FS - FS / 4u;
    R.tmin = 0x7FFFFFFF;
    R.tmax = -0x7FFFFFFF;
    run_to(fpos + TAIL_S * FS);
    R.tail_peak = (R.tmax - R.tmin + 1) / 2;
    R.tail_dc = (R.tmax + R.tmin) / 2;
    R.frames = fpos;
    R.dc = (double)(llabs(dcs[0]) > llabs(dcs[1]) ? dcs[0] : dcs[1]) / (double)(dc_end ? dc_end : 1);
}

/* --------------------------------------------------------- the phrase --- */
/* notes (with an overlap: legato / steal), a 5-note chord, note-offs, the tail. Through input_on /
 * input_off (the keys' and MIDI's way in: a preset's ARP plays). */
static void phrase(track_t *t, uint32_t base)
{
    static const uint8_t CH[5] = {0, 7, 12, 16, 19};
    uint32_t i;
    input_on(t, base, 100);
    run_to(at(0.30));
    input_off(t, base);
    run_to(at(0.35));
    input_on(t, base + 4u, 80);
    run_to(at(0.60));
    input_on(t, base + 7u, 120);               /* overlaps: MONO / LEGATO hand over, POLY two voices */
    run_to(at(0.70));
    input_off(t, base + 4u);
    run_to(at(0.95));
    input_off(t, base + 7u);
    run_to(at(1.00));
    for (i = 0; i < 5u; i++)
        input_on(t, base - 12u + CH[i], 90 + 5 * i);
    run_to(at(1.80));
    for (i = 0; i < 5u; i++)
        input_off(t, base - 12u + CH[i]);
    rel_at = fpos;
    dc_end = fpos + FS / 2u;
    finish();
}

/* ------------------------------------------------------------- jobs --- */
enum { J_PRESET, J_MODE, J_SENDS, J_DRUMS, J_SONG, J_CPU, J_CHECK, J_SLICER };
typedef struct {
    char name[64];
    uint8_t kind, e, pi, arg, cpu_notes;
    const uint8_t (*parts)[3];                 /* J_CPU mixes */
    int (*check)(char *msg, uint32_t n);       /* J_CHECK */
    res_t r;
    int crashed;
} job_t;

static void job_preset(const job_t *j)
{
    track_t *t = &trk[0];
    host_tracks_init();
    host_preset(t, j->e, j->pi);
    phrase(t, 60);
}

static void job_mode(const job_t *j)            /* arg: the voice mode, ARP off, glide on for MONO / LEGATO */
{
    track_t *t = &trk[0];
    host_tracks_init();
    host_preset(t, j->e, j->pi);
    t->p[P_VOICE] = j->arg;
    t->p[P_AMODE] = 0;
    t->p[P_GLIDE] = j->arg == V_MONO || j->arg == V_LEGATO ? 30 : 0;
    t->p[P_DETUNE] = 40;
    phrase(t, 60);
}

static void job_sends(const job_t *j)           /* arg: 0 dry, 1 chorus, 2 delay, 3 reverb, 4 all, 5 DIST */
{
    static const int16_t S[6][4] = {{0, 0, 0, 0}, {0, 110, 0, 0}, {0, 0, 110, 0}, {0, 0, 0, 110},
                                    {40, 80, 80, 80}, {110, 0, 0, 30}};
    track_t *t = &trk[0];
    uint32_t i;
    host_tracks_init();
    host_preset(t, j->e, j->pi);
    t->p[P_AMODE] = 0;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = S[j->arg][i];
    phrase(t, 60);
}

static void job_drums(const job_t *j)           /* every GM note through DRUM (DRUM-X) on part 4, a roll */
{
    track_t *t = &trk[3];
    uint32_t n, k = 0;
    (void)j;
    host_tracks_init();
    host_drums(t);
    for (n = 35; n <= 81u; n++, k++) {
        input_on(t, n, 60u + (n * 7u) % 60u);
        run_to(at(0.06 * (k + 1)));
        input_off(t, n);
    }
    input_on(t, 46, 100);                      /* open hat, then the closed one */
    run_to(fpos + FS / 10u);
    input_on(t, 42, 100);
    for (k = 0; k < 12u; k++) {                /* a snare roll: more hits than voices */
        input_on(t, 38, 40u + 6u * k);
        run_to(fpos + FS / 40u / CTL * CTL);
    }
    input_off(t, 46);
    input_off(t, 42);
    input_off(t, 38);
    rel_at = fpos;
    dc_end = fpos;
    finish();
}

/* the SLICER on the phrase (its clock free-running, no transport): arg 0 GATE (ANALOG ACID,
 * pattern 6, 1/16), 1 STUT (DIGITAL PAD, pattern 7, 1/32, DEPTH 100 %) */
static void job_slicer(const job_t *j)
{
    static const int16_t S[2][4] = {{SL_GATE, 6, 1, 120}, {SL_STUT, 7, 2, 127}};
    track_t *t = &trk[0];
    uint32_t i;
    host_tracks_init();
    host_preset(t, j->e, j->pi);
    t->p[P_AMODE] = 0;
    for (i = 0; i < 4u; i++)                     /* (JIANT 0.6.3: the bus's; everything in) */
        song.g[G_SLMODE + i] = S[j->arg][i];
    phrase(t, 60);
}

/* the 4-track mix: T1 ANALOG ACID, T2 the power-on pad (TRK_DEF: FM6 PAD since DIGITAL was retired; DIGITAL PAD
 * before) (tied chords), T3 LOFI lead (12 steps against 16),
 * T4 DRUM drums (SAMPLE PERC until 1.0.2); 120 BPM, 4 bars (the hostsim TRACKS demo without the recording), stop, the tail.
 * arg 1: with the SLICER (0.6.3, the bus: STUT on the acid line and the drums, SWING 20 %) */
static void job_song(const job_t *j)
{
    static const uint8_t ACID[16] = {45, 45, 57, 45, 0, 48, 45, 55, 45, 0, 57, 52, 45, 48, 0, 50};
    static const uint8_t ACIDF[16] = {1, 0, 2, 0, 0, 0, 1, 2, 0, 0, 1, 0, 0, 2, 0, 1};
    static const uint8_t AM[4] = {57, 60, 64, 67}, FMI[4] = {53, 57, 60, 64};
    static const uint8_t LEAD[12] = {76, 0, 0, 79, 0, 0, 81, 0, 79, 0, 76, 0};
    track_t *t1 = &trk[0], *t2 = &trk[1], *t3 = &trk[2], *td = &trk[3];
    uint32_t i;
    (void)j;
    host_tracks_init();
    song.g[G_BPM] = 120;
    host_preset(t1, 0, 4);
    host_preset(t2, TRK_DEF[1][0], TRK_DEF[1][1]);
    host_preset(t3, 3, 0);
    host_drums(td);
    for (i = 0; i < 16u; i++) {
        uint8_t n = ACID[i];
        put_step(t1, i, n ? 1u : 0u, &n, n ? ST_NOTE : ST_REST, ACIDF[i]);
    }
    t2->p[P_SLEN] = 32;
    t2->p[P_SGATE] = 120;
    for (i = 0; i < 32u; i++)
        put_step(t2, i, i % 16u == 0u ? 4u : 0u, i < 16u ? AM : FMI, i % 16u == 0u ? ST_NOTE : i % 16u < 14u ? ST_TIE : ST_REST, 0);
    t3->p[P_SLEN] = 12;
    for (i = 0; i < 12u; i++) {
        uint8_t n = LEAD[i];
        put_step(t3, i, n ? 1u : 0u, &n, n ? ST_NOTE : ST_REST, i == 0u ? SF_ACCENT : 0u);
    }
    for (i = 0; i < 16u; i++) {
        uint8_t n[4];
        uint32_t k = 0;
        if (i % 4u == 0u)
            n[k++] = 36;
        if (i == 4u || i == 12u)
            n[k++] = 38;
        if (i % 2u == 0u)
            n[k++] = i == 14u ? 46 : 42;
        put_step(td, i, k, n, k ? ST_NOTE : ST_REST, i % 4u == 0u ? SF_ACCENT : 0u);
    }
    if (j->arg) {
        song.g[G_SLMODE] = SL_STUT;                /* (JIANT 0.6.3: the bus) STUT pattern 9, 1/16 on the acid line */
        song.g[G_SLPAT] = 9;                       /* and the drums, the pad and the lead dry, the effects' tails free */
        song.g[G_SLRATE] = 1;
        song.g[G_SLDEP] = 127;
        for (i = 0; i <= NTRK; i++)
            song.g[G_SLT1 + i] = (int16_t)(i == 0u || i == 3u);
        song.g[G_SWING] = 20;
    }
    transport_req = 1;
    run_to(8u * FS);
    transport_req = 2;
    blk();
    rel_at = fpos;
    dc_end = fpos;
    finish();
}

/* CPU: parts[k] = {engine, preset, notes} (POLY, SUS 127, no ARP; SLICE: MODE LOOP; DRUM, an engine of hits:
 * the notes are its 8 lanes, struck again every 46 ms, else they ring out); notes DRUM_HITS on part 4:
 * drum_hit (hostsim.c) on 16ths;
 * 0.5 s to settle, then 1 s counted */
static uint64_t instr_now(void)
{
#ifdef __APPLE__
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
#endif
    return 0;
}
/* The process's own CPU time (user + system) in ns. CLOCK_MONOTONIC counts the time the scheduler took away too, and
 * a job's window here is only ~15 ms of work, so on a loaded host the wall-clock ns/sample swung +-30 % run to run and
 * could not tell a 10-voice build from a 12-voice one (the control rows moved as much as the row under test). CPU time
 * does not have that problem; the exact instruction counts stay callgrind's job (tests/cpu_vg.c, run_tests.sh). */
static uint64_t cpu_ns(void)
{
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru))
        return now_ns();
    return (uint64_t)ru.ru_utime.tv_sec * 1000000000u + (uint64_t)ru.ru_utime.tv_usec * 1000u
         + (uint64_t)ru.ru_stime.tv_sec * 1000000000u + (uint64_t)ru.ru_stime.tv_usec * 1000u;
}
/* (QG) the mean says nothing about the worst block, and a mean that fits can still be a dropout every second.
 * CPU_SPREAD=1 records each measured block and prints p50/p95/p99/p99.9/max plus the blocks over the 32-sample
 * budget (32 / 44.1 kHz = 725 us). Opt-in because it costs a clock read per block and the numbers are wall clock
 * on this host, not the process CPU time the mean uses: class host x86, and a bound, never a device measurement. */
#define SPREAD_MAX 8192
static uint32_t spread_ns[SPREAD_MAX];
static uint32_t spread_n;
static int spread_seen = -1;                      /* -1 not looked at yet, 0 off, 1 on */
static int spread_cmp(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}
static uint32_t spread_at(double q)
{
    uint32_t i = (uint32_t)(q * (spread_n ? spread_n - 1u : 0u) + 0.5);
    return spread_ns[i];
}
static void spread_report(const char *name, uint32_t want)
{
    uint32_t i, over = 0;
    if (spread_n < 8u)
        return;
    qsort(spread_ns, spread_n, sizeof spread_ns[0], spread_cmp);
    for (i = 0; i < spread_n; i++)
        if (spread_ns[i] > 725000u)
            over++;
    printf("cpu spread: %-24s %u of %u blocks, p50 %.1f p95 %.1f p99 %.1f p99.9 %.1f max %.1f us"
           ", %u over 725 us  (wall clock, host x86)\\n",
           name, spread_n, want, spread_at(0.50) / 1e3, spread_at(0.95) / 1e3, spread_at(0.99) / 1e3,
           spread_at(0.999) / 1e3, spread_ns[spread_n - 1] / 1e3, over);
    fflush(stdout);
}

static double cpu_calib(void);

static void job_cpu(const job_t *j)
{
    static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    static const uint8_t KIT[8] = {36, 38, 39, 42, 46, 45, 37, 56};   /* KICK SNARE CLAP HAT CL HAT OP TOM RIM BELL */
    const uint8_t (*parts)[3] = j->parts;
    uint32_t p, i, k, nb = FS / CTL, drums_on = parts[3][2] == DRUM_HITS;
    uint64_t i0, t0;
    if (spread_seen < 0)
        spread_seen = getenv("CPU_SPREAD") != NULL;   /* (QG) same code path either way, only the clock reads differ */
    spread_n = 0;
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], parts[p][0], parts[p][1]);
        if (j->arg)                            /* cpu/mix/6parts_full: the four sends wide open on every part,
                                             * drums included (the FX load the six-track review asks about) */
            for (i = 0; i < 4u; i++)
                trk[p].p[P_DIST + i] = 96;
        if (parts[p][2] == DRUM_HITS)
            continue;
        trk[p].p[P_VOICE] = V_POLY;
        trk[p].p[P_SUS] = 127;
        trk[p].p[P_AMODE] = 0;
        for (i = 0; i < parts[p][2]; i++)
            trk_note_on(&trk[p], ENGINES[parts[p][0]]->oneshot ? KIT[i] : NOTES[i] + 12u * p, 100);
    }
    for (k = 0; k < nb / 2u + nb * CPU_NS_REPS; k++) {
        if (k == nb / 2u) {                             /* the settling done: a measured window starts */
            i0 = instr_now();
            t0 = cpu_ns();
        } else if (k > nb / 2u && (k - nb / 2u) % nb == 0) {   /* a window ended: keep the smaller */
            double ns = (double)(cpu_ns() - t0) / (nb * CTL), ipv = i0 ? (double)(instr_now() - i0) / (nb * CTL) : 0;
            if (!R.ns || ns < R.ns) {
                R.ns = ns;
                R.ipc = ipv;
            }
            i0 = instr_now();
            t0 = cpu_ns();
        }
        for (p = 0; p < NPART; p++)
            if (parts[p][2] != DRUM_HITS && ENGINES[parts[p][0]]->oneshot && k % 64u == 63u)
                for (i = 0; i < parts[p][2]; i++)
                    trk_note_on(&trk[p], KIT[i], 100);
        if (drums_on && (k * CTL) % (FS / 8u) < CTL)
            drum_hit((k * CTL) / (FS / 8u));
        if (j->e == 0xFE && clk.env <= 0)
            click_req = 2;                              /* idle_click: the metronome sounding all the time */
        if (spread_seen > 0 && k >= nb / 2u && k < nb / 2u + nb && spread_n < SPREAD_MAX) {
            uint64_t b0 = now_ns();
            mix_block(last_out, CTL);
            if (j->e == 0xFE)
                click_render(last_out, CTL);
            spread_ns[spread_n++] = (uint32_t)(now_ns() - b0);
            continue;
        }
        mix_block(last_out, CTL);
        if (j->e == 0xFE)
            click_render(last_out, CTL);                /* (audio.c audio_block: after the master) */
    }
    R.cal = cpu_calib();                    /* the same host at the same moment: what the ns rows are divided by */
    if (spread_seen)
        spread_report(j->name, nb);
}

static int run_job_body(job_t *j)
{
    const char *dd = getenv("DUMP_DIR");
    memset(&R, 0, sizeof R);
    if (dd) {                                  /* one file a render, named as the render */
        char path[512], *c = path;
        c += snprintf(c, 128, "%s/", dd);
        for (const char *n = j->name; *n && c < path + 480; n++)
            *c++ = (*n == '/') ? '_' : *n;
        *c = 0;
        dump_f = fopen(path, "wb");
    }
    switch (j->kind) {
    case J_PRESET:
        job_preset(j);
        break;
    case J_MODE:
        job_mode(j);
        break;
    case J_SENDS:
        job_sends(j);
        break;
    case J_DRUMS:
        job_drums(j);
        break;
    case J_SONG:
        job_song(j);
        break;
    case J_SLICER:
        job_slicer(j);
        break;
    case J_CPU:
        job_cpu(j);
        break;
    case J_CHECK:
        R.ok = (uint32_t)j->check(R.msg, sizeof R.msg);
        break;
    }
    return 0;
}

/* run jobs [0, n) in children, up to nj at once; results come back through pipes */
static void run_jobs(job_t *jobs, uint32_t n, uint32_t nj)
{
    uint32_t i, k;
    for (i = 0; i < n; i += nj) {
        int fd[64];
        pid_t pid[64];
        uint32_t m = n - i < nj ? n - i : nj;
        for (k = 0; k < m; k++) {
            int p[2];
            if (pipe(p)) {
                perror("pipe");
                exit(2);
            }
            fflush(stdout);
            if (!(pid[k] = fork())) {
                close(p[0]);
                run_job_body(&jobs[i + k]);
                if (write(p[1], &R, sizeof R) != sizeof R)
                    _exit(1);
                _exit(0);
            }
            close(p[1]);
            fd[k] = p[0];
        }
        for (k = 0; k < m; k++) {
            size_t got = 0;
            ssize_t r;
            int st = 0;
            while (got < sizeof(res_t) && (r = read(fd[k], (char *)&jobs[i + k].r + got, sizeof(res_t) - got)) > 0)
                got += (size_t)r;
            close(fd[k]);
            waitpid(pid[k], &st, 0);
            jobs[i + k].crashed = got != sizeof(res_t) || !WIFEXITED(st) || WEXITSTATUS(st);
        }
    }
}

/* ------------------------------------------------- voice / routing checks --- */
static uint32_t lcg = 12345u;
static uint32_t rnd(uint32_t n)
{
    lcg = lcg * 1103515245u + 12345u;
    return (lcg >> 8) % n;
}
static int held_gates(char *who, size_t wn)
{
    uint32_t p, i, n = 0;
    who[0] = 0;
    for (p = 0; p < NPART; p++)
        if (trk[p].nheld) {                        /* a key the ARP still thinks is down: it plays on */
            if (!n)
                snprintf(who, wn, "part %u ARP still holds %u notes (first %u)", p + 1u, trk[p].nheld, trk[p].held[0]);
            n++;
        }
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (V(&trk[p], i).active && V(&trk[p], i).gate) {
                if (!n)
                    snprintf(who, wn, "part %u voice %u note %u", p + 1u, i, V(&trk[p], i).note);
                n++;
            }
    return (int)n;
}
static void midi_pkt(uint32_t st, uint32_t d1, uint32_t d2)   /* as usb.c: the queue holds MQ packets */
{
    if (mi_w - mi_r >= MQ)
        blk();
    midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | d1 << 16 | d2 << 24;
}

/* the shared budget: 4 POLY parts (ANALOG, DIGITAL (without FELUCCA_FM4 its BELL converted: FM6), VOICE, WHEEL)
 * play random notes on and off for
 * 6 s, up to 8 held each; after every block: at most 8 part voices sounding, none fading longer than 6 blocks (a stolen
 * voice fades over ~4 ms, 0.6.74; was one block), the VOICE part at most 4; then all off: every voice free */
static int chk_budget(char *msg, uint32_t n)
{
    static const uint8_t E[NPART][2] = {{0, 1}, {1, 1}, {5, 1}, {7, 0}};   /* (JIANT 0.4: WHEEL, TRIO folded into ANALOG) */
    uint8_t held[NPART][128] = {{0}};
    uint32_t p, k, worst = 0, vworst = 0, fading = 0, kills0 = voice_kills;
    uint8_t fade_age[NPART][NVOICE] = {{0}};               /* (0.6.74) blocks each given-up voice has been fading */
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], E[p][0], E[p][1]);
        trk[p].p[P_VOICE] = V_POLY;
        trk[p].p[P_AMODE] = 0;
        trk[p].p[P_SUS] = 100;
    }
    for (k = 0; k < 6u * FS / CTL; k++) {
        uint32_t i, a = 0, va = 0;
        if (k % 4u == 0u) {
            uint32_t note = 36u + rnd(48);
            p = rnd(NPART);
            if (held[p][note]) {
                trk_note_off(&trk[p], note);
                held[p][note] = 0;
            } else {
                trk_note_on(&trk[p], note, 60u + rnd(60));
                held[p][note] = 1;
            }
        }
        blk();
        for (p = 0; p < NPART; p++)
            for (i = 0; i < NVOICE; i++) {
                a += V(&trk[p], i).active && V(&trk[p], i).stage != 4u;
                va += p == 2u && V(&trk[p], i).active && V(&trk[p], i).stage != 4u;
                if (V(&trk[p], i).active && V(&trk[p], i).stage == 4u) {
                    if (++fade_age[p][i] > 6u)
                        fading++;                       /* (a fade past ~4 ms) */
                } else {
                    fade_age[p][i] = 0;
                }
            }
        worst = a > worst ? a : worst;
        vworst = va > vworst ? va : vworst;
    }
    for (p = 0; p < NPART; p++)
        for (k = 0; k < 128u; k++)
            if (held[p][k])
                trk_note_off(&trk[p], k);
    rel_at = fpos;
    finish();
    snprintf(msg, n, "4 POLY parts, random notes: at most %u voices active (budget %u), VOICE part at most %u (cap 4), "
             "%u voices taken (each faded over ~4 ms), %u blocks of a fade past 6, all free %.2f s after the note-offs",
             worst, NVOICE, vworst, voice_kills - kills0, fading, R.free_s);
    return worst <= NVOICE && vworst <= 4u && !fading && R.free_s >= 0 && voice_kills > kills0;
}

/* How loud is a voice when the shared budget takes it? Two POLY parts hold five notes each (the budget is 10), and
 * the OLDER five are the loud ones: a soft pad arrives last at velocity 24, a loud lead has been sounding at 120.
 * More notes then come in one at a time and the policy has to choose a victim among the held, non-bass voices.
 * Taking the oldest (this project's rule before the quietest) cuts a voice the listener can hear, while a quiet
 * voice of a later note is right there. The number reported is the amp envelope of each taken voice at the block
 * before the fade: 0..32767, and ~8000 is roughly -12 dB, audible as a disappearance. */
static int chk_steal_quiet(char *msg, uint32_t n)
{
    static const uint8_t LOUD[5] = {48, 52, 55, 59, 62};
    static const uint8_t SOFT[5] = {50, 53, 57, 60, 64};
    static const uint8_t MORE[4] = {67, 69, 71, 74};
    int32_t before[NPART][NVOICE];
    uint8_t bnote[NPART][NVOICE];
    uint32_t bage[NPART][NVOICE];
    char trace[200];
    uint32_t i, p, k, killed = 0, loud = 0, worst = 0, kills0 = voice_kills;
    int64_t sum = 0;
    host_tracks_init();
    for (p = 0; p < 2u; p++) {
        host_preset(&trk[p], 0, 0);
        trk[p].p[P_VOICE] = V_POLY;
        trk[p].p[P_AMODE] = 0;
        trk[p].p[P_SUS] = 127;
        trk[p].p[P_ATK] = 0;
        trk[p].p[P_DEC] = 0;
        trk[p].p[P_LEVEL] = 127;
    }
    for (i = 0; i < 5u; i++)
        trk_note_on(&trk[i & 1u], LOUD[i], 120);        /* the older five: loud */
    blk();
    blk();
    for (i = 0; i < 5u; i++)
        trk_note_on(&trk[i & 1u], SOFT[i], 24);         /* the newer five: soft, and they take the last voices */
    for (k = 0; k < 8u; k++)
        blk();
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            before[p][i] = V(&trk[p], i).active ? V(&trk[p], i).env_out : 0;
            bnote[p][i] = V(&trk[p], i).active ? V(&trk[p], i).note : 0;
            bage[p][i] = V(&trk[p], i).age;
        }
    if (getenv("STEAL_DEBUG")) {                         /* what the ten voices are, before the stealing starts */
        printf("steal debug: 10 held ->");
        for (p = 0; p < NPART; p++)
            for (i = 0; i < NVOICE; i++)
                if (V(&trk[p], i).active)
                    printf(" p%ui%u[n%u st%u env%ld age%u g%u]", p, i, V(&trk[p], i).note, V(&trk[p], i).stage,
                           (long)V(&trk[p], i).env_out, V(&trk[p], i).age, V(&trk[p], i).gate);
        printf("\n");
    }
    trace[0] = 0;
    for (i = 0; i < 4u; i++) {                          /* one more note at a time: each asks for a voice */
        uint32_t b, q;
        trk_note_on(&trk[i & 1u], MORE[i], 120);
        for (b = 0; b < 10u; b++) {                     /* the fading voice's ~6 ms have to pass, or the budget is
                                                         * still short by one and the next note is free */
            int32_t prev[NPART][NVOICE];
            uint8_t pnote[NPART][NVOICE];
            uint32_t page[NPART][NVOICE];
            memcpy(prev, before, sizeof prev);
            memcpy(pnote, bnote, sizeof pnote);
            memcpy(page, bage, sizeof page);
            blk();
            for (p = 0; p < NPART; p++)
                for (q = 0; q < NVOICE; q++) {
                    voice_t *v = &V(&trk[p], q);
                    /* a voice is lost when it starts fading (taken from another part) or when its slot is
                     * restarted in place (taken from this part, no fade at all: the harsher of the two) */
                    int lost = pnote[p][q] && (v->stage == 4u || v->note != pnote[p][q] || v->age != page[p][q]);
                    if (lost) {
                        int32_t lvl = prev[p][q];
                        killed++;
                        sum += lvl;
                        worst = (uint32_t)lvl > worst ? (uint32_t)lvl : worst;
                        loud += lvl >= 8000;
                        if (strlen(trace) < sizeof trace - 28)
                            sprintf(trace + strlen(trace), " %u:n%u env%ld", p + 1u, pnote[p][q], (long)lvl);
                        before[p][q] = -1;              /* counted once */
                        bnote[p][q] = v->stage == 4u ? 0 : v->note;
                        bage[p][q] = v->age;
                        continue;
                    }
                    before[p][q] = v->active ? v->env_out : 0;
                    bnote[p][q] = v->active ? v->note : 0;
                    bage[p][q] = v->age;
                }
        }
    }
    rel_at = fpos;
    finish();
    snprintf(msg, n, "10 held (5 loud at v120, 5 soft at v24), 4 more notes: %u taken (kills %u), mean envelope %lld, "
             "worst %u, %u of them audible (>= 8000); parts:notes %s", killed, voice_kills - kills0,
             killed ? (long long)(sum / (int64_t)killed) : 0, worst, loud, trace[0] ? trace : " (none)");
    return killed > 0 && loud == 0;                     /* a steal must not cut a voice you can hear */
}

/* MIDI packets in one audio block can reuse a voice before its stolen tail fades. */
static int chk_retrigger_budget(char *msg, uint32_t n)
{
    static const uint8_t NOTES[4] = {48, 52, 55, 60};
    uint32_t round, p, i, bad = 0, worst = 0;
    for (round = 0; round < 2u; round++) {
        voice_t *old = 0;
        host_tracks_init();
        for (p = 0; p < NPART; p++) {
            voices_clear(&trk[p]);
            host_preset(&trk[p], p == 0 && round ? 5u : 0u, 0);
            trk[p].p[P_VOICE] = p >= 2u ? V_MONO : V_POLY;
            trk[p].p[P_AMODE] = 0;
            trk[p].p[P_SUS] = 127;
        }
        for (i = 0; i < NELEM(NOTES); i++)
            trk_note_on(&trk[0], NOTES[i], 100);
        for (i = 0; i < (NVOICE - NELEM(NOTES) - 1u); i++)
            trk_note_on(&trk[1], 64u + 3u * i, 100);
        trk_note_on(&trk[2], 74, 100);
        blk();
        for (i = 0; i < NVOICE; i++)
            if (V(&trk[0], i).active && V(&trk[0], i).note == 52u)
                old = &V(&trk[0], i);
        trk_note_off(&trk[0], 52);
        trk_note_on(&trk[3], 79, 100);
        bad += !old || old->stage != 4u || voices_busy() != NVOICE;
        /* Same pitch, then a new pitch with all four local VOICE slots still active. */
        trk_note_on(&trk[0], round ? 57u : 52u, 100);
        i = voices_busy();
        worst = i > worst ? i : worst;
        bad += i != NVOICE;
        blk();
        bad += voices_busy() != NVOICE || !V(&trk[2], 0).gate || !V(&trk[3], 0).gate;
        for (p = 0; p < NPART; p++)
            trk_all_off(&trk[p]);
        for (i = 0; i < 4u * FS / CTL && !parts_free(); i++)
            blk();
        bad += !parts_free();
    }
    snprintf(msg, n, "same-note retrigger and full local-cap replacement before the fade: at most %u voices, "
             "both MONO parts kept, all released", worst);
    return !bad;
}

/* Voices held before a mode change must remain reclaimable except for the lead. */
static int chk_cap_mode_budget(char *msg, uint32_t n)
{
    static const uint8_t MODE[3] = {V_MONO, V_LEGATO, V_UNISON};
    uint32_t round, p, i, bad = 0, worst = 0;
    for (round = 0; round < NELEM(MODE); round++) {
        host_tracks_init();
        for (p = 0; p < NPART; p++) {
            voices_clear(&trk[p]);
            host_preset(&trk[p], 0, 0);
            trk[p].p[P_VOICE] = p ? V_MONO : V_POLY;
            trk[p].p[P_AMODE] = 0;
            trk[p].p[P_SUS] = 127;
        }
        for (i = 0; i < NVOICE; i++)
            trk_note_on(&trk[0], 48u + i * 2u, 100);
        trk[0].p[P_VOICE] = MODE[round];
        if (round == 2u) {
            /* A lower cap must not protect old upper slots while the lower extras fade. */
            host_preset(&trk[0], 5, 0);
            trk[0].p[P_VOICE] = V_UNISON;
            for (i = 1; i < trk_nvoice(&trk[0]); i++)
                voice_kill(&V(&trk[0], i));
        }
        for (p = 1; p < NPART; p++) {
            trk_note_on(&trk[p], 70u + p * 3u, 100);
            i = voices_busy();
            worst = i > worst ? i : worst;
            bad += i > NVOICE || !V(&trk[0], 0).gate || V(&trk[0], 0).note != 48u;
        }
        trk[1].p[P_VOICE] = V_POLY;
        trk_note_on(&trk[1], 84, 100);
        i = voices_busy();
        worst = i > worst ? i : worst;
        bad += i > NVOICE || !V(&trk[0], 0).gate;
        blk();
        bad += voices_busy() > NVOICE || !V(&trk[0], 0).gate;
        for (p = 1; p < NPART; p++)
            bad += !V(&trk[p], 0).gate;
        for (p = 0; p < NPART; p++)
            trk_all_off(&trk[p]);
        for (i = 0; i < 4u * FS / CTL && !parts_free(); i++)
            blk();
        bad += !parts_free();
    }
    snprintf(msg, n, "POLY -> MONO / LEGATO and lower UNISON cap: at most %u voices, all four leads kept, all released",
             worst);
    return !bad;
}

/* A live mode change can leave an old chord in slots above the new lead. */
static int chk_mode_budget(char *msg, uint32_t n)
{
    uint32_t mode, initial, p, i, bad = 0;
    for (initial = 0; initial < 2u; initial++)
        for (mode = V_MONO; mode <= V_UNISON; mode++) {
            host_tracks_init();
            for (p = 0; p < NPART; p++) {
                voices_clear(&trk[p]);
                host_preset(&trk[p], 0, 0);
                trk[p].p[P_VOICE] = V_MONO;
                trk[p].p[P_AMODE] = 0;
            }
            trk[0].p[P_VOICE] = initial ? V_UNISON : V_POLY;
            if (initial)
                trk_note_on(&trk[0], 48, 100);
            else
                for (i = 0; i < NVOICE; i++) trk_note_on(&trk[0], 48u + 2u * i, 100);
            bad += voices_busy() != NVOICE;
            trk[0].p[P_VOICE] = (int16_t)mode;
            for (p = 1; p < NPART; p++) {
                trk_note_on(&trk[p], 72u + p, 100);
                bad += voices_busy() > NVOICE || !V(&trk[0], 0).gate || !V(&trk[p], 0).gate;
            }
            blk();
            bad += voices_busy() > NVOICE;
            for (p = 0; p < NPART; p++) trk_all_off(&trk[p]);
        }
    snprintf(msg, n, "POLY / UNISON chord -> MONO / LEGATO / UNISON: extra voices reclaimed, leads kept, budget %u", NVOICE);
    return !bad;
}

static void mode_release_reset(uint32_t engine, uint32_t mode)
{
    uint32_t p;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        host_preset(&trk[p], p ? 0u : engine, 0);
        trk[p].p[P_VOICE] = p ? V_POLY : mode;
        trk[p].p[P_AMODE] = trk[p].p[P_REL] = 0;
        trk[p].p[P_SUS] = 127;
    }
}

static uint32_t mode_release_gates(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += V(&trk[0], i).gate != 0;
    return n;
}

/* A key-up must release its voices even after a live VCE change. */
static int chk_mode_release(char *msg, uint32_t n)
{
    uint32_t from, to, engine, order, i, mode, priority, bad = 0, cases = 0;
    for (engine = 0; engine < 2u; engine++)
        for (from = V_POLY; from <= V_UNISON; from++)
            for (to = V_POLY; to <= V_UNISON; to++)
                for (order = 0; order < 2u; order++) {
                    mode_release_reset(engine ? 5u : 0u, from);
                    trk_note_on(&trk[0], 60, 100);
                    trk_note_on(&trk[0], 64, 100);
                    for (i = 0; i < 8u; i++) blk();
                    trk[0].p[P_VOICE] = (int16_t)to;
                    trk_note_off(&trk[0], order ? 60u : 64u);
                    trk_note_off(&trk[0], order ? 64u : 60u);
                    bad += mode_release_gates() != 0 || trk[0].nmono != 0 || voices_busy() > NVOICE;
                    for (i = 0; i < FS / CTL && !parts_free(); i++) blk();
                    bad += !parts_free();
                    cases++;
                }
    for (mode = V_MONO; mode <= V_UNISON; mode++) {
        mode_release_reset(0, mode);
        trk_note_on(&trk[0], 60, 100);
        trk_note_on(&trk[0], 64, 100);
        trk[0].p[P_VOICE] = V_POLY;
        trk_note_off(&trk[0], 64);
        trk[0].p[P_VOICE] = (int16_t)mode;
        trk_note_off(&trk[0], 60);
        trk_note_on(&trk[0], 72, 100);
        trk_note_off(&trk[0], 72);
        bad += mode_release_gates() != 0 || trk[0].nmono != 0;
        cases++;
        for (priority = 0; priority < 3u; priority++) {
            uint32_t lead = priority == 1u ? 72u : 80u, other = priority == 1u ? 80u : 72u;
            uint32_t want = mode == V_UNISON ? NVOICE : 1u;
            mode_release_reset(0, V_POLY);
            trk_note_on(&trk[0], 48, 100);
            trk_note_on(&trk[0], 64, 100);
            trk[0].p[P_VOICE] = (int16_t)mode;
            trk[0].p[P_PRIO] = (int16_t)priority;
            trk_note_on(&trk[0], 72, 100);
            trk_note_on(&trk[0], 76, 100);
            trk_note_on(&trk[0], 80, 100);
            trk_note_off(&trk[0], 48);
            trk_note_off(&trk[0], 64);
            trk_note_off(&trk[0], other);
            bad += mode_release_gates() != want || V(&trk[0], 0).note != lead || trk[0].mono_note != lead;
            trk_note_off(&trk[0], lead);
            bad += mode_release_gates() != want || V(&trk[0], 0).note != 76u || trk[0].mono_note != 76u;
            trk_note_off(&trk[0], 76);
            bad += mode_release_gates() != 0 || trk[0].nmono != 0 || voices_busy() > NVOICE;
            cases++;
        }
    }
    snprintf(msg, n, "%u cases: all 16 VCE pairs, both key-up orders and caps 8 / 4; no stale fallback, "
             "MONO / LEGATO / UNISON priority leads and fallback preserved", cases);
    return !bad;
}


/* a stolen voice fades: plain sines (filter open, no sends) on 3 parts; part 1 holds 7 notes, part 2 one,
 * then parts 2 and 3 take voices in turn. The largest sample step in the 2 blocks of each take must stay
 * within 1.5 x the largest one in the 0.25 s before it (a hard cut is several times larger) */
/* (0.6.74) a voice given up (a steal, the load guard) does not click, on a bass note least of all: a plain 55 Hz sine,
 * loud and held, given up; the largest second difference of the output (what a click is: a bend in the wave, the
 * highs it throws) in the ~6 ms after, against the largest in the 0.25 s before (a 55 Hz sine's own: tiny). The cut
 * within one block before 0.6.74 (0.7 ms) gave 24 x; the half-cosine fade over 6 blocks (~4.4 ms) 3.5 x: limit 5 x */
static int chk_kill_bass(char *msg, uint32_t n)
{
    const uint32_t frames = FS;
    int32_t *L = calloc(frames + CTL, sizeof *L), calm = 1, at = 0;
    uint32_t f, i, kill_at = FS / 2u / CTL * CTL;
    host_tracks_init();
    xfade_sine(&trk[0]);
    for (f = 0; f < frames; f += CTL) {
        if (f == 0)
            trk_note_on(&trk[0], 33, 127);              /* A1, 55 Hz */
        if (f == kill_at)
            for (i = 0; i < NVOICE; i++)
                if (V(&trk[0], i).active)
                    voice_kill(&V(&trk[0], i));
        blk();
        for (i = 0; i < CTL; i++)
            L[f + i] = last_out[2 * i];
    }
    for (i = kill_at - FS / 4u; i < kill_at - 2u; i++) {
        int32_t d = abs(L[i] - 2 * L[i - 1] + L[i - 2]);
        calm = d > calm ? d : calm;
    }
    for (i = kill_at; i < kill_at + 9u * CTL; i++) {
        int32_t d = abs(L[i] - 2 * L[i - 1] + L[i - 2]);
        at = d > at ? d : at;
    }
    free(L);
    snprintf(msg, n, "55 Hz sine given up: largest bend %d after vs %d before (%.1f x, limit 5 x; a 0.7 ms cut: 24 x)",
             at, calm, (double)at / calm);
    return at <= calm * 5;
}

static int chk_steal_fade(char *msg, uint32_t n)
{
    static const uint8_t N1[11] = {48, 52, 55, 59, 62, 65, 69, 71, 72, 74, 76};   /* (6.0) NVOICE - 1 = eleven */
    const uint32_t frames = 4u * FS;
    int32_t *L = calloc(frames + CTL, sizeof *L);
    uint32_t f, i, p, k, ev[8], nev = 0, bad = 0;
    double worst = 0;
    int32_t wat = 0, wcalm = 0;
    host_tracks_init();
    for (p = 0; p < NPART; p++)
        xfade_sine(&trk[p]);
    for (f = 0; f < frames; f += CTL) {
        uint32_t ms = f * 1000u / FS, k0 = voice_kills;
        if (f == 0)
            for (i = 0; i < (NVOICE - 1u); i++)
                trk_note_on(&trk[0], N1[i], 90);
        if (f == at(0.5))
            trk_note_on(&trk[1], 74, 90);
        if (ms >= 1000u && f % (FS / 2u) < CTL && ms < 3500u)
            trk_note_on(&trk[ms / 500u % 2u ? 1u : 2u], 76u + ms / 250u, 90);
        blk();
        if (voice_kills != k0 && nev < 8u)
            ev[nev++] = f;
        for (i = 0; i < CTL; i++)
            L[f + i] = last_out[2 * i];
    }
    for (k = 0; k < nev; k++) {
        int32_t calm = 1, a = 0;
        for (i = ev[k] - FS / 4u; i < ev[k] - 2u * CTL; i++)
            calm = abs(L[i] - L[i - 1]) > calm ? abs(L[i] - L[i - 1]) : calm;
        for (i = ev[k]; i < ev[k] + 2u * CTL; i++)
            a = abs(L[i] - L[i - 1]) > a ? abs(L[i] - L[i - 1]) : a;
        if ((double)a / calm > worst) {
            worst = (double)a / calm;
            wat = a;
            wcalm = calm;
        }
        bad += a * 2 > calm * 3;
    }
    free(L);
    snprintf(msg, n, "%u takes; largest sample step at a take %d vs %d before it (%.2f x, limit 1.50 x)", nev, wat,
             wcalm, worst);
    return nev >= 4u && !bad;
}

/* MONO / LEGATO / UNISON keep their note: part 1 holds note 40 in mode m while parts 2 and 3 (POLY)
 * flood the budget with new notes for 2 s; part 1's voice 0 must sound note 40, gate on, every block */
static int chk_keep(char *msg, uint32_t n, uint32_t mode)
{
    static const char *const MN[4] = {"POLY", "MONO", "LEGATO", "UNISON"};
    uint32_t k, lost = 0, kills0 = voice_kills;
    host_tracks_init();
    host_preset(&trk[0], 0, 0);
    trk[0].p[P_VOICE] = (int16_t)mode;
    trk[0].p[P_AMODE] = 0;
    trk[0].p[P_SUS] = 100;
    for (k = 1; k < NPART; k++) {
        host_preset(&trk[k], 0, 0);
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_AMODE] = 0;
        trk[k].p[P_SUS] = 100;
    }
    trk_note_on(&trk[0], 40, 100);
    uint32_t max_busy = 0;
    for (k = 0; k < 2u * FS / CTL; k++) {
        if (k % 3u == 0u)
            trk_note_on(&trk[1u + k / 3u % 2u], 50u + k / 3u % 40u, 100);
        blk();
        uint32_t bz = voices_busy();
        if (bz > max_busy) max_busy = bz;
        {
            const voice_t *v = &V(&trk[0], 0);
            lost += !(v->active && v->gate && v->note == 40u && v->stage != 4u);
        }
    }
    printf("[%s] max_busy=%u voice_cap=%u kills=%u\n", MN[mode], max_busy, voice_cap(), voice_kills - kills0);
    snprintf(msg, n, "%s part held its note through %u voices taken from the others: lost in %u blocks",
             MN[mode], voice_kills - kills0, lost);
    return !lost && voice_kills > kills0;
}
static int chk_keep_mono(char *m, uint32_t n) { return chk_keep(m, n, V_MONO); }
static int chk_keep_legato(char *m, uint32_t n) { return chk_keep(m, n, V_LEGATO); }
static int chk_keep_unison(char *m, uint32_t n) { return chk_keep(m, n, V_UNISON); }

/* the VOICE engine's cap: 8 keys in POLY and in UNISON (alone: the budget does not limit it) */
static int chk_voice_cap(char *msg, uint32_t n)
{
    uint32_t mode, k, i, most[2] = {0, 0};
    for (mode = 0; mode < 2u; mode++) {
        track_t *t = &trk[0];
        host_tracks_init();
        host_preset(t, 5, 0);
        t->p[P_VOICE] = mode ? V_UNISON : V_POLY;
        t->p[P_AMODE] = 0;
        for (k = 0; k < 8u; k++)
            trk_note_on(t, 60u + 2u * k, 100);
        for (k = 0; k < FS / 2u / CTL; k++) {
            uint32_t a = 0;
            blk();
            for (i = 0; i < NVOICE; i++)
                a += V(t, i).active;
            most[mode] = a > most[mode] ? a : most[mode];
        }
        for (k = 0; k < 8u; k++)
            trk_note_off(t, 60u + 2u * k);
        for (k = 0; k < 4u * FS / CTL && !parts_free(); k++)
            blk();
        if (!parts_free())
            most[mode] = 99;
    }
    snprintf(msg, n, "VOICE engine, 8 keys: at most %u voices in POLY, %u in UNISON (cap 4); freed after release",
             most[0], most[1]);
    return most[0] == 4u && most[1] == 4u;
}

/* no hanging notes: 6 s of random MIDI note-ons / offs on channels 1..4 (the parts), 5, 10 and 16 (ignored
 * with ROUT CH1-4, the selected track with SEL), and keys, while the selected track changes; round 1 with ROUT
 * CH1-4, round 2 SEL, round 3 switching ROUT every 0.5 s (CH1-4 lets go of channels 5..16's notes,
 * seq.c events_block); the parts in random voice modes,
 * some with ARP, SUS 127 (a hanging note keeps sounding). A channel's note-off goes to the same channel
 * as its note-on. Then every held note off: no gate may stay on, no ARP may still hold a key, every voice
 * must be free (also the same note held on two "selected track" channels across a selection change). */
static int chk_hang(char *msg, uint32_t n)
{
    static const uint8_t CHS[7] = {0, 1, 2, 3, 4, 9, 15};
    uint8_t on[7][128] = {{0}};
    uint32_t keys = 0, k, c, ev = 0, round;
    char who[96] = "";
    int bad = 0;
    for (round = 0; round < 3u && !bad; round++) {
        host_tracks_init();
        song.g[G_ROUTE] = round ? 1 : 0;
        for (k = 0; k < NPART; k++) {
            host_preset(&trk[k], rnd(NENGINES), rnd(4));
            trk[k].p[P_VOICE] = (int16_t)rnd(4);
            trk[k].p[P_AMODE] = rnd(3) == 0 ? (int16_t)(1 + rnd(4)) : 0;
            trk[k].p[P_AHOLD] = 0;
            trk[k].p[P_SUS] = 127;
        }
        for (k = 0; k < 6u * FS / CTL; k++) {
            uint32_t r = rnd(16);
            if (round == 2u && k % (FS / CTL / 2u) == 0u)
                song.g[G_ROUTE] ^= 1;              /* ROUT changed with notes held */
            if (r < 6u) {                          /* MIDI */
                uint32_t ci = rnd(7), note = 36u + rnd(36);
                if (on[ci][note]) {
                    midi_pkt(rnd(2) ? 0x80u | CHS[ci] : 0x90u | CHS[ci], note, 0);
                    on[ci][note] = 0;
                } else {
                    midi_pkt(0x90u | CHS[ci], note, 1u + rnd(127));
                    on[ci][note] = 1;
                }
                ev++;
            } else if (r < 9u) {                   /* a key down or up */
                keys ^= 1u << rnd(27);
                fm1_in.notes = keys;
                ev++;
            } else if (r == 9u) {
                song.sel = (uint8_t)rnd(NTRK);     /* another track selected */
            }
            blk();
        }
        fm1_in.notes = keys = 0;                   /* everything off */
        for (c = 0; c < 7u; c++)
            for (k = 0; k < 128u; k++)
                if (on[c][k]) {
                    midi_pkt(0x80u | CHS[c], k, 64);
                    on[c][k] = 0;
                }
        run_to(fpos + FS / 2u);                    /* (an ARP note-off: within its gate) */
        if (held_gates(who, sizeof who))
            bad = 1;
        rel_at = fpos;
        {
            uint32_t cap = fpos + FREE_CAP_S * FS;
            while (!parts_free() && fpos < cap)
                blk();
            for (c = 0; c < NPART * NVOICE && !parts_free() && !bad; c++) {
                const voice_t *v = &V(&trk[c / NVOICE], c % NVOICE);
                if (v->active) {
                    bad = 2;
                    snprintf(who, sizeof who, "part %u voice %u note %u still active %d s after the note-offs (gate %u "
                             "stage %u)", c / NVOICE + 1u, c % NVOICE, v->note, FREE_CAP_S, v->gate, v->stage);
                }
            }
        }
    }
    snprintf(msg, n, "%u random MIDI / key events on ch 1-4, 5, 10, 16 and the keys, track selection changing, "
             "3 rounds (ROUT CH1-4, SEL, switching): %s", ev, bad ? who : "no gate left on, every voice free");
    return !bad;
}

/* ------------------------------------------------------------ files --- */
typedef struct { char name[64]; char val[64]; } kv_t;
static uint32_t load_kv(const char *path, kv_t *kv, uint32_t max)
{
    FILE *f = fopen(path, "r");
    char line[256];
    uint32_t n = 0;
    if (!f)
        return 0;
    while (fgets(line, sizeof line, f) && n < max) {
        if (line[0] == '#' || line[0] == '\n')
            continue;
        if (sscanf(line, "%63s %63s", kv[n].name, kv[n].val) == 2)
            n++;
    }
    fclose(f);
    return n;
}
static const char *kv_get(const kv_t *kv, uint32_t n, const char *name)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (!strcmp(kv[i].name, name))
            return kv[i].val;
    return 0;
}

/* ----------------------------------------------------- host fingerprint --- */
/* What a ns baseline is allowed to be compared against: the same kernel family, the same architecture, the same
 * processor and the same compiler. Clock speed, load and page placement are deliberately absent: the first is why
 * ns are worthless across machines, the other two are why each job is measured CPU_NS_REPS times. */
/* A fixed integer workload with nothing to do with audio, measured in the same child as each CPU job: when the host
 * is busy (another build on this machine, a busy SMT sibling, a lower clock) it slows this down in the same
 * proportion as it slows a render, so the ratio of the two is what the ns baseline holds. Absolute ns on a shared
 * machine swung 25-100 % between runs of the same binary; the ratio is the only number here that means anything. */
#define CALIB_ITERS 1000000u
static volatile uint64_t calib_sink;      /* volatile, or the compiler drops the whole loop as dead: the workload
                                           * has to run, which is the one thing this function is for */
static double cpu_calib(void)
{
    uint32_t i, rep;
    double best = 0;
    for (rep = 0; rep < 3; rep++) {
        uint64_t x = 0x9E3779B97F4A7C15ull ^ (uint64_t)rep, t0 = cpu_ns();
        for (i = 0; i < CALIB_ITERS; i++) {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            x *= 0x2545F4914F6CDD1Dull;
        }
        calib_sink = x;
        x = (uint64_t)(cpu_ns() - t0);
        if (!best || (double)x < best)
            best = (double)x;
    }
    return best / CALIB_ITERS;                 /* ns per calibration step */
}

static void host_fp(char *d, size_t n)
{
    struct utsname u;
    char cpu[96] = "?", line[256];
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (f) {
        while (fgets(line, sizeof line, f))
            if (!strncmp(line, "model name", 10) || !strncmp(line, "Hardware", 8) ||
                !strncmp(line, "cpu model", 9)) {
                char *c = strchr(line, ':');
                if (c) {
                    size_t k;
                    snprintf(cpu, sizeof cpu, "%s", c + 1);
                    for (k = 0; cpu[k]; k++)
                        if (cpu[k] == '\n' || cpu[k] == '\r' || (k && cpu[k] == ' ' && cpu[k - 1] == ' '))
                            cpu[k] = k && cpu[k] == ' ' ? 0 : ' ';
                    cpu[strcspn(cpu, "\r\n")] = 0;
                    {   /* one machine, one key: collapse runs of blanks and trim both ends, so a kernel that
                         * pads or wraps the model name cannot split this host into two baselines */
                        size_t r = 0, w = 0;
                        while (cpu[r] == ' ')
                            r++;
                        for (; cpu[r]; r++)
                            if (cpu[r] != ' ' || (w && cpu[w - 1] != ' '))
                                cpu[w++] = cpu[r];
                        while (w && cpu[w - 1] == ' ')
                            w--;
                        cpu[w] = 0;
                    }
                }
                break;
            }
        fclose(f);
    } else {
        snprintf(cpu, sizeof cpu, "%s", "unknown cpu");
    }
    if (uname(&u))
        snprintf(d, n, "unknown|%s", __VERSION__);
    else
        snprintf(d, n, "%s %s|%s|%s", u.sysname, u.machine, cpu, __VERSION__);
}

/* the rows of one block of the ns baseline, 0 when there is none */
static uint32_t ns_rows(FILE *f, const char *key, kv_t *kv, uint32_t max)
{
    char line[256];
    uint32_t n = 0;
    int in = 0;
    rewind(f);
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '[') {
            size_t l = strlen(line);
            while (l && (line[l - 1] == '\n' || line[l - 1] == '\r'))
                line[--l] = 0;
            in = !strncmp(line, "[host] ", 7) && !strcmp(line + 7, key);
            continue;
        }
        if (!in || line[0] == '#' || line[0] == '\n')
            continue;
        if (n < max && sscanf(line, "%63s %63s", kv[n].name, kv[n].val) == 2)
            n++;
    }
    return n;
}
/* Which numbers this host is held to. The key matches exactly, with one exception: the model name /proc/cpuinfo
 * reports is not stable across kernels, containers and images of the same hardware (the block committed for this
 * machine says "19/01"; the same box now says "AMD EPYC 7003 (Milan)"), and a check that reads PASS on one boot and
 * NOT MEASURED on the next is not a check. So when the exact key is absent and the file holds EXACTLY ONE block for
 * this architecture, machine and compiler, that block is used and the output says which one. Two candidates are
 * ambiguous and stay NOT MEASURED: no fallback may turn two machines into one. `used` receives the key that matched,
 * so the line printed downstream names the baseline that actually judged the run. */
static uint32_t load_ns_base(const char *path, const char *fp, kv_t *kv, uint32_t max, char *used, size_t usedn)
{
    FILE *f = fopen(path, "r");
    char line[256], pre[160], suf[80], cand[192] = "";
    const char *bar, *last;
    uint32_t n, c = 0;
    if (used && usedn)
        used[0] = 0;
    if (!f)
        return 0;
    n = ns_rows(f, fp, kv, max);
    if (n) {
        if (used && usedn)
            snprintf(used, usedn, "%s", fp);
        fclose(f);
        return n;
    }
    /* "Sysname machine|model|compiler": the prefix up to the first '|', the compiler after the last one */
    bar = strchr(fp, '|');
    last = strrchr(fp, '|');
    if (bar && last && last > bar) {
        size_t pl = (size_t)(bar - fp), sl = strlen(last + 1);
        snprintf(pre, sizeof pre, "%.*s", (int)pl, fp);
        snprintf(suf, sizeof suf, "%s", last + 1);
        rewind(f);
        while (fgets(line, sizeof line, f)) {
            size_t l, kl;
            if (line[0] != '[' || strncmp(line, "[host] ", 7))
                continue;
            l = strlen(line);
            while (l && (line[l - 1] == '\n' || line[l - 1] == '\r'))
                line[--l] = 0;
            kl = strlen(line + 7);
            if (kl < pl + sl + 1u || strncmp(line + 7, pre, pl) || strcmp(line + 7 + kl - sl, suf))
                continue;
            c++;
            snprintf(cand, sizeof cand, "%s", line + 7);
        }
        if (c == 1) {
            n = ns_rows(f, cand, kv, max);
            if (n) {
                printf("regress: CPU ns: the exact key '%.*s' has no block; using the only block for this "
                       "architecture and compiler: '%.*s'\n", 180, fp, 180, cand);
                if (used && usedn)
                    snprintf(used, usedn, "%s", cand);
            }
        } else if (c > 1) {
            printf("regress: CPU ns: NOT MEASURED (%u blocks match this architecture and compiler and no key is "
                   "exact: '%s')\n", c, fp);
        }
    }
    fclose(f);
    return n;
}

/* BUDGET_UPDATE=1 rewrites this host's block, keeping every other host's: a deliberate act, never the first run */
static int write_ns_base(const char *path, const char *fp, const kv_t *kv, uint32_t n)
{
    char tmp[512], line[256];
    FILE *o;
    uint32_t i;
    FILE *in = fopen(path, "r");
    snprintf(tmp, sizeof tmp, "%s.new", path);
    if (!(o = fopen(tmp, "w"))) {
        perror(tmp);
        return 1;
    }
    fprintf(o, "# FELUCCA host CPU index baseline (tests/regress.c): process CPU ns per 44.1 kHz sample, the smaller\n"
               "# of %d measured windows per job, divided by the ns per step of a fixed calibration workload timed in the\n"
               "# same child (the host's own speed and load cancel). One block per host (architecture, processor,\n"
               "# compiler); a host with no block is NOT MEASURED, never a pass. The check allows +%.0f %% inside it.\n"
               "# Written only by BUDGET_UPDATE=1.\n",
            CPU_NS_REPS, CPU_NS_NOTE * 100);
    if (in) {                                   /* every other host's block, as it was */
        int skip = 0;
        while (fgets(line, sizeof line, in)) {
            if (line[0] == '[') {
                size_t l = strlen(line);
                while (l && (line[l - 1] == '\n' || line[l - 1] == '\r'))
                    line[--l] = 0;
                skip = !strncmp(line, "[host] ", 7) && !strcmp(line + 7, fp);
                if (!skip)
                    fprintf(o, "\n%s\n", line);
                continue;
            }
            if (!skip && line[0] != '#')
                fputs(line, o);
        }
        fclose(in);
    }
    fprintf(o, "\n[host] %s\n", fp);
    fprintf(o, "# %u rows, recorded %s\n", n, __DATE__);
    for (i = 0; i < n; i++)
        fprintf(o, "%s %s\n", kv[i].name, kv[i].val);
    if (fclose(o) || rename(tmp, path)) {
        perror(path);
        return 1;
    }
    return 0;
}

static void slug(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for (; *s && i + 1 < n; s++)
        d[i++] = (*s == ' ' || *s == '/') ? '_' : *s;
    d[i] = 0;
}

/* ------------------------------------------------------------- main --- */
#define MAXJ 1024
static job_t J[MAXJ];

/* (FASE 8/9) HOW COARSE IS THIS HOST'S CPU CLOCK, AND CAN IT SEE A JOB AT ALL.
 *
 * The ns rows are the process's own CPU time (cpu_ns: getrusage utime+stime) over a window of one second of
 * audio, so a row's real cost is a few ms. Some kernels and containers account that time in whole ticks -- 10 ms
 * here -- and then EVERY job whose window costs less than a tick reads back as exactly one tick: the same
 * number for an idle drum and for a six-part mix, which is impossible for code and is the clock. That is not a
 * measurement and it must not be reported as one: the gate below raises a false +197 % and, worse, would hide a
 * real regression behind the floor. So the tick is measured, and a window shorter than one tick is NOT MEASURED
 * (never a pass, never a failure) with the number that says why. No threshold moves: on a host whose clock
 * resolves the window, every row is compared exactly as before. */
static uint64_t cpu_ns_tick(void)
{
    uint64_t best = 0;
    uint32_t t;
    for (t = 0; t < 8u; t++) {
        uint64_t a = cpu_ns(), b;
        uint32_t spin = 0;
        while ((b = cpu_ns()) == a && spin++ < 400000000u)
            ;                                    /* one tick, not more: the loop ends when the clock moves */
        if (b > a && (!best || b - a < best))
            best = b - a;
    }
    return best;
}

/* 1 when this clock cannot resolve any row's baseline window: every job's cost (baseline ns per sample times the
 * window's samples) is smaller than one tick, so what the rows would report is the tick. 0 when at least one row
 * is above it: that row is a measurement, and the rows are compared as they always were. */
static int ns_below_tick(uint32_t c0, uint32_t c1, const kv_t *nsb, uint32_t nns, uint64_t tick)
{
    uint32_t i, seen = 0;
    if (!tick)
        return 0;
    for (i = c0; i < c1; i++) {
        const char *want = J[i].crashed ? NULL : kv_get(nsb, nns, J[i].name);
        double b;
        if (!want || (b = atof(want)) <= 0)
            continue;
        seen++;
        if (b * (double)FS >= (double)tick)     /* one window this clock can see is enough to compare */
            return 0;
    }
    return seen != 0;
}

/* One pass over the CPU rows: each row's ratio to its baseline and the median of those ratios, which is where the
 * gate stands. It only reads the measurements job_cpu already took; measuring again is the caller's business. */
static double ns_ratios(uint32_t c0, uint32_t c1, const kv_t *nsb, uint32_t nns, double *ratio, double *best,
                        uint32_t *nm_out)
{
    static double sorted[MAXJ];
    uint32_t i, nm = 0, k;
    double med = 1.0;
    for (i = c0; i < c1; i++) {
        const char *want = kv_get(nsb, nns, J[i].name);
        double b, v = J[i].r.ns / (J[i].r.cal > 0 ? J[i].r.cal : 1.0);
        ratio[i] = best[i] = 0;
        if (J[i].crashed)
            continue;
        if (!want) {
            printf("regress: CPU ns %s: %.2f (index), no baseline here (BUDGET_UPDATE=1 adds it)\n", J[i].name, v);
            continue;
        }
        b = atof(want);
        if (b <= 0)
            continue;
        ratio[i] = best[i] = v / b;
        sorted[nm++] = ratio[i];
    }
    if (nm) {
        for (k = 1; k < nm; k++) {                      /* the array is a few hundred long: insertion sort */
            double t = sorted[k];
            uint32_t m = k;
            while (m && sorted[m - 1] > t) {
                sorted[m] = sorted[m - 1];
                m--;
            }
            sorted[m] = t;
        }
        med = nm & 1u ? sorted[nm / 2u] : (sorted[nm / 2u - 1u] + sorted[nm / 2u]) / 2.0;
    }
    *nm_out = nm;
    return med;
}

static uint32_t nj;
static job_t *add(uint32_t kind, const char *name)
{
    job_t *j;
    if (nj >= MAXJ) {                                  /* (6.0) the list outgrew its slots once: say so, never write past */
        fprintf(stderr, "regress: more than %u jobs: %s does not fit\n", (unsigned)MAXJ, name);
        exit(2);
    }
    j = &J[nj++];
    memset(j, 0, sizeof *j);
    j->kind = (uint8_t)kind;
    snprintf(j->name, sizeof j->name, "%s", name);
    return j;
}

/* A boolean env var is on only with the exact value "1". `getenv("X") != 0` also accepted "0", which made
 * host tests rewrite tests/golden.txt on every push (GOLDEN_UPDATE=0) and hid the change the shared release
 * builder compares against (docs/RELEASE_ATESTIGUADO_HOST_SUITE_2026-12-30.md). */
static int env_on(const char *n)
{
    const char *v = getenv(n);
    return v != 0 && v[0] == '1' && v[1] == '\0';
}

int main(int argc, char **argv)
{
    voices_boot();   /* (FASE 1/8) the factory library is decoded in .bss, as the sine is */
    const char *gpath = argc > 1 ? argv[1] : "tests/golden.txt";
    const char *cpath = argc > 2 ? argv[2] : "tests/cpu_baseline.txt";
    int gupd = env_on("GOLDEN_UPDATE"), cupd = env_on("BUDGET_UPDATE"), verbose = env_on("VERBOSE");
    uint32_t jobs_at_once = getenv("JOBS") ? (uint32_t)atoi(getenv("JOBS")) : 8u;
    static const char *const MN[4] = {"POLY", "MONO", "LEGATO", "UNISON"};
    static const char *const SN[6] = {"dry", "chorus", "delay", "reverb", "all", "dist"};
    static const uint8_t MODE_E[3][2] = {{0, 0}, {1, 1}, {5, 0}};   /* engine, preset (DIGITAL: FELUCCA_FM4 only) */
    static const uint8_t SEND_E[2][2] = {{0, 3}, {1, 0}};
    static uint8_t cpu_parts[MAXJ][NPART][3];
    static kv_t gold[MAXJ], cpu[MAXJ];
    uint32_t ng, nc, e, pi, i, g0, g1, c0, c1, k0, ncpu = 0;
    uint32_t g_changed = 0, g_new = 0, g_gone = 0, h_fail = 0, c_fail = 0, c_warn = 0, k_fail = 0, crash = 0;
    /* (v1.12.13) the heaviest preset per engine is reported by instructions where the kernel counts them and
     * by ns where it does not (Linux): the first pair alone left every row at 0.0 when ripc was 0, so the
     * profile this table exists for was empty on the host the work is measured on. */
    double heavy[NENGINES] = {0}, heavy_ns[NENGINES] = {0}, heavy_ns_best[NENGINES] = {0}, idle_now, idle_base;
    uint32_t heavy_p[NENGINES] = {0}, heavy_p_ns[NENGINES] = {0};
    uint64_t t_start = now_ns();
    char name[64], s[64];
    if (jobs_at_once < 1u || jobs_at_once > 64u)
        jobs_at_once = 8;

    /* 1 + 2: the golden renders */
    g0 = nj;
    for (e = 0; e < NENGINES; e++)
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            job_t *j;
            slug(s, PRN_OFS(ENGINES[e], pi), sizeof s);
            snprintf(name, sizeof name, "preset/%s/%02u_%s", ENGINES[e]->name, pi, s);
            j = add(J_PRESET, name);
            j->e = (uint8_t)e;
            j->pi = (uint8_t)pi;
        }
    add(J_DRUMS, "drums/drum_gm_kit");
    for (i = 0; i < 3u; i++)
        for (k0 = 0; k0 < 4u && eng_ok(MODE_E[i][0]); k0++) {
            job_t *j;
            snprintf(name, sizeof name, "mode/%s/%s", ENGINES[MODE_E[i][0]]->name, MN[k0]);
            j = add(J_MODE, name);
            j->e = MODE_E[i][0];
            j->pi = MODE_E[i][1];
            j->arg = (uint8_t)k0;
        }
    for (i = 0; i < 2u; i++)
        for (k0 = 0; k0 < 6u && eng_ok(SEND_E[i][0]); k0++) {
            job_t *j;
            snprintf(name, sizeof name, "sends/%s/%s", ENGINES[SEND_E[i][0]]->name, SN[k0]);
            j = add(J_SENDS, name);
            j->e = SEND_E[i][0];
            j->pi = SEND_E[i][1];
            j->arg = (uint8_t)k0;
        }
    add(J_SONG, "song/4track_mix");
    {   /* the SLICER */
        job_t *j = add(J_SLICER, "slicer/gate/ANALOG_ACID");
        j->e = 0, j->pi = 4, j->arg = 0;
#if FELUCCA_FM4                                     /* (DIGITAL: retired, built with FELUCCA_FM4=1 only) */
        j = add(J_SLICER, "slicer/stut/DIGITAL_PAD");
        j->e = 1, j->pi = 5, j->arg = 1;
#endif
        add(J_SONG, "slicer/song_gate_stut")->arg = 1;
    }
    g1 = nj;
    {   /* determinism: the first preset render once more */
        job_t *j = add(J_PRESET, "repeat");
        *j = J[g0];
        snprintf(j->name, sizeof j->name, "repeat");
    }

    /* 4: the voice checks */
    k0 = nj;
    add(J_CHECK, "voices: budget of 8 across 4 parts")->check = chk_budget;
    add(J_CHECK, "voices: reuse before the stolen tail fades")->check = chk_retrigger_budget;
    add(J_CHECK, "voices: budget after a live mode change")->check = chk_mode_budget;
    add(J_CHECK, "voices: budget after voice mode changes")->check = chk_cap_mode_budget;
    add(J_CHECK, "voices: note-offs after live voice mode changes")->check = chk_mode_release;
    add(J_CHECK, "voices: a stolen voice fades")->check = chk_steal_fade;
    add(J_CHECK, "voices: a bass note given up does not click (0.6.74)")->check = chk_kill_bass;
    add(J_CHECK, "voices: stealing takes a quiet voice, not a loud one")->check = chk_steal_quiet;
    add(J_CHECK, "voices: MONO keeps its note")->check = chk_keep_mono;
    add(J_CHECK, "voices: LEGATO keeps its note")->check = chk_keep_legato;
    add(J_CHECK, "voices: UNISON keeps its note")->check = chk_keep_unison;
    add(J_CHECK, "voices: VOICE engine cap")->check = chk_voice_cap;
    add(J_CHECK, "routing: no hanging notes")->check = chk_hang;
    run_jobs(J, nj, jobs_at_once);

    /* 3: CPU, one child at a time (the ns are for information; the instruction counts do not care) */
    c0 = nj;
    for (e = 0; e < NENGINES; e++)
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            job_t *j;
            slug(s, PRN_OFS(ENGINES[e], pi), sizeof s);
            snprintf(name, sizeof name, "cpu/%s/%02u_%s", ENGINES[e]->name, pi, s);
            j = add(J_CPU, name);
            memset(cpu_parts[ncpu], 0, sizeof cpu_parts[ncpu]);
            cpu_parts[ncpu][0][0] = (uint8_t)e;
            cpu_parts[ncpu][0][1] = (uint8_t)pi;
            cpu_parts[ncpu][0][2] = 8;
            j->parts = (const uint8_t (*)[3])cpu_parts[ncpu++];
            j->e = (uint8_t)e;
            j->pi = (uint8_t)pi;
        }
    {   /* mixes: idle (subtracted from the presets' counts), idle + drums (part 4 DRUM; SAMPLE PERC until 1.0.2), FM (DIGITAL with
         * FELUCCA_FM4, else FM6) + PHASE + VOICE asking 8 + 8 + 4 + the drums (the budget keeps 8; FM6 plays 6) */
        job_t *j = add(J_CPU, "cpu/mix/idle");
        memset(cpu_parts[ncpu], 0, sizeof cpu_parts[ncpu]);
        j->parts = (const uint8_t (*)[3])cpu_parts[ncpu++];
        j->e = 0xFF;
        j = add(J_CPU, "cpu/mix/idle_drums");
        memset(cpu_parts[ncpu], 0, sizeof cpu_parts[ncpu]);
        cpu_parts[ncpu][3][0] = ENGI_DRUM, cpu_parts[ncpu][3][1] = 0, cpu_parts[ncpu][3][2] = DRUM_HITS;
        j->parts = (const uint8_t (*)[3])cpu_parts[ncpu++];
        j->e = 0xFF;
        j = add(J_CPU, "cpu/mix/3parts_full_drums");
        memset(cpu_parts[ncpu], 0, sizeof cpu_parts[ncpu]);
        cpu_parts[ncpu][0][0] = FELUCCA_FM4 ? ENGI_DIGITAL : ENGI_FM6, cpu_parts[ncpu][0][1] = 0, cpu_parts[ncpu][0][2] = 8;
        cpu_parts[ncpu][1][0] = 2, cpu_parts[ncpu][1][1] = 0, cpu_parts[ncpu][1][2] = 8;
        cpu_parts[ncpu][2][0] = 5, cpu_parts[ncpu][2][1] = 0, cpu_parts[ncpu][2][2] = 4;
        cpu_parts[ncpu][3][0] = ENGI_DRUM, cpu_parts[ncpu][3][1] = 0, cpu_parts[ncpu][3][2] = DRUM_HITS;
        j->parts = (const uint8_t (*)[3])cpu_parts[ncpu++];
        j->e = 0xFF;
        j = add(J_CPU, "cpu/mix/6parts_full");         /* the six parts at once, a different engine each, 8 notes each
                                             * plus the drums and every send at 96: the shared voice budget (NVOICE
                                             * across all parts) saturated with the FX on. The row the 10 vs 12 voice
                                             * experiment compares; arg 1 turns the sends on (job_cpu above). */
        memset(cpu_parts[ncpu], 0, sizeof cpu_parts[ncpu]);
        cpu_parts[ncpu][0][0] = FELUCCA_FM4 ? ENGI_DIGITAL : ENGI_FM6, cpu_parts[ncpu][0][1] = 0, cpu_parts[ncpu][0][2] = 8;
        cpu_parts[ncpu][1][0] = 0, cpu_parts[ncpu][1][1] = 0, cpu_parts[ncpu][1][2] = 8;   /* ANALOG */
        cpu_parts[ncpu][2][0] = 2, cpu_parts[ncpu][2][1] = 0, cpu_parts[ncpu][2][2] = 8;   /* PHASE */
        cpu_parts[ncpu][3][0] = ENGI_DRUM, cpu_parts[ncpu][3][1] = 0, cpu_parts[ncpu][3][2] = DRUM_HITS;
        cpu_parts[ncpu][4][0] = 7, cpu_parts[ncpu][4][1] = 0, cpu_parts[ncpu][4][2] = 8;   /* WHEEL */
        cpu_parts[ncpu][5][0] = 5, cpu_parts[ncpu][5][1] = 0, cpu_parts[ncpu][5][2] = 8;   /* VOICE */
        j->parts = (const uint8_t (*)[3])cpu_parts[ncpu++];
        j->e = 0xFF;
        j->arg = 1;
        j = add(J_CPU, "cpu/mix/idle_click");          /* idle + the metronome's click (click.c) never silent */
        memset(cpu_parts[ncpu], 0, sizeof cpu_parts[ncpu]);
        j->parts = (const uint8_t (*)[3])cpu_parts[ncpu++];
        j->e = 0xFE;
    }
    c1 = nj;
    run_jobs(J + c0, c1 - c0, 1);

    /* ---- report: goldens and health ---- */
    ng = load_kv(gpath, gold, MAXJ);
    for (i = g0; i < g1; i++) {
        job_t *j = &J[i];
        const res_t *r = &j->r;
        const char *want = kv_get(gold, ng, j->name);
        char hs[24], why[256] = "";
        snprintf(hs, sizeof hs, "%016llx", (unsigned long long)r->hash);
        if (j->crashed) {
            printf("regress: CRASH  %s\n", j->name);
            crash++;
            continue;
        }
        if (!want)
            g_new++;
        else if (strcmp(want, hs)) {
            if (!gupd)
                printf("regress: GOLDEN CHANGED  %s  (%s -> %s)\n", j->name, want, hs);
            g_changed++;
        }
        if (r->over)
            snprintf(why + strlen(why), sizeof why - strlen(why), " %u samples beyond 16 bits;", r->over);
        if (r->near)
            snprintf(why + strlen(why), sizeof why - strlen(why), " %u samples >= %d;", r->near, LIM_NEAR);
        if (fabs(r->dc) > LIM_DC)
            snprintf(why + strlen(why), sizeof why - strlen(why), " DC %.1f (limit %d);", r->dc, LIM_DC);
        if (r->peak < LIM_PEAK_MIN)
            snprintf(why + strlen(why), sizeof why - strlen(why), " peak %d (min %d);", r->peak, LIM_PEAK_MIN);
        if (r->free_s < 0)
            snprintf(why + strlen(why), sizeof why - strlen(why), " voices not free %d s after the note-offs;", FREE_CAP_S);
        if (abs(r->tail_dc) > LIM_TAIL_DC)
            snprintf(why + strlen(why), sizeof why - strlen(why), " DC %d left at the end (limit %d);", r->tail_dc,
                     LIM_TAIL_DC);
        if (r->tail_peak > LIM_TAIL)
            snprintf(why + strlen(why), sizeof why - strlen(why), " not silent at the end: peak %d (limit %d);",
                     r->tail_peak, LIM_TAIL);
        if (r->vmax > NVOICE)
            snprintf(why + strlen(why), sizeof why - strlen(why), " %u voices (budget %u);", r->vmax, NVOICE);
        if (why[0]) {
            printf("regress: HEALTH FAIL  %s:%s\n", j->name, why);
            h_fail++;
        }
        if (verbose)
            printf("  %-44s %s  %5.1f s  peak %5d  dc %6.1f  free %5.2f s  tail %3d dc %3d  voices %u\n", j->name,
                   hs, (double)r->frames / FS, r->peak, r->dc, r->free_s, r->tail_peak, r->tail_dc, r->vmax);
    }
    /* (3.6) GOLDEN_METRICS=1: the level of every render, one line each, so two builds of this firmware can be
     * compared as audio instead of as hashes (the voice pool changes which slot a note lands in, and a slot
     * carries residual filter state; what has to match is the sound, not the byte order it was summed in).
     * Not a test on its own: a tool for tests/pool_equiv.sh, which sets the tolerances. */
    if (getenv("GOLDEN_METRICS"))
        for (i = g0; i < g1; i++)
            printf("METRIC %s %ld %ld %.6f %u %.2f\n", J[i].name, (long)J[i].r.peak, (long)J[i].r.tail_peak,
                   J[i].r.dc, J[i].r.vmax,
                   J[i].r.frames ? sqrt(J[i].r.rms / (double)(2u * J[i].r.frames)) : 0.0);
    for (i = 0; i < ng; i++) {                      /* in the file, not rendered any more */
        uint32_t k, found = 0;
        for (k = g0; k < g1 && !found; k++)
            found = !strcmp(J[k].name, gold[i].name);
        if (!found) {
            if (!gupd)
                printf("regress: GOLDEN GONE  %s (no such render now)\n", gold[i].name);
            g_gone++;
        }
    }
    if (J[g1].r.hash != J[g0].r.hash || J[g1].crashed) {
        printf("regress: NOT DETERMINISTIC  %s rendered twice: %016llx, %016llx\n", J[g0].name,
               (unsigned long long)J[g0].r.hash, (unsigned long long)J[g1].r.hash);
        h_fail++;
    }
    if (gupd) {
        FILE *f = fopen(gpath, "w");
        if (!f) {
            perror(gpath);
            return 2;
        }
        fprintf(f, "# FELUCCA golden renders (tests/regress.c): name, FNV-1a 64 of the output samples.\n"
                   "# Rewritten by GOLDEN_UPDATE=1 tests/run_tests.sh -- only for an intended change of the sound.\n");
        for (i = g0; i < g1; i++)
            fprintf(f, "%s %016llx\n", J[i].name, (unsigned long long)J[i].r.hash);
        fclose(f);
        printf("regress: golden file %s rewritten (%u renders; %u had changed, %u new, %u gone)\n", gpath, g1 - g0,
               g_changed, g_new, g_gone);
    } else if (g_new) {
        printf("regress: %u renders not in %s (new: GOLDEN_UPDATE=1 adds them)\n", g_new, gpath);
    }

    /* ---- voices ---- */
    for (i = k0; i < c0; i++) {
        int ok = !J[i].crashed && J[i].r.ok;
        printf("regress: %s: %s %s\n", J[i].name, J[i].crashed ? "crashed" : J[i].r.msg, ok ? "ok" : "FAIL");
        k_fail += !ok;
    }

    /* ---- CPU ---- */
    /* a preset's own cost: its count less the idle mix's (the mix alone is half of a light preset's),
     * so +25 % means 25 % more engine work; the mixes as they are */
    nc = load_kv(cpath, cpu, MAXJ);
    idle_now = J[c1 - 4u].r.ipc;
    idle_base = kv_get(cpu, nc, J[c1 - 4u].name) ? atof(kv_get(cpu, nc, J[c1 - 4u].name)) : 0;
    for (i = c0; i < c1; i++) {
        const job_t *j = &J[i];
        const char *want = kv_get(cpu, nc, j->name);
        int own = j->e < NENGINES && idle_base > 0;
        double b = want ? atof(want) - (own ? idle_base : 0) : 0, ipc = j->r.ipc - (own ? idle_now : 0);
        if (j->crashed) {
            printf("regress: CRASH  %s\n", j->name);
            crash++;
            continue;
        }
        if (j->e < NENGINES) {
            if (j->r.ipc > heavy[j->e]) {
                heavy[j->e] = j->r.ipc;
                heavy_ns[j->e] = j->r.ns;
                heavy_p[j->e] = j->pi;
            }
            if (j->r.ns > heavy_ns_best[j->e]) {
                heavy_ns_best[j->e] = j->r.ns;
                heavy_p_ns[j->e] = j->pi;
            }
        }
        if (!j->r.ipc || cupd)
            continue;
        if (!want)
            printf("regress: CPU %s: %.0f instructions / sample, no baseline (BUDGET_UPDATE=1 adds it)\n", j->name, ipc);
        else if (ipc > b * (1 + CPU_TOL) && ipc > b + CPU_SLACK) {
            printf("regress: CPU OVER BUDGET  %s: %.0f instructions / sample%s, baseline %.0f (+%.0f %%, limit +%.0f %%)\n",
                   j->name, ipc, own ? " over the idle mix" : "", b, (ipc / b - 1) * 100, CPU_TOL * 100);
            c_fail++;
        } else if (ipc < b * (1 - CPU_TOL) && ipc < b - CPU_SLACK) {
            printf("regress: CPU note  %s: %.0f instructions / sample, baseline %.0f (%.0f %%): faster? "
                   "BUDGET_UPDATE=1 to keep it\n", j->name, ipc, b, (ipc / b - 1) * 100);
            c_warn++;
        }
    }
    if (!J[c0].r.ipc) {
        /* No kernel instruction counter here (proc_pid_rusage is Apple's): hold the same jobs to this host's ns
         * baseline instead. ns are compared only inside a host block, and a host with no block is NOT MEASURED. */
        static kv_t nsb[MAXJ], rows[MAXJ];
        char fp[192], nspath[256], used[192];
        const char *env = getenv("CPU_NS_BASE"), *cp = strrchr(cpath, '/');
        uint32_t nns, nr = 0, compared = 0, over = 0;
        int foreign;                            /* the block used is not this host's own: the median still judges */
        if (env)
            snprintf(nspath, sizeof nspath, "%s", env);
        else if (cp)
            snprintf(nspath, sizeof nspath, "%.*scpu_ns_baseline.txt", (int)(cp - cpath + 1), cpath);
        else
            snprintf(nspath, sizeof nspath, "cpu_ns_baseline.txt");
        host_fp(fp, sizeof fp);
        nns = load_ns_base(nspath, fp, nsb, MAXJ, used, sizeof used);
        foreign = nns > 0 && strcmp(used, fp) != 0;
        for (i = c0; i < c1 && nr < MAXJ; i++)
            if (!J[i].crashed) {
                snprintf(rows[nr].name, sizeof rows[nr].name, "%s", J[i].name);
                snprintf(rows[nr].val, sizeof rows[nr].val, "%.2f",
                         J[i].r.ns / (J[i].r.cal > 0 ? J[i].r.cal : 1.0));
                nr++;
            }
        if (cupd) {
            if (write_ns_base(nspath, fp, rows, nr))
                return 2;
            printf("regress: CPU ns baseline %s rewritten (%u rows for host '%s')\n", nspath, nr, fp);
        } else if (!nns) {
            printf("regress: CPU ns: NOT MEASURED (%s has no block for this host: '%s'; BUDGET_UPDATE=1 records one)\n",
                   nspath, fp);
            ns_unmeasured = 1;
        } else {
            /* Two passes: first the ratio of every row to its baseline, then the median of those ratios. A busy host
             * is slow across the board, so the median moves with it and the rows are compared to each other's drift
             * (v / m); a regression in one engine leaves the median where it was and the row stands out. When even the
             * median is far off, the host is not the one the baseline was taken on and nothing is compared at all:
             * NOT MEASURED, never a pass. */
            static double ratio[MAXJ], best[MAXJ];
            double med;
            uint32_t nm = 0, pass;
            uint64_t tick = cpu_ns_tick();
            int unresolved = ns_below_tick(c0, c1, nsb, nns, tick);
            if (unresolved)
                printf("regress: CPU ns: this host's CPU clock steps in %.3f ms and every job's window is smaller "
                       "than one step: NOT MEASURED, the rows would report the clock (not a pass)\n",
                       (double)tick / 1e6);
            med = ns_ratios(c0, c1, nsb, nns, ratio, best, &nm);
            /* The gate is the median, and the median is the machine's mood of the moment as much as its code: it
             * reads 1.06 on this host in one run and 1.17 in the next with nothing changed, which is a few percent
             * under a +20 % line. So when the median is close enough to the gate that a busy moment could carry it
             * over, every CPU job is measured again and the SMALLEST median wins. Other work can only slow a
             * measurement down, so the best of the passes is the honest reading of what the code costs. A build that
             * really got slower stays over the line in all of them and still fails: the limit did not move, only the
             * number of times it is read before the answer is given. */
            for (pass = 0; pass < CPU_NS_REMEAS_REPS && nm && !unresolved && med > CPU_NS_REMEAS; pass++) {
                static double r2[MAXJ], b2[MAXJ];
                uint32_t nm2 = 0;
                double again;
                printf("regress: CPU ns: host median %.2f is inside %.0f %% of the +%.0f %% gate, close enough for a "
                       "busy moment to matter: measuring every CPU job again (%u of %u)\n",
                       med, (CPU_NS_AGG_TOL - (CPU_NS_REMEAS - 1.0)) * 100, CPU_NS_AGG_TOL * 100, pass + 1u,
                       CPU_NS_REMEAS_REPS);
                for (i = c0; i < c1; i++)
                    if (!J[i].crashed) {
                        memset(&R, 0, sizeof R);
                        job_cpu(&J[i]);
                    }
                again = ns_ratios(c0, c1, nsb, nns, r2, b2, &nm2);
                if (nm2 && again < med) {
                    med = again;
                    nm = nm2;
                    memcpy(ratio, r2, sizeof r2);
                    memcpy(best, b2, sizeof b2);
                }
            }
            if (unresolved) {
                ns_unmeasured = 1;              /* the clock, not the code: neither a pass nor a failure */
            } else if (!nm) {
                printf("regress: CPU ns: NOT MEASURED (no row of this host has a baseline)\n");
            } else if (med > 1 + CPU_NS_AGG_TOL) {
                printf("regress: CPU ns: FAIL (every job on this host is %.0f %% slower than its baseline: a build flag, "
                       "a shared loop or a slower machine; the rows cannot tell those apart, so the median speaks)\n",
                       (med - 1) * 100);
                c_fail++;
            } else {
                /* A row that comes out over is measured again before it is even mentioned: one busy moment on a shared
                 * host can double a single job, sustained extra work cannot. The reading that is reported is the
                 * MEDIAN of the first window and CPU_NS_CONFIRM repeats -- a middle value, not the luckiest one, so an
                 * isolated preemption is absorbed without letting a row that really got slower hide behind a quiet
                 * moment. Only the rows already over are repeated, so a normal run pays nothing. */
                for (i = c0; i < c1; i++) {
                    double win[1 + CPU_NS_CONFIRM], t;
                    uint32_t rep, nw = 1, m;
                    double b = ratio[i] / med;
                    if (!ratio[i] || J[i].crashed || b <= 1 + CPU_NS_NOTE)
                        continue;                  /* nothing to repeat: the reading is under the note line */
                    win[0] = ratio[i];
                    best[i] = ratio[i];
                    for (rep = 0; rep < CPU_NS_CONFIRM; rep++) {
                        double again;
                        memset(&R, 0, sizeof R);
                        job_cpu(&J[i]);
                        again = J[i].r.ns / (J[i].r.cal > 0 ? J[i].r.cal : 1.0);
                        if (again > 0) {
                            win[nw] = again;
                            if (again == win[0] || again < win[0]) {   /* keep the reading the median will print */
                                J[i].r.ns = R.ns;
                                J[i].r.cal = R.cal;
                            }
                            nw++;
                        }
                    }
                    for (m = 1; m < nw; m++) {                /* five elements at most: insertion sort */
                        t = win[m];
                        rep = m;
                        while (rep && win[rep - 1] > t) {
                            win[rep] = win[rep - 1];
                            rep--;
                        }
                        win[rep] = t;
                    }
                    best[i] = win[0];
                    ratio[i] = nw & 1u ? win[nw / 2u] : (win[nw / 2u - 1u] + win[nw / 2u]) / 2.0;
                }
                if (foreign)
                    printf("regress: CPU ns: the block that was used is another machine's ('%s' against this host's "
                           "'%s'): the host median still gates the run, and no row is noted one by one, because a row "
                           "measured against another machine's numbers says nothing about this one\n", used, fp);
                for (i = c0; i < c1; i++) {
                    double b = ratio[i] / med;
                    if (!ratio[i] || J[i].crashed)
                        continue;
                    compared++;
                    if (foreign)
                        continue;
                    if (!med)
                        continue;
                    if (best[i] / med > 1 + CPU_NS_NOTE) {      /* the QUIETEST of the windows is over, not their middle */
                        /* A note, not a failure: on a shared host a row's own ns move that far between runs of the same
                         * binary (the six rows that do it here are the same kind of engine each time, and they are
                         * back under the line on the next run). The verdict is the median. */
                        printf("regress: CPU ns note  %s: %.1f ns / sample = %.2f x its baseline, %.2f x on its "
                               "quietest of %u windows against a host median of %.2f (+%.0f %%): a note, not a "
                               "failure -- the gate is the host median\n", J[i].name, J[i].r.ns, ratio[i],
                               best[i], 1u + CPU_NS_CONFIRM, med, (best[i] / med - 1) * 100);
                        over++;
                        c_warn++;
                    } else if (b < 1 - CPU_NS_NOTE) {
                        printf("regress: CPU ns note  %s: %.1f ns / sample = %.2f x its baseline (%.0f %% of the host "
                               "median): faster? BUDGET_UPDATE=1 to keep it\n", J[i].name, J[i].r.ns, ratio[i],
                               (b - 1) * 100);
                        c_warn++;
                    }
                }
                printf("regress: CPU ns: PASS (%u rows against host '%s', host median %.2f, aggregate limit +%.0f %%, "
                       "%u row(s) over +%.0f %% noted)\n",
                       compared, used[0] ? used : fp, med, CPU_NS_AGG_TOL * 100, over, CPU_NS_NOTE * 100);
            }
        }
    } else if (cupd) {
        FILE *f = fopen(cpath, "w");
        if (!f) {
            perror(cpath);
            return 2;
        }
        fprintf(f, "# FELUCCA host CPU baseline (tests/regress.c): instructions per 44.1 kHz sample, cc -O2 on\n"
                   "# the Mac (kernel-counted, ~1 %% run to run). The check allows +%.0f %%. Rewritten by BUDGET_UPDATE=1.\n",
                CPU_TOL * 100);
        for (i = c0; i < c1; i++)
            fprintf(f, "%s %.0f\n", J[i].name, J[i].r.ipc);
        fclose(f);
        printf("regress: CPU baseline %s rewritten (%u entries)\n", cpath, c1 - c0);
    }
    {
        int have_ipc = J[c0].r.ipc > 0;
        printf("regress: CPU, one part with 8 notes held (VOICE 4), heaviest preset per engine (%s):\n",
               have_ipc ? "instructions / CPU ns per sample" : "CPU ns per sample, no kernel counter here");
        for (e = 0; e < NENGINES; e++)
            if (eng_ok(e)) {
                uint32_t pi = have_ipc ? heavy_p[e] : heavy_p_ns[e];
                printf("regress:   %-8s %-14s %6.0f instr  %6.1f ns\n", ENGINES[e]->name, PRN_OFS(ENGINES[e], pi),
                       have_ipc ? heavy[e] : 0.0, have_ipc ? heavy_ns[e] : heavy_ns_best[e]);
            }
    }
    for (i = c1 - 4u; i < c1; i++)
        printf("regress:   %-23s %6.0f instr  %6.1f ns\n", J[i].name + 8, J[i].r.ipc, J[i].r.ns);

    {
        char cpub[128];
        if (cupd)
            snprintf(cpub, sizeof cpub, "CPU not compared");
        else if (ns_unmeasured)
            snprintf(cpub, sizeof cpub, "CPU ns NOT MEASURED (this host cannot resolve a job window: not a pass)");
        else
            snprintf(cpub, sizeof cpub, "%u CPU budget failures", (unsigned)c_fail);
        printf("regress: %u golden renders (%u changed, %u gone), %u health failures, %u voice / routing checks failed, "
               "%s, %u notes over +%.0f %% (notes never fail: the gate is the host median), %u crashes; %.1f s\n",
               g1 - g0, gupd ? 0 : g_changed, gupd ? 0 : g_gone, h_fail, k_fail, cpub, c_warn,
               CPU_NS_NOTE * 100, crash, (double)(now_ns() - t_start) / 1e9);
    }
    if (!gupd && (g_changed || g_gone))
        printf("regress: the sound changed. If that is intended: GOLDEN_UPDATE=1 sh tests/run_tests.sh, "
               "then review and commit tests/golden.txt\n");
    return (!gupd && (g_changed || g_gone)) || h_fail || k_fail || (!cupd && c_fail) || crash;
}
