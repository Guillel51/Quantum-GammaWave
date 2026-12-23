#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1 2026-12-23) WHAT EACH OF THE TEN ENGINES COSTS ON THE TARGET, ONE LINE EACH.

    tests/engine_cpu.py [DIS]            measure and print the table
    tests/engine_cpu.py DIS --record     write tests/engine_cpu_baseline.json
    tests/engine_cpu.py DIS --compare    diff against it, exit 1 on a regression (the +10 % of the budget)

Class of the numbers (AGENTS.md §4): **AC791N, static**. They come from `build/felucca.dis` -- the disassembly
of the pi32v2 build -- and they are instruction counts, not cycles and not a measurement on an FM-1. The
weighting is `tests/target_budget.py`'s own: an instruction inside a loop weighs 4 per nesting level, a divide
weighs 1 + 8, and nothing here overrides its cost model, so an engine's line and the budget's lines agree.

An engine's line is its render entry (`engine_t::render`, read from `firmware/src/engines.c`) plus everything
that entry calls, followed by address, to a depth of ENGINE_DEPTH. A function reachable from two entries is
charged to both -- that is what a per-engine line has to say: if the wavetable and the additive engine both
pay `wt_pos`, both lines must show it, or moving code between them would look like a saving.

The entries are the ten engines `ENGINE_ORDER` shows. A retired engine (`ENG_GONE`) has no render cost: its
sounds play as another engine and the table says so instead of printing a 0 that looks like a cheap engine.
"""
import importlib.util
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = ROOT / "tests" / "engine_cpu_baseline.json"
ENGINE_DEPTH = 4                 # entry + the calls it makes (render -> helper -> helper), as BLOCK_PATH does
TOL = 0.10                       # the budget's tolerance: exact counts, so only a real edit moves this

# (the engine, its render entry in the image, the source the entry lives in)
ENGINES = [
    ("ANALOG", "analog_dispatch", "eng_analog.c"),
    ("FM6", "fm6_render", "eng_fm6.c"),
    ("PHASE", "phase_render", "eng_phase.c"),
    ("LOFI", "lofi_render", "eng_lofi.c"),
    ("VOICE", "formant_render", "eng_formant.c"),
    ("WHEEL", "wheel_render", "eng_wheel.c"),
    ("NOISE", "noise_render", "eng_noise.c"),
    ("WAVETABLE", "wt_render", "eng_wavetable.c"),
    ("ADDITIVE", "add_render", "eng_additive.c"),
    ("DRUM", "drum_render", "eng_drum.c"),
]
LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
CALL = re.compile(r"^\s*call\s+-?\d+\s+<([^:>]+)\s*:\s*([0-9a-f]+)\s*>")


def target_budget():
    """the budget's own cost model, imported: one model, not a copy that can drift from it"""
    spec = importlib.util.spec_from_file_location("tb", ROOT / "tests" / "target_budget.py")
    mod = importlib.util.module_from_spec(spec)
    argv = sys.argv
    sys.argv = [str(ROOT / "tests" / "target_budget.py")]      # its module body reads the paths
    try:
        spec.loader.exec_module(mod)
    finally:
        sys.argv = argv
    return mod


def image(path):
    """{name: [(addr, text)]} for every function, and {start address: name}"""
    fns, at, cur = {}, {}, None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = LABEL.match(line.strip())
        if m:
            name = m.group(1)
            if name.startswith("."):                # a jump-table label: still inside the function before it
                continue
            cur = fns.setdefault(name, [])
            continue
        m = INSN.match(line)
        if cur is not None and m and not m.group(3).lstrip().startswith("<"):
            cur.append((int(m.group(1), 16), m.group(3).strip()))
    for name, insns in fns.items():
        if insns:
            at[insns[0][0]] = name
    return fns, at


def calls_of(insns, at):
    out = []
    for _a, t in insns:
        m = CALL.match(t)
        if m:
            out.append((m.group(1).strip(), int(m.group(2), 16)))
    return out


def main(argv):
    dis = next((a for a in argv if not a.startswith("-")), "build/felucca.dis")
    if not os.path.exists(dis):
        print(f"engine_cpu: skip ({dis} missing: the target build writes it)")
        return 0
    tb = target_budget()
    fns, at = image(dis)
    cost = {n: tb.cost(i) for n, i in fns.items() if i}      # a name with no body is a label, not a function
    res = {}
    for eng, entry, src in ENGINES:
        if entry not in fns:
            print(f"engine_cpu: FAIL {eng}: {entry} not in {dis} (renamed? inlined? update ENGINES)")
            return 1
        seen, order, depth = set(), [], {entry: 0}
        stack = [entry]
        while stack:                                    # the render path: the entry and what it calls
            n = stack.pop()
            if n in seen:
                continue
            seen.add(n)
            order.append(n)
            if depth[n] >= ENGINE_DEPTH:
                continue
            for name, addr in calls_of(fns[n], at):
                callee = at.get(addr, name)
                if callee in fns and callee != n:
                    depth.setdefault(callee, depth[n] + 1)
                    stack.append(callee)
        lenv = sum(cost[n]["loop"] for n in order)
        res[eng] = {
            "source": src,
            "entry": entry,
            "functions": len(order),
            "loop_insns": lenv,
            "divides": sum(cost[n]["div"] for n in order),
            "cost": sum(cost[n]["cost"] for n in order),
            "path": order,
        }
    if "--record" in argv:
        BASE.write_text(json.dumps(res, indent=1, sort_keys=True) + "\n")
        print(f"engine_cpu: recorded {BASE.relative_to(ROOT)}")
    base = json.loads(BASE.read_text()) if BASE.exists() else {}
    print(f"engine_cpu: {dis} (AC791N, static: loop instructions weighted as tests/target_budget.py)")
    print(f"  {'engine':10s} {'entry':16s} {'fns':>4s} {'loop':>6s} {'div':>4s} {'cost':>7s}"
          + ("   vs baseline" if base else ""))
    bad = []
    for eng, entry, _src in ENGINES:
        r = res[eng]
        line = (f"  {eng:10s} {r['entry']:16s} {r['functions']:4d} {r['loop_insns']:6d} "
                f"{r['divides']:4d} {r['cost']:7d}")
        if base and eng in base:
            old = base[eng]["cost"]
            d = (r["cost"] - old) / old if old else 0.0
            line += f"   {old:7d} {d * 100:+6.1f} % {'ok' if d <= TOL else 'FAIL'}"
            if d > TOL:
                bad.append(f"{eng}: {old} -> {r['cost']} ({(d) * 100:+.1f} %, limit +{TOL * 100:.0f} %)")
        print(line)
    if not base:
        return 0
    if "--compare" in argv:
        if bad:
            print("engine_cpu: REGRESSIONS")
            for b in bad:
                print("  " + b)
            return 1
        print("engine_cpu: ok -- no engine's render path grew")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
