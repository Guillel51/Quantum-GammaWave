#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE DRUM BARS, ROUND-TRIPPED AGAINST A LINKED ELF.

(3.3.39) song_dice.c's DRUM_BAR used to be 128 `const char *` (512 B of 32-bit pointers in XIP) over 128
literals of 17 bytes. It is now `firmware/src/drum_bars.h`: 44 distinct bars of four bytes (16 steps of two
bits each) and a byte index per (style, lane). tests/drum_bars_test.c checks the decode against the strings
kept in the test; this checks it against the **image that shipped them**, which is the other half of the
claim: it reads DRUM_BAR out of an ELF built before the change, follows all 128 pointers, reads the strings
the firmware really played, decodes the packed table from the header and compares step by step.

  tools/drum_bars_elf.py --elf build/curx/felucca.elf [--header firmware/src/drum_bars.h]

Needs `readelf` (LLVM's, as tools/xip_audit.py does) and the ELF of a build that still had the pointer
table: any AC791N build before df4d735e. It reads files only and never writes one.
"""
import argparse
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STYLES = 16


def readelf(*args):
    out = subprocess.run(["readelf", *args], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("drum_bars_elf: readelf failed: " + out.stderr.strip())
    return out.stdout


def sections(elf):
    """[(name, addr, offset, size)] from `readelf -SW`: what maps an address to a file offset"""
    secs = []
    pat = re.compile(r"\[\s*\d+\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)")
    for line in readelf("-SW", str(elf)).splitlines():
        m = pat.search(line)
        if m:
            secs.append((m.group(1), int(m.group(3), 16), int(m.group(4), 16), int(m.group(5), 16)))
    return secs


def symbol(elf, name):
    """(value, size) of a symbol, or SystemExit: the table has to be there or this proves nothing"""
    pat = re.compile(r"^\s*\d+:\s+([0-9a-f]+)\s+(\d+)\s+\S+\s+\S+\s+\S+\s+\S+\s+" + re.escape(name) + r"$")
    for line in readelf("-sW", str(elf)).splitlines():
        m = pat.match(line)
        if m:
            return int(m.group(1), 16), int(m.group(2))
    raise SystemExit("drum_bars_elf: no %s symbol in %s (this ELF is not from before the packing)" % (name, elf))


def at(secs, addr):
    """the file offset of an address, through the section that holds it"""
    for _, saddr, off, size in secs:
        if saddr <= addr < saddr + size:
            return off + (addr - saddr)
    raise SystemExit("drum_bars_elf: address %08x is in no section" % addr)


def cstr(data, off):
    end = data.index(b"\0", off)
    return data[off:end].decode("latin-1")


def header_tables(path):
    """BAR_BITS (four bytes a bar) and BAR_IDX (a byte per lane) out of the generated header"""
    text = path.read_text(encoding="utf-8")
    bits = re.search(r"BAR_BITS\[\w+\]\[4\] = \{(.*?)\n\};", text, re.S)
    idx = re.search(r"BAR_IDX\[16\]\[8\] = \{(.*?)\n\};", text, re.S)
    if not bits or not idx:
        raise SystemExit("drum_bars_elf: %s does not have the packed tables" % path)
    bars = []
    for row in re.findall(r"\{([^}]*)\}", bits.group(1)):
        b = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", row)]
        if len(b) != 4:
            raise SystemExit("drum_bars_elf: a bar is not four bytes: %r" % row)
        bars.append(b)
    rows = []
    for row in re.findall(r"\{([^}]*)\}", idx.group(1)):
        rows.append([int(v) for v in re.findall(r"\d+", row)])
    if len(bars) < 44 or len(rows) != 16 or any(len(r) != 8 for r in rows):
        raise SystemExit("drum_bars_elf: the tables are not the shapes the reader expects")
    return bars, rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=str(ROOT / "build/curx/felucca.elf"))
    ap.add_argument("--header", default=str(ROOT / "firmware/src/drum_bars.h"))
    a = ap.parse_args()
    elf = Path(a.elf)
    data = elf.read_bytes()
    secs = sections(elf)
    addr, size = symbol(elf, "DRUM_BAR")
    if size != 128 * 4:
        raise SystemExit("drum_bars_elf: DRUM_BAR is %d B, not 128 pointers" % size)
    base = at(secs, addr)
    bars, rows = header_tables(Path(a.header))

    bad = steps = 0
    for s in range(STYLES):
        for l in range(8):
            p = struct.unpack_from("<I", data, base + 4 * (s * 8 + l))[0]
            want = cstr(data, at(secs, p))
            if len(want) > 16:
                raise SystemExit("drum_bars_elf: style %d lane %d is %d chars" % (s, l, len(want)))
            want = want.ljust(16, ".")
            packed = bars[rows[s][l]]
            for i, ch in enumerate(want):
                got = ".xag"[(packed[i >> 2] >> (2 * (i & 3))) & 3]
                steps += 1
                if got != ch:
                    print("drum_bars_elf: style %d lane %d step %d: ELF says %r, packed says %r" % (s, l, i, ch, got))
                    bad += 1
    if bad:
        print("drum_bars_elf: %d of %d steps differ" % (bad, steps))
        return 1
    print("drum_bars_elf: 128 bars, %d steps, the packed table plays exactly what %s shipped" % (steps, elf.name))
    return 0


if __name__ == "__main__":
    sys.exit(main())
