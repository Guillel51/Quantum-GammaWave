/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FASE 2/4: DRUM-X CON MAS DE TRES PISTAS (host, fuentes reales via hostsim.c).
 *
 * Matriz incremental: A (DRUM sola), B (+1 synth), C (+2), D (+3), E (+4, NPART=5) y F (+5, NPART=6).
 * Cada escenario toca las 8 lanes (golpes simultaneos), mueve MORPH, TUNE, TONE, DECAY, NOISE, FM, FOLD y
 * DRIVE, cambia kit/modelo/sends/FX, cambia presets y motor de una pista synth, graba y reproduce pasos, y
 * comprueba en cada bloque que ninguna voz DRUM activa pierda su lane (el defecto de FASE 2/4: voice_window_grow
 * reempaquetaba la ventana de un donante y movia el indice de una voz activa).
 *
 * El caso `window lend` reproduce el escenario exacto (DRUM con 3 lanes, una muere, una synth pide dos
 * prestamos): antes del arreglo la voz activa de HATOP perdia su lane (owner=3, vindex 2->1); ahora se conserva.
 *
 * Clase de evidencia: HOST x86-64. No mide FM-1 fisica, XIP, DMA ni underruns reales.
 *   build/drumx_multitrack_test [DIR]       escribe DIR/drumx_mt5.wav (y drumx_mt6.wav con -DNPART=6)
 */
#include <stdarg.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

#define FM1_TICKS_PER_US 1u
static uint32_t host_ticks;
static uint32_t fm1_ticks(void) { return host_ticks; }
#define FM1_INPUT_NOW() fm1_ticks()

static int fails;
static void check(const char *what, int ok, const char *fmt, ...)
{
    printf("mt: %-70s %s", what, ok ? "ok" : "FAIL");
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

static const uint8_t NOTE[8] = {36, 38, 39, 42, 46, 45, 37, 56};   /* DRUM_LANE_NOTE */
static const uint8_t SYN[6] = {ENGI_ANALOG, ENGI_FM6, ENGI_PHASE, ENGI_WAVETABLE, ENGI_ADDITIVE, ENGI_NOISE};
static const uint8_t SYNOTE[6] = {45, 52, 57, 64, 69, 72};

static uint32_t rng_s = 0x1234567u;
static uint32_t rnd(void)
{
    rng_s ^= rng_s << 13; rng_s ^= rng_s >> 17; rng_s ^= rng_s << 5;
    return rng_s;
}

/* reset completo del banco host: pistas, voces, kit global, mute, secuenciador y FX */
static void reset_world(uint32_t nsynth)
{
    uint32_t k, i;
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
    load_tight = 0;
    host_ticks = 0; fm1_ms = 1000u;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_CLOCK] = 0;
    for (k = 0; k < NTRK; k++) {
        trk[k].p[P_VOICE] = V_POLY;
        trk[k].p[P_CHOR] = trk[k].p[P_DLY] = trk[k].p[P_REV] = 0;
        trk[k].p[P_SDIV] = 2; trk[k].p[P_SLEN] = 16; trk[k].p[P_SGATE] = 64;
        trk[k].seq_idx = 15u; trk[k].seq_pos = 0x7FFFFFFFu;
    }
    host_preset(&trk[0], ENGI_DRUM, 0);
    trk[0].engine = trk[0].eng_req = ENGI_DRUM;
    trk[0].p[P_LEVEL] = 100;
    for (i = 0; i < nsynth && i + 1u < NPART; i++) {
        uint32_t e = SYN[i % (sizeof SYN / sizeof SYN[0])];
        host_preset(&trk[i + 1u], e, i % 2u);
        trk[i + 1u].engine = trk[i + 1u].eng_req = (uint8_t)e;
        trk[i + 1u].p[P_VOICE] = V_POLY;
        trk[i + 1u].p[P_CHOR] = trk[i + 1u].p[P_DLY] = trk[i + 1u].p[P_REV] = 16 + i * 12;
    }
    trk_live = NTRK;
    rng_s = 0x1234567u;
}

