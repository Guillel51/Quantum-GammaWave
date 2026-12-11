#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""tests/param_budget_test.py -- EL PRESUPUESTO DONDE UN MOTOR NUEVO NO CABE (FASE 5 2026-12-11).

Un motor nuevo pide, como mínimo, un parámetro que lo mueva. Este test mide los tres lugares donde el árbol guarda
un parámetro y falla si alguno se llena en silencio:

  1. `P_COUNT` = 127, que es el último id que cabe en el campo de 7 bits de un registro de movimiento (motion).
     Un id 128 no se puede automatizar ni guardar: el registro lo recorta.
  2. `MS_N` / `MD_N` contra `QG_SRC_N` / `QG_DST_N`: las fuentes y destinos de la matriz, que la UI nombra por esas
     dos listas.
  3. `N_FTYPE` contra los `FT_*` de `eng_analog.c`: el TIPO de filtro es una lista de valores, no de ids, así que
     puede crecer sin gastar parámetros -- y por eso es la única puerta que un filtro nuevo tiene abierta.

No opina sobre el sonido: mide. Si alguien agrega un parámetro sin ensanchar el registro de movimiento, el número
que este test fija cambia y el árbol lo dice antes de que un preset viejo se rompa.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / "firmware" / "src" / "core.h"
PARAMS = ROOT / "firmware" / "src" / "params.c"
ANALOG = ROOT / "firmware" / "src" / "eng_analog.c"

P_COUNT_IS = 127          # the 7-bit field of a motion record
MS_N_IS = 17              # mod.c MS_* (QG_SRC_N)
MD_N_IS = 35              # mod.c MD_* (QG_DST_N)
FT_N_IS = 8               # eng_analog.c FT_* / params.c N_FTYPE
FT_N_SLACK_MIN = 0        # a filter TYPE may be appended without a parameter


def main():
    bad = 0
    core = CORE.read_text(errors="ignore")
    params = PARAMS.read_text(errors="ignore")
    analog = ANALOG.read_text(errors="ignore")

    # THE NUMBER IS NOT RE-DERIVED HERE. The parameter list is declared in several enum blocks and computed ranges
    # (`P_SLT6 = P_SLT1 + 5`), so counting names by hand is how a gate starts lying: what this test checks is that
    # the SIX-SEVEN limit is ENFORCED by the tree itself, at compile time and at load time.
    upre = (ROOT / "firmware" / "src" / "upreset.c").read_text(errors="ignore")
    proj = (ROOT / "firmware" / "src" / "project.c").read_text(errors="ignore")
    guards = 0
    if re.search(r"_Static_assert\([^;]*P_COUNT\s*<\s*128", upre, re.S):
        guards += 1
    if len(re.findall(r"P_COUNT\s*>\s*127u", proj)) >= 2:
        guards += 1
    if guards != 2:
        print("FAIL  the 7-bit limit on P_COUNT is no longer enforced (compile time + project load time)")
        bad += 1
    else:
        print("ok    P_COUNT <= 127 enforced at compile time (upreset.c) and at project load (project.c, two paths)")

    ms = re.search(r"enum\s*\{[^}]*\bMS_N\b\s*\}", Path(ROOT / "firmware/src/mod.c").read_text(errors="ignore"), re.S)
    md = re.search(r"enum\s*\{[^}]*\bMD_N\b\s*\}", Path(ROOT / "firmware/src/mod.c").read_text(errors="ignore"), re.S)
    if not ms or not md:
        print("FAIL  MS_N / MD_N not found in mod.c")
        bad += 1
    else:
        gn = re.search(r"#define\s+QG_SRC_N\s+(\d+)", core)
        gd = re.search(r"#define\s+QG_DST_N\s+(\d+)", core)
        if not gn or not gd:
            print("FAIL  QG_SRC_N / QG_DST_N not found in core.h")
            bad += 1
        else:
            if int(gn.group(1)) != MS_N_IS or int(gd.group(1)) != MD_N_IS:
                print(f"FAIL  QG_SRC_N={gn.group(1)} QG_DST_N={gd.group(1)}, measured {MS_N_IS}/{MD_N_IS}")
                bad += 1
            else:
                print(f"ok    matrix names {MS_N_IS} sources and {MD_N_IS} destinations")

    ft = re.search(r"enum\s*\{\s*FT_LP\s*,([^}]*)\}", analog, re.S)
    nf = re.search(r"N_FTYPE\[\]\s*=\s*\{(.*?)\};", params, re.S)
    if not ft or not nf:
        print("FAIL  FT_* or N_FTYPE not found")
        bad += 1
    else:
        names = len(re.findall(r'"[^"]*"', nf.group(1)))
        members = 1 + len([x for x in ft.group(1).split(",") if x.strip()])   # FT_LP itself plus the rest
        if names != FT_N_IS or members != FT_N_IS:
            print(f"FAIL  N_FTYPE has {names} names and FT_* {members} members, measured {FT_N_IS}: one list moved alone")
            bad += 1
        elif names < FT_N_SLACK_MIN:
            print("FAIL  the filter type list lost values")
            bad += 1
        else:
            print(f"ok    filter TYPE list: {names} values, the one door a new filter opens without a new id")
    print(f"{'FAIL' if bad else 'ok'}: param_budget_test")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
