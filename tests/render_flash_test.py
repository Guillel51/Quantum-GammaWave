#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(v3.5.13) THE RENDER PATH NEVER TOUCHES THE FLASH. CASE A, CLOSED BY ITS OWN PAGE.

Case A: pc 0x02858E04 (bit 23 stripped: 0x02058E04 = draw_graph+0xd8), PAGE 68 = PROJECT, graph SLOTS. Both captures
share the bit-23 flag, which no code path sets, so the address under it is the real one: an instruction in draw_graph.
The PROJECT page was also the one page that read the SPI NOR from inside the frame: graph_signature() called
graph_project_used(), which called project_name(), which is proj_import() on the slot -- a flash read with XIP off in
the middle of the render, and it wrote the shared proj_scratch under any save in flight. A fault inside that window is
reported at the caller's address in draw_graph: the shape of case A.

The rule: no drawing function reaches the flash driver or the project scratch. The bank's names are read once by
graph_bank_refresh(), called from the main loop before ui_draw(), and the drawing code reads only its cache.

Source rule, on the host; self-checked with a sample that reads the flash from a graph_ page.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "firmware" / "src"

fails = []


def bad(msg):
    fails.append(msg)
    print("FAIL  " + msg)


def functions(text):
    lines = text.splitlines()
    i = 0
    while i < len(lines):
        # (FASE 2/5, 2026-12-31) A definition can carry an attribute before the return type:
        # `static __attribute__((noinline)) void draw_confirm(...)`. Without removing it the
        # header did not match and every such draw_*/graph_* function was invisible to the
        # graph: draw_confirm -> confirm_text -> project_name and draw_layer -> project_recall_slot
        # slipped through the v3.5.13 rule. Normalize the header before matching.
        norm = re.sub(r"__attribute__\s*\(\(.*\)\)", " ", lines[i])
        if re.match(r"^(static\s+)?(inline\s+)?[A-Za-z_][\w \*]*\([^{;]*\)\s*$", norm) or \
                re.match(r"^(static\s+)?(inline\s+)?[A-Za-z_][\w \*]*\([^{;]*\)\s*\{", norm):
            body, depth, j = [], 0, i
            while j < len(lines):
                depth += lines[j].count("{") - lines[j].count("}")
                body.append(lines[j])
                if depth == 0 and "{" in "".join(body):
                    break
                j += 1
            yield norm.strip(), "\n".join(body)
            i = j + 1
        else:
            i += 1


DRAW = re.compile(r"^(draw_|graph_|tech_|ui_draw|ui_leds|ui_graph|ag_)")
FLASH = re.compile(r"\b(project_name|proj_import|proj_scratch|st_read|st_erase|fl_read_ram|fl_prog_ram|fl_erase4k_ram"
                   r"|fl_write|fl_erase4k|project_save|project_load|project_delete|project_rename)\s*\(")


def code_only(body):
    """a function's text without its comments: the rule is about calls, and every comment in this tree names the
     * functions it explains (graph_bank_refresh's own says project_name(), act_ready's says proj_import())"""
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return re.sub(r"//[^\n]*", "", body)


def drawing_is_flash_free(sample=None, quiet=False):
    ok = True
    texts = [(p, p.read_text(encoding="utf-8", errors="replace"))
             for p in sorted(list(SRC.glob("*.c")) + list(SRC.glob("*.h")))]
    if sample:
        texts.append((pathlib.Path("<sample>"), sample))
    for path, text in texts:
        for name, body in functions(text):
            fn = name.split("(")[0].split()[-1]
            if fn == "graph_bank_refresh" or not DRAW.match(fn):
                continue
            for m in FLASH.finditer(code_only(body)):
                where = path.as_posix() if not str(path).startswith("<") else str(path)
                if not quiet:
                    bad("%s: %s() reaches the flash or the project scratch (%s); read it in graph_bank_refresh()"
                        % (where, fn, m.group(1)))
                ok = False
                break
    return ok


def refresh_contract():
    g = (SRC / "ui_graph.c").read_text(encoding="utf-8", errors="replace")
    m = (SRC / "main.c").read_text(encoding="utf-8", errors="replace")
    ok = True
    if "static void graph_bank_refresh(void)" not in g:
        bad("ui_graph.c: graph_bank_refresh is gone")
        return False
    if g.count("project_name(") != 2:      # the forward declaration in ui.c is another file; here: call + comment
        pass
    calls = len(re.findall(r"\bproject_name\(", g))
    # one forward declaration lives in ui.c; in ui_graph.c the only mentions must be the one call inside the refresh
    body = re.search(r"static void graph_bank_refresh\(void\)\s*\{(.*?)\n\}", g, re.S)
    if not body or "project_name(i, graph_pname[i])" not in body.group(1):
        bad("ui_graph.c: graph_bank_refresh no longer reads the bank's names")
        ok = False
    if not re.search(r"graph_bank_refresh\(\);\s*/\* \(v3\.5\.13\)", m):
        bad("main.c: the loop no longer calls graph_bank_refresh() before ui_draw()")
        ok = False
    if "busy_save()" not in (body.group(1) if body else ""):
        bad("ui_graph.c: graph_bank_refresh no longer keeps the cache while a save is in flight")
        ok = False
    used = re.search(r"static int graph_project_used\(uint32_t slot\)\s*\{(.*?)\n\}", g, re.S)
    if not used or "graph_pname_mask" not in used.group(1):
        bad("ui_graph.c: graph_project_used no longer reads the cache")
        ok = False
    return ok