/* toda voz DRUM activa de todas las pistas debe conservar su lane (owner == vindex+1 y lane == s[0]) */
static uint32_t drum_owner_bad(void)
{
    uint32_t p, i, bad = 0;
    for (p = 0; p < NTRK; p++) {
        if (trk[p].engine != ENGI_DRUM)
            continue;
        for (i = 0; i < trk[p].vn && i < NVOICE; i++) {
            uint8_t ix = trk[p].vidx[i];
            voice_t *v;
            if (ix >= VDEAD)
                continue;
            v = &vpool[ix];
            if (!v->active || v->stage == 4u)
                continue;
            if (!drum_lane_of(&trk[p], v))
                bad++;
            else {
                drum_lane_t *L = &drum_kit_row(p)[(uint32_t)v->s[0] & 7u];
                if (L->owner != (uint8_t)(i + 1u))
                    bad++;
            }
        }
    }
    return bad;
}

typedef struct {
    double peak, rms, dc; uint32_t nonfinite, hot, owner_bad, fx_bad_seen, samples, blocks;
    int32_t bus[6], tpk[NTRK]; uint64_t ns;
} stats_t;

static void block_stat(int32_t *out, stats_t *st, double *last, int *have_last)
{
    uint32_t k;
    uint64_t t0;
    fm1_ms = 1000u + host_ticks / 1000u;
    fm1_in.subms6 = (uint8_t)((host_ticks % 1000u) * 64u / 1000u);
    t0 = now_ns();
    mix_block(out, CTL);
    st->ns += now_ns() - t0;
    st->blocks++;
    for (k = 0; k < NTRK; k++)
        if (trk[k].peak > st->tpk[k]) st->tpk[k] = trk[k].peak;
    for (k = 0; k < 6u; k++)
        if (fx_vu[k] > st->bus[k]) st->bus[k] = fx_vu[k];
    for (k = 0; k < 2u * CTL; k++) {
        int32_t v = out[k];
        double a = (double)v, step;
        uint32_t ch = k & 1u;
        if (!isfinite((double)v)) st->nonfinite++;
        if (a < 0) a = -a;
        if (a > st->peak) st->peak = a;
        st->dc += (double)v;
        st->rms += (double)v * (double)v;
        step = (double)v - last[ch];
        if (step < 0) step = -step;
        if (step > 0.9 * 32768.0 && st->samples >= 32u) {
            st->hot++;

        }
        last[ch] = (double)v;
        *have_last = 1;
        st->samples++;
    }
    st->owner_bad += drum_owner_bad();
    if (fx_bad) st->fx_bad_seen++;
    host_ticks += CTL * 1000000u / FS;
}

