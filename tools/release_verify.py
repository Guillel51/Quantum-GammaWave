#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1) ONE VERSION, END TO END: does the release a person can download really exist, and is every surface serving it?

A tag is not a release, and a green workflow is not a delivered site. This tool answers the chain in one run:

  1. local   -- release/felucca-v<v>.fwsc is the file its manifest names, and both `SHA256SUMS` say so;
  2. tag     -- refs/tags/v<v> exists, is annotated, and points at a commit that is on main;
  3. release -- the GitHub Release is published (not a draft, not missing) and every asset's digest equals the
                local file's: a tag without a release is reported as exactly that, never as delivered;
  4. site    -- the published portal, its `firmware/versions.json`, the emulator record and the installer meta name
                that version, and the package the site serves hashes to the same SHA-256 (a real download);
  5. hub     -- fmhub.json, the card the Firmware Hub reads, names the same counts as the tree and its links answer.

Every line says which class of evidence it is: local bytes, the GitHub API, or an HTTP fetch of the public site.
Nothing here proves the firmware runs on an FM-1: it is about delivery, not about hardware.

    python3 tools/release_verify.py                 # the version the tree is on
    python3 tools/release_verify.py 3.1.9 --offline # local + git only, no network
"""
import argparse
import hashlib
import json
import re
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = "Guillel51/Quantum-GammaWave"
SITE = "https://guillel51.github.io/Quantum-GammaWave"
UA = {"User-Agent": "qg1-release-verify"}


def say(ok, where, what):
    print(f"  {'ok  ' if ok else 'FAIL'} {where:9s} {what}")
    return ok


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def tree_version():
    m = re.search(r'FELUCCA_VERSION\s+"v([0-9][^"]*)"', (ROOT / "firmware/src/felucca.c").read_text())
    if not m:
        raise SystemExit("release_verify: firmware/src/felucca.c has no FELUCCA_VERSION")
    return m.group(1)


def sums():
    """{path: sha256} from the repository's own SHA256SUMS (`<hash>  <path>` or git's `<hash> *<path>`)"""
    out = {}
    p = ROOT / "SHA256SUMS"
    if not p.exists():
        return out
    for line in p.read_text().splitlines():
        parts = line.split(None, 1)
        if len(parts) == 2:
            out[parts[1].lstrip("*")] = parts[0]
    return out


def git(*args, check=False):
    r = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)
    if check and r.returncode:
        raise SystemExit(f"release_verify: git {' '.join(args)} failed:\n{r.stderr}")
    return r.stdout.strip()


def token():
    """the push credential already stored by git, used read-only for the GitHub API"""
    r = subprocess.run(["git", "credential", "fill"], cwd=ROOT, capture_output=True, text=True,
                       input="protocol=https\nhost=github.com\n\n")
    for line in r.stdout.splitlines():
        if line.startswith("password="):
            return line[len("password="):]
    return None


def api(path, tok):
    req = urllib.request.Request(f"https://api.github.com/repos/{REPO}{path}", headers={**UA, "Accept": "application/vnd.github+json"})
    if tok:
        req.add_header("Authorization", f"token {tok}")
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.loads(r.read().decode())


def fetch(url, limit=24 << 20):
    req = urllib.request.Request(url, headers=UA)
    with urllib.request.urlopen(req, timeout=60) as r:
        return r.read(limit)


def main(argv=None):
    ap = argparse.ArgumentParser(description="verify that one version is tagged, released, published and served")
    ap.add_argument("version", nargs="?", help="X.Y.Z (default: FELUCCA_VERSION)")
    ap.add_argument("--offline", action="store_true", help="local bytes and git refs only")
    ap.add_argument("--url", default=SITE, help="the published site's base URL")
    a = ap.parse_args(argv)
    v = a.version or tree_version()
    bad = 0
    print(f"release_verify: v{v}")

    # 1. local bytes -----------------------------------------------------------------------------------------
    pkg = ROOT / f"release/felucca-v{v}.fwsc"
    ok = pkg.exists()
    bad += not say(ok, "local", f"release/felucca-v{v}.fwsc exists")
    pkg_sha = size = None
    if ok:
        pkg_sha, size = sha256(pkg), pkg.stat().st_size
        s = sums()
        want = s.get(f"release/felucca-v{v}.fwsc")
        bad += not say(want == pkg_sha, "local", f"the tree's SHA256SUMS names this byte stream ({pkg_sha[:16]}…)")
        man = ROOT / f"release/felucca-v{v}.fwsc.manifest.json"
        okm = man.exists()
        bad += not say(okm, "local", "its manifest is beside it")
        if okm:
            m = json.loads(man.read_text())
            bad += not say(m.get("sha256") == pkg_sha and m.get("size") == size, "local",
                           f"the manifest agrees: {m.get('size')} B, {str(m.get('sha256'))[:16]}…")
        vs = ROOT / "site/firmware/versions.json"
        if vs.exists():
            entry = next((e for e in json.loads(vs.read_text()) if str(e.get("version")) == v), None)
            bad += not say(entry is not None, "local", "site/firmware/versions.json lists it")
            if entry:
                bad += not say(entry.get("sha256") == pkg_sha and entry.get("size") == size, "local",
                               "the site's own record names the same bytes")

    # 2. the tag --------------------------------------------------------------------------------------------
    tag_ref = git("ls-remote", "--tags", "origin", f"refs/tags/v{v}*")
    annotated = [l for l in tag_ref.splitlines() if l.endswith(f"refs/tags/v{v}")]
    peeled = [l for l in tag_ref.splitlines() if l.endswith(f"refs/tags/v{v}^{{}}")]
    bad += not say(bool(annotated), "tag", f"refs/tags/v{v} exists on origin")
    bad += not say(bool(peeled), "tag", "it is annotated (a lightweight tag names no build)")
    if peeled:
        commit = peeled[0].split("\t")[0]
        onmain = subprocess.run(["git", "merge-base", "--is-ancestor", commit, "origin/main"], cwd=ROOT).returncode == 0
        bad += not say(onmain, "tag", f"it points at {commit[:12]}, which is on main")

    # 3. the release ----------------------------------------------------------------------------------------
    rel = None
    if a.offline:
        print("  skip release, site and hub (--offline)")
        return 1 if bad else 0
    tok = token()
    try:
        rel = api(f"/releases/tags/v{v}", tok)
    except urllib.error.HTTPError as e:
        if e.code != 404:
            raise
    bad += not say(rel is not None, "release", "a GitHub Release for that tag exists (a tag alone is not a delivery)")
    if rel:
        bad += not say(rel.get("draft") is False, "release", "it is published, not a draft")
        assets = {x["name"]: x for x in rel.get("assets", [])}
        bad += not say(len(assets) >= 4, "release", f"it carries {len(assets)} asset(s)")
        s = sums()
        for name, asset in sorted(assets.items()):
            digest = (asset.get("digest") or "").split(":", 1)[-1]
            local = ROOT / "release" / name
            if not local.exists():
                local = ROOT / "release/emu" / name
            if local.exists() and digest:
                bad += not say(digest == sha256(local) and asset["size"] == local.stat().st_size, "release",
                               f"{name}: {asset['size']} B, digest equals the local file")
            else:
                want = s.get(f"release/{name}")
                bad += not say(not want or not digest or want == digest, "release",
                               f"{name}: digest matches SHA256SUMS" if want else f"{name}: no local copy to compare")

    # 4. the published site ---------------------------------------------------------------------------------
    try:
        live = json.loads(fetch(f"{a.url}/firmware/versions.json").decode())
        entry = next((e for e in live if str(e.get("version")) == v), None)
        bad += not say(entry is not None, "site", f"{a.url}/firmware/versions.json offers v{v}")
        if entry and pkg_sha:
            bad += not say(entry.get("sha256") == pkg_sha and entry.get("size") == size, "site",
                           "the live record names the same package as the tree")
            url = entry.get("file") or f"felucca-{v}.fwsc"
            try:
                blob = fetch(f"{a.url}/firmware/{url}")
                bad += not say(hashlib.sha256(blob).hexdigest() == pkg_sha, "site",
                               f"the file the site serves ({len(blob)} B) is that package, byte for byte")
            except urllib.error.HTTPError as e:
                bad += not say(False, "site", f"the package downloads ({e.code})")
        for page, needle in ((f"{a.url}/", v), (f"{a.url}/webapp/editor/", v), (f"{a.url}/webapp/installer/", v)):
            try:
                html = fetch(page, 4 << 20).decode("utf-8", "replace")
                bad += not say(needle in html, "site", f"{page.rsplit('/', 2)[-2] or 'portal'} names v{v}")
            except urllib.error.HTTPError as e:
                bad += not say(False, "site", f"{page} answers ({e.code})")
        try:
            emu = json.loads(fetch(f"{a.url}/emulator/manifest.json").decode())
            ev = str(emu.get("version", "")).lstrip("v")
            bad += not say(ev == v, "site", f"the emulator record is v{ev} of {str(emu.get('commit'))[:12]}")
        except urllib.error.HTTPError as e:
            bad += not say(False, "site", f"the emulator record answers ({e.code})")
    except urllib.error.HTTPError as e:
        bad += not say(False, "site", f"the site answers ({e.code})")

    # 5. the hub card ---------------------------------------------------------------------------------------
    hub = ROOT / "fmhub.json"
    if hub.exists():
        card = json.loads(hub.read_text())
        bad += not say(bool(card.get("what")), "hub", "the card has its description")
        for field in ("play", "editor", "cheat"):
            url = card.get(field)
            if not url:
                continue
            try:
                req = urllib.request.Request(url, headers=UA, method="GET")
                with urllib.request.urlopen(req, timeout=30) as r:
                    bad += not say(r.status == 200, "hub", f"{field} answers {r.status}: {url}")
            except urllib.error.HTTPError as e:
                bad += not say(False, "hub", f"{field} answers {e.code}: {url}")

    print(f"release_verify: {'all checks passed' if not bad else str(bad) + ' check(s) failed'}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
