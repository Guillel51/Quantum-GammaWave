/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Serial console on the CDC-ACM function (FELUCCA_CDC=1): read-only
 * diagnostics. Runs in the main loop (cdc_task); usb_poll moves the bytes.
 * The baud rate is ignored. Nothing here writes memory or flash; `uboot`
 * does what the SysEx soft key does. */
#define CON_LINE 64u

static struct {
    char line[CON_LINE];
    uint32_t len;
    uint8_t dtr_seen, stalled;   /* stalled: the host stopped reading, drop the rest of this reply */
} con;

static void con_putc(char c)
{
    uint32_t t0 = fm1_ms, n;
    /* (FASE 3, 2026-12-23) THE WAIT HAS A COUNT, NOT ONLY THE 20 ms. `fm1_ms - t0 > 20u` is a bound
     * only while TIMER5 advances the tick. Called with interrupts closed (a console line written from
     * a section that masks them) or with the timer stopped, fm1_ms stands still, the 20 ms never
     * arrives, and the loop fed the watchdog on every pass while making no progress: the one shape
     * that defeats the 8 s watchdog instead of tripping it. 400 000 passes are tens of milliseconds of
     * spinning and are unreachable while the tick runs, so the reply that fits today writes the same
     * bytes it wrote before. tests/blocking_waits_test.py fails if the count goes. */
    for (n = 0; co_w - co_r >= CO_N; n++) {            /* full: wait for usb_poll, briefly */
        if (!cdc.dtr || con.stalled || fm1_ms - t0 > 20u || n >= 400000u) {
            con.stalled = 1;
            return;
        }
        fm1_wdt_feed();
    }
    cdc_out[co_w % CO_N] = (uint8_t)c;
    RING_PUBLISH();
    co_w++;
}

static void con_puts(const char *s)
{
    while (*s)
        con_putc(*s++);
}

static void con_hex(uint32_t v, uint32_t digits)
{
    while (digits--)
        con_putc("0123456789ABCDEF"[(v >> (digits * 4u)) & 15u]);
}

static void con_dec(int32_t v)
{
    char b[12];
    uint32_t n = 0, u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    if (v < 0)
        con_putc('-');
    do
        b[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) != 0 && n < sizeof b);
    while (n)
        con_putc(b[--n]);
}

/* (FASE CRASH 4/1 2026-12-24) "key value" AND "key 0xhex" ARE WRITERS, NOT MACROS. At -Oz the compiler inlined
 * both into every caller; con_crash alone has ten of the hex one, and the ten copies were XIP bytes in
 * `core + unattributed`, the module the gate reports over its cap. One body and a call from each site: the console is
 * typed by a human, so a call costs nothing it can feel. */
static void __attribute__((noinline)) con_kv(const char *k, int32_t v)            /* "key value\r\n" */
{
    con_puts(k);
    con_putc(' ');
    con_dec(v);
    con_puts("\r\n");
}

static void __attribute__((noinline)) con_kx(const char *k, uint32_t v)
{
    con_puts(k);
    con_puts(" 0x");
    con_hex(v, 8);
    con_puts("\r\n");
}

static uint32_t con_num(const char **p, int *ok)        /* decimal or 0x hex */
{
    const char *s = *p;
    uint32_t v = 0, base = 10, d, n = 0;
    while (*s == ' ')
        s++;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
        s += 2, base = 16;
    for (;; s++, n++) {
        char c = *s;
        if (c >= '0' && c <= '9')
            d = (uint32_t)(c - '0');
        else if (base == 16 && c >= 'a' && c <= 'f')
            d = (uint32_t)(c - 'a' + 10);
        else if (base == 16 && c >= 'A' && c <= 'F')
            d = (uint32_t)(c - 'A' + 10);
        else
            break;
        v = v * base + d;
    }
    *ok = n > 0;
    *p = s;
    return v;
}

static int con_word(const char **p, const char *w)       /* match a whole word */
{
    const char *s = *p;
    while (*s == ' ')
        s++;
    while (*w && *s == *w)
        s++, w++;
    if (*w || (*s && *s != ' '))
        return 0;
    *p = s;
    return 1;
}

