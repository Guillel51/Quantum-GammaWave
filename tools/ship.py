#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Ship a firmware change in one command: version, changelog, pixel baseline, push, wait, verify.

The rule of AGENTS.md §10 is that every firmware change ends in a release, and the release is what the
emulator, the installer and the site serve. Done by hand that is six steps, and one of them -- the golden
pixel baseline -- only fails in CI, after the push, which is how v3.3.44 and v3.3.45 sat unshipped with a
green tree and a red `host tests`.

  python3 tools/ship.py --note "what changed, for the CHANGELOG"
  python3 tools/ship.py --note "..." --no-bump        # a change that does not touch the firmware
  python3 tools/ship.py --note "..." --dry-run        # print the plan, write nothing

What it does, in this order, stopping at the first failure:

  1. the tree is clean and on `main` (a dirty tree is a second writer, not a release);
  2. FELUCCA_VERSION goes up one patch, README's badge follows, CHANGELOG gets the note;
  3. the UI sweep is rebuilt with the fixed sweep version and the golden baseline (tests/ui_pixels.txt) is
     rebased ONLY if the pixels moved -- a drawing change is meant to move them, a version bump is not;
  4. one commit, pushed to main;
  5. tools/ci_loop.py waits for THAT commit's runs and prints the red job's own lines;
  6. tools/coherence_check.py and tools/site_check.py say whether the site, the emulator and the installer
     serve the version the tree carries.

A step this host cannot run (no toolchain, no emcc) is reported as blocked, never skipped silently.
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FELUCCA = ROOT / "firmware" / "src" / "felucca.c"
README = ROOT / "README.md"
CHANGELOG = ROOT / "CHANGELOG.md"
PIXELS = ROOT / "tests" / "ui_pixels.txt"


def sh(cmd, check=True, capture=True, cwd=ROOT):
    r = subprocess.run(cmd, cwd=str(cwd), shell=isinstance(cmd, str), text=True,
                       capture_output=capture)
    if check and r.returncode != 0:
        out = (r.stdout or "") + (r.stderr or "")
        raise SystemExit(f"ship: `{cmd}` failed ({r.returncode})\n{out.strip()[-2000:]}")
    return r


def version():
    m = re.search(r'#define\s+FELUCCA_VERSION\s+"(v[0-9][^"]*)"', FELUCCA.read_text(errors="ignore"))
    if not m:
        raise SystemExit("ship: no FELUCCA_VERSION in firmware/src/felucca.c")
    return m.group(1)


def bump(v):
    m = re.match(r"v(\d+)\.(\d+)\.(\d+)$", v)
    if not m:
        raise SystemExit(f"ship: {v} is not vX.Y.Z")
    return f"v{m.group(1)}.{m.group(2)}.{int(m.group(3)) + 1}"


def set_version(old, new):
    s = FELUCCA.read_text(errors="ignore")
    if old not in s:
        raise SystemExit(f"ship: {old} not in felucca.c")
    FELUCCA.write_text(s.replace(f'"{old}"', f'"{new}"', 1), newline="\n")
    r = README.read_text(errors="ignore")
    if f"`{old}`" in r:
        README.write_text(r.replace(f"`{old}`", f"`{new}`", 1), newline="\n")


def changelog(new, note):
    s = CHANGELOG.read_text(errors="ignore")
    if f"## {new} " in s:
        raise SystemExit(f"ship: {new} already has a CHANGELOG entry")
    entry = f"## {new} — {note.splitlines()[0]}\n\n{note.strip()}\n\n"
    CHANGELOG.write_text(entry + s, newline="\n")


def rebase_pixels():
    """Rebase the golden pixel baseline from the CI runner when a token is around, else locally.

    THE BASELINE IS HOST-SPECIFIC. tests/ui_pixels.txt is hashes of frames drawn on ubuntu-24.04 by the suite's
    own clang; the same source on llvm-mingw/Windows draws 518 of 7 505 frames one shade apart (the sweep's text
    blending), so a local `--update` writes a file that CI then fails on -- exactly the red that kept v3.3.44 and
    v3.3.45 unshipped. The authoritative re-base is the `host tests` dispatch, which uploads `ui-pixels`.
    """
    import json
    import os
    import urllib.request

    token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")
    repo = os.environ.get("QG_REPO", "Guillel51/Quantum-GammaWave")
    if token:
        api = f"https://api.github.com/repos/{repo}"

        def call(path, data=None, accept="application/vnd.github+json", raw=False):
            req = urllib.request.Request(api + path, method="POST" if data is not None else "GET")
            req.add_header("Authorization", f"Bearer {token}")
            req.add_header("Accept", accept)
            body = None
            if data is not None:
                body = json.dumps(data).encode()
                req.add_header("Content-Type", "application/json")
            with urllib.request.urlopen(req, body) as r:
                return r.read() if raw else json.loads(r.read() or b"{}")

        before = set()
        for r in call("/actions/workflows/c-cpp.yml/runs?per_page=5")["workflow_runs"]:
            before.add(r["id"])
        call("/actions/workflows/c-cpp.yml/dispatches", {"ref": "main", "inputs": {"pixels": "keep"}})
        print("ship: dispatched the host tests to re-base the baseline on the runner (it draws every frame)")
        import time
        run = None
        for _ in range(180):                      # up to 30 minutes: the suite runs the whole host set
            time.sleep(10)
            for r in call("/actions/workflows/c-cpp.yml/runs?per_page=5")["workflow_runs"]:
                if r["id"] not in before:
                    run = r
                    break
            if run and run["status"] == "completed":
                break
        if not run or run.get("conclusion") != "success":
            raise SystemExit("ship: the re-base dispatch did not finish green; the list is untouched")
        arts = call(f"/actions/runs/{run['id']}/artifacts")["artifacts"]
        art = next((a for a in arts if a["name"] == "ui-pixels"), None)
        if not art:
            raise SystemExit("ship: the run uploaded no ui-pixels artifact")
        import io
        import zipfile
        z = zipfile.ZipFile(io.BytesIO(call(art["archive_download_url"].split("repos/" + repo)[-1], raw=True,
                                            accept="application/vnd.github+json")))
        new = z.read("tests/ui_pixels.txt")
        if new == PIXELS.read_bytes():
            print("ship: the golden pixels did not move")
            return False
        PIXELS.write_bytes(new)
        print("ship: tests/ui_pixels.txt taken from the runner")
        return True
    print("ship: no GH_TOKEN/GITHUB_TOKEN: re-basing on THIS host, which CI may disagree with")
    return _rebase_pixels_local()


