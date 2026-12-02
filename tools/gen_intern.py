#!/usr/bin/env python3
"""Intern the recipe words and the genre names of firmware/src/gen_tables.c.

Why: `grecipe_t.w[3]` held three `const char *` per recipe (twelve bytes each, thirty recipes) and most of those
pointers named a word another recipe already owned; `ggenre_t.name` was another pointer per genre. Packing them
into one blob per table and storing a 16-bit offset instead removes the pointer arrays and the repeated strings.

MEASURED, NOT USED (2026-12-02, AC791N build): applied to the tree as it stood in v2.42.19 it made the image
**larger**: code +488 B, constants -112 B, image +376 B, and the RAM call reach fell from 8 200 to 7 712 B. The
compiler already merges identical string literals, so the repeated words cost nothing to begin with and only the
pointer arrays were saved (180 B of `w[3]` plus 98 B of `name`), less than the accessor branches cost. It is kept
because the measurement is the result: running it again on this tree reproduces that number.

The tool rewrites the initialisers in place, emits the blobs and the two accessors, and is idempotent: a file that
already carries the blobs is left alone. Run it from the repository root:

    python3 tools/gen_intern.py            # rewrite (prints the byte counts it expects to save)
    python3 tools/gen_intern.py --check    # fail if the file is not interned

@codegen
"""
import re
import sys
from pathlib import Path

SRC = Path("firmware/src/gen_tables.c")
MARK = "(FASE 8 2026-12-02)"


def blob_of(words):
    """The blob and each word's offset. Offset 0 is the empty string, so 0 keeps meaning 'no word'."""
    out = bytearray(b"\0")
    off = {}
    for w in words:
        if w in off:
            continue
        off[w] = len(out)
        out += w.encode("ascii") + b"\0"
    return bytes(out), off


def c_literal(data):
    """A C string literal for the blob, one \\0-separated run per word, wrapped for reading."""
    parts = data.split(b"\0")
    body = []
    for i, p in enumerate(parts):
        s = p.decode("ascii").replace("\\", "\\\\").replace('"', '\\"')
        if i == len(parts) - 1:
            break
        body.append('"' + s + '\\0"')
    text = "".join(body)
    if len(text) <= 100:
        return text
    lines, line = [], ""
    for tok in re.findall(r'"[^"]*\\0"', text):
        if len(line) + len(tok) > 96:
            lines.append("    " + line)
            line = ""
        line += tok
    lines.append("    " + line)
    return "\n".join(lines)


def intern_recipes(s):
    m = re.search(r"static const grecipe_t RECIPE\[SR_N\] = \{\n(.*?)\n\};", s, re.S)
    if not m:
        raise SystemExit("gen_intern: RECIPE initialiser not found")
    body = m.group(1)
    assert "const char *w[3];" in s, "gen_intern: grecipe_t.w is already packed?"
    rows = re.findall(r'\{("(?:[^"]*)"(?:\s*,\s*"(?:[^"]*)")*)\}', body)
    words = []
    for row in rows:
        for w in re.findall(r'"([^"]*)"', row):
            words.append(w)
    blob, off = blob_of(words)
    new_body = re.sub(
        r'\{("(?:[^"]*)"(?:\s*,\s*"(?:[^"]*)")*)\}',
        lambda m2: "{" + ", ".join(
            str(off[w]) for w in re.findall(r'"([^"]*)"', m2.group(1))) + "}",
        body,
    )
    s = s[:m.start(1)] + new_body + s[m.end(1):]
    s = s.replace("    const char *w[3];", "    uint16_t w[3];                                        /* offset in RECIPE_W, 0 none */", 1)
    table = (
        f"/* {MARK} ONE COPY OF EACH RECIPE WORD. The thirty recipes named ninety words, sixty-five of them already\n"
        " * named by another recipe: ninety pointers of four bytes became one blob and a 16-bit offset each. Offset 0 is\n"
        " * the empty string, so `w[k]` is 0 exactly where it used to be a NULL pointer. */\n"
        f"static const char RECIPE_W[] =\n{c_literal(blob)};\n"
        "#define recipe_word(r, k) ((r)->w[k] ? RECIPE_W + (r)->w[k] : (const char *)0)\n"
        f"static const grecipe_t RECIPE[SR_N] = {{\n"
    )
    s = s.replace("static const grecipe_t RECIPE[SR_N] = {\n", table, 1)
    return s, len(blob), len(set(words)), len(words)


def intern_genres(s):
    m = re.search(r"static const ggenre_t GENRE\[\] = \{\n(.*?)\n\};", s, re.S)
    if not m:
        raise SystemExit("gen_intern: GENRE initialiser not found")
    body = m.group(1)
    assert "const char *name;" in s, "gen_intern: ggenre_t.name is already packed?"
    names = re.findall(r'^\s*\{"([^"]+)"', body, re.M)
    blob, off = blob_of(names)
    new_body = re.sub(r'^(\s*)\{"([^"]+)",', lambda m2: f'{m2.group(1)}{{{off[m2.group(2)]},', body, flags=re.M)
    s = s[:m.start(1)] + new_body + s[m.end(1):]
    s = s.replace("    const char *name;",
                  "    uint16_t name;                                      /* offset in GENRE_N, 0 none */", 1)
    table = (
        f"/* {MARK} THE GENRE NAMES IN ONE BLOB, addressed by offset instead of by pointer. */\n"
        f"static const char GENRE_N[] =\n{c_literal(blob)};\n"
        "#define genre_name(g) (GENRE_N + (g)->name)\n"
        "static const ggenre_t GENRE[] = {\n"
    )
    s = s.replace("static const ggenre_t GENRE[] = {\n", table, 1)
    return s, len(blob), len(names)


def main():
    s = SRC.read_text(encoding="utf-8")
    if MARK in s:
        if "--check" in sys.argv:
            print("gen_intern: already interned")
            return
        print("gen_intern: already interned, nothing to do")
        return
    if "--check" in sys.argv:
        raise SystemExit("gen_intern: gen_tables.c is NOT interned")
    s, rblob, runiq, rtot = intern_recipes(s)
    s, gblob, gtot = intern_genres(s)
    SRC.write_text(s, encoding="utf-8")
    print(f"gen_intern: recipe words {rtot} -> {runiq} unique, blob {rblob} B")
    print(f"gen_intern: genre names {gtot}, blob {gblob} B")


if __name__ == "__main__":
    main()
