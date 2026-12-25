#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 2/3 2026-12-26) THE FRAME THE FIRMWARE BUILT, READ BY THE TOOL ON THE PC.

tests/ota_crash_test.c builds the 0x14 reply with the firmware's own code (ota.c, host build) and writes it as hex.
This hands that file to tools/fm1_crash.py --hex and checks the whole pipe, word by word:

  - the reply is 104 bytes: ver, status, nonce, the 96-byte record and the CRC;
  - the tool accepts it as status 0 with the nonce it was sent and the CRC the unit computed;
  - all 24 words come back, and every one equals what the C side put in the record (byte i = i*7+3);
  - the JSON keeps both forms of every word (hex and decimal) and names the fields the header declares;
  - a single flipped byte makes the tool refuse the frame: the checker can fail.

    python3 tests/fm1_crash_frame_test.py OUT/fm1_crash_frame.hex

The hex file is written by `ota_crash_test <path>`, which run_tests.sh runs just before this.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOL = ROOT / "tools" / "fm1_crash.py"
FIELDS = ["magic", "count", "vec", "pc", "rets", "emu", "dbg", "sp", "psr", "icfg", "uptime_ms", "usp",
          "etm", "early", "core", "nested", "stk_used", "stage", "page", "reset", "gx"]


def run_tool(path, out):
    p = subprocess.run([sys.executable, str(TOOL), "--hex", str(path), "--save", str(out)],
                       capture_output=True, text=True)
    return p.returncode, p.stdout + p.stderr


def main():
    if len(sys.argv) < 2:
        print("usage: tests/fm1_crash_frame_test.py OUT/fm1_crash_frame.hex")
        return 2
    frame = Path(sys.argv[1])
    if not frame.exists():
        print("FAIL  %s was not written (did ota_crash_test run with a path?)" % frame)
        return 1
    raw = bytes(int(x, 16) for x in frame.read_text().split())
    if len(raw) != 104:
        print("FAIL  the frame is %d bytes, the protocol says 104 (ver, status, nonce, 96, crc)" % len(raw))
        return 1
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "rec.json"
        rc, log = run_tool(frame, out)
        if rc != 0:
            print("FAIL  the tool refused the frame the firmware built")
            print(log)
            return 1
        j = json.load(open(out))
        if j["record_size"] != 96 or len(j["fields"]) != 24:
            print("FAIL  the JSON does not say 96 bytes / 24 fields")
            return 1
        if j["nonce"] != "deadbeef":
            print("FAIL  nonce %s, the C side sent deadbeef" % j["nonce"])
            return 1
        if j["status_name"] != "ok" or j["crc"] != "%04x" % int.from_bytes(raw[-2:], "little"):
            print("FAIL  status or CRC does not match the frame")
            return 1
        for k in FIELDS:
            v = j["record"][k]
            if isinstance(v, list):
                if len(v) != 4:
                    print("FAIL  %s is not four words" % k)
                    return 1
                continue
            if int(v["hex"], 16) != v["dec"]:
                print("FAIL  %s: hex and decimal disagree" % k)
                return 1
        # the C side filled the record with byte i = i*7+3: rebuild it and compare word by word
        body = raw[6:6 + 96]
        want = [int.from_bytes(body[4 * i:4 * i + 4], "little") for i in range(24)]
        got = []
        for k in j["fields"]:                       # the tool's order: etm0..etm3 are the record's etm list
            if k.startswith("etm"):
                got.append(j["record"]["etm"][int(k[3])]["dec"])
            else:
                got.append(j["record"][k]["dec"])
        if got != want:
            print("FAIL  the decoded words are not the frame's words")
            print(" want", ["%08x" % w for w in want])
            print(" got ", ["%08x" % w for w in got])
            return 1
        for i in range(len(body)):
            if body[i] != (i * 7 + 3) & 0xFF:
                print("FAIL  byte %d of the record is not what ota_crash_test wrote" % i)
                return 1
        bad = Path(d) / "bad.hex"
        t = frame.read_text().split()
        t[10] = "%02X" % (int(t[10], 16) ^ 0x01)          # one byte of the record flipped
        bad.write_text("\n".join(t) + "\n")
        rc2, _ = run_tool(bad, Path(d) / "bad.json")
        if rc2 == 0:
            print("FAIL  the tool accepts a frame with a flipped byte: its CRC check does nothing")
            return 1
    print("0x14 frame: 104 bytes from the firmware's own encoder, 24 words decoded and equal, CRC and nonce "
          "checked, and a flipped byte is refused")
    return 0


if __name__ == "__main__":
    sys.exit(main())
