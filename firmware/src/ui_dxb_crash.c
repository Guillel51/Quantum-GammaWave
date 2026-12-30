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
/* (FASE 2/2 2026-12-24) THE BREADCRUMBS' ACCESSORS, MOVED FROM main.c. felucca_dbg is defined in audio.c, which
 * the unity build includes before this file; the record (hal/fm1_irq.h) and the red screen both read these. They
 * were charged to `core + unattributed` (60 410 / 60 400 B); the bytes are identical here, charged to the pages. */
uint32_t fm1_dbg_stage(void) { return felucca_dbg.stage; }
uint32_t fm1_dbg_page(void) { return felucca_dbg.page; }
uint32_t fm1_dbg_home(void) { return felucca_dbg.home; }
uint32_t fm1_dbg_gx(void) { return felucca_dbg.gx; }
void fm1_dbg_gx_set(uint32_t v) { felucca_dbg.gx = v; }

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
#define CR_HEX 0u
#define CR_DEC 1u
#define CR_BYTE 2u        /* (FASE 3 2026-12-22) two hex digits: the other core's fault count (0..15) and the audio's
                           * load peak (0..127) fit in a byte, and eight digits each pushed the last line's markers off
                           * the panel. One kind here costs less code than two writers did. */
#define CR_NA 3u          /* (FASE 2/3 P0 2026-12-30) "--": the field is not this incident's. A PART capture has no
                           * stage, page, pack, gx or stack-used word of its own (the tail did not run), so its rows
                           * carry the label and "--" instead of the previous run's number. One kind in the writer
                           * the rows already call, so the page keeps one path for FULL and PART. */
static char *af(char *d, const char *label, uint32_t v, uint32_t kind)
{
    d = ap(d, label);
    if (kind == CR_NA) {
        *d++ = '-'; *d++ = '-'; *d = 0;
        return d;
    }
    if (kind == CR_BYTE) {
        *d++ = "0123456789ABCDEF"[(v >> 4) & 15u];
        *d++ = "0123456789ABCDEF"[v & 15u];
        *d = 0;
        return d;
    }
    return kind == CR_DEC ? api(d, (int32_t)v) : apx(d, v);
}
/* (v3.4.5) ONE WAY TO DRAW A REPORT LINE, so the report pays for the call and not for seven arguments at every
 * line: every row printed the same box (0, y, 240, AF_S, the ink and the background) and each one carried its own
 * materialisation of those constants in `core + unattributed`, the module with the least room.
 * noinline on purpose: this is the crash page, drawn before a reset, so a call costs nothing and the shared body
 * is what buys the bytes (measured in the target build, not on the host). */
/* (v3.5.45) THE ROW CURSOR, AND WHY IT IS A VARIABLE AND NOT AN ARGUMENT. Every row of this page did the same two
 * things: `crl(b, y); y += 18u;`. Eleven of them meant eleven argument moves into an out-of-line call and ten
 * `y += 18u` at the call sites, in the module the report measured at 116 974 of 117 000 B (+26 free). The cursor is
 * one .bss word now, `crl` advances it, and a call site is `crl(b)`. The rows land at 28, 46, 64... exactly as before
 * (that is what the render sweep's crash frame and the page-bounds test check, not a claim here), and the page draws
 * the same eleven lines. `crash_page` resets it, so a second draw starts at the top. */
static uint32_t cr_y;
/* (FASE 6/10 2026-12-25) THE MARGIN WAS WRITTEN AND THE BUDGET SAID NO, MEASURED. The page drew every row at
 * x = 0 across the full 240 px, so the first glyph of every line sat on the panel's first pixel column while the
 * title was centred on the whole width; five pixels in and 232 across is the same eleven rows, the same words and
 * the same figures. It was written, rendered and looked at (build/shots/crash_margin.png), and the target build of
 * the tree that carried it measured the truth a constant cannot dodge: `graph (the pages)` 117 010 of 117 000 and
 * `ui (the rest)` 132 804 of 132 800, both over their caps, for a change of two immediates -- the code generator
 * spends those bytes somewhere else in the two modules, and where it spends them is not something a comment can
 * promise. 26 B are not in this tree today; the margin waits for the module split (docs/FASE8_AUDITORIA). The rows
 * are drawn exactly as before until then, and tests/crash_stability_test.py still holds them inside the panel. */