static void con_memr(const char *p)
{
    int ok, ok2;
    uint32_t a = con_num(&p, &ok), n = con_num(&p, &ok2), i;
    if (!ok) {
        con_puts("usage: memr ADDR [LEN<=256]\r\n");
        return;
    }
    if (!ok2 || !n)
        n = 64;
    if (n > 256u)
        n = 256;
    if (!fm1_mem_readable(a, n)) {
        con_puts("only RAM 01C00000-01C80000 and XIP 02000000-02100000\r\n");
        return;
    }
    for (i = 0; i < n; i++) {
        if (i % 16u == 0) {
            con_hex(a + i, 8);
            con_putc(':');
        }
        con_putc(' ');
        con_hex(fm1_peek8(a + i), 2);
        if (i % 16u == 15u || i + 1u == n)
            con_puts("\r\n");
    }
}

#if FELUCCA_FLASH
static void con_flr(const char *p)                  /* flash read over SPI (no XIP decryption) */
{
    static uint8_t b[256];
    int ok, ok2;
    uint32_t a = con_num(&p, &ok), n = con_num(&p, &ok2), i;
    if (!ok || a < 0x93000u || a >= 0x100000u) {
        con_puts("usage: flr OFFSET [LEN<=256]   (0x93000..0xFFFFF)\r\n");
        return;
    }
    if (!ok2 || !n)
        n = 64;
    if (n > 256u)
        n = 256;
    if (a + n > 0x100000u)
        n = 0x100000u - a;
    if (!flash_ok || st_read(a, b, n)) {
        con_puts("flash not available\r\n");
        return;
    }
    for (i = 0; i < n; i++) {
        if (i % 16u == 0) {
            con_hex(a + i, 6);
            con_putc(':');
        }
        con_putc(' ');
        con_hex(b[i], 2);
        if (i % 16u == 15u || i + 1u == n)
            con_puts("\r\n");
    }
}
#endif

#if FELUCCA_UAC
static void con_uac(void)                              /* USB audio input: stream state and glitches */
{
    uint32_t p = uac.pkts, base = uac.r48 ? 48u : 44u;
    con_kv("uac_alt", uac.alt);
    con_kv("uac_hz", uac.r48 ? 48000 : 44100);      /* the rate the host set (SET_CUR; 44100 until it does) */
    con_kv("uac_rate_sets", (int32_t)uac.rate_sets);
    con_kv("uac_starts", (int32_t)uac.starts);
    con_kv("uac_pkts", (int32_t)p);
    con_kv("uac_rate_hz", p ? (int32_t)base * 1000 + (int32_t)(uac.frames - base * p) * 1000 / (int32_t)p : 0);   /* < 5 h */
    con_kv("uac_underruns", (int32_t)uac.underruns);
    con_kv("uac_overruns", (int32_t)uac.overruns);
    con_kv("uac_missed", (int32_t)uac.missed);
    con_kv("uac_stalls", (int32_t)uac.stalls);
    con_kv("uac_adj_up", (int32_t)uac.adj_up);
    con_kv("uac_adj_down", (int32_t)uac.adj_down);
    con_kv("uac_fill", (int32_t)uac.fill_min);
    con_kv("uac_fill_lo", uac.fill_lo == 0xFFFFFFFFu ? -1 : (int32_t)uac.fill_lo);
    con_kv("uac_fill_hi", (int32_t)uac.fill_hi);
}
#endif

static void con_status(void)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    con_puts("felucca ");
    con_puts(FELUCCA_VERSION);
    con_puts("\r\n");
    con_kv("uptime_ms", (int32_t)fm1_ms);
    con_kv("cpu_pct", (int32_t)(song.cpu_q8 * 100u / 256u));
    con_kv("audio_max_us", (int32_t)felucca_dbg.max_us);
    con_kv("audio_late", (int32_t)felucca_dbg.late);
    con_kv("voices_shed", (int32_t)shed_count);
    con_kv("audio_lost", (int32_t)audio_lost);         /* (1.2.1-GW) halves never rendered (a click each): a render > ~2 halves */
    con_kv("voices_given_up", (int32_t)voice_kills);
    {   /* (FASE 2 de esta ronda) PER PART: taken / refused. The total above says the pool was short; this says
         * which part paid for it and which one went silent, which is the question a session with five tracks
         * asks. One line, six fields, printed from the main loop -- the render path pays nothing for it. */
        uint32_t p;
        con_puts("voices_by_part ");
        for (p = 0; p < NPART; p++) {
            con_puts(p ? "," : "");
            con_puts("t");
            con_dec((int32_t)(p + 1u));
            con_putc('=');
            con_dec((int32_t)vpart_taken[p]);
            con_putc('/');
            con_dec((int32_t)vpart_denied[p]);
        }
        con_puts("\r\n");
    }
    con_puts("cpu2 ");                                  /* (0.6.72) the second core (fx.c mc_status) */
    con_puts(mc_status());
    con_puts("\r\n");
    con_kv("cpu2_jobs", (int32_t)mc_jobs);              /* blocks it rendered parts in */
    con_kv("cpu2_tracks", (int32_t)mc_mask_last);       /* the last block's, a bit a track */
