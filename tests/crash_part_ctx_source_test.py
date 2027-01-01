#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 P0 2026-12-30) SOURCE CONTRACT OF THE PART CAPTURE FIX.

Host checks read the firmware sources (no target build): the RAM block stores, in order, what the v3.6.17 PART
capture lacked, and the tail keeps its stores and the ISR context. The decoding, the sentinel and the second-fault
policy run in tests/crash_part_ctx_test.c; the tool's reading of a PART record is tested in
tests/crash_tool_layout_test.py; the page's invariants live in tests/crash_stability_test.py.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IRQ = (ROOT / "firmware/hal/fm1_irq.h").read_text(encoding="utf-8", errors="replace")
CRH = (ROOT / "firmware/hal/fm1_crash.h").read_text(encoding="utf-8", errors="replace")
CI = (ROOT / "firmware/src/crash_info.h").read_text(encoding="utf-8", errors="replace")
PAGE = (ROOT / "firmware/src/ui_dxb_crash.c").read_text(encoding="utf-8", errors="replace")

bad = 0


def check(what, ok):
    global bad
    print(f"partctx-src: {what:<74} {'ok' if ok else 'FAIL'}")
    if not ok:
        bad += 1


def nocomment(s):
    return re.sub(r"/\*.*?\*/", "", s, flags=re.S)


a = IRQ.index("fm1_crash.nested = (uint8_t)(fm1_cr_marks")
defn = IRQ.index("static void fm1_fault_tail(uint32_t *f)\n{")
ram = nocomment(IRQ[a:IRQ.rindex("fm1_fault_tail(f);", a, defn) + len("fm1_fault_tail(f);")])
tl = nocomment(IRQ[defn:IRQ.index("fm1_fault(&fm1_crash);", defn)])

check("flag FM1_CR_INISR is bit 7, the one that was free", "#define FM1_CR_INISR   0x80u" in CRH)
check("INISR comes from ssp inside the supervisor stack and is written before the magic",
      "if (f[23] >= FM1_SSTACK_LO && f[23] < FM1_SSTACK_TOP)\n        fm1_crash.nested |= FM1_CR_INISR;" in ram
      and ram.index("FM1_CR_INISR") < ram.index("fm1_crash.magic = FM1_CRASH_MAGIC"))
check("RAM block keeps rete/retx in etm[1]/etm[2] and writes the STKT sentinel on every capture",
      ram.index("fm1_crash.etm[1] = f[17];") < ram.index("fm1_crash.etm[2] = f[18];") < ram.index("fm1_crash.etm[3] = 0x53544B54u;")
      and ram.index("fm1_crash.etm[3] = 0x53544B54u;") < ram.index("if (u >= FM1_USTACK_LO && u + 4u <= FM1_USTACK_TOP)"))
check("icfg gets the raw SFC_CON before the bounded busy wait and the same tail test",
      "fm1_crash.icfg = FM1_SFC_CON_R;" in ram
      and ram.index("fm1_crash.icfg = FM1_SFC_CON_R;") < ram.index("uint32_t n = 20000u;")
      < ram.index("while ((int32_t)FM1_SFC_CON_R < 0 && --n)") < ram.index("if ((int32_t)FM1_SFC_CON_R > 0)")
      and ram.index("if ((int32_t)FM1_SFC_CON_R > 0)") < ram.index("fm1_fault_tail(f);"))
check("the RAM block calls nothing but the guarded tail, once, and does not pack icfg itself",
      ram.count("fm1_fault_tail(f);") == 1 and "fm1_dbg_pack" not in ram and "fm1_crash_take" not in ram)
check("the tail overwrites icfg with fm1_dbg_pack() and all four etm words before anything else",
      "fm1_crash.icfg = fm1_dbg_pack();" in tl and "for (i = 0; i < 4u; i++)" in tl
      and "fm1_crash.etm[i] = FM1_ETM_PC(i);" in tl
      and tl.index("fm1_crash.icfg = fm1_dbg_pack();") < tl.index("fm1_crash.etm[i] = FM1_ETM_PC(i);"))
check("the tail keeps the RAM block's ISR context in nested",
      "fm1_crash.nested = (uint8_t)(fm1_cr_marks | (fm1_crash.nested & FM1_CR_INISR));" in tl)
check("the crash page names ISR also from FM1_CR_INISR (P0 FASE 3/5), not only from the audio flag",
      "FM1_CR_INISR" not in PAGE and "cr_ic_in(c->icfg) || cr_in_isr(c)" in PAGE
      and "static uint32_t cr_in_isr(const fm1_crash_t *c)" in CI)
# (P0 2026-12-31) FULL capture keeps the raw fault words in a compact .noinit copy before the tail overwrites
# icfg/etm, and page 2 shows them only when magic and count match the current incident.
check("forensic copy is 28 B in .noinit with its magic written last",
      "_Static_assert(sizeof(fm1_fc_t) == 28" in CRH
      and 'static fm1_fc_t fm1_fc __attribute__((section(".noinit"), used));' in CRH)
check("tail copies raw SFC/rete/retx and PC limits before overwriting icfg and etm",
      tl.index("fm1_fc.sfc = fm1_crash.icfg;") < tl.index("fm1_crash.icfg = fm1_dbg_pack();")
      and tl.index("fm1_fc.rete = fm1_crash.etm[1];") < tl.index("for (i = 0; i < 4u; i++)")
      and tl.index("fm1_fc.retx = fm1_crash.etm[2];") < tl.index("for (i = 0; i < 4u; i++)")
      and "fm1_fc.magic = FM1_FC_MAGIC;" in tl and "fm1_fc.count = fm1_crash.count;" in tl
      and "fm1_fc.lim0l" in tl and "fm1_fc.lim0h" in tl
      and "FM1_PC_LIMIT1" not in tl and "lim1l" not in CRH)
check("page 2 shows SF/RX/RE/L0/L1 only with matching magic and count",
      "fm1_fc.magic == FM1_FC_MAGIC && fm1_fc.count == c->count" in PAGE
      and all(s in PAGE for s in ('"SF "', '"RX "', '"RE "', '"L0 "', '"L1 "')))
check("CPU exception (vector 1) without cause bits is named separately from a plain IRQ",
      "CR_K_CPU" in CI and "if (c->vec == 1u) return CR_K_CPU;" in CI
      and 'case CR_K_CPU: return "CPU EXCEPTION";' in CI)

if bad:
    print(f"partctx-src: FAILED ({bad})")
    sys.exit(1)
print("crash part ctx source test passed")
