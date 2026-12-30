#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1/10 2026-12-26) A 96-BYTE REPLY IS NOT A RECORD UNLESS ITS FLAGS SAY SO.

Two reads of the connected unit on 2026-12-26 came back with `nested` = 0x10 and a word holding 0x44424731 (`DBG1`,
audio.c's felucca_dbg magic) where etm[3] belongs. This firmware's hang writer sets FM1_CR_FULL as its LAST store and
ORs in only the marks bits, so those bytes cannot be one of its records: the unit runs a build with a different
struct, or the RAM block was torn. tools/fm1_crash.py used to read them field by field anyway and printed
"reset WATCHDOG" -- a fact nothing had proved.

This test feeds the tool the two saved replies and a record shaped the way this firmware writes one:

  - both unit replies decode (CRC, nonce, length) and carry a layout_warning that names the FULL bit;
  - a hang record as main.c builds it (vec 0xFFFFFFFF, nested = FULL | INFLASH) carries none;
  - a fault record with the same flags and a real PC carries none;
  - stripped FULL, the guard fires -- so the check is the flag and not the file.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))

import fm1_crash                                        # noqa: E402
import fm1_probe                                        # noqa: E402

FAIL = []


def check(name, cond, why=""):
    if not cond:
        FAIL.append("%s: %s" % (name, why))
    print("%-58s %s" % (name, "ok" if cond else "FAIL"))


def words_of(path):
    d = json.load(open(path, encoding="utf-8"))["record"]
    flat = {k: v["dec"] for k, v in d.items() if isinstance(v, dict)}
    for i, v in enumerate(d["etm"]):
        flat["etm%d" % i] = v["dec"]
    return [flat[k] for k in fm1_crash.FIELDS]


def frame(words):
    """a 0x14 reply body around these 24 words: version, status, nonce, record, crc16"""
    rec = struct.pack("<24I", *words)
    nonce = 0x1234ABCD
    body = struct.pack("<BBI", fm1_crash.PROTO, 0, nonce) + rec   # version, status ok, nonce
    return body + struct.pack("<H", fm1_probe.crc16(body)), nonce


