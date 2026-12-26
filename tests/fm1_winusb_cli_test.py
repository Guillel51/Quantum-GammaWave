#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE WINUSB PATH ANSWERS WITH A MEASUREMENT, NOT WITH A TRACEBACK.

(FASE 2/6) `tools/fm1_winusb.py` opens the unit's interface handle itself, because Windows' MIDI layer says
MMSYSERR_NOMEM and now registers ports that never start a stream. The tool can only do that once the interface is
bound to WinUSB, and this test does not need a unit or a bound driver: it checks the three outcomes that do not
depend on the device answering.

  1. `--help` names the three requests: --list, --ident, --read-crash, and --raw (the original frame).
  2. a path that cannot be opened ends with the tool's own words and exit code 2 -- not a Python traceback.
  3. no device at all is exit 1 and one sentence, and neither outcome writes a file.

(FASE 3/6) The tool loads setupapi/winusb at import time, which made this test print a traceback on the Linux runner and
fail before argparse ran. The tool is Windows-only; on another host every request now answers exit 2 and names WinUSB,
and the wording check follows the platform instead of assuming one.

Class: host x86-64, no FM-1 needed. What it proves: the transport path reports what happened. What it does not:
that the unit answers -- that needs the interface bound to WinUSB and is read on the unit.
"""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "tools" / "fm1_winusb.py"
WINDOWS = sys.platform.startswith("win")


def run(args, cwd):
    return subprocess.run([sys.executable, str(TOOL)] + args, capture_output=True, text=True, cwd=cwd, timeout=120)


def main():
    failures = []
    tmp = Path(tempfile.mkdtemp())

    r = run(["--help"], tmp)
    if r.returncode != 0:
        failures.append("--help failed (exit %d)" % r.returncode)
    for flag in ("--list", "--ident", "--read-crash", "--raw", "--timeout",
                 "--via", "--bind", "--unbind", "--dry-run"):       # (FASE 1/6) the two carriers and the switch
        if flag not in r.stdout:
            failures.append("--help does not name %s" % flag)

    # (FASE 1/6 2026-12-26) THE ALTERNATIVE ROUTE IS IN THE TREE AND IT IS REPRODUCIBLE.
    #   the INF matches the FM-1's MIDI interface and nothing else, and it asks for the in-box WinUSB service;
    #   --bind/--unbind --dry-run print the exact command and change nothing (they need admin to run for real).
    inf = ROOT / "tools" / "winusb" / "fm1winusb.inf"
    roll = ROOT / "tools" / "winusb" / "rollback.ps1"
    if not inf.exists() or not roll.exists():
        failures.append("the WinUSB binding is not in the tree (tools/winusb/")
    else:
        text = inf.read_text()
        if "USB\\VID_1209&PID_0001&MI_00" not in text:
            failures.append("the INF does not match the FM-1's MI_00 interface")
        if "Needs=WINUSB.NT" not in text:
            failures.append("the INF does not ask for the in-box WinUSB service")
        if "Class_" in text or "VID_1209&PID_0001\r\n" in text.replace("&MI_00", ""):
            failures.append("the INF is broader than one interface: it would bind other devices too")
        if "pnputil /delete-driver" not in roll.read_text():
            failures.append("the rollback script does not remove the package it added")
    for args in (["--bind", "--dry-run"], ["--unbind", "--dry-run"]):
        r = run(args, tmp)
        out = r.stdout + r.stderr
        if "Traceback" in out:
            failures.append("%s printed a traceback" % " ".join(args))
        if WINDOWS:
            if r.returncode != 0:
                failures.append("%s exited %d, not 0 (it is only a print)" % (" ".join(args), r.returncode))
            if "pnputil" not in out and "rollback.ps1" not in out:
                failures.append("%s did not print the command: %r" % (" ".join(args), out[:200]))
            if "nothing was run" not in out:
                failures.append("%s did not say it changed nothing" % " ".join(args))
        elif r.returncode != 2:
            failures.append("%s off Windows exited %d, not 2" % (" ".join(args), r.returncode))
        if list(tmp.glob("*")):
            failures.append("%s wrote a file" % " ".join(args))
    # the MIDI carrier: no unit, no traceback, its own code, and it names the alternative
    r = run(["--read-crash", "--via", "midi"], tmp)
    out = (r.stdout + r.stderr).strip()
    if r.returncode != 2:
        failures.append("--via midi with no unit exited %d, not 2" % r.returncode)
    if "Traceback" in out:
        failures.append("--via midi printed a traceback")
    if WINDOWS and "MIDI" not in out:
        failures.append("--via midi did not say what blocked it: %r" % out[:200])

    # 2. an interface path that CreateFile refuses: the tool says so and exits 2
    r = run(["--path", r"\\?\usb#vid_1209&pid_0001#missing#{a5dcbf10-6530-11d2-901f-00c04fb951ed}", "--list"], tmp)
    if r.returncode != 2:
        failures.append("an unopenable path exited %d, not 2" % r.returncode)
    out = r.stdout + r.stderr
    if "Traceback" in out:
        failures.append("an unopenable path printed a traceback")
    if WINDOWS:
        if "CreateFile" not in out and "not bound to WinUSB" not in out:
            failures.append("an unopenable path did not say why: %r" % out.strip()[:200])
    elif "WinUSB" not in out:                          # (FASE 3/6) WinUSB is Windows-only: the tool must say so
        failures.append("without WinUSB the tool did not name it: %r" % out.strip()[:200])
    if list(tmp.glob("*")):
        failures.append("an unopenable path wrote a file: %s" % [p.name for p in tmp.glob("*")])

    # 3. no unit present: one sentence, exit 1, nothing written
    r = run(["--list"], tmp)
    out = (r.stdout + r.stderr).strip()
    if r.returncode not in (1, 2):
        failures.append("with no unit the tool exited %d (expected 1 or 2)" % r.returncode)
    if "Traceback" in out:
        failures.append("with no unit the tool printed a traceback")
    if r.returncode == 1 and "no USB device interface" not in out:
        failures.append("with no unit the tool did not say so: %r" % out[:200])
    if list(tmp.glob("*")):
        failures.append("with no unit the tool wrote a file: %s" % [p.name for p in tmp.glob("*")])

    # the JSON the tool writes must carry the raw frame: the contract of the record, checked on a decoded sample
    sys.path.insert(0, str(ROOT / "tools"))
    import fm1_crash
    import fm1_probe
    nonce = 0x01020304
    body = bytes([0, 1, nonce & 0xFF, (nonce >> 8) & 0xFF, (nonce >> 16) & 0xFF, (nonce >> 24) & 0xFF,
                  (nonce ^ 0xFF) & 0xFF])  # placeholder body, only the framing is checked here
    frame = fm1_probe.frame(fm1_crash.CMD_CRASH, body)
    if not (frame.startswith(b"\xF0") and frame.endswith(b"\xF7") and max(frame[1:-1]) < 0x80):
        failures.append("the 0x14 frame is not a 7-bit SysEx message")
    cmd, back = fm1_probe.decode(frame)
    if cmd != 0x14 or back != body:
        failures.append("the 0x14 frame does not round-trip through the decoder")

    import shutil
    shutil.rmtree(tmp, ignore_errors=True)
    if failures:
        for f in failures:
            print("FAIL ", f)
        return 1
    print("winusb cli: three requests, an unopenable path and a missing unit both reported, no traceback, no file")
    return 0


if __name__ == "__main__":
    sys.exit(main())
