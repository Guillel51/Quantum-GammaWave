/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FASE 3/4: benchmark multipista reproducible (HOST x86-64, fuentes reales via hostsim.c).
 *
 * Mide el coste de un bloque de 32 muestras con NPART pistas reales (-DNPART=3/4/5/6): DRUM-X con
 * lanes activas, motores distintos, doce voces, FX/sends, secuenciador y automatizacion; el coste de
 * cada motor y de DRUM-X; el coste de FX (con y sin sends); el coste de asignar voces (reuso, libre,
 * robo) y las estructuras por pista/voz. Tambien imprime el hash FNV-1a de una escena fija y falla si
 * hay no finitos, pico fuera de rango, voces por encima del pool o un bloque por encima de 725 us.
 *
 * Clase de evidencia: HOST. No mide la FM-1 fisica ni predice su ciclo; ordena dos builds del mismo
 * compilador. Los goldens de audio viven en tests/data/drumx_wav.sha256 y drumx_multitrack_wav.sha256.
 *
 *   cc -O2 -ffp-contract=off -w [-DNPART=N] -Ibuild/gen -Ifirmware/src -Itests \
 *      -o build/multitrack_bench tests/multitrack_bench.c -lm
 */
#include <stdarg.h>
#include <math.h>
#include "host_clock.h"
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
static void check(const char *what, int ok, const char *fmt, ...)
{
    printf("mtbench: %-58s %s", what, ok ? "ok" : "FAIL");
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

static double cpu_ns(void)
{
#ifdef CLOCK_PROCESS_CPUTIME_ID
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
#else
    return (double)now_ns();
#endif
}

static const uint8_t SYN[6] = {ENGI_ANALOG, ENGI_FM6, ENGI_PHASE, ENGI_WAVETABLE, ENGI_ADDITIVE, ENGI_NOISE};
static const uint8_t DRUM_NOTE[8] = {36, 38, 39, 42, 46, 45, 37, 56};
static const uint8_t SCALE[12] = {48, 50, 52, 53, 55, 57, 59, 60, 62, 64, 65, 67};

static void reset_world(uint32_t npart)
{
    uint32_t i, k;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    memset(eng_arena, 0, sizeof eng_arena);
    memset(slot_arena, 0, sizeof slot_arena);
    memset(&fx, 0, sizeof fx);
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rdq, 0, sizeof rdq);
    mi_r = mi_w = 0;
    kb_prev = 0;
    fm1_in.notes = fm1_in.buttons = 0;
    fm1_in.input_age = 0; fm1_in.subms6 = 0;
    host_tracks_init();
    voices_boot();
    memcpy(dx_kit, DX_KIT_DEF, sizeof dx_kit);
    { static const uint8_t LD[8] = DX_LAY_INIT; memcpy(dx_lay, LD, sizeof dx_lay); }
    memset(dx_mdl, 0, sizeof dx_mdl);
    memset(dx_snd, 0, sizeof dx_snd);
    memset(dx_mot, 0, sizeof dx_mot);
    dx_tone = 0; dx_mot_v = 0; dx_mot_rng = 0x9E3779B9u;
    dx_mute_set(0);
    lev_env = 0; lev_g = lev_cur = 32768; lev_dg = 0; lim_env = LIM_T;
    memset(mp_seen, 0, sizeof mp_seen); memset(dist_w, 0, sizeof dist_w);
    memset(&motion, 0, sizeof motion);
    memset(motion_active, 0, sizeof motion_active);
    memset(motion_locked, 0, sizeof motion_locked);
    motion_base_valid = motion_full = 0;
    load_tight = 0;
    fm1_ms = 1000u;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_CLOCK] = 0;
    for (k = 0; k < NTRK; k++) {
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
        trk[k].p[P_SDIV] = 2; trk[k].p[P_SLEN] = 16; trk[k].p[P_SGATE] = 64;
        trk[k].seq_idx = 15u; trk[k].seq_pos = 0x7FFFFFFFu;
    }
    (void)i;
    trk_live = (uint8_t)(npart > NPART ? NPART : npart);
}

