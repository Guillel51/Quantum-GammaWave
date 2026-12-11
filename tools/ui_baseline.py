#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The UI pixel baseline: who made it, for which commit, and whether it may change.

`tests/ui_pixels.txt` is 7 505 SHA-256 prefixes of frames drawn by the host suite. It is NOT portable: the
same source on llvm-mingw/Windows paints 518 of those frames one shade apart from ubuntu-24.04, because the
sweep blends text in floating point. Re-basing it on a laptop therefore writes a file CI then fails on -- the
red that kept v3.3.44 and v3.3.45 unshipped while the local tree was green.

Two things live here:

  1. `tests/ui_pixels.meta.json`, beside the list: the commit the frames were drawn at, the run that drew them,
     the runner's image, the sweep's version, the frame count and the list's own SHA-256. A list without a
     sidecar, or with one that does not describe it, is a baseline nobody can trace back to a commit.

  2. The rules that decide whether a NEW list may replace the tracked one:

     - its names must be the tracked ones (same frames, no renames): added frames are the sweep drawing more,
       and are allowed only with --add;
     - no duplicate name, every hash 16 lowercase hex, sorted by name;
     - the `# vX` header must be the sweep's SWEEP_VERSION, never the firmware's;
     - a change of more than MASS_LIMIT of the frames is a mass move, not a edit, and stops unless
       --accept-mass says so, because that ratio is what a broken palette or a dropped glyph looks like.
       Hiding a regression behind --update is exactly what this refuses to do.

  ui_baseline.py verify [LIST]                 # the tracked list is complete, sorted, unique and described
  ui_baseline.py compare NEWLIST [--accept-mass] [--add]
  ui_baseline.py stamp LIST --run RUN_ID --commit SHA [--note "..."]
  ui_baseline.py fetch [--wait 45]             # dispatch `host tests`, take tests/ui_pixels.txt from the run
