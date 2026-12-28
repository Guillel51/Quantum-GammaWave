#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 4/4 2026-12-28) THE SAME INSTRUCTIONS TWICE, FOUND BY BYTES AND NOT BY EYE.

A function that appears twice in the image is flash paid twice. This reads the ELF's .text, hashes every function
symbol's bytes and prints the groups that are byte-identical above a minimum size, with the source file each name
belongs to (tools/budget.py's own map). It is a detector, not a fix: whether two equal functions can become one
call is a source decision.

  dup_code.py <elf> <syms> [--min 24]

The syms file is the one the build already writes (`llvm-objdump -t build/felucca.elf`).
"""
import hashlib
import struct
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))


def text_section(path):
    data = Path(path).read_bytes()
    e_shoff, = struct.unpack_from("<I", data, 0x20)
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    heads = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        name, typ, flags, addr, offset, size = struct.unpack_from("<IIIIII", data, off)
        heads.append((name, typ, flags, addr, offset, size))
    stroff = heads[e_shstrndx][4]
    out = {}
    for name, typ, flags, addr, offset, size in heads:
        end = data.index(b"\x00", stroff + name)
        sname = data[stroff + name:end].decode("latin-1")
        if sname == ".text" and size:
            out[".text"] = (addr, data[offset:offset + size])
    return out[".text"]


def symbols(path):
    """(addr, size, kind, section, name) from `llvm-objdump -t`: value, flags, kind, section<TAB>size, name."""
    rows = []
    for line in Path(path).read_text(errors="ignore").splitlines():
        f = line.split()
        if len(f) < 6:                      # value flags kind section size name
            continue
        try:
            addr, size = int(f[0], 16), int(f[4], 16)
        except ValueError:
            continue
        rows.append((addr, size, f[2], f[3], f[5]))
    return rows


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__.strip().splitlines()[-1])
    mn = 24
    if "--min" in sys.argv:
        mn = int(sys.argv[sys.argv.index("--min") + 1])
    base, blob = text_section(sys.argv[1])
    import budget
    names = {r[4] for r in symbols(sys.argv[2])}
    owner = budget._owner_map(names)
    groups = defaultdict(list)
    for addr, size, kind, sect, name in symbols(sys.argv[2]):
        if kind not in ("F", "f") or sect != ".text" or size < mn:
            continue
        off = addr - base
        if off < 0 or off + size > len(blob):
            continue
        groups[hashlib.sha256(blob[off:off + size]).hexdigest()].append((size, name))
    total = 0
    for h, members in sorted(groups.items(), key=lambda kv: -kv[1][0][0]):
        if len(members) < 2:
            continue
        size = members[0][0]
        total += size * (len(members) - 1)
        print("%5d B x %d  %s" % (size, len(members), ", ".join(n for _, n in members)))
        for _, n in members:
            print("            %s" % (owner.get(n) or "core"))
    print("dup_code: %d B paid twice or more" % total)


if __name__ == "__main__":
    main()
