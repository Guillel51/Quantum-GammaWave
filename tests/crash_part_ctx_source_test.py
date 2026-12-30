#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 P0 2026-12-30) SOURCE CONTRACT OF THE PART CAPTURE FIX.

Host checks read the firmware sources (no target build): the RAM block stores, in order, what the v3.6.17 PART
capture lacked, and the page says PART / ISR / "--" instead of printing the tail's stale words as current.
Companion of tests/crash_part_ctx_test.c (decoding + second fault at every point, compiled) and
tests/crash_stability_test.py (the older invariants).
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IRQ = (ROOT / "firmware/hal/fm1_irq.h").read_text(encoding="utf-8", errors="replace")
CRH = (ROOT / "firmware/hal/fm1_crash.h").read_text(encoding="utf-8", errors="replace")
PAGE = (ROOT / "firmware/src/ui_dxb_crash.c").read_text(encoding="utf-8", errors="replace")
INFO = (ROOT / "firmware/src/crash_info.h").read_text(encoding="utf-8", errors="replace")

bad = 0


def check(what, ok):
    global bad
    print(f"partctx-src: {what:<74} {'ok' if ok else 'FAIL'}")
    if not ok:
        bad += 1


def nocomment(s):
    import re
    return re.sub(r"/\*.*?\*/", "", s, flags=re.S)


def ram_block(src):
    a = src.index("fm1_crash.nested = (uint8_t)(fm1_cr_marks")
    defn = src.index("static void fm1_fault_tail(uint32_t *f)\n{")
    b = src.rindex("fm1_fault_tail(f);", a, defn) + len("fm1_fault_tail(f);")
    return nocomment(src[a:b])


def tail(src):
    a = src.index("static void fm1_fault_tail(uint32_t *f)\n{")
    b = src.index("fm1_fault(&fm1_crash);", a)
    return nocomment(src[a:b])


ram = ram_block(IRQ)
tl = tail(IRQ)

check("flag FM1_CR_INISR is bit 7, the one that was free", "FM1_CR_INISR   0x80u" in CRH)
check("INISR is computed from ssp (f[23]) inside the supervisor stack",
      "if (f[23] >= FM1_SSTACK_LO && f[23] < FM1_SSTACK_TOP)" in ram and "fm1_crash.nested |= FM1_CR_INISR;" in ram)
check("INISR is written before the magic (a torn capture still names its context)",
      ram.index("FM1_CR_INISR") < ram.index("fm1_crash.magic = FM1_CRASH_MAGIC"))
check("etm[1] = f[17] and etm[2] = f[18] in the RAM block", "fm1_crash.etm[1] = f[17];" in ram and "fm1_crash.etm[2] = f[18];" in ram)
check("icfg gets the raw SFC_CON in the RAM block, before the tail decision",
      "fm1_crash.icfg = FM1_SFC_CON_R;" in ram and "fm1_crash.icfg = FM1_SFC_CON_R;" in ram[:ram.index("if ((int32_t)FM1_SFC_CON_R > 0)")])
check("the busy wait is bounded and only waits while bit 31 is set",
      "uint32_t n = 20000u;" in ram and "while ((int32_t)FM1_SFC_CON_R < 0 && --n)" in ram)
check("the tail still runs only on (int32_t)SFC_CON > 0", "if ((int32_t)FM1_SFC_CON_R > 0)" in ram)
check("the RAM block calls nothing before the guarded tail, and calls it once",
      ram.count("fm1_fault_tail(f);") == 1 and "fm1_dbg_pack" not in ram and "fm1_crash_take" not in ram
      and ram.index("fm1_fault_tail(f);") > ram.index("if ((int32_t)FM1_SFC_CON_R > 0)"))
check("the tail overwrites icfg with fm1_dbg_pack() before anything else",
      tl.index("fm1_crash.icfg = fm1_dbg_pack();") < tl.index("fm1_crash.etm[i] = FM1_ETM_PC(i);"))
check("the tail still overwrites all four etm words",
      "for (i = 0; i < 4u; i++)" in tl and "fm1_crash.etm[i] = FM1_ETM_PC(i);" in tl)
check("the tail keeps the RAM block's ISR context",
      "fm1_crash.nested = (uint8_t)(fm1_cr_marks | (fm1_crash.nested & FM1_CR_INISR));" in tl)
check("FULL is still the last field store, after stk_used and before the log add",
      tl.index("FM1_CR_FULL") > tl.index("fm1_crash.stk_used") and tl.index("FM1_CR_FULL") < tl.index("fm1_crash_log_add"))
check("record stays 96 bytes (clickpad word freed, not moved)", "sizeof(fm1_crash_t) == 96" in CRH or "sizeof(fm1_crash_t), 96" in CRH)

check("cr_in_isr reads FM1_CR_INISR", "cr_in_isr(const fm1_crash_t *c) { return (c->nested & FM1_CR_INISR) != 0u; }" in INFO)
check("the flag text (and so the FULL pixels) is byte for byte the old one",
      'return (nested & FM1_CR_FULL) ? "" : " PART";' in PAGE and "ISR PART" not in PAGE)
check("a PART field the tail owns is written by af() as CR_NA (--), so the row never prints the old run's number",
      "#define CR_NA 3u" in PAGE and "if (kind == CR_NA)" in PAGE and "*d++ = '-'; *d++ = '-';" in PAGE)
check("PART stage, page, pack, gx and stack rows pick the value or the unknown/-- kind, one path for both",
      'ap(d, full ? cr_stage_name(c->stage) : "--");' in PAGE
      and "uint32_t pv = cr_page_ok(c->page, (uint32_t)(sizeof PAGES / sizeof PAGES[0]));" in PAGE
      and 'd = ap(d, "  PAGE "); d = crid(d, full ? pv : CR_ID_UNKNOWN);' in PAGE
      and 'd = af(b, "STK ", c->stk_used, full ? CR_DEC : CR_NA);' in PAGE
      and 'd = ap(d, " ENG "); d = crid(d, full ? cr_eng_ok(cr_ic_eng(c->icfg)) : CR_ID_UNKNOWN);' in PAGE
      and 'd = af(d, " AUD ", cr_ic_lost(c->icfg), full ? CR_DEC : CR_NA);' in PAGE
      and 'd = ap(b, "GR   "); d = crid(d, full ? cr_gx_id(c->gx) : CR_ID_UNKNOWN);' in PAGE
      and 'd = af(d, " H ", cr_gx_h(c->gx), full ? CR_DEC : CR_NA);' in PAGE
      and 'd = af(d, " L ", cr_gx_kind(c->gx), full ? CR_DEC : CR_NA);' in PAGE
      and 'd = af(b, "C1 ", cr_ic_c1(c->icfg), full ? CR_BYTE : CR_NA);' in PAGE
      and 'd = af(d, " PK ", cr_ic_peak(c->icfg), full ? CR_BYTE : CR_NA);' in PAGE)
check("ISR context on the C1 row: ssp test (INISR) decides in a PART capture",
      'if (full ? (cr_ic_in(c->icfg) || cr_in_isr(c)) : cr_in_isr(c))' in PAGE)
check("page 2 labels the PART words TR/RE/RX/SF (the trace labels only when FULL)",
      'static const char *const lab[8] = { "TR ", "RE ", "RX ", "SF ", "TR ", "TR ", "TR ", "TR " };' in PAGE
      and 'if (!full && i == 3u)' in PAGE and 'w = c->icfg;' in PAGE)

if bad:
    print(f"partctx-src: FAILED ({bad})")
    sys.exit(1)
print("crash part ctx source test passed")
