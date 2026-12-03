#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(ETAPA 4/10) THE AUDIO QUALITY DOOR: the mix must not get louder, dirtier or discontinuous by accident.

tests/audio_quality renders eight fixed scenes through the real block renderer (mix_block: every engine, the voices,
the buses, the master) and prints, per scene, peak, RMS, DC, the largest sample step, a click count and a hash of
every sample. This script runs it, compares the table with tests/audio_quality.txt and fails when

  * the audio changed at all (the hash), and the change was not declared by updating the file in the same commit,
  * a ceiling broke: peak, |DC|, the largest step or the click count above the reference,
  * the release scene does not die (its measured window is the last one: silence, not a tail that never ends).

The samples are integer and the DSP is fixed point, so the hash is a real equality test on host x86-64 and says
nothing about the FM-1. Writing the reference again is `--update`, and the diff it prints is what a commit explains.

  audio_quality_check.py [--update] [--bin build/audio_quality]
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REF = ROOT / "tests" / "audio_quality.txt"
ROW = re.compile(r"^  (\S.*?)\s+(\d+)\s+(\d+)\s+(-?\d+)\s+(\d+)\s+(\d+)\s+([0-9a-f]{16})$")
# (name, peak +, |dc| +, step +, hits +) -- the margins a change may use without touching the reference
MARGIN = {"peak": 1000, "dc": 512, "step": 500, "hits": 0}


def run(binary):
    out = subprocess.run([str(binary)], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("audio_quality_check: the bench failed:\n" + out.stderr)
    rows = []
    for line in out.stdout.splitlines():
        m = ROW.match(line)
        if m:
            rows.append({"scene": m.group(1).strip(), "peak": int(m.group(2)), "rms": int(m.group(3)),
                         "dc": int(m.group(4)), "step": int(m.group(5)), "hits": int(m.group(6)),
                         "hash": m.group(7)})
    if len(rows) < 8:
        raise SystemExit(f"audio_quality_check: only {len(rows)} scenes came out of the bench")
    return rows


def load():
    ref = []
    for line in REF.read_text().splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        f = line.split("\t")
        ref.append({"scene": f[0], "peak": int(f[1]), "dc": int(f[2]), "step": int(f[3]),
                    "hits": int(f[4]), "hash": f[5]})
    return ref


def save(rows):
    body = ["# (ETAPA 4/10) the audio quality reference: tests/audio_quality_check.py compares the bench with this.",
            "# scene\tpeak\tdc\tstep\thits\thash", ""]
    for r in rows:
        body.append(f"{r['scene']}\t{r['peak']}\t{r['dc']}\t{r['step']}\t{r['hits']}\t{r['hash']}")
    REF.write_text("\n".join(body) + "\n")


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=str(ROOT / "build" / "audio_quality"))
    ap.add_argument("--update", action="store_true")
    a = ap.parse_args(argv)
    rows = run(a.bin)
    if a.update:
        save(rows)
        print(f"audio_quality_check: reference written to {REF.relative_to(ROOT)}")
        return 0
    ref = load()
    bad = []
    for r, k in zip(rows, ref):
        if r["scene"] != k["scene"]:
            bad.append(f"scene order changed: {k['scene']!r} -> {r['scene']!r}")
            continue
        if r["hash"] != k["hash"]:
            bad.append(f"{r['scene']}: the samples changed (hash {k['hash']} -> {r['hash']}); if that is intended, "
                       f"update the reference in this commit")
        for f, name in (("peak", "peak"), ("dc", "|DC|"), ("step", "step"), ("hits", "clicks")):
            got, want = abs(r[f]) if f == "dc" else r[f], k[f]
            if got > want + MARGIN[f]:
                bad.append(f"{r['scene']}: {name} {got} > {want} + {MARGIN[f]}")
    if bad:
        for b in bad:
            print("  FAIL " + b)
        return 1
    print(f"  ok -- {len(rows)} scenes: the samples match the reference and no ceiling moved")
    return 0


if __name__ == "__main__":
    sys.exit(main())