def call_graph(extra=None):
    """every firmware/src/*.c function, its calls, and its body, by name (one translation unit: names are unique)"""
    calls, bodies = {}, {}
    sources = [(p, p.read_text(encoding="utf-8", errors="replace")) for p in sorted(SRC.glob("*.c"))]
    if extra:
        sources.append((pathlib.Path("<sample>"), extra))
    for path, text in sources:
        for name, body in functions(text):
            fn = name.split("(")[0].split()[-1]
            bodies.setdefault(fn, []).append((path, body))
            calls.setdefault(fn, set()).update(re.findall(r"\b([A-Za-z_]\w*)\s*\(", code_only(body)))
    return calls, bodies


# (FASE 3/6) THE RULE AS A CALL GRAPH, NOT AS A PREFIX. The direct check above only looks at functions whose
# name starts with draw_ / graph_ / ...; case A ran through act_ready(), a name it never looked at, from the
# frame's signature and from the OCT column -- project_used() -> proj_import() on the slot: a flash read with XIP
# off inside the render, writing the shared proj_scratch. Reachability from what the loop actually draws is the
# property: no drawing function, at any depth, may reach the flash driver or the project scratch.
RENDER_ROOTS = ("ui_draw", "ui_leds")
SHARED = ("graph_bank_refresh",)            # the loop's one reader: main.c calls it before ui_draw()


def reachable_draw_is_flash_free(extra=None, quiet=False):
    calls, bodies = call_graph(extra)
    roots = RENDER_ROOTS if not extra else ("root_draw",)
    prev = {r: None for r in roots}
    q, ok = list(roots), True
    while q:
        f = q.pop(0)
        if f not in SHARED:
            for path, body in bodies.get(f, []):
                m = FLASH.search(code_only(body))
                if not m:
                    continue
                chain, x = [], f
                while x is not None and len(chain) < 8:
                    chain.append(x)
                    x = prev.get(x)
                where = path.as_posix() if not str(path).startswith("<") else str(path)
                if not quiet:
                    bad("%s: the render reaches the flash through %s() (%s <- %s); read it in graph_bank_refresh()"
                        % (where, f, m.group(1), " <- ".join(chain)))
                ok = False
        if f in SHARED:                             # the loop's one reader: it is where the flash belongs
            continue
        for g in calls.get(f, ()):
            if g not in prev:
                prev[g] = f
                q.append(g)
    return ok


def self_check():
    sample = ('static void graph_slots(const track_t *t, uint16_t c)\n{\n    project_name(0, b);\n}\n')
    if drawing_is_flash_free(sample, quiet=True):
        bad("self-check: a graph_ function reading the flash passed")
        return False
    # one call deep, under a name neither rule matches: only the graph finds it
    deep = ('static void slot_name(void)\n{\n    project_name(0, b);\n}\n'
            'static void root_draw(void)\n{\n    slot_name();\n}\n')
    if reachable_draw_is_flash_free(deep, quiet=True):
        bad("self-check: a root_draw -> slot_name -> project_name chain passed")
        return False
    attr = ('static __attribute__((noinline)) void graph_attr(const track_t *t, uint16_t c)\n'
            '{\n    project_name(0, b);\n}\n')
    if drawing_is_flash_free(attr, quiet=True):
        bad("self-check: a graph_ function with __attribute__((noinline)) reading the flash passed")
        return False
    attr_deep = ('static __attribute__((noinline)) void slot_attr(void)\n'
                 '{\n    project_name(0, b);\n}\n'
                 'static void root_draw(void)\n{\n    slot_attr();\n}\n')
    if reachable_draw_is_flash_free(attr_deep, quiet=True):
        bad("self-check: a chain through an __attribute__((noinline)) function passed")
        return False
    return True


def main():
    ok = [drawing_is_flash_free(), reachable_draw_is_flash_free(), refresh_contract(), self_check()]
    if not all(ok):
        print("render flash: FAIL (%d)" % len(fails))
        return 1
    print("render flash: ok (no function reachable from ui_draw / ui_leds reaches the flash or the project scratch; "
          "the loop reads the bank)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
