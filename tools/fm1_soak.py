#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""A soak that only reads: poll 0x14 and log every incident the unit writes.

Why: the P0 watchdog arrives while the unit is idle, minutes after power-on, and "it ran for 40 minutes fine" cannot
be checked after the fact -- the record holds one incident, the last one. This tool polls the crash record of the
running unit at a fixed period (0x14 is a copy of a struct and an answer: nothing is written to the flash, the
firmware is not touched, and the unit is not reset), and writes one JSON line per poll.

(FASE 8/10 2026-12-28) WHAT THE OLD COUNTER GOT WRONG, AND WHAT THIS ONE DOES
  A. `count` 54 -> 90 was ONE incident in the summary. It is 36. Every row now carries the modular delta and the
     report adds them: `incidents_min` never undercounts.
  B. The count is a uint32 and it wraps. The delta is modular ((cur - prev) & 0xFFFFFFFF), and a delta past
     FM1_SOAK_JUMP (the most incidents a single poll period can hide and still be readable) is reported as
     AMBIGUOUS instead of as one incident or as a negative one.
  C. A failed poll does not move the baseline: it is logged, and the next good poll measures the whole gap, with
     the gap's window named (`window_from`, `window_to`) and `exact_time: false`. The incident is never claimed at
     the poll's own instant, because it did not happen there.
  D. The record is read into a per-run temporary file with a unique name, and a file older than the poll that reads
     it is refused: a leftover from a previous run can never be read as a fresh answer.
  E. Each run writes its own file, and every row carries `run` (a start stamp) so two runs appended to one file stay
     apart.
  F. Every row carries the UTC time, the scenario and the poll index.
  G. A poll that gets nothing is classified: NO_ANSWER, PORT_BUSY, COMM_ERROR, INVALID_RECORD, CRC_ERROR, and the
     first good poll after a reset of the record's magic is REBOOTING.
  H. The poll is a read. `fm1_crash.py` answers 0x14 and saves its copy; nothing here writes to the unit.

    python3 tools/fm1_soak.py --scenario A --minutes 60 --period 60 --out soakA.jsonl
    python3 tools/fm1_soak.py --summary soakA.jsonl [--json]

Each line is JSON: run, when, poll, scenario, answered, error, ms, count, delta, incidents_min, ambiguous, count_prev,
window_from, window_to, exact_time, reset, vec, stage, page, loop_ms, loop_halves, halves_at_reset, marks, full.
"""
import argparse
import json
import platform
import os
import subprocess
import sys
import tempfile
import time
from datetime import datetime, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
CRASH = os.path.join(HERE, "fm1_crash.py")
FM1_SOAK_JUMP = 1000          # more incidents than this in one period is a wrap or a lost window, not a count
MASK32 = 0xFFFFFFFF

# (FASE 13/13 2026-12-29) THE MATRIX IS THE SESSION, NOT A SINGLE ROW. `--matrix` runs these in order, each one its
# own labelled session in one log, so a soak report can say which load was up when the unit fell instead of "it ran
# for an hour". The minutes are the plan, not a wait: the operator plays the row's load by hand (the tool only reads
# 0x14) and the row's own start/end carry the time it really lasted. `--beat-minutes` is the interval the session has
# to outlast to mean anything -- the reported P0 hang arrived around 90 minutes.
MATRIX = [
    ("A", "idle", 30, "powered on, nothing played (the P0 window)"),
    ("B", "normal activity", 60, "a beat playing, knobs now and then"),
    ("C", "five tracks", 60, "all five parts sounding"),
    ("D", "twelve voices", 45, "the shared pool at its ceiling"),
    ("E", "DRUM", 45, "all eight lanes, hits and metres"),
    ("F", "FX", 45, "reverb, delay, chorus, slicer, punch-in"),
    ("G", "MIDI", 45, "notes in and out while the sequencer runs"),
    ("H", "recording", 45, "armed, recording, quantised and live"),
    ("I", "preset changes", 45, "presets and kits changed while it sounds"),
    ("J", "autosave", 45, "edits until the autosave fires, twice"),
    ("K", "UI active", 45, "pages walked, pages swept, visualizer up"),
    ("L", "long session", 180, "the whole thing left running, past the reported window"),
]


def plan(rows=None):
    """The schedule as text lines, so a session can be written down before it starts."""
    out = []
    for tag, name, mins, what in (rows if rows is not None else MATRIX):
        out.append("%s  %-16s %4d min  %s" % (tag, name, int(mins), what))
    return out


def matrix_total(rows=None):
    return sum(r[2] for r in (rows if rows is not None else MATRIX))


def firmware_identity(path):
    """The build this session runs against: the file's SHA-256 when the path is given, else the tree's version."""
    out = {"version": None, "sha256": None, "size": None, "path": path or None}
    try:
        sys.path.insert(0, HERE)
        import importlib
        m = importlib.import_module("fm1_probe")
        out["version"] = getattr(m, "FIRMWARE_VERSION", None)
    except Exception:
        pass
    if path and os.path.exists(path):
        import hashlib
        h = hashlib.sha256()
        with open(path, "rb") as g:
            for b in iter(lambda: g.read(1 << 20), b""):
                h.update(b)
        out["sha256"] = h.hexdigest()
        out["size"] = os.path.getsize(path)
    return out


def now_utc():
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


# ---------------------------------------------------------------- counting (pure, tested on the host)

def modular_delta(prev, cur):
    """(cur - prev) on a 32-bit counter. Wraps the same way the unit's uint32 does."""
    return (cur - prev) & MASK32


