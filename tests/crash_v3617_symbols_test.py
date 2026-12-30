# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 P0 2026-12-30) The v3.6.17 capture, symbolized against the exact ELF's own symbol table.

Reads artifacts/forensics/v3.6.17/elf_symbols.json (llvm-nm of the v3.6.17 ELF, artifact ac791n-c5312882,
run 52602937379), the committed disassembly excerpts, the raw transcript and the firmware header the sentinel
comes from. Checks the claims of docs/FORENSICS_CPU_EXCEPTION_V3.6.17.md:

  PC raw 0x02871310 -> CR_PC_FLAG cleared -> 0x02071310 = graph_slicer + 0x128, `04 8a goto`, code below _ecode
  RETS 0x0201407A   -> fm1_alnk0_irq + 0x18, the instruction after `call fm1_ticks` at +0x14
  fm1_ticks is a leaf: loads r0 and returns with rts, never writes rets
  isr_alnk0 saves/restores {psr, rets, reti} around the call to fm1_alnk0_irq
  usp 0x01C799DC is in the user stack; fm1_fault_c lives in the RAM fault block
  fm1_guard_enable's PC windows: XIP [0x02000120, _etext) and RAM [_rt_start, _hot_end - 1], which hold the image's
  XIP code, the fault block and core 1's code; core 1 starts with both windows open (fm1_guard_pc_open) and the guard
  re-arms FM1_GUARD_PC after the handshake
No ELF needed at run time: the symbols and the excerpts are the artifact. A truncated symbol, a moved offset or a
changed instruction byte fails here instead of silently re-labelling a photo.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "artifacts" / "forensics" / "v3.6.17"
SYMS = json.loads((ART / "elf_symbols.json").read_text(encoding="utf-8"))

bad = 0


def check(what, ok):
    global bad
    print("v3617elf: %-72s %s" % (what, "ok" if ok else "FAIL"))
    if not ok:
        bad += 1


def a(name):
    return int(SYMS[name]["addr"], 16)


def insns(fname):
    """[(addr, raw bytes, text)] of a committed excerpt, in listing order."""
    out = []
    pat = re.compile(r"^\s*([0-9a-f]+):\s+([0-9a-f ]+?)\s{2,}(.*)$")
    for l in (ART / fname).read_text(encoding="utf-8").splitlines():
        m = pat.match(l)
        if m:
            out.append((int(m.group(1), 16), " ".join(m.group(2).split()), m.group(3).strip()))
    return out


def at(fname, addr):
    return next(((raw, text) for ad, raw, text in insns(fname) if ad == addr), ("", ""))


def next_addr(fname, addr, n):
    seq = [ad for ad, _, _ in insns(fname)]
    return seq[seq.index(addr) + n]


# the table is the v3.6.17 ELF: the four anchors the report names
anchors = {"graph_slicer": (0x020711e8, 0x412), "fm1_alnk0_irq": (0x02014062, 0x226),
           "_etext": (0x0208d438, 0), "_ecode": (0x02073330, 0)}
check("the table is the v3.6.17 ELF: graph_slicer, fm1_alnk0_irq, _etext and _ecode as in the report",
      all((a(k), SYMS[k]["size"]) == v for k, v in anchors.items()))

# PC
norm = 0x02871310 & ~0x00800000
check("PC is graph_slicer + 0x128 (0x02071310)", norm - a("graph_slicer") == 0x128)
raw, pc = at("disasm_pc_02071310.txt", norm)
check("the instruction at PC is 04 8a: goto 0x02071326 (graph_slicer+0x13E)",
      raw == "04 8a" and pc.startswith("goto") and "2071326" in pc)
check("PC is inside the guard XIP window [0x02000120, _etext] and below _ecode (code)",
      0x02000120 <= norm < a("_etext") and norm < a("_ecode"))

# RETS
rets = 0x0201407A
call = at("disasm_rets_0201407a.txt", a("fm1_alnk0_irq") + 0x14)[1]
check("RETS is fm1_alnk0_irq + 0x18, the instruction after `call fm1_ticks` at +0x14",
      rets - a("fm1_alnk0_irq") == 0x18 and
      a("fm1_alnk0_irq") + 0x14 == 0x02014076 and call.startswith("call") and "fm1_ticks" in call and
      next_addr("disasm_rets_0201407a.txt", 0x02014076, 1) == rets)
check("the instruction at RETS is r7 = r0 (the return of that call)",
      at("disasm_rets_0201407a.txt", rets)[1] == "r7 = r0")
check("fm1_ticks is the leaf that call targets (0x02001b76), loads r0 and returns with rts",
      call.count("2001b76") == 1 and at("disasm_fm1_ticks.txt", a("fm1_ticks"))[1].startswith("r0 = ") and
      next_addr("disasm_fm1_ticks.txt", a("fm1_ticks"), 2) == a("fm1_ticks") + 8 and
      at("disasm_fm1_ticks.txt", a("fm1_ticks") + 8)[1] == "rts")
