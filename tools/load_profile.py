#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 3/7) THE LOAD PROFILE: what the hot paths cost, scenario by scenario, and the margin each one leaves.

Two measurements, never mixed, both from this tree:

  * the AC791N static cost of each hot path -- `tests/target_budget.py`, instructions inside the loops the target
    compiler emitted, weighted by nesting and divides. It is exact run to run and it is NOT a cycle count: no
    number here is a measurement on an FM-1;
  * the host's dynamic cost over every factory preset -- `tools/budget.py`, x86 instructions per sample. It is a
    host figure, useful to compare releases, useless as a device load.

The device's budget is one block: 32 samples at 44.1 kHz is 725 us. The static cost is shown as a share of what the
budget file allows, not converted into microseconds, because that conversion needs the clock (320/360 MHz reported,
never measured here).

  load_profile.py [--elf-dis build/felucca.dis]
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCENARIOS = [
    ("1 voice, one track", "FM6_PATH"),
    ("the mix block + sequencer events", "BLOCK_PATH"),
    ("drum path", "DRUM_PATH"),
    ("the 10 kHz tick (key/LED scan, ms, nested handoff)", "fm1_timer5_irq"),
    ("wheel effect block", "wheel_block"),
]


def main():
    dis = ROOT / "build" / "felucca.dis"
    if not dis.exists():
        print("load_profile: no build/felucca.dis (build first)")
        return 2
    out = subprocess.run([sys.executable, str(ROOT / "tests" / "target_budget.py")],
                         capture_output=True, text=True).stdout
    rows = {}
    for line in out.splitlines():
        f = line.split()
        if len(f) > 3 and f[0] == "target:":
            name = f[1]
            cost = budget = None
            for i, w in enumerate(f):
                w = w.strip("(")
                if w == "cost":
                    cost = int(f[i + 1])
                if w == "budget":
                    budget = int(f[i + 1].strip("()")) if f[i + 1].strip("()").isdigit() else 0
            rows[name] = (cost, budget, "OVER" in line)

    print("the block's budget: 32 samples at 44.1 kHz = 725 us; a share below is against the budget file, not a clock")
    for label, key in SCENARIOS:
        if key not in rows:
            print(f"  {label:48s} not in the budget file")
            continue
        cost, budget, over = rows[key]
        share = f"{cost * 100 / budget:5.0f} % of {budget}" if budget else "no loop allowed"
        print(f"  {label:48s} cost {cost:6d}   {share}{'   OVER BUDGET' if over else ''}")

    cpu = [ln.strip() for ln in subprocess.run([sys.executable, str(ROOT / "tools" / "budget.py"), str(dis)],
                                               capture_output=True, text=True).stdout.splitlines() if "CPU (host" in ln]
    if cpu:
        print("\n" + cpu[0])
    print("\nthe scenarios this file cannot measure on this host: 6/12 voices and all effects at once need the device's")
    print("own cycle counter (audio.c load_diag already publishes block time, peak and shed voices in GLO > MONITOR)")
    return 1 if any(over for _, _, over in rows.values()) else 0


if __name__ == "__main__":
    sys.exit(main())
