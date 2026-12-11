#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""EL MARGEN SE AVISA ANTES DE LLEGAR AL LÍMITE, NO DESPUÉS.

El repositorio ya sabe si una ventana se pasó (`tools/memmap.py` lleva los límites y `tools/budget.py` los caps
por módulo). Lo que faltaba es el aviso **anterior**: un cambio que todavía entra pero que deja una ventana tan
justa que el siguiente bloqueo la rompe. Eso es lo que costó dos días de release.

Este gate no inventa límites, reservas ni números: lee los dos JSON que ya existen y los compara con una foto
commiteada, `tests/margin_baseline.json`, tomada de un ELF real que pasó todos los gates.

    tools/resource_map.py --elf ELF --json build/resources.json   regiones: used / window / free / floor
    tools/budget.py --elf ELF --json                              ventanas: free / reserve / ok
                                                                  y módulos: xip / cap

Las ventanas y los módulos se cruzan: `budget.py` da el `reserve` de cada ventana y el `cap` de cada módulo,
`resource_map.py` da el `floor` de cada región. Una ventana se juzga contra los dos, no contra el más flojo.

Reglas, en orden:

1. **Suelo**: si el libre de una región baja de su `floor`, FALLA. Es el límite de política, no una opinión.
2. **Reserva**: si el libre de una ventana baja del `reserve` que `budget.py` declara (o deja menos de `PREVENT`
   bytes por encima), AVISA. `PREVENT` = 1 024 B: es el menor movimiento real medido entre dos fases en esta
   ventana, así que una ventana con menos de eso ya no paga ni un cambio pequeño.
3. **Tendencia**: si el libre baja contra el baseline sin `--allow-growth`, FALLA. Un cambio que consume margen se
   anota en el mismo commit, con su medición; `--allow-growth` lo dice.
4. **Módulos**: si el código XIP de un módulo pasa su `cap`, FALLA; si crece contra el baseline sin
   `--allow-growth`, FALLA. Un módulo puede estar bajo su cap y aun así comerse el margen del siguiente.
5. **Trasvase**: si una región gana ≥512 B mientras otra pierde ≥512 B, lo informa como trasvase de costo. No es
   un error: es lo que hay que leer, porque mover el costo de una ventana a otra no recupera margen.

Uso:

    python3 tools/resource_map.py --elf build/felucca.elf --json build/resources.json
    python3 tools/budget.py --elf build/felucca.elf --json > build/budget.json
    python3 tools/margin_gate.py --resources build/resources.json --budget build/budget.json
    python3 tools/margin_gate.py --resources ... --budget ... --allow-growth RAM=200 --allow-growth "ui (the rest)=336"
    python3 tools/margin_gate.py --resources ... --budget ... --write --commit <sha>

`--write` sólo escribe el baseline si todas las reglas dan verde: así una foto nueva nunca nace de una medición
que todavía no pasó los gates.
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT / "tests" / "margin_baseline.json"
PREVENT = 1024          # B: the smallest real movement between two phases in these windows
TRANSFER = 512          # B: a move this wide in two opposite directions is a transfer of cost

# budget.py names its windows for people ("XIP (app area)", "RAM (.data+.bss)"); the map names regions for tools.
WINDOWS = {"XIP": "XIP", "RAM": "RAM", "POOL": "POOL", "LOWBUF": "LOWBUF", "NOINIT": "NOINIT"}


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


