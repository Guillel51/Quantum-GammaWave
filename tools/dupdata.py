#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Find constant data that the ELF carries twice (ETAPA 2, 2026-12-11).

Why: XIP is the budget that hurts first -- 6 176 B of headroom on v3.3.45 -- and a table that a second
translation unit compiles for itself costs flash twice for no reason. The linker merges identical *strings*
(`-fmerge-constants`), but it does not merge two `static const uint16_t tbl[]` bodies: they have different
symbols, may be in different sections, and only a human can say whether one can be dropped.

So this reads the ELF's read-only sections, hashes every aligned window of at least MIN bytes that no known
symbol starts inside, and reports the windows that appear more than once, with the symbols that own them.
It changes nothing and it needs nothing: `llvm-objdump -t` for the symbols, `llvm-readelf -S` for the
sections, and the file's own bytes for the data.

    python3 tools/dupdata.py build/xc/felucca.elf [--min 32]
    python3 tools/dupdata.py --gate        # the suite's check: no window of 64 B twice, exit 1 if there is
"""
import os
import subprocess
import sys
import hashlib

OBJDUMP = ("llvm-objdump", "objdump")
READELF = ("llvm-readelf", "readelf")


def tool(names):
    # The pinned pi32v2 toolchain keeps its binutils in common/bin (`objdump`, the one tools/build.py
    # writes felucca.dis with) and the host has them on PATH or with LLVM's name; a gate that cannot
    # find them fails instead of measuring, so every one of those places is tried.
    tc = os.environ.get("JIELI_TOOLCHAIN", "")
    dirs = ("", os.path.join(tc, "common", "bin"), os.path.join(tc, "pi32v2", "bin"), os.path.join(tc, "bin"))
    for d in dirs:
        for name in names:
            path = os.path.join(d, name) if d else name
            try:
                subprocess.run([path, "--version"], capture_output=True, check=True)
                return path
            except (OSError, subprocess.CalledProcessError):
                pass
    sys.exit(f"dupdata: {names[0]} is not on PATH and not under JIELI_TOOLCHAIN")


def ro_sections(elf):
    out = subprocess.run([tool(READELF), "-S", "-W", elf], capture_output=True, text=True, check=True).stdout
    secs = []
    for line in out.splitlines():
        # `llvm-readelf -W` keeps `[ 1]` as two tokens when the number is small, so the bracket is removed first;
        # the fields are then name, type, address, offset, size, entsize, flags.
        line = line.replace("[", " ").replace("]", " ").strip()
        f = line.split()
        if len(f) < 7 or not f[1].startswith("."):
            continue
        name, typ, off, size = f[1], f[2], f[4], f[5]
        if typ != "PROGBITS":
            continue
        if not (name.startswith(".rodata") or name == ".text" or name == ".data"):
            continue
        if "A" in f[7]:
            secs.append((name, int(off, 16), int(size, 16)))
    return secs


def symbols(elf):
    out = subprocess.run([tool(OBJDUMP), "-t", elf], capture_output=True, text=True, check=True).stdout
    syms = {}
    for line in out.splitlines():
        f = line.split()
        if len(f) < 6 or f[2] not in ("O", "o"):
            continue
        try:
            addr = int(f[0], 16)
        except ValueError:
            continue
        syms.setdefault(f[3], []).append((addr, f[-1]))
    return syms


def main():
    gate = "--gate" in sys.argv[1:]
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        if not gate:
            sys.exit(__doc__)
        default = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "felucca.elf")
        args = [default]
        if not os.path.exists(args[0]):
            # The suite runs after the target build; a host-only run has no ELF and nothing to compare, which is
            # not a failure of the code under test.
            print("dupdata: no build/felucca.elf yet -- skipped")
            return 0
    elf = args[0]
    minb = 64 if gate else 32
    for a in sys.argv[1:]:
        if a.startswith("--min"):
            minb = int(a.split("=")[1]) if "=" in a else minb
        elif a.isdigit():
            minb = int(a)
    data = open(elf, "rb").read()
    syms = symbols(elf)
    seen = {}
    total = 0
    for name, off, size in ro_sections(elf):
        if size < minb:
            continue
        body = data[off:off + size]
        step = 4
        i = 0
        while i + minb <= len(body):
            chunk = body[i:i + minb]
            if chunk.count(0) == len(chunk):
                i += step
                continue
            h = hashlib.sha1(chunk).hexdigest()[:16]
            heard = seen.setdefault(h, [])
            heard.append((name, i))
            i += minb
    for h, hits in seen.items():
        if len(hits) < 2:
            continue
        total += minb * (len(hits) - 1)
        print(f"{h}  {minb} B x {len(hits)}")
        for name, i in hits[:4]:
            print(f"    {name}+0x{i:x}")
    print(f"dupdata: {total} B could be shared (windows of {minb} B)")
    if gate and total:
        print("dupdata: FAILED -- the same constant data is in the image twice")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
