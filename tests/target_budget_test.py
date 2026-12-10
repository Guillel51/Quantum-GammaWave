#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The loop detector in tests/target_budget.py: a backward jump is a loop only if it can go back and forth.

(2026-12-10) `-tail-dup-size=0` makes the compiler put a function's common tail in one place and end each path with
a plain `goto` back to it. The detector took every backward branch as a loop head, so that `goto` closed a span over
most of the function and charged everything in it x4 per nesting level: DRUM_PATH read 1 999 instead of 1 001 and
`dx_run` 1 425 instead of 427, with the same 1 090 instructions and the same 6 calls. The fix keeps the branch out of
the loop set unless the span holds a conditional branch that leaves it (the `break` of a `for (;;)`).

These cases are synthetic instruction lists in the listing's own shape, so the test runs anywhere and says exactly
which shape is which. It also proves the gate still bites: a loop that gains an instruction still costs more.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tests"))
import target_budget as tb  # noqa: E402

J = "goto -1 <f: %x >"          # the target is filled in by br()


def br(addr, target, cond=True):
    return (addr, ("if (r0 == 0) " if cond else "") + J % target)


def body(*items):
    return list(items)


def case_shared_tail():
    """A path ends in a plain `goto` back to the function's common tail: a join, not a loop."""
    insns = [(0x100, "r0 = r1"), (0x102, "r0 += 1"), br(0x104, 0x100, cond=False)]
    got = tb.cost(insns)
    return got["loop"] == 0 and got["cost"] == 0, "shared tail: %s" % got


def case_real_loop():
    """The classic per-sample loop: a conditional branch back to its own head."""
    insns = [(0x100, "r0 = r1"), (0x102, "r0 += 1"), br(0x104, 0x100), (0x106, "return")]
    got = tb.cost(insns)
    return got["loop"] == 3 and got["cost"] == 3, "real loop: %s" % got


def case_forever_with_break():
    """`for (;;)` with a `break`: the back edge is unconditional, the exit is a conditional jump out."""
    insns = [(0x100, "r0 = r1"), br(0x102, 0x110), (0x104, "r0 -= 1"), br(0x106, 0x100, cond=False),
             (0x110, "return")]
    got = tb.cost(insns)
    # the looping body is the head, the break test, the decrement and the goto back: four instructions
    return got["loop"] == 4 and got["cost"] == 4, "for(;;) + break: %s" % got


def case_regression_is_seen():
    """One more instruction inside a loop raises the cost: the gate still sees a loop that grew."""
    before = [(0x100, "r0 = r1"), (0x102, "r0 += 1"), br(0x104, 0x100)]
    after = [(0x100, "r0 = r1"), (0x102, "r0 += 1"), (0x103, "r0 ^= r2"), br(0x104, 0x100)]
    a, b = tb.cost(before), tb.cost(after)
    return b["cost"] > a["cost"], "growth: %d -> %d" % (a["cost"], b["cost"])


def main():
    ok = True
    for case in (case_shared_tail, case_real_loop, case_forever_with_break, case_regression_is_seen):
        good, why = case()
        print("%-58s %s" % (case.__name__, "ok" if good else "FAIL"))
        if not good:
            print("    " + why)
        ok = ok and good
    if ok:
        print("target_budget: a shared tail is not a loop, a real loop still costs, growth still shows")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
