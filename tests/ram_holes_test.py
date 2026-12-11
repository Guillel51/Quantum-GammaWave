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
CASES = {"3.3.45": 262, "3.4.0": 258}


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
            if got != want:
                print(f"FAIL  {name}: padding {got} B, esperado {want} B")
                bad += 1
                continue
            print(f"ok    {name}: {got} B de padding")
    if CASES["3.3.45"] == CASES["3.4.0"]:
        print("FAIL  las dos imagenes dan el mismo numero: el instrumento puede estar devolviendo una constante")
        bad += 1
    print(f"{'FAIL' if bad else 'ok'}: ram_holes_test {len(CASES) - bad}/{len(CASES)}")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
