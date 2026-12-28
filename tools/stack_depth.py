#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""How deep the stack goes on the AC791N image, from the disassembly the build already writes.

(FASE 4/10 2026-12-28) THE SAME PARSER AS tools/stack_worst.py AND tools/stack_scan.py. The three answered this one
question and two of them were wrong: on the listing of v3.6.10 this one said 7 548 B, `stack_scan` said 7 632 B and
`stack_worst` said 4 288 B. The model is tools/stack_parse.py: function boundaries from the symbol table (a jump
table's `.GJTIE…` label is not a function), the frame is the prologue up to the first call, and a call is resolved by
its address. What changes here is only the report: this tool is for one root at a time.

The Bug #113 report has a return to an address no image has, so the question "how much stack does a path use" has to
be answered with the unit's own code, not with the host's frames: pi32v2 saves a different register set and sizes
its locals differently.

It is a static upper bound, not a measurement: the longest edge is taken at every level whether or not one input
reaches it, and the interrupt frames (IRQ, the audio ISR) are not in it. It is still the number that matters,
because the user stack is a fixed window.

  python3 tools/stack_depth.py build/felucca.dis --elf build/felucca.elf [--root fm1_main]
  python3 tools/stack_depth.py build/felucca.dis --syms build/felucca.syms

The window: tools/memmap.py USTACK_LO 0x01C76900 .. USTACK_TOP 0x01C7A000 = 14 080 B.
"""
import argparse
import json
import sys

import stack_parse

USTACK_BYTES = 0x01C7A000 - 0x01C76900
DEFAULT_ROOTS = ["_start", "fm1_main", "graph_tech", "draw_graph", "project_restore_runtime",
                 "ed_handle", "edit_param", "up_load", "proj_import"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dis", help="felucca.dis from a target build")
    ap.add_argument("--elf", default=None, help="the ELF the listing came from (its .syms is read when it exists)")
    ap.add_argument("--syms", default=None, help="a symbol listing (nm -S style) instead of the ELF's own")
    ap.add_argument("--root", action="append", default=[], help="function to report (repeatable)")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()

    img = stack_parse.load(a.dis, elf=a.elf, syms=a.syms)
    if not img.size:
        sys.exit("stack_depth: no symbols: pass --elf or --syms (a listing's own labels are the last resort and "
                 "they are only used when there is nothing else)")
    roots = [r for r in (a.root or DEFAULT_ROOTS) if r in img.size]
    worst = img.worst()
    if a.json:
        print(json.dumps({"dis": a.dis, "functions": len(img.size),
                          "worst": {"bytes": worst[0], "root": worst[1], "chain": list(worst[2]),
                                    "lower_bound": worst[3]},
                          "roots": [{"root": r, "bytes": img.depth(r)[0], "chain": list(img.depth(r)[1])}
                                    for r in roots]}))
        return 0
    for r in roots:
        d, p, lo = img.depth(r)
        print("%s: %d B of %d (%d %%), %d frames%s" %
              (r, d, USTACK_BYTES, 100 * d // USTACK_BYTES, len(p), " (lower bound)" if lo else ""))
        print("   " + " -> ".join(p[:14]))
    print("worst chain in the image: %d B (%d %% of the window)%s" %
          (worst[0], 100 * worst[0] // USTACK_BYTES, " (lower bound)" if worst[3] else ""))
    print("   " + " -> ".join(worst[2][:16]))
    print("biggest frames:")
    for v, k in img.biggest(12):
        print("  %6d B  %s" % (v, k))
    return 0


if __name__ == "__main__":
    sys.exit(main())