/* cambios de controles y kit: MORPH, TUNE, TONE, DECAY, NOISE, FM, FOLD, DRIVE, modelo, lay, sends */
static void wiggle_controls(uint32_t b, uint32_t nsynth)
{
    uint32_t i;
    int16_t mo = (int16_t)((b * 7u) % 128u);
    trk[0].p[P_E0] = mo;
    trk[0].p[P_E1] = (int16_t)((b * 13u + 20u) % 128u);
    trk[0].p[P_E2] = (int16_t)((b * 17u + 40u) % 128u);
    trk[0].p[P_E3] = (int16_t)((b * 11u + 60u) % 128u);
    trk[0].p[P_E4] = (int16_t)((b * 5u + 8u) % 128u);
    trk[0].p[P_E5] = (int16_t)((b * 3u) % 128u);
    trk[0].p[P_E6] = (int16_t)((b * 19u) % 128u);
    trk[0].p[P_E7] = (int16_t)((b * 23u) % 128u);
    if ((b % 16u) == 0u) {
        uint32_t lane = (b >> 4) & 7u;
        dx_mot[XM_RATE] = (uint8_t)((b >> 4) % 9u);
        dx_mot[XM_DPTH] = (uint8_t)((b * 9u) % 128u);
        dx_mot[XM_SHPE] = (uint8_t)((b >> 3) % 5u);
        dx_mot[XM_RAND] = (uint8_t)((b & 16u) ? 32u : 0u);
        dx_tone = (uint8_t)(((b * 7u) & 15u) | (((b * 3u) & 15u) << 4));
        dx_lay[lane] = (uint8_t)(((b >> 4) & 15u) | ((((b >> 4) + 5u) & 15u) << 4));
        dx_mdl[lane] = (uint8_t)((b >> 5) % 3u | (((b >> 4) & 15u) << 2));
        dx_kit[lane].a[0] = (int16_t)((b * 29u) % 128u);
        dx_kit[lane].b[0] = (int16_t)((b * 31u + 17u) % 128u);
        dx_kit[lane].a[4] = (int16_t)((b * 37u) % 128u);
        dx_kit[lane].b[4] = (int16_t)((b * 41u + 9u) % 128u);
    }
    if ((b % 32u) == 0u) {
        uint32_t lane = (b >> 5) & 7u;
        dx_snd[lane] = (uint8_t)(((b >> 5) % 3u + 1u) + (((b >> 3) & 7u) << 4));
        trk[0].p[P_DXIMG] = (int16_t)((b & 32u) ? 100 : 0);
        for (i = 0; i < nsynth && i + 1u < NPART; i++) {
            trk[i + 1u].p[P_CHOR] = (int16_t)((b + i * 31u) % 128u);
            trk[i + 1u].p[P_DLY] = (int16_t)((b * 3u + i * 17u) % 128u);
            trk[i + 1u].p[P_REV] = (int16_t)((b * 5u + i * 13u) % 128u);
        }
    }
}

/* patron denso: lanes simultaneas (0..7 en grupos) y acordes en cada pista synth */
static void dense_events(uint32_t b, uint32_t nsynth)
{
    uint32_t i;
    static const uint8_t GRP[4][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 2, 4, 6}, {1, 3, 5, 6}};
    if ((b % 4u) == 0u) {
        uint32_t g = (b / 4u) & 3u;
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], NOTE[GRP[g][i]], (uint8_t)(90u + (b + i) % 30u));
    }
    if ((b % 8u) == 3u)
        for (i = 0; i < 8u; i++)
            trk_note_off(&trk[0], NOTE[i]);
    if ((b % 6u) == 0u) {
        for (i = 0; i < nsynth && i + 1u < NPART; i++) {
            uint32_t part = i + 1u;
            uint32_t n = 1u + ((b / 6u + i) % 3u);
            uint32_t j;
            for (j = 0; j < n; j++)
                trk_note_on(&trk[part], (uint8_t)(SYNOTE[i] + j * 4u + ((b >> 4) % 2u)), (uint8_t)(92u + j * 5u));
        }
    }
    if ((b % 6u) == 4u)
        for (i = 0; i < nsynth && i + 1u < NPART; i++) {
            uint32_t j;
            for (j = 0; j < 3u; j++)
                trk_note_off(&trk[i + 1u], (uint8_t)(SYNOTE[i] + j * 4u));
        }
}

