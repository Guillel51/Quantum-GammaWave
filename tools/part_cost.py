#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 1 2026-12-05) QUÉ CUESTA UNA PARTE MÁS, LEÍDO DEL LINK, NO ESTIMADO.

`tools/resource_map.py` dice cuánto queda libre en cada ventana. Este dice cuánto costaría la parte
siguiente -- la pregunta de §3 de la fase: cinco pistas de síntesis y una de batería comparten 12
voces, y la sexta parte se quitó en v2.42.1 porque costaba RAM. Antes de volver a ponerla hay que
saber si entra, y ese número sale de los símbolos que el linker escribió:

  trk[NPART]            el estado por parte (core.h track_t)
  eng_arena[NTRK]       la arena del motor activo por pista (ENG_ARENA_BYTES)
  comb_buf[NPART]       el peine por parte (voice.c)
  vpool[VPOOLN]         el pool de voces, que crece con NPART (VPOOLN = NVOICE + NPART)
  slot_arena[VPOOLN]    el estado por slot de los motores de voz

La clase de la medición es la del ELF que se le pasa: un build AC791N (salida del linker de destino)
o el build host, si es lo que hay. Nunca es una lectura de una unidad. Sin ELF no inventa nada: sale
con 2 y lo dice.

  python3 tools/part_cost.py                        # lee build/felucca.elf
  python3 tools/part_cost.py --parts 6              # ¿entra la sexta? (sale 1 si rompe un piso)
  python3 tools/part_cost.py --elf otra/elf --parts 6
"""
import argparse
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# los símbolos que crecen con el número de partes, y con qué factor
PER_PART = [
    ("trk", "trk"),            # 1 array de NPART
    ("eng_arena", "eng_arena"),  # NTRK
    ("comb_buf", "comb_buf"),  # NPART
]
PER_SLOT = ["vpool", "slot_arena"]   # VPOOLN = NVOICE + NPART: +1 slot por parte


def tool(name):
    """elfutils' readelf, the pi32v2 one, or LLVM's: the first that runs."""
    cands = [name]
    jt = os.environ.get("JIELI_TOOLCHAIN", "")
    if jt:
        cands.append(os.path.join(jt, "bin", "pi32v2-linux-" + name))
    if name == "nm":
        cands += ["llvm-nm", "llvm-nm.exe", "nm.exe"]
    else:
        cands += ["llvm-readelf", "llvm-readelf.exe", "readelf.exe"]
    for p in cands:
        try:
            subprocess.run([p, "--version"], capture_output=True, check=True)
            return p
        except Exception:
            continue
    return None


def constants():
    """NPART, NTRK y NVOICE, leídos de core.h: la fuente, no una copia."""
    src = open(os.path.join(ROOT, "firmware", "src", "core.h"), encoding="utf-8").read()

    def one(name, default):
        m = re.search(r"^#define\s+%s\s+(\d+)" % name, src, re.M)
        return int(m.group(1)) if m else default

    npart = one("NPART", 5)
    ntrk = one("NTRK", npart)
    nvoice = one("NVOICE", 12)
    return npart, ntrk, nvoice


def symbols(elf):
    """{name: size} de los símbolos OBJECT que el linker colocó, con el tamaño que les dio."""
    nm = tool("nm")
    if nm is None:
        raise SystemExit("part_cost: no hay nm (elfutils, pi32v2 o llvm-nm) en este host")
    out = subprocess.run([nm, "--print-size", elf], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("part_cost: nm falló: " + out.stderr.strip())
    sz, typ = {}, {}
    for ln in out.stdout.splitlines():
        m = re.match(r"^[0-9A-Fa-f]+\s+([0-9A-Fa-f]+)\s+(\S)\s+(\S+)$", ln)
        if m:
            size, kind, name = int(m.group(1), 16), m.group(2), m.group(3)
            sz[name] = size
            typ[name] = kind
    return sz, typ


def free_margins():
    """Lo que resource_map.py midió de este mismo ELF, si está su JSON al lado."""
    p = os.path.join(ROOT, "build", "resources.json")
    if not os.path.exists(p):
        return None
    with open(p, encoding="utf-8") as f:
        return json.load(f)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=os.path.join(ROOT, "build", "felucca.elf"))
    ap.add_argument("--parts", type=int, default=None, help="partes que el build tendría que tener")
    a = ap.parse_args()
    if not os.path.exists(a.elf):
        print("part_cost: no %s (un build primero: AC791N en CI/WSL2, o el host)" % a.elf)
        return 2

    npart, ntrk, nvoice = constants()
    sz, _ = symbols(a.elf)
    vpooln = nvoice + npart

    print("part cost model: %s" % os.path.relpath(a.elf, ROOT))
    print("  constants: NPART %d  NTRK %d  NVOICE %d  VPOOLN %d" % (npart, ntrk, nvoice, vpooln))
    if npart <= 0:
        print("part_cost: NPART %d no divide" % npart)
        return 2
    missing = [n for n, _ in PER_PART] + PER_SLOT
    missing = [n for n in missing if n not in sz]
    if missing:
        print("part_cost: faltan símbolos en este ELF: %s (¿otro build?)" % ", ".join(missing))
        return 2

    per_part = 0
    for name, _ in PER_PART:
        each = sz[name] // npart
        per_part += each
        print("  %-10s %7d B / %d = %6d B por parte" % (name, sz[name], npart, each))
    per_slot = 0
    for name in PER_SLOT:
        each = sz[name] / float(vpooln)
        per_slot += int(round(each))
        print("  %-10s %7d B / %d = %6.0f B por slot" % (name, sz[name], vpooln, each))
    print("  una parte más, hoy: %d B (estructuras) + %d B (un slot de pool por parte) = %d B"
          % (per_part, per_slot, per_part + per_slot))

    if a.parts is None:            # informative run (local_session.sh): report, do not judge
        print("  pasa --parts N para comprobar si N partes entran por encima de los pisos")
        return 0

    rep = free_margins()
    if rep is None:
        print("  (sin build/resources.json no se compara contra los pisos: resource_map.py lo escribe)")
        return 0

    ram = rep.get("regions", {}).get("RAM", {})
    pool = rep.get("regions", {}).get("POOL", {})
    if not ram or not pool:
        print("  (el resources.json no tiene las ventanas RAM/POOL)")
        return 0
    want = a.parts if a.parts is not None else npart + 1
    extra = (want - npart) * (per_part + per_slot) if want > npart else 0
    # el pool crece un slot por parte nueva; el resto de la parte va a .bss
    ram_after = rep["ram"]["data_bss"] + (want - npart) * per_part
    pool_after = pool["used"] + (want - npart) * per_slot
    print("  con %d partes: RAM .data+.bss %d B de %d (piso %s) y pool %d de %d (piso %s)"
          % (want, ram_after, rep["ram"]["budget"], ram.get("floor"), pool_after, pool.get("window"),
             pool.get("floor")))
    bad = []
    if ram_after > rep["ram"]["budget"] - (ram.get("floor") or 0):
        bad.append("RAM")
    if pool_after > pool.get("window", 0) - (pool.get("floor") or 0):
        bad.append("POOL")
    if bad:
        free_now = rep["ram"]["budget"] - rep["ram"]["data_bss"] - (ram.get("floor") or 0)
        print("  NO ENTRA en %s: faltan %d B de margen por encima del piso; hay que liberarlos antes"
              % ("/".join(bad), max(0, extra - free_now)))
        return 1
    print("  entra: quedan %d B de margen por encima del piso en RAM" % (free_now - extra))
    return 0


if __name__ == "__main__":
    sys.exit(main())
