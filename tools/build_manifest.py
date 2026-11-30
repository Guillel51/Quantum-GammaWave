#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""One manifest that ties an artefact to the code, the toolchain and the checks that made it.

Why this exists: the artefacts used to say which version they were (a string compiled into the
firmware) and, for the emulator, a commit -- but nothing checked that the string, the commit and the
bytes actually belonged together. A WASM built at one commit could ship carrying another commit's
name; a package could be rebuilt from a dirty tree and still look identical to the reviewed one.

The manifest is written **after** the build and records, for every artefact, its sha256 and size,
next to:

  * `commit`   -- the exact commit (`GIT_COMMIT`/`GITHUB_SHA` in CI, `git rev-parse HEAD` locally);
  * `dirty`    -- the worktree files that were not committed, minus `build/` (empty: reproducible);
  * `version`  -- `FELUCCA_VERSION` as compiled;
  * `identity` -- the package identity (`FM-1_965`);
  * `config`   -- the build knobs that change the code (`FELUCCA_*`, `FELUCCA_USB_LAYOUT`);
  * `toolchain`/`sdk` -- what compiled it and the SDK files it linked, by hash;
  * `checks`   -- the build's own checks and their results.

  tools/build_manifest.py --verify [MANIFEST]   exit 0 only if every claim still holds
  tools/build_manifest.py --print               the manifest for the current tree, without writing it

A release build (`tools/build.py --release`) refuses a dirty tree; a normal build records it. Either
way the manifest says which one it was, and `--verify --require-clean` fails on a dirty one, which
is what CI runs.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
SCHEMA = "qg1-build-1"

# every knob tools/build.py forwards to the compiler (see its build_app())
KNOBS = ("FELUCCA_FLASH", "FELUCCA_OTA", "FELUCCA_OTA_DRYRUN", "FELUCCA_OTA_RAMONLY", "FELUCCA_CDC",
         "FELUCCA_UART", "FELUCCA_UAC", "FELUCCA_UAC_TONE", "FELUCCA_UAC_48K", "FELUCCA_ICONS",
         "FELUCCA_SLICE", "FELUCCA_FM4", "FELUCCA_CDC_DEFAULT", "FELUCCA_USB_LAYOUT",
         "FELUCCA_SIZE", "FELUCCA_HOTRAM")


def _git(*args):
    try:
        return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True,
                              check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


def commit():
    """The commit that produced these bytes: the checkout's own HEAD, else the CI's SHA.

    The tree decides, because a build can run in a worktree at another commit (the stable emulator is
    built at the signed release's), where GITHUB_SHA names the deploy, not the sources. Same rule as
    tools/package_emu.py, measured on the live site on 2026-11-10."""
    head = _git("rev-parse", "HEAD")
    if head:
        return head
    for env in ("GIT_COMMIT", "GITHUB_SHA"):
        value = os.environ.get(env, "").strip()
        if value:
            return value
    return "unknown"