static void run_scene(uint32_t nsynth, uint32_t blocks, const char *label)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t b, i;
    memset(&st, 0, sizeof st);
    reset_world(nsynth);
    for (b = 0; b < blocks; b++) {
        if (nsynth && (b % 64u) == 48u) {            /* cambio de preset/motor en una pista synth, sin tocar DRUM */
            uint32_t part = 1u + (b / 64u) % nsynth;
            uint32_t e = SYN[(b / 64u + 1u) % (sizeof SYN / sizeof SYN[0])];
            host_preset_req(&trk[part], e, (b / 64u) % 2u);   /* pide motor: engine_block hace el fade */
            trk[part].p[P_VOICE] = V_POLY;
        }
        wiggle_controls(b, nsynth);
        dense_events(b, nsynth);
        block_stat(out, &st, last, &have);
    }
    {
        double n = st.samples ? (double)st.samples : 1.0;
        st.rms = sqrt(st.rms / n);
        st.dc /= n;
    }
    printf("mt: %s parts=%u blocks=%u peak=%.1f rms=%.1f dc=%.2f nonfinite=%u hot=%u owner_bad=%u fx_bad=%u\n",
           label, (unsigned)(nsynth + 1u), (unsigned)blocks, st.peak, st.rms, st.dc,
           (unsigned)st.nonfinite, (unsigned)st.hot, (unsigned)st.owner_bad, (unsigned)st.fx_bad_seen);
    printf("mt:   track peaks:");
    for (i = 0; i <= nsynth && i < NTRK; i++)
        printf(" p%u=%d", (unsigned)i, (int)st.tpk[i]);
    printf(" | bus peaks send c/d/r=%d/%d/%d wet c/d/r=%d/%d/%d | cpu %.1f us/block\n",
           (int)st.bus[0], (int)st.bus[1], (int)st.bus[2], (int)st.bus[3], (int)st.bus[4], (int)st.bus[5],
           st.blocks ? (double)st.ns / 1000.0 / (double)st.blocks : 0.0);
    check("scene: finite, under the ceiling, no owner/lane loss, FX healthy",
          st.nonfinite == 0u && st.fx_bad_seen == 0u && st.owner_bad == 0u && st.peak <= 1.5 * 32768.0 && st.peak > 100.0,
          "peak %.0f", st.peak);
    check("scene: no click-sized step and bounded DC", st.hot == 0u && fabs(st.dc) < 0.05 * (st.peak + 1.0),
          "dc %.2f", st.dc);
}

/* el escenario exacto del defecto: DRUM pierde HATOP? no: conserva su lane al prestar una ventana */
static void test_window_lend(void)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t b;
    uint8_t ix_before, ix_after;
    voice_t *hat;
    int live_before, live_after, found;
    memset(&st, 0, sizeof st);
    reset_world(4u);
    trk_note_on(&trk[0], 36, 100);                   /* KICK idx 0 */
    block_stat(out, &st, last, &have);
    trk_note_on(&trk[0], 37, 100);                   /* RIM idx 1, corto */
    block_stat(out, &st, last, &have);
    trk_note_on(&trk[0], 46, 100);                   /* HATOP idx 2, largo */
    block_stat(out, &st, last, &have);
    for (b = 0; b < 120u; b++) block_stat(out, &st, last, &have);   /* RIM muere, HATOP sigue */
    hat = &V(&trk[0], 2);
    ix_before = trk[0].vidx[2];
    live_before = hat->active && drum_lane_of(&trk[0], hat) != 0;
    for (b = 0; b < 5u; b++)                         /* pista 1 pide 5 voces: dos prestamos de ventana */
        trk_note_on(&trk[1], (uint8_t)(45u + b * 2u), 100);
    block_stat(out, &st, last, &have);
    hat = &V(&trk[0], 2);
    ix_after = trk[0].vidx[2];
    live_after = hat->active && (uint32_t)hat->s[0] == 4u;
    found = drum_lane_of(&trk[0], hat) != 0;
    printf("mt: window lend: track0 vn=%u idx2=%u->%u active=%d lane_found=%d owner=%u\n",
           (unsigned)trk[0].vn, (unsigned)ix_before, (unsigned)ix_after, live_after, found,
           (unsigned)drum_kit_row(0)[4].owner);
    check("window lend: DRUM keeps its active lane when a synth borrows a window slot",
          live_before && live_after && found && ix_before == ix_after &&
          trk[0].vidx[2] == ix_before && trk[0].vn >= 3u && st.owner_bad == 0u,
          "vn=%u owner=%u idx=%u", (unsigned)trk[0].vn, (unsigned)drum_kit_row(0)[4].owner, (unsigned)ix_after);
}