#if FELUCCA_DUAL_CORE
    con_kv("cpu2_wait_max_us", (int32_t)(fm1_mc_max_ticks / 24u));   /* the longest core 0 waited for it */
    con_kv("cpu2_job_us", (int32_t)fm1_mc_job_us());                 /* (QG-1 v1.5) its last job, its own stamp */
#endif
    con_kv("fx_trips", (int32_t)fx_trips);              /* (0.6.76) the buses muted and reset, out of range (fx_trip) */
    con_kv("track", (int32_t)song.sel + 1);
    con_kv("batt_raw", song.batt_raw);
    con_puts("engine ");
    con_puts(e->name);
    con_puts("\r\n");
    con_puts("preset ");
    con_puts(TSEL->preset < e->npresets ? PRN_OFS(e, TSEL->preset) : "-");
    con_puts("\r\n");
    con_kv("bpm", song.g[G_BPM]);
    con_kv("playing", song.playing);
    con_kv("boots", (int32_t)felucca_dbg.boots);
    con_kv("lcd_timeouts", (int32_t)fm1_lcd_timeouts);   /* (1.4.7) a pixel transfer that ran past its bound */
    con_kv("lcd_off", 0);                               /* (v2.24.0) fixed at the top slice: the row the UI's row 0 lands on */
    con_kv("usb_resets", (int32_t)usb.resets);
    con_kv("usb_sof", (int32_t)usb.sof_seen);
    con_kv("usb_suspends", (int32_t)usb.suspends);
    con_kv("usb_retries", (int32_t)usb.retries);
    con_kv("usb_frame", (int32_t)usb.frame);
    con_kv("usb_frame_stalls", (int32_t)usb.frame_stalls);
    con_kv("usb_max_gap_polls", (int32_t)usb.max_gap);
    con_kv("midi_rx_pkts", (int32_t)usb.rx_pkts);
    con_kv("midi_tx_pkts", (int32_t)usb.tx_pkts);
#if FELUCCA_UAC
    con_uac();
#endif
    con_kv("uart_enabled", FELUCCA_UART);
#if FELUCCA_UART
    con_kv("uart_rx_bytes", (int32_t)um.bytes);
    con_kv("uart_rx_msgs", (int32_t)um.msgs);
    con_kv("uart_rx_drops", (int32_t)um.drops);
#endif
#if FELUCCA_FLASH
    con_kv("flash", flash_ok);
#endif
}

/* (FASE 7) THE PERF LOG, what a host plots by screen and by song. One CSV line per interview:
 *
 *   perf,ms,halves,late,shed,t5_nested,max_us,last_us,cpu_q8,ui_frames,in_audio,stage,page,home,song
 *
 * The counters are absolute since boot (felucca_dbg lives in .noinit), so the host differentiates halves, late,
 * shed and ui_frames to get rates and keeps nothing of its own. `perf` prints one line, `perf on [ms]` prints one
 * every interval (250 ms by default) until `perf off`, and cdc_task paces it from the main loop: the audio ISR
 * pays nothing for this, which is the point -- a log that changes what it measures is not a measurement. */
static struct { uint8_t on; uint32_t interval, t0; } perf = { 0, 250u, 0 };

#define PERF_MIN_MS 20u                                 /* below this the line costs more than it can show */

