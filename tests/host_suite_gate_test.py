"""(2026-12-09) the host suite gate: no package without green tests, and no cycle between the workflows.

The gate is two decisions and one read of the record:
  - wait: which run of this commit counts as the evidence (tests/host_suite_gate_test.py: pick_run);
  - verify: the record names a run, the API still says that run passed for that SHA, the package's build
    manifest names the same commit, and the release commit adds nothing but the release set
    (guard_violations).
A cancelled run (concurrency on host-${{ github.ref }} cancels the older run of the same branch) is neither
evidence nor a failure: the tree was never finished being tested. Treating it as green would ship untested
code; treating it as red would fail a push that a newer one replaced.
"""
import importlib.util
import json
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location("hsg", ROOT / "tools/host_suite_gate.py")
hsg = importlib.util.module_from_spec(spec)
spec.loader.exec_module(hsg)

fails = []


def ok(cond, what):
    (None if cond else fails.append(what))


def run(i, sha, status="completed", conclusion="success", name="host tests"):
    return {"id": i, "head_sha": sha, "status": status, "conclusion": conclusion, "name": name,
            "html_url": "https://example/run/%d" % i, "head_branch": "main", "event": "push"}


SHA = "a" * 40
OTHER = "b" * 40

# --- which run counts -----------------------------------------------------------------------------
st, r = hsg.pick_run([], SHA)
ok(st == "missing" and r is None, "no run at all is 'missing'")
st, r = hsg.pick_run([run(1, SHA)], SHA)
ok(st == "green" and r["id"] == 1, "one completed success is 'green'")
st, r = hsg.pick_run([run(1, SHA, "in_progress", None)], SHA)
ok(st == "running", "a run still going is 'running'")
st, r = hsg.pick_run([run(1, SHA, "completed", "failure")], SHA)
ok(st == "red" and r["id"] == 1, "a completed failure is 'red'")
st, r = hsg.pick_run([run(1, SHA, "completed", "cancelled")], SHA)
ok(st == "missing", "a cancelled run is not evidence and not a failure")
st, r = hsg.pick_run([run(1, SHA, "completed", "failure"), run(2, SHA)], SHA)
ok(st == "green" and r["id"] == 2, "a green run beside a red one of the same commit counts: the newer run")
st, r = hsg.pick_run([run(1, OTHER)], SHA)
ok(st == "missing", "a run of another commit is not this commit's evidence")
st, r = hsg.pick_run([run(7, SHA), run(9, SHA)], SHA)
ok(st == "green" and r["id"] == 9, "the newest green run is the one recorded")

# --- what a release commit may carry --------------------------------------------------------------
ok(hsg.guard_violations([]) == [], "an identical tree has nothing to guard")
ok(hsg.guard_violations(["release/felucca-v3.3.40.fwsc", "release/host-suite.json",
                         "release/build-manifest-v3.3.40.json", "release/SHA256SUMS",
                         "site/firmware/versions.json", "CHANGELOG.md", "docs/X.md", "SHA256SUMS"]) == [],
   "the release set's own paths pass")
bad = hsg.guard_violations(["firmware/src/gfx.c"])
ok(bad == ["firmware/src/gfx.c"], "a source change is refused: the suite never saw it")
ok(hsg.guard_violations(["tools/host_suite_gate.py", ".github/workflows/tag-and-publish.yml"]) != [],
   "a tool or a workflow change under the package is refused too")
ok(hsg.guard_violations(["release-older/x"]) == ["release-older/x"], "a prefix is a path, not a string prefix")

# --- the record ----------------------------------------------------------------------------------
rec = hsg.record_from(run(11, SHA), SHA)
ok(rec["schema"] == "qg1-host-suite-1", "the record carries its schema")
ok(rec["commit"] == SHA and rec["run_id"] == 11 and rec["conclusion"] == "success",
   "the record names the commit, the run and the conclusion")
json.dumps(rec)  # it is written as JSON

