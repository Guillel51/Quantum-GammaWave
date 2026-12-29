#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 13/13 2026-12-29) THE SOAK'S MATRIX IS A PLAN, AND THE PLAN IS CHECKED.

`tools/fm1_soak.py --matrix` walks the rows the final phase asks for (idle, five tracks, twelve voices, DRUM, FX,
MIDI, recording, preset changes, autosave, UI active, a long session) and writes one labelled session per row into
one log. This test judges the plan, not the unit:

  * every row has a unique label, a positive plan and a line that says what the operator does;
  * the plan adds up to what `--plan` prints, and it covers the twelve loads the phase names;
  * the longest row is longer than the interval the reported P0 hang lived on (~90 min), or the matrix cannot say
    anything about it;
  * and the runner really writes one `run_start` / `run_end` pair per row: the matrix is run here against a port
    that does not exist, so every poll answers "no answer" -- which is the point. It proves the bookkeeping, and it
    proves nothing about the hardware, because there is none in this test.

  python3 tests/soak_matrix_test.py
"""
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOAK = os.path.join(ROOT, "tools", "fm1_soak.py")
bad = []


def check(what, ok, why=""):
    print("soak matrix: %-70s %s%s" % (what, "ok" if ok else "FAIL", "" if ok else "  (%s)" % why))
    if not ok:
        bad.append(what)


sys.path.insert(0, os.path.join(ROOT, "tools"))
import fm1_soak as S  # noqa: E402

tags = [r[0] for r in S.MATRIX]
names = [r[1] for r in S.MATRIX]
check("%d rows, each with its own label" % len(S.MATRIX), len(set(tags)) == len(tags) and len(set(names)) == len(names))
check("every row has a positive plan and says what the operator does",
      all(m > 0 and w.strip() for _t, _n, m, w in S.MATRIX))
check("the plan is what plan() prints and matrix_total() adds",
      len(S.plan()) == len(S.MATRIX) and S.matrix_total() == sum(r[2] for r in S.MATRIX))
want = ["idle", "five tracks", "twelve voices", "DRUM", "FX", "MIDI", "recording", "preset changes",
        "autosave", "UI active", "long session"]
missing = [w for w in want if w not in names]
check("it covers the loads the phase names", not missing, ", ".join(missing))
longest = max(r[2] for r in S.MATRIX)
check("the longest row outlasts the reported 90 min window (%d min)" % longest, longest >= 90, longest)

p = subprocess.run([sys.executable, SOAK, "--plan"], capture_output=True, text=True)
check("--plan prints a line per row and the total",
      p.returncode == 0 and len([l for l in p.stdout.splitlines() if l.strip()]) == len(S.MATRIX) + 1,
      (p.stdout or p.stderr)[-200:])

with tempfile.TemporaryDirectory() as d:
    log = os.path.join(d, "matrix.jsonl")
    r = subprocess.run([sys.executable, SOAK, "--matrix", "--scale", "0", "--period", "1",
                        "--port", os.path.join(d, "no-such-port"), "--out", log],
                       capture_output=True, text=True, timeout=600)
    rows = [json.loads(l) for l in open(log, encoding="utf-8") if l.strip()] if os.path.exists(log) else []
    marks = [x for x in rows if x.get("kind") == "row_start"]
    ends = [x for x in rows if x.get("kind") == "run_end"]
    check("the runner marks and closes one session per row (%d rows, %d marks, %d ends)"
          % (len(S.MATRIX), len(marks), len(ends)),
          len(marks) == len(S.MATRIX) and len(ends) == len(S.MATRIX))
    check("the marks name the matrix rows in the plan's order",
          [m.get("scenario", "").split(" ")[0] for m in marks] == tags, str([m.get("scenario") for m in marks])[:200])
    check("each row is closed with its own counts and a clean flag",
          all("polls" in e and "answered" in e and "failed" in e and "clean" in e for e in ends))
    check("a port with no unit is reported as NO ANSWER, never as clean",
          all(e.get("clean") is False and e.get("failed") == e.get("polls") for e in ends),
          ",".join("%s=%s" % (e.get("scenario"), e.get("failed")) for e in ends[:3]))
    named = [l for l in r.stdout.splitlines() if l.startswith("  session ")]
    check("the report names every session it ran, once (%d of %d)" % (len(named), len(S.MATRIX)),
          r.returncode in (0, 1) and len(named) == len(S.MATRIX), r.stdout[-300:])

print("soak matrix: %d FAIL" % len(bad) if bad else "soak matrix: ok (the plan covers the matrix and the runner books it)")
sys.exit(1 if bad else 0)