#define CR_MX 0u
#define CR_MW 240u
static void crl(char *b) __attribute__((noinline));
static void crl(char *b)
{
    draw_text_line(CR_MX, cr_y, CR_MW, &AF_S, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    cr_y += 18u;
}
/* (2026-12-13) ONE PAGE, NOT TWO. The second page (BRANCH TRACE: the four ETM windows, PC/RETS, PAGE/HOME,
 * PSR/ICFG and the last four breadcrumbs) is gone. `core + unattributed` keeps 80 B of its cap and this is the
 * most expensive screen in the module; the reset already prints nothing else, and the same post-mortem survives
 * where it is read: `crash` on the console prints the cause, the vector, the stack and the evt ring from
 * crash_info.h (console.c, con_crash), and tests/crash_trace_test.c checks that ring on the host. What the unit
 * loses is the second photo, not the data. */
/* (FASE CRASH 4/1 2026-12-24) THE RECORD'S FLAGS AS ONE TEXT, DEFINED HERE BECAUSE THIS IS ITS ONLY READER. It was
 * born in main.c when the page's own nested ternary grew too big for `graph (the pages)` (v3.5.43), and it stayed
 * there after FASE 10 moved the page back: 76 B of `core + unattributed`, the module the gate reports over its cap,
 * for a function called from this file alone. A writer goes with its reader. Same words, same order, no new bytes:
 * 2ND = a second fault kept the first record, PART = the capture did not finish, SP^ = the fault arrived on the
 * supervisor stack (an ISR, or a fault inside the handler), SP! = the pointer was in neither stack. */
const char *fm1_crash_flag_text(uint32_t nested)
{
    if (nested & FM1_CR_USP_SUP)
        return (nested & FM1_CR_NESTED) ? " 2ND SP^" : " SP^";
    if (nested & FM1_CR_USP)
        return (nested & FM1_CR_NESTED) ? " 2ND SP!" : " SP!";
    if (nested & FM1_CR_NESTED)
        return " 2ND";
    return (nested & FM1_CR_FULL) ? "" : " PART";
}
static void crash_page(const fm1_crash_t *c)
{
    char b[64];
    char *d;
    uint32_t kind, full;
    const char *rn;
    /* (FASE 2/3 P0 2026-12-30) `full` ONCE: the rows below ask the same question, and a PART capture prints "--"
     * (CR_NA) or "?" (unknown page/engine/graph) for what only the tail writes, never the previous run's number. */
    full = cr_full(c);
    lcd_fill(0, 0, 240, 240, UI_CRASH_BG);            /* fixed, outside the palettes */
    /* (FASE 7 2026-12-10) THE REPORT SAYS WHICH BUILD DREW IT. The 2026-12-10 fault could not be resolved against
     * any ELF: the addresses fell between instructions of the one CI built, so the firmware on the unit was not that
     * one, and there was no way to tell from the photo which one it was. FELUCCA_VERSION is already in the image (the
     * splash prints it), so naming it here costs one ap() and no new string: the title of page 1 now carries it, and
     * `crash` on the console prints the same title. */
    d = ap(b, "CRASH " FELUCCA_VERSION);
    draw_text_line(CR_MX, 4, CR_MW, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 1);
    cr_y = 28u;
    {
        /* (v3.4.13) A WATCHDOG RESET IS A HANG, NAMED BY cr_kind() ITSELF (crash_info.h CR_K_HANG), so the page
         * has one line here and the console says the same word. */
        kind = cr_kind(c);                            /* read once: the hang row below asks the same question */
        /* (FASE 3/3 2026-12-25) ONE CALL SITE FOR THE RESET'S NAME: the CAUSE row and the ID row print the same
         * word. A second call made it out-of-line and the target build of 86e8b188 charged 90 B for it. */
        rn = cr_reset_name(c->reset);
        /* (FASE 10b 2026-12-25) WHICH STOP, AND THE HANG IS NOT ONLY THE WATCHDOG. main.c writes the ambient record
         * for four resets now (CR_RST_AMBIENT: the watchdog, VDDIO, VCM and 1.2 V), all with vec 0xFFFFFFFF, so
         * `cr_kind` answers CR_K_HANG for the four of them and "HANG (WDT)" would name a watchdog for a rail that
         * dipped. For the three supply bits the row says the reset's own name -- VDDIO LOW, VCM, 1V2 -- which is what
         * the boot recorded; the watchdog keeps its word. A fault's record is untouched: it has bits and its CAUSE is
         * the violation. ONE CALL, TWO ROWS: `cr_reset_name` was called only by the ID row and the compiler inlined it
         * there; a second call site made it an out-of-line function of its own, and the target build of 86e8b188
         * measured it (`cr_reset_name` 0 -> 90 B, `crash_show` -48, `core + unattributed` 60 470 of 60 400). The name
         * is computed once here and both rows print it, so the chain stays inlined and the row costs its compare. */
        d = ap(b, "CAUSE ");
        /* (FASE 1/7 2026-12-26) THE STOP'S NAME, FOR EVERY STOP. The row named the class for the watchdog and the
         * stop only for the three rails, so a unit that stopped at the watchdog read `CAUSE HANG (WDT)` while a rail
         * read `CAUSE VDDIO LOW`: two vocabularies on one row. This is the four bytes §20 of
         * docs/MASTER_CRASH_RECOVERY.md left pending, and they came out of THIS module: the `!(c->reset & CR_RST_WDT)`
         * test is gone, so the row is a compare and two loads of the name already computed above (`rn`) instead of a
         * second test plus the CR_RST_WDT constant. The watchdog now reads `CAUSE WATCHDOG`, the three rails keep
         * their word, and a fault keeps the violation it carries. Nothing is invented: the word is the ID row's own
         * (`rn`), printed two lines below, so the two rows cannot disagree. tests/crash_reset_test.c holds the four
         * words and that the CAUSE row is the ID row's. */
        ap(d, (kind == CR_K_HANG) ? rn : cr_kind_name(kind));
        crl(b);
        /* (FASE CRASH 3 2026-12-24) THE VECTOR IS PRINTED AS IT WAS STORED. The row cut `vec` to eight bits, so the
         * hang record -- 0xFFFFFFFF, no vector at all -- drew `VEC 000000FF`, a number no interrupt controller has, and
         * v3.5.55 had to add the name below to undo the lie. One word, no mask: a hang reads `VEC FFFFFFFF NO VECTOR`
         * and an attached source still reads its own number, because every real vector is below 128. The mask was the
         * last place the page invented a value; it costs nothing to remove. */
        d = af(b, "VEC ", c->vec, CR_HEX); d = ap(d, " "); ap(d, cr_vec_name(c->vec));
        crl(b);
        /* (v3.5.18) the step by name: a number that is 1, 2 or 9 for a whole frame names nothing to the owner
         * reading a photo of this screen */
        d = af(b, "CORE ", cr_core(c), CR_DEC); d = ap(d, " ");
        ap(d, full ? cr_stage_name(c->stage) : "--");
        {   /* (v3.5.12) a page out of the table reads as ? and not as a number that names nothing */
            uint32_t pv = cr_page_ok(c->page, (uint32_t)(sizeof PAGES / sizeof PAGES[0]));
            d = ap(d, "  PAGE "); d = crid(d, full ? pv : CR_ID_UNKNOWN);
        }
        crl(b);
        /* (v3.5.18) A HANG SAYS WHO STOPPED. On a fault the line above names the step and this one is skipped: a
         * fault has a PC and a cause, a hang has neither and needs the two heartbeats to be read at all. */
        if (kind == CR_K_HANG) {
            d = af(b, "LOOP ", c->etm[0], CR_DEC);
            d = af(d, "ms AUD+", cr_hang_audio_after(c->etm[1], c->etm[2]), CR_DEC);
            /* (FASE CRASH 2/2) THE NUMBER ALONE READ AS THE WRONG FACT. Three halves is two milliseconds: the audio
             * did not outlive the loop, it stopped with it. The word goes where the doubt was. */
            d = ap(d, cr_hang_audio_kept(c->etm[1], c->etm[2]) ? (c->etm[3] ? " IN ISR" : "") : " TOGETHER");
            crl(b);
        }
        d = af(b, "PC   ", cr_pc_norm(c->pc), CR_HEX);   /* (v3.5.6) the flag bit reads as the address it came from */ d = ap(d, " "); ap(d, cr_pc_region(c->pc));
        crl(b);
        af(b, "RETS ", c->rets, CR_HEX);
        crl(b);
        /* (FASE 1b) THE INTERRUPTED CODE'S SP, not the handler's frame base: the record keeps both, the page shows the
         * one that can be compared with the trace. 0x01C7BFFC (the handler) is no longer printed as if it were the
         * fault's stack. Same call, no new bytes. */
        d = af(b, "SP   ", c->usp, CR_HEX);
        {   /* (FASE 5/5 2026-12-28) THE FAMILY cr_family() NAMES, IN WORDS, WHERE THE BARE /IRQ MARK WAS. The mark says
             * "interrupts were masked"; the family says WHICH stop that was, and it is the call the console and
             * tests/hang_family_test.c already use, so the page cannot disagree with them. It rides the SP row because
             * the page has no row left (eleven rows end at y 224 of 240, and crash_stability counts them) and the row
             * has the width: `SP 01C7BFFC CHIP DETENIDO` is 209 of 240 px in AF_S, measured from AF_S_ADV. A family the
             * record does not support prints nothing, exactly as cr_family() answers. */
            uint32_t fam = cr_family(c);
            if (fam) ap(d, fam == CR_FAM_MASK ? " MASCARA" : " CHIP DETENIDO");
        }
        crl(b);
        /* (v3.4.13) THE INCIDENT'S ID, ON THE LINE THE RESET ALREADY HAD: one line fewer in the tightest module,
         * and the two facts belong together -- this run, ended by this reset. */
        d = af(b, "ID ", cr_incident(c), CR_HEX); d = ap(d, " "); ap(d, rn);
        /* (FASE CRASH 3/3 2026-12-24) WHICH FAMILY STOPPED IT, ON THE LINE THAT ALREADY CARRIES THE RESET. The page has
         * no row left for a new one (crash_stability counts its rows), and two short suffixes are enough: /XIP says the
         * run died with the flash window open -- no instruction of the image could be fetched -- and /IRQ says
         * interrupts were masked at that instant. A third family (a clock or supply that stopped the chip) reads as
         * neither. */
        if (c->nested & FM1_CR_INFLASH) ap(d, " /XIP");   /* (/IRQ became MASCARA on the SP row: one fact, one word) */
        crl(b);
        /* (FASE 2/3 P0 2026-12-30) A PART CAPTURE DOES NOT PRINT THE TAIL'S FIELDS AS ITS OWN. `stk_used`, the packed
         * icfg (ENG/AUD/C1/PK) and `gx` are written by fm1_fault_tail only; without FULL they hold the run before's
         * words (the v3.6.17 photo read "STK 1008568733 ENG 11 AUD 79" and "GR 22 H 51 L 2" from another incident).
         * They read "--" (not available) instead, the same words on every PART capture. */
        d = af(b, "STK ", c->stk_used, full ? CR_DEC : CR_NA);
        d = ap(d, " ENG "); d = crid(d, full ? cr_eng_ok(cr_ic_eng(c->icfg)) : CR_ID_UNKNOWN);
        d = af(d, " AUD ", cr_ic_lost(c->icfg), full ? CR_DEC : CR_NA);
        crl(b);
        /* (v3.5.11) WHICH DRAWING WAS RUNNING. PAGE alone could not answer it: the restored project's page was 68
         * and the fault landed inside the graph, with nothing to say which entry of the dispatch table had been
         * taken. GR is that entry, H the height it was handed (px) and L the strip mode; one word, written by
         * draw_graph where it branches (fm1_dbg_gx in audio.c). */
        d = ap(b, "GR   "); d = crid(d, full ? cr_gx_id(c->gx) : CR_ID_UNKNOWN);
        d = af(d, " H ", cr_gx_h(c->gx), full ? CR_DEC : CR_NA);
        d = af(d, " L ", cr_gx_kind(c->gx), full ? CR_DEC : CR_NA);
        crl(b);
        /* (v3.5.36) THE TWO RAW WORDS THE CAUSE IS DERIVED FROM. `CAUSE` is the name cr_kind() built out of the debug
         * unit's words, and that derived name is exactly what open fault #113 could not check from a photo: the report
         * said "PC OUT OF RANGE" while the record's own bits were never on screen. Both words are already in the
         * record, so this row costs two writes and no new state, and the next photo can be decoded against fm1_irq.h
         * by hand. It is the eleventh row, inside the 7..12 the bounds test allows. It fits because app.ld moved
         * RAMTEXT's start up 1 024 B: reach went 8 244 -> 9 268 before this row and 9 212 after it, floor 8 192. */
        d = af(b, "EMU ", c->emu, CR_HEX); af(d, " DBG ", c->dbg, CR_HEX);   /* (v3.5.37) two call sites, not four:
                                                       * the v3.5.36 row built the buffer by hand, and the target build
                                                       * put the module 6 B over its cap (117006 of 117000) */
        crl(b);                          /* the row takes its own line: without the step the last
                                                       * line below drew on top of it and the photo showed ten rows */
    }
    /* (FASE 1 2026-12-22) THE REST OF THE PACKED DIAGNOSTIC. Three of its six fields were written by fm1_dbg_pack() and
     * never shown: the second core's own fault count, the audio's load peak and whether the fault interrupted the
     * audio ISR. They cost no new state (the word is in the record) and they answer the two questions a photo cannot:
     * did the other core fall first, and was the sound the context. The last word of the line is the record's own
     * truth about itself: 2ND means this screen is a second fault and the first record was kept. */
    {
        d = af(b, "C1 ", cr_ic_c1(c->icfg), full ? CR_BYTE : CR_NA);
        d = af(d, " PK ", cr_ic_peak(c->icfg), full ? CR_BYTE : CR_NA);
        /* ISR context: in a FULL capture the packed in_audio bit (or the RAM block's ssp test); in a PART capture
         * INISR from ssp, because the tail's packed word is not this incident's. */
        if (full ? (cr_ic_in(c->icfg) || cr_in_isr(c)) : cr_in_isr(c))
            d = ap(d, " ISR");
        /* (FASE 3) the record's own verdict, one call: 2ND = a second fault kept the first record, SP! = the frame's sp
         * was outside the supervisor stack (both at once reads 2ND SP!) */
        /* (FASE 1 2026-12-23) AND WHETHER THE CAPTURE FINISHED. Without FULL the words the XIP tail writes are the
         * previous incident's or zero, so the page has to say it instead of printing them as this one's. The string
         * lives after _ecode; the compare is one test and the module had 14 B when this was written. */
        /* (v3.5.43) THE FLAGS' TEXT COMES FROM ANOTHER MODULE, AND THAT IS THE POINT. The chain that composed it here grew
         * when the interrupted SP got its class, and the target build put this module 10 B over its cap. The texts and
         * their tests now live in main.c (`core + unattributed`, 140 B free) behind one call, so this page is smaller than
         * it was before the feature. What it says does not change, and one false claim it used to make is gone: the old
         * chain prefixed 2ND whenever the SP flag was set, even with no second fault. */
        d = ap(d, fm1_crash_flag_text(c->nested));
        crl(b);
    }
}
/* (v3.5.47) THE SECOND PAGE IS BACK, AND IT COSTS THE PAGES' OWN MARGIN. It was cut on 2026-12-13 because
 * `graph (the pages)` had 80 B and the report needed them elsewhere; the 124 B that the DIST diagonal and the
 * MASTER EQ backdrop freed pay for it now. What page 1 cannot say and a photo needs:
 *   TR   the four words of the branch trace (etm[0..3]): where the run came from, which is what BUG #113 could
 *        not rebuild from pc, rets and a stack scan of a record that carried none.
 *   EV   the last four breadcrumbs: a preset, an engine, an FX model, a screen. They outlive the reset in
 *        .noinit, so this page is the same after `crash` on the console.
 *   UP   the uptime in ms and PSR: how long the run lasted and the flags at the fault.
 * Nothing is invented: a word the capture did not write reads as FULL says (page 1) and a code this build does not
 * know reads "---". */
static void crash_page2(const fm1_crash_t *c)
{
    char b[64];
    char *d;
    uint32_t i;
    lcd_fill(0, 0, 240, 240, UI_CRASH_BG);
    /* (v3.5.51) NO TITLE ON THIS PAGE. The word "TRACE" was drawn here through crl() and the panel's first rows
     * ate it: 38 B of ink nobody saw. The rows say what the page is. */
    cr_y = 28u;                                      /* (the rows page 1 starts at) */
    /* (FASE 2/3 P0 2026-12-30) A PART CAPTURE IS NOT A BRANCH TRACE. The RAM block writes etm[0] = *(usp),
     * etm[1] = rete (f[17]), etm[2] = retx (f[18]) and etm[3] = "STKT"; the tail, which would have replaced them
     * with FM1_ETM_PC(0..3), did not run, and `icfg` holds the raw SFC_CON the handler read (v3.6.19+; in an older
     * PART record it is the stale packed word). The same four rows get the labels of what the words are. */
    {   static const char *const lab[8] = { "TR ", "RE ", "RX ", "SF ", "TR ", "TR ", "TR ", "TR " };
        uint32_t full = cr_full(c);
        for (i = 0; i < 4u; i++) {
            uint32_t w = c->etm[i];
            if (!full && i == 3u)
                w = c->icfg;
            af(b, lab[(full ? 4u : 0u) + i], w, CR_HEX);
            crl(b);
        }
    }
    /* (FASE 3/3 2026-12-25) THE INCIDENT THIS ONE REPLACED, AND THE READER THAT KEEPS IT IN THE IMAGE. The pair is
     * written in main.c's watchdog branch; console.c also prints it, but the console is compiled out of the target
     * build, and an array whose only reader lives there is dropped with its stores (measured: the v3.5.59 ELF had no
     * fm1_cr_prev and no `prev_pc` string). This row is what makes it real on the unit, and the render sweep does not
     * walk page 2, so the pixel list does not move. A record with no predecessor prints nothing. */
    if (fm1_cr_prev[0]) {
        d = af(b, "PV ", fm1_cr_prev[0], CR_DEC);
        af(d, " ", fm1_cr_prev[1], CR_HEX);             /* its PC, same row: which incident, then where it stopped */
        crl(b);
    }
    /* (v3.5.51) THE CRUMBS ARE NOT PAID FOR YET. Measured on the target build with the row in (runs 51352672954
     * and 51356029889): `graph (the pages)` 117 102 and `voice + mod` 15 422, both over their caps, for a row that
     * costs 158 B and a window with 18. The names are already one table (cr_evt_short) and this page's title is
     * gone (38 B, ink the panel ate); the row itself needs a real cut in this module, and nothing is published
     * over a cap to get it. */
}
/* (v3.5.47) THE REPORT AS IT IS SHOWN: page 1, its hold, page 2, and the reset the caller does. The save is one
 * call in main.c where the page was, so `core + unattributed` (30 B free) pays nothing for the second page, and the
 * render sweep still draws page 1 alone: the pixel baseline does not move for a screen the sweep does not walk. */
static void crash_show(const fm1_crash_t *c)
{
    uint32_t k;
    crash_page(c);
    /* (FASE 3 2026-12-23) THE HOLD BETWEEN THE TWO PAGES IS FED, AS OTA'S FAILED SCREEN IS. This was one
     * fm1_delay_ms(2200) with no feed: 2.2 s added to whatever the fault's own path already spent, on the one
     * path where a watchdog reset loses the page the owner is reading. 2 200 ms is under the 8 s window alone,
     * but nothing fed in between, and tests/blocking_waits_test.py fails any delay of a second or more that no
     * feed surrounds. Twenty-two 100 ms steps with a feed each: the same 2 200 ms, and no unfed stretch longer
     * than 100 ms. */
    for (k = 0; k < 22u; k++) {
        fm1_delay_ms(100u);
        fm1_wdt_feed();
    }
    crash_page2(c);
}

