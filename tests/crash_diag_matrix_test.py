#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 3/3 2026-12-30) THE DIAGNOSTIC DECODERS AGAINST THE CASES THAT DECIDE THEM.

Host only, no unit: synthetic 96-byte records built here, plus the real records the tree already keeps
(artifacts/forensics/v3.5.100-watchdog/fm1_crash_after_watchdog.json and tests/data/fm1_crash_unit_2026-12-*.json).
Each case runs through tools/fm1_crash.py (decode, layout_warning, explain, stop_class, --hex) and tools/fm1_tr.py
(record -> symbolization against the v3.6.17 ELF kept in artifacts/forensics/v3.6.17):

  1  PC out of range           pc outside every window, dbg = PC limit
  2  CPU exception vector      vec 1 vs IRQ 11: a fault either way, never a hang
  3  RETS invalid              rets outside every symbol: reported, never named
  4  partial capture           PART with STKT: warned, rete/retx/icfg read as the RAM block wrote them
  5  complete capture          FULL: no warning; etm is the trace
  6  second fault              nested NESTED: kept out, FULL stays, the reader says 2ND
  7  fault inside an ISR       INISR=1: only v3.6.19+ writes it, so the context is proved
  8  fault outside an ISR      INISR=0 + STKT: task code of v3.6.19+, BUT an older PART with usp in the user
                               stack also wrote STKT (v3.6.17/18) -- the old capture is shown as ambiguous
  9  stack out of range        nested USP + emu stack bit: preserved, not turned into a topic
 10  invalid TR data           non-addresses and the sentinel are not symbolized as trace
 11  PV high counter           the page's PV pair (decimal count > 2^31, pc) is read as the previous incident
 12  empty NOINIT              a cold 0xFF block has no magic: no class, no symbolization, no "who"
 13  previous valid record     a hang after a fault (early=1) says AFTER A CPU EXCEPTION
