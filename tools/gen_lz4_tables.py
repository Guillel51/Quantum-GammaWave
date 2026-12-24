#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 5c) THE TWO TABLES THAT LZ4 CAN GIVE BACK, FROM THE COMPILER'S OWN BYTES.

XIP is 1 644 B short of its floor and four of the five candidate tables carry pointers, so they cannot be
copied out of a compressed blob at all (a pointer in .rodata is a relocation: the bytes in the object file are
the *linked* address, not the address the .bss copy will have -- the same reason TP could not be compressed).
That leaves the two that are pure bytes:

    FM6_ROMBANK   1 408 B ->   956 B   (the built-in GW-1 keys, 11 banks x 128 B)

v2.40.0 took PRESET_NAMES out of this list and out of .bss: 3 183 B of RAM for 302 presets' text that a frame
shows a dozen of. The names are packed at six bits a character (35 distinct bytes, so six bits have room to spare)
and decoded one name at a time, on demand, by pn_name() (lz4_tab.c): 2 388 B of XIP, no .bss copy at all, and the
offsets preset_t carries keep pointing at the same character because the packing is positional. The packed table
and its alphabet go to build/gen/preset_names.h, with the same round-trip proof the LZ4 blobs get.

These are read-only tables that nothing writes, and each is only ever read through FM6_ROMBANK / AF_*_DATA /
FM6_FACTORY (fvb_rom_read copies a bank). This tool reads them from the object of the *packing*
pass (build/preset_src.o, -DQG_PRESET_SOURCE=1, the same object gen_preset_pack.py uses), checks that neither
section has a single relocation -- that check is what makes the memcpy into .bss legal -- compresses them with
tools/lz4blk.py, decompresses its own output and compares it byte for byte with the compiler's, and writes
build/gen/lz4_tables.h. The firmware's lz4_tables_init() (lz4_tab.c) rebuilds both in .bss at boot, so the
readers do not know this file exists. A table that would not survive the round trip stops the build.

  gen_lz4_tables.py OBJ DESTDIR
