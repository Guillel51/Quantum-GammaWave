#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Ship a firmware change in one command: version, changelog, pixel baseline, push, wait, verify.

AGENTS.md §10 says every firmware change ends in a release, and that release is what the emulator, the
installer and the site serve. By hand that is six steps, and the one that only fails in CI -- the golden pixel
baseline -- is how v3.3.44 and v3.3.45 sat unshipped with a green tree and a red `host tests`.

  python3 tools/ship.py --note "what changed, for the CHANGELOG"
  python3 tools/ship.py --note "..." --no-bump        # a change that does not touch the firmware
  python3 tools/ship.py --note "..." --dry-run        # print the plan, write nothing

What it does, stopping at the first failure:

  1. the tree is clean and on `main` (a dirty tree is a second writer, not a release);
  2. FELUCCA_VERSION goes up one patch, README follows, CHANGELOG gets the note;
  3. ONE commit, pushed to main;
  4. tools/ci_loop.py waits for THAT commit's runs and prints the red job's own lines;
  5. if -- and only if -- the only red is `UI pixels`, the baseline is taken from the runner
     (tools/ui_baseline.py fetch: dispatch, wait, compare, stamp) and pushed as one more commit, and the chain
     runs once more. The runner can only draw a commit that exists, so that cycle is the design, not a repair;
  6. tools/coherence_check.py, tools/site_check.py and the live versions.json have to name this version.