"""
import json
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))

import fm1_crash                                        # noqa: E402
import fm1_probe                                        # noqa: E402

TR = os.path.join(ROOT, "tools", "fm1_tr.py")
ELF17 = os.path.join(ROOT, "artifacts", "forensics", "v3.6.17", "felucca.elf")
MAP17 = os.path.join(ROOT, "artifacts", "forensics", "v3.6.17", "felucca.map")
FAIL = []


def check(name, ok, why=""):
    if not ok:
        FAIL.append("%s: %s" % (name, why))
    print("%-66s %s" % (name, "ok" if ok else "FAIL"))


def frame(words):
    """a 0x14 reply body around 24 words: version, status ok, nonce, record, crc16"""
    rec = struct.pack("<24I", *words)
    nonce = 0x1234ABCD
    body = struct.pack("<BBI", fm1_crash.PROTO, 0, nonce) + rec
    return body + struct.pack("<H", fm1_probe.crc16(body)), nonce


def words_of(path):
    d = json.load(open(path, encoding="utf-8"))["record"]
    flat = {k: v["dec"] for k, v in d.items() if isinstance(v, dict)}
    for i, v in enumerate(d["etm"]):
        flat["etm%d" % i] = v["dec"]
    return [flat[k] for k in fm1_crash.FIELDS]


BASE = dict(magic=fm1_crash.CR_MAGIC, count=3, vec=1, pc=0x02071310, rets=0x0201407A, emu=0, dbg=0x1000,
            sp=0x01C7BF7C, psr=0x40000, icfg=0xE24F009B, uptime_ms=1000, usp=0x01C799DC,
            etm0=0x02071310, etm1=0x0201407A, etm2=0x02071600, etm3=0x02071620,
            early=0, core=0, nested=fm1_crash.CR_FULL | fm1_crash.CR_INISR, stk_used=99, stage=32, page=0,
            reset=1, gx=0x43322)


def mk(**kw):
    d = dict(BASE)
    d.update(kw)
    return [d[k] for k in fm1_crash.FIELDS]


def dec(**kw):
    return fm1_crash.decode(frame(mk(**kw))[0])


def save_rec(path, **kw):
    """a record JSON in the shape fm1_tr.py reads (as tools/fm1_crash.py --save writes it)"""
    ws = mk(**kw)
    rec = {}
    for k, v in zip(fm1_crash.FIELDS, ws):
        if k.startswith("etm"):
            continue
        rec[k] = {"dec": v}
    rec["etm"] = [{"dec": ws[fm1_crash.FIELDS.index("etm%d" % i)]} for i in range(4)]
    json.dump({"record": rec}, open(path, "w"))
    return path


def tr_run(*args):
    r = subprocess.run([sys.executable, TR, "--elf", ELF17, "--map", MAP17] + list(args),
                       capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def main():
    td = tempfile.mkdtemp(prefix="qg_diag_")

    # ---- real saved records ----------------------------------------------------------------
    wd = os.path.join(ROOT, "artifacts", "forensics", "v3.5.100-watchdog", "fm1_crash_after_watchdog.json")
    rec = json.load(open(wd, encoding="utf-8"))["record"]
    flat = {k: v["dec"] for k, v in rec.items() if isinstance(v, dict)}
    flat["etm"] = [v["dec"] for v in rec["etm"]]
    check("real v3.5.100 watchdog save: no layout warning (valid magic + FULL)",
          fm1_crash.layout_warning(flat) is None, str(fm1_crash.layout_warning(flat)))
    check("real v3.5.100 watchdog save: explained as LOOP AND AUDIO TOGETHER",
          fm1_crash.explain(flat)[0] == "LOOP AND AUDIO TOGETHER", fm1_crash.explain(flat)[0])
    rc, out = tr_run("--record", wd)
    check("fm1_tr real watchdog save: HANG, no symbolization, AUD+1",
          rc == 0 and "HANG RECORD" in out and "No symbolization" in out and "AUD+1" in out, out[:300])
    check("fm1_tr real watchdog save: never prints a symbol row for TR", "outside every symbol" not in out)

    torn = os.path.join(HERE, "data", "fm1_crash_unit_2026-12-26.json")
    rc, out = tr_run("--record", torn)
    check("fm1_tr real torn 0x14 reply: PARTIAL, PART without STKT, NOT symbolized",
          rc == 0 and "PARTIAL" in out and "WITHOUT STKT" in out and "NOT symbolized" in out, out[:300])
    comp = os.path.join(HERE, "data", "fm1_crash_unit_2026-12-26_complete.json")
    rc, out = tr_run("--record", comp)
    check("fm1_tr real complete hang: complete, HANG, no trace table",
          rc == 0 and "complete" in out and "HANG RECORD" in out, out[:200])
    r27 = os.path.join(HERE, "data", "fm1_crash_unit_2026-12-27.json")
    d27 = fm1_crash.decode(frame(words_of(r27))[0])
    check("real 2026-12-27 fault: FULL, no warning, FAULT, stack-limit bit kept",
          d27.get("layout") is None and fm1_crash.explain(d27["record"])[0] == "FAULT (CPU exception)"
          and d27["record"]["emu"] & 8)
    rc, out = tr_run("--record", r27)
    check("fm1_tr real 2026-12-27 fault: a fault, its words symbolized against an ELF, not a hang",
          rc == 0 and "-> fault" in out and "complete (FM1_CR_FULL set)" in out and "HANG RECORD" not in out, out[:200])

    # ---- 1. PC out of range ----------------------------------------------------------------
    d = dec(pc=0xDEADBEEF, nested=fm1_crash.CR_FULL)
    check("1 PC out of range: decoded and kept as the record's pc, FAULT, no invented class",
          d.get("layout") is None and d["record"]["pc"] == 0xDEADBEEF
          and fm1_crash.explain(d["record"])[0] == "FAULT (CPU exception)")
    rc, out = tr_run("--words", "0xDEADBEEF,0xFFFFFFFF")
    check("1 PC out of range word: fm1_tr says outside every symbol, twice, never names it",
          rc == 0 and out.count("outside every symbol") == 2, out[:300])

    # ---- 2. CPU exception vector -----------------------------------------------------------
    check("2 vec 1 is a CPU exception fault",
          fm1_crash.explain(dec(vec=1)["record"])[0] == "FAULT (CPU exception)")
    check("2 vec 11 (ALNK0 IRQ) is still a fault, never a hang",
          fm1_crash.explain(dec(vec=11)["record"])[0] == "FAULT (CPU exception)")
    p = save_rec(os.path.join(td, "v11.json"), vec=11)
    rc, out = tr_run("--record", p, "--words", "02071310")
    check("2 fm1_tr prints vec 11 as a fault, not HANG", rc == 0 and "-> fault" in out and "HANG RECORD" not in out)

    # ---- 3. RETS invalid -------------------------------------------------------------------
    d = dec(rets=0xDEADBEEF)
    check("3 invalid RETS: kept raw, no class invented from it",
          d["record"]["rets"] == 0xDEADBEEF and fm1_crash.explain(d["record"])[0] == "FAULT (CPU exception)")

    # ---- 4. partial capture (v3.6.19 PART) -------------------------------------------------
    part = dec(nested=0x80, pc=0x02871310, rets=0x0201407A, icfg=0x80000000,
               etm0=0x020591C0, etm1=0x0201407A, etm2=0x02071310, etm3=0x53544B54)
    w = part.get("layout") or ""
    check("4 PART with STKT: warned, names STKT and the ISR context (INISR=1 proves v3.6.19+)",
          "STKT" in w and "interrupted an ISR" in w and "only v3.6.19+" in w, w)
    check("4 PART explain: FAULT, interrupted an ISR, raw rete/retx/SFC named",
          fm1_crash.explain(part["record"])[0] == "FAULT (CPU exception)"
          and "interrupted an ISR" in fm1_crash.explain(part["record"])[1])
    pp = save_rec(os.path.join(td, "part.json"), nested=0x80, pc=0x02871310, rets=0x0201407A, icfg=0x80000000,
                  etm0=0x020591C0, etm1=0x0201407A, etm2=0x02871310, etm3=0x53544B54)
    rc, out = tr_run("--record", pp)
    check("4 fm1_tr PART with STKT: no trace, etm[1]/etm[2] resolved as rete/retx against the ELF",
          rc == 0 and "NO branch trace" in out and "fm1_alnk0_irq" in out and "+0x18" in out
          and "graph_slicer" in out and "+0x128" in out and "PC flag bit 23 cleared" in out, out[:600])
    check("4 fm1_tr PART with STKT: the stack word and the sentinel are not symbolized",
          "outside every symbol" not in out, out[:400])

    # ---- 5. complete capture ---------------------------------------------------------------
    d = dec()
    check("5 FULL capture: no warning, FAULT, etm is the trace",
          d.get("layout") is None and fm1_crash.explain(d["record"])[0] == "FAULT (CPU exception)")
    fp = save_rec(os.path.join(td, "full.json"), etm0=0x02071310, etm1=0x0201407A, etm2=0x02071600, etm3=0x02071620)
    rc, out = tr_run("--record", fp)
    check("5 fm1_tr FULL fault: the four trace words are symbolized, no PART caution",
          rc == 0 and "outside every symbol" not in out and "WITHOUT STKT" not in out and "CAUTION" not in out, out[:400])

    # ---- 6. second fault -------------------------------------------------------------------
    d = dec(nested=fm1_crash.CR_FULL | 1)
    check("6 second fault kept out: FULL stays, no warning", d.get("layout") is None
          and d["record"]["nested"] & 1)
    sf = save_rec(os.path.join(td, "second.json"), nested=fm1_crash.CR_FULL | 1)
    rc, out = tr_run("--record", sf)
    check("6 fm1_tr names the 2ND mark and reads the record as fault", rc == 0 and "2ND" in out and "-> fault" in out)

    # ---- 7. fault inside an ISR ------------------------------------------------------------
    check("7 INISR=1 in FULL is preserved and read as an ISR fault",
          fm1_crash.layout_warning(dec(nested=fm1_crash.CR_FULL | 0x80)["record"]) is None)

    # ---- 8. fault outside an ISR (and the old-build ambiguity) -----------------------------
    d = dec(nested=0, etm0=0, etm1=0x0201407A, etm2=0x02071310, etm3=0x53544B54)
    w = d.get("layout") or ""
    why = fm1_crash.explain(d["record"])[1]
    check("8 PART INISR=0 with STKT: 'task code' only for v3.6.19+, names the older-PART ambiguity",
          "task code" in why and "older PART" in why and "task code if the unit runs v3.6.19+" in w, why)
    old = dec(nested=0, pc=0x02871310, rets=0x0201407A, icfg=0xE24F009B,
              etm0=0, etm1=0xE92B6792, etm2=0x8118E040, etm3=0x53544B54)   # the v3.6.17 PART: STKT, stale etm
    op = save_rec(os.path.join(td, "old.json"), nested=0, pc=0x02871310, rets=0x0201407A, icfg=0xE24F009B,
                  etm0=0, etm1=0xE92B6792, etm2=0x8118E040, etm3=0x53544B54)
    rc, out = tr_run("--record", op)
    check("8 old v3.6.17-style PART with STKT: fm1_tr cautions that STKT alone does not prove the build",
          rc == 0 and "CAUTION: INISR=0" in out and "older PART" in out and "0x15" in out, out[:400])
    check("8 old PART stale words: not named as symbols, record PART, no ISR claim", old.get("layout") is not None
          and "outside every symbol" in out and not old["record"]["nested"] & 0x80)

    # ---- 9. stack out of range -------------------------------------------------------------
    d = dec(usp=0x00000100, nested=fm1_crash.CR_FULL | 0x08 | 0x04, emu=0x08)
    check("9 stack out of range: usp and flags preserved raw, still a fault, no layout warning",
          d.get("layout") is None and d["record"]["usp"] == 0x100 and d["record"]["nested"] & 0x08
          and fm1_crash.explain(d["record"])[0] == "FAULT (CPU exception)")

    # ---- 10. invalid TR data ---------------------------------------------------------------
    ip = save_rec(os.path.join(td, "badtr.json"), etm0=0xFFFFFFFF, etm1=0xDEADBEEF, etm2=0x53544B54, etm3=0)
    rc, out = tr_run("--record", ip)
    check("10 invalid TR words in a FULL fault: 0xFFFFFFFF/0xDEADBEEF/sentinel never resolved to a name",
          rc == 0 and out.count("outside every symbol") == 3 and "fm1_alnk0_irq" not in out
          and "graph_slicer" not in out, out[:500])

    # ---- 11. PV with a high counter --------------------------------------------------------
    rc, out = tr_run("--record", wd, "--pv", "3013023384 C5131BBC")
    check("11 PV high counter: decimal count and pc read as the previous incident",
          rc == 0 and "count 3013023384" in out and "0xC5131BBC" in out and "not this incident's pc" in out, out[-400:])
    rc, out = tr_run("--record", wd, "--pv", "not-a-pair")
    check("11 PV that does not parse: says so, invents nothing", rc == 0 and "does not parse" in out)

    # ---- 12. empty NOINIT ------------------------------------------------------------------
    cold = [0xFFFFFFFF] * 24
    d = fm1_crash.decode(frame(cold)[0])
    w = d.get("layout") or ""
    out_json = fm1_crash.as_json(d, fm1_crash.papers("test"))
    check("12 cold 0xFF NOINIT: magic is checked first; no class, no who, no stop class",
          "magic" in w and "FM1_CRASH_MAGIC" in w and "who" not in out_json and "stop_class" not in out_json, w)
    cp = os.path.join(td, "cold.json")
    json.dump({"record": {"magic": {"dec": 0xFFFFFFFF}, "vec": {"dec": 0xFFFFFFFF},
                            "nested": {"dec": 0xFFFFFFFF}, "etm": [{"dec": 0xFFFFFFFF}] * 4}}, open(cp, "w"))
    rc, out = tr_run("--record", cp)
    check("12 fm1_tr cold 0xFF: no class, no symbolization", rc == 0 and "not FM1_CRASH_MAGIC" in out
          and "HANG RECORD" not in out and "outside every symbol" not in out, out[:300])
    hx = os.path.join(td, "frame.hex")
    open(hx, "w").write("\n".join("%02x" % b for b in frame(cold)[0]) + "\n")
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "fm1_crash.py"), "--hex", hx,
                        "--save", os.path.join(td, "cold_saved.json")], capture_output=True, text=True)
    check("12 fm1_crash --hex cold frame: prints LAYOUT, never WHO STOPPED",
          r.returncode == 0 and "LAYOUT:" in r.stdout and "WHO STOPPED" not in r.stdout, r.stdout[:300])
    hx2 = os.path.join(td, "full.hex")
    open(hx2, "w").write("\n".join("%02x" % b for b in frame(mk())[0]) + "\n")
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "fm1_crash.py"), "--hex", hx2,
                        "--save", os.path.join(td, "full_saved.json")], capture_output=True, text=True)
    check("12 fm1_crash --hex valid frame: WHO STOPPED FAULT, no LAYOUT",
          r.returncode == 0 and "WHO STOPPED: FAULT (CPU exception)" in r.stdout and "LAYOUT:" not in r.stdout,
          r.stdout[:300])

    # ---- 13. previous valid record ---------------------------------------------------------
    rec = dict(flat)
    rec.update(vec=0xFFFFFFFF, nested=fm1_crash.CR_FULL, early=1, stage=5, emu=0, dbg=12,
               etm=[1000, 100000, 100900, 0])
    check("13 hang after a fault (early=1): stop class names the previous CPU exception",
          "AFTER A CPU EXCEPTION" in fm1_crash.stop_class(rec)[0], fm1_crash.stop_class(rec)[0])

    if FAIL:
        print("\n%d FAILED" % len(FAIL))
        for f in FAIL:
            print("  " + f)
        return 1
    print("\nall passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