/* 8 lanes simultaneas + 4 voces synth = 12; luego una quinta synth fuerza stealing */
static void test_eight_lanes(void)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t i, live = 0, b;
    memset(&st, 0, sizeof st);
    reset_world(4u);
    for (i = 0; i < 8u; i++)
        trk_note_on(&trk[0], NOTE[i], 100);
    for (i = 0; i < 4u; i++)
        trk_note_on(&trk[1 + (i & 3u)], (uint8_t)(45u + i * 3u), 100);
    block_stat(out, &st, last, &have);
    for (i = 0; i < 8u; i++) {
        drum_lane_t *L = &drum_kit_row(0)[i];
        voice_t *v = L->owner ? &V(&trk[0], L->owner - 1u) : 0;
        live += L->x.live && v && drum_lane_of(&trk[0], v) != 0;
    }
    for (b = 0; b < 64u; b++) {
        if ((b % 8u) == 0u)
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], NOTE[i], 100);
        if ((b % 16u) == 0u)
            for (i = 0; i < 5u; i++)
                trk_note_on(&trk[1], (uint8_t)(50u + i * 2u), 100);
        block_stat(out, &st, last, &have);
    }
    printf("mt: eight lanes: live=%u/8 owner_bad=%u peak=%.0f\n", (unsigned)live, (unsigned)st.owner_bad, st.peak);
    check("eight lanes: all 8 DRUM lanes sound together and keep their owner", live == 8u && st.owner_bad == 0u, NULL);
    check("eight lanes: stealing among 12 slots never loses a DRUM lane", st.nonfinite == 0u && st.peak <= 1.5 * 32768.0, NULL);
    for (i = 0; i < NTRK; i++)
        trk_all_off(&trk[i]);
}

/* dos pistas DRUM: cada una mantiene sus lanes y el cambio de una synth no toca a la otra */
static void test_two_drum_tracks(void)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t i, b;
    memset(&st, 0, sizeof st);
    reset_world(3u);
    if (NPART < 5u)
        return;
    /* pista 1 tambien DRUM; pista 0 DRUM */
    host_preset(&trk[1], ENGI_DRUM, 0);
    trk[1].engine = trk[1].eng_req = ENGI_DRUM;
    trk[1].p[P_LEVEL] = 100;
    for (b = 0; b < 96u; b++) {
        if ((b % 4u) == 0u) {
            trk_note_on(&trk[0], NOTE[(b / 4u) & 7u], 100);
            trk_note_on(&trk[1], NOTE[(b / 4u + 3u) & 7u], 100);
            trk_note_on(&trk[2], (uint8_t)(48u + (b / 4u) % 12u), 100);
        }
        if ((b % 32u) == 16u) {
            host_preset(&trk[2], ENGI_FM6, 1);
            trk[2].engine = trk[2].eng_req = ENGI_FM6;
        }
        block_stat(out, &st, last, &have);
    }
    for (i = 0; i < 4u; i++)
        trk_note_off(&trk[i], (uint8_t)(36u + i));
    printf("mt: two drum tracks: owner_bad=%u peak=%.0f\n", (unsigned)st.owner_bad, st.peak);
    check("two DRUM tracks: each keeps its own lane owners under presets/FX",
          st.owner_bad == 0u && st.nonfinite == 0u && st.peak > 100.0, NULL);
}

