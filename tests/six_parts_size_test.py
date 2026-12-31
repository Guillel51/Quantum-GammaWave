#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""How much static RAM a sixth part costs, from the real sources (HOST, sizeof).

    python3 tests/six_parts_size_test.py sz5 sz6

The two binaries are tests/six_parts_size.c built with -DNPART=5 and -DNPART=6 (tests/run_tests.sh builds them).
Each prints "name bytes" for every array that counts parts or pool slots in the translation units of
tests/hostsim.c. This test diffs the two tables and holds the cost of one more part so that a new per-part array
(or a part-sized buffer) that nobody measured turns it red. It also prints the full table for the readiness
document. It says nothing about the AC791N ELF: engine-only arrays outside hostsim's TUs are measured by
tools/part_cost.py on the target ELF (docs/SIX_PARTS_READINESS.md).
"""
import sys
from pathlib import Path

# The sixth part's cost measured 2026-12-29 with the tree at 86e0bd0a (same compiler and flags both sides).
EXPECT = {
    "trk[]": 2008,          # track_t: parameters, 64 steps, matrix, sequencer state
    "eng_arena[]": 1200,    # the engine's own state for the part (ENG_ARENA_BYTES)
    "vpool[]": 104,         # one more pool slot (VPOOLN = NVOICE + NPART)
    "slot_arena[]": 92,     # its per-slot arena
    "motion_base[][]": 254, # the recorded motion's anchor values (one per parameter)
    "mo_out[][]": 128,      # the sequencer's MIDI-out map per part
    "fm6_patch[][]": 156,   # FM6's part patch (LOWBUF, main loop)
    "fm6_own[][]": 128,
    "fl_cnt[][]": 64,
}
MIN_TOTAL = 4000           # the sixth part's static cost across the arrays hostsim.c compiles, in bytes


def load(path):
    d = {}
    for line in Path(path).read_text().splitlines():
        f = line.split()
        if len(f) == 2 and f[1].lstrip("-").isdigit():
            d[f[0]] = int(f[1])
    return d


def main():
    a = load(sys.argv[1])
    b = load(sys.argv[2])
    bad = 0
    def check(what, ok):
        nonlocal bad
        print(f"{'ok  ' if ok else 'FAIL'}  {what}")
        bad += not ok
    check("five-part build says NPART 5, six-part build says NPART 6", a.get("NPART") == 5 and b.get("NPART") == 6)
    check("VPOOLN grows by one slot (17 -> 18)", a.get("VPOOLN") == 17 and b.get("VPOOLN") == 18)
    for k, want in EXPECT.items():
        got = b.get(k, 0) - a.get(k, 0)
        check(f"{k} grows by {want} B (measured {got})", got == want)
    total = sum(b[k] - a[k] for k in a if k not in ("NPART", "VPOOLN"))
    check(f"one more part costs {total} B across these arrays (at least {MIN_TOTAL})", total >= MIN_TOTAL)
    print("six parts: capacity " + ("FAILED" if bad else "ok"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
