#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE XIP AUDIT: where the bytes are, what changed, and what is duplicated.

(FASE 3.5, 2026-12-03) Every size phase so far started by reading `readelf` by hand and guessing which of the 1 500
functions and 700 constant blobs was worth attacking. This tool answers that from the linked image, reproducibly:

  * per-section sizes (code, constants, RAMTEXT, .data/.bss, .pool, .lowbuf, .noinit);
  * the biggest functions and the biggest constant objects;
  * exact duplicate functions (same normalized instruction stream) and the bytes a merge could give back;
  * duplicate constant windows between two named tables (a table copied into two modules);
  * (FASE 1/7) the relocation report: how many REL/RELA records each section carries and how many bytes of the
    image they are (a 32-bit absolute slot is 4 B), by section and by target symbol -- that is the bill the TP/GP
    pointer tables pay, and it is what a table turned into indices would give back;
  * a JSON snapshot of every symbol's size, and `--diff OLD.json` to see what grew or shrank between two builds,
    by symbol and by section. That is what `tests/xip_gate.py` uses to stop a commit that quietly costs XIP.

It reads only the ELF and the disassembly the build already writes (`build/felucca.dis`); it never runs the
compiler and never changes a file unless `--save` is asked for.

  xip_audit.py [--elf build/felucca.elf] [--dis build/felucca.dis] [--top N] [--relocs]
               [--save build/xip_snapshot.json [--accept-below-ideal "why"]] [--diff OLD.json] [--json]
