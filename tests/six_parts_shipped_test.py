#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Six parts are the shipped configuration (v3.7.8).\n\n    python3 tests/six_parts_shipped_test.py\n\nThe firmware now builds with NPART 6 by default: TRK_DEF has the sixth power-on sound, MENU > AUDIO >\nTRACKS offers 4 ECO / 5 BAL / 6 FULL, the MIXER has six columns, and the five-part measurement profile\nstill builds with -DNPART=5 (tests/margin_baseline.json). This source test holds those promises so a\nlater edit cannot quietly drop back to five or break the five-part profile:\n\n  1. firmware/src/core.h is overridable and defaults to 6;\n  2. tools/build.py accepts only 5 or 6, passes no unconditional count, and prints the right default;\n  3. build.sh passes no part count of its own;\n  4. TRK_DEF lists a sixth power-on part (WHEEL's first), behind NPART >= 6 so the five-part profile builds;\n  5. the TRACKS menu has three names (4 ECO / 5 BAL / 6 FULL) and three values;\n  6. the six-column MIXER and the six-part project scratch are guarded by NPART;\n  7. the target workflow builds six by default and still accepts the five-part profile;\n  8. FASE 4/4: six-row OVERVIEW/MIXER, animatable T1..T6 selector, CH1-6 comments and web tests for T5/T6.\n"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OK = 0


def check(what, cond, note=""):
    global OK
    print(f"{'ok  ' if cond else 'FAIL'}  {what}{'' if cond else '  <- ' + note}")
    if not cond:
        OK = 1


def main():
    core = (ROOT / "firmware/src/core.h").read_text()
    build = (ROOT / "tools/build.py").read_text()
    buildsh = (ROOT / "build.sh").read_text()
    engines = (ROOT / "firmware/src/engines.c").read_text()
    menu = (ROOT / "firmware/src/menu_items.c").read_text()
    params = (ROOT / "firmware/src/params.c").read_text()
    storage = (ROOT / "firmware/src/storage.c").read_text()
    graph = (ROOT / "firmware/src/ui_graph.c").read_text()
    target = (ROOT / ".github/workflows/target.yml").read_text()
    homeviews = (ROOT / "firmware/src/ui_homeviews.c").read_text()
    being = (ROOT / "firmware/src/ui_being.c").read_text()
    seq = (ROOT / "firmware/src/seq.c").read_text()
    midi = (ROOT / "firmware/src/midi_control.c").read_text()
    editor = (ROOT / "web/editor.html").read_text()
    webtest = (ROOT / "web/test_web.mjs").read_text()

    # 1. the default is six, and an override is possible
    m = re.search(r"#ifndef NPART\s*\n#define NPART (\d+)", core)
    check("core.h: NPART is overridable and defaults to 6", bool(m) and m.group(1) == "6",
          f"found {m.group(0)!r}" if m else "no '#ifndef NPART / #define NPART' pair")

    # 2. the build passes it only when asked, and only 5 or 6
    check("build.py: FELUCCA_NPART drives -DNPART", "FELUCCA_NPART" in build and "-DNPART={v}" in build)
    check("build.py: only 5 and 6 are accepted", re.search(r'v in \("5", "6"\)', build) is not None)
    check("build.py: no unconditional -DNPART", not re.search(r'flags\.append\("-DNPART=\d+"\)', build),
          "an unconditional count would make five (or six) impossible to change")
    check("build.py: prints six as the default part count",
          "os.environ.get('FELUCCA_NPART') or 6" in build)

    # 3. the shipping script says nothing about parts
    check("build.sh: passes no part count", "NPART" not in buildsh)

    # 4. the sixth power-on part exists and the five-part profile still builds
    m = re.search(r"TRK_DEF\[NPART\]\[3\][^;]*?ENGI_WHEEL[^;]*?;", engines, re.S)
    check("engines.c: TRK_DEF has the sixth part (WHEEL's first)", m is not None)
    check("engines.c: the sixth TRK_DEF row is guarded by NPART >= 6",
          re.search(r"#if NPART >= 6\s*\n\s*\{ENGI_WHEEL, 0, 0\},\s*\n#endif", engines) is not None)

    # 5. the TRACKS menu has its three modes
    check("menu_items.c: TRACKS_N has 4 ECO / 5 BAL / 6 FULL",
          re.search(r'TRACKS_N\[3\]\s*=\s*\{"4 ECO",\s*"5 BAL",\s*"6 FULL"\}', menu) is not None)
    check("params.c: N_TRKS has 4 TRK / 5 TRK / 6 TRK",
          re.search(r'N_TRKS\[\]\s*=\s*\{"4 TRK",\s*"5 TRK",\s*"6 TRK"\}', params) is not None)

    # 6. the six-part branches keep their guards
    for rel, src, pat in (("storage.c", storage, r"#if NPART > 5"),
                          ("ui_graph.c", graph, r"#if NPART >= 6")):
        check(f"{rel}: its six-part branch is guarded", re.search(pat, src) is not None, f"no {pat!r}")
    check("storage.c: six parts use QG_SCRATCH_BYTES 9680",
          re.search(r"#if NPART > 5\s*\n#define QG_SCRATCH_BYTES 9680u", storage) is not None)
    check("storage.c: five parts keep QG_SCRATCH_BYTES 8144",
          re.search(r"#else\s*\n#define QG_SCRATCH_BYTES 8144u", storage) is not None)

    # 7. the workflow default is six, with five still selectable
    check("target.yml: npart input defaults to 6",
          re.search(r"inputs:\s*\n\s*npart:[^\n]*\n(?:.*\n){0,5}?\s*default: \"6\"", target) is not None)
    check("target.yml: FELUCCA_NPART falls back to 6",
          target.count("inputs.npart || '6'") >= 2)

    # 8. FASE 4/4 six-track UI, comments and web coverage
    check("ui_homeviews.c: OVERVIEW rows use the six-row pitch (17 px) and fit inside the body",
          re.search(r"#define HV_OVERVIEW_ROW_PITCH \(NTRK > 5 \? 17 : 22\)", homeviews) is not None and
          "k * HV_OVERVIEW_ROW_PITCH" in homeviews)
    check("ui_being.c: HOME1 T1..T6 selector names the engine (two letters) and shows solo/mute",
          "e->name[0], e->name[1]" in being and "perf_solo" in being and "muted ? T_DIM" in being)
    check("ui_being.c: selector pulse is gated by dt (ANIM OFF) and has no ISR work",
          "dt ? (int32_t)((ui.frame / 2u) % 12u) : 0" in being)
    check("MIDI route comments say CH1-6, not CH1-4",
          "CH1-4" not in core and "CH1-4" not in seq and "CH1-4" not in midi and "CH1-6" in core and "CH1-6" in seq)
    check("ui_homeviews.c: no stale five-tracks text", "five tracks" not in homeviews and "five parts" not in homeviews)
    check("web/editor.html: NTRK is 6 and TRACK_MIX / TRACK_STEP accept track 6",
          "const NTRK = 6;" in editor and "a[0] >= NTRK" in editor)
    check("web/test_web.mjs: T5/T6 track selection, step and mix are covered",
          "E.req.track(5)" in webtest and "E.req.trackMix(5" in webtest and "T5/T6" in webtest)

    print("six parts: shipped" if not OK else "six parts: THE SHIPPED CONFIGURATION MOVED")
    return OK


if __name__ == "__main__":
    sys.exit(main())
