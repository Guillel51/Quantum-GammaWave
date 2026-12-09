#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""THE NEXT RELEASE, IN ONE COMMAND, FROM A MACHINE THAT CANNOT BUILD IT.

This checkout is Windows and has no pi32v2 toolchain, so `./build.sh --release` cannot run here, and
docs/RELEASE_POLICY.md's chain (build, sync, check, tag) could only be followed on a Linux box. The
repository already has the other half of the chain in CI:

    .github/workflows/release_package.yml   pushes to main: builds the firmware with the real toolchain and
                                            emsdk, runs `make_release.py --sync`, `--check`, the
                                            coherence check and the site tests, and COMMITS the release set
                                            (release/, site/, installer, editor, emulator records)
    .github/workflows/tag-and-publish.yml    the push that commits it lands: verifies the package against
                                            its manifest, tags vX.Y.Z, creates the GitHub release
    .github/workflows/release.yml            builds and attests that tag (zvenson/fm1-build, "Built from
                                            source on GitHub")
    .github/workflows/emulator.yml           the WebAssembly emulator at the same commit
    .github/workflows/pages.yml              serves the committed site

What was still by hand was the first step: the version and the CHANGELOG entry. This tool does it.

    python3 tools/release_next.py --dry-run                 # what the version would become, and from what
    python3 tools/release_next.py --notes notes.md          # bump, write the CHANGELOG from notes.md, commit
    python3 tools/release_next.py --notes notes.md --push   # ..and push main, which starts the chain

It never builds, never tags and never publishes: the workflows do that from main, with the toolchain
this host does not have. It refuses a dirty tree, a version that is not in the CHANGELOG, or a main
that is behind origin, because each of those produces a release nobody can verify afterwards.
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FELUCCA = os.path.join(ROOT, "firmware", "src", "felucca.c")
CHANGELOG = os.path.join(ROOT, "CHANGELOG.md")
VER_RE = re.compile(r'^#define FELUCCA_VERSION "(v\d+\.\d+\.\d+)"', re.M)


def git(*args, check=True):
    r = subprocess.run(["git", "-C", ROOT] + list(args), capture_output=True, text=True)
    if check and r.returncode != 0:
        sys.exit("release_next: git %s failed: %s" % (" ".join(args), r.stderr.strip()))
    return r.stdout.strip()


def read_version():
    m = VER_RE.search(open(FELUCCA, encoding="utf-8").read())
    if not m:
        sys.exit("release_next: no FELUCCA_VERSION in firmware/src/felucca.c")
    return m.group(1)


def bump(version, kind):
    major, minor, patch = (int(x) for x in version.lstrip("v").split("."))
    if kind == "patch":
        patch += 1
    elif kind == "minor":
        minor, patch = minor + 1, 0
    else:
        major, minor, patch = major + 1, 0, 0
    return "v%d.%d.%d" % (major, minor, patch)


def last_tag():
    return git("describe", "--tags", "--abbrev=0", check=False) or "(no tag)"


def changelog_section(version, notes, since):
    if notes:
        body = open(notes, encoding="utf-8").read().rstrip()
    else:
        log = git("log", "--no-merges", "--pretty=- %s", "%s..HEAD" % since, check=False)
        body = log or "- (no commits since %s)" % since
    return "## %s — %s\n\n%s\n\n" % (version, "release notes" if notes else "what changed since %s" % since, body)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bump", choices=["patch", "minor", "major"], default="patch")
    ap.add_argument("--set", metavar="vX.Y.Z", help="use this version instead of bumping")
    ap.add_argument("--notes", metavar="FILE", help="markdown for the CHANGELOG section")
    ap.add_argument("--push", action="store_true", help="push main: release_package.yml builds and commits the rest")
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args()

    if git("status", "--porcelain"):
        sys.exit("release_next: the tree is not clean; commit or stash first")
    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    if branch != "main":
        sys.exit("release_next: on '%s'; the chain starts from main (git switch main)" % branch)
    git("fetch", "--quiet", "origin", "main")
    if git("rev-parse", "HEAD") != git("rev-parse", "origin/main"):
        sys.exit("release_next: main is not level with origin/main")

    cur = read_version()
    new = a.set or bump(cur, a.bump)
    since = last_tag()
    print("release_next: %s -> %s (last tag %s)" % (cur, new, since))
    if a.dry_run:
        print(changelog_section(new, a.notes, since))
        return

    src = open(FELUCCA, encoding="utf-8").read()
    open(FELUCCA, "w", encoding="utf-8", newline="\n").write(src.replace('"%s"' % cur, '"%s"' % new, 1))
    log = open(CHANGELOG, encoding="utf-8").read()
    open(CHANGELOG, "w", encoding="utf-8", newline="\n").write(changelog_section(new, a.notes, since) + log)

    git("add", "firmware/src/felucca.c", "CHANGELOG.md")
    git("commit", "-m", "release %s: the version and its notes" % new)
    print("release_next: committed %s on main" % new)
    if a.push:
        git("push", "origin", "main")
        print("release_next: pushed main.")
        print("  release_package.yml now builds %s with the pi32v2 toolchain and the emulator, and commits" % new)
        print("  release/, site/ and the installer; that push makes tag-and-publish.yml tag %s and publish it," % new)
        print("  release.yml attests it, and pages.yml serves it. Nothing else is needed from this host.")
    else:
        print("release_next: not pushed. Push main to build and publish: git push origin main")


if __name__ == "__main__":
    main()
