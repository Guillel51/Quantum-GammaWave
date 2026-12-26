#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Which fm1_crash_t layout does a 0x14 reply of the connected unit actually fit?

The unit's record decoded with the HEAD layout gave a `nested` with no FM1_CR_FULL and a DBG1 word where etm[3]
belongs, so HEAD does not describe those 96 bytes. That is not the same as "the record is garbage": the struct has
changed shape several times in the tree, and a unit runs one of those shapes. This tool takes the saved replies and
scores them against EVERY layout `firmware/hal/fm1_crash.h` has had in git history (and the candidate shifts of a
block that starts at the record but is read past its end).

A layout "closes" when the words it assigns are plausible for a crash record and the words it does NOT assign are
left out of the verdict -- the reader says "unknown", never "these bytes are fields of a 96-byte struct".

    python3 tools/fm1_layouts.py tests/data/fm1_crash_unit_2026-12-26.json
    python3 tools/fm1_layouts.py --all tests/data/fm1_crash_unit_2026-12-26*.json
"""
import argparse
import glob
import json
import os
import re
import struct
import subprocess
import sys

MAGIC = 0x43525348
CR_FULL = 2
# what a word is allowed to be, per field. A word outside its set is a complaint, not a guess.
RAM_LO, RAM_HI = 0x01C00000, 0x01C80000
XIP_LO, XIP_HI = 0x02000000, 0x02100000


def in_ram(v):
    return RAM_LO <= v < RAM_HI


def facts(name, v, words):
    """-> list of complaints for this field's value"""
    c = []
    if name in ("vec",):
        if not (v == 0xFFFFFFFF or 1 <= v <= 63):
            c.append("vec 0x%08X is neither 0xFFFFFFFF nor a vector 1..63" % v)
    elif name in ("pc", "rets"):
        if v and not (in_ram(v) or XIP_LO <= v < XIP_HI):
            c.append("%s 0x%08X is in neither window" % (name, v))
        if name == "pc" and v and (v & 1):
            c.append("pc 0x%08X is odd (instructions are 2-byte aligned)" % v)
    elif name in ("sp", "usp"):
        if v and not in_ram(v):
            c.append("%s 0x%08X is not in the RAM window" % (name, v))
    elif name == "psr":
        if v > 0xFFFFFFFF:
            c.append("psr")
    elif name == "icfg":
        pass                      # packed diagnostic word: anything
    elif name in ("uptime_ms", "early", "stk_used"):
        if name == "stk_used" and v > 32768:
            c.append("stk_used %d is larger than either stack" % v)
    elif name == "stage":
        if v > 10:
            c.append("stage %d is not one of the ten codes" % v)
    elif name == "page":
        if v > 100:
            c.append("page %d is not a page number" % v)
    elif name == "reset":
        if v & ~0x7F or v == 0:
            c.append("reset 0x%02X is not a P3_RST value" % v)
    elif name == "nested":
        if not v & CR_FULL:
            c.append("nested 0x%08X has no FULL bit" % v)
    elif name == "core":
        if v > 1:
            c.append("core %d is not 0 or 1" % v)
    elif name == "magic":
        if v != MAGIC:
            c.append("magic 0x%08X is not CRSH" % v)
    elif name == "gx":
        pass                      # packed graph word
    elif name.startswith("etm"):
        if name == "etm3" and v > 1:
            c.append("etm[3] (= in_audio) is %d, not 0 or 1" % v)
    # count: any number; a record's count is an incident number
    return c


FIELDS_RE = re.compile(r"\b(?:uint32_t|uint8_t|uint16_t)\s+([^;]+);")


def parse_struct(src):
    """the order of fm1_crash_t as that revision of the header declares it, comments stripped first"""
    body = src[src.index("typedef struct {"):]
    body = body[:body.index("} fm1_crash_t;")]
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    out = []
    for decl in FIELDS_RE.findall(body):
        for part in decl.split(","):
            part = part.strip()
            m = re.match(r"([A-Za-z_]\w*)(\[(\d+)\])?$", part)
            if not m:
                continue
            n = int(m.group(3) or 1)
            if n == 1:
                out.append(m.group(1))
            else:
                out += ["%s%d" % (m.group(1), i) for i in range(n)]
    return out