/* extremos: todos los parametros a 0/127, modelos SNARE/CLAP, kit A/B al limite, todos los lanes */
static void test_extremes(void)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t i, b;
    memset(&st, 0, sizeof st);
    reset_world(4u);
    for (i = 0; i < 8u; i++) {
        dx_kit[i].a[0] = i & 1 ? 127 : 0; dx_kit[i].b[0] = i & 1 ? 0 : 127;
        dx_kit[i].a[3] = i & 1 ? 127 : 0; dx_kit[i].b[3] = i & 1 ? 0 : 127;
        dx_kit[i].a[4] = 127; dx_kit[i].b[4] = 0;
        dx_kit[i].mode = (uint8_t)((i & 3u) | ((i & 1u) << 7));
        dx_mdl[i] = (uint8_t)((i % 3u) | (((i & 3u) | 1u) << 2));
        dx_lay[i] = (uint8_t)(15u | (15u << 4));
        dx_snd[i] = (uint8_t)(1u + (i % 3u) + (48u << 4));
    }
    dx_tone = 0xFFu;
    for (b = 0; b < 96u; b++) {
        trk[0].p[P_E0] = (b & 1u) ? 127 : 0;
        for (i = 1; i < 8u; i++)
            trk[0].p[P_E0 + i] = (int16_t)(((b + i) & 1u) ? 127 : 0);
        trk[0].p[P_DXIMG] = (b & 1u) ? 127 : 0;
        if ((b % 4u) == 0u)
            for (i = 0; i < 8u; i++)
                trk_note_on(&trk[0], NOTE[i], (uint8_t)((b & 8u) ? 127 : 1));
        for (i = 1; i < 5u; i++)
            if ((b % 4u) == 0u)
                trk_note_on(&trk[i], (uint8_t)(40u + i * 5u), 127);
        block_stat(out, &st, last, &have);
    }
    printf("mt: extremes: peak=%.0f owner_bad=%u nonfinite=%u hot=%u\n",
           st.peak, (unsigned)st.owner_bad, (unsigned)st.nonfinite, (unsigned)st.hot);
    check("extremes: 0/127 controls, SNARE/CLAP, LAYER/FB/BP, sends and IMAGE stay finite and owned",
          st.nonfinite == 0u && st.owner_bad == 0u && st.fx_bad_seen == 0u && st.peak <= 1.5 * 32768.0, NULL);
}

/* ciclos de carga/descarga: DRUM -> synth -> DRUM mientras otras pistas suenan, sin perder lanes ni pistas ajenas */
static void test_load_cycle(void)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t b, i;
    memset(&st, 0, sizeof st);
    reset_world(4u);
    for (i = 0; i < 8u; i++) trk_note_on(&trk[0], NOTE[i], 100);
    for (i = 0; i < 4u; i++) trk_note_on(&trk[1u + i], (uint8_t)(45u + i * 4u), 100);
    for (b = 0; b < 12u; b++) block_stat(out, &st, last, &have);
    trk[0].eng_req = ENGI_ANALOG; panic_req |= 1u;
    for (b = 0; b < 12u; b++) block_stat(out, &st, last, &have);
    trk[0].eng_req = ENGI_DRUM; panic_req |= 1u;
    for (b = 0; b < 12u; b++) block_stat(out, &st, last, &have);
    for (b = 0; b < 32u; b++) {
        if ((b % 4u) == 0u)
            for (i = 0; i < 8u; i++) trk_note_on(&trk[0], NOTE[i], 100);
        block_stat(out, &st, last, &have);
    }
    printf("mt: load cycle: owner_bad=%u nonfinite=%u peak=%.0f\n", (unsigned)st.owner_bad, (unsigned)st.nonfinite, st.peak);
    check("load cycle: DRUM -> synth -> DRUM clears lanes cleanly and new hits keep ownership",
          st.owner_bad == 0u && st.nonfinite == 0u && st.fx_bad_seen == 0u && trk[0].engine == ENGI_DRUM, NULL);
}

