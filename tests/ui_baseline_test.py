#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The UI pixel baseline can be traced and cannot move silently.

Three failures this pins, in the order they cost the project a release:

1. THE LIST HAD NO PROVENANCE. tests/ui_pixels.txt was 7 505 hashes with a `# v9.9.99` header and nothing
   else: not the commit it was drawn at, not the runner, not the renderer. When CI disagreed with a local
   re-base there was no way to say which one described this code. `ui_pixels.meta.json` now names the commit,
   the run, the runner and the sweep, and `ui_baseline.py verify` fails when it does not match the list.

2. A RE-BASE COULD HIDE A REGRESSION. `ui_pixels.py --update` rewrote the list from whatever the local host
   drew, so a broken palette or a dropped glyph was "fixed" by accepting it. `ui_baseline.py compare` refuses
   a lost frame, a renamed frame and a mass move (> 20 % at once) unless the change says so.

3. A LIST DRAWN BY ANOTHER RENDERER. The sweep's version is in the file: a list stamped for one renderer
   cannot describe another, and the check is a string, not a guess.
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIST = ROOT / "tests" / "ui_pixels.txt"
META = ROOT / "tests" / "ui_pixels.meta.json"
TOOL = ROOT / "tools" / "ui_baseline.py"

bad = 0


def check(what, ok, detail=""):
    global bad
    print(f"  {what:<72} {'ok' if ok else 'FAIL'}" + (f"  {detail}" if detail and not ok else ""))
    if not ok:
        bad += 1


def run(*args, list_path=None):
    cmd = [sys.executable, str(TOOL), *args]
    if list_path:
        cmd.append(str(list_path))
    return subprocess.run(cmd, cwd=str(ROOT), capture_output=True, text=True)


def main():
    print("ui baseline: the tracked list is complete, sorted, unique, described and cannot move silently")
    r = run("verify")
    check("verify: the tracked list and its sidecar agree", r.returncode == 0, (r.stderr or r.stdout).strip()[-300:])

    meta = json.loads(META.read_text())
    check("the sidecar names the runner that drew the frames", meta.get("runner") == "ubuntu-24.04", meta.get("runner"))
    check("the sidecar names a commit, a run and the sweep",
          len(str(meta.get("commit", ""))) >= 7 and meta.get("run") and meta.get("sweep"))
    check("the sidecar hashes the list it describes", len(str(meta.get("sha256", ""))) == 64)

    names = [ln.split()[0] for ln in LIST.read_text().splitlines() if ln.strip() and not ln.startswith("#")]
    check("one entry per frame, no duplicate name", len(names) == len(set(names)))

    with tempfile.TemporaryDirectory() as td:
        tmp = Path(td) / "ui_pixels.txt"
        lines = LIST.read_text().splitlines()

        # 1. the same list: a change that moves nothing
        tmp.write_text("\n".join(lines) + "\n")
        r = run("compare", list_path=tmp)
        check("compare: an identical list is clean", r.returncode == 0, r.stderr.strip()[-200:])

        # 2. one frame moved: allowed, it is an edit
        edited = lines[:]
        for i, ln in enumerate(edited):
            if ln and not ln.startswith("#"):
                name, h = ln.split()
                edited[i] = f"{name} {'0' * 16 if h != '0' * 16 else '1' * 16}"
                break
        tmp.write_text("\n".join(edited) + "\n")
        r = run("compare", list_path=tmp)
        check("compare: one moved frame passes (an edit)",
              r.returncode == 0 and "1 changed" in r.stdout, (r.stdout + r.stderr).strip()[-200:])

        # 3. a mass move: refused without --accept-mass
        mass = []
        for ln in lines:
            if not ln or ln.startswith("#"):
                mass.append(ln)
                continue
            name, h = ln.split()
            mass.append(f"{name} {'f' * 16 if h[0] != 'f' else 'e' * 16}")
        tmp.write_text("\n".join(mass) + "\n")
        r = run("compare", list_path=tmp)
        check("compare: 100 % moved at once is refused (a broken palette looks like this)",
              r.returncode != 0 and "accept-mass" in (r.stderr + r.stdout),
              (r.stdout + r.stderr).strip()[-200:])
        r = run("compare", "--accept-mass", list_path=tmp)
        check("compare: the same move passes when the change says so", r.returncode == 0, (r.stderr).strip()[-200:])

        # 4. a lost frame: always refused, even with --accept-mass
        tmp.write_text("\n".join(ln for ln in lines if not ln.startswith("ABYSSAL_about.ppm")) + "\n")
        r = run("compare", "--accept-mass", list_path=tmp)
        check("compare: a lost frame is refused even with --accept-mass",
              r.returncode != 0 and "lost" in (r.stderr + r.stdout) + "no longer draws",
              (r.stderr + r.stdout).strip()[-200:])

        # 5. another renderer's list: the header is the sweep's version, not a comment
        tmp.write_text("\n".join("# v1.2.3" if ln.startswith("#") else ln for ln in lines) + "\n")
        r = run("compare", list_path=tmp)
        check("compare: a list drawn by another renderer is refused",
              r.returncode != 0 and ("v1.2.3" in (r.stderr + r.stdout)),
              (r.stderr + r.stdout).strip()[-200:])

    print("ui baseline: all passed" if not bad else f"ui baseline: {bad} FAILED")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