def budget_rows(bud):
    """{name: {used, window, free, reserve, ok}} from budget.py --json, on the same region names."""
    out = {}
    for r in bud.get("rows") or []:
        label = str(r.get("window", ""))
        name = WINDOWS.get(label.split(" ")[0].upper())
        if not name:
            continue
        out[name] = {
            "used": r.get("used"),
            "window": r.get("budget"),
            "free": r.get("free"),
            "reserve": r.get("reserve"),
            "ok": r.get("ok"),
        }
    return out


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--resources", required=True, help="JSON from tools/resource_map.py --json")
    ap.add_argument("--budget", default=None, help="JSON from tools/budget.py --json (windows' reserves and modules)")
    ap.add_argument("--baseline", default=str(BASELINE))
    ap.add_argument("--allow-growth", action="append", default=[],
                    metavar="WINDOW=BYTES", help="this commit spends this much of that window's margin, on purpose")
    ap.add_argument("--write", action="store_true", help="write the baseline (only when everything passes)")
    ap.add_argument("--commit", default="", help="the commit the ELF came from, recorded with --write")
    a = ap.parse_args(argv)

    res = load(a.resources)
    now = windows(res)
    bud = load(a.budget) if a.budget else {}
    rows = budget_rows(bud) if bud else {}
    for name, row in rows.items():
        # (FASE 4 2026-12-11) ONE NUMBER PER WINDOW. The two tools measure the same region and did not agree: the
        # map's XIP free was 7082 while budget.py's was 6248 for the same image, because each subtracts its own
        # idea of where the image ends. The gate reported the map's number and compared it with a baseline that
        # had been written the same way, so a build could move 148 B and look like nothing. budget.py is the one
        # that also states the reserve and the module caps, so its free/used win and the map keeps only the floor.
        if name in now:
            now[name].update({"free": row["free"], "used": row["used"], "window": row["window"],
                              "reserve": row["reserve"], "ok": row["ok"]})
        else:
            now[name] = row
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
    base_mods = load(bpath).get("modules", {}) if bpath.exists() else {}

    bad = 0
    tight = 0
    grew = 0
    print("margin gate: %d ventana(s), baseline %s" % (len(now), Path(a.baseline).name if base else "(ninguno)"))
    for name in sorted(now):
        w = now[name]
        free, floor, used = w.get("free"), w.get("floor"), w.get("used")
        if free is None:
            continue
        note = ""
        if floor is not None and free < floor:
            print("FAIL  %-8s libre %6d, suelo %6d: por debajo del piso" % (name, free, floor))
            bad += 1
            continue
        reserve = w.get("reserve")
        if reserve is not None and free < reserve:
            print("FAIL  %-8s libre %6d, reserva %6d: la ventana ya no aguanta el proximo cambio" % (name, free, reserve))
            bad += 1
            continue
        if w.get("ok") is False:
            print("FAIL  %-8s libre %6d: budget.py lo da por fuera" % (name, free))
            bad += 1
            continue
        if (floor is not None and free - floor < PREVENT) or (reserve is not None and free - reserve < PREVENT):
            ref = max([v for v in (floor, reserve) if v is not None] or [0])
            print("WARN  %-8s libre %6d, referencia %6d: quedan %d B de reserva preventiva (%d)"
                  % (name, free, ref, free - ref, PREVENT))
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
        print("ok    %-8s usado %7s / %-7s libre %6s%s" % (name, used, w.get("window"), free, note))

    # modules: a module under its cap can still eat the next module's margin
    mods = bud.get("modules") or {}
    for name in sorted(mods):
        m = mods[name]
        xip, cap = m.get("xip"), m.get("cap")
        if xip is None:
            continue
        key = name.upper()
        if cap is not None and xip > cap:
            print("FAIL  modulo %-22s xip %6d, cap %6d: por encima de su tope" % (name, xip, cap))
            bad += 1
            continue
        if name in base_mods:
            d = xip - base_mods[name]["xip"]
            if d > allowed.get(key, 0):
                print("FAIL  modulo %-22s xip %6d, baseline %6d (%+d): crece sin decirlo (--allow-growth %s=%d)"
                      % (name, xip, base_mods[name]["xip"], d, name, d))
                bad += 1
                continue
            if d:
                print("ok    modulo %-22s xip %6d%+d autorizado" % (name, xip, d))

    # cost transfers: one window gives, another one takes
    ups = [n for n in base if n in now and now[n].get("free") is not None and now[n]["free"] - base[n]["free"] >= TRANSFER]
    downs = [n for n in base if n in now and now[n].get("free") is not None
             and base[n]["free"] - now[n]["free"] >= TRANSFER]
    if ups and downs:
        print("note: trasvase de costo: gana %s, pierde %s -- mover el costo no es recuperar margen"
              % (", ".join(sorted(ups)), ", ".join(sorted(downs))))
        grew += 1

    if a.write:
        if bad:
            print("margin gate: baseline NO escrito: hay %d fallo(s)" % bad)
            return 1
        snap = {"commit": a.commit or res.get("elf", ""),
                "windows": {n: {k: now[n].get(k) for k in ("floor", "free", "used", "window", "reserve")}
                            for n in sorted(now)},
                "modules": {n: {"xip": mods[n]["xip"], "cap": mods[n].get("cap")} for n in sorted(mods)}}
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
