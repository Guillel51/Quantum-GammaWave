/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/3 P0 2026-12-30) THE UNIT'S v3.6.17 CAPTURE, AS A REGRESSION.
 *
 * The record of artifacts/forensics/v3.6.17/transcript_raw.txt:
 *   CRASH v3.6.17  CAUSE PC OUT OF RANGE  VEC 00000001 CPU EXCEPTION  CORE 0 PAGE ?
 *   PC 02071310 XIP*  RETS 0201407A  SP 01C799DC  ID 21F53F5F POWER-ON
 *   STK 1008568733 ENG 11 AUD 79  GR 22 H 51 L 2  EMU 00000000 DBG 00001000  C1 09 PK 62 ISR PART
 *   TR 00000000  TR E92B6792  TR 8118E040  TR 5354AB54  PV -1281943912 C5131BBC
 *
 * checks crash_info.h against those words: PART (the XIP tail did not run, so icfg/stk_used/gx are stale and
 * only etm[0]/etm[3] are the RAM block's), PC raw flagged -> 0x02071310, RETS 0x0201407A, the ID decodes to
 * count low byte 0x02 and uptime low 16 bits 0x90DB, PV is not an address. The symbol and instruction claims
 * live in tests/crash_v3617_symbols_test.py. Host build only: no hardware, no image.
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
    printf("v3617: %-66s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        bad++;
}

int main(void)
{
    fm1_crash_t c;
    uint32_t x;

    /* the 96 bytes as v3.6.17's RAM block wrote them for this incident (PART: no FULL, no marks) */
    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.count = 2u;                                /* only the low byte is recoverable from the ID: 0x02 */
    c.vec = 1u;                                  /* VEC 00000001 CPU EXCEPTION */
    c.pc = 0x02871310u;                          /* PC 02071310 XIP*: the raw word carries CR_PC_FLAG */
    c.rets = 0x0201407Au;                        /* RETS 0201407A = fm1_alnk0_irq+0x18 */
    c.emu = 0u;                                  /* EMU 00000000 */
    c.dbg = 0x00001000u;                         /* DBG 00001000: bit 12 only, core 0 PC limit */
    c.sp = 0x01C7BF7Cu;                          /* handler's frame base, not printed by the page */
    c.usp = 0x01C799DCu;                         /* SP 01C799DC: the interrupted code's stack */
    c.icfg = 0xE24F009Bu;                        /* C1 09 PK 62 ISR / ENG 11 AUD 79: STALE, tail did not write it */
    c.stk_used = 1008568733u;                    /* STK 1008568733: STALE */
    c.gx = 0x00043322u;                          /* GR 22 H 51 L 2: STALE */
    c.page = 0xFFu;                              /* PAGE ? (stage 0 is not a known step) */
    c.reset = 1u;                                /* POWER-ON (fm1_boot.p3_rst) */
    c.etm[1] = 0xE92B6792u;                      /* stale (RAM block leaves these; the tail did not run) */
    c.etm[2] = 0x8118E040u;
    c.etm[3] = 0x53544B54u;                      /* "STKT" sentinel: the tail did not write the trace */

    /* PART, its cause, its core */
    check("PART capture, cause PC OUT OF RANGE, core 0, not a second fault",
          cr_full(&c) == 0u && cr_kind(&c) == CR_K_PC && !strcmp(cr_kind_name(CR_K_PC), "PC OUT OF RANGE") &&
          cr_core(&c) == 0u && cr_nested(&c) == 0u);
    check("no stack flag and usp is in the user stack",
          (c.nested & (FM1_CR_USP | FM1_CR_USP_SUP)) == 0u && c.usp >= 0x01C76900u && c.usp <= 0x01C7A000u);

    /* PC and RETS: what the record says and where each lands */
    check("PC raw is flagged XIP, normalizes to 0x02071310, inside XIP and below _ecode (0x02073330)",
          cr_pc_flagged(c.pc) && !strcmp(cr_pc_region(c.pc), "XIP*") && cr_pc_norm(c.pc) == 0x02071310u &&
          !strcmp(cr_pc_region(0x02071310u), "XIP") && 0x02000120u <= 0x02071310u && 0x02071310u < 0x02073330u);
    check("RETS 0x0201407A is 2-byte aligned and a code address", (c.rets & 1u) == 0u && cr_trace_addr(c.rets));

    /* the tail's fields are NOT this incident's */
    check("etm[3] is the sentinel and etm[1]/etm[2] are not code addresses",
          c.etm[3] == 0x53544B54u && !cr_trace_addr(c.etm[1]) && !cr_trace_addr(c.etm[2]));
    check("the stale words decode to the photo: C1 9, PK 98, ISR, ENG 11, AUD 79, GR 34, H 51, L 2",
          cr_ic_c1(c.icfg) == 9u && cr_ic_peak(c.icfg) == 98u && cr_ic_in(c.icfg) == 1u &&
          cr_ic_eng(c.icfg) == 11u && cr_ic_lost(c.icfg) == 79u &&
          cr_gx_id(c.gx) == 34u && cr_gx_h(c.gx) == 51u && cr_gx_kind(c.gx) == 2u);

    /* ID: cr_incident = (count<<24) ^ ((pc>>2)*2654435761) ^ (uptime & 0xffff), with the RAW pc */
    x = 0x21F53F5Fu ^ ((c.pc >> 2) * 2654435761u);
    check("ID 21F53F5F decodes to count low byte 0x02 and uptime low 16 bits 0x90DB (37083 ms)",
          (x >> 24) == 0x02u && (x & 0xFFFFu) == 0x90DBu && ((x >> 16) & 0xFFu) == 0u);
    c.uptime_ms = 0x90DBu;                       /* + k*65536 is invisible in the ID */
    check("cr_incident reproduces ID 21F53F5F from count 2 and uptime 0x90DB", cr_incident(&c) == 0x21F53F5Fu);

    /* PV: the unit printed fm1_cr_prev[0] in signed decimal; the two words are not code */
    check("PV 0xB3971698 / 0xC5131BBC are not code addresses", !cr_trace_addr(0xB3971698u) && !cr_trace_addr(0xC5131BBCu));

    /* the record as the boot re-displays it: the /IRQ mark (depth 255 left by the handler) is added, no /XIP */
    c.nested |= FM1_CR_IROFF;
    check("the boot's /IRQ mark does not turn PART into FULL or 2ND, and adds no /XIP",
          cr_full(&c) == 0u && cr_nested(&c) == 0u && (c.nested & FM1_CR_INFLASH) == 0u);

    if (bad) {
        printf("v3.6.17 forensics test FAILED (%d)\n", bad);
        return 1;
    }
    printf("v3.6.17 forensics test passed\n");
    return 0;
}
