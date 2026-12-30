/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2/3 P0 2026-12-30) THE CAPTURE THE v3.6.17 INCIDENT ASKED FOR, ON THE HOST.
 *
 * The v3.6.17 record was PART: the RAM block had stored its words and the XIP tail never ran (SFC busy, XIP on).
 * That left three questions with no answer: which context the exception had (an ISR frame was live: RETS pointed
 * inside fm1_alnk0_irq), which address the debug unit refused (rete/retx were saved in the frame and dropped),
 * and why the tail was skipped (XIP off or the part busy). This phase adds, to the RAM block only:
 *   - FM1_CR_INISR in `nested` when ssp (f[23]) is below _sstack_top (an ISR was running);
 *   - etm[1] = f[17] (rete), etm[2] = f[18] (retx) and etm[3] = STKT on every capture (the tail overwrites all four);
 *   - icfg = the raw SFC_CON the handler read (the tail's first store replaces it with fm1_dbg_pack());
 *   - a bounded wait for the SFC busy bit before the "may the tail run" test.
 * This test drives the decoding (crash_info.h) over that record, modelled store by store from fm1_fault_c, and the
 * second-fault guard. Host only: no unit, no image. The store order in the source is checked by
 * tests/crash_part_ctx_source_test.py.
 */
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/hal/fm1_xip.h"
#define CR_CODE_HI FM1_XIP_HI
#include "../firmware/src/crash_info.h"

/* the two stack windows of firmware/app.ld; tests/crash_stability_test.py keeps these equal to app.ld and to the
 * FM1_*STACK_* macros of firmware/hal/fm1_irq.h (which this host test cannot include: pi32v2 asm) */
#define SSTACK_LO 0x01C7A100u
#define SSTACK_TOP 0x01C7BF80u
#define USTACK_LO 0x01C76900u
#define USTACK_TOP 0x01C7A000u

static int bad;
static void check(const char *what, int ok)
{
    printf("partctx: %-72s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

/* The RAM block's stores in the order of fm1_fault_c: 1..18. upto stops after that many. */
#define N_RAM_STORES 18
static void ram_block(fm1_crash_t *c, const uint32_t *f, uint8_t marks, uint32_t sfc, uint32_t usp_word, int upto)
{
    int k = 0;
    memset(c, 0, sizeof *c);
    if (++k > upto) return;  c->nested = (uint8_t)(marks & (uint8_t)~FM1_CR_FULL);
    if (f[23] >= SSTACK_LO && f[23] < SSTACK_TOP) c->nested |= FM1_CR_INISR;
    if (++k > upto) return;  c->core = 0u;
    if (++k > upto) return;  c->magic = FM1_CRASH_MAGIC;
    if (++k > upto) return;  c->count = 3u;
    if (++k > upto) return;  c->vec = 1u;
    if (++k > upto) return;  c->pc = f[16];
    if (++k > upto) return;  c->rets = f[25];
    if (++k > upto) return;  c->emu = 0u;
    if (++k > upto) return;  c->dbg = 0x00001000u;
    if (++k > upto) return;  c->sp = f[24];
    if (++k > upto) return;  c->usp = f[22];
    if (++k > upto) return;  c->psr = f[20];
    if (++k > upto) return;  c->etm[1] = f[17];
    if (++k > upto) return;  c->etm[2] = f[18];
    if (++k > upto) return;  c->etm[3] = 0x53544B54u;
    if (++k > upto) return;  if (f[22] >= USTACK_LO && f[22] + 4u <= USTACK_TOP) c->etm[0] = usp_word;
    if (++k > upto) return;  c->reset = 1u;
    if (++k > upto) return;  c->icfg = sfc;
    (void)k;
}

int main(void)
{
    fm1_crash_t c;
    uint32_t f[26];
    int k;

    /* the v3.6.17 frame: reti = graph_slicer+0x128 flagged, rets = fm1_alnk0_irq+0x18, ssp inside the supervisor
     * stack (the audio ISR was running), usp inside the user stack (the interrupted task's), SFC busy (XIP on) */
    memset(f, 0, sizeof f);
    f[16] = 0x02871310u;
    f[17] = 0x0201407Au;                       /* rete: the candidate the record could not keep before */
    f[18] = 0x02071310u;                       /* retx: the other candidate */
    f[20] = 0x00040000u;
    f[22] = 0x01C799DCu;
    f[23] = 0x01C7B000u;                       /* ssp below FM1_SSTACK_TOP: an ISR frame is live */
    f[24] = 0x01C7BF7Cu;
    f[25] = 0x0201407Au;

    ram_block(&c, f, 0u, 0x80000000u, 0x020591C0u, N_RAM_STORES);
    check("PART capture, cause still PC OUT OF RANGE, core 0, ISR context in nested", 
          cr_full(&c) == 0u && cr_kind(&c) == CR_K_PC && cr_core(&c) == 0u && cr_nested(&c) == 0u &&
          cr_in_isr(&c) == 1u && (c.nested & (FM1_CR_USP | FM1_CR_USP_SUP)) == 0u);
    check("etm[1]/etm[2] keep rete/retx, etm[3] is STKT, etm[0] is the word at usp",
          c.etm[1] == f[17] && c.etm[2] == f[18] && c.etm[3] == 0x53544B54u && c.etm[0] == 0x020591C0u);
    check("icfg is the raw SFC_CON: busy (bit 31) is not XIP off and no flash mark is stamped",
          c.icfg == 0x80000000u && (c.nested & FM1_CR_MARKS) == 0u);

    /* task context: ssp at the top, or outside the supervisor stack, is not an ISR frame */
    f[23] = SSTACK_TOP;
    ram_block(&c, f, 0u, 0x80000000u, 0u, N_RAM_STORES);
    check("ssp at the top of the supervisor stack means task context: no INISR", cr_in_isr(&c) == 0u);
    f[23] = USTACK_LO;
    ram_block(&c, f, 0u, 0x80000000u, 0u, N_RAM_STORES);
    check("ssp outside [_sstack_lo, _sstack_top) is not flagged as an ISR", cr_in_isr(&c) == 0u);
    f[23] = 0x01C7B000u;

    /* an older PART record without the bit still decodes as before */
    ram_block(&c, f, 0u, 0xE24F009Bu, 0u, N_RAM_STORES);
    c.nested &= (uint8_t)~FM1_CR_INISR;
    check("a v3.6.17-style PART record without the bit reads as before (no ISR claim)", cr_in_isr(&c) == 0u);

    /* the marks ride along; XIP off is SFC_CON == 0 and still names the ISR context */
    ram_block(&c, f, FM1_CR_IROFF, 0u, 0u, N_RAM_STORES);
    check("a marked record is still PART, still says ISR, and icfg = 0 means XIP off",
          cr_full(&c) == 0u && cr_in_isr(&c) == 1u && c.icfg == 0u && (c.nested & FM1_CR_IROFF) != 0u);

    /* usp outside the user stack: the sentinel is still written; only the etm[0] load is skipped */
    f[22] = 0x100u;
    ram_block(&c, f, 0u, 0x80000000u, 0x020591C0u, N_RAM_STORES);
    check("etm[3] = STKT even when usp is outside the user stack; etm[0] is not loaded",
          c.etm[3] == 0x53544B54u && c.etm[0] == 0u && c.etm[1] == f[17]);

    /* the tail's own rewrite keeps INISR (the marks do not carry it) and then commits FULL */
    {
        uint8_t n = (uint8_t)(FM1_CR_IROFF | FM1_CR_INISR);          /* what the RAM block left with a mark */
        uint8_t t = (uint8_t)(FM1_CR_IROFF | (n & FM1_CR_INISR));     /* fm1_fault_tail: marks | (nested & INISR) */
        uint8_t t0 = (uint8_t)(0u | (uint8_t)(0u & FM1_CR_INISR));    /* no mark, task context */
        check("the tail keeps INISR when it rewrites nested, and FULL commits with it",
              t == (FM1_CR_IROFF | FM1_CR_INISR) && t0 == 0u && ((t | FM1_CR_FULL) & FM1_CR_FULL) != 0u &&
              ((t | FM1_CR_FULL) & FM1_CR_INISR) != 0u);
    }

    /* A SECOND FAULT AT EVERY POINT OF THE CAPTURE: the guard keeps the first record and marks it 2ND, and no
     * capture point hands out a record that claims FULL. */
    {
        int ok = 1;
        fm1_crash_t first, copy, second;
        f[22] = 0x01C799DCu;
        for (k = 1; k <= N_RAM_STORES && ok; k++) {
            ram_block(&first, f, 0u, 0x80000000u, 0u, k);
            copy = first;
            fm1_crash_in_fault = 0u;
            if (fm1_crash_take() != 0u || fm1_crash_take() != 1u)
                ok = 0;
            else {
                second = first;                          /* what the nested branch does: OR a flag, never rewrite */
                second.nested |= FM1_CR_NESTED;
                if (memcmp(&first, &copy, sizeof first) != 0 ||
                    second.nested != (uint8_t)(copy.nested | FM1_CR_NESTED) || cr_full(&second) != 0u)
                    ok = 0;
            }
            fm1_crash_release();
        }
        check("a second fault at each of the 18 capture points keeps the first record, ORs 2ND, never FULL", ok);
    }
    {
        fm1_crash_t done;
        ram_block(&done, f, 0u, 0x80000000u, 0u, N_RAM_STORES);
        done.nested |= FM1_CR_FULL;
        fm1_crash_in_fault = 0u;
        (void)fm1_crash_take();
        if (fm1_crash_take() == 1u)
            done.nested |= FM1_CR_NESTED;
        check("a FULL record keeps FULL (and gains 2ND) when a second fault arrives",
              cr_full(&done) == 1u && cr_nested(&done) == 1u);
        fm1_crash_release();
    }

    if (bad) {
        printf("crash part ctx test FAILED (%d)\n", bad);
        return 1;
    }
    printf("crash part ctx test passed\n");
    return 0;
}
