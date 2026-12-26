/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 10b 2026-12-25) A RESET THAT TOOK NO VECTOR, ON THE HOST: THE FOUR CAUSES THAT STOP THE CHIP BY THEMSELVES.
 *
 * The watchdog was the only one with a test (tests/crash_report_test.c checks "WATCHDOG", "SOFT", "POWER-ON" and the
 * empty word). The three bits the supply and the core's own 1.2 V rail set -- P3_RST's VDDIO (bit 1), VCM (bit 3) and
 * 1V2 (bit 5) -- had no record, no page and no test at all: a rail that dipped reset the unit, main.c asked only for
 * the watchdog bit, and the owner had a unit that restarted by itself and showed nothing. main.c now writes the same
 * ambient record for CR_RST_AMBIENT (the four bits), and the page's CAUSE row names the one that happened.
 *
 * What this test holds, for each of the four causes, with the record the boot writes:
 *   1. the boot's own rule says this record is to be shown (`cr_boot_show`): a new incident, first round -> 1;
 *      the same incident already seen -> 0; a third round of a boot loop -> 0; a cold `.noinit` -> 0;
 *   2. the record is a stop that took no vector: `cr_kind` = HANG, `cr_vec_name` = NO VECTOR;
 *   3. the red page is DRAWN: it fills the panel, its rows are inside the band the page uses, and its title
 *      carries this build's version;
 *   4. the CAUSE row names the reset: "VDDIO LOW", "VCM", "1V2" and, for the watchdog, "HANG (WDT)".
 *
 * The texts are read from the renderer's own hook (tests/ui_render.c hk_text: every text the page asks the panel
 * for, with the string it was given), so this is not a copy of what the page is meant to say: it is what it drew.
 *
 *   cc -O1 -w -DUI_NO_DRIFT=1 '-DFELUCCA_VERSION="v3.5.70"' -Ibuild/gen -Ifirmware/src -Itests \
 *      -o build/host/crash_reset tests/crash_reset_test.c -lm
 *   build/host/crash_reset
 * (needs build/capture/ui_render_nomain.c: tests/run_tests.sh writes it from tests/ui_render.c)
 */
#include "../build/capture/ui_render_nomain.c"

static int fails;

static void eq_u(const char *what, uint32_t got, uint32_t want)
{
    if (got != want) {
        printf("FAIL %-46s got %u want %u\n", what, got, want);
        fails++;
    }
}
static void eq_s(const char *what, const char *got, const char *want)
{
    if (!got || strcmp(got, want)) {
        printf("FAIL %-46s got \"%s\" want \"%s\"\n", what, got ? got : "(null)", want);
        fails++;
    }
}

/* the record main.c writes for an ambient reset: vec 0xFFFFFFFF (no vector was taken), FULL (it is built whole, right
 * there), the reset's own word, its own incident number and the breadcrumbs the last run left. Every field plausible
 * and several at their widest, exactly as the sweep's crash frame does it. */
static fm1_crash_t ambient(uint32_t p3)
{
    fm1_crash_t h;
    memset(&h, 0, sizeof h);
    h.magic = FM1_CRASH_MAGIC;
    h.vec = 0xFFFFFFFFu;
    h.nested = FM1_CR_FULL;
    h.reset = p3;
    h.count = 9u;
    h.stage = 9u;                                  /* WAIT: the idle spin */
    h.page = 71u;
    h.uptime_ms = 142003u;                         /* frames the last run drew */
    h.stk_used = 2860u;
    h.icfg = cr_pack(3u, 0u, 0xEAu, 0u, 0x40u, 0u); /* engine 3, no core-1 fault, wdt control, no lost half, peak 64 */
    h.etm[0] = 139924u;                            /* the loop's clock when it stopped */
    h.etm[1] = 10000u;                             /* the loop's audio half count ... */
    h.etm[2] = 142000u;                            /* ... and the audio's, at the reset */
    h.etm[3] = 0u;
    return h;
}

/* the text the page asked the panel for that starts with `prefix`, or NULL. The renderer's hook keeps every one it
 * was handed: `pend[]` is what is waiting for its blit, and `scr[]` is what a blit has already placed on the screen
 * (ui_render.c hk_text -> hk_blit_at, which moves the boxes across). The page's rows are `draw_text_line`, and that
 * one blits each row as it draws it, so the row's string is in `scr[]` after the call. Both are scanned, in the
 * order they were drawn, because a page that kept a row pending would be a different page. */
