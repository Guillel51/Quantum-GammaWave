#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""THE BUDGET: one reproducible table of every window the firmware lives in, and the reserves it must keep.

(ETAPA 5/10) Until now the numbers were spread over five tools and a dozen documents: `mem_map.py` read the RAM
windows, `engine_size.py` the engines, `target_budget.py` the block's static cost, `xip_audit.py` the symbols,
`resources_test.py` the ceilings, and the CPU only lived in a baseline file. This tool answers the question a new
engine actually asks -- *how much is left, and where* -- from one build, in one table, with the reserves stated:

    window            used / budget       free   reserve   state        <- the v3.3.39 image at fff3a5b9,
    XIP (app area)    581424 / 585728     4304      2560   ok            from the build's own lines; the
    RAMTEXT             3940 /   6036     2096   reach 8072 (>= 8192)   FAIL   table prints the live numbers
    .data+.bss         93512 /  98304     4792      4096   ok            of the ELF it reads, and that image
    LOWBUF             29144 /  32768     3624      1024   ok            still misses reach by 120 B
    POOL              311200 / 320512     9312      8192   ok
    NOINIT             15696 /  15696        0         0   ok

plus the cost of one voice, the cost of each engine and of each group of modules, and the host CPU baseline.

Every number is static (the AC791N build's own ELF and symbol table) except the CPU block, which is the host's
measured instruction counts from `tests/cpu_baseline.txt` and is labelled as such. Nothing here is a reading of an
FM-1: these are the bytes the linker and the compiler produced.

    tools/budget.py                 the table
    tools/budget.py --gate          exit 1 if any reserve is below its floor (tests/run_tests.sh)
    tools/budget.py --json          the same, machine readable
"""
import json
import os
import re

import memmap                     # (3.3.40) the one place the memory map and its floors are stated
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ELF = ROOT / "build" / "felucca.elf"
SYMS = ROOT / "build" / "felucca.syms"
# (FASE 3) LA VENTANA DE PUBLICACION ES EL SLOT DEL PACKER, NO EL AREA. `0x93000 - 0x4000` = 585 728 B es el area de
# la app, pero sus primeros 1 422 B son la cabeza de arranque (APP_AREA_HEAD + CFG_TOOL_SIZE + CFG_RESERVED, en
# tools/memmap.py) y la imagen no los ocupa: el packer escribe un app.bin de APP_SLOT = 584 306 B. Esta fila comparaba
# una SUMA de secciones (.text + .data + .ram_text + .c1_text, 582 172 B) contra el area entera, contra el app.bin de
# verdad (580 080 B) contra el slot (584 306 B): dos diferencias, 2 092 B de imagen y 1 422 B de ventana, y una "libre"
# de 3 556 B donde el gate del repo mide 4 226 B. La referencia es el gate (`APP_SLOT - build/felucca.bin`), y esta fila
# dice lo mismo; el piso no se toca.
APP_AREA = memmap.APP_SLOT            # 584 306 B: lo que el packer escribe, no el area del linker script
RESERVE = {                          # the floors this phase sets for expansion, in bytes
    # (FASE 3/7, floor relaxed by the owner 2026-12-09) THE XIP POLICY, read from tools/memmap.py so four tools
    # cannot disagree again: 2 304 B is the EXCEPTIONAL absolute floor (a package under 3 072 B ships only as an
    # exceptional release, and says so); 3 072 B is the recommended reserve, 4 096 B the ideal, 8 192 B the target.
    # The floor is what `ok` tests; the other three are printed so a release names its band instead of hiding it.
    "xip": memmap.XIP_FLOOR,         # free room in the app slot: the exceptional floor (owner 2026-12-09)
    "reach": 8192,                   # app.ld: RAM code's call reach past the code's end
    "ram": 4096,                     # .data+.bss free
    "lowbuf": 1024,                  # the streaming window
    "pool": 8192,                    # AGENTS.md: POOL_END - pool_top >= 8 KiB
    "noinit": 0,                     # projects: full by design, named so it is not a surprise
}
SEC = re.compile(r"\s*\[\s*\d+\]\s+(\S+)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)")
SYM = re.compile(r"^([0-9a-f]+)(?:\s+\w+){0,2}\s+(\S+)\s+([0-9a-f]+)\s+(\S+)$")
SYM_KIND = re.compile(r"^([0-9a-f]+)\s+\w\s+(\w)\s+(\S+)\s+([0-9a-f]+)\s+(\S+)$")
# (this phase) a definition, not a call: the name, its parameters, then a body. It replaces the old
# signature-word regex, which missed every `char *`, `bool`, `float`, `size_t` and `__attribute__` return and
# left 173 KB of the image in "other". This one is scanned per file (fast) and per symbol for the leftovers.
DEF_CALL = re.compile(r"\b([A-Za-z_]\w*)\s*\([^;{}]*\)[^;{}]{0,80}?\{", re.S)
# (2026-12-09) A DEFINITION STARTS ITS LINE. The loose pattern above (`name(...) {`) also matches a CALL that a
# file writes inside `if (cv_text(...) > x) {`, and that is how gfx.c's three text helpers came to be charged to
# fx.c, which calls them: the fx + slicer window failed its cap by 124 B for code it does not define, while the
# image kept 5 742 B free. This pattern anchors the name on a line that carries only the return type, so the
# strict pass claims definitions first and the loose one only gets what is left.
DEF_ONE = "(?m)^[^;{}\\n]{0,90}?(?<![A-Za-z0-9_])%s\\s*\\([^;{}]*\\)[^;{}]{0,80}?\\{"
# what may stand on the line before a definition's name: a return type, its stars and its qualifiers, nothing else
TYPE_ONLY = re.compile(r"[A-Za-z_][\w \t*]*$")
# (FASE 1/6 2026-12-28) A MACRO WAS EATING DEFINITIONS. The strict pass walked DEF_CALL over the whole file, and
# DEF_CALL may skip up to 80 non-brace characters to find the body's `{`: from a `#define LOFI(...) ...` (a name
# the symbol table does not have, so the match was skipped) it ran across the next function's signature and its
# `{`, consuming it. `finditer` then resumed AFTER that body, so `lofi_float` was never offered as a candidate and
# fell to "core + unattributed": measured on the ELF of 9c6f08ed, 121 of 1 586 functions and 13 268 B of seq,
# engine and UI code were charged to the core bucket that way. This pattern is anchored at a line start, so a
# match can only begin where a definition can, and nothing before it can swallow it.
# Two shapes, both bounded to the lines the definition occupies: a signature and its `{` on one line, and a
# signature whose `{` starts the next one. Nothing here may cross a line inside the parameter list, because that is
# exactly how the loose pattern swallowed the next function (a `(` on one line, the `)` of the NEXT definition and
# its body `{` further down). A signature that wraps over several lines falls back to the loose pass.
DEF_LINE = re.compile(r"(?m)^[^;{}\n]{0,90}(?<![A-Za-z0-9_])([A-Za-z_]\w*)\s*\([^;{}\n]*\)[^;{}\n]{0,40}?\{")
DEF_LINE_NL = re.compile(r"(?m)^[^;{}\n]{0,90}(?<![A-Za-z0-9_])([A-Za-z_]\w*)\s*\([^;{}\n]*\)[ \t]*\r?\n[ \t]*\{")
MODULES = [("engines", ("eng_",)), ("voice + mod", ("voice.c", "mod.c", "drumx_voice.c")),
           ("fx + slicer", ("fx.c", "slicer.c", "click.c", "pfx.c")),
           ("graph + sequencer", ("seq.c", "seq_grid.c", "song_chain.c", "song_play.c", "motion.c", "fugue.c", "gen")),
           ("graph (the pages)", ("ui_graph.c", "ui_tech.c", "ui_being.c", "ui_homeviews.c", "ui_dxb", "ui_dx.c",
                                 "ui_fm6op.c", "ui_fxb.c", "ui_scl.c", "ui_seqtools.c")),
           ("ui (the rest)", ("ui", "editor", "icons.c", "gfx.c", "lcd.c", "announce.c", "favorites.c", "menu_items.c")),
           ("storage + ota", ("storage", "ota", "upreset", "up_fm6.c", "fm1_", "fm6_vbank.c", "project.c")),
           ("usb + midi", ("usb.c", "midi_", "console.c")), ("libc", ("libc.c",))]
CAPS = ROOT / "tests" / "module_budget.json"
# (2026-12-09) the windows below come from tools/memmap.py: one place, so a check cannot pass against a
# budget the linker never declared. POOL keeps the 7 168 B .c1_stacks that live inside its window.
LOW_CAP = memmap.LOWBUF_HI - memmap.LOWBUF_LO
POOL_CAP = memmap.POOL_HI - memmap.POOL_LO - memmap.C1_STACKS


def readelf():
    """the readelf to use: the JieLi toolchain's when the build environment names it, else the PATH's.

    (2026-12-09) The per-module caps now have a gate in target.yml, next to the build that wrote the ELF.
    That step does not inherit build.sh's PATH, and `readelf` there can be the LLVM one -- both read an
    AC791N ELF's section table the same way, so the name is all this needs.
    """
    tc = os.environ.get("JIELI_TOOLCHAIN", "")
    if tc:
        for rel in ("pi32v2/bin/readelf", "bin/readelf"):
            cand = os.path.join(tc, rel)
            if os.path.exists(cand):
                return cand
    return "readelf"


def sections(elf):
    out = subprocess.run([readelf(), "-SW", str(elf)], capture_output=True, text=True).stdout
    found = {}
    for line in out.splitlines():
        m = SEC.match(line)
        if m:
            found[m.group(1)] = (int(m.group(4), 16), int(m.group(5), 16))
    return found


def symbols():
    """{name: (size, section, kind)} from the syms file the build already writes.

    (2026-12-06) THE SYMBOLS AND THE TREE MUST COME FROM THE SAME LINK, OR THE CAPS LIE. Measuring v3.3.6, this
    tool read a `build/felucca.syms` left over from the v3.3.5 image next to a tree that no longer defined a
    function: the stale symbol became "unattributed", one module dropped 1 096 B and the leftover bucket grew by
    exactly as much, so the report accused a module of growing when nothing had. A measurement that silently
    mixes two builds is worse than none: it refuses instead.
    """
    elf = ROOT / "build" / "felucca.elf"
    if SYMS.exists() and elf.exists() and SYMS.stat().st_mtime + 1 < elf.stat().st_mtime:
        raise SystemExit(f"budget: {SYMS.name} is older than {elf.name} -- regenerate it from this ELF "
                         f"(llvm-objdump -t build/felucca.elf > build/felucca.syms) before reading the caps")
    found = {}
    if not SYMS.exists():
        return found
    for line in SYMS.read_text(errors="ignore").splitlines():
        line = line.strip()
        m = SYM_KIND.match(line)
        kind = m.group(2) if m else ""
        m = SYM.match(line)
        if m and int(m.group(3), 16):
            found.setdefault(m.group(4), (int(m.group(3), 16), m.group(2), kind))
    return found


def sym_value(name):
    for line in SYMS.read_text(errors="ignore").splitlines():
        m = SYM.match(line.strip())
        if m and m.group(4) == name:
            return int(m.group(1), 16)
    return 0


def _owner_map(names):
    """{function: source file} from the definitions in firmware/src, not from a signature keyword.

    Two passes: one regex per file for every definition-shaped group (0.2 s for the whole tree), then the
    exact-name pattern only for the symbols it did not name (asm and header-only statics stay unattributed
    and are reported as such). 1 398 of 1 484 functions are attributed in the v2.42.41 image; the rest are
    the flash writer in hal/fm1_isr.S and static inlines from core.h, which are core, not a module.
    """
    text = {}
    for src in sorted((ROOT / "firmware" / "src").glob("*.c")):
        text[src.name] = re.sub(r"/\*.*?\*/|//[^\n]*", " ", src.read_text(errors="ignore"), flags=re.S)
    # (2026-12-09) `__attribute__((noinline)) int32_t cv_text_flags(` reads to a scanner as a call of
    # `__attribute__` followed by a brace, so the match swallowed the name and the function fell out of every
    # module. The attribute says nothing about who owns the code; it goes before anything is matched.
    for k in text:
        text[k] = re.sub(r"__attribute__\s*\(\([^)]*\)\)", " ", text[k])
    # One pass over each file. Every match is a line that looks like `... name(...) {`; it is a DEFINITION
    # when nothing but a return type stands between the start of its line and the name. A call that a file
    # writes inside `if (cv_text(...) > x) {` has an operator or a parenthesis there, so it is only a loose
    # candidate: definitions are collected first and the loose ones fill what is left, instead of whichever
    # file happens to sort first. (2026-12-09: gfx.c's three text helpers were charged to fx.c, which calls
    # them, and the fx + slicer cap failed by 124 B for code it does not define.)
    owner, loose = {}, {}
    for fname, body in text.items():
        # line-anchored first: this is the pass that cannot be swallowed by a macro (see DEF_LINE)
        for rx in (DEF_LINE, DEF_LINE_NL):
            for m in rx.finditer(body):
                name = m.group(1)
                if name not in names:
                    continue
                head = body[body.rfind("\n", 0, m.start()) + 1:m.start()]
                if TYPE_ONLY.match(head):
                    owner.setdefault(name, fname)
                else:
                    loose.setdefault(name, fname)
        for m in DEF_CALL.finditer(body):
            name = m.group(1)
            if name not in names:
                continue
            head = body[body.rfind("\n", 0, m.start()) + 1:m.start()]
            if head and TYPE_ONLY.match(head):
                owner.setdefault(name, fname)
            else:
                loose.setdefault(name, fname)
    for name, fname in loose.items():
        owner.setdefault(name, fname)
    # (FASE 1/6 2026-12-28) WHAT IS STILL UNOWNED GETS ONE SEARCH OF ITS OWN. A signature that wraps over several
    # lines (drumx_voice.c's dx_run_sn, 2 044 B) has no single line to anchor on, so both passes above miss it. For
    # the names left over -- under a hundred -- the pattern is built for that one name with a parameter list that may
    # span lines, and the answer is taken only when exactly one file defines it: an ambiguous name stays unattributed
    # and is reported as such, never charged to whichever file sorted first.
    # (FASE 4/6 2026-12-28) ONE PASS PER CHUNK, NOT PER NAME. This loop used to build a regex per name and scan every
    # source file with it: with the whole symbol table (`tools/dup_code.py` asks for every symbol, not just the .text
    # functions) that is thousands of names times sixty files and it never finished -- the tool sat there with no
    # output. One alternation per chunk answers the same question, and the name that matched is the capture group.
    # Compiler-generated names (`.Lswitch.table.1`, `$d`, the mapping symbols) have no definition to find: skipped.
    todo = [n for n in sorted(names - set(owner)) if n.isidentifier()]
    for name in todo:
        # (FASE 4/6 2026-12-28) THE SAME QUESTION, WITHOUT THE O(names x files) SCAN. The regex is still this name's
        # own -- an alternation over a chunk looked cheaper and was wrong: with several names in one pattern the
        # leftmost match belongs to whichever alternative came first, so 148 B of `fx + slicer` moved to `core`. The
        # cost was never the compile, it was running 1 500 regexes over 60 files: a substring test per file, which is
        # a memchr, skips the files that cannot hold the definition and leaves the exact answer in place.
        rx = None
        hits = []
        for f, b in text.items():
            if name not in b:
                continue
            if rx is None:
                rx = re.compile(r"(?m)^[^;{}\n]{0,90}(?<![A-Za-z0-9_])" + re.escape(name) +
                                r"\s*\([^;{}]*\)[^;{}]{0,80}?\{")
            if rx.search(b):
                hits.append(f)
        if len(hits) == 1:
            owner[name] = hits[0]
    return owner


def _module_of(f):
    """the module a source file belongs to, by the file's own name.

    (2026-12-09) IT USED TO BE A SUBSTRING TEST. `any(k in f for k in keys)` with "fx.c" in the fx + slicer
    list matched **gfx.c**, the file that draws every text, so 172 B of gfx.c's helpers were charged to the FX
    module and its cap failed by 124 B while the image kept 5 742 B free. A key that names a file is compared
    with the whole name; only a key that names a family ("eng_", "ui", "midi_") is a prefix.
    """
    for gname, keys in MODULES:
        for k in keys:
            if k.endswith(".c"):
                if f == k:
                    return gname
            elif f.startswith(k):
                return gname
    return None


def module_costs(syms):
    """XIP code (functions) attributed to the source file that defines it, and the free margin per module."""
    funcs = {n: v[0] for n, v in syms.items() if v[2] == "F" and v[1] == ".text"}
    owner = _owner_map(set(funcs))
    groups = {name: {"xip": 0, "functions": 0} for name, _ in MODULES}
    groups["core + unattributed"] = {"xip": 0, "functions": 0}
    for name, size in funcs.items():
        f = owner.get(name)
        if not f:
            groups["core + unattributed"]["xip"] += size
            groups["core + unattributed"]["functions"] += 1
            continue
        gname = _module_of(f)
        if gname:
            groups[gname]["xip"] += size
            groups[gname]["functions"] += 1
        else:
            groups["core + unattributed"]["xip"] += size
            groups["core + unattributed"]["functions"] += 1
    caps = {}
    if CAPS.exists():
        caps = json.loads(CAPS.read_text()).get("xip_code", {})
    for name in groups:
        if name in caps:
            groups[name]["cap"] = caps[name]
    return groups


def cpu():
    p = ROOT / "tests" / "cpu_baseline.txt"
    vals = []
    if p.exists():
        for line in p.read_text().splitlines():
            f = line.split()
            if len(f) == 2 and f[0].startswith("cpu/"):
                try:
                    vals.append(int(f[1]))
                except ValueError:
                    pass
    if not vals:
        return None
    return {"n": len(vals), "min": min(vals), "mean": sum(vals) // len(vals), "max": max(vals)}


def table():
    secs, syms = sections(ELF), symbols()
    code_end = sym_value("_ecode") or (0x02000120 + secs[".text"][1])
    text = secs[".text"][1]
    # what the package carries. For the tree's own build it is the packed app.bin next to the ELF (the figure the
    # publication gate prints); for another image -- `--elf tests/data/ac791n-3.4.0.elf` -- there is no .bin and the
    # sections' sum stands in, which is exact enough for the DELTA between two images (that is what the gate's own
    # test measures: 3.4.0 spends 140 B of XIP against 3.3.45) and is never reported as a publication figure.
    bin_path = ROOT / "build" / "felucca.bin"
    own = ELF.resolve() == (ROOT / "build" / "felucca.elf").resolve()
    image = bin_path.stat().st_size if (own and bin_path.exists()) else \
        text + secs[".data"][1] + secs[".ram_text"][1] + secs[".c1_text"][1]
    rt_used = secs[".ram_text"][1] + secs[".c1_text"][1]
    ram = (sym_value("_bss_end") - sym_value("_data_start")) if sym_value("_data_start") else \
        secs[".data"][1] + secs[".bss"][1]
    reach = (sym_value("_rt_start") + 0x400000 - code_end) if sym_value("_rt_start") else 0
    vpool = syms.get("vpool", (0, "", ""))[0]
    vown = syms.get("vown", (0, "", ""))[0]
    voice = (vpool // vown) if vown else 0
    rows = [
        {"window": "XIP (app area)", "used": image, "budget": APP_AREA,
         "free": APP_AREA - image, "reserve": RESERVE["xip"], "ok": APP_AREA - image >= RESERVE["xip"],
         "target": 3072, "ideal": 4096},                  # (FASE 3/7) floor / target / ideal
        {"window": "RAMTEXT (+ reach)", "used": rt_used, "budget": 10416, "free": 10416 - rt_used,
         "reserve": RESERVE["reach"], "ok": reach >= RESERVE["reach"], "reach": reach},
        {"window": ".data+.bss", "used": ram, "budget": memmap.BSS_BUDGET, "free": memmap.BSS_BUDGET - ram,
         "reserve": RESERVE["ram"], "ok": memmap.BSS_BUDGET - ram >= RESERVE["ram"]},
        {"window": "LOWBUF", "used": secs[".lowbuf"][1], "budget": LOW_CAP,
         "free": LOW_CAP - secs[".lowbuf"][1], "reserve": RESERVE["lowbuf"],
         "ok": LOW_CAP - secs[".lowbuf"][1] >= RESERVE["lowbuf"]},
        {"window": "POOL", "used": secs[".pool"][1], "budget": POOL_CAP,
         "free": POOL_CAP - secs[".pool"][1], "reserve": RESERVE["pool"],
         "ok": POOL_CAP - secs[".pool"][1] >= RESERVE["pool"]},
        {"window": "NOINIT", "used": secs[".noinit"][1], "budget": memmap.NOINIT_LEN,
         "free": memmap.NOINIT_LEN - secs[".noinit"][1], "reserve": RESERVE["noinit"],
         "ok": memmap.NOINIT_LEN - secs[".noinit"][1] >= RESERVE["noinit"]},
    ]
    return {"image": image, "code": code_end - 0x02000120, "rest": image - (code_end - 0x02000120),
            "reach": reach, "voice": voice, "rows": rows, "modules": module_costs(syms), "cpu": cpu(),
            "stacks": {"user": 14080, "exception": 7936}}


def main(argv=None):
    global ELF, SYMS
    argv = sys.argv[1:] if argv is None else argv
    # (FASE 4 2026-12-11) `--elf PATH`: measure a given build, not only the tree's last one. The margin gate reads
    # two real images (a shipped one and the candidate), and before this the path was a module constant, so the
    # second image could not be measured at all without copying it over build/felucca.elf.
    if "--elf" in argv:
        i = argv.index("--elf")
        if i + 1 >= len(argv):
            raise SystemExit("budget: --elf wants a path")
        ELF = Path(argv[i + 1]).resolve()
        SYMS = ELF.with_suffix(".syms")
    if not ELF.exists():
        raise SystemExit("budget: no build/felucca.elf (build first)")
    b = table()
    if "--json" in argv:
        print(json.dumps(b, indent=1, sort_keys=True))
        return 0
    print(f"budget: {ELF.name} -- AC791N build (static), the CPU block is the host's")
    print(f"  image {b['image']} B (build/felucca.bin) = code {b['code']} + constants "
          f"{b['image'] - b['code']} across .text, the RAM code's flash copy and the packed head")
    print("  window                 used   budget     free  reserve   state")
    bad = 0
    for r in b["rows"]:
        extra = f"  reach {r['reach']}" if "reach" in r else ""
        print(f"  {r['window']:<20} {r['used']:7d} {r['budget']:7d} {r['free']:7d} {r['reserve']:8d}   "
              f"{'ok' if r['ok'] else 'FAIL'}{extra}")
        bad += 0 if r["ok"] else 1
    print(f"  stacks: user {b['stacks']['user']} B, exception {b['stacks']['exception']} B (guarded, app.ld)")
    print(f"  one voice: {b['voice']} B (vpool / VDEAD); the pool is shared by every part")
    print("  per module, XIP code (functions attributed to the file that defines them):")
    over = 0
    for name, v in sorted(b["modules"].items(), key=lambda kv: -kv[1]["xip"]):
        if not v["xip"]:
            continue
        cap = v.get("cap")
        if cap is None:
            state = "     --"
        else:
            state = f"{cap - v['xip']:+6d}" + ("  FAIL" if v["xip"] > cap else "  ok")
            over += v["xip"] > cap
        print(f"    {name:<22} {v['xip']:7d} / {str(cap) if cap is not None else '-':>6} B  {state}")
    if b["cpu"]:
        c = b["cpu"]
        print(f"  CPU (host x86, instructions/sample over {c['n']} presets): min {c['min']}, mean {c['mean']}, "
              f"max {c['max']} -- a host figure, not the AC791N's")
    if "--gate" in argv:
        if bad:
            print(f"  FAIL: {bad} window(s) below their expansion reserve")
            return 1
        if over:
            print(f"  FAIL: {over} module(s) over their XIP cap (tests/module_budget.json)")
            return 1
        print("  ok -- every window keeps its expansion reserve and every module its XIP cap")
    return 0


if __name__ == "__main__":
    sys.exit(main())