def count_incidents(rows):
    """What the log says happened, without inventing a time.

    Returns dict(incidents_min, ambiguous, gaps, answered, failed, span_min, first, last, list). `incidents_min` is
    the smallest number of incidents the counts allow: a delta of 36 is 36, and a delta past FM1_SOAK_JUMP adds
    nothing and sets `ambiguous` (the count went backwards or the unit was away too long to say).
    """
    out = {"incidents_min": 0, "ambiguous": 0, "gaps": 0, "answered": 0, "failed": 0,
           "span_min": 0.0, "first": None, "last": None, "list": []}
    prev = None
    prev_when = None
    for r in rows:
        if not r.get("answered"):
            out["failed"] += 1
            continue
        out["answered"] += 1
        cur = int(r.get("count") or 0)
        if prev is None:
            prev, prev_when = cur, r.get("when")
            out["first"] = cur
            out["last"] = cur
            continue
        d = modular_delta(prev, cur)
        rel = {"when": r.get("when"), "count_prev": prev, "count": cur, "delta": d,
               "window_from": prev_when, "window_to": r.get("when"),
               "exact_time": d == 0 or prev_when == r.get("when")}
        if d == 0:
            out["last"] = cur
            continue
        if d > FM1_SOAK_JUMP:
            out["ambiguous"] += 1
            rel["ambiguous"] = True
        else:
            out["incidents_min"] += d
            rel["incidents_min"] = d
        if prev_when != r.get("when") and rel["window_from"] == rel["window_to"]:
            rel["exact_time"] = False
        out["list"].append(rel)
        out["last"] = cur
        prev, prev_when = cur, r.get("when")
    if rows:
        try:
            t0 = datetime.strptime(rows[0]["when"], "%Y-%m-%dT%H:%M:%SZ")
            t1 = datetime.strptime(rows[-1]["when"], "%Y-%m-%dT%H:%M:%SZ")
            out["span_min"] = (t1 - t0).total_seconds() / 60.0
        except (KeyError, ValueError, TypeError):
            pass
    return out


def classify(text):
    """Which of the seven failures a poll hit. The order matters: the specific before the general."""
    t = (text or "").lower()
    if not t:
        return "NO_ANSWER"
    if "crc" in t:
        return "CRC_ERROR"
    if "busy" in t or "access is denied" in t or "permission" in t:
        return "PORT_BUSY"
    if "invalid" in t or "not readable" in t or "magic" in t or "no record" in t:
        return "INVALID_RECORD"      # the unit answered; the answer is not a record
    if "timed out" in t or "timeout" in t:
        return "NO_ANSWER"
    if "no answer" in t or "no record" in t:
        return "NO_ANSWER"
    return "COMM_ERROR"


# ---------------------------------------------------------------- the poll

