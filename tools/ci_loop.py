#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Wait for the workflows of one commit, read the failure that matters, check the artefacts.

This is the half of the loop that used to be done by hand: push, open the Actions tab, wait,
guess which job went red, download its log, read the last lines, retry. It answers the same
questions from the command line, without `gh`:

    tools/ci_loop.py                        # HEAD's runs, wait, report, print the first errors
    tools/ci_loop.py --sha <sha>            # a specific commit (a branch, main, a tag)
    tools/ci_loop.py --logs                 # also print each failed job's error lines
    tools/ci_loop.py --verify-artifacts     # the emulator artefacts must name this commit
    tools/ci_loop.py --rerun-failed         # re-run the FAILED jobs once, never in a loop

It is bounded on purpose: --timeout stops the wait, --rerun-failed dispatches one retry per run
and then exits, and nothing here pushes, tags, releases or deletes anything. A tool that retries
forever turns a broken build into a busy one.

The token comes from GITHUB_TOKEN / GH_TOKEN, or from the credential Git Credential Manager
already stored for github.com (git credential fill). It is never printed and never written.
"""
import argparse
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request
import zipfile
import io

API = "https://api.github.com"
DEFAULT_REPO = "Guillel51/Quantum-GammaWave"


def token():
    for name in ("GITHUB_TOKEN", "GH_TOKEN"):
        v = os.environ.get(name, "").strip()
        if v:
            return v
    try:
        p = subprocess.run(["git", "credential", "fill"], capture_output=True, text=True, timeout=30,
                           input="protocol=https\nhost=github.com\n\n")
    except (OSError, subprocess.SubprocessError):
        return ""
    for line in p.stdout.splitlines():
        if line.startswith("password="):
            return line[len("password="):].strip()
    return ""


class Api:
    def __init__(self, tok, repo):
        self.tok = tok
        self.repo = repo

    def call(self, path, method="GET", data=None, raw=False):
        req = urllib.request.Request(API + path, method=method)
        req.add_header("Accept", "application/vnd.github+json")
        req.add_header("X-GitHub-Api-Version", "2022-11-28")
        if self.tok:
            req.add_header("Authorization", "Bearer " + self.tok)
        body = None
        if data is not None:
            body = json.dumps(data).encode()
            req.add_header("Content-Type", "application/json")
        try:
            with urllib.request.urlopen(req, body, timeout=120) as r:
                payload = r.read()
                if raw:
                    return r.status, payload
                return r.status, json.loads(payload or b"{}")
        except urllib.error.HTTPError as e:
            return e.code, (e.read() if raw else {})


def head_sha():
    return subprocess.run(["git", "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()


def runs_for(api, sha):
    status, d = api.call("/repos/%s/actions/runs?head_sha=%s&per_page=100" % (api.repo, sha))
    if status != 200:
        raise SystemExit("ci_loop: cannot list runs (HTTP %s). Is the token valid?" % status)
    return d.get("workflow_runs", [])


def show(runs):
    for r in sorted(runs, key=lambda x: (x["name"], x["id"])):
        print("  %-16s %-11s %-8s %s" % (r["name"], r["status"], r["conclusion"] or "-", r["id"]))


def failed_jobs(api, run_id):
    status, d = api.call("/repos/%s/actions/runs/%s/jobs" % (api.repo, run_id))
    if status != 200:
        return []
    return [j for j in d.get("jobs", []) if j.get("conclusion") == "failure"]


def job_log(api, job_id, limit=250):
    """The job's log as text. A failed job's cause is in it, and the annotation may only carry the tail."""
    status, payload = follow(api, "/repos/%s/actions/jobs/%s/logs" % (api.repo, job_id))
    if status != 200 or not payload:
        return ""
    return payload.decode("utf-8", "replace")


def interesting(text, limit=12):
    """the lines that name a failure: compile errors, FAIL:, ::error::, assertions"""
    out = []
    for ln in text.splitlines():
        low = ln.lower()
        if ("error:" in low or "fail:" in low or "##[error]" in low or "traceback" in low
                or "assertionerror" in low or "not ok" in low):
            line = ln.split(" ", 2)[-1] if ln[:1].isdigit() else ln
            line = line.rstrip()[:220]
            # (v3.4.41) the UI baseline prints one line per moved frame, then the summary; a tail of 12
            # ``ui pixels: NAME changed`` lines hid the summary and ship.py could not tell a pixel re-base
            # from a real host failure. Keep the summary and drop the per-frame noise.
            if "ui pixels:" in line.lower() and "changed," not in line.lower():
                continue
            if line not in out:
                out.append(line)
    return out[-limit:]


def follow(api, path):
    """logs and artefact zips are a 302 to a pre-signed URL, and that URL rejects our Authorization header (401)"""
    return api_follow(api, API + path)


def api_follow(api, url):
    req = urllib.request.Request(url)
    req.add_header("Accept", "application/vnd.github+json")
    req.add_header("Authorization", "Bearer " + api.tok)
    opener = urllib.request.build_opener(NoRedirect)
    try:
        with opener.open(req, timeout=120) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        if e.code not in (301, 302, 303, 307, 308):
            return e.code, b""
        location = e.headers.get("Location")
    if not location:
        return 0, b""
    try:
        with urllib.request.urlopen(location, timeout=300) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        return e.code, b""


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def verify_artifacts(api, runs, sha):
    """an emulator artefact carries manifest.json: its commit must be this one, not another tree's"""
    bad = 0
    for r in runs:
        status, d = api.call("/repos/%s/actions/runs/%s/artifacts" % (api.repo, r["id"]))
        if status != 200:
            continue
        for a in d.get("artifacts", []):
            if not a["name"].startswith("emulator-"):
                continue
            status, payload = follow(api, "/repos/%s/actions/artifacts/%s/zip" % (api.repo, a["id"]))
            if status != 200:
                print("  artefact %s: cannot download (HTTP %s)" % (a["name"], status))
                bad += 1
                continue
            try:
                with zipfile.ZipFile(io.BytesIO(payload)) as z:
                    m = json.loads(z.read("manifest.json"))
            except (KeyError, zipfile.BadZipFile, ValueError) as e:
                print("  artefact %s: no readable manifest.json (%s)" % (a["name"], e))
                bad += 1
                continue
            got = str(m.get("commit", ""))
            # the name is `emulator-<sha>`, and on a pull_request run that sha is the merge commit: what must
            # never happen is an artefact named for one commit that carries another commit's manifest
            named = a["name"].split("-", 1)[1] if "-" in a["name"] else ""
            ok = bool(got) and bool(named) and (got.startswith(named[:12]) or named.startswith(got[:12]))
            note = "" if got.startswith(sha[:12]) else " (a PR's merge commit, not this commit)"
            print("  artefact %s: manifest commit %s, wasm %d B, %s%s"
                  % (a["name"], got or "(none)", int(m.get("wasm_bytes") or 0), "ok" if ok else "MISMATCH", note))
            bad += 0 if ok else 1
    return bad


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default=os.environ.get("QG_REPO", DEFAULT_REPO))
    ap.add_argument("--sha", default=None, help="commit to watch (default: HEAD)")
    ap.add_argument("--timeout", type=int, default=60, help="minutes to wait (default 60)")
    ap.add_argument("--poll", type=int, default=25, help="seconds between queries")
    ap.add_argument("--logs", action="store_true", help="print each failed job's error lines")
    ap.add_argument("--verify-artifacts", action="store_true")
    ap.add_argument("--rerun-failed", action="store_true", help="re-run the failed jobs once, then exit")
    a = ap.parse_args()

    # the API's head_sha filter is an exact match: a short sha returns 0 runs and looks like "no run started"
    sha = a.sha or head_sha()
    if sha and not (len(sha) == 40 and all(c in "0123456789abcdef" for c in sha)):
        r = subprocess.run(["git", "rev-parse", sha], capture_output=True, text=True)
        if r.returncode == 0 and r.stdout.strip():
            sha = r.stdout.strip()
    if not sha:
        raise SystemExit("ci_loop: no commit (not a git tree?)")
    tok = token()
    if not tok:
        raise SystemExit("ci_loop: no token. Set GITHUB_TOKEN, or let Git Credential Manager store one.")
    api = Api(tok, a.repo)

    print("ci_loop: %s @ %s" % (a.repo, sha[:12]))
    deadline = time.time() + a.timeout * 60
    while True:
        runs = runs_for(api, sha)
        if not runs:
            if time.time() > deadline:
                raise SystemExit("ci_loop: no run for %s after %d min (was it pushed?)" % (sha[:12], a.timeout))
            time.sleep(a.poll)
            continue
        show(runs)
        pending = [r for r in runs if r["status"] != "completed"]
        if not pending:
            break
        if time.time() > deadline:
            print("ci_loop: still %d run(s) pending after %d min -- not a pass, a timeout" % (len(pending), a.timeout))
            return 2
        print("  .. %d pending, waiting %ds" % (len(pending), a.poll))
        time.sleep(a.poll)

    failed = [r for r in runs if r["conclusion"] == "failure"]
    skipped = [r for r in runs if r["conclusion"] not in ("success", "failure", "cancelled", None)]

    if a.rerun_failed and failed:
        for r in failed:
            status, _ = api.call("/repos/%s/actions/runs/%s/rerun-failed-jobs" % (api.repo, r["id"]), "POST")
            print("  rerun %s: HTTP %s (one attempt; run tools/ci_loop.py again to watch it)" % (r["name"], status))
        return 0

    bad = 0
    for r in failed:
        print("\n== %s failed: %s" % (r["name"], r["html_url"]))
        for j in failed_jobs(api, r["id"]):
            print("   job: %s" % j["name"])
            for s in j.get("steps", []):
                if s.get("conclusion") == "failure":
                    print("     step: %s" % s["name"])
            if a.logs:
                lines = interesting(job_log(api, j["id"]))
                for ln in lines:
                    print("     | " + ln)
        bad += 1

    if a.verify_artifacts:
        bad += verify_artifacts(api, runs, sha)

    for r in skipped:
        print("  note: %s finished as %s (not a pass)" % (r["name"], r["conclusion"]))
        bad += 1

    print("\nci_loop: %d run(s), %d failed%s"
          % (len(runs), len(failed), "" if not a.verify_artifacts else ", artefacts checked"))
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
