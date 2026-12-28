#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The deepest stack a run can reach, summed from the target's own disassembly (FASE 7/10, 2026-12-25).

(FASE 4/10 2026-12-28) IT NOW SHARES ITS PARSER WITH tools/stack_depth.py AND tools/stack_scan.py, BECAUSE THEY
DISAGREED. This one used to split a body at every `name:` line, so the `.GJTIE…` label of a jump table cut
`edit_param` into 20 lines and the deepest chain of the v3.6.10 image vanished: it read 4 288 B where the other two
read 7 632 B. Function boundaries come from the symbol table now (tools/stack_parse.py says how), and a call is
resolved by its address, so a table in the middle of a function is part of that function.

Why the number matters: the crash record carries `stk_used` -- the high-water mark the fault path paints -- but that
is where the run *died*, not where it could have gone, and a stack overflow is exactly the fault whose evidence
arrives last: the paint is the thing that overflowed. The static number is the other half.

    tools/stack_worst.py build/xc/felucca.elf [--dis build/xc/felucca.dis] [--syms LIST] [--top 12] [--json]

It reads, it does not build and it does not guess. The numbers are AC791N *disassembly* -- not a run, not a cycle
count -- and a `call rN` on a chain makes it a lower bound, which the output marks.
"""
import argparse
import json
import sys

import stack_parse


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("--dis", default=None)
    ap.add_argument("--syms", default=None, help="a symbol listing (nm -S style) instead of the ELF's own")
    ap.add_argument("--top", type=int, default=12)
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    dis = a.dis or (a.elf.rsplit(".", 1)[0] + ".dis")
    img = stack_parse.load(dis, elf=a.elf, syms=a.syms)
    if not img.size:
        sys.exit("stack_worst: no symbols: pass --syms, or the .syms the build writes next to the ELF")
    worst = img.worst()
    deepest = sorted(((img.depth(n)[0], n) for n in img.size), reverse=True)[: a.top]
    if a.json:
        print(json.dumps({"dis": dis, "functions": len(img.size), "edges": sum(len(v) for v in img.calls.values()),
                          "worst": {"bytes": worst[0], "root": worst[1], "chain": list(worst[2]),
                                    "lower_bound": worst[3]},
                          "deepest": [{"bytes": d, "root": n} for d, n in deepest]}))
        return 0
    print("stack_worst: %d functions, %d call edges" % (len(img.size), sum(len(v) for v in img.calls.values())))
    print("deepest chains (frame bytes, deepest first):")
    for d, f in deepest:
        _, chain, _ = img.depth(f)
        print("  %6d  %s" % (d, " -> ".join(chain[:9]) + (" ..." if len(chain) > 9 else "")))
    if worst[3]:
        print("note: the deepest chain meets a call through a register: its number is a LOWER BOUND")
    print("largest frames:")
    for v, k in img.biggest(a.top):
        print("  %6d  %s  (%d calls)" % (v, k, len(img.calls.get(k, ()))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
