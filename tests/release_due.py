#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 7) A RELEASE FOR EVERYTHING THAT IS ADDED: the rule, as a check.

The reason this file exists is a history: phases 1 to 7 of the long plan sat in `main` without a
release, and the release could not be cut when it was finally asked for, because the tree no longer
fit in the app area. That is the failure this guards: work that is finished, committed and never
shipped is indistinguishable -- to the person using the instrument -- from work that was never done.
Every commit on the version line, once it is on `main`, is meant to be followed by a version, a tag and
a package, in that order, before the next feature is started.

  release_due.py            report; exit 0 with a loud warning when there is unreleased work
  release_due.py --strict   exit 1: what the release job runs, so a release with unshipped work in it
                            cannot be published silently

What it reads: the version in `firmware/src/felucca.c` (FELUCCA_VERSION), the newest tag on that same
line (`v2.29.1` -> match `v2.*`), and the commits between that tag and HEAD. Tags of another line
(this repository also carries the older 3.x/4.x artifacts) are not ours and are not counted.
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def git(*args):
    p = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)
    return p.stdout.strip() if p.returncode == 0 else None


def version():
    src = (ROOT / "firmware" / "src" / "felucca.c").read_text()
    m = re.search(r'#define FELUCCA_VERSION\s+"([^"]+)"', src)
    return m.group(1) if m else None


# (CIERRE 2026-12-27) THE RULE IS ABOUT A FIRMWARE DELIVERY, SO THE CHECK ASKS THE FIRMWARE.
# The owner corrected the scope on 2026-12-04 (AGENTS §10): "a change that does not modify the firmware --
# a workflow, a test, a tool, a document, the site's own text -- bumps no version and publishes no release".
# This tool counted every commit after the tag, so three commits that touch only tests, docs and .gitignore
# left the tree red with nothing to ship, and the only way to green it would have been inventing a version --
# exactly what that correction forbids. It now looks at what each commit touches and counts only the ones
# the firmware image is built from.
FIRMWARE_PATHS = ("firmware/", "build.sh", "tools/build.py", "tools/gen_")


def touches_firmware(paths):
    """True when any path of the commit is part of what the image is built from."""
    for p in paths:
        if any(p == f or p.startswith(f) for f in FIRMWARE_PATHS):
            return True
    return False


def firmware_commits(tag):
    """the commits after `tag` that touch the firmware, as (sha, subject)."""
    out = git("log", "--format=%H", f"{tag}..HEAD")
    if not out:
        return []
    work = []
    for sha in out.splitlines():
        files = git("show", "--name-only", "--format=", sha) or ""
        if touches_firmware([f for f in files.splitlines() if f.strip()]):
            work.append((sha, git("log", "-1", "--format=%s", sha) or ""))
    return work


def main():
    strict = "--strict" in sys.argv[1:]
    ver = version()
    if not ver:
        print("release_due: FELUCCA_VERSION not found in firmware/src/felucca.c")
        return 1 if strict else 0
    major = ver.lstrip("v").split(".")[0]
    tag = git("describe", "--tags", "--abbrev=0", "--match", f"v{major}.*")
    if tag is None:
        print(f"release_due: no tag on line v{major}.* (shallow clone?): nothing to compare, not a failure")
        return 0
    n = git("rev-list", "--count", f"{tag}..HEAD")
    if n is None:
        print(f"release_due: cannot count commits since {tag} (shallow clone?): not a failure")
        return 0
    n = int(n)
    if n == 0:
        print(f"release_due: {ver} is {tag} and there is nothing after it: up to date")
        return 0
    at_head = git("describe", "--tags", "--exact-match", "HEAD")
    fw = firmware_commits(tag)
    print(f"release_due: {n} commit(s) after {tag} ({len(fw)} touch the firmware), and HEAD is "
          + (f"tagged {at_head}" if at_head else f"{ver} (untagged)"))
    for sha, subj in fw[:8]:
        print(f"release_due:   firmware  {sha[:8]}  {subj[:70]}")
    if not fw:
        print("release_due: none of them changes what the image is built from (tests, docs, site, workflows):")
        print("             the corrected scope of the rule (AGENTS §10, 2026-12-04) owes no version for those")
        return 0
    print("release_due: THE RULE -- each thing added ships a release: pin the version, build --release,")
    print("             make_release.py --sync, tag, push the tag. Do not start the next feature first,")
    print("             and leave margin in the app area (docs/RELEASE_POLICY.md).")
    if strict:
        print("release_due: FAILED -- firmware work on the version line with no release after it")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
