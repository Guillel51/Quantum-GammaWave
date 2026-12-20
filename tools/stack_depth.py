#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""How deep the stack goes on the AC791N image, from the disassembly the build already writes.

The Bug #113 report has a return to an address no image has, so the question "how much stack does a path use"
has to be answered with the unit's own code, not with the host's frames: pi32v2 saves a different register set
and sizes its locals differently. This reads `felucca.dis` (the target build's own disassembly), takes each
function's frame from its prologue -- `[--sp] = {rets, r15-r4}` pushes 4 B a register, `sp += -N` is the locals --
and follows the `call` instructions to sum the frames along a chain.

It is a static upper bound, not a measurement: the longest edge is taken at every level whether or not one
input reaches it, and the interrupt frames (IRQ, the audio ISR) are not in it. It is still the number that
matters, because the user stack is a fixed window.

  python3 tools/stack_depth.py build/felucca.dis [--root fm1_main]
  python3 tools/stack_depth.py <elf> --objdump            # dumps the ELF first with llvm-objdump -d

The window: tools/memmap.py USTACK_LO 0x01C76900 .. USTACK_TOP 0x01C7A000 = 14 080 B.
"""
import argparse
import collections
import re
import subprocess
import sys

USTACK_BYTES = 0x01C7A000 - 0x01C76900

LABEL = re.compile(r"^([A-Za-z_][\w.]*):$")
BODY = re.compile(r"^\s*[0-9a-f]+:\s+[0-9a-f ]+?\s{2,}(.*)$")


def load(path):
    fns, cur = {}, None
    for line in open(path, errors="ignore"):
        m = LABEL.match(line)
        if m:
            cur = m.group(1)
            fns[cur] = []
            continue
        if cur is None:
            continue
        b = BODY.match(line)
        if b:
            fns[cur].append(re.sub(r"\s+", " ", b.group(1)).strip())
    return fns


def frame_of(seq):
    """saved registers x 4 + the locals the prologue reserves, in bytes"""
    regs = loc = 0
    seen = False
    for text in seq[:16]:
        m = re.match(r"\[--sp\] = \{([^}]*)\}", text)
        if m:
            regs = len([x for x in m.group(1).split(",") if x.strip()])
            continue
        m = re.match(r"sp (\+)?= (-?\d+)$", text)
        if m:
            v = int(m.group(2))
            if v < 0:
                loc += -v
            elif m.group(1) is None and v > 0:
                break
            seen = True
            continue
        if seen:
            break
    return regs * 4 + loc


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dis", help="felucca.dis from a target build")
    ap.add_argument("--root", action="append", default=[], help="function to report (repeatable)")
    args = ap.parse_args()

    fns = load(args.dis)
    frame = {n: frame_of(s) for n, s in fns.items()}
    edges = collections.defaultdict(set)
    for name, seq in fns.items():
        for text in seq:
            if not text.startswith("call "):
                continue
            m = re.search(r"<([^ :>]+)", text)
            if m and m.group(1) in fns:
                edges[name].add(m.group(1))

    memo = {}

    def depth(n, stack=()):
        if n in memo:
            return memo[n]
        base = frame.get(n, 0)
        best, path = base, [n]
        if n not in stack:
            for e in edges[n]:
                d, p = depth(e, stack + (n,))
                if base + d > best:
                    best, path = base + d, [n] + p
        memo[n] = (best, path)
        return memo[n]

    roots = args.root or ["_start", "fm1_main", "graph_tech", "draw_graph", "project_restore_runtime",
                          "ed_handle", "edit_param", "up_load", "proj_import"]
    for r in roots:
        if r not in frame:
            continue
        d, p = depth(r)
        print(f"{r}: {d} B of {USTACK_BYTES} ({100 * d // USTACK_BYTES} %), {len(p)} frames")
        print("   " + " -> ".join(p[:14]))

    worst = max((depth(n) for n in fns), key=lambda x: x[0])
    print(f"worst chain in the image: {worst[0]} B ({100 * worst[0] // USTACK_BYTES} % of the window)")
    print("   " + " -> ".join(worst[1][:16]))

    big = sorted(((v, k) for k, v in frame.items() if v), reverse=True)[:12]
    print("biggest frames:")
    for v, k in big:
        print(f"  {v:6d} B  {k}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