def main():
    for name in ("fm1_crash_unit_2026-12-26.json", "fm1_crash_unit_2026-12-26_b.json"):
        path = os.path.join(HERE, "data", name)
        words = words_of(path)
        body, nonce = frame(words)
        r = fm1_crash.decode(body)
        check("%s: decodes" % name, r["record"] is not None and r["nonce"] == nonce)
        w = r.get("layout")
        check("%s: flagged, not read as fields" % name, bool(w and "FULL" in w), str(w))
        check("%s: the FULL bit is what is missing" % name, r["record"]["nested"] & fm1_crash.CR_FULL == 0)

    # (FASE 3/10 2026-12-26) AND THE UNIT'S OWN COMPLETE RECORD MUST PASS. The 0x14 read of 21:41Z, after the unit
    # rebooted, came back with FULL set and fits the newest layout with no complaint (tools/fm1_layouts.py): the
    # earlier block was torn, not a different build. The guard has to accept that one or it is refusing evidence.
    d = json.load(open(os.path.join(HERE, "data", "fm1_crash_unit_2026-12-26_complete.json"), encoding="utf-8"))
    flat = {k: v["dec"] for k, v in d["record"].items() if isinstance(v, dict)}
    for i, v in enumerate(d["record"]["etm"]):
        flat["etm%d" % i] = v["dec"]
    r = fm1_crash.decode(frame([flat[k] for k in fm1_crash.FIELDS])[0])
    check("the unit's complete record: no warning", r.get("layout") is None, str(r.get("layout")))
    check("the unit's complete record: a hang, no vector", r["record"]["vec"] == 0xFFFFFFFF)
    check("the unit's complete record: the flash window family",
          fm1_crash.explain(r["record"])[0] == "FLASH WINDOW (XIP off)", fm1_crash.explain(r["record"])[0])

    # a hang record the way firmware/src/main.c builds one: vec 0xFFFFFFFF, nested = FULL | marks
    hang = [
        0x43525348, 7, 0xFFFFFFFF,        # magic "CRSH", count, vec = no vector (a hang)
        0, 0, 0, 0, 0x01C7BFFC,           # pc, rets, emu, dbg, sp
        0, 0, 0, 0x01C799E4,              # psr, icfg, uptime_ms, usp
        558044, 12, 14, 0,                # etm[0..3]: loop_ms, loop_halves, halves at the reset, in_audio
        3, 0, 0, 1234,                    # early, core, nested (set below), stk_used
        32, 0, 4, 0x02008A42]             # stage, page, reset (WDT), gx
    assert len(hang) == 24, len(hang)
    hang[18] = fm1_crash.CR_FULL | 0x10                   # FULL | INFLASH, the /XIP family
    r = fm1_crash.decode(frame(hang)[0])
    check("hang record of this firmware: no warning", r.get("layout") is None, str(r.get("layout")))
    check("hang record: reset reads WATCHDOG", fm1_crash.reset_name(r["record"]["reset"]) == "WATCHDOG")
    check("hang record: /XIP family is INFLASH", r["record"]["nested"] & 0x10 != 0)

    # the same record with FULL stripped must be refused: the guard is the flag, not the shape
    bad = list(hang)
    bad[18] = 0x10
    check("hang record without FULL: flagged", fm1_crash.decode(frame(bad)[0]).get("layout") is not None)


    # (FASE 1/3 P0 2026-12-27) TODAY'S 0x14 READ, AND WHAT IT MUST SAY. The unit answered with a COMPLETE record of a
    # CPU exception (vec 1) whose `emu` carries the hardware stack limit (bit 3) and whose etm words name the drawing
    # path. If this file ever stops decoding -- or reads as a hang, or gains a layout warning -- the tool has drifted from
    # the record it is supposed to read. tests/data/fm1_crash_unit_2026-12-27.json is the raw save of that read.
    d = json.load(open(os.path.join(HERE, "data", "fm1_crash_unit_2026-12-27.json"), encoding="utf-8"))
    flat = {k: v["dec"] for k, v in d["record"].items() if isinstance(v, dict)}
    for i, v in enumerate(d["record"]["etm"]):
        flat["etm%d" % i] = v["dec"]
    r = fm1_crash.decode(frame([flat[k] for k in fm1_crash.FIELDS])[0])
    check("2026-12-27 record: no layout warning", r.get("layout") is None, str(r.get("layout")))
    check("2026-12-27 record: a fault, not a hang", r["record"]["vec"] == 1)
    check("2026-12-27 record: FULL and no second fault",
          r["record"]["nested"] & fm1_crash.CR_FULL and not r["record"]["nested"] & 1)
    check("2026-12-27 record: the cause is the stack limit", r["record"]["emu"] & (1 << 3) != 0)
    check("2026-12-27 record: who stopped says FAULT",
          fm1_crash.explain(r["record"])[0] == "FAULT (CPU exception)")
    check("2026-12-27 record: it followed a power-on",
          fm1_crash.reset_name(r["record"]["reset"]) == "POWER-ON")
    # (v3.5.99) the top moved 128 B down to leave NOINIT out of reach, and the captured 0x01C7C068 is still above it.
    check("2026-12-27 record: the stack pointer is above the supervisor top",
          r["record"]["sp"] > 0x01C7BF80, "%08X" % r["record"]["sp"])

    # ---- WHO STOPPED: one class per witness, and no class without its evidence ----
    def cls(**kw):
        w = list(hang)
        for k, v in kw.items():
            w[{"vec": 2, "etm0": 12, "etm1": 13, "etm2": 14, "etm3": 15, "stk_used": 19, "stage": 20, "nested": 18}[k]] = v
        r = fm1_crash.decode(frame(w)[0])
        assert r.get("layout") is None, r.get("layout")
        return fm1_crash.explain(r["record"])[0]

    check("class: INFLASH -> flash window", cls() == "FLASH WINDOW (XIP off)", cls())
    check("class: IROFF -> interrupts masked", cls(nested=2 | 0x20) == "INTERRUPTS MASKED", cls(nested=2 | 0x20))
    check("class: stage 10 -> clock stall", cls(nested=2, stage=10) == "MILLISECOND CLOCK STALL")
    check("class: in audio ISR", cls(nested=2, etm3=1) == "HANG INSIDE THE AUDIO ISR")
    check("class: audio went on -> loop only",
          cls(nested=2, etm1=100, etm2=2000) == "LOOP ONLY (audio went on)")
    check("class: audio stopped with the loop",
          cls(nested=2, etm1=100, etm2=112) == "LOOP AND AUDIO TOGETHER")
    check("class: no heartbeat -> not determined", cls(nested=2, etm0=0) == "NOT DETERMINED")
    check("class: a vector is a fault, not a hang", cls(vec=1) == "FAULT (CPU exception)")
    check("class: the two windows are ordered", cls(nested=2 | 0x10 | 0x20) == "FLASH WINDOW (XIP off)")

    # (FASE 2/3 P0 2026-12-30) A PART CAPTURE OF v3.6.19 AND LATER: the RAM block writes the STKT sentinel on every
    # capture, INISR in nested, rete/retx in etm[1]/etm[2] and the raw SFC_CON in icfg. Without STKT the record is an
    # older build's (or torn) and the tool must not read its etm words or icfg as this incident's.
    part = [
        0x43525348, 3, 1,                     # magic, count, vec = CPU exception
        0x02871310, 0x0201407A, 0, 0x1000,    # pc, rets, emu, dbg
        0x01C7BF7C, 0x40000, 0x80000000, 0,   # sp, psr, icfg = SFC_CON busy, uptime (tail's, stale)
        0x01C799DC,                           # usp
        0x020591C0, 0x0201407A, 0x02071310, 0x53544B54,   # etm: *(usp), rete, retx, STKT
        0, 0, 0x80, 99,                       # early, core 0, nested = INISR, stk_used (stale)
        0xFF, 0xFF, 1, 0x00043322]            # stage, page, reset POWER-ON, gx (stale)
    r = fm1_crash.decode(frame(part)[0])
    w, why = r.get("layout") or "", fm1_crash.explain(r["record"])[1]
    check("PART with STKT: warned, names STKT and the ISR context", "STKT" in w and "ISR" in w, w)
    check("PART with INISR: explain says the exception interrupted an ISR", "interrupted an ISR" in why, why)
    task = list(part)
    task[18] = 0
    check("PART without INISR: task code", "task code" in fm1_crash.explain(fm1_crash.decode(frame(task)[0])["record"])[1])
    old = list(part)
    old[15] = 0xE92B6792                   # etm[3] as v3.6.17 left it: the previous run's trace word
    r = fm1_crash.decode(frame(old)[0])
    w, why = r.get("layout") or "", fm1_crash.explain(r["record"])[1]
    check("PART without STKT: warned as older/torn, names no ISR claim",
          "STKT" in w and "older" in w and "resolved" not in w.lower() and "task code" not in why, w)

    if FAIL:
        print("\n%d FAILED" % len(FAIL))
        for f in FAIL:
            print("  " + f)
        return 1
    print("\nall passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