def dirty():
    """Uncommitted files, minus build/. Empty means the bytes come from exactly `commit`.

    Porcelain `-z` on purpose: the plain format's first line starts with a space, and _git() trims
    the output, so a fixed `line[3:]` silently ate the first character of the first path
    ("tools/build.py" was reported as "ools/build.py"). With `-z` the status is exactly two bytes
    and the path is everything after the space, whatever it contains (spaces, quotes, newlines)."""
    try:
        out = subprocess.run(["git", "-C", str(ROOT), "status", "--porcelain=v1", "-z",
                              "--untracked-files=normal"], capture_output=True, text=True,
                             check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return []
    fields, files, i = out.split("\0"), [], 0
    while i < len(fields):
        entry = fields[i]
        i += 1
        if len(entry) < 4 or entry[2] != " ":
            continue
        if "R" in entry[:2] or "C" in entry[:2]:
            i += 1                      # the rename's source follows as its own field
        path = entry[3:]
        if path and not path.startswith("build/") and not _external_input(path):
            files.append(path)
    return files


def _external_input(path):
    """True for the toolchain and SDK directories when they sit inside this checkout.

    CI clones the AC79 SDK next to the sources (`AC79_SDK=$GITHUB_WORKSPACE/fw-AC79_AIoT_SDK`) and
    unpacks the compiler under `.jieli/`. Neither is part of what is being built from this commit, and
    both are identified by hash in the manifest itself, so counting them as "uncommitted changes" only
    made a clean build fail `--require-clean` with a list of files nobody wrote by hand.
    """
    for var in ("AC79_SDK", "JIELI_TOOLCHAIN"):
        value = os.environ.get(var, "").strip()
        if not value:
            continue
        try:
            rel = Path(value).resolve().relative_to(ROOT.resolve()).as_posix()
        except (OSError, ValueError):
            continue
        # `path == rel` is a tracked file inside the toolchain; `rel.startswith(path)` is what
        # `git status --untracked-files=normal` reports instead: the untracked directory itself
        # (`.tools/`), which contains the external input. Both are the same directory, so neither
        # is a change to what is being built from this commit.
        if rel and not rel.startswith("..") and (path == rel or path.startswith(rel + "/")
                                                 or rel.startswith(path.rstrip("/") + "/")):
            return True
    return False


def version():
    text = (ROOT / "firmware" / "src" / "felucca.c").read_text()
    m = re.search(r'^#define FELUCCA_VERSION "([^"]+)"', text, re.M)
    if not m:
        raise SystemExit("build_manifest: FELUCCA_VERSION not found in firmware/src/felucca.c")
    return m.group(1)


def identity():
    text = (ROOT / "tools" / "build.py").read_text()
    m = re.search(r'^PRODUCT = "([^"]+)"', text, re.M)
    return m.group(1) if m else "unknown"


def config():
    """The knobs as the compiler saw them: unset means the default in the source."""
    out = {}
    for name in KNOBS:              # build.py forwards only these values; anything else is the default
        value = os.environ.get(name)
        allowed = ("0", "1", "2", "3") if name == "FELUCCA_USB_LAYOUT" else ("0", "1")
        out[name] = value if value in allowed else "default"
    return out


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def toolchain_info():
    tc = os.environ.get("JIELI_TOOLCHAIN") or str(Path.home() / ".jieli" / "toolchain")
    clang = Path(tc) / "pi32v2" / "bin" / "clang"
    info = {"path": tc, "name": Path(os.path.realpath(tc)).name if Path(tc).exists() else "missing"}
    if clang.exists():                     # the binary itself, so a different build cannot pass for it
        info["clang_sha256"] = sha256(clang)
    try:
        info["version"] = subprocess.run([str(clang), "--version"], capture_output=True, text=True,
                                         timeout=30).stdout.splitlines()[0]
    except (OSError, subprocess.SubprocessError):
        info["version"] = "unknown"
    return info


def sdk_info():
    sdk = Path(os.environ.get("AC79_SDK") or Path.home() / "fw-AC79_AIoT_SDK")
    files = {"uboot.boot": "cpu/wl82/tools/uboot.boot",
             "cfg_tool.bin": "cpu/wl82/tools/cfg_tool.bin",
             "cfg/eq_cfg_hw.bin": "cpu/wl82/tools/cfg/eq_cfg_hw.bin"}
    out = {"path": str(sdk), "commit": _git_sdk(sdk), "files": {}}
    for name, rel in files.items():
        p = sdk / rel
        out["files"][name] = sha256(p) if p.exists() else "missing"
    return out


def _git_sdk(sdk):
    try:
        return subprocess.run(["git", "-C", str(sdk), "rev-parse", "HEAD"], capture_output=True,
                              text=True, check=True, timeout=30).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return "unknown"


def artifacts(package="felucca.fwsc"):
    """The files a build produces, by sha256 and size. Missing ones are named as missing."""
    out = {}
    for name in ("felucca.bin", "loader/ota.bin", package):
        p = BUILD / name
        out[name] = {"sha256": sha256(p), "bytes": p.stat().st_size} if p.exists() else {"sha256": None}
    return out


def emulator():
    """The emulator's own manifest, kept next to it; folded in so one file describes both."""
    p = BUILD / "emu" / "manifest.json"
    if not p.exists():
        return None
    try:
        data = json.loads(p.read_text())
    except (OSError, ValueError):
        return None
    return {k: data[k] for k in ("version", "commit", "wasm_sha256", "wasm_bytes") if k in data}


def recorded_package():
    """(FASE 4) WHICH PACKAGE THE BUILD WROTE, when the record already says so. `build.py --release X.Y` names it
    felucca-X.Y.fwsc and writes the manifest itself; `web/emu/build.sh` then refreshes that manifest with the
    emulator's own, calling this file as a tool -- with the default name it hashed `build/felucca.fwsc`, a file an
    older build had left there, and the release that followed published THOSE bytes: v1.5.24's asset was byte for
    byte v1.5.24's predecessor. Reading the name back keeps the record describing the package the build wrote."""
    p = BUILD / "manifest.json"
    try:
        data = json.loads(p.read_text())
    except (OSError, ValueError):
        return None
    name = data.get("package")
    if isinstance(name, str) and name and (BUILD / name).exists():
        return name
    return None


def collect(checks=None, package=None):
    package = package or recorded_package() or "felucca.fwsc"
    return {
        "schema": SCHEMA,
        "version": version(),
        "commit": commit(),
        "package": package,     # (1.5.23) which file the build wrote: --release names it felucca-X.Y.fwsc
        "dirty": dirty(),
        "identity": identity(),
        "config": config(),
        "toolchain": toolchain_info(),
        "sdk": sdk_info(),
        "artifacts": artifacts(package),
        "emulator": emulator(),
        "checks": checks or {},
    }


def write(manifest, outdir=BUILD):
    outdir = Path(outdir)
    outdir.mkdir(parents=True, exist_ok=True)
    text = json.dumps(manifest, indent=2, sort_keys=True) + "\n"
    (outdir / "manifest.json").write_text(text)
    (outdir / f"manifest-{manifest['version']}.json").write_text(text)
    missing = [n for n, a in manifest["artifacts"].items() if not a.get("sha256")]
    print(f"manifest: {manifest['version']} at {manifest['commit'][:12]}"
          f"{' (dirty), ' + str(len(manifest['dirty'])) + ' file(s)' if manifest['dirty'] else ''}"
          f"; {len(manifest['artifacts']) - len(missing)} artefact(s) hashed"
          + (f"; missing {', '.join(missing)}" if missing else ""))
    return outdir / "manifest.json"


# (3.3.0) WHAT "the code being checked" MEANS IN A TREE THAT HAS A RELEASE ON TOP OF IT. The package is built
# and committed at the source commit; the records the release generates (release/, site/, docs/) are committed
# after it, so HEAD is one commit past the code the package was built from -- and that is correct, not stale.
# A manifest still has to name *this* code: HEAD itself, or a commit HEAD descends from with no change to the
# sources since (firmware/, web/, tools/, build.sh). An unrelated commit, a missing one or any source change
# between them is refused, which is what the check is for. The release package verifies the same way, today
# and after the next records commit.
_SRC = ("firmware", "web", "tools", "build.sh")


def _names_this_code(sha, head):
    if not sha:
        return False
    if sha == head:
        return True
    r = subprocess.run(["git", "-C", str(ROOT), "merge-base", "--is-ancestor", sha, head], capture_output=True)
    if r.returncode != 0:
        return False
    d = subprocess.run(["git", "-C", str(ROOT), "diff", "--quiet", sha, head, "--", *_SRC], capture_output=True)
    return d.returncode == 0


def verify(path=None, require_clean=False, want_commit=None):
    """Every claim in the manifest, checked against the tree and the files on disk. -> [errors]"""
    path = Path(path) if path else BUILD / "manifest.json"
    if not path.exists():
        return [f"{path}: no manifest (build first)"]
    errors, data = [], json.loads(path.read_text())
    if data.get("schema") != SCHEMA:
        errors.append(f"schema {data.get('schema')!r} is not {SCHEMA!r}")
    here = version()
    if data.get("version") != here:
        errors.append(f"version {data.get('version')} in the manifest, {here} in the firmware")
    head = commit()
    if want_commit is not None:
        if data.get("commit") != want_commit:
            errors.append(f"commit {data.get('commit')} in the manifest, {want_commit} was asked for")
    elif not _names_this_code(data.get("commit"), head):
        errors.append(f"commit {data.get('commit')} in the manifest, {head} is the code being checked")
    if require_clean and data.get("dirty"):
        errors.append(f"built from a dirty tree: {len(data['dirty'])} file(s), e.g. {data['dirty'][0]}")
    # (FASE 4) AND THE RECORD MUST DESCRIBE THE PACKAGE THE BUILD WROTE. A release build names it
    # felucca-X.Y.fwsc; a record still naming the unversioned file is one an older build's artefact, and every
    # check below would pass while the release published those bytes (v1.5.24 did exactly that).
    ver = str(data.get("version") or "").lstrip("v")
    relpkg = BUILD / ("felucca-%s.fwsc" % ver) if ver else None
    if relpkg is not None and relpkg.exists() and data.get("package") == "felucca.fwsc":
        errors.append("the manifest describes build/felucca.fwsc; this build wrote %s" % relpkg.name)
    for name, claim in data.get("artifacts", {}).items():
        p = BUILD / name
        if not claim.get("sha256"):
            errors.append(f"{name}: no hash in the manifest")
        elif not p.exists():
            errors.append(f"{name}: in the manifest, not on disk")
        else:
            got = sha256(p)
            if got != claim["sha256"]:
                errors.append(f"{name}: sha256 {got}, the manifest says {claim['sha256']}")
            elif p.stat().st_size != claim.get("bytes"):
                errors.append(f"{name}: {p.stat().st_size} B, the manifest says {claim.get('bytes')}")
    emu = data.get("emulator")
    if emu:
        wasm = BUILD / "emu" / "felucca.wasm"
        if not wasm.exists():
            errors.append("emulator: the manifest names a WASM that is not on disk")
        elif sha256(wasm) != emu.get("wasm_sha256"):
            errors.append(f"emulator: the wasm sha256 is not {emu.get('wasm_sha256')}")
        elif emu.get("commit") != data.get("commit")[:12] and emu.get("commit") != data.get("commit"):
            errors.append(f"emulator: built at {emu.get('commit')}, the firmware at {data.get('commit')[:12]}")
    return errors


def prior_checks():
    """(2.35.0) THE CHECKS THE BUILD RAN BELONG TO THE PACKAGE, AND THIS FILE REWRITES ITS RECORD. `web/emu/build.sh`
    calls this tool to fold the emulator's own manifest into `build/manifest.json`; `collect()` has no way to re-run
    build.py's checks, so the record was rewritten with `checks: {}` and every release from 2.30.0 on published a
    manifest that said nothing had been checked -- the artefacts were checked, the record had simply lost it.
    Carried over only for the same version and commit, which is the only case where they are still about these bytes."""
    p = BUILD / "manifest.json"
    try:
        d = json.loads(p.read_text())
    except (OSError, ValueError):
        return {}
    if d.get("version") != version() or d.get("commit") != commit():
        return {}
    c = d.get("checks")
    return c if isinstance(c, dict) and c else {}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--verify", nargs="?", const=str(BUILD / "manifest.json"), metavar="MANIFEST")
    ap.add_argument("--require-clean", action="store_true")
    ap.add_argument("--expect-commit", metavar="SHA")
    ap.add_argument("--print", action="store_true", help="print the manifest for the current tree")
    a = ap.parse_args()
    if a.verify:
        errors = verify(a.verify, a.require_clean, a.expect_commit)
        for e in errors:
            print(f"  FAIL  {e}")
        if errors:
            raise SystemExit("manifest: the artefacts do not match the code")
        print("manifest: ok (version, commit, config, artefacts and the emulator agree)")
        return 0
    manifest = collect(checks=prior_checks() or None)
    if a.print:
        print(json.dumps(manifest, indent=2, sort_keys=True))
        return 0
    if not any(a.get("sha256") for a in manifest["artifacts"].values()):
        raise SystemExit("build_manifest: nothing to describe; build first")
    write(manifest)
    return 0


if __name__ == "__main__":
    sys.exit(main())
