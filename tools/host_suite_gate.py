#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The host suite gate: no package is committed and nothing is tagged until the tests of that tree are green.

AGENTS.md §4 says a build is not a test. The two publishing workflows built on that gap: `release package`
committed a package for any tree it could compile, and `tag and publish` published whatever package was
committed, with no evidence that `host tests` (`.github/workflows/c-cpp.yml`, job `host`, the suite in
tests/run_tests.sh) had passed for that commit. A red suite therefore shipped, as long as the artifact built.

The chain, and why it cannot loop:

  1. `release package` builds the release set, then waits (bounded) for the `host tests` run of the commit it
     checked out -- the code commit -- and records its run id and conclusion in `release/host-suite.json`,
     committed with the package.
  2. `tag and publish` never waits for a run of its own commit: the release set is pushed with GITHUB_TOKEN,
     and a push with that token starts no workflow, so such a run would never exist and the wait could only
     time out. It reads the record, asks the API again that the named run really finished green for that
     exact SHA, and then requires that the release commit differs from the recorded commit only in the paths
     the release sync writes. Same sources, same tests, one extra generated commit: no cycle.

  `host tests` needs nothing from either publishing workflow (NO_PACKAGE=1), so the dependency runs one way.

Usage:
  host_suite_gate.py wait   --commit SHA [--record release/host-suite.json] [--max-minutes 50]
  host_suite_gate.py verify --record release/host-suite.json [--manifest release/build-manifest-vX.Y.Z.json]
                            [--guard-diff] [--print-chain]
  host_suite_gate.py status --commit SHA            # what the API says now, no gate

The API is read, never written. A token is used when GH_TOKEN or GITHUB_TOKEN is set (a public repository
needs none); the repository comes from --repo, GITHUB_REPOSITORY, or `git remote get-url origin`.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request

WORKFLOW = "c-cpp.yml"
WORKFLOW_NAME = "host tests"
JOB = "host"
SCHEMA = "qg1-host-suite-1"
# The paths the release set is made of (`make_release.py --sync` and the build write these, nothing else).
# A commit that adds the package may not touch a source under any other one.
# README.md is in the set because `make_release.py --sync` rewrites its version token, so the release
# commit always carries it: on 2026-12-20 it was the one file outside this list and the gate refused the
# tag of v3.5.3 that the package commit itself had produced.
RELEASE_PATHS = ("release/", "site/", "build/", "docs/", "CHANGELOG.md", "README.md", "SHA256SUMS")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


# --------------------------------------------------------------- the chain as text ---
def chain_lines():
    return [
        "push to main (or a branch with release_package dispatched)",
        "  |",
        "  +-- host tests (c-cpp.yml, job host: NO_PACKAGE=1 sh tests/run_tests.sh)   ~37 min",
        "  |     the only producer of the evidence this gate reads",
        "  |",
        "  +-- release package",
        "        1. the version the firmware carries",
        "        2. skip? the package for that version is already in the tree -> build nothing",
        "        3. toolchain, AC79 SDK, build.sh --release, emulator, make_release --sync/--check,",
        "           coherence_check, web/test_site          (30-40 min; runs beside host tests)",
        "        4. >>> host suite gate: wait for the run of THIS commit, bounded  ---> red or absent = stop",
        "        5. release/host-suite.json written into the release set",
        "        6. git add -A; commit \"release: ...\"; push with GITHUB_TOKEN  (starts no workflow)",
        "        7. dispatch tag-and-publish at main",
        "  |",
        "  +-- tag and publish (dispatched, or a push to main)",
        "        1. the version the firmware carries",
        "        2. release_gate.py (a 3.x release needs the owner's approval)",
        "        3. >>> host suite gate: verify release/host-suite.json",
        "                 a. the API still says that run id: completed/success",
        "                 b. head_sha of that run == the recorded commit",
        "                 c. the build manifest's commit == the recorded commit",
        "                 d. git diff recorded-commit..HEAD touches only",
        "                    release/ site/ build/ docs/ CHANGELOG.md README.md SHA256SUMS",
        "               ---> any of a-d fails = nothing is tagged, nothing is published",
        "        4. the package verifies (fm1_sign), coherence, make_release --check, web/test_site",
        "        5. tag, notes, attest, gh release create, asset check",
        "        6. dispatch release.yml for the tag (the attested build)",
        "",
        "An already tagged and released version is reported and skips step 3: nothing is published for the",
        "first time, so a re-run of an old version is not blocked by a record that did not exist then.",
    ]