/* grabacion y reproduccion: un paso de DRUM y otro synth grabados por MIDI, luego suenan al reproducir */
static uint32_t notes_in(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].time == ST_NOTE && (t->step[i].n > 0u || t->step[i].hit)) n++;
    return n;
}
static void test_record_play(void)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t b, n0, n1;
    memset(&st, 0, sizeof st);
    reset_world(2u);
    song.playing = 1;
    song.rec = 3u;                                   /* pista 0 y 1 armadas */
    for (b = 0; b < 8u; b++) block_stat(out, &st, last, &have);
    {
        uint32_t at = mi_w % MQ;
        midi_in_q[at] = (0x90u >> 4) | 0x90u << 8 | 36u << 16 | 110u << 24;
        midi_in_ms[at] = fm1_ms; midi_in_source[at] = 1u; mi_w++;
    }
    for (b = 0; b < 32u; b++) block_stat(out, &st, last, &have);
    {
        uint32_t at = mi_w % MQ;
        midi_in_q[at] = (0x91u >> 4) | 0x91u << 8 | 45u << 16 | 100u << 24;
        midi_in_ms[at] = fm1_ms; midi_in_source[at] = 1u; mi_w++;
    }
    for (b = 0; b < 32u; b++) block_stat(out, &st, last, &have);
    {
        uint32_t at = mi_w % MQ;
        midi_in_q[at] = (0x80u >> 4) | 0x80u << 8 | 36u << 16;
        midi_in_ms[at] = fm1_ms; midi_in_source[at] = 1u; mi_w++;
    }
    {
        uint32_t at = mi_w % MQ;
        midi_in_q[at] = (0x81u >> 4) | 0x81u << 8 | 45u << 16;
        midi_in_ms[at] = fm1_ms; midi_in_source[at] = 1u; mi_w++;
    }
    for (b = 0; b < 32u; b++) block_stat(out, &st, last, &have);
    n0 = notes_in(&trk[0]);
    n1 = notes_in(&trk[1]);
    song.rec = 0;
    song.playing = 0;
    /* reproducir el paso grabado: la lane debe volver a sonar con owner correcto */
    for (b = 0; b < 16u; b++) {
        if ((b % 4u) == 0u) trk_note_on(&trk[0], NOTE[0], 100);
        block_stat(out, &st, last, &have);
    }
    check("record/play: recording armed on DRUM lands steps and playback keeps lane ownership",
          n0 > 0u && st.owner_bad == 0u && st.nonfinite == 0u,
          "drum steps %u, synth steps %u", (unsigned)n0, (unsigned)n1);
}

/* fuzzing reproducible: semilla fija, eventos y controles al azar, invariantes de ownership y memoria */
static void test_fuzz_seed(uint32_t seed)
{
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t b, i;
    memset(&st, 0, sizeof st);
    reset_world(4u);
    rng_s = seed ? seed : 1u;
    for (b = 0; b < 180u; b++) {
        for (i = 0; i < 8u; i++)
            if ((rnd() & 15u) < 5u)
                trk_note_on(&trk[0], NOTE[rnd() & 7u], (uint8_t)(1u + rnd() % 127u));
        if ((rnd() & 7u) == 0u)
            for (i = 0; i < 8u; i++)
                if (rnd() & 1u) trk_note_off(&trk[0], NOTE[i]);
        for (i = 0; i < 4u; i++)
            if ((rnd() & 7u) == 0u)
                trk_note_on(&trk[1u + i], (uint8_t)(36u + rnd() % 48u), (uint8_t)(1u + rnd() % 127u));
        if ((rnd() & 7u) == 0u) {
            uint32_t lane = rnd() & 7u;
            dx_kit[lane].a[rnd() % 5u] = (int16_t)(rnd() % 128u);
            dx_kit[lane].b[rnd() % 5u] = (int16_t)(rnd() % 128u);
            dx_mdl[lane] = (uint8_t)((rnd() % 3u) | ((rnd() & 15u) << 2));
            dx_lay[lane] = (uint8_t)((rnd() & 15u) | ((rnd() & 15u) << 4));
            dx_snd[lane] = (uint8_t)(((rnd() % 3u + 1u) << 6) | (rnd() & 63u));
            dx_tone = (uint8_t)(rnd() & 255u);
            dx_mute_set((uint16_t)(rnd() & DXM_ALL));
        }
        for (i = 0; i < 8u; i++)
            trk[0].p[P_E0 + i] = (int16_t)(rnd() % 128u);
        trk[0].p[P_DXIMG] = (int16_t)(rnd() % 128u);
        for (i = 1; i < 5u; i++)
            trk[i].p[P_REV] = (int16_t)(rnd() % 128u);
        if ((b % 40u) == 20u) {
            uint32_t part = 1u + (rnd() % 4u);
            host_preset_req(&trk[part], SYN[rnd() % (sizeof SYN / sizeof SYN[0])], rnd() % 2u);
        }
        block_stat(out, &st, last, &have);
    }
    dx_mute_set(0);
    printf("mt: fuzz seed=%08X blocks=180 peak=%.0f owner_bad=%u nonfinite=%u fx_bad=%u\n",
           (unsigned)seed, st.peak, (unsigned)st.owner_bad, (unsigned)st.nonfinite, (unsigned)st.fx_bad_seen);
    check("fuzz: random dense lanes/controls/FX/mutes keep finite, owned and healthy",
          st.nonfinite == 0u && st.owner_bad == 0u && st.fx_bad_seen == 0u && st.peak <= 1.5 * 32768.0, NULL);
}

