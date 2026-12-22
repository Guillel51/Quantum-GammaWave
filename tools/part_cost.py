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


def windows(elf):
    """{símbolo: ventana} -- en qué ventana cayó cada símbolo, leído del mismo ELF (readelf, no supuesto).

    La sección importa: el peine `comb_buf` vive en POOL y `trk`/`eng_arena` en .bss, así que una parte
    nueva no cuesta lo mismo en cada ventana. El modelo lo suponía y le cargaba el peine entero a la RAM
    de 96 KiB (1 024 B de más, medido contra este mismo ELF).
    """
    rd = tool("readelf")
    if rd is None:
        return {}
    out = subprocess.run([rd, "-SW", elf], capture_output=True, text=True)
    if out.returncode:
        return {}
    names = {}
    for ln in out.stdout.splitlines():
        m = re.match(r"^\s*\[\s*(\d+)\]\s+(\S+)", ln)
        if m:
            names[int(m.group(1))] = m.group(2)
    out = subprocess.run([rd, "-sW", elf], capture_output=True, text=True)
    where = {}
    for ln in out.stdout.splitlines():
        f = ln.split()
        if len(f) < 8 or not f[0].rstrip(":").isdigit():
            continue
        try:
            sec = names.get(int(f[6]), "")
        except ValueError:
            continue
        w = ("pool" if sec.startswith(".pool") else "lowbuf" if sec.startswith(".lowbuf") else
             "ram" if sec.startswith((".bss", ".sbss", ".data")) else None)
        if w:
            where[f[7]] = w
    return where


def free_margins():
    """Lo que resource_map.py midió de este mismo ELF, si está su JSON al lado."""
    p = os.path.join(ROOT, "build", "resources.json")
    if not os.path.exists(p):
        return None
    with open(p, encoding="utf-8") as f:
        return json.load(f)


def stale_margins(elf):
    """True si el resources.json que escribio resource_map es mas viejo que el ELF que se mide.

    Un JSON de tres dias hizo que --parts 6 dijera 672 B de margen de POOL donde habia 4 768 B: la comparacion contra
    los pisos tiene que ser sobre el mismo build que se esta leyendo, o se reporta bloqueada.
    """
    p = os.path.join(ROOT, "build", "resources.json")
    try:
        return os.path.getmtime(p) < os.path.getmtime(elf)
    except OSError:
        return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=os.path.join(ROOT, "build", "felucca.elf"))
    ap.add_argument("--parts", type=int, default=None, help="partes que el build tendría que tener")
    ap.add_argument("--move", action="append", default=[], metavar="SYM:A>B",
                    help="mueve el símbolo (tamaño leído del ELF) de la ventana A a la B: ram, pool, lowbuf")
    ap.add_argument("--free", action="append", default=[], metavar="WIN:N",
                    help="N B que una unión ya hecha en el código le devuelve a la ventana WIN")
    a = ap.parse_args()
    if not os.path.exists(a.elf):
        print("part_cost: no %s (un build primero: AC791N en CI/WSL2, o el host)" % a.elf)
        return 2

    npart, ntrk, nvoice = constants()
    sz, _ = symbols(a.elf)
    win = windows(a.elf)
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
    per_win = {"ram": 0, "pool": 0, "lowbuf": 0}
    for name, _ in PER_PART:
        each = sz[name] // npart
        per_part += each
        per_win[win.get(name, "ram")] += each
        print("  %-10s %7d B / %d = %6d B por parte  (%s)" % (name, sz[name], npart, each, win.get(name, "ram")))
    per_slot = 0
    for name in PER_SLOT:
        each = sz[name] / float(vpooln)
        per_slot += int(round(each))
        per_win[win.get(name, "ram")] += int(round(each))
        print("  %-10s %7d B / %d = %6.0f B por slot  (%s)" % (name, sz[name], vpooln, each, win.get(name, "ram")))
    print("  una parte más, hoy: %d B (estructuras) + %d B (un slot de pool por parte) = %d B"
          % (per_part, per_slot, per_part + per_slot))

    if a.parts is None:            # informative run (local_session.sh): report, do not judge
        print("  pasa --parts N para comprobar si N partes entran por encima de los pisos")
        return 0

    rep = free_margins()
    if rep is not None and stale_margins(a.elf):
        print("  (build/resources.json es mas viejo que el ELF: no se compara contra los pisos.")
        print("   Regeneralo desde este ELF: python3 tools/resource_map.py --json build/resources.json)")
        return 2
    if rep is None:
        print("  (sin build/resources.json no se compara contra los pisos: resource_map.py lo escribe)")
        return 0

    ram = rep.get("regions", {}).get("RAM", {})
    pool = rep.get("regions", {}).get("POOL", {})
    low = rep.get("lowbuf") or rep.get("regions", {}).get("LOWBUF") or {}
    if not low.get("window"):
        low = dict(rep.get("regions", {}).get("LOWBUF") or {}, **low)
    if not ram or not pool:
        print("  (el resources.json no tiene las ventanas RAM/POOL)")
        return 0
    want = a.parts if a.parts is not None else npart + 1
    add = max(0, want - npart)
    used = {"ram": rep["ram"]["data_bss"] + add * per_win["ram"],
            "pool": pool["used"] + add * per_win["pool"],
            "lowbuf": low.get("used", 0) + add * per_win["lowbuf"]}
    cap = {"ram": (rep["ram"]["budget"], ram.get("floor") or 0),
           "pool": (pool.get("window", 0), pool.get("floor") or 0),
           "lowbuf": (low.get("window", 0), low.get("floor") or 0)}
    for mv in a.move:                     # un símbolo que cambia de ventana: tamaño del ELF, cambio del código
        sym, _, rest = mv.partition(":")
        src, _, dst = rest.partition(">")
        if sym not in sz or src not in used or dst not in used:
            print("part_cost: --move %s no se puede leer (símbolo o ventana)" % mv)
            return 2
        used[src] -= sz[sym]
        used[dst] += sz[sym]
        print("  movido %s: %d B de %s a %s" % (sym, sz[sym], src, dst))
    for fr in a.free:                     # una unión ya hecha: su prueba vive en el comentario del código
        w, _, n = fr.partition(":")
        if w not in used:
            print("part_cost: --free %s no se puede leer" % fr)
            return 2
        used[w] -= int(n)
        print("  liberado: %s B en %s" % (n, w))
    print("  con %d partes: RAM .data+.bss %d de %d (piso %d), pool %d de %d (piso %d), lowbuf %d de %d (piso %d)"
          % (want, used["ram"], *cap["ram"], used["pool"], *cap["pool"], used["lowbuf"], *cap["lowbuf"]))
    bad, short = [], {}
    for w in ("ram", "pool", "lowbuf"):
        window, floor = cap[w]
        if window and used[w] > window - floor:
            bad.append(w)
            short[w] = used[w] - (window - floor)
    if bad:
        print("  NO ENTRA en %s: faltan %s B por encima del piso; hay que liberarlos antes"
              % ("/".join(bad).upper(), ", ".join("%d en %s" % (short[w], w) for w in bad)))
        return 1
    print("  entra: quedan %s B de margen por encima de los pisos"
          % ", ".join("%d en %s" % (cap[w][0] - cap[w][1] - used[w], w) for w in ("ram", "pool", "lowbuf") if cap[w][0]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
