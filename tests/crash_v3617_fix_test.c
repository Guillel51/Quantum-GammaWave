/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/3 2026-12-30) THE v3.6.17 HANDLER AND THE v3.6.19 HANDLER, SIDE BY SIDE, ON THE SAME FRAME.
 *
 * The v3.6.17 capture was PART because the old RAM block called the XIP tail only when `(int32_t)SFC_CON > 0`:
 * with XIP on and the part busy (bit 31 set) the tail was skipped. The old block also stored neither INISR, nor
 * rete/retx, nor the raw SFC_CON, and its STKT sentinel lived inside the usp test. This test models both store
 * orders from the source (fm1_irq.h) and asserts the properties the fix adds:
 *
 *   - the old handler with SFC busy + XIP on leaves PART, no raw SFC word, no ISR context, no rete/retx: it
 *     cannot say why the tail was skipped or decide H1/H2 (these checks FAIL on the old behaviour);
 *   - the new handler waits (bounded, 20 000 reads) and reaches FULL when the part frees; when the part never
 *     frees it ends PART with the STKT sentinel, INISR, rete/retx and icfg = raw SFC_CON; with XIP off it reads
 *     no wait loop and keeps icfg = 0.
 *
 * Host only: no unit, no image. The exact source order is held by tests/crash_part_ctx_source_test.py; the
 * decoding of the v3.6.19 record is driven in tests/crash_part_ctx_test.c; the tool reading in
 * tests/crash_diag_matrix_test.py and tests/crash_tool_layout_test.py.
 */
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/hal/fm1_xip.h"
#define CR_CODE_HI FM1_XIP_HI
#include "../firmware/src/crash_info.h"

#define SSTACK_LO 0x01C7A100u
#define SSTACK_TOP 0x01C7BF80u
#define USTACK_LO 0x01C76900u
#define USTACK_TOP 0x01C7A000u
#define STKT 0x53544B54u
#define STALE_ICFG 0xE24F009Bu              /* the packed diag of the previous run (v3.6.17 record) */
#define TRACE0 0x02071600u
#define TRACE1 0x02071620u
#define DIAG_PACK 0x3C1D899Du               /* fm1_dbg_pack() placeholder in the model */

