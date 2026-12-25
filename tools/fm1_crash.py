#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""0x14: read the crash record of the FM-1's .noinit and save it.

The FM-1 answers the update channel's SysEx frames while it runs: 0x11 is the identity, 0x12 the NOR's id, 0x13 a
read-only flash read, and 0x14 (firmware v3.5.71 and later) the crash record of the last crash or hang -- the same
96-byte record its red page shows, read out of RAM. 0x14 never touches flash: it is a copy of a struct and an answer.

This tool sends 0x14 with a fresh nonce, checks the unit's own checksum, checks that the nonce comes back, checks the
CRC over the body, decodes the 92 bytes by field name and writes a JSON file. A unit whose firmware has no 0x14
answers nothing: the tool says so and saves nothing. Nothing here writes to the unit.

    python3 tools/fm1_crash.py                      # read, print, save fm1_crash.json
    python3 tools/fm1_crash.py --save out.json
"""
import argparse
import json
import os
import secrets
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm1_probe

CMD_CRASH = 0x14
PROTO = 1
RECORD_SIZE = 96
# fm1_crash_t, in the order the struct is laid out (firmware/hal/fm1_crash.h): 24 words = 96 bytes
FIELDS = ["magic", "count", "vec", "pc", "rets", "emu", "dbg", "sp", "psr", "icfg", "uptime_ms", "usp",
          "etm0", "etm1", "etm2", "etm3", "early", "core", "nested", "stk_used", "stage", "page", "reset", "gx"]
STATUS = {0: "ok", 1: "no-record", 7: "malformed-request"}
# (P3_RST, firmware/src/crash_info.h CR_RST_*) and the same priority cr_reset_name() uses
CR_RST_POWER, CR_RST_VDDIO, CR_RST_WDT, CR_RST_VCM = 1 << 0, 1 << 1, 1 << 2, 1 << 3
CR_RST_LONG, CR_RST_1V2, CR_RST_SOFT = 1 << 4, 1 << 5, 1 << 6


def reset_name(p3):
    """the same names, in the same order, as cr_reset_name() (firmware/src/crash_info.h)"""
    if p3 & CR_RST_WDT:
        return "WATCHDOG"
    if p3 & CR_RST_SOFT:
        return "SOFT"
    if p3 & CR_RST_LONG:
        return "LONG PRESS"
    if p3 & CR_RST_VDDIO:
        return "VDDIO LOW"
    if p3 & CR_RST_VCM:
        return "VCM"
    if p3 & CR_RST_1V2:
        return "1V2"
    if p3 & CR_RST_POWER:
        return "POWER-ON"
    return "?"


def decode(body):
    """one 0x14 reply body -> dict; raises fm1_probe.ProbeError on anything that does not hold"""
    if len(body) < 8:
        raise fm1_probe.ProbeError("frame", "0x14 reply of %d bytes" % len(body))
    ver, st, nonce = body[0], body[1], struct.unpack_from("<I", body, 2)[0]
    payload = body[6:]
    want = fm1_probe.crc16(body[:6 + len(payload) - 2]) if len(payload) >= 2 else 0
    got = struct.unpack_from("<H", body, 6 + len(payload) - 2)[0] if len(payload) >= 2 else 0
    if ver != PROTO:
        raise fm1_probe.ProbeError("version", "reply version %d" % ver)
    if got != want:
        raise fm1_probe.ProbeError("crc", "body crc %04x, want %04x" % (got, want))
    if st != 0:
        return {"status": st, "status_name": STATUS.get(st, "status-%d" % st), "nonce": nonce, "record": None}
    rec = payload[:-2]
    if len(rec) != RECORD_SIZE:
        raise fm1_probe.ProbeError("frame", "record of %d bytes, want %d" % (len(rec), RECORD_SIZE))
    words = struct.unpack("<%dI" % len(FIELDS), rec)
    d = dict(zip(FIELDS, words))
    d["etm"] = [d.pop("etm0"), d.pop("etm1"), d.pop("etm2"), d.pop("etm3")]
    return {"status": 0, "status_name": "ok", "nonce": nonce, "record": d}


def read_crash(link, timeout=1.0):
    """one 0x14 exchange -> dict (status, nonce, record or None)"""
    nonce = secrets.randbits(32)
    body = struct.pack("<BI", PROTO, nonce)
    body += struct.pack("<H", fm1_probe.crc16(body))
    link.drain()
    reply = fm1_probe._transact(link, CMD_CRASH, body, CMD_CRASH, timeout)
    out = decode(reply)
    if out["nonce"] != nonce:
        raise fm1_probe.ProbeError("replay", "nonce %08x, sent %08x" % (out["nonce"], nonce))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--save", default="fm1_crash.json", help="JSON file to write (default fm1_crash.json)")
    ap.add_argument("--port", default="Felucca", help="substring of the MIDI port name")
    ap.add_argument("--timeout", type=float, default=1.5)
    a = ap.parse_args()
    import fm1_midi
    try:
        link = fm1_midi.Link(a.port)
    except SystemExit as e:
        raise SystemExit("MIDI: %s" % e)
    try:
        r = read_crash(link, a.timeout)
    except fm1_probe.ProbeError as e:
        raise SystemExit("0x14: %s: %s (a firmware before v3.5.71 has no 0x14; nothing was read)" % (e.code, e))
    out = {"cmd": "0x14", "nonce": "%08x" % r["nonce"], "status": r["status"], "status_name": r["status_name"]}
    if r["record"] is None:
        print("0x14: %s (the unit has no record in .noinit)" % r["status_name"])
        json.dump(out, open(a.save, "w"), indent=2)
        print("saved", a.save)
        return 1
    rec = r["record"]
    out["record"] = rec
    out["reset_name"] = reset_name(rec["reset"])
    json.dump(out, open(a.save, "w"), indent=2)
    print("0x14 ok, nonce %s" % out["nonce"])
    for k in FIELDS:
        if k.startswith("etm"):
            continue
        v = rec[k]
        print("  %-10s 0x%08X  %s" % (k, v, rec and (out["reset_name"] if k == "reset" else "")))
    print("  etm        " + " ".join("0x%08X" % x for x in rec["etm"]))
    print("saved", a.save)
    return 0


if __name__ == "__main__":
    sys.exit(main())