static void con_perf_csv(void)
{
    con_puts("perf,");
    con_dec((int32_t)fm1_ms);
    con_putc(',');
    con_dec((int32_t)felucca_dbg.halves);
    con_putc(',');
    con_dec((int32_t)felucca_dbg.late);
    con_putc(',');
    con_dec((int32_t)shed_count);
    con_putc(',');
    con_dec((int32_t)t5_nested_ticks);                  /* TIMER4 ticks TIMER5 spent nested in the last half */
    con_putc(',');
    con_dec((int32_t)felucca_dbg.max_us);               /* the worst half since boot */
    con_putc(',');
    con_dec((int32_t)felucca_dbg.last_us);
    con_putc(',');
    con_dec((int32_t)felucca_dbg.cpu_q8);               /* Q8: 256 = a whole half spent rendering */
    con_putc(',');
    con_dec((int32_t)felucca_dbg.ui_frames);
    con_putc(',');
    con_dec((int32_t)felucca_dbg.in_audio);             /* 1 while the render has not returned: a nested IRQ */
    con_putc(',');
    con_dec((int32_t)felucca_dbg.stage);
    con_putc(',');
    con_dec((int32_t)felucca_dbg.page);
    con_putc(',');
    con_dec((int32_t)felucca_dbg.home);
    con_putc(',');
    con_dec((int32_t)song_cur);                         /* song_chain.c: the song whose sections proj_slot holds */
    con_puts("\r\n");
}

static void con_dbg(void)
{
    const uint32_t *w = (const uint32_t *)&felucca_dbg;
    static const char *const NAMES[] = {"magic", "halves", "max_us", "nested", "in_audio", "late",
                                        "timer_irqs", "ui_frames", "last_us", "cpu_q8", "boots",
                                        "stage", "page", "home", "prev_stage", "prev_page",
                                        "prev_home", "prev_rst", "prev_frames", "gx", "loop_ms", "loop_halves",
                                        "prev_in_audio"};
    uint32_t i;
    for (i = 0; i < sizeof NAMES / sizeof NAMES[0] && i < sizeof felucca_dbg / 4u; i++)
        con_kx(NAMES[i], w[i]);
#if FELUCCA_UAC
    con_uac();
#endif
}

/* input scan (hal/fm1_input.h fm1_in_stat) since the last `inp`, then cleared: tick gaps (= LED
 * on-time of a column), per-column LED share in 1/1000, the tick cost, the dim pulse (its average width and the
 * bits of the 595 shift it spans), encoder transitions */
static void con_inp(void)
{
    static uint32_t t_last;
    uint32_t now = fm1_ticks(), win = now - t_last, i, k;
    uint32_t win_us = win / FM1_TICKS_PER_US;
    t_last = now;
    con_kv("window_ms", (int32_t)(win_us / 1000u));
    con_kv("ticks_per_s", (int32_t)(win_us >= 1000u ? fm1_in_stat.ticks * 1000u / (win_us / 1000u) : 0u));
    con_kv("gap_max_us", (int32_t)(fm1_in_stat.gap_max / FM1_TICKS_PER_US));
    con_puts("gap_hist <.15 .3 .6 1.2 2.4 4.8 9.6 more ms:");
    for (i = 0; i < FM1_GAP_BINS; i++) {
        con_putc(' ');
        con_dec((int32_t)fm1_in_stat.gap_hist[i]);
    }
    con_puts("\r\n");
    con_kv("tick_cost_avg_ns", (int32_t)(fm1_in_stat.ticks ? fm1_in_stat.cost_sum / fm1_in_stat.ticks * 1000u / FM1_TICKS_PER_US : 0u));
    con_kv("tick_cost_max_us", (int32_t)(fm1_in_stat.cost_max / FM1_TICKS_PER_US));
    con_kv("tick_cpu_permille", (int32_t)(win >= 1000u ? fm1_in_stat.cost_sum / (win / 1000u) : 0u));
    con_kv("dim_pulse_ns", (int32_t)(fm1_in_stat.dim_n ? fm1_in_stat.dim_sum / fm1_in_stat.dim_n * 1000u / FM1_TICKS_PER_US : 0u));
    con_kv("dim_bits", (int32_t)fm1__dim_k);
    con_puts("led_on_permille:");
    for (i = 0; i < FM1_NCOL; i++) {
        con_putc(' ');
        con_dec((int32_t)(win >= 1000u ? fm1_in_stat.on[i] / (win / 1000u) : 0u));
    }
    con_puts("\r\nled_on_max_us:");
    for (i = 0; i < FM1_NCOL; i++) {
        con_putc(' ');
        con_dec((int32_t)(fm1_in_stat.on_max[i] / FM1_TICKS_PER_US));
    }
    con_puts("\r\nenc moves/lost/detent state:");
    for (k = 0; k < FM1_NENC; k++) {
        con_putc(' ');
        con_dec((int32_t)fm1_in_stat.enc_moves[k]);
        con_putc('/');
        con_dec((int32_t)fm1_in_stat.enc_lost[k]);
        con_putc('/');
        con_dec(fm1_in.enc_rest[k]);
    }
    con_puts("\r\n");
    {   /* note keys, from the first scan that saw the contact (us): debounced press, note-on, DAC out */
        uint32_t n = fm1_in_stat.press_n, m = fm1_in_stat.kb_n;
        con_kv("key_presses", (int32_t)n);
        con_kv("key_press_avg_us", (int32_t)(n ? fm1_in_stat.press_sum / n / FM1_TICKS_PER_US : 0u));
        con_kv("key_press_max_us", (int32_t)(fm1_in_stat.press_max / FM1_TICKS_PER_US));
        con_kv("key_notes", (int32_t)m);
        con_kv("key_noteon_avg_us", (int32_t)(m ? fm1_in_stat.kb_sum / m / FM1_TICKS_PER_US : 0u));
        con_kv("key_noteon_max_us", (int32_t)(fm1_in_stat.kb_max / FM1_TICKS_PER_US));
        con_kv("key_dac_avg_us", (int32_t)(m ? fm1_in_stat.dac_sum / m / FM1_TICKS_PER_US : 0u));
        con_kv("key_dac_max_us", (int32_t)(fm1_in_stat.dac_max / FM1_TICKS_PER_US));
    }
    con_kv("timer_irqs", (int32_t)felucca_dbg.timer_irqs);
    con_kv("nested", (int32_t)felucca_dbg.nested);
    {
        uint32_t k2 = fm1__lock();
        memset((void *)&fm1_in_stat.gap_max, 0, sizeof fm1_in_stat - sizeof fm1_in_stat.last);
        fm1__unlock(k2);
    }
}

