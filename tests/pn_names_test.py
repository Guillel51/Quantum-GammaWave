"""(v3.3.40) the five-bit PRESET_NAMES table: it decodes to the text it was packed from.

The names are 35 distinct bytes at five bits a character, with the four rarest kept in PN_EXC by the position
they hold in the text. This test reads build/gen/preset_names.h (the header the build writes), decodes every
character with the very rules pn_name() in firmware/src/lz4_tab.c uses, packs the result again with
tools/gen_lz4_tables.py and demands the same bytes. A fixed width is what makes pn_name(off) possible at all,
so the bit offset of character i is checked too, and so is every escape: a code 31 with no PN_EXC row would
truncate a name on the glass.
"""
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HDR = ROOT / "build/gen/preset_names.h"
BITS = 5
ESC = (1 << BITS) - 1


def numbers(text, macro, size=None):
    pat = macro + (r"\[[^]]*\]" if size is None else r"\[[^]]*\]")
    m = re.search(pat + r"\s*=\s*\{(.*?)\};", text, re.S)
    if not m:
        raise SystemExit("pn_names_test: %s is not in the header" % macro)
    body = m.group(1).replace("\n", " ")
    out = []
    for x in body.split(","):
        x = x.strip()
        if x:
            out.append(int(x, 16) if x.lower().startswith("0x") else int(x))
    return out


def main():
    if not HDR.exists():
        print("pn_names_test: skipped, build/gen/preset_names.h is not built")
        return 0
    text = HDR.read_text(encoding="utf-8")
    n = int(re.search(r"#define PN_TEXT_LEN (\d+)", text).group(1))
    plen = int(re.search(r"#define PN_PACKED_LEN (\d+)", text).group(1))
    nexc = int(re.search(r"#define PN_NEXC (\d+)", text).group(1))
    slot = int(re.search(r"#define PN_SLOT (\d+)", text).group(1))
    alpha = numbers(text, "PN_ALPHA")
    pack = numbers(text, "PN_PACK")
    pos = numbers(text, "PN_EXC_POS")
    ch = numbers(text, "PN_EXC_CH")
    bad = []

    def need(ok, what):
        if not ok:
            bad.append(what)

    need(plen == (n * BITS + 7) // 8, "PN_PACKED_LEN is not the five-bit width of PN_TEXT_LEN")
    need(len(alpha) == 1 << BITS, "PN_ALPHA is not %d entries" % (1 << BITS))
    need(alpha[0] == 0, "PN_ALPHA[0] is not the NUL that ends a name")
    need(alpha[ESC] not in (0,), "the escape slot is the NUL")
    need(nexc <= 96, "PN_NEXC %d is past what the table pays for" % nexc)
    need(len(pos) >= nexc and len(ch) >= nexc, "PN_EXC rows are short of PN_NEXC")
    need(all(0 <= p < n for p in pos[:nexc]), "PN_EXC_POS names a character past the text")
    need(all(a < b for a, b in zip(pos[:nexc], pos[1:nexc])), "PN_EXC_POS is not in text order")
    need(all(0 < c < 128 for c in ch[:nexc]), "PN_EXC_CH holds a byte that is not a name's character")

    exc = {pos[k]: ch[k] for k in range(nexc)}
    out = bytearray()
    seen = 0
    for i in range(n):
        bit = i * BITS
        v = 0
        for k in range(BITS):
            b = bit + k
            v = (v << 1) | ((pack[b >> 3] >> (7 - (b & 7))) & 1)
        if v == ESC:
            seen += 1
            if i not in exc:
                bad.append("code 31 at %d has no PN_EXC row" % i)
                break
            out.append(exc[i])
        else:
            out.append(alpha[v])
    need(seen == nexc, "%d codes of 31 for %d PN_EXC rows" % (seen, nexc))
    need(all(c == 0 or 32 <= c < 127 for c in out), "the text holds a byte that is not a name's character")
    for name in out.split(b"\0")[:-1]:
        need(len(name) + 2 <= slot, "a name is %d characters, PN_SLOT is %d" % (len(name), slot))

    # the packer that wrote it must reproduce the same bytes from the text it writes here
    spec = importlib.util.spec_from_file_location("gl", ROOT / "tools/gen_lz4_tables.py")
    gl = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gl)
    dest = ROOT / "build/host/pn_test_out"
    dest.mkdir(parents=True, exist_ok=True)
    got = gl.pack_names(bytes(out), dest)
    need(got[1] == plen, "the packer writes %d B, the header says %d" % (got[1], plen))
    again = numbers((dest / "preset_names.h").read_text(encoding="utf-8"), "PN_PACK")
    need(again[:plen] == pack[:plen], "the packer's bytes and the header's differ")

    if bad:
        for b in bad:
            print("FAIL  pn names: " + b)
        return 1
    print("ok    pn names: %d characters, %d names, %d escapes, %d B at %d bits a character"
          % (n, len(out.split(b"\0")) - 1, nexc, plen, BITS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