def one_poll(port, timeout):
    """One read of 0x14, into a file of this poll's own (D). Nothing is written to the unit (H)."""
    fd, tmp = tempfile.mkstemp(prefix="fm1_soak_", suffix=".json")
    os.close(fd)
    os.remove(tmp)                                     # the reader creates it; an empty file would be a stale answer
    t0 = time.time()
    cmd = [sys.executable, CRASH, "--save", tmp]
    if port:
        cmd += ["--port", port]
    if timeout:
        cmd += ["--timeout", str(timeout)]
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=max(20, int(timeout or 5) * 5))
    except subprocess.TimeoutExpired:
        return {"answered": False, "error": "NO_ANSWER", "why": "the reader itself timed out",
                "ms": int((time.time() - t0) * 1000)}
    except OSError as e:
        return {"answered": False, "error": classify(str(e)), "why": str(e), "ms": int((time.time() - t0) * 1000)}
    ms = int((time.time() - t0) * 1000)
    if r.returncode != 0 or not os.path.exists(tmp):
        why = (r.stderr or r.stdout or "no answer").strip().splitlines()[-1:]
        try:
            os.remove(tmp)
        except OSError:
            pass
        return {"answered": False, "error": classify(why[0] if why else ""), "why": why, "ms": ms}
    try:
        if os.path.getmtime(tmp) < t0 - 1.0:           # (D) older than this poll: not this poll's answer
            raise ValueError("the saved record is older than the poll that read it")
        j = json.load(open(tmp))
    except (OSError, ValueError) as e:
        try:
            os.remove(tmp)
        except OSError:
            pass
        return {"answered": False, "error": classify(str(e)), "why": str(e), "ms": ms}
    finally:
        try:
            os.remove(tmp)
        except OSError:
            pass
    rec = j.get("record", j)

    def v(k):
        x = rec.get(k)
        if isinstance(x, dict):
            return x["dec"]
        return x if isinstance(x, int) else 0

    etm = [e["dec"] if isinstance(e, dict) else int(e) for e in rec.get("etm", [])] + [0, 0, 0, 0]
    nested = v("nested")
    if not isinstance(j.get("record", j), dict) or "count" not in rec:
        return {"answered": False, "error": "INVALID_RECORD", "why": "the answer has no record", "ms": ms}
    return {
        "answered": True, "ms": ms, "count": v("count"), "reset": v("reset"), "vec": v("vec"),
        # (P1 FASE 2/12 2026-12-29) THE TWO LIVE FIGURES THE RECORD DOES CARRY. `dbg` is core 1's own beat
        # (fm1_c1_beat, written by the second core) and `emu` is the TIMER5 ticks that ran after the loop's last
        # heartbeat: one says whether core 1 was passing, the other whether the tick outlived the loop. `mc_lost` and
        # `mc_max_ticks` are NOT in the 96 bytes of 0x14 (they are MENU > ABOUT / console figures), so they are
        # written as null with the reason, never as a 0 that would read as "core 1 never lost".
        "c1_beat": v("dbg"), "t5_after_loop": v("emu"),
        "mc_lost": (v("mc_lost") if "mc_lost" in rec else None),
        "mc_max_ticks": (v("mc_max_ticks") if "mc_max_ticks" in rec else None),
        "live_not_in_record": [k for k in ("mc_lost", "mc_max_ticks") if k not in rec],
        "stage": v("stage"), "page": v("page"), "nested": nested,
        "loop_ms": etm[0], "loop_halves": etm[1], "halves_at_reset": etm[2], "in_audio": etm[3],
        "marks": [n for b, n in ((0x10, "XIP"), (0x20, "IRQ"), (0x40, "STALL")) if nested & b],
        "full": bool(nested & 2),
        "magic_ok": "magic" not in rec or rec.get("magic") in (None, "0x43525348", 0x43525348, 1129472328),
    }


def row(run, poll, scenario, p):
    """One line, with the delta against the poll before it (or None)."""
    out = {"run": run, "when": now_utc(), "poll": poll, "scenario": scenario}
    out.update(p)
    return out


# ---------------------------------------------------------------- the report

