#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/8 2026-12-28) INSTRUCTION BLOCKS THAT APPEAR MORE THAN ONCE.

tools/dup_code.py finds whole functions that are byte-identical. This goes one level down: it slides a window of N
bytes over .text and reports the sequences that appear two or more times, with the function that holds each copy.
A block that repeats inside one function is code the compiler unrolled; a block that repeats across two functions is
a helper waiting to be written. Neither is a saving by itself: the report is the evidence, the source change is the
decision, and the ELF after the change is the measurement.

  dup_blocks.py <elf> <syms> [--n 24] [--top 20] [--same] [--cross]
"""
import hashlib
import struct
import sys
from collections import defaultdict
from pathlib import Path


def text_section(path):
    data = Path(path).read_bytes()
    e_shoff, = struct.unpack_from("<I", data, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    heads = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        heads.append(struct.unpack_from("<IIIIII", data, off))
    stroff = heads[e_shstrndx][4]
    for name, typ, flags, addr, offset, size in heads:
        end = data.index(b"\x00", stroff + name)
        if data[stroff + name:end] == b".text" and size:
            return addr, data[offset:offset + size]
    raise SystemExit("dup_blocks: no .text in %s" % path)


def functions(path):
    """(start, end, name) for every function symbol in .text, from `llvm-objdump -t`."""
    out = []
    for line in Path(path).read_text(errors="ignore").splitlines():
        f = line.split()
        if len(f) < 6 or f[2] not in ("F", "f") or f[3] != ".text":
            continue
        try:
            addr, size = int(f[0], 16), int(f[4], 16)
        except ValueError:
            continue
        if size:
            out.append((addr, addr + size, f[5]))
    return out


def owner(funcs, addr):
    """the function that holds `addr`. The LAST start at or below it wins, and its end must cover the address: a
    symbol with an aliased or over-long size (libc's memset in a stripped image) can otherwise swallow the section."""
    import bisect
    i = bisect.bisect_right([f[0] for f in funcs], addr) - 1
    if i < 0:
        return "?"
    s, e, n = funcs[i]
    return n if addr < e else "?"


def main():
    args = sys.argv[1:]
    if len(args) < 2:
        raise SystemExit(__doc__.strip().splitlines()[-1])
    n = 24
    top = 20
    if "--n" in args:
        n = int(args[args.index("--n") + 1])
    if "--top" in args:
        top = int(args[args.index("--top") + 1])
    base, blob = text_section(args[0])
    funcs = sorted(functions(args[1]))
    seen = defaultdict(list)
    for i in range(0, len(blob) - n):
        seen[blob[i:i + n]].append(i)
    rows = []
    for block, hits in seen.items():
        if len(hits) < 2:
            continue
        names = [owner(funcs, base + h) for h in hits]
        if any(n == "?" for n in names):      # .text carries data too (the packed blobs): not code, not a saving
            continue
        same = any(names.count(x) > 1 for x in set(names))
        cross = len(set(names)) > 1
        rows.append((len(hits), block, hits, names, same, cross))
    # a repeated run of zeros or 0xFF is padding, not code
    rows = [r for r in rows if r[1].count(0) < n and r[1].count(255) < n]
    rows.sort(key=lambda r: (-r[0], r[3][0]))
    total = 0
    for count, block, hits, names, same, cross in rows[:top]:
        total += (count - 1) * n
        print("%2dx %2dB  %s  %s" % (count, n, "same-func" if same else "        ", ", ".join(names)))
    print("dup_blocks: top %d groups could free up to %d B if each became one call" % (min(top, len(rows)), total))
    print("dup_blocks: %d repeated %d-byte sequences in .text" % (len(rows), n))


if __name__ == "__main__":
    main()
