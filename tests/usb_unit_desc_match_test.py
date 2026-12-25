#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-26) WHICH BUILD THE UNIT RUNS, BY ITS DESCRIPTOR, BYTE FOR BYTE.

`tests/usb_desc_dump.c` read the 101-byte configuration the unit answers with. `tests/usb_unit_desc_emit.c` compiles
`firmware/src/usb.c` as a MIDI-only build (FELUCCA_CDC=0, FELUCCA_UAC=0, console not presented) and prints its own
configuration. If the two agree in every byte but the MS header's `wTotalLength`, three things are established at
once, without a driver and without flashing:

  - the unit runs THIS source's MIDI-only variant (not the release's default build, which is 249 bytes and 5
    interfaces);
  - the only difference the tree carries is the correction of v3.5.74, so the image on the unit is the one before it;
  - every other field -- jacks, endpoints, cables, interface numbers -- is the source's, so the descriptor the host
    rejected is the descriptor the source writes, not something the unit invented.

    python3 tests/usb_unit_desc_match_test.py unit.hex source.emit

Both files are hex bytes, one per line. The source file's first line is the length.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UNIT = ROOT / "tests" / "data" / "usb_cfg_fm1_2026-12-26.hex"


def load_hex(p, skip_first=False):
    toks = Path(p).read_text().split()
    if skip_first and toks:                         # usb_unit_desc_emit prints the length in decimal first
        toks = toks[1:]
    return bytes(int(x, 16) for x in toks)


def main():
    if len(sys.argv) < 2:
        print("usage: tests/usb_unit_desc_match_test.py source.emit [unit.hex]")
        return 2
    src = load_hex(sys.argv[1], skip_first=True)
    unit = load_hex(sys.argv[2] if len(sys.argv) > 2 else UNIT)
    if len(unit) != 101 or len(src) != 101:
        print("FAIL  unit %d bytes, source %d: both must be 101 (MIDI only, no console)" % (len(unit), len(src)))
        return 1
    diff = [(i, unit[i], src[i]) for i in range(len(unit)) if unit[i] != src[i]]
    allowed = {(41, 0x41, 0x25)}                    # the MS header's wTotalLength: the v3.5.74 correction
    bad = [d for d in diff if d not in allowed]
    if bad:
        print("FAIL  the unit and the source's MIDI-only build differ in %d bytes, and not only the MS header:" %
              len(bad))
        for i, u, s in bad[:12]:
            print("  offset %3d: unit 0x%02X, source 0x%02X" % (i, u, s))
        return 1
    if not diff:
        print("unit descriptor: identical to this source's MIDI-only build, byte for byte (the correction is "
              "already on the unit)")
        return 0
    print("unit descriptor: this source's MIDI-only build, byte for byte, except offset 41 "
          "(unit 0x41, source 0x25 -- the v3.5.74 correction)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
