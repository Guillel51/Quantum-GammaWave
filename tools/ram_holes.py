#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""HUECOS ANÓNIMOS EN .bss / .pool: PADDING QUE NADIE DECLARÓ (FASE 2 2026-12-11).

`budget.py` dice cuánto queda libre en cada ventana. No dice si dentro de la ventana hay bytes que no son de nadie:
un `aligned(64)` de más, una estructura que creció a 16 por su miembro más ancho, una reserva que quedó huérfana al
mover un símbolo. Esos bytes no aparecen en ningún símbolo, así que ningún inventario los suma y ningún gate los mira.

Este gate los mira: ordena los símbolos de `.bss` y `.pool`, suma los huecos entre uno y el siguiente, y **descarta
los huecos que son espacio libre de una ventana** (los marcadores `_low_end`, `_data_start`, `_bss_start`,
`_bss_end`, `_pool_start`, `_pool_end`, y los símbolos de la pila). Lo que queda es padding real: medido hoy en
`4dcd3925`, 3 926 B de huecos de los cuales 3 624 son el libre de LOWBUF, o sea **302 B de padding** en 67 sitios.

Un padding chico crece de a poco y se come el margen sin que nadie lo vea. Esta es la guarda: si sube, se dice.

    python3 tools/ram_holes.py --elf build/felucca.elf [--json out.json] [--write]
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT / "tests" / "ram_holes_baseline.json"
# un hueco que toca uno de estos nombres es libre de ventana, no padding
MARKERS = ("_low_end", "_low_start", "_data_start", "_data_end", "_bss_start", "_bss_end",
           "_pool_start", "_pool_end", "_noinit_start", "_noinit_end", "_stack_top", "_stack_bottom")


def tool(*names):
    for n in names:
        if subprocess.run(["sh", "-c", f"command -v {n}"], capture_output=True).returncode == 0:
            return n
    return None


def objects(elf):
    nm = tool("llvm-nm") or tool("nm")
    if not nm:
        sys.exit("ram_holes: no nm on PATH")
    out = subprocess.run([nm, "--radix=d", "--print-size", str(elf)], capture_output=True, text=True).stdout
    objs = []
    for line in out.splitlines():
        f = line.split()
        if len(f) < 4 or f[2] not in ("b", "B"):
            continue
        try:
            objs.append((int(f[0]), int(f[1]), f[3]))
        except ValueError:
            continue
    objs.sort()
    return objs


def holes(objs):
    out = []
    for i in range(len(objs) - 1):
        addr, size, name = objs[i]
        nxt = objs[i + 1][0]
        gap = nxt - (addr + size)
        if not 0 < gap < 4096:
            continue
        # Un hueco de 1 KB o mas nunca es padding de alineacion: medido en dos imagenes, el padding real es de 4 a
        # 12 B. Un hueco asi es espacio libre de una ventana, y la ventana no siempre deja su marcador
        # `_low_end`/`_bss_end` junto al hueco: en el build de CI el libre de LOWBUF quedaba entre dos simbolos
        # comunes y el gate lo contaba como padding (3 911 B en vez de 258).
        if gap >= 1024:
            continue
        if name in MARKERS or objs[i + 1][2] in MARKERS:
            continue
        # un nombre que empieza con `_` es un marcador del linker; `.L_MergedGlobals.*` a la derecha SI es un
        # objeto real (55 B de padding medido vivian antes de esos simbolos).
        if name.startswith("_"):
            continue
        out.append({"gap": gap, "after": name, "before": objs[i + 1][2]})
    out.sort(key=lambda h: -h["gap"])
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--json", default=None)
    ap.add_argument("--write", action="store_true", help="escribir la baseline con lo medido")
    a = ap.parse_args()
    elf = Path(a.elf)
    if not elf.exists():
        print("ram_holes: no %s (build first)" % elf)
        return 0
    hs = holes(objects(elf))
    total = sum(h["gap"] for h in hs)
    print("ram_holes: %d hueco(s) de padding, %d B" % (len(hs), total))
    for h in hs[:6]:
        print("  %4d  %s -> %s" % (h["gap"], h["after"], h["before"]))
    payload = {"holes": len(hs), "bytes": total, "detail": hs[:40]}
    if a.write:
        BASELINE.write_text(json.dumps(payload, indent=1) + "\n")
        print("ram_holes: baseline escrita (%d B)" % total)
    if a.json:
        Path(a.json).write_text(json.dumps(payload, indent=1))
    if not BASELINE.exists():
        print("ram_holes: sin baseline, nada que comparar")
        return 0
    base = json.loads(BASELINE.read_text())
    lim = base["bytes"]
    if total > lim:
        print("FAIL  ram_holes  %d B, baseline %d (+%d): el padding crece sin decirlo" % (total, lim, total - lim))
        return 1
    print("ok    ram_holes  %d B <= baseline %d" % (total, lim))
    return 0


if __name__ == "__main__":
    sys.exit(main())
