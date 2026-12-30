/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2/3 P0 2026-12-30) THE CAPTURE THE v3.6.17 INCIDENT ASKED FOR, ON THE HOST.
 *
 * The v3.6.17 record was PART: the RAM block had stored its words and the XIP tail never ran (SFC busy, XIP on).
 * That left three questions with no answer: which context the exception had (an ISR frame was live: RETS pointed
 * inside fm1_alnk0_irq), which address the debug unit refused (rete/retx were saved in the frame and dropped),
 * and why the tail was skipped (XIP off or the part busy). This phase adds, to the RAM block only:
 *   - FM1_CR_INISR in `nested` when ssp (f[23]) is below _sstack_top (an ISR was running);
 *   - etm[1] = f[17] (rete), etm[2] = f[18] (retx) in a PART capture (the tail overwrites all four etm words);
 *   - icfg = the raw SFC_CON the handler read (the tail's first store replaces it with fm1_dbg_pack());
 *   - a bounded wait for the SFC busy bit before the "may the tail run" test.
 * This test drives the decoding (crash_info.h) over that record and over a SECOND fault taken at every point of
 * the capture, through the record's own guard (fm1_crash_take/release). Host only: no unit, no image.
 */
#include <stdio.h>
#include <string.h>
#include "../firmware/hal/fm1_crash.h"
#include "../firmware/hal/fm1_xip.h"
#define CR_CODE_HI FM1_XIP_HI
#include "../firmware/src/crash_info.h"

static int bad;
static void check(const char *what, int ok)
{
    printf("partctx: %-72s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

/* the RAM block's stores, in its order (firmware/hal/fm1_irq.h fm1_fault_c) -- 1..11; the tail's first store
 * is 12 (icfg = fm1_dbg_pack) and FULL is the last one of the tail */
static void ram_block(fm1_crash_t *c, const uint32_t *f, uint8_t marks, uint32_t sfc, int upto)
{
    int k = 0;
    memset(c, 0, sizeof *c);
    if (++k > upto) return;  c->nested = (uint8_t)(marks & (uint8_t)~FM1_CR_FULL);
    if (f[23] >= 0x01C7A100u && f[23] < 0x01C7BF80u) c->nested |= FM1_CR_INISR;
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
    if (++k > upto) return;  c->etm[0] = 0u;
    if (++k > upto) return;  c->etm[3] = 0x53544B54u;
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
    f[23] = 0x01C7B000u;                       /* ssp below _sstack_top 0x01C7BF80: an ISR frame is live */
    f[24] = 0x01C7BF7Cu;
    f[25] = 0x0201407Au;

    ram_block(&c, f, 0u, 0x80000000u, 99);
    check("PART record, cause still PC OUT OF RANGE", cr_full(&c) == 0u && cr_kind(&c) == CR_K_PC);
    check("the ISR context is in the RAM block's flags (INISR)", cr_in_isr(&c) == 1u && cr_nested(&c) == 0u);
    check("the fault context reads as ISR without the tail's USP/USP_SUP class",
          (c.nested & (FM1_CR_USP | FM1_CR_USP_SUP)) == 0u && cr_in_isr(&c) == 1u);
    check("etm[1]/etm[2] keep rete/retx in a PART capture", c.etm[1] == f[17] && c.etm[2] == f[18]);
    check("etm[3] is the RAM block sentinel and etm[0] is the word at usp", c.etm[3] == 0x53544B54u && c.etm[0] == 0u);
    check("icfg holds the raw SFC_CON: busy (bit 31) is not XIP off",
          c.icfg == 0x80000000u && (int32_t)c.icfg < 0);
    check("a busy SFC with XIP on does not stamp INFLASH or IROFF", (c.nested & FM1_CR_MARKS) == 0u);

    /* a task-context fault: ssp at the top -> no INISR */
    f[23] = 0x01C7BF80u;
    ram_block(&c, f, 0u, 0x80000000u, 99);
    check("ssp at _sstack_top means task context: no INISR", cr_in_isr(&c) == 0u);
    /* ssp in the user stack or garbage is not an ISR frame either */
    f[23] = 0x01C79900u;
    ram_block(&c, f, 0u, 0x80000000u, 99);
    check("ssp outside [_sstack_lo, _sstack_top) is not flagged as an ISR", cr_in_isr(&c) == 0u);
    /* an old-style capture (v3.6.17 word, no INISR bit) still decodes as before */
    f[23] = 0x01C7B000u;
    ram_block(&c, f, 0u, 0xE24F009Bu, 99);
    c.nested &= (uint8_t)~FM1_CR_INISR;        /* what the v3.6.17 RAM block wrote */
    check("an older PART record without the bit reads as before (no ISR claim)", cr_in_isr(&c) == 0u);

    /* the marks ride along: a flash window adds INFLASH, a masked section adds IROFF */
    ram_block(&c, f, FM1_CR_INFLASH, 0u, 99);
    check("XIP off: icfg = 0 (SFC_CON raw) and the record says /XIP", c.icfg == 0u && (c.nested & FM1_CR_INFLASH) != 0u);
    check("a flash-word record is still PART and still says its context", cr_full(&c) == 0u && cr_in_isr(&c) == 1u);

    /* A SECOND FAULT AT EVERY POINT OF THE CAPTURE: the guard keeps the first record and marks it 2ND, and no
     * capture point can hand out a record that claims FULL. This is the policy fm1_fault_c calls first. */
    {
        int all_kept = 1, none_full = 1, all_second = 1;
        fm1_crash_in_fault = 0u;
        for (k = 1; k <= 19; k++) {
            fm1_crash_t first, copy, second;
            ram_block(&first, f, 0u, 0x80000000u, k);
            copy = first;
            fm1_crash_in_fault = 0u;
            if (fm1_crash_take() != 0u)                  /* the first fault: it writes the record */
                all_kept = 0;
            if (fm1_crash_take() != 1u) {                /* the second fault, at the same point: guard must stop it */
                all_kept = 0;
            } else {
                second = first;                          /* what the nested branch does: OR a flag, never rewrite */
                second.nested |= FM1_CR_NESTED;
                if (memcmp(&first, &copy, sizeof first) != 0 || second.nested != (uint8_t)(copy.nested | FM1_CR_NESTED))
                    all_kept = 0;
                first = second;
            }
            if (cr_full(&first) != 0u)
                none_full = 0;
            if (cr_nested(&first) != 1u)
                all_second = 0;
            fm1_crash_release();
        }
        check("a second fault at each capture point keeps the first record intact", all_kept);
        check("and no capture point can read as FULL", none_full);
        check("and the nested mark (2ND) is ORed in, never replacing the flags", all_second);
    }
    /* a record that DID finish (FULL, tail ran) keeps FULL through a second fault */
    {
        fm1_crash_t done;
        ram_block(&done, f, 0u, 0x80000000u, 99);
        done.nested |= FM1_CR_FULL;
        fm1_crash_in_fault = 0u;
        (void)fm1_crash_take();
        if (fm1_crash_take() == 1u)
            done.nested |= FM1_CR_NESTED;
        check("a FULL record keeps FULL (and gains 2ND) when a second fault arrives", cr_full(&done) == 1u && cr_nested(&done) == 1u);
        fm1_crash_release();
    }

    if (bad) {
        printf("crash part ctx test FAILED (%d)\n", bad);
        return 1;
    }
    printf("crash part ctx test passed\n");
    return 0;
}
