#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-26) A SECOND JOB WHILE THE FIRST IS IN FLIGHT MUST NOT COST THE SECOND CORE.

hal/fm1_multicore.h's core-1 loop accepts exactly `done + 1`: any other number is counted as a wrong read (bad++),
and after that the loop spins for ever -- core 1 is lost until the unit is switched off. fm1_mc_run() published
`job + 1` without looking at `done`, so one caller that handed a second job before the first came back turned the
mailbox into `done + 2`, core 1 called it a misread, and every later block rendered on core 0 alone.

The header is pi32v2 assembly (fm1_irq.h's `cnum`), so it cannot be compiled on this host; what is checked here is
the source, the way mc_wait_bound_test.py checks the two bounds of the wait:

  - fm1_mc_run compares `job` against `done` (after a csync, because `done` is core 1's word) BEFORE it writes
    anything, and refuses with 0 -- not -1, not fm1_mc_hold: a busy core is not a broken one;
  - the publish order is the one core 1 reads: fn, arg, check, then job last;
  - fx.c hands one job per block and waits for it in the same block, so the guard is never the normal path.

Defective samples are fed to the same checker at the end: the guard removed, and the guard placed after the
publish (too late -- the number is already out).
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "hal" / "fm1_multicore.h"
FX = ROOT / "firmware" / "src" / "fx.c"
FLASH = ROOT / "firmware" / "hal" / "fm1_flash.h"


def body_of(text, name, close="\n}"):
    """the body of the DEFINITION: the forward declaration ends in `;` on its own line"""
    start = 0
    while True:
        i = text.find(name, start)
        if i < 0:
            return ""
        rest = text[i + len(name):]
        if rest.lstrip().startswith("{"):
            break
        start = i + 1
    j = text.find(close, i)
    return text[i:j if j > 0 else i + 2000]


def check(text):
    problems = []
    run = body_of(text, "static inline int fm1_mc_run(void (*fn)(uint32_t), uint32_t arg)")
    if not run:
        return ["fm1_mc_run is gone"]
    pub = run.find("job = fm1_mc_box.job + 1u;")
    if pub < 0:
        problems.append("fm1_mc_run no longer publishes job + 1")
        return problems
    before = run[:pub]
    guard = re.search(r"if\s*\(\s*fm1_mc_box\.job\s*!=\s*fm1_mc_box\.done\s*\)", before)
    if not guard:
        problems.append("fm1_mc_run has no job != done guard before it publishes: a second job in flight loses "
                        "core 1 for good")
    elif not re.search(r"return\s+0\s*;", before[guard.end():guard.end() + 80]):
        problems.append("the busy guard does not refuse with 0: a busy core is not a broken one")
    else:
        sync = before.rfind("FM1_C1_SYNC();", 0, guard.start())
        if sync < 0:
            problems.append("the guard reads core 1's `done` with no csync before it")
    order = [run.find("fm1_mc_box." + f + " =") for f in ("fn", "arg", "check", "job")]
    if any(i < 0 for i in order) or order != sorted(order):
        problems.append("fm1_mc_run no longer publishes fn, arg, check, then job last (core 1's read order)")
    return problems


def check_fx(text):
    """one job per block: mc_run and mc_wait in the same function, wait after run"""
    problems = []
    i = text.find("if (mc_run(mc_job")
    if i < 0:
        return ["fx.c no longer hands the block's job through mc_run(mc_job, ...)"]
    j = text.find("mc_wait()", i)
    if j < 0 or j - i > 900:
        problems.append("fx.c does not wait for the block's job before the next block can hand another")
    return problems


def check_flash(text):
    """(FASE 2/3 2026-12-27) the flash window asks the mailbox's PREDICATE, not its two words.

    fl_enter refused with -6 while `job != done`. After a given-up job that pair stays apart for the rest of the
    session (fm1_mc_hold clears fm1_mc_on and nothing advances `done` again), so every save/load/erase failed for
    ever with no job in flight. The guard must ask fm1_mc_job_busy(), which starts with `fm1_mc_on`.
    """
    problems = []
    i = text.find("#ifdef FM1_MC_HDR")
    if i < 0:
        return ["fm1_flash.h has no FM1_MC_HDR guard"]
    j = text.find("#endif", i)
    block = text[i:j]
    if "fm1_mc_job_busy()" not in block:
        problems.append("fl_enter does not ask fm1_mc_job_busy(): a given-up core closes the flash window for good")
    if re.search(r"fm1_mc_box\.job\s*!=\s*fm1_mc_box\.done", block):
        problems.append("fl_enter compares the raw job/done pair, which never closes again after a hold")
    return problems


def main():
    text = SRC.read_text(encoding="utf-8")
    problems = check(text) + check_fx(FX.read_text(encoding="utf-8"))
    flash = FLASH.read_text(encoding="utf-8")
    problems += check_flash(flash)

    # SELF-CHECK of the flash guard: the pair-only version must be rejected by the same checker
    old_guard = re.sub(r"if \(fm1_mc_job_busy\(\)\)", "if (fm1_mc_box.job != fm1_mc_box.done)", flash, count=1)
    if old_guard != flash and not check_flash(old_guard):
        problems.append("the checker accepted the pair-only flash guard")

    # SELF-CHECK: the same checker must reject these two defective samples
    guard_line = re.search(r"[ \t]*if\s*\(\s*fm1_mc_box\.job\s*!=\s*fm1_mc_box\.done\s*\)\s*\n\s*return 0;\n", text)
    if guard_line:
        no_guard = text.replace(guard_line.group(0), "")
        if not check(no_guard):
            problems.append("the checker accepted a sample with the guard removed")
    else:
        problems.append("the guard's two lines were not found as a block to build the self-check")
    late = text.replace("job = fm1_mc_box.job + 1u;",
                        "job = fm1_mc_box.job + 1u;\n    fm1_mc_box.job = job;\n    if (fm1_mc_box.job == 0) return 0;")
    if not check(late):
        problems.append("the checker accepted a sample that publishes before it checks")

    for p in problems:
        print("FAIL  " + p)
    print("multicore busy: %s" % ("a job in flight is refused, core 1 stays alive" if not problems
                                  else "%d problems" % len(problems)))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
