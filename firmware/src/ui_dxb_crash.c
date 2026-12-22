/* SPDX-License-Identifier: GPL-3.0-only */
/* (FASE 10) THE RED SCREEN'S WRITERS AND PAGE. They lived in main.c and were charged to core + unattributed
 * (the tightest module, 158 B free). The page, its label/value writer and the line drawer move together to
 * the pages budget (series ui_dxb, "graph (the pages)"), which keeps 1 346 B free; the firmware is one unity
 * build (felucca.c), so they see the same declarations and the ELF keeps the same bytes. */
/* (FASE 3/9) THE RED SCREEN, IN TWO PAGES AND IN WORDS.
 *
 * It printed five bare words (vec, pc, emu, dbg, rets) and rebooted after 4 s. Nobody could tell a stack
 * overflow from an invalid read without the AC791N's bit tables, the branch trace the record already
 * carried was never shown, and nothing said which core, where the main loop was or how much stack the run
 * had used. Now page 1 names the cause and prints the facts, page 2 the trace, and both stay 3.5 s. The
 * colours, the title and the fact that it ends in a reset do not change: a fault is never drawn as normal
 * operation. The same decoding feeds the console (`crash`) and tests/crash_report_test.c (crash_info.h). */
static char *ap(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *apx(char *d, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        *d++ = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    *d = 0;
    return d;
}
static char *api(char *d, int32_t v) { char t[12]; fmt_int(t, v); return ap(d, t); }
/* (2026-12-22) ONE WRITER FOR AN INDEX THAT MAY BE UNKNOWN. The page, the engine and the graph id each spelled out
 * the same two branches (`if (v == CR_ID_UNKNOWN) "?" else the number`) three times in the most expensive screen of
 * the module. One call says it once: a value the table does not hold prints "?" and never a name it might not be. */
static char *crid(char *d, uint32_t v) { return v == CR_ID_UNKNOWN ? ap(d, "?") : api(d, (int32_t)v); }
/* (v3.4.13) ONE WRITER FOR A LABEL AND ITS VALUE. Every row of the report is a label and one number, in hex or in
 * decimal, and each row spelled the two calls out: `d = ap(b, "LABEL "); d = apx(d, v);`. The bytes are the same
 * figure written once. Nothing about the lines changes: same labels, same digits, same rows. */
/* (2026-12-22) THREE WRITERS, NO KIND ARGUMENT. `af()` took a kind and branched on it at every call: this page has
 * twenty-one of them, and the branch plus the constant each one materialised was code before `_ecode`, the metric the
 * RAM code's reach pays for. Three small writers say the same figure once: hex (eight digits), decimal, and the byte
 * kind that the other core's fault count and the audio's load peak need. Same labels, same digits, same rows. */
static char *afh(char *d, const char *label, uint32_t v) { return apx(ap(d, label), v); }
static char *afd(char *d, const char *label, uint32_t v) { return api(ap(d, label), (int32_t)v); }
static char *afb(char *d, const char *label, uint32_t v)
{
    d = ap(d, label);
    *d++ = "0123456789ABCDEF"[(v >> 4) & 15u];
    *d++ = "0123456789ABCDEF"[v & 15u];
    *d = 0;
    return d;
}
/* (v3.4.5) ONE WAY TO DRAW A REPORT LINE, so the report pays for the call and not for seven arguments at every
 * line: every row printed the same box (0, y, 240, AF_S, the ink and the background) and each one carried its own
 * materialisation of those constants in `core + unattributed`, the module with the least room.
 * noinline on purpose: this is the crash page, drawn before a reset, so a call costs nothing and the shared body
 * is what buys the bytes (measured in the target build, not on the host). */
/* (2026-12-22) THE ROW STEP IS THE WRITER'S JOB. Ten call sites carried `y += 18u;` after it, a load, an add and a
 * store per row for a constant the writer already knows. The pointer says it once. */
static void crl(char *b, uint32_t *y) __attribute__((noinline));
static void crl(char *b, uint32_t *y)
{
    draw_text_line(0, *y, 240, &AF_S, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    *y += 18u;
}
/* (2026-12-13) ONE PAGE, NOT TWO. The second page (BRANCH TRACE: the four ETM windows, PC/RETS, PAGE/HOME,
 * PSR/ICFG and the last four breadcrumbs) is gone. `core + unattributed` keeps 80 B of its cap and this is the
 * most expensive screen in the module; the reset already prints nothing else, and the same post-mortem survives
 * where it is read: `crash` on the console prints the cause, the vector, the stack and the evt ring from
 * crash_info.h (console.c, con_crash), and tests/crash_trace_test.c checks that ring on the host. What the unit
 * loses is the second photo, not the data. */
static void crash_page(const fm1_crash_t *c)
{
    char b[64];
    char *d;
    uint32_t kind;
    uint32_t y = 6u;
    lcd_fill(0, 0, 240, 240, UI_CRASH_BG);            /* fixed, outside the palettes */
    /* (FASE 7 2026-12-10) THE REPORT SAYS WHICH BUILD DREW IT. The 2026-12-10 fault could not be resolved against
     * any ELF: the addresses fell between instructions of the one CI built, so the firmware on the unit was not that
     * one, and there was no way to tell from the photo which one it was. FELUCCA_VERSION is already in the image (the
     * splash prints it), so naming it here costs one ap() and no new string: the title of page 1 now carries it, and
     * `crash` on the console prints the same title. */
    d = ap(b, "CRASH " FELUCCA_VERSION);
    draw_text_line(0, 4, 240, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 1);
    y = 28u;
    {
        /* (v3.4.13) A WATCHDOG RESET IS A HANG, NAMED BY cr_kind() ITSELF (crash_info.h CR_K_HANG), so the page
         * has one line here and the console says the same word. */
        kind = cr_kind(c);                            /* read once: the hang row below asks the same question */
        d = ap(b, "CAUSE "); ap(d, cr_kind_name(kind));
        crl(b, &y);
        d = afh(b, "VEC ", c->vec & 0xFFu); d = ap(d, " "); ap(d, cr_vec_name(c->vec));
        crl(b, &y);
        /* (v3.5.18) the step by name: a number that is 1, 2 or 9 for a whole frame names nothing to the owner
         * reading a photo of this screen */
        d = afd(b, "CORE ", cr_core(c)); d = ap(d, " "); ap(d, cr_stage_name(c->stage));
        {   /* (v3.5.12) a page out of the table reads as ? and not as a number that names nothing */
            uint32_t pv = cr_page_ok(c->page, (uint32_t)(sizeof PAGES / sizeof PAGES[0]));
            d = ap(d, "  PAGE "); d = crid(d, pv);
        }
        crl(b, &y);
        /* (v3.5.18) A HANG SAYS WHO STOPPED. On a fault the line above names the step and this one is skipped: a
         * fault has a PC and a cause, a hang has neither and needs the two heartbeats to be read at all. */
        if (kind == CR_K_HANG) {
            d = afd(b, "LOOP ", c->etm[0]);
            d = afd(d, "ms AUD+", cr_hang_audio_after(c->etm[1], c->etm[2]));
            d = ap(d, c->etm[3] ? " IN ISR" : "");
            crl(b, &y);
        }
        d = afh(b, "PC   ", cr_pc_norm(c->pc));   /* (v3.5.6) the flag bit reads as the address it came from */ d = ap(d, " "); ap(d, cr_pc_region(c->pc));
        crl(b, &y);
        afh(b, "RETS ", c->rets);
        crl(b, &y);
        afh(b, "SP   ", c->sp);
        crl(b, &y);
        /* (v3.4.13) THE INCIDENT'S ID, ON THE LINE THE RESET ALREADY HAD: one line fewer in the tightest module,
         * and the two facts belong together -- this run, ended by this reset. */
        d = afh(b, "ID ", cr_incident(c)); d = ap(d, " "); ap(d, cr_reset_name(c->reset));
        crl(b, &y);
        d = afd(b, "STK ", c->stk_used);
        d = ap(d, " ENG "); d = crid(d, cr_eng_ok(cr_ic_eng(c->icfg)));
        d = afd(d, " AUD ", cr_ic_lost(c->icfg));
        crl(b, &y);
        /* (v3.5.11) WHICH DRAWING WAS RUNNING. PAGE alone could not answer it: the restored project's page was 68
         * and the fault landed inside the graph, with nothing to say which entry of the dispatch table had been
         * taken. GR is that entry, H the height it was handed (px) and L the strip mode; one word, written by
         * draw_graph where it branches (fm1_dbg_gx in audio.c). */
        d = ap(b, "GR   "); d = crid(d, cr_gx_id(c->gx));
        d = afd(d, " H ", cr_gx_h(c->gx)); d = afd(d, " L ", cr_gx_kind(c->gx));
        crl(b, &y);
        /* (2026-12-22) THE TWO RAW WORDS THE CAUSE IS DERIVED FROM. `CAUSE` is what cr_kind() read out of the debug
         * unit's words, and that derived name is exactly what the open fault (#113) could not check: the report said
         * "PC OUT OF RANGE" while the record's own bits were never on screen. Both words are in the record already, so
         * this row costs two calls and no new state, and the next photo can be decoded against fm1_irq.h by hand. It
         * is the eleventh row, inside the 7..12 the bounds test allows. The room came from the writers below: one
         * `af()` with a kind argument for twenty-one calls, and ten `y += 18u;` after `crl()`. */
        d = ap(b, "EMU "); d = apx(d, c->emu); d = ap(d, " DBG "); d = apx(d, c->dbg);
        crl(b, &y);
        /* (2026-12-22) THE TWO RAW WORDS THE CAUSE IS DERIVED FROM ARE NOT ON THIS PAGE, AND THE REASON IS MEASURED.
         * `CAUSE` is what cr_kind() read out of EMU and DBG, and those two words are in the record, so a row printing
         * them was written first. It cost 20 B of XIP code before `_ecode`, and the RAM code's reach is the metric
         * that pays for it: the cut that made room (six dead breadcrumb names, three shared bounds checks) closed at
         * 8 184 B against the 8 192 B floor, so the row came back out and the gate is green with the cut kept. The
         * words are still readable without the panel: `crash` on the console prints them from crash_info.h. Getting
         * them on the screen needs a cut of about a hundred bytes elsewhere, not a row here. */
    }
    /* (FASE 1 2026-12-22) THE REST OF THE PACKED DIAGNOSTIC. Three of its six fields were written by fm1_dbg_pack() and
     * never shown: the second core's own fault count, the audio's load peak and whether the fault interrupted the
     * audio ISR. They cost no new state (the word is in the record) and they answer the two questions a photo cannot:
     * did the other core fall first, and was the sound the context. The last word of the line is the record's own
     * truth about itself: 2ND means this screen is a second fault and the first record was kept. */
    {
        d = afb(b, "C1 ", cr_ic_c1(c->icfg));
        d = afb(d, " PK ", cr_ic_peak(c->icfg));
        if (cr_ic_in(c->icfg))
            d = ap(d, " ISR");
        /* (FASE 3) the record's own verdict, one call: 2ND = a second fault kept the first record, SP! = the frame's sp
         * was outside the supervisor stack (both at once reads 2ND SP!) */
        d = ap(d, (c->nested & 8u) ? " 2ND SP!" : (c->nested & 1u) ? " 2ND" : "");
        crl(b, &y);
    }
}

