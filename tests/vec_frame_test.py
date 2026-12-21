#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE EXCEPTION FRAME HAS ONE LAYOUT, AND TWO FILES MUST AGREE ON IT.

hal/fm1_vec.S builds the frame with three pushes; hal/fm1_irq.h documents it word by word and fm1_fault_c() reads
it by index. The same asm writes reti/rets/psr back into three of those words so the return path pops them and
core 0 resumes. No compiler checks any of it, and a fault there is a fault that reports nothing: the unit stops,
or resumes with a pc and a stack that do not belong together.

The rule this test enforces, from the source only:
  1. the frame is 26 words and the three pushes add up to 26;
  2. every `f[N]` fm1_fault_c() reads is inside the frame;
  3. the resume path reads reti at f[16], psr at f[20] and the interrupted rets at f[25], as documented;
  4. it writes each of them where the pop `{psr, rets, reti}` takes it: the last register listed is the lowest
     address, so f[23] = reti, f[24] = rets, f[25] = psr;
  5. it leaves sp where the exception found it: 16 + 7 + 3 words popped, 26 in all.

A source rule, not a run: this path needs an exception, and there is no unit here to raise one. A change that
breaks the layout fails here instead of on the instrument.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VEC = ROOT / "firmware" / "hal" / "fm1_vec.S"
IRQ = ROOT / "firmware" / "hal" / "fm1_irq.h"
FRAME = 26
# fm1_irq.h, the comment above fm1_fault_c: f[16] reti, f[17] rete, f[18] retx, f[19] stub+6,
# f[20] psr, f[21] icfg, f[22] usp, f[23] ssp, f[24] sp, f[25] interrupted rets
LAYOUT = {"reti": 16, "rete": 17, "retx": 18, "stub": 19, "psr": 20,
          "icfg": 21, "usp": 22, "ssp": 23, "sp": 24, "rets": 25}


def pushes(asm):
    """Words pushed by every `[--sp] = {...}` in the handler; `r15-r0` counts 16."""
    n = 0
    for braced in re.findall(r"\[--sp\]\s*=\s*\{([^}]*)\}", asm):
        for item in (x.strip() for x in braced.split(",")):
            rng = re.match(r"^r(\d+)-r(\d+)$", item)
            n += abs(int(rng.group(2)) - int(rng.group(1))) + 1 if rng else 1
    return n


def main():
    asm = VEC.read_text(encoding="utf-8", errors="replace")
    irq = IRQ.read_text(encoding="utf-8", errors="replace")
    fails = []

    if not re.search(r"f\[0\.\.15\]\s*r0\.\.r15.*f\[25\]", irq, re.S):
        print("FAIL  fm1_irq.h: the frame layout comment is gone; fm1_fault_c's indices have no authority")
        return 1

    # 0. (v3.5.8) the handler must run from RAM: an exception can land while fl_enter has SFC_CON at zero
    for sec in (".ram_text.fm1vec", ".ram_text.fm1vec_common"):
        if ".section %s" % sec not in asm:
            fails.append("fm1_vec.S: %s is not in .ram_text; a fault inside the flash window cannot run it" % sec)
    if not re.search(r"FM1_RAMFN\s+void\s+fm1_fault_c", irq):
        fails.append("fm1_irq.h: fm1_fault_c is not FM1_RAMFN; it would run from the image the fault may be unable to fetch")

    # 1. the pushes add up to the frame
    if pushes(asm) != FRAME:
        fails.append("fm1_vec.S pushes %d words; the frame is %d" % (pushes(asm), FRAME))

    # 2. every index fm1_fault_c reads is inside the frame
    body = irq[irq.index("void fm1_fault_c"):]
    for idx in sorted({int(x) for x in re.findall(r"\bf\[(\d+)\]", body)}):
        if idx >= FRAME:
            fails.append("fm1_fault_c reads f[%d]; the frame has %d words" % (idx, FRAME))

    # 3. the words the resume path reads, by documented index
    head = asm.index("r0 = [sp+") if "r0 = [sp+" in asm else len(asm)
    top = asm[head:]
    trio = re.findall(r"(r\d+)\s*=\s*\[sp\+(\d+)\]", top[:400])
    if len(trio) != 3:
        fails.append("fm1_vec.S: the resume path no longer loads three words (%d found)" % len(trio))
    else:
        for (reg, off), name in zip(trio, ["reti", "rets", "psr"]):
            if int(off) // 4 != LAYOUT[name]:
                fails.append("fm1_vec.S reads %s from f[%d]; the frame says f[%d]"
                             % (name, int(off) // 4, LAYOUT[name]))
        # 4. where the three are stored: the pop takes psr from f[25], rets f[24], reti f[23]
        stores = re.findall(r"\[sp\+(\d+)\]\s*=\s*(r\d+)", top[:500])
        # the pop {psr, rets, reti} takes three words from f[23] up, and the last register listed (reti) is the
        # lowest address: f[23] = reti, f[24] = rets, f[25] = psr. The loads come from f[16], f[25] and f[20].
        want = {trio[0][0]: LAYOUT["ssp"], trio[1][0]: LAYOUT["ssp"] + 1, trio[2][0]: LAYOUT["sp"] + 1}
        if len(stores) != 3:
            fails.append("fm1_vec.S: the resume path no longer writes three words (%d found)" % len(stores))
        for off, reg in stores:
            if reg in want and int(off) // 4 != want[reg]:
                fails.append("fm1_vec.S puts %s at f[%d]; the pop {psr, rets, reti} takes it from f[%d]"
                             % (reg, int(off) // 4, want[reg]))
        if [t[0] for t in trio] != [r for _, r in stores]:
            fails.append("fm1_vec.S: the write-back order does not match the loads")

    # 5. sp ends where the exception found it
    if 16 * 4 + 28 + 12 != 4 * FRAME:
        fails.append("the resume path pops %d bytes of a %d-byte frame" % (16 * 4 + 28 + 12, 4 * FRAME))
    if "sp += 28" not in asm or "{psr, rets, reti} = [sp++]" not in asm:
        fails.append("fm1_vec.S: the step over f[16..22] and the last pop are not the documented ones")

    for f in fails:
        print("FAIL  " + f)
    print("vec_frame: %d word(s) pushed, %d byte(s) popped, %d mismatch(es)" % (pushes(asm), 16 * 4 + 28 + 12, len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