/* (FASE 3/9) `crash`: the cause in words, then the last four records (faults and watchdog hangs) in
 * crash_info.h's decoding -- the same names the red screen shows, so a report typed here explains it. */
static void con_crash_one(const fm1_crash_t *c)
{
    if (c->vec == 0xFFFFFFFFu) {
        /* (v3.5.18) WHO STOPPED IS ON THE RED SCREEN, NOT HERE. The two numbers and their text cost this module more
         * than it has (core + unattributed failed its cap by 32 B); the record still carries the four words in
         * etm[0..3], so nothing is lost from a real run. */
        con_puts("HANG (WDT)");
    } else {
        con_puts("FAULT ");
        con_puts(cr_kind_name(cr_kind(c)));
        con_puts(" ");
        con_puts(cr_vec_name(c->vec));
    }
    con_puts(" pc="); con_hex(c->pc, 8);
    /* (v3.5.6) THE RAW WORD AND THE ADDRESS IT NAMES, SIDE BY SIDE. Both real captures read an XIP address with
     * bit 23 set (crash_info.h cr_pc_norm): the red screen shows the address, so the console keeps the word
     * exactly as the register held it and adds the address only when the two differ. */
    if (cr_pc_flagged(c->pc)) {
        con_puts(" ->"); con_hex(cr_pc_norm(c->pc), 8);
    }
    /* (v3.5.18) THE NUMBER HERE, THE NAME ON THE SCREEN. Crash_info.h's cr_stage_name() was a second copy of the
     * switch inside this, the core module, and the module is over its cap; the red screen keeps the name (it is
     * what the owner photographs) and this line keeps the number and the meaning from cr_stage_name()'s own table. */
    con_puts(" stage="); con_dec((int32_t)c->stage);
    con_puts(" page="); con_dec((int32_t)c->page);
    con_puts(" stk="); con_dec((int32_t)c->stk_used);
    con_puts(" reset="); con_puts(cr_reset_name(c->reset));
    con_puts("\r\n");
    {   /* (FASE ADICIONAL 3) the breadcrumbs: the last four things asked before the fault. (FASE ADICIONAL 4)
         * AFTER A REBOOT this is the record of the run that ended: the live ring is empty and .noinit's copy is
         * what survives, printed as evtlast= so it cannot be mistaken for what is happening now. */
        int past = dbg_evt_n == 0u && dbg_evt_last_n() != 0u;
        const uint8_t *ring = past ? dbg_evt_past : dbg_evt_ring;
        uint32_t n = past ? dbg_evt_last_n() : dbg_evt_n, k;
        con_puts(past ? "  evtlast=" : "  evt="); con_dec((int32_t)n);
        for (k = 0; k < 4u; k++) {
            uint32_t q = n >= 4u ? n - 4u + k : k;
            con_puts(" "); con_puts(cr_evt_short(ring[q & 7u]));
        }
        con_puts("\r\n");
    }
}
static void con_crash(void)
{
    uint32_t i;
    if (fm1_crash.magic != FM1_CRASH_MAGIC) {
        con_puts("no crash record\r\n");
        return;
    }
    con_kv("count", (int32_t)fm1_crash.count);
    con_puts("cause "); con_puts(cr_kind_name(cr_kind(&fm1_crash)));
    con_puts(" "); con_puts(cr_vec_name(fm1_crash.vec)); con_puts("\r\n");
    con_kv("core", (int32_t)cr_core(&fm1_crash));
    con_kx("vec", fm1_crash.vec);
    con_kx("pc", fm1_crash.pc);
    con_kx("rets", fm1_crash.rets);
    con_kx("emu", fm1_crash.emu);
    con_kx("dbg", fm1_crash.dbg);
    con_kx("sp", fm1_crash.sp);
    con_kx("psr", fm1_crash.psr);
    con_kv("uptime_ms", (int32_t)fm1_crash.uptime_ms);
    con_kv("early", (int32_t)fm1_crash.early);
    con_kv("stage", (int32_t)fm1_crash.stage);
    con_kv("page", (int32_t)fm1_crash.page);
    con_kv("nested", (int32_t)fm1_crash.nested);
    con_kv("stk_used", (int32_t)fm1_crash.stk_used);
    con_kx("etm0", fm1_crash.etm[0]);
    con_kx("etm1", fm1_crash.etm[1]);
    con_kx("etm2", fm1_crash.etm[2]);
    con_kx("etm3", fm1_crash.etm[3]);
    con_puts("log:\r\n");
    for (i = 0; i < FM1_CRASH_LOG; i++) {
        const fm1_crash_t *c = &fm1_crash_log[i];
        if (c->magic != FM1_CRASH_MAGIC)
            continue;
        con_puts("  ");
        con_dec((int32_t)i);
        con_putc(' ');
        con_crash_one(c);
    }
}

