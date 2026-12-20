#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE HOST-SUITE GATE, TESTED ON THE CASES THAT MATTER: THE ONES WHERE IT MUST SAY NO.

`tools/host_suite_gate.py` is the authority that lets a package be published: it waits for the host suite of the
exact commit, records the run that passed, and only then does `tag and publish` open. A gate nobody tests is a
gate that opens on a bug, so every negative case named in the phase is exercised here, one per test:

  run absent, run cancelled, run red, a run of another SHA, a manifest built from another commit, and a diff
  that touches source after the suite passed.

No network: the API read and the git call are replaced. What is checked is the DECISION, not GitHub.
"""
import json
import os
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import host_suite_gate as g                                    # noqa: E402

fails = []


def check(name, ok, detail=""):
    print(("ok   " if ok else "FAIL ") + name + (("  -- " + detail) if (detail and not ok) else ""))
    if not ok:
        fails.append(name)


SHA = "a" * 40
OTHER = "b" * 40


def run(sha=SHA, status="completed", conclusion="success", rid=1, name=None):
    return {"id": rid, "head_sha": sha, "status": status, "conclusion": conclusion,
            "name": name or g.WORKFLOW_NAME, "path": ".github/workflows/" + g.WORKFLOW}


# ---------------------------------------------------------------- pick_run (the wait) ---
check("wait: no run at all is 'missing', never green", g.pick_run([], SHA)[0] == "missing")
check("wait: a cancelled run is not evidence and not a failure",
      g.pick_run([run(conclusion="cancelled")], SHA)[0] == "missing")
check("wait: a running run keeps waiting", g.pick_run([run(status="in_progress", conclusion=None)], SHA)[0] == "running")
check("wait: green wins over an older red of the same commit",
      g.pick_run([run(conclusion="failure", rid=1), run(conclusion="success", rid=2)], SHA)[0] == "green")
check("wait: a red run is red", g.pick_run([run(conclusion="failure")], SHA)[0] == "red")
check("wait: a run of another SHA is not this commit's", g.pick_run([run(sha=OTHER)], SHA)[0] == "missing")
check("wait: the green run recorded is the newest green",
      g.pick_run([run(conclusion="success", rid=5), run(conclusion="success", rid=9)], SHA)[1]["id"] == 9)

# ------------------------------------------------------------- guard_violations (the diff) ---
check("diff: the release set and the site are allowed",
      g.guard_violations(["release/felucca-v3.3.40.fwsc", "site/index.html", "CHANGELOG.md", "docs/x.md"]) == [])
# make_release --sync rewrites the README's version token, so the package commit always carries README.md
check("diff: the README version token of the release commit is allowed",
      g.guard_violations(["README.md", "release/SHA256SUMS", "SHA256SUMS"]) == [])
bad = g.guard_violations(["firmware/src/ui_draw.c"])
check("diff: a source file after the tests is a violation", bad == ["firmware/src/ui_draw.c"], str(bad))
bad = g.guard_violations(["release/a.fwsc", "tools/build.py"])
check("diff: a tool is a source change too", bad == ["tools/build.py"], str(bad))

# ------------------------------------------------------------------- cmd_verify (the open) ---
class A:
    def __init__(self, record, manifest=None, guard_diff=True, repo="x/y"):
        self.record, self.manifest, self.guard_diff, self.repo = record, manifest, guard_diff, repo


def verify(tmp, rec=None, api_run=None, api_error=None, changed=None, manifest=None, head=SHA):
    """Run cmd_verify with the API and git replaced; returns (exit code, printed text)."""
    rec_path = os.path.join(tmp, "host-suite.json")
    if rec is not None:
        Path(rec_path).write_text(json.dumps(rec), encoding="utf-8")
    elif os.path.exists(rec_path):
        os.remove(rec_path)
    man_path = None
    if manifest is not None:
        man_path = os.path.join(tmp, "man.json")
        Path(man_path).write_text(json.dumps(manifest), encoding="utf-8")
    old_get, old_git, old_say = g.run_by_id, g.git, g.say
    out = []
    g.run_by_id = lambda rid, slug: (_ for _ in ()).throw(api_error) if api_error else api_run
    g.git = lambda *a, **k: head if a[0] == "rev-parse" else ("\n".join(changed or []))
    g.say = lambda m: out.append(m)
    old_stdout, sys.stdout = sys.stdout, open(os.devnull, "w")
    try:
        rc = g.cmd_verify(A(rec_path, man_path))
    finally:
        sys.stdout.close()
        sys.stdout = old_stdout
        g.run_by_id, g.git, g.say = old_get, old_git, old_say
    return rc, "\n".join(out)


REC = {"schema": g.SCHEMA, "commit": SHA, "run_id": 7, "workflow": g.WORKFLOW}

with tempfile.TemporaryDirectory() as tmp:
    rc, out = verify(tmp, rec=None, api_run=run())
    check("verify: no record, no evidence", rc == 1 and "missing" in out, out)

    rc, out = verify(tmp, rec={"schema": "other", "commit": SHA}, api_run=run())
    check("verify: a record of another schema is refused", rc == 1, out)

    rc, out = verify(tmp, rec={"schema": g.SCHEMA, "commit": ""}, api_run=run())
    check("verify: a record naming no commit is refused", rc == 1, out)

    rc, out = verify(tmp, rec=REC, api_error=g.urllib.error.URLError("down"))
    check("verify: a run the API cannot re-read is not evidence", rc == 1 and "cannot read run" in out, out)

    rc, out = verify(tmp, rec=REC, api_run=run(status="in_progress", conclusion=None))
    check("verify: a run that is not completed is refused", rc == 1, out)

    rc, out = verify(tmp, rec=REC, api_run=run(conclusion="failure"))
    check("verify: a red run is refused", rc == 1, out)

    rc, out = verify(tmp, rec=REC, api_run=run(conclusion="cancelled"))
    check("verify: a cancelled run is refused", rc == 1, out)

    rc, out = verify(tmp, rec=REC, api_run=run(sha=OTHER))
    check("verify: a run of another SHA is refused", rc == 1 and "tested" in out, out)

    rc, out = verify(tmp, rec=REC, api_run=run(name="some other workflow", ) |
                    {"path": ".github/workflows/other.yml"})
    check("verify: a run of another workflow is refused", rc == 1, out)

    rc, out = verify(tmp, rec=REC, api_run=run(), manifest={"commit": OTHER})
    check("verify: a manifest of another commit is refused", rc == 1 and "built from" in out, out)

    rc, out = verify(tmp, rec=REC, api_run=run(), manifest={"commit": SHA})
    check("verify: the manifest of the same commit passes", rc == 0, out)

    rc, out = verify(tmp, rec=REC, api_run=run(), head=OTHER, changed=["firmware/src/ui.c"])
    check("verify: a source change after the suite is refused", rc == 1 and "never saw" in out, out)

    rc, out = verify(tmp, rec=REC, api_run=run(), head=OTHER,
                     changed=["release/felucca-v3.3.40.fwsc", "site/index.html", "CHANGELOG.md"])
    check("verify: the release set alone opens the gate", rc == 0 and "gate is open" in out, out)

    rc, out = verify(tmp, rec=REC, api_run=run(), head=SHA)
    check("verify: HEAD equal to the green commit is open", rc == 0, out)

print()
print("host_suite_gate: %d check(s), %d failed" % (0, len(fails)) if not fails else
      "host_suite_gate: %d failed check(s): %s" % (len(fails), ", ".join(fails)))
sys.exit(1 if fails else 0)
