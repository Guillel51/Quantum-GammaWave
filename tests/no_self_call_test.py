#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""A FUNCTION THAT ONLY CALLS ITSELF IS A STACK OVERFLOW WAITING FOR ITS FIRST CALLER.

(v3.4.12) This exists because one shipped. `crl(b, y)` was introduced in v3.4.5 as the one place that draws a
line of the crash report; its body was `crl(b, y);`. Nothing caught it: the compiler was happy, the host suite
does not draw the crash page, and the size gate only asked whether the image fit. On the unit the first fault
would have re-entered it until the stack ran out, so the crash screen could never be drawn and every fault
looked like a plain reset -- exactly the report that started this phase.

The rule this test enforces is narrow and exact, so it has no false positives worth excusing: a function whose
whole body is one call to its own name, with its own parameters in the same order, and no loop, no condition,
no other statement. A wrapper that calls another overload with different arguments (gfx.c's centring cv_text)
is not this bug and does not match.

Class: source analysis. It proves the shape of the code, not the behaviour of a binary.
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = sorted(glob.glob(os.path.join(ROOT, "firmware/src/*.c")) +
               glob.glob(os.path.join(ROOT, "firmware/src/*.h")) +
               glob.glob(os.path.join(ROOT, "firmware/hal/*.h")))

SIG = re.compile(r"([A-Za-z_]\w*)\s*\(([^;{}()]*)\)\s*\{")


def body_of(text, open_at):
    """the text between the brace at open_at and its match (nesting counted, strings and comments skipped)"""
    depth = 0
    i = open_at
    n = len(text)
    while i < n:
        ch = text[i]
        if ch == '"' or ch == "'":
            q = ch
            i += 1
            while i < n and text[i] != q:
                if text[i] == "\\":
                    i += 1
                i += 1
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 1
        elif text.startswith("//", i):
            j = text.find("\n", i + 2)
            i = n if j < 0 else j
        elif ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return text[open_at + 1:i]
        i += 1
    return None


def strip_comments(s):
    s = re.sub(r"/\*.*?\*/", " ", s, flags=re.S)
    return re.sub(r"//[^\n]*", " ", s)


def find_self_calls(text):
    hits = []
    for m in SIG.finditer(text):
        name, params = m.group(1), m.group(2)
        if name in ("if", "for", "while", "switch", "sizeof"):
            continue
        body = body_of(text, m.end() - 1)
        if body is None:
            continue
        clean = " ".join(strip_comments(body).split())
        call = re.fullmatch(r"(\w+)\s*\(([^;]*)\)\s*;", clean)
        if not call or call.group(1) != name:
            continue
        args = [a.strip() for a in call.group(2).split(",") if a.strip()]
        names = [p.strip().split(" ")[-1].lstrip("*") for p in params.split(",") if p.strip()]
        if args == names:
            line = text.count("\n", 0, m.start()) + 1
            hits.append((name, line))
    return hits


def main():
    bad = []
    for path in FILES:
        with open(path, encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        for name, line in find_self_calls(text):
            bad.append("%s:%d: %s() only calls itself" % (os.path.relpath(path, ROOT), line, name))
    if bad:
        for b in bad:
            print("FAIL " + b)
        print("no_self_call: %d function(s) recurse without a base case" % len(bad))
        return 1
    print("no_self_call: %d files, no function that only calls itself" % len(FILES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