# ------------------------------------------------------------------------- git ---
def git(*args, cwd=ROOT):
    out = subprocess.run(["git"] + list(args), cwd=cwd, capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("host_suite_gate: git %s failed: %s" % (" ".join(args), out.stderr.strip()))
    return out.stdout.strip()


def repo_slug(explicit):
    if explicit:
        return explicit
    if os.environ.get("GITHUB_REPOSITORY"):
        return os.environ["GITHUB_REPOSITORY"]
    url = git("remote", "get-url", "origin")
    m = re.search(r"github\.com[:/]([^/]+/[^/.]+)", url)
    if not m:
        raise SystemExit("host_suite_gate: cannot tell the repository from %r; pass --repo owner/name" % url)
    return m.group(1)


# ------------------------------------------------------------------------- api ---
def api_get(path, slug, timeout=30):
    url = "https://api.github.com/repos/%s%s" % (slug, path)
    req = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json",
                                               "User-Agent": "qg1-host-suite-gate"})
    token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN")
    if token:
        req.add_header("Authorization", "Bearer " + token)
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.loads(r.read().decode("utf-8"))


def runs_for(sha, slug):
    d = api_get("/actions/workflows/%s/runs?head_sha=%s&per_page=50" % (WORKFLOW, sha), slug)
    return d.get("workflow_runs", [])


def run_by_id(run_id, slug):
    return api_get("/actions/runs/%d" % int(run_id), slug)


# -------------------------------------------------------------- pure decisions ---
def pick_run(runs, sha):
    """(state, run) for one commit: 'running', 'green', 'red', or 'missing'.

    A cancelled run (a newer push to the same branch cancelled it, concurrency on host-${{ github.ref }}) is
    neither evidence nor a failure: it says the tree was never finished being tested. It is reported as
    'running' while another run of the same commit may still finish, and as 'missing' once none is left.
    """
    mine = [r for r in runs if r.get("head_sha") == sha]
    if not mine:
        return "missing", None
    for r in mine:
        if r.get("status") != "completed":
            return "running", r
    green = [r for r in mine if r.get("conclusion") == "success"]
    if green:
        return "green", max(green, key=lambda r: r.get("id", 0))
    failed = [r for r in mine if r.get("conclusion") not in ("cancelled", "skipped", None)]
    if failed:
        return "red", max(failed, key=lambda r: r.get("id", 0))
    return "missing", None


def guard_violations(paths):
    """The paths a release commit may touch, given the commit whose suite was green."""
    bad = []
    for p in paths:
        p = p.strip()
        if not p:
            continue
        if not any(p == a or p.startswith(a) for a in RELEASE_PATHS):
            bad.append(p)
    return bad


def record_from(run, sha):
    return {
        "schema": SCHEMA,
        "commit": sha,
        "workflow": WORKFLOW,
        "name": WORKFLOW_NAME,
        "job": JOB,
        "run_id": run.get("id"),
        "run_url": run.get("html_url"),
        "conclusion": run.get("conclusion"),
        "head_branch": run.get("head_branch"),
        "event": run.get("event"),
    }


# ------------------------------------------------------------------- commands ---
def say(msg):
    print("host suite gate: " + msg, flush=True)


def cmd_status(a):
    slug = repo_slug(a.repo)
    state, run = pick_run(runs_for(a.commit, slug), a.commit)
    say("commit %s is %s%s" % (a.commit[:12], state, "" if not run else " (run %s: %s)" % (run["id"], run.get("html_url"))))
    return 0 if state == "green" else 1


def cmd_wait(a):
    slug = repo_slug(a.repo)
    deadline = time.time() + a.max_minutes * 60
    said = set()
    while True:
        state, run = pick_run(runs_for(a.commit, slug), a.commit)
        if state == "green":
            rec = record_from(run, a.commit)
            if a.record:
                path = a.record if os.path.isabs(a.record) else os.path.join(ROOT, a.record)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    json.dump(rec, f, indent=1, sort_keys=True)
                    f.write("\n")
            say("commit %s is green: %s" % (a.commit[:12], rec["run_url"]))
            say("%s  (goes into the release set)" % a.record if a.record else "not recorded")
            return 0
        if state == "red":
            say("commit %s FAILED the host suite: %s" % (a.commit[:12], run.get("html_url")))
            say("nothing is committed, nothing is tagged, nothing is published")
            return 1
        if state == "missing" and time.time() > deadline and not a.record:
            say("commit %s has no %s run" % (a.commit[:12], WORKFLOW_NAME))
            return 1
        if state == "missing":
            if "m" not in said:            # a fresh push can take a few seconds to register its run
                say("commit %s: no %s run yet, waiting" % (a.commit[:12], WORKFLOW_NAME))
                said.add("m")
        elif "w" not in said:
            say("commit %s: %s run %s in progress, waiting (at most %d min)"
                % (a.commit[:12], WORKFLOW_NAME, run["id"], a.max_minutes))
            said.add("w")
        if time.time() > deadline:
            if state == "running":
                say("commit %s: %s run %s did not finish within %d min: %s"
                    % (a.commit[:12], WORKFLOW_NAME, run["id"], a.max_minutes, run.get("html_url")))
            else:
                say("commit %s: no %s run appeared within %d min (the workflow may not be enabled for this ref)"
                    % (a.commit[:12], WORKFLOW_NAME, a.max_minutes))
            say("the release stays blocked: a build is not a test")
            return 1
        time.sleep(a.interval)


