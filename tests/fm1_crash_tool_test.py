#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Host test of tools/fm1_crash.py's 0x14 decoder, with no unit and no MIDI.

The firmware side is proved in tests/ota_crash_test.c (the frame, the status codes, the CRC). What this guards is the
other half: that the tool reads those bytes back into the right fields, refuses a body whose CRC does not hold, refuses
a nonce that is not its own, and never prints a record for a status that says there is none.

    python3 tests/fm1_crash_tool_test.py
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import fm1_probe
import fm1_crash

fails = []


def check(name, ok, why=""):
    print(("ok   " if ok else "FAIL ") + name + ((": " + why) if why and not ok else ""))
    if not ok:
        fails.append(name)


def body_with(rec, nonce=0x12345678, status=0, bad_crc=False):
    body = bytearray([1, status])
    body += struct.pack("<I", nonce)
    body += rec if status == 0 else b""
    c = fm1_probe.crc16(bytes(body))
    if bad_crc:
        c ^= 0x0100
    body += struct.pack("<H", c)
    return bytes(body)


def record():
    return struct.pack("<24I", *[(0x1000 + i) for i in range(24)])


# 1. a good reply: 23 words land in 23 named fields, the four traces stay a list
r = fm1_crash.decode(body_with(record()))
check("status 0 is read as ok", r["status_name"] == "ok")
check("nonce comes back", r["nonce"] == 0x12345678)
rec = r["record"]
check("every word is where the struct puts it", [rec[k] for k in fm1_crash.FIELDS if not k.startswith("etm")] ==
      [0x1000 + i for i, k in enumerate(fm1_crash.FIELDS) if not k.startswith("etm")])
check("etm is the four traces in order", rec["etm"] == [0x1000 + 12, 0x1000 + 13, 0x1000 + 14, 0x1000 + 15])
check("all 24 words are decoded (the four traces folded into one list)", len(rec) == 21 and len(rec["etm"]) == 4)

# 2. the reset word is named the way the firmware names it
check("reset 0x04 is WATCHDOG", fm1_crash.reset_name(0x04) == "WATCHDOG")
check("reset 0x02 is VDDIO LOW", fm1_crash.reset_name(0x02) == "VDDIO LOW")
check("a watchdog bit wins over the supply bits", fm1_crash.reset_name(0x04 | 0x02) == "WATCHDOG")

# 3. guards
try:
    fm1_crash.decode(body_with(record(), bad_crc=True))
    check("a bad body CRC is refused", False)
except fm1_probe.ProbeError as e:
    check("a bad body CRC is refused", e.code == "crc")
try:
    fm1_crash.decode(body_with(b"\x00" * 40))
    check("a short record is refused", False)
except fm1_probe.ProbeError as e:
    check("a short record is refused", e.code == "frame")
out = fm1_crash.decode(body_with(b"", status=1))
check("status 1 reads as no-record and carries no record", out["record"] is None and out["status_name"] == "no-record")
out = fm1_crash.decode(body_with(b"", status=7))
check("status 7 reads as malformed", out["status_name"] == "malformed-request")

# 4. a replayed or late reply is not this request's: read_crash() must refuse a wrong nonce
class FakeLink:
    def __init__(self, reply):
        self.reply = reply
        self.sent = []
    def drain(self):
        pass
    def send(self, pkt):
        self.sent.append(pkt)
        return True
    def read(self, timeout):
        r, self.reply = self.reply, None
        return r

stale = fm1_probe.frame(0x14, body_with(record(), nonce=0x11111111))
try:
    fm1_crash.read_crash(FakeLink(stale))
    check("a reply with another nonce is refused", False)
except fm1_probe.ProbeError as e:
    check("a reply with another nonce is refused", e.code in ("replay", "timeout"))

print("\nfm1_crash_tool_test: %s" % ("all checks ok" if not fails else "FAILED: " + ", ".join(fails)))
sys.exit(1 if fails else 0)
