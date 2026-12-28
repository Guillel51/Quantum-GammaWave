#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 8/10 2026-12-28) THE SOAK'S COUNTING, ON THE HOST, WITHOUT A UNIT.

tools/fm1_soak.py turns a log of polls into a number of incidents. A wrong number there loses a watchdog, and the
whole point of the tool is that none is lost. Each case below is a sequence a real session produces, and the ones
that mattered are the first three: a count that jumps by 36 is 36 incidents and not one, a uint32 that wraps is
still a delta, and a poll that does not answer must not move the baseline.
"""
import importlib.util
import json
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
spec = importlib.util.spec_from_file_location("fm1_soak", os.path.join(ROOT, "tools", "fm1_soak.py"))
soak = importlib.util.module_from_spec(spec)
spec.loader.exec_module(soak)

fails = 0


def check(what, got, want):
    global fails
    ok = got == want
    print("  %-58s %s" % (what, "ok" if ok else "FAIL (got %r, want %r)" % (got, want)))
    fails += not ok


def rows(*pairs):
    out = []
    for i, p in enumerate(pairs):
        r = {"run": "R", "poll": i + 1, "scenario": "A", "when": "2026-12-28T10:%02d:00Z" % i}
        if p is None:
            r.update({"answered": False, "error": "NO_ANSWER"})
        else:
            r.update({"answered": True, "count": p})
        out.append(r)
    return out


def main():
    # A. 54 -> 90 is 36 incidents, not one
    rep = soak.count_incidents(rows(54, 90))
    check("54 -> 90 is 36 incidents", rep["incidents_min"], 36)
    check("50 -> 50 -> 50 is none", soak.count_incidents(rows(50, 50, 50))["incidents_min"], 0)
    check("several jumps add up", soak.count_incidents(rows(1, 3, 8, 9))["incidents_min"], 8)

    # B. the count is a uint32
    rep = soak.count_incidents(rows(0xFFFFFFFE, 3))
    check("0xFFFFFFFE -> 3 wraps to 5", rep["incidents_min"], 5)
    check("and it is not ambiguous", rep["ambiguous"], 0)
    rep = soak.count_incidents(rows(90, 54))
    check("a count that goes backwards is ambiguous", rep["ambiguous"], 1)
    check(".. and adds no incident it cannot prove", rep["incidents_min"], 0)

    # C. a failed poll does not move the baseline, and the window is named
    rep = soak.count_incidents(rows(10, None, None, 12))
    check("10, gap, gap, 12 is 2 incidents", rep["incidents_min"], 2)
    check("the gap is counted", rep["failed"], 2)
    check("the incident window starts at the last answer", rep["list"][0]["window_from"], "2026-12-28T10:00:00Z")
    check(".. and ends at the answer that saw it", rep["list"][0]["window_to"], "2026-12-28T10:03:00Z")
    check(".. so its time is not exact", rep["list"][0]["exact_time"], False)

    # a first poll that fails is not the baseline
    rep = soak.count_incidents(rows(None, 7, 9))
    check("no baseline from a failed first poll", rep["incidents_min"], 2)

    # D/E/F: every row carries the run, the time, the poll and the scenario
    check("row has run, poll, scenario and when",
          sorted(k for k in soak.row("R", 3, "K", {"answered": True}).keys() if k in ("run", "poll", "scenario", "when")),
          ["poll", "run", "scenario", "when"])

    # G. the failures are told apart
    for text, want in (("no answer from the unit", "NO_ANSWER"),
                       ("serial port busy", "PORT_BUSY"),
                       ("Access is denied", "PORT_BUSY"),
                       ("crc mismatch in the record", "CRC_ERROR"),
                       ("the answer has no record", "INVALID_RECORD"),
                       ("the JSON is not readable", "INVALID_RECORD"),
                       ("the reader itself timed out", "NO_ANSWER"),
                       ("device unplugged", "COMM_ERROR"),
                       ("", "NO_ANSWER")):
        check("classify(%r)" % text, soak.classify(text), want)

    # the report the summary prints is the same number
    with tempfile.NamedTemporaryFile("w", suffix=".jsonl", delete=False, newline="\n") as f:
        for r in rows(54, None, 90):
            f.write(json.dumps(r) + "\n")
        path = f.name
    try:
        rep = soak.count_incidents([json.loads(l) for l in open(path) if l.strip()])
        check("the log 54, no answer, 90 reports 36", rep["incidents_min"], 36)
    finally:
        os.remove(path)

    # H. the poll only reads: no destructive verb anywhere in the tool
    src = open(os.path.join(ROOT, "tools", "fm1_soak.py"), encoding="utf-8").read().lower()
    for verb in ("--erase", "--write", "--restore", "--flash"):
        check("the tool has no %s" % verb, verb not in src, True)

    print("soak count: %d FAILED" % fails if fails else "soak count: passed")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