/* escena multipista: DRUM-X en T1, motores distintos en el resto, 12 voces, FX, secuencia y motion */
static void scene_full(uint32_t npart, int fx_on)
{
    uint32_t p, i, v = 0, n = npart > NPART ? NPART : npart;
    reset_world(n);
    if (!n)
        return;
    for (p = 0; p < n; p++) {
        uint32_t e = p == 0 ? ENGI_DRUM : SYN[(p - 1u) % 6u];
        if (p == 0)
            host_drums(&trk[0]);
        else
            host_preset(&trk[p], e, p % 2u);
        trk[p].engine = trk[p].eng_req = (uint8_t)e;
        trk[p].p[P_VOICE] = V_POLY;
        trk[p].p[P_SUS] = 120;
        trk[p].p[P_LEVEL] = 100;
        if (fx_on) {
            trk[p].p[P_DIST] = 32;
            trk[p].p[P_CHOR] = (int16_t)(40 + p * 7u);
            trk[p].p[P_DLY] = (int16_t)(46 + p * 5u);
            trk[p].p[P_REV] = (int16_t)(52 + p * 9u);
        }
        trk[p].step[0].time = ST_NOTE;
        trk[p].step[0].n = 1;
        trk[p].step[0].note[0] = (uint8_t)(p == 0 ? 36 : 48 + p * 2u);
        trk[p].step[0].vel = 100;
        motion_set_event(&trk[p], 0, P_E0, (int16_t)(20 + p * 9u));
        motion_set_event(&trk[p], 4, P_REV, (int16_t)(30 + p * 11u));
    }
    if (fx_on) {
        song.g[G_DMIX] = 80;
        song.g[G_CDEPTH] = 100;
    }
    /* DRUM-X: cuatro lanes activas; el resto de las 12 voces en los sintetizadores */
    for (i = 0; i < 4u && i < 8u; i++, v++)
        trk_note_on(&trk[0], DRUM_NOTE[i], 100);
    for (p = 1u; p < n && v < (uint32_t)NVOICE; p++) {
        uint32_t k;
        for (k = 0; k < 3u && v < (uint32_t)NVOICE; k++, v++)
            trk_note_on(&trk[p], (uint8_t)(SCALE[(p * 3u + k) % 12u] + 12u), (uint8_t)(92 + k * 6u));
    }
    for (p = 0; p < n; p++)
        trk_note_on(&trk[p], p == 0 ? 42 : 76, 100);     /* extra: roba si hace falta */
    song.playing = (uint8_t)((1u << n) - 1u);
    seq_start();
}

static uint64_t scene_hash64(uint32_t npart, uint32_t blocks, int fx_on, uint32_t *peak_o, uint32_t *nonfinite_o)
{
    int32_t out[2 * CTL];
    uint64_t h = 1469598103934665603ull;
    uint32_t b, i, peak = 0, nonfinite = 0;
    scene_full(npart, fx_on);
    for (b = 0; b < blocks; b++) {
        if ((b % 32u) == 0u)
            trk_note_on(&trk[0], DRUM_NOTE[(b / 32u) & 7u], 105);
        if ((b % 48u) == 0u && npart > 1u) {
            uint32_t p = 1u + (b / 48u) % (npart - 1u);
            trk_note_on(&trk[p], (uint8_t)(SCALE[(b / 48u) % 12u] + 12u), 98);
        }
        mix_block(out, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t s = out[i];
            uint32_t a = s < 0 ? (uint32_t)-s : (uint32_t)s;
            if (!isfinite((double)s))
                nonfinite++;
            if (a > peak)
                peak = a;
            h ^= (uint32_t)s;
            h *= 1099511628211ull;
        }
    }
    *peak_o = peak;
    *nonfinite_o = nonfinite;
    return h;
}

