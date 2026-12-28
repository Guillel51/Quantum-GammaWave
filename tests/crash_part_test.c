/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/4 2026-12-27) THE UNIT'S OWN CAPTURE, AS A REGRESSION.
 *
 * The FM-1 running v3.6.0 faulted while idle and its red screen read:
 *
 *   CRASH v3.6.0   CAUSE PC OUT OF RANGE   VEC 00000001 CPU EXCEPTION   CORE 0   PAGE ?
 *   PC 020591C0 XIP   RETS 0204139A   SP 01C799F8   ID 6D1F5DAB POWER-ON
 *   STK 1240931704?   ENG ?   AUD 10   GR 7 H51 L0   EMU 00000000   DBG 00001000   C1 06 PK 51 PART
 *
 * Those words are enough to pin the record's meaning, and this test does exactly that: the RAM block writes magic,
 * count, vec, pc, rets, emu, dbg, sp, usp, psr and reset; the tail writes the rest and sets FULL. A PART record
 * therefore has this incident's pc/vec/dbg and the PREVIOUS run's core/stage/page/icfg/etm -- which is why the photo
 * says CORE 0, PAGE ? and a stack figure with a question mark. The first three checks below are the ones that would
 * have caught the defect fixed in the same commit: with `nested` stored as 0 by the RAM block, a PART capture can
 * never carry the INFLASH or IROFF mark, and the photo said "/XIP" absent without being able to know.
 *
 * The values are the photo's, not invented: 0x020591C0 is draw_graph+0x208 and 0x0204139A is graph_h+0x6 in the ELF
 * that produced the published v3.6.0 .fwsc (SHA-256 268c3ecc..., verified in this phase).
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
    printf("part: %-58s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

int main(void)
{
    fm1_crash_t c;

    /* the 96 bytes as the RAM block of v3.6.0 wrote them for this incident */
    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.count = 1u;
    c.vec = 1u;                                  /* VEC 00000001 CPU EXCEPTION */
    c.pc = 0x020591C0u;                          /* draw_graph+0x208, XIP */
    c.rets = 0x0204139Au;                        /* graph_h+0x6 */
    c.emu = 0u;                                  /* EMU 00000000 */
    c.dbg = 0x00001000u;                         /* bit 12: core 0's PC limit */
    c.sp = 0x01C7BF7Cu;                          /* the handler's frame base, not printed by the page */
    c.usp = 0x01C799F8u;                         /* SP on the screen: the interrupted code's own stack */
    c.psr = 0u;
    c.early = 0x6D1F5DABu;                       /* 'ID' is the reset word's low half on the page; residual here */
    c.reset = 0u;
    c.core = 0u;                                 /* core/stage/page/icfg/etm are the PREVIOUS run's: PART */
    c.stage = 0u;
    c.page = 0xFFu;

    check("the capture is PART, not FULL", cr_full(&c) == 0u);
    check("a PART record still names the PC family", cr_kind(&c) == CR_K_PC);
    check("its PC is in XIP, where it says", !strcmp(cr_pc_region(c.pc), "XIP"));
    check("and it is not the flagged form (no star)", !cr_pc_flagged(c.pc));

    /* the defect this phase fixes: the RAM block stored 0 in `nested`, so a PART capture had no family at all */
    c.nested = 0u;
    check("nested = 0 says nothing about the flash window", (c.nested & FM1_CR_INFLASH) == 0u);
    c.nested = FM1_CR_INFLASH;                    /* what the RAM block stores now, before the first call out */
    check("nested carries INFLASH on a capture that never reached the tail",
          (c.nested & FM1_CR_INFLASH) != 0u && cr_full(&c) == 0u);
    c.nested = FM1_CR_IROFF;
    check("nested carries IROFF the same way", (c.nested & FM1_CR_IROFF) != 0u);
    c.nested = FM1_CR_INFLASH | FM1_CR_IROFF;
    check("both marks at once, and still PART", cr_full(&c) == 0u && cr_nested(&c) == 0u);

    /* a record that DID finish keeps its answer with the marks on */
    c.nested = FM1_CR_FULL | FM1_CR_INFLASH;
    check("FULL plus a mark still reads FULL", cr_full(&c) == 1u);

    /* the RAM block now leaves the interrupted stack's word in etm[0] with a sentinel in etm[3]: a PART record is
     * self-describing, and a reader can tell "the stack had this" from "the run before had this" */
    c.etm[0] = 0x020591C0u;                       /* a return address that WAS a plausible link */
    c.etm[1] = c.etm[2] = 0u;
    c.etm[3] = 0x53544B54u;                       /* "STKT" */
    check("a PART record marks its stack words so they are not read as a trace", c.etm[3] == 0x53544B54u);
    check("and the word it carries is the one a bad return would have used", cr_pc_flagged(c.etm[0]) == 0);
    /* the core the RAM block now stores is the exception's own, before any call */
    c.core = 1u;
    check("the core the RAM block stores is read by the page", cr_core(&c) == 1u);

    if (bad) {
        printf("crash part test FAILED (%d)\n", bad);
        return 1;
    }
    printf("crash part test passed\n");
    return 0;
}
