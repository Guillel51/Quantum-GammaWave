#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""tools/stack_scan.py: a call through a register is counted and warned, never a silent 0 B.

The walk builds a static worst-case stack from the disassembly. A `call rN` has no static target, and before
(FASE 4/10 2026-12-27) the edge simply disappeared: a function whose deepest path ran through the graph dispatcher's
table read as its own frame, and the chain looked complete. These checks are on the tool itself, on the host, with a
synthetic listing: the real image is scanned by `target build` (`tools/stack_scan.py ... --gate`).
"""
import importlib.util
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "tools"))          # (FASE 4/10) the tools import stack_parse from their own folder
bad = 0


def check(what, ok, extra=""):
    global bad
    print("%-74s %s %s" % (what, "ok" if ok else "FAIL", extra))
    if not ok:
        bad += 1


def load():
    spec = importlib.util.spec_from_file_location("stack_scan", ROOT / "tools" / "stack_scan.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    ss = load()

    ins = defaultdict(list)
    ins[0x1000].append("[--sp] = {r7, r6, r5, r4}")      # 16 B of frame
    ins[0x1004].append("call r2")                        # through a register: no target
    ins[0x1008].append("call 32 <leaf : 1020>")          # one direct call it can follow (the listing's own shape)
    ins[0x1020].append("[--sp] = {r7, r6}")              # 8 B
    syms = [(0x1000, 0x20, "disp"), (0x1020, 0x10, "leaf")]

    # (FASE 4/10 2026-12-28) THE FRAME, THE EDGES AND THE REGISTER CALLS ARE tools/stack_parse.py's NOW, one model for
    # the three stack tools. These checks moved with them; the tool's own report is still read below.
    import stack_parse
    img = stack_parse.Image(ins, syms)
    check("the frame is still the prologue's", img.frames["disp"] == 16, "%d" % img.frames["disp"])
    check("the indirect call is counted, not dropped", img.indirect["disp"] == 1, "%d" % img.indirect["disp"])
    check("the direct call is still followed", img.calls["disp"] == [0x1020], str(img.calls["disp"]))
    check("a function with no register call counts none",
          img.indirect["leaf"] == 0 and img.frames["leaf"] == 8,
          "%d / %d" % (img.indirect["leaf"], img.frames["leaf"]))

    with tempfile.TemporaryDirectory() as d:
        dis = Path(d) / "x.dis"
        elf = Path(d) / "x.elf"
        # the three roots the gate asks for, so the only thing left to look at is the register call
        dis.write_text("fm1_main:\n    0f00:    00 00    call 32 <fm1_alnk0_irq : 1000>\n"
                       "fm1_alnk0_irq:\n    1000:    00 00    [--sp] = {r7, r6, r5, r4}\n"
                       "    1004:    00 00    call r2\n"
                       "leaf:\n    1020:    00 00    [--sp] = {r7, r6}\n"
                       "fm1_timer5_irq:\n    1040:    00 00    [--sp] = {r7}\n"
                       "fm1_c1_main:\n    1060:    00 00    call r3\n"          # core 1: no frame, only a register call
                       "end_of_test:\n    1070:    00 00    nop\n",   # gives the last root a size, as a real listing does
                       encoding="utf-8", newline="\n")
        elf.write_text("", encoding="utf-8", newline="\n")
        out = subprocess.run([sys.executable, str(ROOT / "tools" / "stack_scan.py"), str(dis), str(elf),
                              "--gate"], capture_output=True, text=True)
        txt = out.stdout + out.stderr
        check("the row marks the chain as a lower bound", "~" in txt)
        check("the report says how many register calls it saw and that it is a lower bound",
              "indirect calls" in txt and "LOWER BOUND" in txt)
        check("the warning does not fail the gate", out.returncode == 0, "exit %d" % out.returncode)
        check("a root with no frame and only a register call reads `unknown`, not `0 B`",
              "unknown" in txt and "0 B" not in txt.split("indirect calls")[0])

    print("stack scan: %s" % ("FAILED" if bad else "passed"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
