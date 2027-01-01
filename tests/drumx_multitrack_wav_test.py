#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FASE 2/4: los WAV de la matriz multipista DRUM-X, byte a byte.

`tests/drumx_multitrack_test.c` renders `drumx_mt5.wav` (build de cinco partes) y `drumx_mt6.wav`
(build experimental de seis partes) con la misma semilla y los mismos controles: 250 bloques de
patron denso de 8 lanes con synths, MORPH, kit, sends e IMAGE. El arreglo de FASE 2/4 solo cambia
el audio cuando un prestamo de ventana cortaba una lane (el caso `window lend`); en condiciones
normales el motor DRUM no cambia (los 25 WAV de drumx_wav.sha256 siguen iguales).

Esta lista fija la linea base despues del arreglo. Es una medida HOST: no dice nada de la FM-1.

  python3 tests/drumx_multitrack_wav_test.py [DIR]     (default build/drumx_mt)
"""
import hashlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIST = ROOT / "tests" / "data" / "drumx_multitrack_wav.sha256"


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    d = Path(argv[0]) if argv else ROOT / "build" / "drumx_mt"
    if not d.is_dir():
        print("drumx multitrack wav: %s is not there (run drumx_multitrack_test first): SKIP, not a pass" % d)
        return 0
    want = {}
    for line in LIST.read_text().splitlines():
        line = line.strip()
        if not line:
            continue
        digest, name = line.split(None, 1)
        want[name.lstrip("*").strip()] = digest
    bad = []
    seen = 0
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
    print("drumx multitrack wav: %d of %d files" % (seen, len(want)))
    if bad:
        print("drumx multitrack wav: FAIL (%d)" % len(bad))
        return 1
    print("drumx multitrack wav: ok (golden WAVs of the DRUM-X multitrack matrix are byte-identical)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