static int bad;
static void check(const char *what, int ok)
{
    printf("v3617fix: %-76s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

/* what the tail writes, common to both builds: icfg -> fm1_dbg_pack(), etm -> trace, FULL last */
static void tail(fm1_crash_t *c, const uint32_t *f, uint8_t marks)
{
    c->icfg = DIAG_PACK;
    c->uptime_ms = 1000u;
    c->etm[0] = TRACE0;
    c->etm[1] = TRACE1;
    c->etm[2] = f[25];
    c->etm[3] = f[16] & ~0x00800000u;
    c->early = 0u;
    c->core = 0u;
    c->stage = 32u;
    c->page = 0u;
    c->gx = 0x00043322u;
    c->stk_used = 99u;
    c->nested = (uint8_t)(marks | (c->nested & FM1_CR_INISR) | FM1_CR_FULL);   /* v3.6.19 tail keeps INISR */
}

/* v3.6.17 RAM block (fm1_irq.h before Fase 2): no INISR, no rete/retx, no raw SFC, STKT only inside usp test,
 * tail only if (int32_t)SFC_CON > 0 */
static void old_handler(fm1_crash_t *c, const uint32_t *f, uint32_t sfc, const uint32_t stale_etm[4],
                        uint8_t marks, uint32_t usp_word)
{
    memset(c, 0, sizeof *c);
    c->etm[0] = stale_etm[0];
    c->etm[1] = stale_etm[1];
    c->etm[2] = stale_etm[2];
    c->etm[3] = stale_etm[3];
    c->icfg = STALE_ICFG;
    c->nested = marks;
    c->core = 0u;
    c->magic = FM1_CRASH_MAGIC;
    c->count = 3u;
    c->vec = 1u;
    c->pc = f[16];
    c->rets = f[25];
    c->emu = 0u;
    c->dbg = 0x1000u;
    c->sp = f[24];
    c->usp = f[22];
    c->psr = f[20];
    {   uint32_t u = f[22];
        if (u >= USTACK_LO && u + 4u <= USTACK_TOP) {
            c->etm[0] = usp_word;
            c->etm[3] = STKT;               /* the old sentinel: only for a usp inside the user stack */
        }
    }
    c->reset = 1u;
    if ((int32_t)sfc > 0)
        tail(c, f, marks);
}

/* v3.6.19 RAM block + bounded wait + the same tail test, over a scripted sequence of SFC_CON reads */
static uint32_t sfc_reads[16];
static int sfc_nreads, sfc_idx;
static uint32_t SFC(void)
{
    uint32_t v = sfc_reads[sfc_idx < sfc_nreads - 1 ? sfc_idx : sfc_nreads - 1];
    if (sfc_idx < sfc_nreads - 1)
        sfc_idx++;
    return v;
}

static int new_handler(fm1_crash_t *c, const uint32_t *f, const uint32_t *reads, int nreads, uint8_t marks,
                       uint32_t usp_word, int *iters_out)
{
    int n;
    memset(c, 0, sizeof *c);
    memcpy(sfc_reads, reads, sizeof(uint32_t) * (size_t)nreads);
    sfc_nreads = nreads;
    sfc_idx = 0;
    c->nested = (uint8_t)(marks & (uint8_t)~FM1_CR_FULL);
    if (f[23] >= SSTACK_LO && f[23] < SSTACK_TOP)
        c->nested |= FM1_CR_INISR;
    c->core = 0u;
    c->magic = FM1_CRASH_MAGIC;
    c->count = 3u;
    c->vec = 1u;
    c->pc = f[16];
    c->rets = f[25];
    c->emu = 0u;
    c->dbg = 0x1000u;
    c->sp = f[24];
    c->usp = f[22];
    c->psr = f[20];
    c->etm[1] = f[17];
    c->etm[2] = f[18];
    c->etm[3] = STKT;
    {   uint32_t u = f[22];
        if (u >= USTACK_LO && u + 4u <= USTACK_TOP)
            c->etm[0] = usp_word;
    }
    c->reset = 1u;
    c->icfg = SFC();
    n = 20000;
    while ((int32_t)SFC() < 0 && --n)
        ;
    *iters_out = 20000 - n;
    if ((int32_t)SFC() > 0)
        tail(c, f, marks);
    return *iters_out;
}

/* can a reader of THIS record tell the ISR context, the two exception registers and the raw SFC word?
 * v3.6.19 PART: STKT + INISR (or FULL with INISR) + etm[1..2] = rete/retx + icfg = raw SFC. */
static int reader_decides(const fm1_crash_t *c)
{
    if (cr_full(c))
        return cr_in_isr(c) || c->etm[0] == TRACE0;
    return c->etm[3] == STKT && cr_in_isr(c) && c->etm[1] != c->etm[2] && c->icfg != STALE_ICFG;
}

int main(void)
{
    uint32_t f[26];
    fm1_crash_t oldc, newc;
    int it;
    const uint32_t stale[4] = { 0u, 0xE92B6792u, 0x8118E040u, 0u };

    memset(f, 0, sizeof f);
    f[16] = 0x02871310u;                 /* reti: graph_slicer+0x128, PC flag set */
    f[17] = 0x0201407Au;                 /* rete */
    f[18] = 0x02071310u;                 /* retx */
    f[20] = 0x00040000u;
    f[22] = 0x01C799DCu;                 /* usp in the user stack */
    f[23] = 0x01C7B000u;                 /* ssp in the supervisor stack: an ISR frame is live */
    f[24] = 0x01C7BF7Cu;
    f[25] = 0x0201407Au;                 /* rets = fm1_alnk0_irq+0x18 */

    /* 1. the v3.6.17 condition: XIP on, SFC busy (bit 31). The old handler skips the tail and loses the facts. */
    {
        const uint32_t busy[1] = { 0x80000000u };
        old_handler(&oldc, f, 0x80000000u, stale, 0u, 0u);
        check("1 old handler, SFC busy + XIP on: PART, no FULL (the v3.6.17 behaviour)",
              cr_full(&oldc) == 0u);
        check("1 old handler: icfg is the previous run's diag, so busy vs XIP off cannot be told",
              oldc.icfg == STALE_ICFG);
        check("1 old handler: no INISR, no rete/retx (etm[1]/etm[2] are the previous run's)",
              cr_in_isr(&oldc) == 0u && oldc.etm[1] == stale[1] && oldc.etm[2] == stale[2]);
        check("1 old handler: the record does not let a reader decide context/H1-H2 (fails before the fix)",
              !reader_decides(&oldc));
        (void)busy;
    }

    /* 2. the new handler under the same fault, part busy for a few reads then idle: the bounded wait frees it
     *    and the tail runs: FULL, INISR kept, etm is the trace, icfg is the packed diag as before. */
    {
        const uint32_t reads[] = { 0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u, 0x00001000u, 0x00001000u };
        memset(&newc, 0, sizeof newc);
        new_handler(&newc, f, reads, (int)(sizeof reads / sizeof reads[0]), 0u, 0u, &it);
        check("2 new handler, busy then idle: the bounded wait ends in FULL", cr_full(&newc) == 1u && it < 20000);
        check("2 new handler: INISR survives the tail's rewrite and etm is the trace",
              cr_in_isr(&newc) == 1u && newc.etm[0] == TRACE0 && newc.icfg == DIAG_PACK);
        check("2 new handler: a reader gets the ISR context from a FULL record", reader_decides(&newc));
    }

    /* 3. the new handler with a part that never frees: the wait is bounded at 20 000 reads, then PART with the
     *    RAM block's words: STKT, INISR, rete/retx, icfg = raw SFC_CON (busy). */
    {
        const uint32_t stuck[] = { 0x80000000u };
        memset(&newc, 0, sizeof newc);
        new_handler(&newc, f, stuck, 1, 0u, 0u, &it);
        check("3 new handler, SFC stuck busy: the wait is bounded at exactly 20 000 reads", it == 20000);
        check("3 new handler, stuck busy: PART, STKT, INISR, rete/retx, raw SFC busy in icfg",
              cr_full(&newc) == 0u && newc.etm[3] == STKT && cr_in_isr(&newc) == 1u &&
              newc.etm[1] == f[17] && newc.etm[2] == f[18] && newc.icfg == 0x80000000u);
        check("3 new handler, stuck busy: a reader still decides context and H1/H2 from the PART record",
              reader_decides(&newc));
    }

    /* 4. XIP off (SFC_CON == 0): no wait loop, PART with icfg = 0 and the INFLASH mark; the old handler stored
     *    no raw word and kept the previous run's icfg. */
    {
        const uint32_t off[] = { 0u };
        memset(&newc, 0, sizeof newc);
        new_handler(&newc, f, off, 1, FM1_CR_INFLASH, 0u, &it);
        check("4 new handler, XIP off: no wait loop, PART, icfg = 0, INFLASH mark kept",
              it == 0 && cr_full(&newc) == 0u && newc.icfg == 0u && (newc.nested & FM1_CR_INFLASH));
        old_handler(&oldc, f, 0u, stale, FM1_CR_INFLASH, 0u);
        check("4 old handler, XIP off: same PART but icfg is the previous run's (0 and stale look alike)",
              cr_full(&oldc) == 0u && oldc.icfg == STALE_ICFG && newc.icfg == 0u);
    }

    /* 5. even when the old tail ran (SFC idle), the old record has no INISR and no rete/retx. */
    {
        old_handler(&oldc, f, 0x00001000u, stale, 0u, 0u);
        check("5 old handler with the tail run: FULL but INISR is absent (context still unknown)",
              cr_full(&oldc) == 1u && cr_in_isr(&oldc) == 0u);
    }

    if (bad) {
        printf("crash v3617 fix test FAILED (%d)\n", bad);
        return 1;
    }
    printf("crash v3617 fix test passed\n");
    return 0;
}
