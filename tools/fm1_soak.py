#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""A soak that only reads: poll 0x14 and log every incident the unit writes.

Why: the P0 watchdog of v3.5.100 arrives while the unit is idle, minutes after power-on, and a report of "it ran
for 40 minutes fine" cannot be checked after the fact -- the record holds one incident, the last one. This tool
polls the crash record of the running unit at a fixed period (the read never writes anything: `fm1_crash.py`'s
0x14 is a copy of a struct and an answer), keeps every distinct `count`, and writes one row per poll. A count that
moves is a reset that happened between two polls, with the words that say how.

It cannot press a button or cut the power. The scenarios that need hands (preset changes, MIDI, recording, a power
cycle) are marked by the operator with `--scenario`, and the log keeps that label with every row, so the matrix of
docs/FASE3_P0_MATRIZ_2026-12-27.md is read from the same file and not from memory.

    python3 tools/fm1_soak.py --scenario A --minutes 60 --period 60 --out soakA.jsonl
    python3 tools/fm1_soak.py --summary soakA.jsonl

Each line is JSON: when, scenario, answered, count, reset, vec, stage, nested, loop_ms, halves at the loop, halves
at the reset, marks. A poll that gets no answer is logged too: it is evidence, not a gap.
"""
import argparse
import json
import os
import subprocess
import sys
import time
from datetime import datetime, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
CRASH = os.path.join(HERE, "fm1_crash.py")
TMP = os.path.join(os.environ.get("TEMP", "/tmp"), "fm1_soak_last.json")


def one_poll(port, timeout):
    cmd = [sys.executable, CRASH, "--save", TMP]
    if port:
        cmd += ["--port", port]
    if timeout:
        cmd += ["--timeout", str(timeout)]
    t0 = time.time()
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=max(20, int(timeout or 5) * 5))
    except subprocess.TimeoutExpired:
        return {"answered": False, "why": "the reader itself timed out", "ms": 0}
    ms = int((time.time() - t0) * 1000)
    if r.returncode != 0 or not os.path.exists(TMP):
        return {"answered": False, "why": (r.stderr or r.stdout or "").strip().splitlines()[-1:] or ["no answer"],
                "ms": ms}
    try:
        j = json.load(open(TMP))
    except (OSError, ValueError):
        return {"answered": False, "why": "the JSON is not readable", "ms": ms}
    os.remove(TMP)
    rec = j.get("record", j)

    def v(k):
        x = rec.get(k)
        if isinstance(x, dict):
            return x["dec"]
        return x if isinstance(x, int) else 0
    etm = [e["dec"] if isinstance(e, dict) else int(e) for e in rec.get("etm", [])] + [0, 0, 0, 0]
    nested = v("nested")
    return {
        "answered": True, "ms": ms, "count": v("count"), "reset": v("reset"), "vec": v("vec"),
        "stage": v("stage"), "page": v("page"), "nested": nested,
        "loop_ms": etm[0], "loop_halves": etm[1], "halves_at_reset": etm[2], "in_audio": etm[3],
        "marks": [n for b, n in ((0x10, "XIP"), (0x20, "IRQ"), (0x40, "STALL")) if nested & b],
        "full": bool(nested & 2),
    }


def row(scenario, p):
    out = {"when": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"), "scenario": scenario}
    out.update(p)
    return out


def summary(path):
    rows = [json.loads(l) for l in open(path) if l.strip()]
    if not rows:
        print("no rows")
        return 1
    seen, incidents = None, []
    for r in rows:
        if not r.get("answered"):
            continue
        if seen is None:
            seen = r["count"]
        elif r["count"] != seen:
            incidents.append(r)
            seen = r["count"]
    span = (datetime.strptime(rows[-1]["when"], "%Y-%m-%dT%H:%M:%SZ") -
            datetime.strptime(rows[0]["when"], "%Y-%m-%dT%H:%M:%SZ")).total_seconds() / 60.0
    noans = sum(1 for r in rows if not r.get("answered"))
    print("%s: %d polls, %.0f min, %d without answer, %d new incident(s) (count %s -> %s)" % (
        path, len(rows), span, noans,
        len(incidents), rows[0].get("count"), rows[-1].get("count")))
    for i in incidents:
        print("  %s count %d reset %d vec 0x%08X stage %d loop %d ms AUD+%d %s%s" % (
            i["when"], i["count"], i["reset"], i["vec"], i["stage"], i["loop_ms"],
            (i["halves_at_reset"] - i["loop_halves"]) & 0xFFFFFFFF,
            "TOGETHER" if not i["marks"] else "marks " + ",".join(i["marks"]),
            "" if i["full"] else " PARTIAL"))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--scenario", default="A", help="label of the matrix row (A..M)")
    ap.add_argument("--minutes", type=float, default=60)
    ap.add_argument("--period", type=float, default=60, help="seconds between polls")
    ap.add_argument("--port", default="")
    ap.add_argument("--timeout", type=float, default=5)
    ap.add_argument("--out", default="soak.jsonl")
    ap.add_argument("--summary", help="read a log and print its incidents instead of polling")
    a = ap.parse_args()
    if a.summary:
        return summary(a.summary)
    end = time.time() + a.minutes * 60.0
    with open(a.out, "a") as f:
        while time.time() < end:
            r = row(a.scenario, one_poll(a.port, a.timeout))
            f.write(json.dumps(r) + "\n")
            f.flush()
            print("%s %s count=%s answered=%s" % (r["when"], r["scenario"], r.get("count"), r.get("answered")))
            time.sleep(max(1.0, a.period))
    return summary(a.out)


if __name__ == "__main__":
    sys.exit(main())
