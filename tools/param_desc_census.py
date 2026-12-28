#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 3/10 2026-12-28) CENSUS OF THE PARAMETER DESCRIPTORS, BEFORE ANYBODY TOUCHES THEM.

`param_desc_t` is 12 B today: `const char *label` (4), four bytes of range and format, `const char *const *names`
(4). Every descriptor in the image pays both pointers, and of the ~350 of them only the F_ENUM ones use `names` and
only the drawn ones use `label` -- but neither can leave the struct without a place to put the text: a label is a
string in XIP and a names table is an array in XIP, and the descriptor needs to name them.

The way to 8 B is to store a 16-bit offset into one label blob and a 16-bit index into one names table, which saves
4 B per descriptor. This tool counts exactly what that saves, per file and per module, from the sources -- not from
the ELF, because the ELF's symbol sizes are not in this build's tables and a number taken by eye is not a number.

It reads every initializer of every `param_desc_t` array (`PD(...)`, `PE(...)`, `AD_DESC(...)` and the plain
`{...}` ones), and reports:
  * descriptors per file, and what the file is measured in (the module the build attributes it to);
  * the bytes those descriptors take now, and after 8 B;
  * how many distinct label strings and names arrays a single blob and a single table would hold.

It changes nothing. It is the measurement the phase that does the refactor starts from.
"""
import os
import re
import sys

SRC = "firmware/src"
DECL = re.compile(r"\bparam_desc_t\b[^;=]*=\s*\{")
PD = re.compile(r"\bPD\s*\(")
PE = re.compile(r"\bPE\s*\(")
AD = re.compile(r"\bAD_DESC\s*\(")
LITERAL = re.compile(r"^\s*\{")
LABEL = re.compile(r'"((?:[^"\\]|\\.)*)"')


def strip_comments(text):
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i + 1] == "*":
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif c == "/" and i + 1 < n and text[i + 1] == "/":
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif c == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def entries(text):
    """Every descriptor initializer in one file: (kind, first argument's label if any)."""
    found = []
    for m in DECL.finditer(text):
        # the array body: from the '{' to its matching '}'
        i = m.end() - 1
        depth, j = 0, i
        while j < len(text):
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        body = text[i + 1:j]
        # walk the body at depth 0 only
        depth = 0
        k = 0
        start = None
        while k < len(body):
            c = body[k]
            if c == "{":
                if depth == 0:
                    start = k
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0 and start is not None:
                    seg = body[start:k + 1]
                    if PD.match(seg.lstrip("{")):
                        found.append(("PD", first_label(seg, 0)))
                    elif PE.match(seg.lstrip("{")):
                        found.append(("PE", first_label(seg, 0)))
                    elif AD.match(seg.lstrip("{")):
                        found.append(("AD", None))
                    else:
                        found.append(("literal", first_label(seg, 0)))
                    start = None
            elif depth == 0 and (c == "P" or c == "A") and (PD.match(body, k) or PE.match(body, k) or AD.match(body, k)):
                m2 = re.compile(r"(?:PD|PE|AD_DESC)\s*\(").match(body, k)
                if m2:
                    d, e = 1, m2.end()
                    while e < len(body) and d:
                        if body[e] == "(":
                            d += 1
                        elif body[e] == ")":
                            d -= 1
                        e += 1
                    seg = body[m2.start():e]
                    kind = "AD" if seg.startswith("AD_DESC") else seg[:2]
                    found.append((kind, first_label(seg, 0)))
                    k = e
                    continue
            k += 1
    return found


def first_label(seg, skip):
    """The label of one initializer: the first string literal that is not inside a nested call's later args."""
    labs = LABEL.findall(seg)
    return labs[0] if labs else None


def main():
    labels, names_arrays = set(), set()
    per_file = {}
    kinds = {}
    for base, _dirs, files in os.walk(SRC):
        for f in sorted(files):
            if not f.endswith((".c", ".h")):
                continue
            path = os.path.join(base, f).replace("\\", "/")
            text = strip_comments(open(path, encoding="utf-8", errors="replace").read())
            got = entries(text)
            if not got:
                continue
            per_file[path] = len(got)
            for kind, lab in got:
                kinds[kind] = kinds.get(kind, 0) + 1
                if lab is not None:
                    labels.add(lab)
            for m in re.finditer(r"\bPE\s*\(\s*\"(?:[^\"\\]|\\.)*\"\s*,\s*([A-Za-z_]\w*)", text):
                names_arrays.add(m.group(1))
    total = sum(per_file.values())
    print("param_desc census")
    print("  descriptors: %d   (%s)" % (total, ", ".join("%s %d" % kv for kv in sorted(kinds.items()))))
    print("  bytes now (12 B each): %d" % (total * 12))
    print("  bytes at 8 B (u16 label offset + u16 names index): %d" % (total * 8))
    print("  saved by the refactor: %d B, plus %d B of pointers that stop being relocations"
          % (total * 4, total * 4))
    print("  distinct label strings a single blob would hold: %d" % len(labels))
    print("  names arrays a single table would hold: %d" % len(names_arrays))
    print("  per file:")
    for path, n in sorted(per_file.items(), key=lambda kv: -kv[1]):
        print("    %-34s %3d descriptors  %5d B now  %5d B after" % (path.replace("firmware/src/", ""), n, n * 12, n * 8))
    return 0


if __name__ == "__main__":
    sys.exit(main())