/* (1.4.6) MEM: the budgets ./build.sh prints, read from the linker's own symbols. This is the one part of the
 * memory work that a host cannot answer for a unit: with this command the owner can type `mem` on an FM-1 and see
 * the same .data+.bss figure the CI build reports, plus the windows the build only prints (LOWBUF, the stacks).
 * Class: the linker's map, not a measurement -- nothing here says how much of a stack is USED.
 * (1.4.7) `mem` prints `used/limit` per window: ram, lowbuf, pool. */
extern uint32_t _bss_end[], _low_start[], _low_end[], _pool_start[], _pool_end[];   /* main.c's, same types */
extern uint8_t _c1_stack_hi[];                    /* hal/fm1_multicore.h */
extern char _ustack_lo[], _sstack_top[];          /* hal/fm1_guard.h (char: its own) */
#define MEM_RAM_LO   0x01C08000u
#define MEM_RAM_LIMIT 98304u
#define MEM_LOW_HI   0x01C08000u
#define MEM_POOL_HI  0x01C70000u
/* (1.4.7) `used/limit` a line, which is the two figures the six `con_kv` pairs printed (free is the subtraction)
 * with a third of the rodata: the keys were 62 B of XIP for the six calls, and the image has no slack. */
static void con_pair(const char *k, uint32_t used, uint32_t limit)
{
    con_puts(k);
    con_dec((int32_t)used);
    con_putc('/');
    con_dec((int32_t)limit);
    con_puts("\r\n");
}

/* (FASE 3/9) `stack`: what each stack has really used since the boot paint (hal/fm1_stack.h). The `mem`
 * command prints the sizes from the linker; this one the water mark, which no map can give. */
static void con_stack(void)
{
    uint32_t u, us, s, ss;
    fm1_stk_report(&u, &us, &s, &ss);
    con_pair("ustack ", u, us);
    con_pair("sstack ", s, ss);
    if (ss && s * 100u / ss >= 90u)
        con_puts("WARNING: supervisor stack 90% used or more\r\n");
    if (us && u * 100u / us >= 90u)
        con_puts("WARNING: user stack 90% used or more\r\n");
}

