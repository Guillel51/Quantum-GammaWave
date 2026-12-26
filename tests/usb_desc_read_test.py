#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 2026-12-26, extended 2026-12-26) THE DESCRIPTOR THE UNIT SENT, AND WHAT IT BREAKS.

tests/data/usb_cfg_fm1_2026-12-26.hex is the 101-byte configuration `tests/usb_desc_dump.c` read from the hub for
VID_1209 / PID_0001 on port 2 (class: USB, this host). tools/usb_desc_read.py walks it as a driver does.

What this test holds:

  - the file the unit sent reports exactly ONE problem, and it is the MS header's wTotalLength (65 where the header
    and its four jacks are 37);
  - the same bytes with that one field corrected report none -- so the correction in firmware/src/usb.c (`D_MIDI`
    0x41 -> 0x25) is the change that makes the block follow table 6-2 of USB MIDI 1.0;
  - the two files are otherwise identical: a fix of one byte is one byte.

(2026-12-26) THE CHECKER GREW A JACK GRAPH AND EVERY RULE IS PROVED ABLE TO FAIL. A checker that only ever returns
"one problem" on one file says nothing about the rules it claims to apply: five defects are now written into the
corrected file (a duplicated jack id, a source jack that does not exist, an endpoint carrying the wrong jack, a bulk
packet a host refuses, an interface whose bNumEndpoints is not what it carries) and each one must be rejected by its
own message. The unit's own block stays at exactly one problem, which is the claim the evidence rests on.
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REAL = ROOT / "tests" / "data" / "usb_cfg_fm1_2026-12-26.hex"
FIXED = ROOT / "tests" / "data" / "usb_cfg_fm1_2026-12-26_fixed.hex"
TOOL = ROOT / "tools" / "usb_desc_read.py"

# (byte offset in the corrected file, value that is also correct today, defect value, the words the checker must say)
DEFECTS = [
    (59, "03", "01", "is declared twice"),                  # OUT jack 3 renamed to 1
    (70, "01", "09", "which is not declared"),              # OUT jack 4 takes data from a jack that is not there
    (100, "03", "02", "carries jack 2, an IN jack"),        # IN endpoint 0x81 carries an external IN jack
    (77, "40", "80", "max packet 128"),                     # bulk packet a full-speed host refuses
    (31, "02", "03", "declares bNumEndpoints 3"),           # interface 1 promises three endpoints, carries two
]


def run(path):
    p = subprocess.run([sys.executable, str(TOOL), str(path)], capture_output=True, text=True)
    return p.returncode, p.stdout


def main():
    rc, out = run(REAL)
    if rc != 1:
        print("FAIL  the descriptor the unit sent does not report a problem")
        return 1
    if "MS header wTotalLength 65" not in out:
        print("FAIL  the problem reported is not the MS header's wTotalLength")
        print(out)
        return 1
    if out.count("PROBLEM") != 1:
        print("FAIL  more than one problem in the unit's descriptor: the reader mis-parses")
        print(out)
        return 1
    if "bNumEmbMIDIJack" in out:
        print("FAIL  the reader still prints a bNumEmbMIDIJack field: an MS header has none")
        return 1
    rc, out = run(FIXED)
    if rc != 0:
        print("FAIL  the corrected descriptor is still reported as wrong")
        print(out)
        return 1
    if "jacks [3]" not in out:
        print("FAIL  the IN endpoint's embedded jack is not read as jack 3 (table 6-4: the id is the 5th byte)")
        print(out)
        return 1
    a = [l for l in REAL.read_text().split() if l]
    b = [l for l in FIXED.read_text().split() if l]
    if len(a) != len(b) or len(a) != 101:
        print("FAIL  the two files are not the same 101 bytes")
        return 1
    diff = [i for i in range(len(a)) if a[i] != b[i]]
    if diff != [41] or a[41].upper() != "41" or b[41].upper() != "25":
        print("FAIL  the fix is not exactly byte 41: 0x41 -> 0x25 (differs at %r)" % diff)
        return 1
    with tempfile.TemporaryDirectory() as d:
        bad = Path(d) / "back.hex"
        shutil.copy(FIXED, bad)
        t = bad.read_text().split()
        t[41] = "41"
        bad.write_text("\n".join(t) + "\n")
        rc, _ = run(bad)
        if rc != 1:
            print("FAIL  the checker accepts the byte back at 0x41")
            return 1
        for off, good, defect, words in DEFECTS:        # each rule, proved able to fail
            t = FIXED.read_text().split()
            if t[off].upper() != good:
                print("FAIL  byte %d is %s, the defect table says %s: the table is stale" % (off, t[off], good))
                return 1
            t[off] = defect
            f = Path(d) / ("bad%d.hex" % off)
            f.write_text("\n".join(t) + "\n")
            rc, out = run(f)
            if rc != 1 or words not in out:
                print("FAIL  byte %d -> %s was not rejected by its rule (%r)" % (off, defect, words))
                print(out)
                return 1
    print("USB descriptor: the unit's block breaks exactly one rule (MS header 65, the jacks end at 37); the "
          "one-byte correction clears it; and the five graph, endpoint and packet rules each reject their defect")
    return 0


if __name__ == "__main__":
    sys.exit(main())
