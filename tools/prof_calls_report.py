#!/usr/bin/env python3
"""Pair tests/prof_calls.c output with llvm-nm, so the top of the call count carries names.

tests/prof_calls.c keeps each function as an OFFSET from `main`, because the image moves at every run (ASLR) while
llvm-nm prints link addresses. The report adds main's own address back, then names the greatest symbol at or below it.

    build/host/prof_calls > /c/tmp/calls.txt
    llvm-nm -n --defined-only build/host/prof_calls > /c/tmp/nm.txt
    python3 tools/prof_calls_report.py /c/tmp/calls.txt /c/tmp/nm.txt
"""
import sys


def main():
    calls, order, head = {}, [], ""
    for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
        if line.startswith("blocks"):
            head = line.strip()
            continue
        p = line.split()
        if len(p) != 3:
            continue
        off = int(p[0], 16)
        if off >= 0x80000000:                 # the stored value is a 32-bit two's complement offset
            off -= 0x100000000
        calls[off] = (int(p[1]), float(p[2]))
        order.append(off)
    syms = []
    for line in open(sys.argv[2], encoding="utf-8", errors="replace"):
        p = line.split()
        if len(p) < 3:
            continue
        try:
            syms.append((int(p[0], 16), p[2]))
        except ValueError:
            continue
    syms.sort()
    base = next((a for a, n in syms if n == "prof_anchor"), 0)
    print(head)
    print(f"{'calls/block':>12}  {'total':>10}  symbol")
    for off in order:
        n, per = calls[off]
        absa = base + off
        name, best = "?", -1
        for a, nm in syms:
            if a <= absa and a >= best:
                best, name = a, nm
            elif a > absa:
                break
        print(f"{per:12.1f}  {n:10d}  {name}")


if __name__ == "__main__":
    main()
