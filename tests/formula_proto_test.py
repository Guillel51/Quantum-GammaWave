#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(ETAPA 6/10) The FORMULA prototype's gates: bounded, deterministic, and no bigger than the XIP it says.

The prototype is not in the firmware (docs/FASE_6_10_MOTOR_2026-12-03.md explains why); this keeps its numbers
honest anyway, because a prototype that clips, drifts between runs or grows without saying so would be a bad basis
for the decision that follows.

  * every sample stays inside [-32768, 32767] (a voice cannot clip the bus on its own);
  * two runs of the bench give the same hashes (the formulas are deterministic and SEED is the only randomness);
  * the render, compiled by the pi32v2 toolchain, fits the space the phase has (FORMULA_CAP below).

  formula_proto_test.py [--cap BYTES]
"""
import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FORMULA_CAP = 1024          # the room a small engine may use with the XIP reserve intact (docs, etapa 5/10)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--cap", type=int, default=FORMULA_CAP)
    a = ap.parse_args(argv)
    cc = ["cc", "-O2", "-o", str(ROOT / "build" / "formula_bench"), str(ROOT / "prototypes" / "formula" / "bench.c"),
          "-lm"]
    build = subprocess.run(cc, capture_output=True, text=True)
    if build.returncode:
        print("  FAIL the prototype does not build:\n" + build.stderr[-800:])
        return 1
    runs = [subprocess.run([str(ROOT / "build" / "formula_bench")], capture_output=True, text=True) for _ in range(2)]
    if any(r.returncode for r in runs):
        print("  FAIL the bench failed to run")
        return 1
    bad = []
    rows = [l for l in runs[0].stdout.splitlines() if l.startswith("  ") and not l.startswith("  type")]
    for line in rows:
        f = line.split()
        name, peak, rms, mn, mx = f[0], int(f[1]), int(f[2]), int(f[3]), int(f[4])
        if peak > 32768 or mn < -32768 or mx > 32768:
            bad.append(f"{name}: a sample left [-32768, 32767] (peak {peak}, min {mn}, max {mx})")
    h1 = [l.split()[-1] for l in runs[0].stdout.splitlines() if l.startswith("  ") and not l.startswith("  type")]
    h2 = [l.split()[-1] for l in runs[1].stdout.splitlines() if l.startswith("  ") and not l.startswith("  type")]
    if h1 != h2:
        bad.append("the two runs do not give the same hashes: the formulas are not deterministic")
    size = None
    sh = subprocess.run(["sh", str(ROOT / "tools" / "formula_size.sh")], capture_output=True, text=True,
                        cwd=str(ROOT))
    if sh.returncode == 0:
        size = int((ROOT / "build" / "formula_size.txt").read_text().strip())
        if size > a.cap:
            bad.append(f"the render is {size} B, over the {a.cap} B this phase allows")
    else:
        print("  (the pi32v2 toolchain is not here: the size is not checked, " + sh.stdout.strip() + sh.stderr.strip() + ")")
    if bad:
        for b in bad:
            print("  FAIL " + b)
        return 1
    print(f"  ok -- 5 algorithms bounded and deterministic" + (f", render {size} B of XIP (cap {a.cap})" if size else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
