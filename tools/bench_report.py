#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 5/10) THE HOST HALF OF THE REAL-TIME MEASUREMENTS, RUN AND LABELLED.

The suite builds tests/isr_bench.c and its siblings but does not run them, so the numbers a phase wants
for the tick, the block, the engines and the main loop never reach CI. This runs them and prints every
figure under the class it belongs to.

CLASSES, never mixed:
  * HOST x86 -- what this script prints. Wall clock of a desktop running the same C, useful for A/B on
    one machine, meaningless as a cycle count of the AC791N.
  * AC791N static -- tests/target_budget.py and tools/cost_report.py: instruction counts from the
    pi32v2 compiler's own listing. Exact, repeatable, not a cycle count either.
  * WASM emulator, physical unit -- only when there is a measurement; neither is available here.

The benches are not a pass/fail gate: they time a machine, and a loaded CI runner is slower than an
idle one. A build failure IS a failure: it means the bench no longer compiles against the firmware.

  python3 tools/bench_report.py            build and run every bench in tests/
  BENCH_N=200000 python3 tools/bench_report.py   more iterations for the cheap ones
"""
import os
import shutil
import subprocess
import sys

OUT = os.environ.get("BENCH_OUT", "build/bench")
CC = os.environ.get("CC", "cc")
INC = ["-Ibuild/gen", "-Ifirmware/src", "-Itests"]
BENCHES = [
    # (binary, source, extra flags, what it measures)
    ("isr_bench", "tests/isr_bench.c", [], "the TIMER5 tick at 10 kHz: one column scanned, the frame, the LEDs"),
    ("fx_bench", "tests/fx_bench.c", ["-lm"], "the effect buses on one block"),
    ("eng_bench", "tests/eng_bench.c", ["-lm", "-ffp-contract=off"], "one engine at polyphony: a block per voice"),
    ("frame_bench", "tests/frame_bench.c", ["-lm"], "the idle main loop: the frame the UI asks for, keys and LEDs in it"),
    ("alloc_bench", "tests/alloc_bench.c", ["-lm"], "the voice pool: taking and releasing a voice"),
]


def main():
    if not os.path.isdir("build/gen"):
        print("bench_report: skip (build/gen missing: run ./build.sh first)")
        return 0
    if not shutil.which(CC):
        print(f"bench_report: skip (no {CC})")
        return 0
    os.makedirs(OUT, exist_ok=True)
    print("bench_report: class HOST x86 (wall clock, one desktop, useful for A/B only)")
    print("bench_report: NOT AC791N cycles. The target's numbers are tests/target_budget.py and"
          " tools/cost_report.py (static, pi32v2 listing).")
    rc = 0
    args = sys.argv[1:]
    for name, src, flags, what in BENCHES:
        exe = os.path.join(OUT, name)
        cmd = [CC, "-O2", "-w"] + INC + ["-o", exe, src] + flags
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            print(f"\n{name}: BUILD FAILED\n{r.stderr.strip()[:800]}")
            rc = 1
            continue
        print(f"\n{name}  [{what}]")
        r = subprocess.run([exe] + args, capture_output=True, text=True)
        for line in (r.stdout or r.stderr).strip().splitlines():
            print("  " + line)
        if r.returncode:
            print(f"  bench exited {r.returncode}")
            rc = 1
    print("\nbench_report: host timing is advisory; the budgets that gate a release are the static ones")
    return rc


if __name__ == "__main__":
    sys.exit(main())