def summary(path, as_json=False):
    rows = [json.loads(l) for l in open(path) if l.strip()]
    if not rows:
        print("no rows")
        return 1
    rep = count_incidents(rows)
    # REBOOTING: an answered poll whose count is 1 (a fresh record) right after a poll that did not answer
    reboots = 0
    for a, b in zip(rows, rows[1:]):
        if not a.get("answered") and b.get("answered") and int(b.get("count") or 0) <= 1:
            reboots += 1
    rep["rebooting_suspected"] = reboots
    errs = {}
    for r in rows:
        if not r.get("answered"):
            e = r.get("error", "NO_ANSWER")
            errs[e] = errs.get(e, 0) + 1
    rep["errors"] = errs
    rep["runs"] = len({r.get("run") for r in rows})
    ends = [r for r in rows if r.get("kind") == "run_end"]
    rep["sessions"] = [{"run": e.get("run"), "scenario": e.get("scenario"), "polls": e.get("polls"),
                        "answered": e.get("answered"), "failed": e.get("failed"),
                        "count_first": e.get("count_first"), "count_last": e.get("count_last"),
                        "delta": e.get("delta"), "clean": e.get("clean"),
                        "firmware": (e.get("firmware") or {}).get("sha256")} for e in ends]
    rep["count_first"] = rep["first"]
    rep["count_last"] = rep["last"]
    if as_json:
        rep.pop("list_full", None)
        print(json.dumps(rep, indent=1))
        return 0
    print("%s: %d polls, %.0f min, %d run(s), %d answered, %d without answer %s" % (
        path, len(rows), rep["span_min"], rep["runs"], rep["answered"], rep["failed"],
        ("(" + ", ".join("%s %d" % (k, v) for k, v in sorted(errs.items())) + ")") if errs else ""))
    print("  count %s -> %s: %d incident(s) at least%s%s" % (
        rep["count_first"], rep["count_last"], rep["incidents_min"],
        ", %d ambiguous window(s)" % rep["ambiguous"] if rep["ambiguous"] else "",
        ", %d reboot(s) suspected" % reboots if reboots else ""))
    for s_ in rep["sessions"]:
        print("  session %s %s: %d polls, %d answered, %d failed, count %s -> %s%s, fw %s, %s" % (
            s_["run"], s_["scenario"], s_["polls"] or 0, s_["answered"] or 0, s_["failed"] or 0,
            s_["count_first"], s_["count_last"], " (+%s)" % s_["delta"] if s_["delta"] else "",
            (s_["firmware"] or "not recorded")[:16],
            "CLEAN" if s_["clean"] else "WITH FAILED READS"))
    for i in rep["list"]:
        tag = "AMBIGUOUS" if i.get("ambiguous") else "+%d" % i.get("incidents_min", 0)
        when = i["window_to"] if i.get("exact_time") else "%s..%s" % (i["window_from"], i["window_to"])
        print("  %s count %s -> %s %s" % (when, i["count_prev"], i["count"], tag))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--scenario", default="A", help="label of the matrix row (A..M)")
    ap.add_argument("--minutes", type=float, default=60)
    ap.add_argument("--period", type=float, default=60, help="seconds between polls")
    ap.add_argument("--port", default="")
    ap.add_argument("--timeout", type=float, default=5)
    ap.add_argument("--out", default="soak.jsonl")
    ap.add_argument("--firmware", default="", help="the .fwsc this session runs against: its SHA-256 goes in the log")
    ap.add_argument("--summary", help="read a log and print its incidents instead of polling")
    ap.add_argument("--json", action="store_true", help="with --summary: the report as JSON")
    ap.add_argument("--matrix", action="store_true", help="run every row of MATRIX in order, into one log")
    ap.add_argument("--plan", action="store_true", help="print the matrix (its rows and minutes) and stop")
    ap.add_argument("--no-report", action="store_true",
                    help="poll and log, but do not print the report (a matrix row: the matrix reports once at the end)")
    ap.add_argument("--scale", type=float, default=1.0,
                    help="with --matrix: multiply every row's minutes (a short validation run; 1.0 is the plan)")
    ap.add_argument("--beat-minutes", type=float, default=90.0,
                    help="with --matrix: the clean stretch the session has to outlast (the reported P0 interval)")
    a = ap.parse_args()
    if a.plan:
        for line in plan():
            print(line)
        print("total %d min in %d rows (one session, one log)" % (matrix_total(), len(MATRIX)))
        return 0
    if a.matrix:                                   # (FASE 13/13) the matrix is the session: one labelled row at a
        done = []                                  # time, all of them into one log, so a report can say which load
        for tag, name, mins, what in MATRIX:       # was up when the unit fell instead of "it ran for an hour"
            label = "%s %s" % (tag, name)
            print("matrix %s: %d min -- %s" % (label, int(mins), what), flush=True)
            cmd = [sys.executable, os.path.abspath(__file__), "--scenario", label, "--minutes", str(mins),
                   "--period", str(a.period), "--out", a.out, "--timeout", str(a.timeout),
                   "--minutes", "%g" % max(0.01, mins * a.scale), "--no-report"]
            with open(a.out, "a") as fh:                # the row mark belongs to the parent: one log, twelve rows
                fh.write(json.dumps({"run": now_utc(), "when": now_utc(), "kind": "row_start",
                                     "scenario": label, "plan_minutes": mins, "note": what}) + chr(10))
            for flag, val in (("--port", a.port), ("--firmware", a.firmware)):
                if val:
                    cmd += [flag, val]
            try:
                r = subprocess.run(cmd)
            except KeyboardInterrupt:              # a row cancelled by hand ends the matrix, never skips silently
                print("matrix: stopped by hand in %s" % label)
                return 130
            done.append((label, r.returncode))
            print("")
        print("matrix: %d row(s) planned" % len(done))
        for label, rc in done:
            print("  %-20s exit %d" % (label, rc))
        summary(a.out)
        long_clean = 0
        for tag, name, mins, what in MATRIX:
            long_clean = max(long_clean, int(mins))
        print("matrix: the longest planned row is %d min; the claimed interval to outlast is %d min" % (
            long_clean, int(a.beat_minutes)))
        return 0 if all(rc == 0 for _l, rc in done) else 1
    if a.summary:
        return summary(a.summary, a.json)
    run = now_utc()
    end = time.time() + a.minutes * 60.0
    poll, prev, last_good = 0, None, None
    first_count, first_reading, failed = None, None, 0
    fw = firmware_identity(a.firmware)
    existed = os.path.exists(a.out)
    with open(a.out, "a") as f:
        if not existed:
            f.write(json.dumps({"run": run, "when": run, "kind": "run_start", "scenario": a.scenario,
                                "period": a.period, "minutes": a.minutes, "port": a.port,
                                "firmware": fw, "host": platform.node()}) + "\n")
        t_prev = None
        while time.time() < end:
            poll += 1
            t_now = time.time()
            r = row(run, poll, a.scenario, one_poll(a.port, a.timeout))
            r["since_prev_s"] = round(t_now - t_prev, 1) if t_prev is not None else None
            t_prev = t_now
            if r.get("answered"):
                last_good = {k: r.get(k) for k in ("count", "stage", "vec", "reset", "c1_beat",
                                                    "t5_after_loop", "loop_ms", "loop_halves", "marks")}
                if prev is not None:
                    d = modular_delta(prev, r["count"])
                    r["delta"] = d
                    r["incidents_min"] = d if d <= FM1_SOAK_JUMP else 0
                    if d > FM1_SOAK_JUMP:
                        r["ambiguous"] = True
                else:
                    r["delta"], r["incidents_min"] = 0, 0
                r["count_prev"] = prev
                prev = r["count"]
            else:
                r["last_good"] = last_good      # (what the unit last said, so a gap is not a blank)
            if r.get("answered"):
                if first_count is None:
                    first_count, first_reading = r.get("count"), r.get("when")
            else:
                failed += 1
            f.write(json.dumps(r) + "\n")
            f.flush()
            print("%s %s poll=%d count=%s answered=%s%s" % (
                r["when"], r["scenario"], poll, r.get("count"), r.get("answered"),
                "" if r.get("answered") else " (" + str(r.get("error")) + ")"))
            time.sleep(max(1.0, a.period))
        # the session's own close: counters before and after, and what the port did, so a file is never "clean" just
        # because it has no rows
        f.write(json.dumps({"run": run, "when": now_utc(), "kind": "run_end", "scenario": a.scenario,
                            "polls": poll, "answered": poll - failed, "failed": failed,
                            "count_first": first_count, "count_last": prev,
                            "delta": modular_delta(first_count, prev) if first_count is not None and prev is not None else None,
                            "first_reading_when": first_reading, "last_good": last_good,
                            "firmware": fw, "clean": failed == 0}) + "\n")
    return 0 if a.no_report else summary(a.out)


if __name__ == "__main__":
    sys.exit(main())
