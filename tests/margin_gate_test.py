#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""EL GATE DE MARGEN, PROBADO CON NÚMEROS FIJOS.

`tools/margin_gate.py` decide si un build que todavía entra deja las ventanas demasiado justas. Este test lo
ejercita con JSON sintético (no hace falta ELF ni AC791N) y fija las cuatro reglas: suelo, reserva preventiva,
tendencia contra el baseline y autorización explícita del consumo.

    python3 tests/margin_gate_test.py
"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "tools" / "margin_gate.py"
fails = 0


def check(name, cond, got=""):
    global fails
    if cond:
        print("margin gate: %-58s ok" % name)
    else:
        fails += 1
        print("margin gate: %-58s FAIL %s" % (name, got))


def res(**kw):
    regions = {}
    for name, (used, window, floor) in kw.items():
        regions[name] = {"used": used, "window": window, "free": window - used, "floor": floor}
    return {"regions": regions, "elf": "synthetic"}


def run(tmp, resources, baseline=None, extra=None):
    rp = Path(tmp) / "res.json"
    rp.write_text(json.dumps(resources), encoding="utf-8")
    args = [sys.executable, str(TOOL), "--resources", str(rp), "--baseline", str(Path(tmp) / "base.json")]
    if extra:
        args += extra
    return subprocess.run(args, capture_output=True, text=True)


with tempfile.TemporaryDirectory() as tmp:
    # 1. a window under its floor fails
    p = run(tmp, res(RAM=(96000, 98304, 4096)))
    check("una ventana bajo su suelo falla", p.returncode == 1 and "por debajo del piso" in p.stdout, p.stdout)

    # 2. a window that enters but keeps less than the preventive reserve warns
    p = run(tmp, res(RAM=(93400, 98304, 4096)))     # free 4904, floor 4096 -> 808 < 1024
    check("una ventana justa avisa", p.returncode == 0 and "reserva preventiva" in p.stdout, p.stdout)

    # 3. a window with room says nothing
    p = run(tmp, res(POOL=(311200, 327680, 8192)))   # free 16480, floor 8192 -> 8288
    check("una ventana con margen pasa limpia", p.returncode == 0 and "WARN" not in p.stdout, p.stdout)

    # 4. spending margin against the baseline fails unless the commit says so
    Path(tmp, "base.json").write_text(json.dumps(
        {"commit": "x", "windows": {"RAM": {"used": 92000, "window": 98304, "free": 6304, "floor": 4096}}}),
        encoding="utf-8")
    p = run(tmp, res(RAM=(93400, 98304, 4096)))
    check("consumir margen sin decirlo falla", p.returncode == 1 and "--allow-growth" in p.stdout, p.stdout)

    # 5. ... and passes when the commit allows exactly that
    p = run(tmp, res(RAM=(93400, 98304, 4096)), extra=["--allow-growth", "RAM=1404"])
    check("consumir margen autorizado pasa", p.returncode == 0, p.stdout)

    # 6. an authorized amount that falls short still fails
    p = run(tmp, res(RAM=(93400, 98304, 4096)), extra=["--allow-growth", "RAM=100"])
    check("autorizar de menos sigue fallando", p.returncode == 1, p.stdout)

    # 7. a cost transfer between two windows is reported
    Path(tmp, "base.json").write_text(json.dumps({"commit": "x", "windows": {
        "RAM": {"used": 92000, "window": 98304, "free": 6304, "floor": 4096},
        "POOL": {"used": 316000, "window": 327680, "free": 11680, "floor": 8192}}}), encoding="utf-8")
    p = run(tmp, res(RAM=(90000, 98304, 4096), POOL=(318000, 327680, 8192)),
            extra=["--allow-growth", "POOL=2000", "--allow-growth", "RAM=0"])
    check("un trasvase de costo se informa", "trasvase" in p.stdout, p.stdout)

    # 8. --write refuses to record a baseline that already failed
    p = run(tmp, res(RAM=(96000, 98304, 4096)), extra=["--write"])
    check("--write no escribe desde un fallo", p.returncode == 1 and "NO escrito" in p.stdout, p.stdout)

    # 9. --write records a baseline that passed, with its commit
    p = run(tmp, res(RAM=(90000, 98304, 4096)), extra=["--write", "--commit", "abc123"])
    snap = json.loads(Path(tmp, "base.json").read_text(encoding="utf-8"))
    check("--write guarda el baseline y su commit",
          p.returncode == 0 and snap["commit"] == "abc123" and snap["windows"]["RAM"]["free"] == 8304, p.stdout)

    # 10. a resources file without regions is an error, not a pass
    rp = Path(tmp) / "empty.json"
    rp.write_text("{}", encoding="utf-8")
    p = subprocess.run([sys.executable, str(TOOL), "--resources", str(rp)], capture_output=True, text=True)
    check("sin ventanas no es un verde", p.returncode == 2, p.stdout)

print("margin gate: %d fallo(s)" % fails)
sys.exit(1 if fails else 0)