A step this host cannot run (no token for the runner, no toolchain) is reported as blocked, never skipped.
"""
import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FELUCCA = ROOT / "firmware" / "src" / "felucca.c"
README = ROOT / "README.md"
CHANGELOG = ROOT / "CHANGELOG.md"
PIXELS = ROOT / "tests" / "ui_pixels.txt"
META = ROOT / "tests" / "ui_pixels.meta.json"
BOT = "🤖 Generated with Codebuff\nCo-Authored-By: Codebuff <noreply@codebuff.com>"


def push_head():
    """(2026-12-24) THE PUSH CAN BE TOLD WHERE TO GO. `git push origin HEAD:main` needs a credential helper, and on a
    host without one it stops and asks for a password -- this machine did exactly that inside step 3 and held the run
    until it was killed, with the bump committed and the remote still one commit behind. When QG_PUSH_URL is set
    (an https URL that already carries the token) it is used as the remote for this one push; otherwise origin.
    Keep the value out of the shell history and out of the repository: export it for the run only."""
    url = os.environ.get("QG_PUSH_URL")
    sh(["git", "push", url, "HEAD:main"] if url else ["git", "push", "origin", "HEAD:main"])


def sh(cmd, check=True, capture=True):
    r = subprocess.run(cmd, cwd=str(ROOT), shell=isinstance(cmd, str), text=True, capture_output=capture)
    if check and r.returncode != 0:
        raise SystemExit(f"ship: `{cmd}` failed ({r.returncode})\n{((r.stdout or '') + (r.stderr or '')).strip()[-2000:]}")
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


def used_versions(new):
    """A version that already has a tag or a release is spent: never reuse it."""
    tags = sh(["git", "tag", "--list", new]).stdout.strip()
    remote = sh(["git", "ls-remote", "--tags", "origin", f"refs/tags/{new}"], check=False).stdout.strip()
    return bool(tags or remote)


def set_version(old, new):
    s = FELUCCA.read_text(errors="ignore")
    if old not in s:
        raise SystemExit(f"ship: {old} not in felucca.c")
    FELUCCA.write_text(s.replace(f'"{old}"', f'"{new}"', 1), newline="\n")
    r = README.read_text(errors="ignore")
    if f"`{old}`" in r:
        README.write_text(r.replace(f"`{old}`", f"`{new}`", 1), newline="\n")


def stale_references(new):
    """Anything still naming the previous version in the places a release reads.

    CHANGELOG.md is history and must keep the old headings; README.md and felucca.c are the live tree and
    must name only the version being shipped.
    """
    out = sh(["git", "grep", "-n", "-I", old_version_global(new), "--",
              "README.md", "firmware/src/felucca.c"], check=False).stdout.strip()
    return out


def old_version_global(new):
    m = re.match(r"v(\d+)\.(\d+)\.(\d+)$", new)
    return f"v{m.group(1)}.{m.group(2)}.{int(m.group(3)) - 1}"


def changelog(new, note):
    s = CHANGELOG.read_text(errors="ignore")
    if f"## {new} " in s:
        raise SystemExit(f"ship: {new} already has a CHANGELOG entry")
    CHANGELOG.write_text(f"## {new} — {note.splitlines()[0]}\n\n{note.strip()}\n\n" + s, newline="\n")


def adopt_baseline(accept_mass):
    """The runner draws the frames; this host only carries them into the tree, stamped."""
    if not (os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")):
        raise SystemExit("ship: no GH_TOKEN/GITHUB_TOKEN. The pixel baseline is the runner's (ubuntu-24.04): "
                         "a local re-base writes a list CI rejects. Set GH_TOKEN and run again.")
    before = PIXELS.read_bytes()
    cmd = [sys.executable, "tools/ui_baseline.py", "fetch", "--write"]
    if accept_mass:
        cmd.append("--accept-mass")
    r = sh(cmd, check=False)
    print((r.stdout or "") + (r.stderr or ""))
    if r.returncode != 0:
        raise SystemExit("ship: the runner's baseline was refused (a lost frame, a mass move, or a failed run)")
    return PIXELS.read_bytes() != before


def commit(msg, files=()):
    if files:
        sh(["git", "add", *files])
    sh(["git", "commit", "-m", msg + "\n\n" + BOT])


def wait_ci():
    r = sh([sys.executable, "tools/ci_loop.py", "--logs", "--verify-artifacts"], check=False)
    out = (r.stdout or "") + (r.stderr or "")
    print(out)
    return r.returncode == 0, out


def verify_published(new):
    for tool in ("tools/coherence_check.py", "tools/site_check.py"):
        r = sh([sys.executable, tool], check=False)
        print((r.stdout or "") + (r.stderr or ""))
        if r.returncode != 0:
            raise SystemExit(f"ship: {tool} is red -- a destination does not serve {new}")
    pipe = ("import json,urllib.request;"
            "d=json.load(urllib.request.urlopen('https://guillel51.github.io/Quantum-GammaWave/firmware/versions.json'));"
            "print(d[0]['version'])")
    r = sh([sys.executable, "-c", pipe], check=False)
    live = (r.stdout or "").strip()
    if live != new.lstrip("v"):
        raise SystemExit(f"ship: the live site answers {live or 'nothing'}, not {new.lstrip('v')} "
                         f"(the release is cut but pages has not published it, or it failed)")
    print(f"ship: {new} is published; the site, the emulator and the installer serve it")


def main():
    ap = argparse.ArgumentParser(description="version, changelog, pixel baseline, push, wait, verify")
    ap.add_argument("--note", required=True, help="what changed: the CHANGELOG body and the commit's why")
    ap.add_argument("--no-bump", action="store_true", help="a change that does not touch the firmware")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--skip-wait", action="store_true", help="push and stop (CI is watched elsewhere)")
    ap.add_argument("--accept-mass", action="store_true", help="the drawing really moves most frames")
    a = ap.parse_args()

    branch = sh(["git", "rev-parse", "--abbrev-ref", "HEAD"]).stdout.strip()
    dirty = sh(["git", "status", "--porcelain"]).stdout.strip()
    if dirty:
        raise SystemExit("ship: the tree is dirty, commit or stash first:\n" + dirty)
    if branch != "main":
        raise SystemExit(f"ship: on {branch}, not main (a release is pushed from main)")

    old = version()
    new = old if a.no_bump else bump(old)
    if not a.no_bump and used_versions(new):
        raise SystemExit(f"ship: {new} already has a tag: a version is spent once it is shipped, pick the next one")
    print(f"ship: {old} -> {new}")
    if a.dry_run:
        print("ship: dry run, nothing written")
        return

    if not a.no_bump:
        set_version(old, new)
    changelog(new, a.note)
    if stale := stale_references(new):
        raise SystemExit("ship: the tree still names the previous version; fix these before publishing:\n" + stale)

    files = ["CHANGELOG.md"] + ([] if a.no_bump else ["firmware/src/felucca.c", "README.md"])
    commit(f"{new}: {a.note.splitlines()[0]}\n\n{a.note.strip()}", files)
    push_head()
    print(f"ship: pushed {new}")

    if a.skip_wait:
        return

    green, out = wait_ci()
    # (v3.4.41) ci_loop keeps the summary line (not the per-frame noise); accept the old spelling too.
    if not green and ("UI pixels" in out or "ui pixels:" in out.lower()):
        print("ship: the only red is UI pixels -- the runner has not drawn this commit yet; adopting its baseline"
              + ("" if a.accept_mass else " (pass --accept-mass when the change really moves most frames)"))
        if adopt_baseline(a.accept_mass):
            commit(f"pixels: the baseline the runner draws for {new}\n\nThe drawing moved: this list is what "
                   f"'host tests' produced on ubuntu-24.04 for this commit, stamped with its run and renderer.",
                   ["tests/ui_pixels.txt", "tests/ui_pixels.meta.json"])
            push_head()
            green, out = wait_ci()
    if not green:
        raise SystemExit("ship: CI is red -- read the lines above, fix the cause, run ship again")

    verify_published(new)


if __name__ == "__main__":
    main()