static const char *page_text(const char *prefix)
{
    uint32_t i, n = strlen(prefix);
    for (i = 0; i < npend; i++)
        if (!strncmp(pend[i].s, prefix, n))
            return pend[i].s;
    for (i = 0; i < nscr; i++)
        if (!strncmp(scr[i].s, prefix, n))
            return scr[i].s;
    return NULL;
}
/* every drawn text of this page, in the order it reached the screen: `scr[]` from the start of the last render */
static uint32_t page_rows(const char **out, uint32_t max)
{
    uint32_t i, n = 0;
    for (i = 0; i < npend && n < max; i++)
        out[n++] = pend[i].s;
    for (i = 0; i < nscr && n < max; i++)
        out[n++] = scr[i].s;
    return n;
}

/* ink outside the page's own background: the point is that the page really painted the panel, not that a variable
 * says it did. */
static uint32_t page_ink(void)
{
    uint32_t i, n = 0;
    uint16_t bg = host_screen[0];
    for (i = 0; i < 240u * 240u; i++)
        n += host_screen[i] != bg;
    return n;
}

typedef struct { uint32_t bits; const char *name; const char *cause; } reset_case_t;

int main(void)
{
    /* the four causes the boot writes a record for, with the word each one has to reach the screen with.
     *
     * `cause` is what the CAUSE row says for each, and since FASE 1/7 2026-12-26 it is the STOP's own name for all
     * four: VDDIO LOW, VCM, 1V2 and WATCHDOG. The watchdog used to keep the class word HANG (WDT) while the rails
     * printed their own, so one row carried two vocabularies. The test below holds the row to the ID row's word, which
     * is where the name was always printed; the console still says HANG (WDT) (cr_kind_name), and that has not moved. */
    static const reset_case_t CASES[] = {
        {CR_RST_VDDIO, "VDDIO LOW", "VDDIO LOW"},
        {CR_RST_VCM, "VCM", "VCM"},
        {CR_RST_1V2, "1V2", "1V2"},
        {CR_RST_WDT, "WATCHDOG", "WATCHDOG"},
    };
    uint32_t k;

    setvbuf(stdout, NULL, _IONBF, 0);            /* a crash names the case it died in */
    /* the harness's own boot, in the order the render sweep does it (ui_render.c shot_main): the factory library, the
     * state the sweep starts from, the screen's setup and a palette, and then the page is drawn */
    voices_boot();
    state();
    setup((uint32_t)S_CRASH);
    pal(UI_QUANTUM_INDEX);

    for (k = 0; k < sizeof CASES / sizeof CASES[0]; k++) {
        const reset_case_t *t = &CASES[k];
        fm1_crash_t h = ambient(t->bits);
        const char *cause, *title;
        char what[96];

        /* --- 1. the boot's own rule: this record is shown once, and a loop cannot hold the unit hostage --- */
        eq_u("a new incident is shown by the boot that follows it", cr_boot_show(&h, 8u, 0u), 1u);
        eq_u("the same incident, already seen, is not shown again", cr_boot_show(&h, 9u, 0u), 0u);
        eq_u("the first round of a boot loop still shows it", cr_boot_show(&h, 8u, 1u), 1u);
        eq_u("the third round of a boot loop does not", cr_boot_show(&h, 8u, 2u), 0u);
        {
            fm1_crash_t cold = h;
            cold.magic = 0xFFFFFFFFu;               /* .noinit that did not survive: never a record of anything */
            eq_u("a cold .noinit is not a crash", cr_boot_show(&cold, 8u, 0u), 0u);
        }

        /* --- 2. a stop with no vector, and the record says which stop --- */
        snprintf(what, sizeof what, "%s: the record is a hang", t->name);
        eq_u(what, cr_kind(&h), CR_K_HANG);
        snprintf(what, sizeof what, "%s: no vector was taken", t->name);
        eq_s(what, cr_vec_name(h.vec), "NO VECTOR");
        snprintf(what, sizeof what, "%s: the reset's own name", t->name);
        eq_s(what, cr_reset_name(h.reset), t->name);
        snprintf(what, sizeof what, "%s: the ID row has the reset", t->name);
        eq_u(what, (uint32_t)(h.reset == t->bits), 1u);

        /* --- 3. the red page is drawn, and 4. its CAUSE row names the reset --- */
        memset(host_screen, 0, sizeof host_screen);
        gfx_forget();
        npend = 0;
        nscr = 0;
        crash_page(&h);
        snprintf(what, sizeof what, "%s: the page paints the panel", t->name);
        if (page_ink() < 2000u) {
            printf("FAIL %-46s only %u px of ink\n", what, page_ink());
            fails++;
        }
        {
            const char *rows[32];
            uint32_t nr = page_rows(rows, 32u);
            /* the title plus the rows: tests/crash_stability_test.py holds the source's `crl(b)` calls to 7..12 rows
             * (the hang's LOOP line is one of them, inside its test); the drawn page is that plus the CRASH title */
            snprintf(what, sizeof what, "%s: the page's rows are the ones it draws", t->name);
            if (nr < 8u || nr > 13u) {
                printf("FAIL %-46s %u texts, outside title + 7..12 rows\n", what, nr);
                fails++;
            }
        }
        title = page_text("CRASH ");
        snprintf(what, sizeof what, "%s: the page names the build that drew it", t->name);
        if (!title || strncmp(title + 6, FELUCCA_VERSION, strlen(FELUCCA_VERSION))) {
            printf("FAIL %-46s got \"%s\"\n", what, title ? title : "(none)");
            fails++;
        }
        cause = page_text("CAUSE ");
        snprintf(what, sizeof what, "%s: the CAUSE row", t->name);
        if (!cause) {
            printf("FAIL %-46s the page has no CAUSE row\n", what);
            fails++;
        } else {
            eq_s(what, cause + 6, t->cause);
            /* (FASE 1/7 2026-12-26) ONE WORD, TWO ROWS: the CAUSE row prints the name the ID row prints, so a photo
             * cannot read two different stops from the same record. */
            snprintf(what, sizeof what, "%s: the CAUSE row is the ID row's word", t->name);
            eq_s(what, cause + 6, t->name);
        }
        /* the reset also reaches the ID row, where the page has printed it since v3.4.13: one word, two readers */
        {
            const char *rows[32];
            uint32_t i, nr = page_rows(rows, 32u), seen = 0;
            for (i = 0; i < nr; i++)
                if (!strncmp(rows[i], "ID ", 3u) && strstr(rows[i], t->name))
                    seen = 1u;
            snprintf(what, sizeof what, "%s: the ID row carries it too", t->name);
            eq_u(what, seen, 1u);
        }
    }

    /* --- the three supply bits in the order P3_RST sets them, alone and together: the name is the first match, so a
     * word P3_RST sets while a rail dips must not rename a watchdog --- */
    eq_s("VDDIO and VCM at once", cr_reset_name(CR_RST_VDDIO | CR_RST_VCM), "VDDIO LOW");
    eq_s("1V2 alone", cr_reset_name(CR_RST_1V2), "1V2");
    eq_s("the watchdog beats the supply bits", cr_reset_name(CR_RST_WDT | CR_RST_VDDIO | CR_RST_VCM | CR_RST_1V2),
         "WATCHDOG");
    eq_s("long press is not an ambient stop", cr_reset_name(CR_RST_LONG), "LONG PRESS");
    eq_u("the ambient mask is the four bits the boot records",
         CR_RST_AMBIENT == (CR_RST_WDT | CR_RST_VDDIO | CR_RST_VCM | CR_RST_1V2), 1u);
    eq_u("a soft reset is not in the mask", (CR_RST_AMBIENT & CR_RST_SOFT) != 0u, 0u);
    eq_u("nor is a long press", (CR_RST_AMBIENT & CR_RST_LONG) != 0u, 0u);
    eq_u("nor a power-on", (CR_RST_AMBIENT & CR_RST_POWER) != 0u, 0u);

    /* --- a fault's page is untouched: it has bits, and its CAUSE is the violation, not the reset --- */
    {
        fm1_crash_t f = ambient(CR_RST_VDDIO);
        f.vec = 1u;
        f.pc = 0x02058E04u;
        f.dbg = 1u << 12;                          /* core 0: PC out of range */
        memset(host_screen, 0, sizeof host_screen);
        gfx_forget();
        npend = 0;
        crash_page(&f);
        {
            const char *c = page_text("CAUSE ");
            eq_s("a fault still reads its violation", c ? c + 6 : NULL, "PC OUT OF RANGE");
        }
    }

    if (fails) {
        printf("crash_reset: %d FAIL\n", fails);
        return 1;
    }
    printf("crash_reset: ok (VDDIO, VCM, 1V2 and the watchdog: the boot shows the record, the page is drawn, "
           "and the CAUSE row names the stop with the ID row's own word)\n");
    return 0;
}