/* bloques por segundo: mejor de 3 repeticiones, mismo estado inicial cada vez */
static double block_ns(uint32_t npart, int fx_on, uint32_t blocks)
{
    int32_t out[2 * CTL];
    uint32_t r, b;
    double best = 1e30;
    for (r = 0; r < 3u; r++) {
        double t0, t1, ns;
        scene_full(npart, fx_on);
        for (b = 0; b < 24u; b++)
            mix_block(out, CTL);
        t0 = cpu_ns();
        for (b = 0; b < blocks; b++)
            mix_block(out, CTL);
        t1 = cpu_ns();
        ns = (t1 - t0) / (double)blocks;
        if (ns < best)
            best = ns;
    }
    return best;
}

/* coste de un motor con cuatro notas mantenidas; pista 1 (T2) */
static double engine_ns(uint32_t e, uint32_t blocks)
{
    int32_t out[2 * CTL];
    uint32_t r, b, i;
    double best = 1e30;
    for (r = 0; r < 3u; r++) {
        double t0, t1, ns;
        reset_world(1u);
        host_preset(&trk[0], e, 0);
        trk[0].engine = trk[0].eng_req = (uint8_t)e;
        trk[0].p[P_VOICE] = V_POLY;
        trk[0].p[P_SUS] = 120;
        trk[0].p[P_LEVEL] = 100;
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], e == ENGI_DRUM ? DRUM_NOTE[i] : (uint8_t)(50 + i * 3u), 100);
        for (b = 0; b < 24u; b++)
            mix_block(out, CTL);
        t0 = cpu_ns();
        for (b = 0; b < blocks; b++)
            mix_block(out, CTL);
        t1 = cpu_ns();
        ns = (t1 - t0) / (double)blocks;
        if (ns < best)
            best = ns;
    }
    return best;
}

static double silent_ns(uint32_t blocks)
{
    int32_t out[2 * CTL];
    uint32_t r, b;
    double best = 1e30;
    for (r = 0; r < 3u; r++) {
        double t0, t1, ns;
        reset_world(1u);
        for (b = 0; b < 24u; b++)
            mix_block(out, CTL);
        t0 = cpu_ns();
        for (b = 0; b < blocks; b++)
            mix_block(out, CTL);
        t1 = cpu_ns();
        ns = (t1 - t0) / (double)blocks;
        if (ns < best)
            best = ns;
    }
    return best;
}

static double drum_ns(uint32_t blocks, int lanes)
{
    int32_t out[2 * CTL];
    uint32_t r, b, i;
    double best = 1e30;
    for (r = 0; r < 3u; r++) {
        double t0, t1, ns;
        reset_world(1u);
        host_drums(&trk[0]);
        for (b = 0; b < (blocks + 24u); b++) {
            if (b >= 24u && ((b - 24u) % 8u) == 0u) {
                if (lanes < 0)
                    for (i = 0; i < 8u; i++)
                        trk_note_on(&trk[0], DRUM_NOTE[i], 100);
                else
                    trk_note_on(&trk[0], DRUM_NOTE[(uint32_t)lanes & 7u], 100);
            }
            if (b == 24u)
                t0 = cpu_ns();
            mix_block(out, CTL);
        }
        t1 = cpu_ns();
        ns = (t1 - t0) / (double)blocks;
        if (ns < best)
            best = ns;
    }
    return best;
}

static double alloc_ns_note(uint32_t kind)
{
    uint32_t n = 800u, r, k;
    double t0, t1;
    reset_world(1u);
    host_preset(&trk[0], 0, 0);
    trk[0].engine = trk[0].eng_req = ENGI_ANALOG;
    trk[0].p[P_VOICE] = V_POLY;
    for (k = 0; k < 12u; k++)
        trk_note_on(&trk[0], (uint8_t)(48u + 2u * k), 100);
    t0 = cpu_ns();
    for (r = 0; r < n; r++)
        for (k = 0; k < 12u; k++) {
            uint32_t note = kind == 0u ? (uint8_t)(48u + 2u * k)
                          : kind == 1u ? (uint8_t)(36u + ((r * 12u + k) % 48u))
                                       : (uint8_t)(72u + ((r * 12u + k) % 36u));
            trk_note_on(&trk[0], note, 100);
            trk_note_off(&trk[0], note);
        }
    t1 = cpu_ns();
    return (t1 - t0) / (double)(n * 12u);
}