def revisions(path):
    """every revision of a header in git history, newest first"""
    revs = subprocess.run(["git", "log", "--format=%h", "--", path], capture_output=True, text=True,
                          check=True).stdout.split()
    for r in revs:
        src = subprocess.run(["git", "show", "%s:%s" % (r, path)], capture_output=True, text=True).stdout
        if "typedef struct {" not in src:
            continue
        yield r, parse_struct(src)


def score(words, fields):
    """-> (complaints, assigned) for this layout over the reply's words"""
    bad, assigned = [], {}
    for i, f in enumerate(fields):
        v = words[i]
        assigned[f] = v
        bad += facts(f, v, words)
    return bad, assigned


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--all", action="store_true", help="print every layout, not only the ones that close")
    a = ap.parse_args()
    files = []
    for f in a.files:
        files += sorted(glob.glob(f)) if any(ch in f for ch in "*?") else [f]
    if not files:
        raise SystemExit("no reply files")

    layouts = list(revisions("firmware/hal/fm1_crash.h"))
    seen = set()
    uniq = []
    for r, fields in layouts:
        key = tuple(fields)
        if key not in seen:
            seen.add(key)
            uniq.append((r, fields))

    for path in files:
        d = json.load(open(path, encoding="utf-8"))
        rec = d["record"]
        flat = {k: v["dec"] for k, v in rec.items() if isinstance(v, dict)}
        for i, v in enumerate(rec["etm"]):
            flat["etm%d" % i] = v["dec"]
        words = [flat[k] for k in (
            "magic", "count", "vec", "pc", "rets", "emu", "dbg", "sp", "psr", "icfg", "uptime_ms", "usp",
            "etm0", "etm1", "etm2", "etm3", "early", "core", "nested", "stk_used", "stage", "page", "reset", "gx")]
        print("== %s (%d words)" % (os.path.basename(path), len(words)))
        rows = []
        for r, fields in uniq:
            if len(fields) > len(words):
                continue
            bad, assigned = score(words, fields)
            rows.append((len(bad), r, fields, bad, assigned))
        rows.sort(key=lambda x: x[0])
        for nbad, r, fields, bad, assigned in rows:
            if not a.all and nbad:
                continue
            print("  %s %-7s %2d words  %2d complaints" % ("FITS" if not nbad else "no  ", r, len(fields), nbad))
            if a.all or not nbad:
                for k, v in assigned.items():
                    print("        %-10s 0x%08X %10d" % (k, v, v))
                for b in bad[:6]:
                    print("        - " + b)
        # (FASE 3/10 2026-12-26) A TORN CAPTURE VOUCHES ONLY FOR ITS PREFIX. FM1_CR_FULL is the writer's last store,
        # so a record without it never wrote the words after `nested`: those are whatever .noinit held (a previous
        # build's felucca_dbg, whose DBG1 magic is what a 96-byte read shows there). A layout is then judged on the
        # words before `nested` only -- that is a verdict about evidence, not a lenient score.
        head = [f for r, f in uniq if "usp" in f and "gx" in f]
        if head:
            fields = max(head, key=len)
            cut = fields.index("nested")
            if words[fields.index("nested")] & CR_FULL == 0:
                bad, assigned = score(words[:cut], fields[:cut])
                print("  TORN: `nested` (word %d) has no FULL bit, so only words 0..%d are this incident's"
                      % (cut, cut - 1))
                print("        %s" % ("those close under this layout" if not bad else "and they still do not fit"))
                for k, v in assigned.items():
                    print("        %-10s 0x%08X %10d" % (k, v, v))
                for b in bad[:6]:
                    print("        - " + b)
        if not rows:
            print("  no layout in history is shorter than the reply")
        print("  (a layout that does not close leaves those words unread: the next 96-byte claim needs the")
        print("   unit's own version, which no read-only command answers yet)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
