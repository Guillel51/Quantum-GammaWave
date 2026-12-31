#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE PARAMETER DESCRIPTOR TABLES (seven bytes a descriptor).

`param_desc_t` stores a 16-bit label offset (PL_* -> PD_LABELS[]) and an 8-bit names-table id (PN_* ->
PD_NAMES_TAB[]) instead of two 4-byte pointers. This tool reads:
  * firmware/src/param_labels.inc   one X(PL_X, "text") per distinct label;
  * the PN(...) / PE(..., N_X, ...) tokens used by the descriptor initializers in firmware/src;
and writes build/gen/param_desc.h (the two id sets, included from core.h) and build/gen/param_names.h
(the two tables, included at the end of params.c, where every N_ table is already defined).

A label that is the suffix of another label points inside it (no second copy in the blob). Tables
and labels used only by sources included under #if FELUCCA_FM4 (eng_digital.c) are emitted under
the same guard, so the default build does not carry data no compiled descriptor uses.

It fails if a descriptor names a PL_* token that is not in the manifest, or a PN token whose N_ table
does not exist, or if either id set would not fit in the space the descriptor reserves for it.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware/src"
MANIFEST = SRC / "param_labels.inc"


def find_fm4_files(texts):
    """sources included inside an active #if FELUCCA_FM4 block (eng_digital.c)."""
    files = set()
    for t in texts.values():
        cond = []
        for line in t.splitlines():
            s = line.strip()
            if s.startswith('#if'):
                cond.append(('FELUCCA_FM4' in s and '!' not in s) or (cond[-1] if cond else False))
            elif s.startswith('#else') and cond:
                cond[-1] = not cond[-1]
            elif s.startswith('#endif') and cond:
                cond.pop()
            elif s.startswith('#include') and cond and cond[-1]:
                m = re.search(r'"([\w.]+\.c)"', s)
                if m:
                    files.add(m.group(1))
    return files


