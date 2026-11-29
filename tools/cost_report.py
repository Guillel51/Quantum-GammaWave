#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 5/10) WHERE A ROUTE'S COST SITS, LOOP BY LOOP, FROM THE TARGET'S OWN LISTING.

tests/target_budget.py answers "did this route get more expensive". This answers "which loop is it",
which is what a phase that wants to optimise something actually needs: for one function of the AC791N
disassembly (build/felucca.dis, written by tools/build.py) it finds every loop head -- a backward branch,
including the jump-table lowering clang emits, which is why a 508-instruction "loop" can appear inside a
100 us interrupt -- and prints each span with its size, its nesting depth, the weight the budget model
gives it (NEST ** (d - 1)) and its share of the route's total.

Class of measurement: STATIC instruction count from the pi32v2 compiler's output. It is exact run to
run, it is not a cycle count, and it is not a measurement on a unit. Host x86 timings (tests/*_bench.c)
and the WASM emulator are different classes and are never mixed into these numbers.

  python3 tools/cost_report.py                every route target_budget.py tracks, worst first
  python3 tools/cost_report.py FUNCTION ...   one or more routes in full
  COST_DIS=path/to/felucca.dis               another listing
"""
import os
import re
import sys

DIS = os.environ.get("COST_DIS", "build/felucca.dis")
NEST = 4                       # tests/target_budget.py's model: an inner loop runs per pass of its parent
MAXD = 4                       # the same cap target_budget.py uses (... which is why it says NEST ** (d - 1))
DIV_W = 8                      # a hardware divide inside a loop weighs 1 + this; a call weighs 1
LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
TARGET = re.compile(r"goto -?\d+ <[^>]*: ([0-9a-f]+) >")

# the routes worth reading on their own: the tick, the audio ISR, the block, and the engines' loops
ROUTES = ["fm1_timer5_irq", "fm1_alnk0_irq", "mix_block", "events_block", "slicer_bus", "uac_tap48",
          "dx_run", "dx_run_sn", "drum_mix", "fm6_render", "analog_render", "phase_render",
          "phase_render_noise", "lofi_render", "formant_render", "wheel_render", "noise_render",
          "drum_render", "rev_room", "rev_spring", "perf_block", "mc_split"]


def functions(path):
    out, cur = {}, None
    with open(path) as f:
        for line in f:
            m = LABEL.match(line.strip())
            if m:
                cur = out.setdefault(m.group(1), [])
                continue
            m = INSN.match(line)
            if cur is not None and m and not m.group(3).lstrip().startswith("<"):
                cur.append((int(m.group(1), 16), m.group(3).strip()))
    return out


def loops(insns):
    """[(head, end, span, depth, weight, divides)] for one function, worst weight first.

    Every instruction is counted ONCE, at the weight its own nesting gives it (NEST ** (depth - 1), the
    same model tests/target_budget.py uses), and it is charged to the innermost loop that contains it: the
    per-loop numbers therefore add up to the route's cost instead of counting a nested body again at every
    level. A divide and a call weigh what target_budget.py says they weigh."""
    lo = insns[0][0]
    heads = {}
    for a, t in insns:
        m = TARGET.search(t)
        if m and lo <= int(m.group(1), 16) < a:
            h = int(m.group(1), 16)
            heads[h] = max(heads.get(h, a), a)
    spans = sorted(heads.items(), key=lambda kv: kv[1] - kv[0])       # innermost first
    weight = {h: 0 for h in heads}
    divs = {h: 0 for h in heads}
    for a, t in insns:
        inside = [h for h, e in spans if h <= a <= e]
        if not inside:
            continue
        depth = min(len(inside), MAXD)
        k = NEST ** (depth - 1)
        if re.search(r"= r\d+ / r\d+", t):
            divs[inside[0]] += 1
            k *= 1 + DIV_W
        weight[inside[0]] += k
    rows = []
    for h, e in heads.items():
        depth = min(sum(1 for hh, ee in heads.items() if hh <= h <= ee), MAXD)
        span = sum(1 for a, _ in insns if h <= a <= e)
        rows.append((weight[h], h, e, span, depth, divs[h]))
    rows.sort(reverse=True)
    return rows


def report(name, insns, top=6):
    rows = loops(insns)
    total = sum(r[0] for r in rows)
    print(f"{name}: {len(insns)} instructions, {len(rows)} loop heads, cost {total}")
    for w, h, e, size, depth, div in rows[:top]:
        share = 100.0 * w / total if total else 0.0
        print(f"  {share:5.1f} %  cost {w:6d}  span {size:4d} insns  depth {depth}  divides {div}"
              f"   0x{h:x}..0x{e:x}")
    if len(rows) > top:
        print(f"  ... {len(rows) - top} more loops, {total - sum(r[0] for r in rows[:top])} cost")


def main():
    if not os.path.exists(DIS):
        print(f"cost_report: skip ({DIS} missing: run ./build.sh)")
        return 0
    fns = functions(DIS)
    want = sys.argv[1:] or ROUTES
    if not sys.argv[1:]:                              # a table, worst first
        rows = [(sum(r[0] for r in loops(fns[n])), n) for n in want if fns.get(n)]
        rows.sort(reverse=True)
        print("cost_report: static, AC791N (pi32v2) listing, tests/target_budget.py's model")
        for cost, n in rows:
            ls = loops(fns[n])
            print(f"  {n:20s} cost {cost:6d}   {len(ls):2d} loops, worst {ls[0][0] if ls else 0}")
        return 0
    for n in want:
        if not fns.get(n):
            print(f"cost_report: {n}: not in {DIS}")
            continue
        report(n, fns[n])
    return 0


if __name__ == "__main__":
    sys.exit(main())
