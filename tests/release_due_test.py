#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(CIERRE 2026-12-27) WHAT COUNTS AS WORK THAT OWES A RELEASE.

release_due.py failed the tree with three commits that touch only tests, docs and .gitignore: the only
way to green it would have been inventing a version, which AGENTS §10 (corrected 2026-12-04) forbids.
The fix is the classification below, and this test pins it: a path that the image is built from owes a
release, a path that is not (a test, a document, the site, a workflow) does not.
"""
import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def load():
    spec = importlib.util.spec_from_file_location("release_due", ROOT / "tests" / "release_due.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    mod = load()
    bad = 0

    def check(what, paths, want):
        nonlocal bad
        got = mod.touches_firmware(paths)
        ok = got == want
        print(f"release_due: {what:<62} {'ok' if ok else 'FAIL'}")
        bad += not ok

    check("firmware/src/audio.c owes a release", ["firmware/src/audio.c"], True)
    check("firmware/hal/fm1_irq.h owes a release", ["firmware/hal/fm1_irq.h"], True)
    check("firmware/app.ld owes a release", ["firmware/app.ld"], True)
    check("build.sh owes a release", ["build.sh"], True)
    check("tools/build.py owes a release", ["tools/build.py"], True)
    check("a table generator owes a release", ["tools/gen_lz4_tables.py"], True)
    check("a test does NOT owe a release", ["tests/note_duration_test.c"], False)
    check("a document does NOT owe a release", ["docs/FASE6_6_INTEGRACION_2026-12-27.md"], False)
    check(".gitignore does NOT owe a release", [".gitignore"], False)
    check("a workflow does NOT owe a release", [".github/workflows/target.yml"], False)
    check("the site does NOT owe a release", ["site/firmware/versions.json"], False)
    check("the emulator's JS does NOT owe a release", ["web/emu/felucca_web.c"], False)
    check("a mixed commit owes a release", ["tests/a.c", "firmware/src/fx.c"], True)
    check("an empty commit list owes nothing", [], False)

    print("release_due: all passed" if not bad else "release_due: FAILURES")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