"""
import argparse
import hashlib
import io
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"
LIST = TESTS / "ui_pixels.txt"
META = TESTS / "ui_pixels.meta.json"
MASS_LIMIT = 0.20            # more than a fifth of the frames moving at once is a mass change, not an edit


def sweep_version():
    sys.path.insert(0, str(TESTS))
    import ui_pixels
    return ui_pixels.SWEEP_VERSION


def read_list(path):
    """(header, [(name, hash)]), or SystemExit with the line that is wrong."""
    text = path.read_text(encoding="utf-8").splitlines()
    header, rows, seen = None, [], set()
    for n, line in enumerate(text, 1):
        s = line.strip()
        if not s:
            continue
        if s.startswith("#"):
            if header is not None:
                raise SystemExit(f"ui_baseline: {path}:{n}: a second header line")
            header = s
            continue
        m = re.fullmatch(r"(\S+\.ppm) ([0-9a-f]{16})", s)
        if not m:
            raise SystemExit(f"ui_baseline: {path}:{n}: not `NAME.ppm <16 hex>`: {s!r}")
        if m.group(1) in seen:
            raise SystemExit(f"ui_baseline: {path}:{n}: {m.group(1)} twice")
        seen.add(m.group(1))
        rows.append((m.group(1), m.group(2)))
    if header is None:
        raise SystemExit(f"ui_baseline: {path}: no `# vX` header")
    return header, rows


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify():
    header, rows = read_list(LIST)
    want = sweep_version()
    if header != f"# {want}":
        raise SystemExit(f"ui_baseline: the list says {header!r}, the sweep draws {want!r} "
                         f"(a list drawn for another renderer cannot describe this one)")
    names = [r[0] for r in rows]
    if names != sorted(names):
        raise SystemExit("ui_baseline: the list is not sorted by name")
    if not META.exists():
        raise SystemExit("ui_baseline: tests/ui_pixels.meta.json is missing: the list has no commit, run or runner")
    meta = json.loads(META.read_text())
    problems = []
    if meta.get("frames") != len(rows):
        problems.append(f"frames: meta {meta.get('frames')} vs list {len(rows)}")
    if meta.get("sha256") != digest(LIST):
        problems.append(f"sha256: meta {meta.get('sha256')} vs list {digest(LIST)}")
    if meta.get("sweep") != want:
        problems.append(f"sweep: meta {meta.get('sweep')} vs {want}")
    if not re.fullmatch(r"[0-9a-f]{7,40}", str(meta.get("commit", ""))):
        problems.append(f"commit: {meta.get('commit')!r} is not a sha")
    if not meta.get("runner"):
        problems.append("runner: empty (the baseline must name the image that drew it)")
    if problems:
        raise SystemExit("ui_baseline: the sidecar does not describe the list:\n  " + "\n  ".join(problems))
    print(f"ui_baseline: ok -- {len(rows)} frames, {meta['sweep']}, commit {meta['commit'][:8]}, "
          f"run {meta.get('run')}, runner {meta['runner']}")


def compare(new_path, accept_mass, allow_add):
    want = sweep_version()
    head, old = read_list(LIST)
    new_head, new = read_list(new_path)
    if new_head != f"# {want}":
        raise SystemExit(f"ui_baseline: the new list says {new_head!r}, this sweep draws {want!r}: a list drawn by "
                         f"another renderer cannot replace this one")
    om, nm = dict(old), dict(new)
    gone = sorted(set(om) - set(nm))
    added = sorted(set(nm) - set(om))
    changed = sorted(n for n in (set(om) & set(nm)) if om[n] != nm[n])
    if gone:
        raise SystemExit(f"ui_baseline: {len(gone)} frame(s) the tracked list has and the sweep no longer draws: "
                         f"{', '.join(gone[:6])}{' ...' if len(gone) > 6 else ''} -- a lost frame is the sweep "
                         f"stopping early or a palette renamed, never an edit")
    if added and not allow_add:
        raise SystemExit(f"ui_baseline: {len(added)} new frame(s) ({', '.join(added[:6])}): the sweep draws more "
                         f"than the baseline; pass --add to accept them with the change that added the screens")
    ratio = len(changed) / max(len(old), 1)
    print(f"ui_baseline: {len(changed)} changed, {len(gone)} gone, {len(added)} new of {len(old)} "
          f"({ratio * 100:.1f} %)")
    if ratio > MASS_LIMIT and not accept_mass:
        raise SystemExit(f"ui_baseline: {ratio * 100:.0f} % of the frames moved at once (limit {MASS_LIMIT * 100:.0f} %)."
                         f" That is what a broken palette, a dropped glyph or a shifted layout looks like, so the "
                         f"list is NOT replaced. Look at the frames first; --accept-mass is for the change that "
                         f"really moves them all (a footer, a palette) and says so in the commit")
    return len(changed)


def stamp(list_path, run, commit, note=None, runner="ubuntu-24.04"):
    header, rows = read_list(list_path)
    meta = {
        "list": "tests/ui_pixels.txt",
        "sweep": header.lstrip("# ").strip(),
        "frames": len(rows),
        "sha256": digest(list_path),
        "commit": commit,
        "run": run,
        "runner": runner,
        "note": note or "",
    }
    META.write_text(json.dumps(meta, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"ui_baseline: stamped {meta['frames']} frames at {commit[:8]} (run {run})")


# --- the runner's copy, which is the only authoritative one -----------------------------------------------

class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def gh(path, token, repo, data=None, raw=False):
    req = urllib.request.Request(f"https://api.github.com/repos/{repo}{path}",
                                 method="POST" if data is not None else "GET")
    req.add_header("Authorization", f"Bearer {token}")
    req.add_header("Accept", "application/vnd.github+json")
    body = None
    if data is not None:
        body = json.dumps(data).encode()
        req.add_header("Content-Type", "application/json")
    if raw:
        # an artifact is a 302 to a pre-signed URL that rejects our Authorization header (401), so the
        # redirect is read here and followed without it -- the same thing tools/ci_loop.py does.
        try:
            with urllib.request.build_opener(_NoRedirect).open(req) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code not in (301, 302, 303, 307, 308):
                raise
            location = e.headers.get("Location")
        with urllib.request.urlopen(location) as r:
            return r.read()
    with urllib.request.urlopen(req, body) as r:
        return json.loads(r.read() or b"{}")


def fetch(token, repo, minutes):
    head = gh("/commits/main", token, repo)["sha"]
    before = {r["id"] for r in gh("/actions/workflows/c-cpp.yml/runs?per_page=5", token, repo)["workflow_runs"]}
    gh("/actions/workflows/c-cpp.yml/dispatches", token, repo, {"ref": "main", "inputs": {"pixels": "keep"}})
    print(f"ui_baseline: dispatched the host tests on {head[:8]}; it draws every frame on {ROOT.name and 'ubuntu-24.04'}")
    run = None
    for _ in range(int(minutes * 6)):
        time.sleep(10)
        for r in gh("/actions/workflows/c-cpp.yml/runs?per_page=5", token, repo)["workflow_runs"]:
            if r["id"] not in before:
                run = r
                break
        if run and run["status"] == "completed":
            break
    if not run:
        raise SystemExit("ui_baseline: the dispatch never appeared")
    if run["head_sha"] != head:
        raise SystemExit(f"ui_baseline: the run is on {run['head_sha'][:8]}, main is {head[:8]}: not this code")
    arts = gh(f"/actions/runs/{run['id']}/artifacts", token, repo).get("artifacts", [])
    art = next((a for a in arts if a["name"] == "ui-pixels"), None)
    if not art:
        raise SystemExit(f"ui_baseline: run {run['id']} ({run.get('conclusion')}) uploaded no ui-pixels artifact")
    z = zipfile.ZipFile(io.BytesIO(gh(art["archive_download_url"].split(f"repos/{repo}")[-1], token, repo, raw=True)))
    # the upload step flattens the path: the archive holds `ui_pixels.txt`, not `tests/ui_pixels.txt`
    name = "ui_pixels.txt" if "ui_pixels.txt" in z.namelist() else "tests/ui_pixels.txt"
    return run, z.read(name)


def main():
    ap = argparse.ArgumentParser(description="the UI pixel baseline: verify, compare, stamp, fetch")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("verify")
    c = sub.add_parser("compare")
    c.add_argument("list")
    c.add_argument("--accept-mass", action="store_true")
    c.add_argument("--add", action="store_true")
    s = sub.add_parser("stamp")
    s.add_argument("list")
    s.add_argument("--run", required=True)
    s.add_argument("--commit", required=True)
    s.add_argument("--note")
    f = sub.add_parser("fetch")
    f.add_argument("--wait", type=int, default=45, help="minutes to wait for the runner")
    f.add_argument("--repo", default=os.environ.get("QG_REPO", "Guillel51/Quantum-GammaWave"))
    f.add_argument("--write", action="store_true", help="write tests/ui_pixels.txt and its sidecar")
    f.add_argument("--accept-mass", action="store_true", help="the change really moves every frame (a footer, a palette)")
    a = ap.parse_args()

    if a.cmd == "verify":
        verify()
    elif a.cmd == "compare":
        compare(Path(a.list), a.accept_mass, a.add)
    elif a.cmd == "stamp":
        stamp(Path(a.list), a.run, a.commit, a.note)
    elif a.cmd == "fetch":
        token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")
        if not token:
            raise SystemExit("ui_baseline: fetch needs GH_TOKEN or GITHUB_TOKEN")
        run, data = fetch(token, a.repo, a.wait)
        tmp = ROOT / "build" / "ui_pixels.runner.txt"
        tmp.parent.mkdir(exist_ok=True)
        tmp.write_bytes(data)
        compare(tmp, a.accept_mass, True)
        if a.write:
            LIST.write_bytes(data)
            stamp(LIST, run["id"], run["head_sha"], f"drawn by {run['name']} on {run['created_at']}")
            verify()
        else:
            print(f"ui_baseline: the runner's list is {tmp}; pass --write to adopt it")


if __name__ == "__main__":
    main()