def cmd_verify(a):
    slug = repo_slug(a.repo)
    path = a.record if os.path.isabs(a.record) else os.path.join(ROOT, a.record)
    if not os.path.exists(path):
        say("%s is missing: this tree carries no proof that the host suite passed" % a.record)
        say("a package is published only on evidence of the same tree (AGENTS.md §4)")
        return 1
    rec = json.load(open(path, encoding="utf-8"))
    if rec.get("schema") != SCHEMA:
        say("%s is not a %s record" % (a.record, SCHEMA))
        return 1
    sha = rec.get("commit", "")
    if not re.fullmatch(r"[0-9a-f]{40}", sha or ""):
        say("%s names no commit" % a.record)
        return 1

    # (a) and (b): ask the API now, not the file
    try:
        run = run_by_id(rec.get("run_id") or 0, slug)
    except (urllib.error.HTTPError, urllib.error.URLError) as e:
        say("cannot read run %s from the API: %s" % (rec.get("run_id"), e))
        say("a record that cannot be re-checked is not evidence")
        return 1
    if run.get("name") != WORKFLOW_NAME and run.get("path", "").split("@")[0].split("/")[-1] != WORKFLOW:
        say("run %s is %r, not %r" % (rec.get("run_id"), run.get("name"), WORKFLOW_NAME))
        return 1
    if run.get("head_sha") != sha:
        say("run %s tested %s, the record names %s" % (rec.get("run_id"), run.get("head_sha"), sha))
        return 1
    if run.get("status") != "completed" or run.get("conclusion") != "success":
        say("run %s is %s/%s, not completed/success" % (rec.get("run_id"), run.get("status"), run.get("conclusion")))
        return 1
    say("run %s: %s on %s, completed/success" % (run["id"], WORKFLOW_NAME, sha[:12]))

    # (c) the package must be the build of that same commit
    if a.manifest:
        mp = a.manifest if os.path.isabs(a.manifest) else os.path.join(ROOT, a.manifest)
        try:
            man = json.load(open(mp, encoding="utf-8"))
        except (OSError, ValueError) as e:
            say("cannot read %s: %s" % (a.manifest, e))
            return 1
        if man.get("commit") != sha:
            say("%s was built from %s, the green suite is %s" % (a.manifest, man.get("commit"), sha))
            return 1
        say("build manifest commit %s == the green commit" % sha[:12])

    # (d) the release commit may not carry source changes
    head = git("rev-parse", "HEAD")
    if head != sha:
        changed = git("diff", "--name-only", "%s..%s" % (sha, head)).splitlines()
        bad = guard_violations(changed)
        if bad:
            say("HEAD %s is not %s and changes sources the suite never saw:" % (head[:12], sha[:12]))
            for b in bad[:20]:
                say("  " + b)
            say("a green run of one tree is not evidence for another tree")
            return 1
        if a.guard_diff:
            say("HEAD %s adds the release set to %s: %d file(s), every one under %s"
                % (head[:12], sha[:12], len(changed), " ".join(RELEASE_PATHS)))
    say("the host suite of the published tree is green: the gate is open")
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--repo", help="owner/name (default: GITHUB_REPOSITORY or origin)")
    ap.add_argument("--chain", action="store_true", help="print the publishing chain and stop")
    sub = ap.add_subparsers(dest="cmd")
    w = sub.add_parser("wait", help="wait for this commit's host suite and record it")
    w.add_argument("--commit", required=True)
    w.add_argument("--record", default="release/host-suite.json")
    w.add_argument("--max-minutes", type=int, default=50)
    w.add_argument("--interval", type=int, default=20)
    v = sub.add_parser("verify", help="check the recorded host suite before tagging")
    v.add_argument("--record", default="release/host-suite.json")
    v.add_argument("--manifest", default=None)
    v.add_argument("--guard-diff", action="store_true")
    s = sub.add_parser("status", help="what the API says for a commit, no gate")
    s.add_argument("--commit", required=True)
    a = ap.parse_args(argv)
    if a.chain:
        print("\n".join(chain_lines()))
        return 0
    if a.cmd == "wait":
        return cmd_wait(a)
    if a.cmd == "verify":
        return cmd_verify(a)
    if a.cmd == "status":
        return cmd_status(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
