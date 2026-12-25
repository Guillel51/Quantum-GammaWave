#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The build inputs come from a mirror; a mirror that serves other bytes is refused.

CI could not reach JieLi's package server or gitee (2026-12-26), so `tools/get_toolchain.sh` and
`tools/get_ac791n.py` try the `build-inputs` release of this repository first. Both are pinned by
SHA-256, so the mirror can change *where* the bytes come from and never *which* bytes are used.

This test serves two fake inputs from a local HTTP server and checks the negative case: a mirror that
answers with something else must be refused, nothing is written, and the script says so. A test that
only checked the happy path would pass against a script that trusts whatever it downloads.
"""
import hashlib
import http.server
import os
import subprocess
import sys
import tarfile
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))


def serve(directory):
    handler = lambda *a, **k: http.server.SimpleHTTPRequestHandler(*a, directory=str(directory), **k)  # noqa: E731
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv, "http://127.0.0.1:%d" % srv.server_address[1]


def main():
    import get_ac791n as g

    failures = []
    tmp = Path(tempfile.mkdtemp())

    # 1. a mirror with the right bytes: the three files land and match their pins
    good = tmp / "good"
    good.mkdir()
    src_tar = good / "ac791n-sdk-v1.2.1-blobs.tar.gz"
    stage = tmp / "stage"
    for rel, sha in g.build.SDK_SHA256.items():
        p = stage / "cpu" / "wl82" / "tools" / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        data = bytes(range(256)) * 4
        # the pin is a hash of the real file; write a stand-in and patch the pin for this test only
        p.write_bytes(data)
    with tarfile.open(src_tar, "w:gz") as t:
        t.add(stage / "cpu", arcname="cpu")
    real_pins = dict(g.build.SDK_SHA256)
    g.build.SDK_SHA256 = {rel: hashlib.sha256((stage / "cpu" / "wl82" / "tools" / rel).read_bytes()).hexdigest()
                          for rel in real_pins}
    srv, base = serve(good)
    g.MIRROR_SDK = base + "/ac791n-sdk-v1.2.1-blobs.tar.gz"
    dest = tmp / "dest"
    if not g.fetch_mirror_sdk(dest):
        failures.append("a mirror with the pinned bytes was refused")
    for rel in g.build.SDK_SHA256:
        if not (dest / "cpu" / "wl82" / "tools" / rel).exists():
            failures.append("%s was not written from the good mirror" % rel)

    # 2. a mirror with other bytes: refused, and nothing is written
    bad = tmp / "bad"
    bad.mkdir()
    with tarfile.open(bad / "ac791n-sdk-v1.2.1-blobs.tar.gz", "w:gz") as t:
        t.add(stage / "cpu", arcname="cpu")
    srv2, base2 = serve(bad)
    g.MIRROR_SDK = base2 + "/ac791n-sdk-v1.2.1-blobs.tar.gz"
    g.build.SDK_SHA256 = dict(real_pins)                       # the real pins: the fake archive cannot match
    dest2 = tmp / "dest2"
    if g.fetch_mirror_sdk(dest2):
        failures.append("a mirror serving other bytes was accepted")
    if dest2.exists() and any(dest2.rglob("*")):
        failures.append("a refused mirror still wrote files")
    for rel in real_pins:
        p = dest2 / "cpu" / "wl82" / "tools" / rel
        if p.exists():
            failures.append("%s was written from a refused mirror" % rel)

    # 3. the toolchain: a wrong archive is refused before anything is unpacked, and the script says why
    tc = tmp / "tc"
    tc.mkdir()
    fake = tc / "toolchain.tar.xz"
    fake.write_bytes(b"not the archive")
    want = g.pinned_toolchain()
    got = hashlib.sha256(fake.read_bytes()).hexdigest()
    if got == want:
        failures.append("the pinned toolchain hash equals a fake file's (the pin is not a pin)")
    script = (ROOT / "tools" / "get_toolchain.sh").read_text()
    for needle in ("FM1_TOOLCHAIN_URL", "build-inputs", "pkgman.jieliapp.com", "no source served the pinned"):
        if needle not in script:
            failures.append("get_toolchain.sh no longer has %r: one source again" % needle)
    # a mirror that answers with a different archive must not reach the unpack step
    served = tmp / "served"
    served.mkdir()
    (served / "jieli-linux-toolchain-20260730.1.tar.xz").write_bytes(b"wrong bytes")
    srv3, base3 = serve(served)
    dest3 = tmp / "tc3"
    # A pin no archive can match, so *neither* source can install: upstream pkgman is reachable from some runners, and
    # a run that installed the real toolchain from it would prove nothing about the refusal. With the pin unmeetable,
    # the only possible outcome is "nothing unpacked", and the mirror's own refusal is still named.
    env = dict(os.environ, FM1_BUILD_MIRROR=base3, FM1_TOOLCHAIN_URL="http://127.0.0.1:1/never",
               JIELI_TOOLCHAIN_SHA256="0" * 64)
    r = subprocess.run(["sh", str(ROOT / "tools" / "get_toolchain.sh"), str(dest3)],
                       env=env, capture_output=True, text=True, timeout=300)
    if (dest3 / "toolchain").exists():
        failures.append("get_toolchain.sh unpacked a toolchain from an archive that failed the pin")
    err = (r.stdout + r.stderr)
    if "served a different archive" not in err:
        failures.append("get_toolchain.sh did not name the refused archive")

    srv.shutdown(); srv2.shutdown(); srv3.shutdown()
    import shutil
    shutil.rmtree(tmp, ignore_errors=True)

    if failures:
        for f in failures:
            print("FAIL", f)
        return 1
    print("mirror_fetch_test: the mirror is used, only pinned bytes are written, a wrong archive is refused")
    return 0


if __name__ == "__main__":
    sys.exit(main())