wrapper = insns("disasm_isr_alnk0_wrapper.txt")
w = [t for _, _, t in wrapper[[ad for ad, _, _ in wrapper].index(a("isr_alnk0")):]][:7]
check("isr_alnk0 saves {psr, rets, reti} and {r3-r0}, calls, restores both and rti",
      len(w) == 7 and w[0] == "[--sp] = {psr, rets, reti}" and w[1] == "[--sp] = {r3-r0}" and
      w[2].startswith("call") and "fm1_alnk0_irq" in w[2] and w[3] == "{r3-r0} = [sp++]" and
      w[4] == "{psr, rets, reti} = [sp++]" and w[5] == "csync" and w[6] == "rti")
check("the wrapper is below _ecode (code, not data)", a("isr_alnk0") < a("_ecode"))

# the sentinel and the PV words
check("the sentinel is the firmware's 0x53544B54u and the photo's word is the raw transcription 5354AB54",
      "0x53544B54u" in (ROOT / "firmware" / "hal" / "fm1_irq.h").read_text(encoding="utf-8", errors="replace") and
      "5354AB54" in (ART / "transcript_raw.txt").read_text(encoding="utf-8", errors="replace"))
check("PV 0xB3971698 / 0xC5131BBC are outside XIP and RAM",
      all(not (0x02000000 <= w < a("_etext")) and not (0x01C00000 <= w < 0x01C80000)
          for w in (0xB3971698, 0xC5131BBC)))

# the stack window and the RAM fault block of the exact ELF
check("usp 0x01C799DC is inside [_ustack_lo, _ustack_top]",
      a("_ustack_lo") <= 0x01C799DC <= a("_ustack_top"))
check("fm1_fault_c lives inside the RAM fault block [_rf_start, _rf_end)",
      a("_rf_start") <= a("fm1_fault_c") < a("fm1_fault_c") + SYMS["fm1_fault_c"]["size"] <= a("_rf_end"))

# fm1_guard_enable's PC windows, and how core 1 is started (firmware/hal/fm1_guard.h, fm1_multicore.h)
GUARD = (ROOT / "firmware" / "hal" / "fm1_guard.h").read_text(encoding="utf-8", errors="replace")
MC = (ROOT / "firmware" / "hal" / "fm1_multicore.h").read_text(encoding="utf-8", errors="replace")
xlo, xhi = 0x02000120, a("_etext")
rlo, rhi = a("_rt_start"), a("_hot_end") - 1
check("guard XIP window is [0x02000120, _etext) and holds the image's XIP code, not only the PC",
      "FM1_PC_LIMIT0_L = 0x02000120u;" in GUARD and
      "FM1_PC_LIMIT0_H = (uint32_t)(uintptr_t)_etext;" in GUARD and
      xlo <= norm < xhi and a("_ecode") < xhi and
      all(xlo <= a(k) < xhi for k in ("graph_slicer", "fm1_alnk0_irq", "isr_alnk0", "fm1_fault_tail")))
check("guard RAM window is [_rt_start, _hot_end - 1]: the fault block and core 1's code are inside it",
      "FM1_PC_LIMIT1_L = re > rs ? rs : 0x02000120u;" in GUARD and
      "FM1_PC_LIMIT1_H = re > rs ? re - 1u : (uint32_t)(uintptr_t)_etext;" in GUARD and
      rlo == a("_rf_start") and 0x01C00000 <= rlo <= rhi < 0x02000000 and rhi < a("_sstack_lo") and
      a("_rf_end") - 1 <= rhi and rlo <= a("fm1_c1_main") and
      a("fm1_c1_main") + SYMS["fm1_c1_main"]["size"] - 1 <= rhi and
      a("_rt_start") < a("_rt_end") == a("_c1t_start") and a("_c1t_end") == a("_hot_start") == a("_hot_end"))
check("core 1 starts with both PC limits open (0..0xFFFFFFFF) and FM1_GUARD_PC re-arms right after the handshake",
      all(s in GUARD for s in ("FM1_PC_LIMIT0_L = 0u;", "FM1_PC_LIMIT0_H = 0xFFFFFFFFu;",
                               "FM1_PC_LIMIT1_L = 0u;", "FM1_PC_LIMIT1_H = 0xFFFFFFFFu;")) and
      0 <= MC.index("fm1_guard_pc_open();") < MC.index("FM1_C1_CON |= 8u;") <
      MC.index("fm1_guard_enable(FM1_GUARD_PC);") < MC.index("fm1_mc_selftest()"))

if bad:
    print("v3.6.17 symbols test FAILED (%d)" % bad)
    sys.exit(1)
print("v3.6.17 symbols test passed")
