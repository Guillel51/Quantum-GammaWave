#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""0x14: read the crash record of the FM-1's .noinit and save it, with its papers.

The FM-1 answers the update channel's SysEx frames while it runs: 0x12 is the identity, 0x13 a read-only flash read,
and 0x14 (firmware v3.5.73 and later) the crash record of the last crash or hang -- the same record its red page
shows, read out of RAM. 0x14 never touches flash: it is a copy of a struct and an answer.

This tool sends 0x14 with a fresh nonce, checks the reply's version, the nonce, the unit's own CRC16, and the record's
exact length, decodes the 96 bytes by field name and writes a JSON file that keeps the evidence: when it was read,
which port, which protocol, the nonce and the CRC, every field in hex and in decimal, and the firmware's identity
when the unit answers 0x12. Nothing is rounded and nothing is edited: the words are what the unit sent.

(FASE 2/3 2026-12-26) THE SIZE IS 96, AND IT IS MEASURED, NOT COPIED. `fm1_crash_t` was 92 B in one document and
96 B in another because the `home` field left the struct and `early` and `gx` joined it; `tests/crash_report_test.c`
compiles the header and asserts 24 words / 96 B, and `firmware/hal/fm1_crash.h` carries the same `_Static_assert`, so
the firmware cannot be built with a different width. RECORD_SIZE follows the struct, never a document.

    python3 tools/fm1_crash.py                      # read, print, save fm1_crash.json
    python3 tools/fm1_crash.py --save out.json
    python3 tools/fm1_crash.py --hex frame.hex      # decode a saved reply offline, no unit needed