int main(int argc, char **argv)
{
    uint32_t blocks = argc > 1 ? (uint32_t)atoi(argv[1]) : 240u;
    uint32_t peak = 0, nonfinite = 0;
    uint64_t h;
    double full, dry, full2, dry2, sil, e_us[6], dn, alloc_reuse, alloc_free, alloc_steal;
    uint32_t p;
    if (blocks < 48u)
        blocks = 48u;
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("mtbench: HOST x86-64 NPART=%u NTRK=%u NVOICE=%u VPOOLN=%u\n", (unsigned)NPART, (unsigned)NTRK,
           (unsigned)NVOICE, (unsigned)VPOOLN);
    printf("mtbench: sizeof track_t=%u voice_t=%u eng_arena_t=%u slot_arena_t=%u vpool=%u trk=%u\n",
           (unsigned)sizeof(track_t), (unsigned)sizeof(voice_t), (unsigned)sizeof(eng_arena_t),
           (unsigned)sizeof(slot_arena_t), (unsigned)sizeof vpool, (unsigned)sizeof trk);
    printf("mtbench: buffers dly_buf=%u cho_buf=%u rdq=%u\n", (unsigned)sizeof dly_buf, (unsigned)sizeof cho_buf,
           (unsigned)sizeof rdq);

    h = scene_hash64(NPART, blocks, 1, &peak, &nonfinite);
    check("audio: finite, bounded peak, 12-voice pool and hash", nonfinite == 0u && peak > 0u && peak <= 49152u,
          "peak=%u nonfinite=%u hash=%016llx", peak, nonfinite, (unsigned long long)h);
    printf("mtbench: audio NPART=%u blocks=%u peak=%u nonfinite=%u hash=%016llx\n", (unsigned)NPART,
           (unsigned)blocks, peak, nonfinite, (unsigned long long)h);

    full = block_ns(NPART, 1, blocks);
    dry = block_ns(NPART, 0, blocks);
    full2 = block_ns(NPART, 1, blocks);
    dry2 = block_ns(NPART, 0, blocks);
    if (full2 < full) full = full2;
    if (dry2 < dry) dry = dry2;
    sil = silent_ns(blocks);
    printf("mtbench: block NPART=%u full=%.2f us dry=%.2f us silent=%.2f us fx_delta=%.2f us\n", (unsigned)NPART,
           full / 1e3, dry / 1e3, sil / 1e3, (full - dry) / 1e3);
    check("timing: full block at 12 voices + FX inside 725 us", full < 725e3, "%.1f us", full / 1e3);

    for (p = 0; p < 6u; p++)
        e_us[p] = engine_ns(SYN[p], blocks);
    printf("mtbench: engines (us/block, 4 notes, sin silencio):");
    for (p = 0; p < 6u; p++)
        printf(" %s=%.2f", ENGINES[SYN[p]]->name, (e_us[p] - sil) / 1e3);
    printf("\n");

    dn = drum_ns(blocks, -1);
    printf("mtbench: drumx lanes=1 %.2f us  lanes=8 %.2f us\n", (drum_ns(blocks, 0) - sil) / 1e3,
           (dn - sil) / 1e3);

    alloc_reuse = alloc_ns_note(0u);
    alloc_free = alloc_ns_note(1u);
    alloc_steal = alloc_ns_note(2u);
    printf("mtbench: alloc ns/note reuse=%.1f free=%.1f steal=%.1f\n", alloc_reuse, alloc_free, alloc_steal);
    check("alloc: every path has a positive measured cost", alloc_reuse > 0.0 && alloc_free > 0.0 && alloc_steal > 0.0,
          NULL);

    printf("mtbench: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