"""
import argparse
import collections
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IDEAL = 4096                              # (docs/RELEASE_POLICY.md) the XIP band a re-baseline may not spend from
TEXT = ".text"
CONST_SECTION = "1"                       # (readelf index) .text, where -Oz puts the constants too
LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
SEC = re.compile(r"\s*\[\s*\d+\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)")


def readelf(*args):
    out = subprocess.run(["readelf", *args], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("xip_audit: readelf failed: " + out.stderr.strip())
    return out.stdout


def sections(elf):
    """{name: (addr, offset, size)} from `readelf -SW`"""
    found = {}
    for line in readelf("-SW", str(elf)).splitlines():
        m = SEC.match(line)
        if m:
            found[m.group(1)] = (int(m.group(3), 16), int(m.group(4), 16), int(m.group(5), 16))
    return found


def symbols(elf):
    """[(addr, size, name, kind, sec_index)] for every sized symbol the image defines"""
    out = []
    for line in readelf("-sW", str(elf)).splitlines():
        f = line.split()
        if len(f) < 8 or f[3] not in ("FUNC", "OBJECT") or f[6] == "UND":
            continue
        try:
            size, addr = int(f[2], 0), int(f[1], 16)
        except ValueError:
            continue
        if size:
            out.append((addr, size, f[7], f[3], f[6]))
    return out


def disassembly(path):
    """{function: [normalized instruction text]} -- addresses and immediates normalized away"""
    funcs, cur = {}, None
    for line in path.read_text(errors="ignore").splitlines():
        m = LABEL.match(line.strip())
        if m:
            cur = m.group(1)
            funcs.setdefault(cur, [])
            continue
        m = INSN.match(line)
        if m and cur is not None:
            t = m.group(3).strip()
            # (2026-12-14) THE CALLEE IS PART OF THE BODY. The addresses and the immediates go, the name of what a
            # call or a tail jump reaches does not: `rng_range` and `grr` are the same five instructions around a
            # different generator (`rng` and `gr`), and `tl_take` / `steps_sig` end in `memcpy` and in `fnv`. With
            # the target erased the report called all three pairs duplicates; a merge of any of them changes the
            # random stream or the bytes. Six pairs became three and 136 B of "recoverable" XIP became 32.
            tgt = re.search(r"\b(?:call|goto)\b[^<]*<\s*([^ :>]+)", t)
            t = re.sub(r"0x[0-9a-f]+|\b\d+ <[^>]*>|<[^>]*>|#-?\d+", "#", t)
            funcs[cur].append(t + (" ->" + tgt.group(1) if tgt else ""))
    return funcs


def relocations(elf):
    """{section: [count, bytes]} and the symbols the absolute slots point at, from `readelf -rW`"""
    per, targets = collections.Counter(), collections.Counter()
    section, count = None, 0
    for line in readelf("-rW", str(elf)).splitlines():
        if line.startswith("Relocation section"):
            if section is not None:
                per[section] = count
            m = re.search(r"'(\S+?)'", line)
            section, count = (m.group(1) if m else "?"), 0
            continue
        f = line.split()
        if len(f) >= 5 and re.fullmatch(r"[0-9a-f]{8}", f[0] or ""):
            count += 1
            # the last field is the addend or the target symbol, depending on the ABI
            if f[-1] and not re.fullmatch(r"[+-]?[0-9a-fx]+", f[-1]):
                targets[f[-1]] += 1
    if section is not None:
        per[section] = count
    return per, targets


def report(elf, dis_path, top):
    secs, syms = sections(elf), symbols(elf)
    text_addr, text_off, text_size = secs[TEXT]
    code = [s for s in syms if s[4] == CONST_SECTION and s[3] == "FUNC"]
    const = [s for s in syms if s[4] == CONST_SECTION and s[3] == "OBJECT"]
    print(f"xip_audit: {elf}")
    for name in (TEXT, ".ram_text", ".c1_text", ".data", ".bss", ".pool", ".c1_stacks", ".lowbuf", ".noinit"):
        if name in secs:
            print(f"  section {name:12s} {secs[name][2]:7d} B")
    print(f"  functions in .text      {len(code):5d}   {sum(s[1] for s in code):7d} B")
    print(f"  constants in .text      {len(const):5d}   {sum(s[1] for s in const):7d} B")
    print("  the biggest functions:")
    for size, name in sorted(((s[1], s[2]) for s in code), reverse=True)[:top]:
        print(f"    {size:6d} B  {name}")
    print("  the biggest constant blobs:")
    for size, name in sorted(((s[1], s[2]) for s in const), reverse=True)[:top]:
        print(f"    {size:6d} B  {name}")
    print(f"  duplicate functions (same instruction stream, >= 16 B):")
    funcs = disassembly(dis_path) if dis_path and dis_path.exists() else {}
    groups = collections.defaultdict(list)
    for addr, size, name, kind, _ in code:
        body = funcs.get(name)
        if body and size >= 16:
            groups[hashlib.md5("\n".join(body).encode()).hexdigest()].append((size, name))
    dupes = 0
    for g in sorted(groups.values(), key=lambda g: -sum(s for s, _ in g)):
        if len(g) > 1:
            g.sort(reverse=True)
            dupes += sum(s for s, _ in g[1:])
            print("    " + ", ".join(f"{n} ({s} B)" for s, n in g) + f" -> {sum(s for s, _ in g[1:])} B")
    print(f"    a merge would give back {dupes} B")
    print("  duplicate constant windows (>= 64 B, two differently named tables):")
    seen, hits = {}, 0
    for addr, size, name, kind, _ in sorted((s for s in const if s[1] >= 64), key=lambda s: -s[1]):
        off = text_off + (addr - text_addr)
        raw = Path(elf).read_bytes()[off:off + size]
        for length in (512, 256, 128, 64):
            step = max(1, size // length)
            for i in range(0, max(1, size - length + 1), step):
                h = hashlib.md5(raw[i:i + length]).digest()
                if h in seen and seen[h][0] != name:
                    print(f"    {length} B  {seen[h][0]}  <->  {name}")
                    hits += 1
                    break
                seen.setdefault(h, (name,))
            if hits and seen.get(h) == (name,) and size < length * 2:
                break
    if not hits:
        print("    none")
    return {"sections": {k: v[2] for k, v in secs.items()},
            "symbols": {name: {"size": size, "kind": kind} for _, size, name, kind, _ in syms}}


def xip_free():
    """the XIP window's free bytes, from the map the build just wrote (resource_map.py -> resources.json)"""
    path = ROOT / "build" / "resources.json"
    if not path.exists():
        return None
    try:
        return json.loads(path.read_text()).get("regions", {}).get("XIP", {}).get("free")
    except (ValueError, OSError):
        return None