A unit whose firmware has no 0x14 answers nothing: the tool says so and saves nothing. Nothing here writes to the unit.
"""
import argparse
import json
import os
import platform
import secrets
import struct
import sys
from datetime import datetime, timezone

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm1_probe

TOOL = "tools/fm1_crash.py"
CMD_CRASH = 0x14
PROTO = 1
RECORD_SIZE = 96
# fm1_crash_t, in the order the struct is laid out (firmware/hal/fm1_crash.h): 24 words = 96 bytes
FIELDS = ["magic", "count", "vec", "pc", "rets", "emu", "dbg", "sp", "psr", "icfg", "uptime_ms", "usp",
          "etm0", "etm1", "etm2", "etm3", "early", "core", "nested", "stk_used", "stage", "page", "reset", "gx"]
STATUS = {0: "ok", 1: "no-record", 7: "malformed-request"}
# (FASE 1/10 2026-12-26) THE 96 BYTES ARE NOT THE STRUCT JUST BECAUSE THE LENGTH MATCHES.
# The two reads of the connected unit (2026-12-26, tests/data/fm1_crash_unit_2026-12-26*.json) decoded to a record
# with `nested` = 0x10 -- no FM1_CR_FULL -- and a DBG1 word, so their bytes are not a record of this firmware: a
# different build's layout, or RAM a reset tore. This firmware's hang writer sets FULL as its LAST store, so a block
# without that bit is not one of its records, and reading it field by field invents a reset, a stage and an engine.
# One flag is the whole test.
CR_MAGIC = 0x43525348             # firmware/hal/fm1_crash.h FM1_CRASH_MAGIC ("CRSH")
CR_FULL = 2                       # firmware/hal/fm1_crash.h FM1_CR_FULL
CR_INISR = 0x80                   # FM1_CR_INISR: ssp was below the supervisor top, so an ISR frame was live
CR_STKT = 0x53544B54               # etm[3] sentinel the RAM block writes on every capture (v3.6.19 and later)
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
        return {"status": st, "status_name": STATUS.get(st, "status-%d" % st), "nonce": nonce, "crc": got,
                "record": None}
    rec = payload[:-2]
    if len(rec) != RECORD_SIZE:
        raise fm1_probe.ProbeError("frame", "record of %d bytes, want %d" % (len(rec), RECORD_SIZE))
    words = struct.unpack("<%dI" % len(FIELDS), rec)
    d = dict(zip(FIELDS, words))
    d["etm"] = [d.pop("etm0"), d.pop("etm1"), d.pop("etm2"), d.pop("etm3")]
    return {"status": 0, "status_name": "ok", "nonce": nonce, "crc": got, "record": d,
            "layout": layout_warning(d)}


def layout_warning(rec):
    """why these 96 bytes cannot be read as fm1_crash_t of this firmware, or None when they can"""
    # (FASE 3/3 2026-12-30) THE MAGIC COMES FIRST. A cold .noinit is 0xFF everywhere: its vec is the hang's own
    # 0xFFFFFFFF, its nested has every bit (FULL included) and the tool used to name "FLASH WINDOW (XIP off)"
    # from those bytes. The firmware's readers ask the magic before any class (crash_info.h, crash_boot_states_test);
    # the tool asks it here too, before FULL, so no field of a block without the magic can become an incident.
    if rec["magic"] != CR_MAGIC:
        return ("magic 0x%08X is not FM1_CRASH_MAGIC (0x%08X): not a record of this firmware -- a cold .noinit or "
                "other RAM data; no field can be read as an incident" % (rec["magic"], CR_MAGIC))
    if rec["nested"] & CR_FULL:
        return None
    # (FASE 2/3 P0 2026-12-30) A PART CAPTURE IS A REAL RECORD OF THIS BUILD, NOT ONLY A TORN ONE. The RAM block
    # writes nested, core, magic, count, vec, pc, rets, emu, dbg, sp, usp, psr, etm[0..3] (etm[1]=rete, etm[2]=retx,
    # etm[3]=STKT on every capture, etm[0]=*(usp) when usp is in the user window) and reset without any call; the XIP
    # tail writes icfg, uptime, the trace, early, stage, page, gx and stk_used and sets FULL as its last store.
    # etm[3] == STKT is the build's own mark: a PART of v3.6.19 or later also holds icfg = raw SFC_CON (0 = XIP off,
    # bit 31 = part busy). An older PART has no STKT, and then its etm words and icfg are the previous run's.
    if rec["etm"][3] != CR_STKT:
        return ("nested 0x%08X has no FULL bit and no STKT sentinel in etm[3]: not a capture of this build (v3.6.19 "
                "or later) -- a torn record or RAM from an older build; none of its words can be read as this "
                "incident's" % rec["nested"])
    if rec["nested"] & CR_INISR:
        ctx = "the exception interrupted an ISR (INISR; only v3.6.19+ writes it)"
    else:
        # (FASE 3/3 2026-12-30) STKT ALONE DOES NOT PROVE THE BUILD. v3.6.17 and v3.6.18 also wrote the sentinel
        # when usp was inside the user stack (it was inside that test; Fase 2 made it unconditional). A PART of
        # those builds has nested without INISR and its etm[1]/etm[2]/icfg are the previous run's, so with INISR=0
        # the words are task-context evidence only if the unit runs v3.6.19+ (0x15 version, or INISR=1 elsewhere).
        ctx = ("task code if the unit runs v3.6.19+; an older PART (v3.6.17/18) with usp inside the user stack also "
               "carries STKT and its etm[1]/etm[2]/icfg are the previous run's -- check the unit's 0x15 version")
    return ("nested 0x%08X has no FULL bit: the XIP tail did not run; the RAM block's words are vec, pc, rets, emu, "
            "dbg, sp, usp, psr, reset, flags, etm[1]=rete, etm[2]=retx, etm[3]=STKT, etm[0]=*(usp) if usp is in the "
            "user stack, icfg=raw SFC_CON (0 = XIP off, bit 31 = part busy); context: %s. uptime, early, stage, "
            "page, gx and stk_used are the previous run's" % (rec["nested"], ctx))


CR_HANG_AUDIO_TOGETHER = 64       # firmware/src/crash_info.h: under this many halves is the block in flight

# (FASE 3/10 2026-12-27) etm[3] CARRIED ONE BIT AND NOW CARRIES SIX.
# Bit 0 is still "the reset was found inside the audio ISR"; bits 1-3 are the DRAW milestone the frame last reached
# (hal/fm1_crash.h DRAW_FRAME_*) and bits 4-31 are zero. A decoder that tests the whole word -- as this one did --
# read a milestone of 5 as 10 and answered "inside the audio ISR" for a frame that was merely mid page, so the mask
# below is not cosmetic: it is what keeps an old answer true. A FAULT record keeps its branch trace in etm and packs
# icfg with cr_pack(), so the milestone is read off a hang record only.
CR_DRAW_STEPS = {0: "NONE", 1: "ENTRY", 2: "PAGE", 3: "RENDERER", 4: "GRAPH", 5: "FRAMEBUF",
                 6: "WIRE", 7: "DONE"}

def hang_draw(rec):
    """(milestone name, wire count, detail) for a hang record; None for a fault."""
    if rec["vec"] != 0xFFFFFFFF:
        return None
    step = (rec["etm"][3] >> 1) & 7
    return (CR_DRAW_STEPS[step],
            "DRAW stopped at %s (milestone %d): the numbers below it in the frame finished"
            % (CR_DRAW_STEPS[step], step))

def explain(rec):
    """(name, detail) for WHO stopped, from the words the record already carries.

    One order, one answer, and each test is a fact another writer put there: the vector says a fault, the marks say
    which window was open, the stage says the loop's own clock stopped, and the two half counts (etm[1] = the loop's
    last heartbeat, etm[2] = the audio's halves at the reset) say whether the sound outlived the loop. No number here
    is guessed: a class whose evidence is absent reads as NOT DETERMINED, never as the nearest name.
    """
    if rec["vec"] != 0xFFFFFFFF:
        if not (rec["nested"] & CR_FULL):
            if rec["etm"][3] != CR_STKT:
                return ("FAULT (CPU exception)",
                        "vec 0x%08X: a vector was taken, not a hang; PART capture without STKT: older build or torn "
                        "record, etm and icfg are the previous run's" % rec["vec"])
            return ("FAULT (CPU exception)",
                    "vec 0x%08X: a vector was taken, not a hang; PART capture (tail did not run): %s; rete/retx in "
                    "etm[1]/etm[2], icfg is the raw SFC_CON it read"
                    % (rec["vec"], "exception interrupted an ISR" if rec["nested"] & CR_INISR else
                       "task code (v3.6.19+: INISR=0; an older PART with usp in the user window also has STKT, its "
                       "etm/icfg are the previous run's -- verify the build)"))
        return ("FAULT (CPU exception)", "vec 0x%08X: a vector was taken, so this is not a hang" % rec["vec"])
    if rec["nested"] & 0x10:
        return ("FLASH WINDOW (XIP off)",
                "the run ended inside a flash call: with XIP off no instruction of the image can be fetched")
    if rec["nested"] & 0x20:
        return ("INTERRUPTS MASKED", "the run ended inside the flash driver's mask pair, with XIP back on")
    if rec["stage"] == 10:
        return ("MILLISECOND CLOCK STALL",
                "stage 10: the loop's wait hit its spin ceiling and fm1_ms did not move")
    if rec["etm"][3] & 1:
        return ("HANG INSIDE THE AUDIO ISR", "etm[3] bit 0 = 1: the reset was found inside the audio interrupt")
    loop_ms, loop_halves, halves = rec["etm"][0], rec["etm"][1], rec["etm"][2]
    if loop_ms == 0:
        return ("NOT DETERMINED", "etm[0] = 0: no loop heartbeat was written, so there is no LOOP to compare")
    after = (halves - loop_halves) & 0xFFFFFFFF
    if after >= CR_HANG_AUDIO_TOGETHER:
        return ("LOOP ONLY (audio went on)",
                "AUD+%d halves after the loop's last one: the sound outlived the loop, so the hang is in the loop"
                % after)
    return ("LOOP AND AUDIO TOGETHER",
            "AUD+%d halves (< %d) after the loop's last one: the sound stopped with the loop, which is a chip-wide "
            "stop, not a slow block" % (after, CR_HANG_AUDIO_TOGETHER))


CR_HANG_CLOCK_ALIVE = 1000  # (FASE 2/4) TIMER5 ticks (100 ms) past which the tick outlived the loop


def stop_class(rec):
    """(name, detail) from the FASE 4/7 words: TIMER5 ticks after the loop, core 1's own beat, previous vec.

    A v3.5.104-and-later hang writes `emu` = the TIMER5 ticks that ran after the loop's last iteration and `dbg` =
    core 1's own counter; a build before that wrote neither, so both read 0 and the answer is "not determined"
    rather than the class a zero would name. The rules are firmware/src/crash_info.h's cr_stop_class(), spelled
    again here because the tool decodes records of units that do not run this tree.
    """
    if rec["vec"] != 0xFFFFFFFF:
        return ("", "")
    t5_after, c1 = rec.get("emu", 0), rec.get("dbg", 0)
    after = (rec["etm"][2] - rec["etm"][1]) & 0xFFFFFFFF
    if t5_after == 0 and c1 == 0:
        return ("STOP CLASS: NOT DETERMINED", "emu and dbg are 0: a record from before the phase-4 instrumentation")
    # (FASE 2/4 2026-12-27) A FEW TICKS ARE NOT A CLOCK THAT OUTLIVED THE LOOP. The unit's capture of v3.6.0 carries
    # emu = 14 (1.4 ms) and this rule used to answer LOOP SPIN for it, which claims the 10 kHz tick kept running inside
    # the loop for the 8 s the watchdog gives it. Past 100 ms of ticks it did outlive the loop; under that, the clock
    # stopped with the loop and core 1's beat is the only witness left. Same number as crash_info.h.
    if t5_after >= CR_HANG_CLOCK_ALIVE:
        name = "AUDIO DEAD, TICK AND LOOP ALIVE" if after >= CR_HANG_AUDIO_TOGETHER else "LOOP SPIN (tick alive)"
    else:
        name = "CORE 1 ONLY (core 0 gone)" if c1 else "CPU GONE (tick died with the loop, no core 1)"
    detail = "%d TIMER5 ticks after the loop's last iteration; core 1 beat %d" % (t5_after, c1)
    if rec.get("early") == 1:
        name += " / AFTER A CPU EXCEPTION"
        detail += "; the record this one replaced was a vec 1 fault (its psr holds that pc)"
    return ("STOP CLASS: " + name, detail)


def read_crash(link, timeout=1.0):
    """one 0x14 exchange -> dict (status, nonce, crc, record or None)"""
    nonce = secrets.randbits(32)
    body = struct.pack("<BI", PROTO, nonce)
    body += struct.pack("<H", fm1_probe.crc16(body))
    link.drain()
    reply = fm1_probe._transact(link, CMD_CRASH, body, CMD_CRASH, timeout)
    out = decode(reply)
    out["nonce_sent"] = "%08x" % nonce
    if out["nonce"] != nonce:
        raise fm1_probe.ProbeError("replay", "nonce %08x, sent %08x" % (out["nonce"], nonce))
    return out


def papers(source, port=None):
    """every fact a reader needs to know this JSON is not a guess"""
    return {"tool": TOOL, "protocol": PROTO, "record_size": RECORD_SIZE, "fields": list(FIELDS),
            "read_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
            "source": source, "port": port, "host": platform.platform(), "python": platform.python_version()}


def as_json(r, meta, identity=None):
    """the record the way it must be kept: hex and decimal, field by field"""
    out = dict(meta)
    out.update({"cmd": "0x14", "nonce": "%08x" % r["nonce"], "crc": "%04x" % r["crc"],
                "status": r["status"], "status_name": r["status_name"]})
    if identity is not None:
        out["identity"] = identity
    if r["record"] is None:
        out["record"] = None
        return out
    rec = r["record"]
    out["reset_name"] = reset_name(rec["reset"])
    if r.get("layout"):
        out["layout_warning"] = r["layout"]
    if not r.get("layout"):
        who = explain(rec)
        out["who"] = {"class": who[0], "reason": who[1]}
        sc = stop_class(rec)                      # (FASE 4/7) the phase-4 words, when the build wrote them
        if sc[0]:
            out["stop_class"] = {"class": sc[0], "reason": sc[1]}
    out["record"] = {k: ({"hex": "0x%08X" % v, "dec": v} if isinstance(v, int) else
                         [{"hex": "0x%08X" % x, "dec": x} for x in v]) for k, v in rec.items()}
    return out


def print_record(r, out):
    rec = r["record"]
    print("0x14 ok, nonce %s, crc %04x, record %d B, reset %s" %
          (out["nonce"], r["crc"], RECORD_SIZE, out["reset_name"]))
    for k in ("magic", "count", "vec", "pc", "rets", "emu", "dbg", "sp", "usp", "psr", "icfg", "uptime_ms",
              "early", "core", "nested", "stk_used", "stage", "page", "reset", "gx"):
        print("  %-10s 0x%08X %10d%s" % (k, rec[k], rec[k], "  " + out["reset_name"] if k == "reset" else ""))
    print("  etm        " + " ".join("0x%08X" % x for x in rec["etm"]))
    if not out.get("layout_warning"):
        who = explain(rec)
        print("  WHO STOPPED: %s" % who[0])
        print("               %s" % who[1])
        if out.get("stop_class"):
            print("  %s" % out["stop_class"]["class"])
            print("               %s" % out["stop_class"]["reason"])
        if hang_draw(rec):                                  # (FASE 3/10) the DRAW milestone
            print("  %s" % hang_draw(rec)[1])
    if out.get("layout_warning"):
        print("LAYOUT: " + out["layout_warning"])
        print("        the words above are the bytes the unit sent; do not read them as fields of this firmware's")
        print("        record until the unit's own version is known (0x11/0x12)")


def load_hex(path):
    """a saved reply: hex bytes, one per line or a continuous string, optional 0x and separators"""
    txt = open(path, encoding="utf-8").read()
    for sep in (",", " ", "\n", "\r", "\t", ":", "-"):
        txt = txt.replace(sep, "")
    txt = txt.replace("0x", "").replace("0X", "")
    if len(txt) % 2:
        raise SystemExit("--hex: odd number of hex digits in %s" % path)
    return bytes.fromhex(txt)


def identity_of(link, timeout):
    """the unit's own 0x12 answer, best effort: a record read is useful without it"""
    try:
        nonce = secrets.randbits(32)
        return fm1_probe.identify(link, nonce, timeout)
    except Exception as e:                                    # noqa: BLE001 - a missing identity is not a failed read
        return {"error": str(e)}


