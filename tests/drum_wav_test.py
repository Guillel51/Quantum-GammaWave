#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 5/12 2026-12-29) THE DRUM'S SOUND, BY BYTES, AS A PERMANENT GATE.

`tests/drumx_test.c` renders 25 WAVs into its demo directory: every lane at MORPH 0, 64 and 127, plus the MORPH
sweep. They are the DRUM engine's own audio, so two builds that are meant to sound the same must write the same
bytes -- and the phase that changed 6 of them (docs/RESOURCE_MARGIN_OPTIMIZATION.md §4) is the reason this exists:
the values were equal and the bytes were not, and nobody could say why, so it was reverted rather than published.

This compares those files against `tests/data/drumx_wav.sha256`, the list taken from the build this gate was born
with (v3.6.15). A change that moves one byte fails here and names the file. It is a HOST measurement of equality:
it says the two builds render the same samples on this machine, not that the unit plays them the same.

  python3 tests/drum_wav_test.py [DIR]        (default build/drumx_demo)
"""
import hashlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIST = ROOT / "tests" / "data" / "drumx_wav.sha256"


def read_list():
    out = {}
    for line in LIST.read_text().splitlines():
        line = line.strip()
        if not line:
            continue
        digest, name = line.split(None, 1)
        out[name.lstrip("*").strip()] = digest
    return out


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    d = Path(argv[0]) if argv else ROOT / "build" / "drumx_demo"
    if not d.is_dir():
        print("drum wav: %s is not there (run tests/drumx_test.c first): SKIP, not a pass" % d)
        return 0
    want = read_list()
    bad, seen = [], 0
    for name, digest in sorted(want.items()):
        p = d / name
        if not p.is_file():
            bad.append("%s: missing" % name)
            continue
        got = hashlib.sha256(p.read_bytes()).hexdigest()
        seen += 1
        if got != digest:
            bad.append("%s: %s, the list says %s" % (name, got[:12], digest[:12]))
    for f in bad:
        print("FAIL  %s" % f)
    print("drum wav: %d of %d files" % (seen, len(want)))
    if bad:
        print("drum wav: FAIL (%d)" % len(bad))
        return 1
    print("drum wav: ok (the 25 WAVs of the DRUM engine are byte-identical to the list)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
