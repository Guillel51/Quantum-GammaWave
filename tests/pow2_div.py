#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1 2026-12-23) NO DIVIDE WHERE A SHIFT GIVES THE SAME NUMBER.

    tests/pow2_div.py [DIS]            count and name the sites, exit 1 if there are more than the record
    tests/pow2_div.py DIS --record     write tests/pow2_div_baseline.txt from this image

The pi32v2 build has no divide instruction: `r0 = r0 / r1` is a call into a software routine, so a source
`x / 2u` is the most expensive way to write `x >> 1`. This test reads `build/felucca.dis`, finds every
`rX = rA / rB` whose divisor register was loaded with a power of two just before it, and refuses to let
that number grow.

Why a count and not a proof: the disassembly cannot say whether the operand is signed, and `>>` on a
negative signed value rounds toward minus infinity while `/` truncates toward zero. Every site this test
was written for was unsigned or provably non-negative, and each one was changed by hand with its reason in
the commit. The count is the guard against a new one appearing; the sign of a new one is the reviewer's.

Class of the number (AGENTS.md §4): **AC791N, static**. It is a count of instructions in the pi32v2 image,
not cycles and not a measurement on an FM-1.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = ROOT / "tests" / "pow2_div_baseline.txt"
LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
DIV = re.compile(r"r(\d+) = r(\d+) / r(\d+)")
IMM = re.compile(r"r(\d+) = (-?\d+)\s")


def sites(path):
    """[(function, divisor)]: a divide whose divisor register held a power of two two instructions before"""
    out, cur, last = [], None, {}
    for line in open(path, encoding="utf-8", errors="replace"):
        m = LABEL.match(line.strip())
        if m:
            cur, last = m.group(1), {}
            continue
        m = INSN.match(line)
        if not m or cur is None:
            continue
        t = m.group(3).strip()
        mi = IMM.match(t)
        if mi:
            last[mi.group(1)] = int(mi.group(2))
        md = DIV.match(t)
        if md:
            v = last.get(md.group(3))
            if v and v > 1 and (v & (v - 1)) == 0:
                out.append((cur, v))
    return out


def main(argv):
    dis = next((a for a in argv if not a.startswith("-")), "build/felucca.dis")
    if not Path(dis).exists():
        print(f"pow2_div: skip ({dis} missing: the target build writes it)")
        return 0
    found = sites(dis)
    per = {}
    for fn, v in found:
        per[fn] = per.get(fn, 0) + 1
    if "--record" in argv:
        lines = ["# (FASE 1) divides by a power of two in the pi32v2 image: a shift gives the same number when",
                 "# the operand is unsigned. Tests/pow2_div.py refuses to let this grow. AC791N, static.",
                 f"total {len(found)}"]
        lines += [f"{fn} {n}" for fn, n in sorted(per.items())]
        BASE.write_text("\n".join(lines) + "\n")
        print(f"pow2_div: recorded {len(found)} sites in {BASE.relative_to(ROOT)}")
        return 0
    if not BASE.exists():
        print(f"pow2_div: no baseline ({BASE.relative_to(ROOT)} missing): run --record")
        return 2
    rec = {}
    for line in BASE.read_text().splitlines():
        p = line.split()
        if len(p) == 2 and not line.startswith("#"):
            rec[p[0]] = int(p[1])
    old = rec.pop("total", None)
    print(f"pow2_div: {dis} (AC791N, static): {len(found)} divides by a power of two, recorded {old}")
    bad = []
    for fn, n in sorted(per.items()):
        if n > rec.get(fn, 0):
            bad.append(f"{fn}: {rec.get(fn, 0)} -> {n}")
            print(f"  FAIL {fn:32s} {rec.get(fn, 0):3d} -> {n:3d}")
    if old is not None and len(found) > old:
        bad.append(f"total {old} -> {len(found)}")
    for b in bad:
        print("  " + b)
    if bad:
        print("pow2_div: a new divide by a power of two: use >> where the operand is unsigned, or --record")
        return 1
    print("pow2_div: ok -- no divide by a power of two was added")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
