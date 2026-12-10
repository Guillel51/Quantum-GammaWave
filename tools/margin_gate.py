#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""EL MARGEN SE AVISA ANTES DE LLEGAR AL LÍMITE, NO DESPUÉS.

El repositorio ya sabe si una ventana se pasó (`tools/memmap.py` lleva los límites y `tools/budget.py` los caps
por módulo). Lo que faltaba es el aviso **anterior**: un cambio que todavía entra pero que deja una ventana tan
justa que el siguiente bloqueo la rompe. Eso es lo que costó dos días de release.

Este gate no inventa límites ni reservas nuevas: lee el JSON que ya produce `tools/resource_map.py` (que a su vez
lleva el `floor` de cada región, la única verdad) y lo compara con una foto commiteada, `tests/margin_baseline.json`,
tomada del ELF real de un commit que pasó todos los gates.

Reglas, en orden:

1. **Suelo**: si el libre de una región baja de su `floor`, FALLA. Es el límite de política, no una opinión.
2. **Reserva preventiva**: si el libre queda a menos de `PREVENT` bytes del suelo, AVISA. `PREVENT` = 1 024 B: es
   el menor movimiento real medido entre dos fases en esta ventana (RAM 4 792 → 4 224 en un día de trabajo), así que
   una ventana con menos de eso ya no paga ni un cambio pequeño.
3. **Tendencia**: si el libre baja contra el baseline sin `--allow-growth`, FALLA. Un cambio que consume margen se
   anota en el mismo commit, con su medición; `--allow-growth` lo dice.
4. **Trasvase**: si una región gana ≥512 B mientras otra pierde ≥512 B, lo informa como trasvase de costo. No es un
   error: es lo que hay que leer, porque mover el costo de una ventana a otra no recupera margen.

Uso:

    python3 tools/resource_map.py --elf build/felucca.elf --json build/resources.json
    python3 tools/margin_gate.py --resources build/resources.json
    python3 tools/margin_gate.py --resources build/resources.json --allow-growth RAM=200
    python3 tools/margin_gate.py --resources build/resources.json --write --commit <sha>

`--write` sólo escribe el baseline si todas las reglas dan verde: así una foto nueva nunca nace de una medición que
todavía no pasó los gates.
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT / "tests" / "margin_baseline.json"
PREVENT = 1024          # B: the smallest real movement between two phases in these windows
TRANSFER = 512          # B: a move this wide in two opposite directions is a transfer of cost


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def windows(res):
    """{name: {used, window, free, floor}} for every region the map reports."""
    out = {}
    for name, r in (res.get("regions") or {}).items():
        if not isinstance(r, dict):
            continue
        out[name] = {
            "used": r.get("used"),
            "window": r.get("window"),
            "free": r.get("free"),
            "floor": r.get("floor"),
        }
    return out


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--resources", required=True, help="JSON from tools/resource_map.py --json")
    ap.add_argument("--baseline", default=str(BASELINE))
    ap.add_argument("--allow-growth", action="append", default=[],
                    metavar="WINDOW=BYTES", help="this commit spends this much of that window's margin, on purpose")
    ap.add_argument("--write", action="store_true", help="write the baseline (only when everything passes)")
    ap.add_argument("--commit", default="", help="the commit the ELF came from, recorded with --write")
    a = ap.parse_args(argv)

    res = load(a.resources)
    now = windows(res)
    if not now:
        print("margin gate: no regions in %s" % a.resources)
        return 2
    allowed = {}
    for item in a.allow_growth:
        k, _, v = item.partition("=")
        try:
            allowed[k.strip().upper()] = int(v)
        except ValueError:
            print("margin gate: --allow-growth wants WINDOW=BYTES, got %r" % item)
            return 2

    base = {}
    bpath = Path(a.baseline)
    if bpath.exists():
        base = load(bpath).get("windows", {})

    bad = 0
    tight = 0
    grew = 0
    print("margin gate: %d ventana(s), baseline %s" % (len(now), Path(a.baseline).name if base else "(ninguno)"))
    for name in sorted(now):
        w = now[name]
        free, floor, used = w["free"], w["floor"], w["used"]
        if free is None:
            continue
        note = ""
        if floor is not None and free < floor:
            print("FAIL  %-8s libre %6d, suelo %6d: por debajo del piso" % (name, free, floor))
            bad += 1
            continue
        if floor is not None and free - floor < PREVENT:
            print("WARN  %-8s libre %6d, suelo %6d: quedan %d B de reserva preventiva (%d)"
                  % (name, free, floor, free - floor, PREVENT))
            tight += 1
        if name in base:
            d = base[name]["free"] - free          # >0: this commit ate margin
            if d > allowed.get(name, 0):
                print("FAIL  %-8s libre %6d, baseline %6d (%+d): consume margen sin decirlo (--allow-growth %s=%d)"
                      % (name, free, base[name]["free"], -d, name, d))
                bad += 1
                continue
            if d:
                note = " (%+d contra el baseline, autorizado %d)" % (-d, allowed.get(name, 0))
        print("ok    %-8s usado %7s / %-7s libre %6s%s" % (name, used, w["window"], free, note))

    # cost transfers: one windows gives, another one takes
    ups = [n for n in base if n in now and now[n]["free"] is not None and now[n]["free"] - base[n]["free"] >= TRANSFER]
    downs = [n for n in base if n in now and now[n]["free"] is not None
             and base[n]["free"] - now[n]["free"] >= TRANSFER]
    if ups and downs:
        print("note: trasvase de costo: gana %s, pierde %s -- mover el costo no es recuperar margen"
              % (", ".join(sorted(ups)), ", ".join(sorted(downs))))
        grew += 1

    if a.write:
        if bad:
            print("margin gate: baseline NO escrito: hay %d fallo(s)" % bad)
            return 1
        snap = {"commit": a.commit or res.get("elf", ""), "windows": {n: now[n] for n in sorted(now)}}
        bpath.parent.mkdir(parents=True, exist_ok=True)
        with open(bpath, "w", encoding="utf-8", newline="\n") as f:
            json.dump(snap, f, indent=1, sort_keys=True)
            f.write("\n")
        print("margin gate: baseline escrito en %s" % bpath)
        return 0

    print("margin gate: %d fallo(s), %d ventana(s) justa(s), %d trasvase(s)" % (bad, tight, grew))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
