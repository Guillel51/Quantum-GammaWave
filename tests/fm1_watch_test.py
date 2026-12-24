#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/3 2026-12-24) tools/fm1_watch.py's frame parser, checked without a port.

The reader tool talks to the FM-1 over USB-MIDI, so its happy path only runs with a unit plugged in. The
parser is the part that decides what the instrument said, and it is pure: it takes the bytes of one F0..F7
frame and returns (kind, text). Every frame here is built by hand from the protocol in
firmware/src/announce.c, so this test runs on any host -- Windows, Linux or CI -- with no MIDI stack at all.

  python3 tests/fm1_watch_test.py
"""
import importlib.util
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("fm1_watch", ROOT / "tools" / "fm1_watch.py")
fwatch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fwatch)

fails = 0


def check(name, got, want):
    global fails
    if got != want:
        fails += 1
        print("  FAIL %s\n       got  %r\n       want %r" % (name, got, want))
    else:
        print("  ok   %s" % name)


def frame(cmd, *args):
    """F0 7D 53 52 cmd args.. F7 -- the screen reader's envelope."""
    return bytes([0xF0, 0x7D, 0x53, 0x52, cmd]) + bytes(args) + bytes([0xF7])


print("the screen reader's frames, as this reader reads them")

# what the unit actually answered on 2026-12-24 (v3.5.52), byte for byte from build/fm1_watch.log
hello = bytes([0xF0, 0x7D, 0x53, 0x52, 0x01, 0x01]) + b"Quantum GammaWave v3.5.52" + bytes([0x00, 0x00, 0xF7])
check("the HELLO the unit sent parses to its name", fwatch.decode(hello),
      ("HELLO", "Quantum GammaWave v3.5.52"))

check("a HELLO with no words link still gives the name",
      fwatch.decode(frame(1, 1) + b"NAME" + bytes([0xF7])), ("HELLO", "NAME"))
check("the model name goes before the first zero", fwatch.decode(frame(1, 1) + b"FM-1_965" + bytes([0, 1, 2]) + bytes([0xF7])),
      ("HELLO", "FM-1_965"))

check("SAY with flags NOW", fwatch.decode(frame(16, 1) + b"HOME MAIN" + bytes([0xF7])), ("NOW", "HOME MAIN"))
check("SAY with no flags", fwatch.decode(frame(16, 0) + b"LEVEL 96" + bytes([0xF7])), ("SAY", "LEVEL 96"))
check("SAY with KEEP is a warning", fwatch.decode(frame(16, 2) + b"BATTERY LOW" + bytes([0xF7])), ("WARN", "BATTERY LOW"))
check("NOW and KEEP together still read as a warning",
      fwatch.decode(frame(16, 3) + b"NO FILE" + bytes([0xF7])), ("WARN", "NO FILE"))
check("an empty SAY is a SAY", fwatch.decode(frame(16, 1) + bytes([0xF7])), ("NOW", ""))

# the crash page is a screen: its words arrive here like any other, and this is what the log will hold
check("the red page's own words are read as words",
      fwatch.decode(frame(16, 1) + b"CRASH CAUSE PC OUT OF RANGE" + bytes([0xF7])),
      ("NOW", "CRASH CAUSE PC OUT OF RANGE"))

check("a command this reader does not speak is marked, not dropped",
      fwatch.decode(frame(9, 1, 2, 3)), ("OTHER", "09 01 02 03"))

# what must be refused: a reader that printed these as text would invent words
check("a frame with no F7 is refused", fwatch.decode(frame(16, 1) + b"HOME"), None)
check("a frame of another manufacturer is refused",
      fwatch.decode(bytes([0xF0, 0x7D, 0x00, 0x00, 0x01, 0x01, 0xF7])), None)
check("a too short frame is refused", fwatch.decode(bytes([0xF0, 0x7D, 0x53, 0x52, 0xF7])), None)
check("an empty frame is refused", fwatch.decode(b""), None)
check("a plain note is not a frame", fwatch.decode(bytes([0x90, 60, 100])), None)
check("a truncated SAY (command, no flags) is refused", fwatch.decode(frame(16)), None)

# 8-bit bytes inside the body are status bytes, not text: the unit never sends them, but a mis-framed buffer
# must not become words with a high bit in them
check("8-bit bytes inside a SAY body are dropped",
      fwatch.decode(frame(16, 1) + bytes([0x41, 0xF8, 0x42]) + bytes([0xF7])), ("NOW", "AB"))

print("fm1 watch: %s" % ("all passed" if not fails else "%d FAILED" % fails))
sys.exit(1 if fails else 0)
