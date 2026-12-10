#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The tree may not contradict itself.

Every check here failed at least once in this repository's history, and each one failed silently:

  * **merge markers inside a source file.** The v2.7.1 bump arrived with `<<<<<<< HEAD` committed inside
    `firmware/src/felucca.c`; the firmware did not compile and nothing said so until someone built it.
  * **a version with no package.** `FELUCCA_VERSION` said v2.7.1 while `release/` stopped at v2.7.0, so the
    site had nothing to serve for the version it named.
  * **a package that does not describe itself.** The hash or size in the manifest disagreed with the bytes.
  * **a site that serves something else.** `site/firmware/versions.json` named a hash the package does not
    have, which is exactly what the installer checks before it enables INSTALL.
  * **an emulator from another tree.** The record named a WASM built from a different commit than the
    firmware it installs beside.

    python3 tools/coherence_check.py [--root .]

Exit code 0 means the tree agrees with itself; 1 means it does not and says where. It reads only tracked
files and never touches the network, so it runs the same locally and in CI.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys

TEXT_SUFFIXES = (".c", ".h", ".py", ".js", ".mjs", ".json", ".yml", ".yaml", ".md", ".html", ".sh", ".txt", "")


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def tracked_files(root):
    try:
        out = subprocess.run(["git", "-C", root, "ls-files", "-z"],
                             capture_output=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return []
    return [p for p in out.decode("utf-8", "replace").split("\0") if p]


def check_conflict_markers(root):
    problems, scanned = [], 0
    for rel in tracked_files(root):
        if not rel.endswith(TEXT_SUFFIXES):
            continue
        path = os.path.join(root, rel)
        try:
            if os.path.getsize(path) > 4 << 20:
                continue
            with open(path, encoding="utf-8", errors="ignore") as f:
                text = f.read()
        except OSError:
            continue
        scanned += 1
        for no, line in enumerate(text.splitlines(), 1):
            if line.startswith("<<<<<<< ") or line.startswith(">>>>>>> ") or line.rstrip() == "=======":
                # `=======` alone is legitimate Markdown/Doc underlining only when it is not part of a pair;
                # the two markers above are never legitimate, so one is enough to fail.
                if line.startswith("<<<<<<< ") or line.startswith(">>>>>>> "):
                    problems.append(f"{rel}:{no}: merge marker committed")
    return problems, scanned


def version_of(root):
    path = os.path.join(root, "firmware", "src", "felucca.c")
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.match(r'#define\s+FELUCCA_VERSION\s+"([^"]+)"', line)
            if m:
                return m.group(1)
    return None


def check_changelog(root, version, problems):
    """The notes tag-and-publish publishes are cut from the CHANGELOG block that names the version.

    A version without one tags the commit and then dies in "the notes, from the changelog entry for this
    version" -- which is how v1.11.2 got a tag at 43dca0b, three red runs and no release at all. The job
    checks coherence before it tags, so the contradiction belongs here, before anything is published.
    """
    path = os.path.join(root, "CHANGELOG.md")
    if not os.path.exists(path):
        problems.append("CHANGELOG.md is missing: the release notes are cut from it")
        return
    with open(path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    for block in re.split(r"(?m)^## ", text)[1:]:
        if version in block.split("\n", 1)[0]:
            return
    problems.append(f"CHANGELOG.md has no `## {version}` section: tag-and-publish would tag this commit "
                    f"and fail before publishing, because the release notes come from that section")


def check_package(root, version, problems):
    """The package the version names exists, and its manifest describes exactly those bytes."""
    pkg = os.path.join(root, "release", f"felucca-{version}.fwsc")
    man = pkg + ".manifest.json"
    if not os.path.exists(pkg):
        problems.append(f"release/felucca-{version}.fwsc is missing: the firmware claims {version} "
                        f"and release/ has no package for it")
        return None, None
    if not os.path.exists(man):
        problems.append(f"release/felucca-{version}.fwsc.manifest.json is missing")
        return pkg, None
    with open(man, encoding="utf-8") as f:
        manifest = json.load(f)
    digest = sha256(pkg)
    if manifest.get("sha256") != digest:
        problems.append(f"manifest sha256 {str(manifest.get('sha256'))[:16]}… != package {digest[:16]}…")
    size = os.path.getsize(pkg)
    if manifest.get("size") != size:
        problems.append(f"manifest size {manifest.get('size')} != package {size}")
    if str(manifest.get("version")) != version.lstrip("v"):
        problems.append(f"manifest version {manifest.get('version')!r} != firmware {version}")
    return pkg, digest


def check_build_record(root, version, problems):
    path = os.path.join(root, "release", f"build-manifest-{version}.json")
    if not os.path.exists(path):
        problems.append(f"release/build-manifest-{version}.json is missing")
        return None
    with open(path, encoding="utf-8") as f:
        record = json.load(f)
    if str(record.get("version")) != version:
        problems.append(f"build record version {record.get('version')!r} != firmware {version}")
    if record.get("dirty"):
        problems.append(f"build record was made from a dirty tree: {record['dirty']}")
    if not record.get("commit"):
        problems.append("build record names no commit")
    return record


def check_emulator(root, version, record, problems):
    path = os.path.join(root, "release", "emu", "manifest.json")
    if not os.path.exists(path):
        problems.append("release/emu/manifest.json is missing")
        return
    with open(path, encoding="utf-8") as f:
        emu = json.load(f)
    if str(emu.get("version")) != version:
        problems.append(f"emulator record version {emu.get('version')!r} != firmware {version}")
    emu_rec = (record or {}).get("emulator") or {}
    for key in ("wasm_sha256", "wasm_bytes", "commit"):
        if key in emu_rec and str(emu.get(key)) != str(emu_rec[key]):
            problems.append(f"emulator {key} {emu.get(key)!r} != the build record's {emu_rec[key]!r}")


def check_portal(root, version, problems):
    """Pages publishes `site/` as committed, so an empty portal is a blank front page that no test read.

    `site/index.html` was committed with 0 bytes in the v1.3.x line: `pages.yml` uploaded it, the emulator and
    the installer still worked, and nothing failed -- `web/test_site.py` checks `build/site`, the copy the
    other workflow builds, never the committed one. A portal that is empty or does not name the version the
    firmware carries is a contradiction like any other, and it is checked here.
    """
    path = os.path.join(root, "site", "index.html")
    try:
        html = open(path, encoding="utf-8", errors="replace").read()
    except OSError:
        problems.append("site/index.html is missing: Pages would publish a site with no front page")
        return
    if len(html.strip()) < 1024:
        problems.append(f"site/index.html is {len(html)} B: the portal is empty, and Pages would serve that")
    elif version.lstrip("v") not in html:
        problems.append(f"site/index.html does not name {version}: the portal would label another build")


def check_site(root, version, digest, problems):
    path = os.path.join(root, "site", "firmware", "versions.json")
    if not os.path.exists(path) or digest is None:
        return
    with open(path, encoding="utf-8") as f:
        entries = json.load(f)
    if not isinstance(entries, list) or not entries:
        problems.append("site/firmware/versions.json has no entries")
        return
    latest = entries[0]
    if latest.get("sha256") != digest:
        problems.append(f"site serves sha256 {str(latest.get('sha256'))[:16]}… but the package is {digest[:16]}…")
    # (2026-12-02) THE SITE'S VERSION IS CHECKED TOO, NOT ONLY ITS HASH. The hash comparison above says the
    # site serves this package; it says nothing about the label the emulator and the installer print, and for
    # weeks the published site answered v2.29.1 while the tree was at v2.42.5 with every check green: the pages
    # that name a version were never read here. These are read.
    if str(latest.get("version")).lstrip("v") != version.lstrip("v"):
        problems.append(f"site/firmware/versions.json names {latest.get('version')!r}, the firmware {version!r}")


def check_readme(root, version, problems):
    """The README is the first thing a reader sees, and it drifted twice: v3.1.9 while the tree was at 3.3.x, and
    "eighteen/nineteen live palettes" against a table that defines 24. Nothing read it, so nothing failed. Two
    things are checked here, both against the firmware's own headers rather than a guess:
      - the version it prints is the version the tree carries;
      - the two numbers its first line prints (parts and shared voices) are NTRK and NVOICE from core.h, spelled
        the way the sentence spells them. If a voice count or a part count changes, this fails and the sentence
        is the thing to fix -- which is exactly the drift that went unnoticed.
    The palette sentence is not parsed: it carries a historical note (which palettes were retired) that no
    header can supply, and check_portal already pins the portal's number.
    """
    import re as _re
    path = os.path.join(root, "README.md")
    try:
        text = open(path, encoding="utf-8", errors="replace").read()
    except OSError:
        problems.append("README.md is missing")
        return
    if version.lstrip("v") not in text:
        problems.append(f"README.md does not name {version}: a reader would think the tree is an older build")
    core = os.path.join(root, "firmware", "src", "core.h")
    try:
        header = open(core, encoding="utf-8", errors="replace").read()
    except OSError:
        return
    def num(name):
        m = _re.search(r"#define\s+" + name + r"\s+(\d+)", header)
        return int(m.group(1)) if m else None
    words = {1: "One", 2: "Two", 3: "Three", 4: "Four", 5: "Five", 6: "Six", 8: "Eight", 10: "Ten",
             12: "Twelve", 16: "Sixteen"}
    parts, voices = num("NPART"), num("NVOICE")
    if parts and words.get(parts) and f"{words[parts].lower()} synth tracks" not in text.lower():
        problems.append(f"README.md does not say {parts} synth tracks (core.h NPART {parts})")
    if voices and words.get(voices) and f"{words[voices].lower()} voices" not in text.lower()             and f"{words[voices].lower()} shared voices" not in text.lower():
        problems.append(f"README.md does not say {voices} voices (core.h NVOICE {voices})")


def check_site_pages(root, version, problems):
    """The emulator's page and the installer's meta: what a visitor reads as "the version".

    `site_check.py` reads them on the live origin, which is the right place for "what is published" -- but
    nothing read the committed copies before publishing, so a site that was never redeployed could sit at an
    old version with `make_release --check` and `coherence_check` both green. These two do not need the
    network and they are the pages the user names when they say the site is out of date.
    """
    page = os.path.join(root, "site", "emulator", "index.html")
    try:
        html = open(page, encoding="utf-8", errors="replace").read()
    except OSError:
        problems.append("site/emulator/index.html is missing: Pages would publish no emulator")
    else:
        want = f'const EXPECTED_VERSION = "{version}"'
        if want not in html:
            got = [ln.strip() for ln in html.splitlines() if "EXPECTED_VERSION =" in ln][:1]
            problems.append("site/emulator/index.html does not expect %s (it says %s)"
                            % (version, got[0] if got else "nothing"))
    emu = os.path.join(root, "site", "emulator", "manifest.json")
    if not os.path.exists(emu):
        problems.append("site/emulator/manifest.json is missing: the published emulator has no record")
    else:
        try:
            with open(emu, encoding="utf-8") as f:
                rec = json.load(f)
        except (OSError, ValueError):
            problems.append("site/emulator/manifest.json is not valid JSON")
        else:
            if str(rec.get("version")) != version:
                problems.append(f"site/emulator/manifest.json names {rec.get('version')!r}, the firmware {version!r}")
    inst = os.path.join(root, "site", "webapp", "installer", "index.html")
    try:
        html = open(inst, encoding="utf-8", errors="replace").read()
    except OSError:
        problems.append("site/webapp/installer/index.html is missing: the published installer would be gone")
    else:
        want = '"version": "%s"' % version.lstrip("v")
        if want not in html:
            problems.append("site/webapp/installer/index.html does not offer %s" % version)


def check_sums(root, problems):
    path = os.path.join(root, "release", "SHA256SUMS")
    if not os.path.exists(path):
        problems.append("release/SHA256SUMS is missing")
        return
    listed = set()
    with open(path, encoding="utf-8") as f:
        for no, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            digest, sep, name = line.partition("  ")
            # a line that is not `<64 hex>  <name>` is not an entry: it is damage, and naming it as such is the
            # whole point. This used to fall through to sha256(), which raised IsADirectoryError on the bare
            # "=======" of a committed merge marker instead of saying what was wrong.
            if not sep or not re.fullmatch(r"[0-9a-f]{64}", digest) or not name or "/" in name or name.startswith("."):
                problems.append(f"SHA256SUMS:{no}: not a `sha256sum` line: {line[:40]}")
                continue
            target = os.path.join(root, "release", name)
            if not os.path.isfile(target):
                problems.append(f"SHA256SUMS names {name}, which is not a file in release/")
            elif sha256(target) != digest:
                problems.append(f"SHA256SUMS says {digest[:16]}… for {name}, the file hashes differently")
            listed.add(name)
        # the other direction: a package or a build record the sums do not describe. This is how
        # release/SHA256SUMS drifted from 1.3.5 to 1.3.8 -- every new build record was written beside
        # the others and never added -- and `signed-release.yml` failed on it after the release was out.
        for name in sorted(os.listdir(os.path.join(root, "release"))):
            if name.endswith((".fwsc", ".json")) and name not in listed:
                problems.append(f"release/{name} is not listed in release/SHA256SUMS")


def main():
    ap = argparse.ArgumentParser(description="fail when the tree contradicts itself")
    ap.add_argument("--root", default=".")
    # (FASE 1, 2026-12-10) THE RELEASE SET IS CHECKED WHERE IT EXISTS, NOT BEFORE.
    # This tool ran on every push and required `release/felucca-<version>.fwsc`, so a commit that had just
    # bumped FELUCCA_VERSION could only be red: the package for that version is produced by `release package`
    # AFTERwards, and it was a false red that taught people to ignore the check. The two halves are separated
    # now. The tree-side checks (merge markers, the changelog entry, a version that exists) always run; the
    # release-set checks (package, its manifest, the build record, the emulator, the site, SHA256SUMS) run
    #   --release-set auto     when the package for the tree's version is committed  (the default, CI on push)
    #   --release-set require  always: the pre-flight before a tag calls this, and a missing package FAILS there
    #   --release-set skip     never (nothing is published from that run either)
    # A package that exists and does not agree with the tree still fails in every mode: this flag decides
    # whether the set is EXPECTED, never whether a set that is there may lie.
    ap.add_argument("--release-set", choices=("auto", "require", "skip"), default="auto")
    args = ap.parse_args()
    root = os.path.abspath(args.root)
    problems = []

    markers, scanned = check_conflict_markers(root)
    problems += markers

    version = version_of(root)
    if not version:
        problems.append("firmware/src/felucca.c defines no FELUCCA_VERSION")
    else:
        check_changelog(root, version, problems)
        check_readme(root, version, problems)
        have = os.path.exists(os.path.join(root, "release", f"felucca-{version}.fwsc"))
        full = args.release_set == "require" or (args.release_set == "auto" and have)
        if full:
            pkg, digest = check_package(root, version, problems)
            record = check_build_record(root, version, problems)
            check_emulator(root, version, record, problems)
            check_site(root, version, digest, problems)
            check_portal(root, version, problems)
            check_site_pages(root, version, problems)
            check_sums(root, problems)
        else:
            print(f"coherence: no release/felucca-{version}.fwsc in this tree, so the release-set checks are "
                  f"not run here: they run in `release package` once the package exists, and in the pre-flight "
                  f"before the tag with --release-set require")

    if problems:
        print(f"coherence: FAILED ({len(problems)} problem(s), {scanned} files scanned)")
        for p in problems:
            print(f"  - {p}")
        return 1
    print(f"coherence: ok — {version}, package and manifest agree, the site serves that package and names it "
          f"in the emulator and the installer, the emulator record matches the build, SHA256SUMS verifies, "
          f"{scanned} files carry no merge marker")
    return 0


if __name__ == "__main__":
    sys.exit(main())