static void con_mem(void)
{
    con_pair("ram ", (uint32_t)_bss_end - MEM_RAM_LO, MEM_RAM_LIMIT);
    con_pair("lowbuf ", (uint32_t)_low_end - (uint32_t)_low_start, MEM_LOW_HI - MEM_RAM_LO);
    con_pair("pool ", (uint32_t)_c1_stack_hi - (uint32_t)_pool_start, MEM_POOL_HI - (uint32_t)_pool_start);
    /* the second figure of `pool` is the whole window from .pool's start, its second core's stacks included */
}

static void con_params(void)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        con_dec((int32_t)i);
        con_putc('=');
        con_dec(TSEL->p[i]);
        con_puts(i % 8u == 7u || i + 1u == P_COUNT ? "\r\n" : " ");
    }
}

static void con_exec(const char *p)
{
    if (con_word(&p, "help") || con_word(&p, "?"))
        con_puts("status dbg inp perf [on MS|off] crash mem params off N memr ADDR [LEN] flr OFF [LEN] uboot yes\r\n");
    else if (con_word(&p, "status"))
        con_status();
    else if (con_word(&p, "dbg"))
        con_dbg();
    else if (con_word(&p, "perf")) {              /* (FASE 7) the log the host plots: one line, or one every MS */
        int ok = 0;
        if (con_word(&p, "on")) {
            uint32_t v = con_num(&p, &ok);
            perf.interval = (ok && v >= PERF_MIN_MS) ? v : 250u;
            perf.t0 = fm1_ms;
            perf.on = 1;
            con_kv("perf_ms", (int32_t)perf.interval);
        } else if (con_word(&p, "off")) {
            perf.on = 0;
            con_kv("perf_on", 0);
        } else
            con_perf_csv();
    }
    else if (con_word(&p, "crash"))
        con_crash();
    else if (con_word(&p, "inp"))
        con_inp();
    else if (con_word(&p, "stack"))               /* (FASE 3/9) the water mark, not the size */
        con_stack();
    else if (con_word(&p, "mem"))
        con_mem();
    else if (con_word(&p, "params"))
        con_params();
    else if (con_word(&p, "off"))                /* (v2.24.0) read-only: the panel is the top slice, always. It used
                                                 * to set the other one (1.4.8/1.4.11, MENU > EXTRA > PANEL Y); the
                                                 * report stays for maintenance, the setter does not. */
        con_kv("off", 0);
    else if (con_word(&p, "memr"))
        con_memr(p);
#if FELUCCA_FLASH
    else if (con_word(&p, "flr"))
        con_flr(p);
#endif
    else if (con_word(&p, "uboot")) {
        if (con_word(&p, "yes")) {
            con_puts("entering UBOOT\r\n");
            usb.uboot_req = 1;                         /* main loop: same path as the SysEx key */
        } else {
            con_puts("type 'uboot yes'\r\n");
        }
    } else if (*p)
        con_puts("? (help)\r\n");
}

static void cdc_task(void)                              /* main loop */
{
    if (cdc.dtr && !con.dtr_seen) {
        con_puts("\r\nFelucca ");
        con_puts(FELUCCA_VERSION);
        con_puts(" console - 'help'\r\n> ");
    }
    con.dtr_seen = cdc.dtr;
    while (ci_r != ci_w) {
        char c;
        RING_PUBLISH();                                /* usb_poll (producer) can preempt us */
        c = (char)cdc_in[ci_r % CI_N];
        RING_PUBLISH();
        ci_r++;
        if (c == '\r' || c == '\n') {
            if (c == '\n' && con.len == 0)
                continue;                              /* the LF of a CR LF */
            con_puts("\r\n");
            con.line[con.len] = 0;
            con.stalled = 0;
            con_exec(con.line);
            con.len = 0;
            con_puts("> ");
        } else if (c == 0x7F || c == 0x08) {
            if (con.len) {
                con.len--;
                con_puts("\b \b");
            }
        } else if (c >= ' ' && c < 0x7F && con.len + 1u < CON_LINE) {
            con.line[con.len++] = c;
            con_putc(c);
        }
    }
    if (perf.on && cdc.dtr && (uint32_t)(fm1_ms - perf.t0) >= perf.interval) {   /* (FASE 7) the perf log */
        perf.t0 = fm1_ms;
        con_perf_csv();
    }
}
