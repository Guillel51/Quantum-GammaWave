#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""WHAT THE PACKED TABLES WOULD SAVE IF THE ENCODER WERE BETTER, MEASURED ON THE CI ELF.

The five stages that looked for XIP kept saying "pack the tables harder". This tool answers it with bytes
instead of an opinion, from the artefact CI already uploads (`ac791n-<sha>`: the ELF and its .dis):

    python3 tools/lz4_audit.py build/a1/felucca.elf build/a1/felucca.dis

It finds `LZ4_TAB_BLOB` in the symbol table, maps its address to a file offset through the section table
(the mistake that made an earlier attempt fail: the ELF's offsets are not the image's), reads the ten block
lengths out of `lz4_tables_init` in the disassembly -- `r1 = r4 + OFFSET` and `r2 = CLEN`, in call order --
then decompresses every block and re-encodes it with the two encoders the tree already ships. The result is
the true saving: the blocks are independent (each `lz4_expand` starts at offset 0 of its own block), so no
cross-block gain is available without changing the firmware's loader as well.

Measured 2026-12-09 on the v3.3.40 build (b417a5d5): 27 014 B in the blob, 27 014 B back out. Zero. The
greedy encoder, the optimal one and a longer-chain DP all produce the same bytes, because the tables are
already Huffman streams (see tools/font_entropy.py) and a byte-oriented LZ4 block cannot do better on them.
"""
import glob
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lz4blk  # noqa: E402
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def readelf():
    tc = os.environ.get("JIELI_TOOLCHAIN", "")
    if tc:
        for rel in ("pi32v2/bin/readelf", "bin/readelf"):
            p = os.path.join(tc, rel)
            if os.path.exists(p):
                return p
    # this host has no JieLi toolchain: the LLVM one reads the AC791N section and symbol tables the same way
    for name in ("readelf", "llvm-readelf"):
        p = shutil.which(name)
        if p:
            return p
    for pat in ("llvm-mingw*/bin/llvm-readelf", "*/bin/llvm-readelf"):
        for p in glob.glob(os.path.join(os.path.expanduser("~/.qg-tools"), pat)):
            return p
    return "readelf"


def blob_of(elf):
    re_ = readelf()
    syms = subprocess.run([re_, "-sW", elf], capture_output=True, text=True).stdout
    secs = subprocess.run([re_, "-SW", elf], capture_output=True, text=True).stdout
    addr = size = None
    for line in syms.splitlines():
        f = line.split()
        if f and f[-1] == "LZ4_TAB_BLOB":
            # value, size, type, bind, vis, section-index
            try:
                addr, size = int(f[1], 16), int(f[2])
            except (IndexError, ValueError):
                pass
    if addr is None:
        sys.exit("lz4_audit: no LZ4_TAB_BLOB in %s" % elf)
    base = off = None
    for line in secs.splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+PROGBITS\s+([0-9a-f]+)\s+([0-9a-f]+)", line)
        if m:
            name, va, fo = m.group(1), int(m.group(2), 16), int(m.group(3), 16)
            if va <= addr < va + 0x1000000:
                base, off = va, fo
                break
    if base is None:
        sys.exit("lz4_audit: no PROGBITS section holds 0x%x" % addr)
    raw = open(elf, "rb").read()
    start = off + (addr - base)
    return raw[start:start + size]


def blocks_of(dis):
    """(offset, clen) per lz4_expand call, read from lz4_tables_init's own code."""
    text = open(dis, encoding="utf-8", errors="ignore").read()
    body = text.split("lz4_tables_init:", 1)
    if len(body) < 2:
        sys.exit("lz4_audit: no lz4_tables_init in the disassembly")
    body = body[1].split("\n\n", 1)[0]
    # the compiler puts the length in r2 before the offset in r1 (`r2 = 892` .. `r1 = r4`), so the two are
    # collected in either order and paired when both are known; `r1 = r4` with no addend is block 0.
    # The blob is a plain concatenation in call order (lz4_tab.c: `LZ4_TAB_BLOB + LZ4_FM6_CLEN + ...`), so the
    # offset of a block is the sum of the lengths before it. Only the lengths are read: the offsets the compiler
    # builds with `r1 = r4 + r0`, `r1 = r4 + 0x3B40` or a bare `r1 = r4` are three shapes, and the sum is exact.
    lens = [int(m.group(1)) for m in re.finditer(r"\br2 = (\d+)", body)]
    out, pos = [], 0
    for c in lens:
        out.append((pos, c))
        pos += c
    return out


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    blob = blob_of(sys.argv[1])
    blocks = blocks_of(sys.argv[2])
    old = new = 0
    print("blob %d B, %d blocks" % (len(blob), len(blocks)))
    for k, (off, clen) in enumerate(blocks):
        d = lz4blk.decompress(blob[off:off + clen])
        c = min(lz4blk.compress(d), lz4blk.compress_opt(d), key=len)
        if lz4blk.decompress(c) != d:
            sys.exit("lz4_audit: block %d does not round-trip" % k)
        print("  block %d: offset %5d clen %5d len %5d  best %5d  %+d" % (k, off, clen, len(d), len(c), len(c) - clen))
        old += clen
        new += len(c)
    print("total %d -> %d (%+d B)" % (old, new, new - old))


if __name__ == "__main__":
    main()