def _rebase_pixels_local():
    """Rebuild the sweep here and rebase the baseline if -- and only if -- the pixels moved."""
    import os
    cc = os.environ.get("CC", "clang")
    sweep = ROOT / "build" / "ui_new" / "ppm"
    sys.path.insert(0, str(ROOT / "tests"))
    import ui_pixels  # noqa: E402  (the sweep's fixed version, so a bump does not move a frame)
    stack = []
    if sys.platform.startswith(("win", "msys", "cygwin")):
        stack = ["-Wl,--stack,67108864"]
    binary = ROOT / "build" / "ui_sweep"
    sh([cc, "-O1", "-w", *stack, f'-DFELUCCA_VERSION="{ui_pixels.SWEEP_VERSION}"',
        "-Ibuild/gen", "-Ifirmware/src", "-Itests", "-o", str(binary), "tests/ui_render.c", "-lm"])
    if sweep.exists():
        for f in sweep.glob("*.ppm"):
            f.unlink()
    sweep.mkdir(parents=True, exist_ok=True)
    (ROOT / "build" / "ui_slot").mkdir(parents=True, exist_ok=True)
    sh([str(binary), "build/ui_new", "build/ui_slot"])
    r = sh([sys.executable, "tests/ui_pixels.py", "build/ui_new/ppm"], check=False)
    out = (r.stdout or "") + (r.stderr or "")
    if r.returncode == 0:
        print("ship: the golden pixels did not move")
        return False
    if "gone" in out or "new" in out:
        raise SystemExit("ship: the sweep wrote a different SET of frames, not different pixels:\n" + out.strip()[-1500:])
    print("ship: rebasing tests/ui_pixels.txt -- " + out.strip().splitlines()[-1])
    sh([sys.executable, "tests/ui_pixels.py", "build/ui_new/ppm", "--update"])
    sh([sys.executable, "tests/ui_pixels.py", "build/ui_new/ppm"])
    return True


def main():
    ap = argparse.ArgumentParser(description="version, changelog, pixel baseline, push, wait, verify")
    ap.add_argument("--note", required=True, help="what changed: the CHANGELOG body and the commit's why")
    ap.add_argument("--no-bump", action="store_true", help="a change that does not touch the firmware")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--skip-wait", action="store_true", help="push and stop (CI is watched elsewhere)")
    a = ap.parse_args()

    branch = sh(["git", "rev-parse", "--abbrev-ref", "HEAD"]).stdout.strip()
    dirty = sh(["git", "status", "--porcelain"]).stdout.strip()
    if dirty:
        raise SystemExit("ship: the tree is dirty, commit or stash first:\n" + dirty)
    if branch != "main":
        raise SystemExit(f"ship: on {branch}, not main (a release is pushed from main)")

    old = version()
    new = old if a.no_bump else bump(old)
    print(f"ship: {old} -> {new}")
    if a.dry_run:
        print("ship: dry run, nothing written")
        return

    if not a.no_bump:
        set_version(old, new)
    changelog(new, a.note)
    moved = rebase_pixels()

    files = ["CHANGELOG.md"]
    if not a.no_bump:
        files += ["firmware/src/felucca.c", "README.md"]
    if moved:
        files.append("tests/ui_pixels.txt")
    sh(["git", "add", *files])
    msg = f"{new}: {a.note.splitlines()[0]}\n\n{a.note.strip()}\n\n" \
          "🤖 Generated with Codebuff\nCo-Authored-By: Codebuff <noreply@codebuff.com>"
    sh(["git", "commit", "-m", msg])
    sh(["git", "push", "origin", "HEAD:main"])
    print(f"ship: pushed {new}")

    if a.skip_wait:
        return
    r = sh([sys.executable, "tools/ci_loop.py", "--logs", "--verify-artifacts"], check=False)
    print((r.stdout or "") + (r.stderr or ""))
    if r.returncode != 0:
        raise SystemExit("ship: CI is red -- read the lines above, fix the cause, run ship again")
    for tool in ("tools/coherence_check.py", "tools/site_check.py"):
        r = sh([sys.executable, tool], check=False)
        print((r.stdout or "") + (r.stderr or ""))
        if r.returncode != 0:
            raise SystemExit(f"ship: {tool} is red")
    print(f"ship: {new} is published and the site, the emulator and the installer serve it")


if __name__ == "__main__":
    main()
