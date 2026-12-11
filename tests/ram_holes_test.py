#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""tests/ram_holes_test.py -- el gate de padding corre sobre imagenes AC791N reales.

Sin toolchain local, la unica forma de saber que `tools/ram_holes.py` mide lo que dice es darle imagenes que
salieron de un `target build`. Las dos que guarda `tests/data/` sirven: 3.3.45 (262 B de padding) y 3.4.0
(258 B). Que difieran en 4 B prueba que el instrumento distingue una imagen de otra y no devuelve una constante.
"""
import gzip
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "tools" / "ram_holes.py"
DATA = ROOT / "tests" / "data"
# The absolute number is HOST-DEPENDENT: the same ELF gives 262 B with llvm-mingw's nm on Windows and 303 B with
# the runner's nm on Linux (a 41 B hole appears in one listing and not the other), so the baseline that gates a build
# is the CI one and this test fixes what must not move: the DIFFERENCE between the two images (4 B) and a band wide
# enough to hold the padding of a real image and narrow enough to catch a jump.
DELTA = 4
BAND = (200, 400)
CASES = {"3.3.45": None, "3.4.0": None}


def elf_bytes(name):
    with gzip.open(DATA / f"ac791n-{name}.elf.gz", "rb") as fh:
        return fh.read()


def main():
    bad = 0
    with tempfile.TemporaryDirectory() as td:
        for name, want in CASES.items():
            p = Path(td) / f"{name}.elf"
            p.write_bytes(elf_bytes(name))
            js = Path(td) / f"{name}.json"
            r = subprocess.run([sys.executable, str(TOOL), "--elf", str(p), "--json", str(js)],
                               capture_output=True, text=True)
            # 1 es "por encima de la baseline": correcto para una imagen vieja contra la baseline nueva,
            # porque lo que este test fija es la MEDIDA, no el veredicto sobre cada imagen histórica.
            if r.returncode not in (0, 1):
                print(f"FAIL  {name}: el gate devolvio {r.returncode}: {r.stdout.strip()}")
                bad += 1
                continue
            got = json.loads(js.read_text())["bytes"]
            CASES[name] = got
            if not BAND[0] <= got <= BAND[1]:
                print(f"FAIL  {name}: padding {got} B fuera de la banda {BAND}")
                bad += 1
                continue
            print(f"ok    {name}: {got} B de padding")
    if CASES["3.3.45"] is not None and CASES["3.4.0"] is not None:
        d = CASES["3.3.45"] - CASES["3.4.0"]
        if d != DELTA:
            print(f"FAIL  la diferencia entre 3.3.45 y 3.4.0 es {d} B, medida {DELTA} B")
            bad += 1
        else:
            print(f"ok    la diferencia entre las dos imagenes es {d} B: el instrumento mide la imagen, no una constante")
    print(f"{'FAIL' if bad else 'ok'}: ram_holes_test {len(CASES) - bad}/{len(CASES)}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
