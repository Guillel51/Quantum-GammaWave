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
LOOP_BASE = ROOT / "tests" / "audio_div_loop_baseline.txt"
# (FASE 1 2026-12-23) the audio paths as tests/target_budget.py states them: a copy, not an import, so this test
# reads the image alone; tests/pow2_div_test.py keeps the two lists equal.
PATHS = {
    "DRUM_PATH": ["dx_run", "dx_layer", "dx_run_sn", "drum_render", "drum_out", "drum_side_ramp",
                  "drum_side_add", "drum_add", "drum_mix"],
    "BLOCK_PATH": ["mix_block", "trk_preset_changed", "events_block", "rev_room", "rev_room_mod",
                   "rev_room_mod_soft"],
    "FM6_PATH": ["fm6_render", "fm6_op_run", "fm6_op_fb", "fm6_env_advance", "fm6_penv_advance",
                 "fm6_mant", "fm6_note_of", "fm6_carriers", "fm6_done"],
}
LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
DIV = re.compile(r"r(\d+) = r(\d+) / r(\d+)")
IMM = re.compile(r"r(\d+) = (-?\d+)\s")
TARGET = re.compile(r"goto -?\d+ <[^>]*: ([0-9a-f]+) >")
DIVIDES = re.compile(r"= r\d+ / r\d+")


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


def path_functions(path):
    """{name: [(addr, text)]} for the audio paths' functions only (a label starting with '.' stays inside one)"""
    want = {n for names in PATHS.values() for n in names}
    out, cur = {}, None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = LABEL.match(line.strip())
        if m:
            cur = out.setdefault(m.group(1), []) if m.group(1) in want else None
            continue
        m = INSN.match(line)
        if cur is not None and m and not m.group(3).lstrip().startswith("<"):
            cur.append((int(m.group(1), 16), m.group(3).strip()))
    return out


def loop_bodies(insns):
    """[(head, {addr})]: the instructions a loop runs, as tests/target_budget.py decides a loop.

    A backward branch is a loop when it is conditional, or when the span it closes holds a branch that leaves it
    (a `for (;;)` whose exit is a `break`); `-tail-dup-size=0` makes the compiler's shared tails jump back to the
    start of the block, which would otherwise charge the rest of the function to a "loop"."""
    lo = insns[0][0]
    back = []
    for a, t in insns:
        m = TARGET.search(t)
        if m and lo <= int(m.group(1), 16) < a:
            back.append((int(m.group(1), 16), a, t))
    span = {}
    for h, a, _t in back:
        span[h] = max(span.get(h, a), a)

    def leaves(h):
        for a, t in insns:
            if h <= a <= span[h] and t.startswith("if"):
                m = TARGET.search(t)
                if m and not (h <= int(m.group(1), 16) <= span[h]):
                    return True
        return False

    heads = {}
    for h, a, t in back:
        if t.startswith("if") or leaves(h):
            heads[h] = max(heads.get(h, a), a)
    at = dict(insns)
    order = [a for a, _ in insns]
    nxt = {order[i]: (order[i + 1] if i + 1 < len(order) else None) for i in range(len(order))}
    out = []
    for h, e in heads.items():
        seen, stack = set(), [h]
        while stack:
            a = stack.pop()
            if a in seen or a not in at:
                continue
            seen.add(a)
            t = at[a]
            m = TARGET.search(t)
            if m and h <= int(m.group(1), 16) <= e:
                stack.append(int(m.group(1), 16))
            if t.startswith("goto") or "{pc," in t or t.startswith("return"):
                continue
            nx = nxt.get(a)
            if nx is not None and nx <= e:
                stack.append(nx)
        out.append((h, seen))
    return out


def loop_divides(path):
    """{function: [addr]}: a divide the image put inside one of the function's loops"""
    out = {}
    for fn, insns in path_functions(path).items():
        if not insns:
            continue
        bodies = loop_bodies(insns)
        for a, t in insns:
            if DIVIDES.search(t) and any(a in body for _h, body in bodies):
                out.setdefault(fn, []).append(a)
    return out


def check_loops(dis, argv):
    """the audio paths: print every divide inside a loop, refuse to let the count per function grow"""
    found = loop_divides(dis)
    per = {fn: len(v) for fn, v in found.items()}
    total = sum(per.values())
    for fn in sorted(per):
        where = ", ".join(f"{a:x}" for a in found[fn])
        print(f"  loop divide {fn:22s} {per[fn]:2d}  at {where}")
    if "--record" in argv:
        lines = ["# (FASE 1 2026-12-23) divides inside a loop of an audio path (DRUM_PATH, BLOCK_PATH, FM6_PATH),",
                 "# counted by tests/pow2_div.py from build/felucca.dis. A divide outside a loop is paid once;",
                 "# one inside a per-sample loop is paid every sample of every block. The test refuses to let",
                 "# these grow. AC791N, static.",
                 f"total {total}"]
        lines += [f"{fn} {n}" for fn, n in sorted(per.items())]
        LOOP_BASE.write_text("\n".join(lines) + "\n")
        print(f"pow2_div: recorded {total} loop divides in {LOOP_BASE.relative_to(ROOT)}")
        return 0
    if not LOOP_BASE.exists():
        print(f"pow2_div: no audio loop baseline ({LOOP_BASE.relative_to(ROOT)} missing): run --record")
        return 2
    rec = {}
    for line in LOOP_BASE.read_text().splitlines():
        p = line.split()
        if len(p) == 2 and not line.startswith("#"):
            rec[p[0]] = int(p[1])
    old = rec.pop("total", None)
    print(f"pow2_div: audio paths (AC791N, static): {total} divides inside a loop, recorded {old}")
    bad = [f"{fn}: {rec.get(fn, 0)} -> {n}" for fn, n in sorted(per.items()) if n > rec.get(fn, 0)]
    for b in bad:
        print(f"  FAIL {b}")
    if bad:
        print("pow2_div: a divide inside an audio loop: move it out of the loop, or --record with a reason")
        return 1
    print("pow2_div: ok -- no divide was added inside a loop of the audio paths")
    return 0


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
        return check_loops(dis, argv)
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
    rc = 0
    if bad:
        print("pow2_div: a new divide by a power of two: use >> where the operand is unsigned, or --record")
        rc = 1
    else:
        print("pow2_div: ok -- no divide by a power of two was added")
    rl = check_loops(dis, argv)
    return rc or rl


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