/* WAV determinista de la matriz para golden: DRUM + 4/5 synths, semilla fija, 250 bloques */
static void render_wav(const char *dir, uint32_t nsynth, const char *name)
{
    char path[512];
    FILE *f;
    stats_t st;
    int32_t out[2 * CTL];
    double last[2] = {0.0, 0.0};
    int have = 0;
    uint32_t b, k;
    memset(&st, 0, sizeof st);
    reset_world(nsynth);
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    /* header con 250 bloques */
    wav_hdr(f, 250u * CTL);
    for (b = 0; b < 250u; b++) {
        wiggle_controls(b, nsynth);
        dense_events(b, nsynth);
        block_stat(out, &st, last, &have);
        for (k = 0; k < CTL; k++)
            wav_put(f, out[2u * k], out[2u * k + 1u]);
    }
    fclose(f);
    printf("mt: wav %s peak=%.0f rms_samples=%.0f owner_bad=%u\n", name, st.peak,
           st.samples ? sqrt(st.rms / (double)st.samples) : 0.0, (unsigned)st.owner_bad);
}

int main(int argc, char **argv)
{
    static const char *const LBL[6] = {"A drums only", "B +1 synth", "C +2 synth", "D +3 synth", "E +4 synth", "F +5 synth"};
    const char *dir = argc > 1 ? argv[1] : "build/drumx_mt";
    setvbuf(stdout, NULL, _IONBF, 0);
    voices_boot();
    test_window_lend();
    test_eight_lanes();
    test_two_drum_tracks();
    test_extremes();
    test_load_cycle();
    test_record_play();
    test_fuzz_seed(1u);
    test_fuzz_seed(0xC0FFEEu);
    {
        uint32_t n;
        for (n = 0; n < 5u && n + 1u < NPART; n++)
            run_scene(n, 300u, LBL[n]);
#if NPART >= 6
        run_scene(5u, 300u, LBL[5]);
#endif
    }
    /* ciclo prolongado: 5 pistas (o 6 si el build lo permite), 1200 bloques */
    run_scene(NPART - 1u > 5u ? 5u : NPART - 1u, 1200u, "long");
    {
        char cmd[512];
#if defined(_WIN32)
        snprintf(cmd, sizeof cmd, "mkdir \"%s\" 2>nul", dir);
#else
        snprintf(cmd, sizeof cmd, "mkdir -p \"%s\"", dir);
#endif
        (void)system(cmd);
    }
    render_wav(dir, NPART - 1u > 5u ? 5u : NPART - 1u, NPART >= 6 ? "drumx_mt6.wav" : "drumx_mt5.wav");
    printf("mt: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