"""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import lz4blk                                                       # noqa: E402

TABLES = [("FM6_ROMBANK", "LZ4_FM6"),
          # (FASE 7) the two that pay: the 26 px face's bitmap blob and FM6's factory patches. Both are pure
          # bytes read through a pointer (aafont_t data / FM6_FACTORY[i]), both fit the 7 484 B of .bss free.
          ("AF_L_DATA", "LZ4_AFL"), ("AF_M_DATA", "LZ4_AFM"), ("FM6_FACTORY", "LZ4_FM6F"),
          # (FASE 8, 2026-12-02) the icons' three Huffman bit-blobs and the keycaps'. They were the last
          # tables with no copy of their own: 8 176 B of .bss that the 96 KiB window has had since the presets
          # left it, for 504 B of XIP. Appended AFTER FM6_FACTORY so the offsets the firmware already uses do not
          # move, and every one of them goes through gen_lz4_tables' byte-for-byte round trip.
          ("AI12_DATA", "LZ4_AI12"), ("AI16_DATA", "LZ4_AI16"), ("KC_DATA", "LZ4_KC"),
          # (FASE 1/3 2026-12-03) the dice's style table. It was excluded for years because of its `name` pointer;
          # that pointer was never read, so it went, and the 21 x 60 B of pure numbers now pack like the rest.
          ("DSTYLE_SRC", "LZ4_DS"),
          # (v3.3.24) the drum grids: the one pointer-free table the XIP audit still found compressible. 928 B of
          # 116 x 8 nibble cells -> 621 B, expanded into .bss by lz4_tables_init(). Appended LAST on purpose: every
          # blob before it keeps the offset it already had in LZ4_TAB_BLOB.
          ("DM_PAT", "LZ4_DM"),
          # (v3.3.25) THE 26 PX FACE, at last. FASE 8/9 left it out because its 8 920 B did not fit the .bss the
          # window had then; v3.3.24's DM_PAT move left 17 664 B there, so the copy fits with 8 744 to spare over
          # the 4 096 floor, and the face gives 432 B of XIP back. Appended LAST so every blob before it keeps the
          # offset it already had in LZ4_TAB_BLOB.
          ("AF_S_DATA", "LZ4_AFS"),
          # (DIETA XIP 2026-12-24) THE GENERATOR'S TWO POINTER-FREE TABLES. FASE 8 gave the genre rows and the role
          # recipes 16-bit offsets instead of pointers, which made them pure bytes and packable; before that a
          # relocation in either one forbade it. GENRE's 2 352 B are expanded into .lowbuf (3 624 B free over its
          # 1 024 floor) and RECIPE's 1 044 B into the pool (9 312 free over its 8 KiB floor). RECIPE_W is NOT
          # here: its 596 B would need a fourth buffer and no window has 596 B left over a floor, so it stays in
          # XIP. Appended LAST so every blob before them keeps its offset in LZ4_TAB_BLOB, and lz4_tab.c holds
          # the chain to the blob with a _Static_assert.
          ("GENRE_SRC", "LZ4_GN"), ("RECIPE_SRC", "LZ4_RP")]


def sections(obj):
    out = subprocess.run(["readelf", "-SW", str(obj)], capture_output=True, text=True)
    if out.returncode:
        raise SystemExit("gen_lz4_tables: readelf failed: " + out.stderr.strip())
    found = {}
    for line in out.stdout.splitlines():
        f = line.replace("]", "").split()
        if len(f) >= 6 and f[1].startswith(".rodata."):
            found[f[1][len(".rodata."):]] = (int(f[4], 16), int(f[5], 16))
    return found


def relocations(obj):
    out = subprocess.run(["readelf", "-rW", str(obj)], capture_output=True, text=True)
    return {line.split("'")[1] for line in out.stdout.splitlines()
            if line.startswith("Relocation section") and "'" in line}


PN_BITS = 5                    # (v3.3.40) five bits a character: 31 codes plus the escape, the rare bytes listed
PN_ESCAPE = 0x7F               # the code-31 alphabet slot; no real byte of the names is this value
PN_SYMBOL = "PRESET_NAMES"
PN_EXC_MAX = 96                # past this the escape table eats the saving: the packer refuses instead


def pack_names(raw, dest):
    """(v2.40.0, v3.3.40) THE NAMES AT FIVE BITS A CHARACTER, READ ONE AT A TIME.

    The text is exactly the compiler's bytes, so character i of PRESET_NAMES is code i here and every offset a
    preset_t carries still lands on the same character: the codes are five bits each, fixed width, so a name is
    still found at bit i * 5 and nothing is copied to RAM. 35 distinct bytes do not fit 32 codes, so the code 31
    is an escape and the bytes it stands for live in PN_EXC: (position in the text, the byte). The four rarest
    bytes of the table are five characters in all, which is why the escape table costs 15 B and the narrower
    code keeps 410. With six bits the same text needed 2 461 B; five bits need 2 051 B and a 20 B table.

    The decoding is proved here, character by character, before the header is written."""
    if not raw:
        charset, freq, exc, esc_at = [0], {}, [], {}
    else:
        freq = {}
        for b in raw:
            freq[b] = freq.get(b, 0) + 1
        # the 31 most frequent bytes keep a code of their own; NUL is code 0 (a code of 0 ends a name)
        ranked = sorted(freq, key=lambda b: (-freq[b], b))
        ranked = [0] + [b for b in ranked if b]
        charset = ranked[: (1 << PN_BITS) - 1]
        rare = [b for b in ranked[(1 << PN_BITS) - 1:]]
        esc_at = {b: i for i, b in enumerate(rare)}
        exc = [(i, b) for i, b in enumerate(raw) if b in esc_at]
        if len(exc) > PN_EXC_MAX:
            raise SystemExit(f"gen_lz4_tables: {PN_SYMBOL} needs {len(exc)} escapes, past the {PN_EXC_MAX} the "
                             f"five-bit table pays for")
    code = {b: i for i, b in enumerate(charset)}
    esc_code = (1 << PN_BITS) - 1
    packed = bytearray((len(raw) * PN_BITS + 7) // 8) or bytearray(1)
    for i, b in enumerate(raw):
        c = esc_code if b in esc_at else code[b]
        for k in range(PN_BITS):                       # MSB first, the way pn_name() reads it
            if (c >> (PN_BITS - 1 - k)) & 1:
                bit = i * PN_BITS + k
                packed[bit >> 3] |= 1 << (7 - (bit & 7))
    # the round trip, with the escape table the decoder will use: bit position -> byte, byte for byte
    back = bytearray()
    by_pos = dict(exc)
    for i in range(len(raw)):
        v = 0
        for k in range(PN_BITS):
            bit = i * PN_BITS + k
            v = (v << 1) | ((packed[bit >> 3] >> (7 - (bit & 7))) & 1)
        back.append(by_pos[i] if v == esc_code and i in by_pos else charset[v])
    if bytes(back) != raw:
        raise SystemExit(f"gen_lz4_tables: {PN_SYMBOL} does not survive the five-bit round trip")
    longest = max((len(x) for x in raw.split(b"\0")), default=0)
    lines = ["/* generated by tools/gen_lz4_tables.py from build/preset_src.o -- do not edit */",
             "/* (v3.3.40) the factory presets' names, five bits a character, decoded one at a time by pn_name()",
             f" * (lz4_tab.c): {len(raw)} characters -> {len(packed)} B of XIP, no .bss copy",
             f" * ({len(charset) + len(esc_at)} distinct bytes, {len(exc)} escapes in {len(esc_at)} PN_EXC rows,",
             f" * {longest} characters the longest name) */",
             "#pragma once",
             f"#define PN_TEXT_LEN {len(raw)}",
             f"#define PN_CODES {len(raw)}",
             f"#define PN_SLOT {longest + 2}",              # one NUL plus one spare for a name added later
             f"#define PN_PACKED_LEN {len(packed)}",
             f"#define PN_NEXC {len(exc)}"]
    alpha = list(charset) + [PN_ESCAPE] + [0] * ((1 << PN_BITS) - len(charset) - 1)
    lines.append(f"static const char PN_ALPHA[{1 << PN_BITS}] = {{")
    for i in range(0, len(alpha), 16):
        lines.append("    " + " ".join(f"{b}," for b in alpha[i:i + 16]))
    lines.append("};")
    lines.append(f"static const uint8_t PN_PACK[PN_PACKED_LEN ? PN_PACKED_LEN : 1] = {{")
    if not packed:
        lines.append("    0,")
    for i in range(0, len(packed), 16):
        lines.append("    " + " ".join(f"0x{b:02X}," for b in packed[i:i + 16]))
    lines.append("};")
    lines.append(f"static const uint16_t PN_EXC_POS[PN_NEXC ? PN_NEXC : 1] = {{")
    lines.append("    " + " ".join(f"{p}," for p, _ in exc) if exc else "    0,")
    lines.append("};")
    lines.append(f"static const char PN_EXC_CH[PN_NEXC ? PN_NEXC : 1] = {{")
    lines.append("    " + " ".join(f"{b}," for _, b in exc) if exc else "    0,")
    lines.append("};")
    (dest / "preset_names.h").write_text("\n".join(lines) + "\n", newline="\n")
    return len(raw), len(packed), longest


def main(argv):
    if len(argv) != 3:
        raise SystemExit(__doc__)
    obj, dest = Path(argv[1]), Path(argv[2])
    data = obj.read_bytes()
    secs, rels = sections(obj), relocations(obj)
    blobs, sizes, meta = [], {}, []
    for sym, tag in TABLES:
        if sym not in secs:
            # (FASE 5e) A CONFIGURATION THAT DOES NOT COMPILE THE TABLE HAS NOTHING TO PACK: FELUCCA_FLASH=0 takes
            # the built-in banks and the preset names out of the image (and out of this object), and the pass used
            # to stop there, which failed `build without storage` in target.yml. The lengths go out as 0 and
            # lz4_tab.c skips an empty table, so the same header serves both configurations.
            sizes[tag + "_LEN"] = 0
            sizes[tag + "_CLEN"] = 0
            meta.append((sym, 0, 0))
            print(f"gen_lz4_tables: {sym} is not in this object: this configuration does not compile it, nothing to pack")
            continue
        if f".rela.rodata.{sym}" in rels:
            raise SystemExit(f"gen_lz4_tables: {sym} carries a relocation: it has a pointer in it and a "
                             f"compressed copy could not be rebuilt by memcpy")
        off, size = secs[sym]
        raw = data[off:off + size]
        packed = lz4blk.compress_opt(raw)
        if lz4blk.decompress(packed) != raw:                  # the blob has to reproduce the compiler's bytes
            raise SystemExit(f"gen_lz4_tables: {sym} does not survive the round trip")
        sizes[tag + "_LEN"] = size
        sizes[tag + "_CLEN"] = len(packed)
        meta.append((sym, size, len(packed)))
        blobs.append(packed)
    # (v2.40.0) the names: not LZ4, not .bss. Six bits a character in XIP, decoded on demand (pack_names above).
    # A configuration that does not compile the table (FELUCCA_FLASH=0) writes PN_CODES 0 and pn_name() says "".
    if PN_SYMBOL in secs and f".rela.rodata.{PN_SYMBOL}" not in rels:
        off, size = secs[PN_SYMBOL]
        pn = pack_names(data[off:off + size], dest)
        print(f"gen_lz4_tables: {PN_SYMBOL} {pn[0]} B -> {pn[1]} B of XIP, five bits a character ({pn[2]} the longest)")
    else:
        pn = pack_names(b"", dest)
        print(f"gen_lz4_tables: {PN_SYMBOL} is not in this object: the names table is empty")
    total = sum(len(b) for b in blobs)
    lines = ["/* generated by tools/gen_lz4_tables.py from build/preset_src.o -- do not edit */",
             "/* LZ4 block format (tools/lz4blk.py), rebuilt in .bss at boot by lz4_tables_init() (lz4_tab.c):"]
    for sym, size, clen in meta:
        lines.append(f" *   {sym:12s} {size:5d} B -> {clen:5d} B of XIP")
    lines.append(" */")
    lines.append("#pragma once          /* (FASE 5e) fm6_vbank.c and lz4_tab.c both read LZ4_FM6_LEN */")
    lines.append(f"#define LZ4_BLOB_LEN {total}")
    for k in sorted(sizes):
        lines.append(f"#define {k} {sizes[k]}")
    lines.append(f"static const uint8_t LZ4_TAB_BLOB[LZ4_BLOB_LEN] = {{")
    flat = b"".join(blobs)
    for i in range(0, len(flat), 16):
        lines.append("    " + " ".join(f"0x{b:02X}," for b in flat[i:i + 16]))
    lines.append("};")
    (dest / "lz4_tables.h").write_text("\n".join(lines) + "\n", newline="\n")
    print("gen_lz4_tables: " + ", ".join(f"{s} {z}->{c}" for s, z, c in meta)
          + f" ({sum(z - c for _, z, c in meta)} B of XIP before the decoder)")


if __name__ == "__main__":
    main(sys.argv)