def main(argv=None):
    ap = argparse.ArgumentParser(add_help=True)
    ap.add_argument("--elf", default=str(ROOT / "build" / "felucca.elf"))
    ap.add_argument("--dis", default=str(ROOT / "build" / "felucca.dis"))
    ap.add_argument("--top", type=int, default=15)
    ap.add_argument("--save")
    ap.add_argument("--accept-below-ideal", metavar="WHY",
                    help="save the snapshot even though the XIP window is under the ideal band (recorded in the file)")
    ap.add_argument("--diff", help="a snapshot written by --save to compare against")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--relocs", action="store_true", help="(FASE 1/7) the relocation bill, by section and target")
    a = ap.parse_args(argv)
    elf, dis = Path(a.elf), Path(a.dis)
    if not elf.exists():
        raise SystemExit(f"xip_audit: no such ELF: {elf} (build first)")
    snap = report(elf, dis, a.top)
    if a.save:
        # (v3.0.5) A RE-BASELINE IS NOT AN ACCOUNTING ENTRY. The snapshot is the zero the gate measures growth against,
        # so saving it while the window is under the ideal band turns every byte of debt into "the new normal" and the
        # gate goes green on the next commit no matter what it cost. v2.42.57 did exactly that with +160 B. The ideal
        # band is a condition of the save now: recover the bytes, or say in the file why they are being spent.
        free = xip_free()
        if free is not None and free < IDEAL and not a.accept_below_ideal:
            raise SystemExit(
                f"xip_audit: refusing to save the snapshot: the XIP window has {free} B free, "
                f"{IDEAL - free} B under the ideal band ({IDEAL} B).\n"
                f"  Recover the bytes first (the gate cannot see growth once the snapshot moves), or pass\n"
                f"  --accept-below-ideal \"why these bytes are spent\" and the reason is written into the snapshot.")
        snap["xip"] = {"free": free, "ideal": IDEAL,
                       "under_ideal": None if free is None else max(0, IDEAL - free),
                       "accepted_below_ideal": a.accept_below_ideal}
        Path(a.save).write_text(json.dumps(snap, indent=1, sort_keys=True) + "\n")
        print(f"xip_audit: snapshot saved to {a.save}"
              + (f" (accepted below the ideal band: {free} B free, {IDEAL - free} B short)"
                 if free is not None and free < IDEAL else ""))
    if a.diff:
        old = json.loads(Path(a.diff).read_text())
        oldx = {k: v["size"] for k, v in old["symbols"].items()}
        rows = []
        for name, v in snap["symbols"].items():
            was = oldx.get(name, 0)
            if was != v["size"]:
                rows.append((v["size"] - was, name, was, v["size"]))
        rows.sort()
        grew = sum(d for d, _, _, _ in rows if d > 0)
        shrank = sum(d for d, _, _, _ in rows if d < 0)
        print(f"  changes against {a.diff}: {len(rows)} symbols, {shrank:+d} B shrank, {grew:+d} B grew, "
              f"net {-shrank - grew:+d} B of XIP won")
        for d, name, was, now in rows[:a.top]:
            print(f"    {d:+6d} B  {name} ({was} -> {now})")
        for name in sorted(set(old["sections"]) | set(snap["sections"])):
            was, now = old["sections"].get(name, 0), snap["sections"].get(name, 0)
            if was != now:
                print(f"    section {name:12s} {was:7d} -> {now:7d} ({now - was:+d} B)")
    if a.relocs:
        per, targets = relocations(elf)
        total = sum(per.values())
        if not total:
            # the linked image carries none: the loader's own copy of .data is the bill (every 4-byte pointer slot
            # in TP/GP is initialised by the loader, not by a dynamic relocation record). Reported, not invented.
            print("the relocation bill: none in the linked image -- TP/GP's pointer slots are .data the loader copies "
                  "(4 B each), not dynamic relocation records.")
            if a.json:
                print(json.dumps(snap, sort_keys=True))
            return 0
        print(f"the relocation bill ({total} records, {total * 4} B of absolute slots):")
        for name in sorted(per, key=lambda k: -per[k])[:a.top]:
            print(f"  {per[name]:6d}  {name}")
        print("the symbols the absolute slots point at:")
        for name in sorted(targets, key=lambda k: -targets[k])[:a.top]:
            print(f"  {targets[name]:6d}  {name}")
    if a.json:
        print(json.dumps(snap, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