def version_of(link, timeout):
    """(FASE 2/10 2026-12-28) THE BUILD THE RECORD BELONGS TO, OR WHY IT IS UNKNOWN.

    Every address a capture carries -- pc, rets, etm[], usp -- resolves only against the ELF of the build that
    produced it, and the two captures of 2026-12-26/27 left that question open: the record has no build field (the
    96 bytes are full and .noinit has 44 B free) and the identity query failed that night. 0x15 answers the
    version string and the record width this build sends; it is read here, on the same link, right after 0x14, and
    kept with the record. When it does not answer, the JSON says so instead of naming a build from the host's tree,
    which would be a claim about a unit nobody read.
    """
    try:
        v = fm1_probe.version(link, secrets.randbits(32), timeout)
        v["record_size_matches"] = v.get("record_size") == RECORD_SIZE
        return {"ok": v}
    except Exception as e:                                    # noqa: BLE001 - a missing version is not a failed read
        return {"error": str(e)}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--save", default="fm1_crash.json", help="JSON file to write (default fm1_crash.json)")
    ap.add_argument("--port", default="Felucca", help="substring of the MIDI port name")
    ap.add_argument("--timeout", type=float, default=1.5)
    ap.add_argument("--hex", metavar="FILE",
                    help="decode a saved 0x14 reply from a file (hex bytes) instead of reading the unit")
    a = ap.parse_args()
    if a.hex:
        try:
            r = decode(load_hex(a.hex))
        except fm1_probe.ProbeError as e:
            raise SystemExit("0x14: %s: %s" % (e.code, e))
        out = as_json(r, papers("file:" + os.path.basename(a.hex)))
        json.dump(out, open(a.save, "w"), indent=2)
        if r["record"] is not None:
            print_record(r, out)
        else:
            print("0x14: %s" % r["status_name"])
        print("saved", a.save)
        return 0 if r["record"] is not None else 1
    import fm1_midi
    try:
        link = fm1_midi.Link(a.port)
    except SystemExit as e:
        raise SystemExit("MIDI: %s" % e)
    try:
        r = read_crash(link, a.timeout)
    except fm1_probe.ProbeError as e:
        raise SystemExit("0x14: %s: %s (a firmware before v3.5.73 has no 0x14; nothing was read)" % (e.code, e))
    ident = identity_of(link, a.timeout)
    out = as_json(r, papers("unit", a.port), ident)
    out["version"] = version_of(link, a.timeout)
    json.dump(out, open(a.save, "w"), indent=2)
    if r["record"] is None:
        print("0x14: %s (the unit has no record in .noinit)" % r["status_name"])
        print("saved", a.save)
        return 1
    print_record(r, out)
    print("saved", a.save)
    return 0


if __name__ == "__main__":
    sys.exit(main())