# --- verify, with the API and git replaced by fixtures ---------------------------------------------
def install(fake_run, diff_paths, head=SHA):
    hsg.repo_slug = lambda explicit=None: "owner/name"
    hsg.run_by_id = lambda rid, slug: fake_run

    def fake_git(*args, **kw):
        if args[:2] == ("rev-parse", "HEAD"):
            return head
        if args[:2] == ("diff", "--name-only"):
            return "\n".join(diff_paths)
        return ""

    hsg.git = fake_git


def write(tmp, record, manifest=None):
    p = Path(tmp) / "release"
    p.mkdir(parents=True, exist_ok=True)
    (p / "host-suite.json").write_text(json.dumps(record), encoding="utf-8")
    m = None
    if manifest is not None:
        m = Path(tmp) / "release" / "build-manifest-v3.3.40.json"
        m.write_text(json.dumps(manifest), encoding="utf-8")
    return p / "host-suite.json", m


class A:
    def __init__(self, record, manifest):
        self.repo = None
        self.record = str(record)
        self.manifest = str(manifest) if manifest else None
        self.guard_diff = True


def verify(tmp, fake_run, record, diff_paths, manifest=None, head=SHA):
    p, m = write(tmp, record, manifest)
    install(fake_run, diff_paths, head)
    return hsg.cmd_verify(A(p, m))


with tempfile.TemporaryDirectory() as t1:
    p, _ = write(t1, rec)
    install(run(11, SHA), [])
    ok(hsg.cmd_verify(A(p, None)) == 0, "a green record for HEAD opens the gate")

with tempfile.TemporaryDirectory() as t2:
    p, _ = write(t2, rec)
    install(run(11, SHA, "completed", "failure"), [])
    ok(hsg.cmd_verify(A(p, None)) == 1, "a record whose run is now red is refused (the API is asked again)")

with tempfile.TemporaryDirectory() as t3:
    p, _ = write(t3, rec)
    install(run(11, OTHER), [])
    ok(hsg.cmd_verify(A(p, None)) == 1, "a run of another SHA behind the record is refused")

with tempfile.TemporaryDirectory() as t4:
    p, _ = write(t4, rec)
    install(run(11, SHA), ["firmware/src/gfx.c"], head=OTHER)
    ok(hsg.cmd_verify(A(p, None)) == 1, "a release commit that changed sources is refused")

with tempfile.TemporaryDirectory() as t5:
    p, _ = write(t5, rec)
    install(run(11, SHA), ["release/felucca-v3.3.40.fwsc", "CHANGELOG.md"], head=OTHER)
    ok(hsg.cmd_verify(A(p, None)) == 0, "a release commit of the release set alone opens it")

with tempfile.TemporaryDirectory() as t6:
    p, m = write(t6, rec, {"commit": OTHER, "version": "v3.3.40"})
    install(run(11, SHA), [])
    ok(hsg.cmd_verify(A(p, m)) == 1, "a package built from another commit is refused")

with tempfile.TemporaryDirectory() as t7:
    p, m = write(t7, rec, {"commit": SHA, "version": "v3.3.40"})
    install(run(11, SHA), [])
    ok(hsg.cmd_verify(A(p, m)) == 0, "a package of the green commit opens it")

with tempfile.TemporaryDirectory() as t8:
    p, _ = write(t8, {"schema": "something-else", "commit": SHA, "run_id": 11})
    install(run(11, SHA), [])
    ok(hsg.cmd_verify(A(p, None)) == 1, "a file with another schema is not evidence")

with tempfile.TemporaryDirectory() as t9:
    install(run(11, SHA), [])
    ok(hsg.cmd_verify(A(Path(t9) / "release" / "host-suite.json", None)) == 1, "a missing record blocks")

# --- the chain the workflows follow ---------------------------------------------------------------
chain = "\n".join(hsg.chain_lines())
ok("host tests" in chain and "release/host-suite.json" in chain and "tag and publish" in chain,
   "the printed chain names the evidence, the record and the consumer")
ok("GITHUB_TOKEN" in chain and "no workflow" in chain,
   "the chain says why the tag job reads the record instead of waiting: no cycle")

if fails:
    for f in fails:
        print("FAIL  host suite gate: " + f)
    sys.exit(1)
print("ok    host suite gate: %d decisions, the record's four checks, the diff guard and the chain" % 12)
