#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 4/12 2026-12-29) WHAT RUNS, HOW OFTEN, AND WHAT THAT COSTS PER SECOND.

`tests/target_budget.py` answers "how heavy is this function's own code" for the target image. It cannot answer the
question a CPU phase asks: how much of a second each piece spends. That needs a rate, and a rate is not in the ELF.

This tool multiplies the two, and names both sources so the answer can be checked:

  * the COUNT is the budget's own: the same listing (build/felucca.dis), the same loop detection and the same weight
    (every instruction in a loop, x4 per nesting level, a divide x9). It is a static count of the AC791N code.
  * the RATE comes from RATES below. Each one is a number the firmware fixes, with where it comes from: the audio
    block is FS / CTL at 1 378 Hz (44 100 / 32), TIMER5 is 10 kHz (main.c, OSC /4 with PRD 600), the parts are
    NPART renders a block while they sound.

What the product is and is not: "weighted instructions a second" by that model. It is a map for where a second goes
and for comparing two builds with the same tool; it is NOT cycles, NOT a device measurement, and a function at 3 %
here may be at 8 % in cycles if its loop body runs longer per iteration than the model assumes. What it does not
see: work done by a callee, what a branch predicts, memory stalls, and the second core at all.

  python3 tools/cpu_profile.py build/felucca.dis [--top 24] [--json out.json]
"""
import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
import target_budget as tb  # noqa: E402  (the one that counts instructions and nests)

FS = 44100
CTL = 32                                        # dsp.c CTL_LOG2 5
BLOCK_HZ = FS / CTL                             # 1 378 blocks a second
TICK_HZ = 10000                                 # main.c: OSC /4, PRD 600
NPART = 6

# function -> (calls a second, why). A name not here gets the generic rule at the bottom of RATE_OF.
RATES = {
    "fm1_timer5_irq": (TICK_HZ, "TIMER5, 10 kHz"),
    "t5_key_scan": (TICK_HZ, "one column and its LEDs, every tick"),
    "t5_ms_account": (TICK_HZ, "the millisecond counter, every tick"),
    "fm1_input_tick": (TICK_HZ, "the scan, inlined into t5_key_scan"),
    "t5_audio_sup": (1000, "once a millisecond"),
    "fm1_alnk0_irq": (BLOCK_HZ, "one half buffer, one block"),
    "events_block": (BLOCK_HZ, "once a block (seq.c)"),
    "mix_block": (BLOCK_HZ, "once a block (fx.c)"),
    "mc_split": (BLOCK_HZ, "the split, once a block"),
    "mc_cost": (0, "no caller: the split counts the pool itself"),
    "pfx_block": (BLOCK_HZ, "the punch-in effects, once a block (fx.c calls it before events_block)"),
    "fx_run": (BLOCK_HZ, "the buses, once a block"),
    "fx_buses": (BLOCK_HZ, "their return, inside mix_block"),
    "dx_run": (BLOCK_HZ, "a DRUM hit, once a block while it sounds"),
    "dx_run_sn": (BLOCK_HZ, "a DRUM snare/tom, once a block while it sounds"),
}

# an engine's render runs once per sounding part per block; the ceiling assumes all six, so this is the worst case
PART_CEILING = BLOCK_HZ * NPART
PART_HINT = re.compile(r"(render|_run|_mix|_samp|_tone)$")


def rate_of(name):
    if name in RATES:
        return RATES[name]
    if PART_HINT.search(name):
        return (PART_CEILING, "engine/part work: up to six parts a block (ceiling)")
    return (0, "not on a path this table knows: no share is claimed")


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("dis")
    ap.add_argument("--top", type=int, default=24)
    ap.add_argument("--json")
    a = ap.parse_args(argv)
    funcs = tb.functions(a.dis, names=tb.ALL)
    rows = []
    for name, insns in funcs.items():
        if not insns:
            continue
        c = tb.cost(insns)
        hz, why = rate_of(name)
        rows.append({"function": name, "instructions": c["insns"], "loop": c["loop"], "div": c["div"],
                     "cost": c["cost"], "hz": hz, "why": why, "per_second": c["cost"] * hz})
    rows.sort(key=lambda r: -r["per_second"])
    total = sum(r["per_second"] for r in rows)
    print("cpu_profile: %d functions in the image, %.2f M weighted instructions a second on the modelled paths"
          % (len(rows), total / 1e6))
    print("  (static count of the AC791N listing x the rates main.c/fx.c fix; not cycles, not a device)")
    print("%-26s %7s %6s %6s %7s %9s %7s" % ("function", "instrs", "loop", "div", "cost", "calls/s", "share"))
    for r in rows[:a.top]:
        if not r["per_second"]:
            continue
        print("%-26s %7d %6d %6d %7d %9.0f %6.1f%%" % (r["function"], r["instructions"], r["loop"], r["div"],
                                                      r["cost"], r["hz"],
                                                      100.0 * r["per_second"] / total if total else 0))
    off = [r for r in rows if not r["per_second"] and r["cost"] > 100]
    if off:
        print("not on a modelled path (no share claimed):",
              ", ".join("%s %d" % (r["function"], r["cost"]) for r in off[:8]))
    if a.json:
        Path(a.json).write_text(json.dumps({"total_per_second": total, "functions": rows}, indent=1) + "\n")
        print("cpu_profile: written to", a.json)


if __name__ == "__main__":
    main()
