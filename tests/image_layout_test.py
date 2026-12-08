#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The AC791N image's physical structure, measured on the ELF the target build produces.

Why this exists. The third XIP stage looked for bytes the linker and the packaging step waste:
padding between functions, alignment gaps between sections, orphan or diagnostic sections pulled
into the image, metadata, duplicated blocks in the ELF -> BIN step. Measured on the v3.3.39 image
(commit fff3a5b9) there were none:

    image  581 424 B = .text 576 632 + .ram_text 3 792 + .c1_text 148 + .data 852      (exact)
    ALLOC PROGBITS sections: those four, and nothing else (no .eh_frame, no .comment, no .rodata)
    padding between consecutive function symbols: 2 B, in 1 498 functions
    gap between .text and .ram_text in the ELF file: 2 036 B, and it is NOT in the BIN

That last line is the one that is easy to get wrong twice: the ELF's section offsets carry alignment
holes, the shipped BIN is the four sections laid end to end, so an ELF-file gap is not XIP. This test
holds the identity, so a change to app.ld, to the link order or to the ELF -> BIN step that starts
spending image bytes on something other than code and constants fails here instead of quietly eating
the app area.

What it measures: sections, sizes and inter-symbol padding in one ELF, and the BIN beside it.
What it does not: it is not a boot test and it says nothing about the device. It needs the target ELF
(`./build.sh` or CI's `ac791n-<sha>` artefact); without one it reports itself blocked.

    tests/image_layout_test.py [--require] [ELF [BIN]]     (default build/felucca.elf, build/felucca.bin)

`--require` turns the blocked path into a failure: CI has the toolchain, so no ELF there is a build
that stopped before linking, not a host that cannot build, and it must not read as a pass.
"""
import os
import subprocess
import sys

# what the BIN is made of. (3.3.40) THE TWO LAYOUTS: with the boot block packed, .ram_text and .data carry no load
# image at all and their bytes travel inside .boot_blob, so the BIN is .text + .boot_blob + .c1_text (+ .hot_text
# when the hot RAM code is on). Either composition is legal; a mix of half the boot block raw and half packed is not.
ALWAYS = {".text", ".c1_text", ".hot_text"}
RAW_BOOT = {".ram_text", ".data"}
PACKED_BOOT = {".boot_blob"}
LOADED = ALWAYS | RAW_BOOT
HEAD = 0x120                    # app_area_head: flash 0x02000000..0x02000120, outside the BIN
XIP_BASE = 0x02000000
MAX_PAD = 64                    # inter-function padding we accept (measured: 2 B in 1 498 functions)
SIZE_PAD = 32                   # a gap below this is alignment; above it, bytes a symbol does not size


def readelf():
    for name in ("llvm-readelf", "readelf", "pi32v2-readelf"):
        try:
            subprocess.run([name, "--version"], capture_output=True, check=True)
            return name
        except Exception:
            continue
    return None


def sections(tool, elf):
    out = subprocess.run([tool, "-SW", elf], capture_output=True, text=True, check=True).stdout
    rows = []
    for ln in out.splitlines():
        s = ln.strip()
        if not s.startswith("["):
            continue
        p = ln.replace("[", " ").replace("]", " ").split()
        if len(p) < 7:
            continue
        name, typ = p[1], p[2]
        try:
            addr, off, size = int(p[3], 16), int(p[4], 16), int(p[5], 16)
        except ValueError:
            continue
        flags = "".join(p[7:]) if len(p) > 7 else ""
        rows.append((name, typ, addr, off, size, flags))
    return rows


def symbols(tool, elf):
    out = subprocess.run([tool, "-sW", elf], capture_output=True, text=True, check=True).stdout
    rows = []
    for ln in out.splitlines():
        p = ln.split()
        if len(p) < 8 or p[3] not in ("FUNC", "OBJECT") or p[6] == "UND":
            continue
        try:
            rows.append((int(p[1], 16), int(p[2], 16), p[7]))
        except ValueError:
            continue
    return rows


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    require = "--require" in sys.argv
    elf = args[0] if args else "build/felucca.elf"
    binp = args[1] if len(args) > 1 else "build/felucca.bin"
    tool = readelf()
    if tool is None or not os.path.exists(elf):
        msg = (f"image layout: no target ELF at {elf} and no readelf: this host cannot build pi32v2 "
               f"(run it in CI on the ac791n-<sha> artefact)")
        if require:
            print(f"image layout: FAILED -- {msg}, and --require was asked for")
            return 1
        print(f"image layout: BLOCKED -- {msg}")
        return 0

    rows = sections(tool, elf)
    bad = []
    loaded = [(n, a, s) for n, t, a, o, s, f in rows if "A" in f and t not in ("NOBITS",) and s]
    text = next((r for r in rows if r[0] == ".text"), None)
    if text is None:
        print("image layout: FAIL -- the ELF has no .text")
        return 1
# which of the two compositions this ELF is
    names = {n for n, _, _ in loaded}
    packed = bool(PACKED_BOOT & names)
    LOADED = ALWAYS | (PACKED_BOOT if packed else RAW_BOOT)
    for name, addr, size in loaded:
        if name not in LOADED:
            bad.append(f"{name} ({size} B) is loaded into the image and is not code, RAM code, "
                       f"core-1 code, .data or the packed boot block: it spends XIP on something the "
                       f"firmware never runs")
    missing = ({PACKED_BOOT} if packed else {RAW_BOOT}) - names
    if missing:
        bad.append(f"the image no longer contains {sorted(missing)}: app.ld changed and the BIN's "
                   f"composition with it")
    if packed and (RAW_BOOT & names):
        bad.append(f"the boot block is packed and also in the image raw ({sorted(RAW_BOOT & names)}): "
                   f"the NOLOAD link put the bytes back")

    total = sum(s for n, _, s in loaded if n in LOADED)
    print(f"image layout: ELF {elf}")
    for name, addr, size in sorted(loaded, key=lambda r: r[1]):
        print(f"  {name:10s} at {addr:#010x}  {size:7d} B")
    print(f"  loaded total {total} B" + (f"; {binp} {os.path.getsize(binp)} B" if os.path.exists(binp) else ""))
    if os.path.exists(binp):
        real = os.path.getsize(binp)
        if real != total:
            bad.append(f"{binp} is {real} B and the loaded sections add up to {total} B: the ELF -> BIN "
                       f"step is adding {real - total} B of padding (or dropping bytes)")

    # .text must sit right after app_area_head; a bigger gap is flash the image starts later for nothing
    start = text[2]
    if start - XIP_BASE > HEAD:
        bad.append(f".text starts at {start:#010x}, {start - XIP_BASE - HEAD} B past app_area_head: the "
                   f"image begins later than the head ends")

    # inter-function padding: a grown alignment shows up here before it shows up in the area
    # A gap of alignment scale is padding; a bigger one is bytes a symbol does not size (the vector entry,
    # the compiler's jump tables). Only the first kind is waste, so the two are counted apart.
    top, pad, unsized, n, worst = text[2], 0, 0, 0, (0, "")
    for addr, size, name in sorted(symbols(tool, elf)):
        if not (text[2] <= addr < text[2] + text[4]) or size <= 0:
            continue
        n += 1
        if addr > top:
            g = addr - top
            if g < 32:
                pad += g
                if g > worst[0]:
                    worst = (g, name)
            else:
                unsized += g
        top = max(top, addr + size)
    print(f"  {n} sized symbols in .text; padding {pad} B (worst {worst[0]} B before {worst[1] or 'the end'}), "
          f"{unsized} B under symbols the table does not size (the vector entry and the jump tables)")
    if pad > MAX_PAD:
        bad.append(f"{pad} B of padding between functions in .text (over {MAX_PAD}): an alignment or a "
                   f"placement rule is spending image bytes")

    if bad:
        print(f"image layout: FAILED ({len(bad)} problem(s))")
        for b in bad:
            print(f"  - {b}")
        return 1
    print("image layout: ok -- the image is its four sections, end to end, with no air")
    return 0


if __name__ == "__main__":
    sys.exit(main())
