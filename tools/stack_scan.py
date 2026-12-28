#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""WORST-CASE STACK DEPTH, READ FROM THE ELF THE UNIT RUNS, AND THE GATE CI USES.

(FASE 2/6 2026-12-26) The crash captures we have (Issue #113, v3.5.5) say where the CPU stopped, not how deep it was.
Stack overflow is the one family that no detector can report from inside: the record is written on the stack that just
ran out. This tool answers the question with the artefact CI already builds: for each root (a vector, the audio ISR,
the timer that nests in it, the boot, the second core) it walks the call graph of the disassembly and sums each
function's frame, so the number can be put against `_sstack_top - _sstack_lo`.

(FASE 4/10 2026-12-28) THE PARSER IS SHARED NOW: tools/stack_parse.py. This tool already used the ELF's symbol table
for function boundaries -- the one source that is a fact -- and the other two did not, so on the v3.6.10 listing they
disagreed by 45 % (4 288 B against 7 632 B) and a test now fails if they ever disagree again
(tests/stack_tools_agree_test.py). What lives here and nowhere else is the reading of `firmware/app.ld`, the roots
the firmware really enters through, the nesting rule (TIMER5 inside ALNK0) and the gate.

What it reads, and what it does not:
    frames   every `[--sp] = {...}` (4 bytes per register) and `sp += -N` in a function's prologue, before its first
             call. A function that releases and re-acquires inside a loop is out of scope for a static bound.
    edges    `call` targets with a symbol or an address; a `call rN` has no static target, so it is counted and every
             chain that contains one is a LOWER BOUND (marked ~), never a failure.

Class of evidence: static analysis of the ELF, on the host. It is NOT a measurement on the AC791N, and it does not
replace the paint (`hal/fm1_stack.h`) that the console's `stack` prints after a run. It is the number that says whether
a chain CAN fit, before a unit ever runs it.

Usage:
    tools/stack_scan.py build/a1/felucca.dis build/a1/felucca.elf [--root NAME ...] [--top N] [--json] [--gate]
Without --root it reports the roots the firmware's own interrupts and cores enter through.
"""
import json
import re
import sys
from pathlib import Path

import stack_parse

ROOTS = ["fm1_alnk0_irq", "fm1_timer5_irq", "fm1_main", "fm1_cstart", "fm1_c1_main"]
ROOT = Path(__file__).resolve().parent.parent


def read_windows(ld):
    """the four stack addresses, from the linker script the image is built with"""
    text = ld.read_text(errors="ignore")

    def val(name):
        m = re.search(r"\b%s\s*=\s*(0x[0-9A-Fa-f]+)" % name, text)
        if not m:
            raise SystemExit("app.ld does not assign %s" % name)
        return int(m.group(1), 16)

    return val("_ustack_lo"), val("_ustack_top"), val("_sstack_lo"), val("_sstack_top")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    dis, elf = argv[0], argv[1]
    roots, top, as_json, syms = [], 8, "--json" in argv, None
    i = 2
    while i < len(argv):
        if argv[i] == "--root":
            roots.append(argv[i + 1])
            i += 2
        elif argv[i] == "--syms":
            syms = argv[i + 1]
            i += 2
        elif argv[i] == "--top":
            top = int(argv[i + 1])
            i += 2
        else:
            i += 1
    if not roots:
        roots = ROOTS

    img = stack_parse.load(dis, elf=elf, syms=syms)
    if not img.size:
        print("FAIL  no symbols: %s has no .syms and no nm could read it" % elf)
        return 1 if "--gate" in argv else 0
    rows = []
    for r in roots:
        if r not in img.size:
            continue
        d, ch, lo = img.depth(r)
        rows.append((d, r, ch, lo))
    rows.sort(reverse=True)
    ulo, utop, slo, stop = read_windows(ROOT / "firmware" / "app.ld")
    usz, ssz = utop - ulo, stop - slo
    worst = img.worst()                               # the deepest chain of the image, whichever root it starts at
    audio = next((d for d, r, _, _ in rows if r == "fm1_alnk0_irq"), 0)
    timer = next((d for d, r, _, _ in rows if r == "fm1_timer5_irq"), 0)
    user = next((d for d, r, _, _ in rows if r == "fm1_main"), 0)

    if as_json:
        print(json.dumps({"dis": str(dis), "elf": str(elf), "functions": len(img.size),
                          "roots": [{"root": r, "bytes": d, "chain": list(ch), "lower_bound": lo}
                                    for d, r, ch, lo in rows],
                          "worst": {"bytes": worst[0], "root": worst[1], "chain": list(worst[2]),
                                    "lower_bound": worst[3]},
                          "worst_user_bytes": user, "user_stack_bytes": usz,
                          "nested_supervisor_bytes": audio + timer, "supervisor_stack_bytes": ssz}))
    else:
        print("stack scan: %s (%s)" % (Path(elf).name, Path(dis).name))
        print("%-22s %8s  chain" % ("root", "depth"))
        for d, r, ch, lo in rows:
            # (FASE 4/10 2026-12-27) A ZERO IS NOT A MEASUREMENT WHEN THE CHAIN IS UNRESOLVED. `fm1_c1_main` has no
            # frame of its own and calls its job through a register (`fn(arg)`), so `0 B` was a lie for the second
            # core's deepest path; it says `unknown`, which is the truth this walk can support.
            dtxt = ("%d B%s" % (d, "~" if lo else "")) if (d or not lo) else "unknown"
            print("%-22s %6s  %s" % (r, dtxt, " -> ".join(ch[:6])))
        all_ind = sum(img.indirect.values())
        on_chain = sum(1 for d, r, ch, lo in rows if lo)
        if all_ind:
            print("indirect calls: %d in the listing; %d of the %d reported chains contain one (marked ~: a LOWER "
                  "BOUND, a call through a register has no static target)" % (all_ind, on_chain, len(rows)))
        print()
        print("the two stacks (firmware/app.ld): user %d B [_ustack_lo.._ustack_top], supervisor %d B" % (usz, ssz))
        print("worst user chain: %d B of %d (%.0f %%)" % (user, usz, 100.0 * user / usz))
        if audio and timer:
            print("nested supervisor chain (ALNK0 with TIMER5 inside it): %d B of %d (%.0f %%)"
                  % (audio + timer, ssz, 100.0 * (audio + timer) / ssz))
        unexplained = [r for d, r, _, lo in rows if d == 0 and lo]
        if unexplained:
            print("WARN  %s: no frame and no resolvable call, so this walk does not measure that path at all "
                  "(core 1 runs its job through a register)" % ", ".join(unexplained))

    if "--gate" in argv:
        bad = 0
        if not user:
            print("FAIL  no root resolved: the listing and this ELF do not describe the same image")
            bad = 1
        if not audio or not timer:
            print("FAIL  the interrupt roots did not resolve (ALNK0 %d, TIMER5 %d): the walk saw no vector"
                  % (audio, timer))
            bad = 1
        if user > usz * 70 // 100:
            print("FAIL  the user stack's worst chain passes 70 %% of its window (%d of %d)" % (user, usz))
            bad = 1
        if audio + timer > ssz * 60 // 100:
            print("FAIL  the nested supervisor chain passes 60 %% of its window (%d of %d)" % (audio + timer, ssz))
            bad = 1
        # (FASE 4/10 2026-12-27) A LOWER BOUND IS REPORTED, NOT HIDDEN, AND NOT A FAILURE: the walk cannot resolve a
        # call through a register, so the honest state is "at least this much, and the paint on the unit decides".
        low = [r for _, r, _, lo in rows if lo]
        if low:
            print("WARN  these chains contain a call through a register, so their depth is a LOWER BOUND: %s "
                  "(the paint's high-water mark on the unit is the measurement)" % ", ".join(low))
        return bad
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
