#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 P0 2026-12-30) SOURCE CONTRACT OF THE PART CAPTURE FIX.

Host checks read the firmware sources and the tool (no target build): the RAM block stores, in order, what the
v3.6.17 PART capture lacked; the tail keeps its stores and commit mark; the page is NOT touched (the pages module
had 12 B free and §9 conditions the UI change on not compromising it: the record and tools/fm1_crash.py say which
PART words are this incident's). Companion of tests/crash_part_ctx_test.c (decoding + second fault at every point,
compiled), tests/crash_stability_test.py, tests/crash_tool_layout_test.py and tests/fm1_crash_tool_test.py.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IRQ = (ROOT / "firmware/hal/fm1_irq.h").read_text(encoding="utf-8", errors="replace")
CRH = (ROOT / "firmware/hal/fm1_crash.h").read_text(encoding="utf-8", errors="replace")
PAGE = (ROOT / "firmware/src/ui_dxb_crash.c").read_text(encoding="utf-8", errors="replace")
INFO = (ROOT / "firmware/src/crash_info.h").read_text(encoding="utf-8", errors="replace")
TOOL = (ROOT / "tools/fm1_crash.py").read_text(encoding="utf-8", errors="replace")

bad = 0


def check(what, ok):
    global bad
    print(f"partctx-src: {what:<74} {'ok' if ok else 'FAIL'}")
    if not ok:
        bad += 1


def nocomment(s):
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
check("etm[1] = f[17] (rete) and etm[2] = f[18] (retx) in the RAM block",
      ram.index("fm1_crash.etm[1] = f[17];") < ram.index("fm1_crash.etm[2] = f[18];"))
check("icfg gets the raw SFC_CON in the RAM block, before the tail decision",
      "fm1_crash.icfg = FM1_SFC_CON_R;" in ram
      and ram.index("fm1_crash.icfg = FM1_SFC_CON_R;") < ram.index("if ((int32_t)FM1_SFC_CON_R > 0)"))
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
check("the tail keeps the RAM block's ISR context in nested",
      "fm1_crash.nested = (uint8_t)(fm1_cr_marks | (fm1_crash.nested & FM1_CR_INISR));" in tl)
check("FULL is still the last field store, after stk_used and before the log add",
      tl.index("FM1_CR_FULL") > tl.index("fm1_crash.stk_used") and tl.index("FM1_CR_FULL") < tl.index("fm1_crash_log_add"))
check("record stays 96 bytes (a flag bit was free; no field added)",
      "sizeof(fm1_crash_t) == 96" in CRH or "sizeof(fm1_crash_t), 96" in CRH)

check("cr_in_isr reads FM1_CR_INISR", "cr_in_isr(const fm1_crash_t *c) { return (c->nested & FM1_CR_INISR) != 0u; }" in INFO)
check("the crash page is untouched (pages module at +12 B: §9 conditions the UI change on its budget)",
      "FM1_CR_INISR" not in PAGE and "cr_in_isr" not in PAGE and '? "" : " PART"' in PAGE)

check("the tool says what a PART record holds and what it does not",
      "ARE not this incident's" in TOOL.replace("are NOT", "ARE not") or "NOT this incident's" in TOOL)
check("the tool explains a PART FAULT",
      "PART capture: only the RAM block's words" in TOOL)
check("the tool names the RAM block words it keeps (etm[1]=rete, etm[2]=retx)",
      "etm[1]=rete" in TOOL and "etm[2]=retx" in TOOL)

if bad:
    print(f"partctx-src: FAILED ({bad})")
    sys.exit(1)
print("crash part ctx source test passed")