def build_blob(labs):
    """returns (offset per token, blob bytes); suffixes share the longer label's bytes."""
    raw = {tok: bytes(text[1:-1], 'latin-1').decode('unicode_escape').encode('latin-1')
           for tok, text in labs}
    root_of = {}
    roots = []
    for tok, _text in labs:
        sup = None
        for tok2, _text2 in labs:
            if tok2 != tok and len(raw[tok2]) > len(raw[tok]) and raw[tok2].endswith(raw[tok]):
                if sup is None or len(raw[tok2]) > len(raw[sup]):
                    sup = tok2
        if sup is None:
            roots.append(tok)
            root_of[tok] = tok
        else:
            root_of[tok] = sup
    blob = bytearray(b'\0')   # offset 0 = no label (a zero descriptor); real labels start at 1
    off = {}
    for tok in roots:
        off[tok] = len(blob)
        blob += raw[tok] + b'\0'
    for tok, _text in labs:
        r = tok
        while root_of[r] != r:
            r = root_of[r]
        if tok != r:
            off[tok] = off[r] + len(raw[r]) - len(raw[tok])
    if len(blob) > 0xFFFF:
        raise SystemExit("gen_param_desc: the label blob exceeds 16 bits")
    return off, blob


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build/gen"
    out.mkdir(parents=True, exist_ok=True)

    labels = []
    for line in MANIFEST.read_text(encoding="utf-8").splitlines():
        m = re.match(r'\s*X\(\s*(\w+)\s*,\s*("(?:[^"\\]|\\.)*")\s*\)\s*$', line)
        if m:
            labels.append((m.group(1), m.group(2)))
    if not labels:
        raise SystemExit("gen_param_desc: no labels in %s" % MANIFEST)
    seen = set()
    for tok, _text in labels:
        if tok in seen:
            raise SystemExit("gen_param_desc: duplicate label token %s" % tok)
        seen.add(tok)

    files = sorted(SRC.glob("*.c"))
    texts = {f: f.read_text(encoding="utf-8", errors="replace") for f in files}
    alltext = "\n".join(texts.values())
    fm4_files = find_fm4_files(texts)

    # every PL_* token a descriptor uses must exist in the manifest
    pl_ids = {tok for tok, _t in labels}
    for f, t in texts.items():
        for m in re.finditer(r'\{\s*(PL_\w+)\s*,\s*F_[A-Z0-9_]+\s*,', t):
            if m.group(1) not in pl_ids:
                raise SystemExit("gen_param_desc: %s uses unknown label %s" % (f.name, m.group(1)))
        for m in re.finditer(r'\b(?:PD|PE)\s*\(\s*(PL_\w+)\s*,', t):
            if m.group(1) not in pl_ids:
                raise SystemExit("gen_param_desc: %s uses unknown label %s" % (f.name, m.group(1)))

    # labels that only an FM4-only source uses are left out of the default blob
    label_uses = {tok: set() for tok, _t in labels}
    for f, t in texts.items():
        for tok in set(re.findall(r'\bPL_\w+\b', t)):
            if tok in label_uses:
                label_uses[tok].add(f.name)
    fm4_labels = {tok for tok, fs in label_uses.items() if fs and fs <= fm4_files}
    default_labels = [(tok, text) for tok, text in labels if tok not in fm4_labels]

    # names tables referenced by descriptors
    tokens = set()
    fm4_tokens = set()
    for f, t in texts.items():
        found = set()
        for m in re.finditer(r'\bPE\s*\(\s*PL_\w+\s*,\s*(N_\w+)\s*,', t):
            found.add(m.group(1))
        for m in re.finditer(r'\bPN\s*\(\s*(N_\w+)\s*\)', t):
            found.add(m.group(1))
        tokens |= found
        if f.name in fm4_files:
            fm4_tokens |= found
    fm4_only = fm4_tokens - (tokens - fm4_tokens)

    # #define aliases (N_DIV -> N_DTIME, N_PD_WAVE -> (N_PD_WAVE2 + 1), N_RT -> N_ONOFF)
    aliases = {}
    for m in re.finditer(r'(?m)^\s*#define\s+(N_\w+)\s+(.+?)\s*(?:/\*.*)?$', alltext):
        aliases[m.group(1)] = m.group(2).strip()
    defined = set(re.findall(r'\bstatic const char \*const\s+(N_\w+)\b', alltext))
    defined |= set(re.findall(r'\bstatic const char \*const \*const\s+(N_\w+)\b', alltext))
    defined |= set(re.findall(r'\bconst char \*const\s+(N_\w+)\b', alltext))

    def resolve(tok, depth=0):
        if depth > 8:
            raise SystemExit("gen_param_desc: alias loop on %s" % tok)
        if tok in defined:
            return tok
        if tok not in aliases:
            raise SystemExit("gen_param_desc: %s is not a defined names table" % tok)
        e = aliases[tok].strip()
        while e.startswith('(') and e.endswith(')'):
            e = e[1:-1].strip()
        if re.match(r'^N_\w+$', e):
            return resolve(e, depth + 1)
        m = re.match(r'^(N_\w+)\s*\+\s*(\d+)$', e)
        if m:
            return resolve(m.group(1), depth + 1) + ' + ' + m.group(2)
        raise SystemExit("gen_param_desc: cannot resolve alias %s = %s" % (tok, e))

    resolved = {}
    for tok in sorted(tokens):
        resolved[tok] = resolve(tok)
    # one table entry per distinct array, plus aliases pointing at the same index; FM4-only tables
    # come last and are guarded in both generated files
    def fm4_expr(expr):
        return any(resolved[t] == expr for t in fm4_only)
    default_exprs = sorted(e for e in set(resolved.values()) if not fm4_expr(e))
    fm4_exprs = sorted(e for e in set(resolved.values()) if fm4_expr(e))
    exprs = default_exprs + fm4_exprs
    if len(exprs) > 254:
        raise SystemExit("gen_param_desc: %d names tables do not fit in a byte" % len(exprs))
    pn_ids = {}
    for i, expr in enumerate(exprs):
        for tok, seen_t in resolved.items():
            if seen_t == expr:
                pn_ids[tok] = i + 1   # 0 = PN_NONE (a zero descriptor has no names)

    def label_block(labs):
        off, blob = build_blob(labs)
        return (["    %s = %d," % (tok, off[tok]) for tok, _t in labs], blob)

    all_lines, all_blob = label_block(labels)
    def_lines, def_blob = (label_block(default_labels) if fm4_labels else (all_lines, all_blob))

    desc = ["/* generated by tools/gen_param_desc.py: the parameter descriptors' label and names ids.",
            " * Do not edit: edit firmware/src/param_labels.inc or the descriptor sources. */",
            "#ifndef PARAM_DESC_H", "#define PARAM_DESC_H", "",
            "/* label offsets into PD_LABELS (param_names.h) */"]
    if fm4_labels:
        desc += ["#if FELUCCA_FM4", "enum {"] + all_lines + ["};"]
        desc += ["#else", "enum {"] + def_lines + ["};", "#endif"]
    else:
        desc += ["enum {"] + all_lines + ["};"]
    desc += ["", "/* names-table ids: 1 + index into PD_NAMES_TAB[]; PN_NONE = no value names */",
             "#define PN_NONE 0u", "#define PN(n) PN_##n", "enum {"]
    for tok in sorted(t for t in pn_ids if t not in fm4_only):
        desc.append("    PN_%s = %d," % (tok, pn_ids[tok]))
    if fm4_only:
        desc.append("#if FELUCCA_FM4")
        for tok in sorted(fm4_only):
            desc.append("    PN_%s = %d," % (tok, pn_ids[tok]))
        desc.append("#endif")
    desc += ["};", "",
             "extern const char PD_LABELS[];",
             "extern const char *const *const PD_NAMES_TAB[];",
             "", "#endif", ""]
    (out / "param_desc.h").write_text("\n".join(desc), encoding="utf-8", newline="\n")

    def esc(b):
        r = []
        for c in b:
            if 32 <= c < 127 and c not in (34, 92):
                r.append(chr(c))
            else:
                r.append("\\%03o" % c)
        return "".join(r)

    names = ["/* generated by tools/gen_param_desc.py: the label blob and names table (included at the end of params.c). */"]
    if fm4_labels:
        names.append("#if FELUCCA_FM4")
        names.append('const char PD_LABELS[%d] = "%s";' % (len(all_blob), esc(all_blob)))
        names.append("#else")
        names.append('const char PD_LABELS[%d] = "%s";' % (len(def_blob), esc(def_blob)))
        names.append("#endif")
    else:
        names.append('const char PD_LABELS[%d] = "%s";' % (len(all_blob), esc(all_blob)))
    names += ["", "const char *const *const PD_NAMES_TAB[] = {"]
    for expr in default_exprs:
        names.append("    %s," % expr)
    if fm4_exprs:
        names.append("#if FELUCCA_FM4")
        for expr in fm4_exprs:
            names.append("    %s," % expr)
        names.append("#endif")
    names += ["};", ""]
    (out / "param_names.h").write_text("\n".join(names), encoding="utf-8", newline="\n")

    print("gen_param_desc: %d labels (%d default), %d names tables (%d default, %d tokens), "
          "%d descriptors' worth of ids"
          % (len(labels), len(default_labels), len(exprs), len(default_exprs), len(tokens), 0))
    return 0


if __name__ == "__main__":
    sys.exit(main())
