#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
#
# START HERE ON A LOCAL WINDOWS CHECKOUT (recovery of 2026-12-04).
#
#   tools/local_session.sh            the state of the tree, then the checks this host can run
#   tools/local_session.sh --env      only print the exports for the session (eval it)
#   tools/local_session.sh --check    only the state of the tree, no tests
#
# Why this file exists: the checkout at C:\Users\Guille\Documents\Quantum-GammaWave has no pi32v2
# toolchain, no emsdk and no Node on PATH, and a session that starts by guessing which of those
# matters spends its first turns rediscovering the same three facts. The tools this host does have
# live outside the tree, in ~/.qg-tools (installed 2026-12-04: Node 26 LTS, llvm-mingw clang, and
# Pillow / numpy / fonttools for the asset generators), so nothing here enlarges the Cloud
# checkpoint and nothing here needs an administrator.
#
# What runs with what, and why the split is real:
#   python + the generators   the whole Python check battery, coherence_check, make_release --check
#   node                      web/test_web.mjs, web/test_backup.mjs, web/test_pkg_bounds.mjs
#   cc (clang)                the host C tests -- tests/run_tests.sh
#   JIELI_TOOLCHAIN, AC79_SDK, emcc   ./build.sh, web/emu/build.sh: NOT on this host. Those run in
#                             GitHub Actions (target.yml, emulator.yml) or under WSL2; this script
#                             reports them as blocked instead of pretending a build happened.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
TOOLS="${QG_TOOLS:-$HOME/.qg-tools}"
MODE=all
for a in "$@"; do
    case "$a" in
        --env|--check|--all) MODE=${a#--} ;;
        *) echo "usage: $0 [--env|--check]" >&2; exit 2 ;;
    esac
done

# The tools live outside the tree, so a new checkout finds them by name, not by ../ relative paths.
NODE_DIR=$(ls -d "$TOOLS"/node-*/ 2>/dev/null | head -1)
CC_DIR=$(ls -d "$TOOLS"/llvm-mingw*/ 2>/dev/null | head -1)
[ -n "$NODE_DIR" ] && PATH="$NODE_DIR:$PATH" && export PATH
[ -n "$CC_DIR" ] && CC="$CC_DIR/bin/clang.exe" && export CC
# (FASE 1 2026-12-05) LLVM's binutils, so resource_map/part_cost read the target ELF on this host
[ -n "$CC_DIR" ] && PATH="$CC_DIR/bin:$PATH" && export PATH

if [ "$MODE" = env ]; then
    echo "export PATH=\"$NODE_DIR:\$PATH\""
    [ -n "$CC_DIR" ] && echo "export CC=\"$CC_DIR/bin/clang.exe\""
    exit 0
fi

cd "$ROOT"
echo "tree:   $ROOT"
echo "branch: $(git rev-parse --abbrev-ref HEAD) at $(git rev-parse --short HEAD)"
if [ -n "$(git status --porcelain)" ]; then
    echo "status: DIRTY -- $(git status --porcelain | wc -l) path(s) differ from HEAD"
    git status --short
else
    echo "status: clean"
fi
echo "node:   ${NODE_DIR:-MISSING (nothing in $TOOLS)}"
echo "cc:     ${CC:-MISSING}"
if [ -f "$HOME/fw-AC79_AIoT_SDK/cpu/wl82/tools/uboot.boot" ]; then
    echo "AC79:   $HOME/fw-AC79_AIoT_SDK"
else
    echo "AC79:   MISSING -- .fwsc packages and tests/run_tests.sh's packed tables need it, in CI or WSL2"
fi
if [ -x "$HOME/.jieli/toolchain/pi32v2/bin/clang" ]; then
    echo "jieli:  $HOME/.jieli/toolchain"
else
    echo "jieli:  MISSING -- pi32v2 is a Linux ELF; it runs under WSL2 or in CI, never natively here"
fi
[ "$MODE" = check ] && exit 0

fail=0
run() {   # run NAME COMMAND...
    name=$1; shift
    if out=$("$@" 2>&1); then
        printf '%-34s ok\n' "$name"
    else
        printf '%-34s FAIL\n' "$name"
        echo "$out" | tail -15 | sed 's/^/    /'
        fail=$((fail + 1))
    fi
}

gen_before=$(git status --porcelain -- docs web firmware)
run "generated headers" python3 -c "import sys; sys.path.insert(0, 'tools'); import build; build.generate()"
# (2026-12-04) A generator that leaves CRLF in a tracked file is a generator that dirties the tree; the check
# is before against after, not against HEAD, or an uncommitted edit of one's own would be blamed on it.
gen_after=$(git status --porcelain -- docs web firmware)
if [ "$gen_before" != "$gen_after" ]; then
    echo "generators leave the tree clean  FAIL (before: '${gen_before}' after: '${gen_after}')"
    fail=$((fail + 1))
else
    printf '%-34s ok\n' "generators leave the tree clean"
fi
run "coherence_check" python3 tools/coherence_check.py
run "make_release --check" python3 tools/make_release.py --check
run "install_test" python3 tests/install_test.py
run "manifest_test" python3 tests/manifest_test.py
# (FASE 1 2026-12-05) the memory windows, read from the last target ELF: this host could not measure them
# before because there is no elfutils here, and now it can (llvm-readelf from ~/.qg-tools).
if [ -f build/felucca.elf ]; then
    run "resource_map" python3 tools/resource_map.py --check
    run "part_cost" python3 tools/part_cost.py
else
    echo "resource map                       blocked (no build/felucca.elf: a target build first)"
fi
run "panel_table_test" python3 tests/panel_table_test.py
run "preset_categories_test" python3 tests/preset_categories_test.py
run "gate_test" python3 tests/gate_test.py
# (2026-12-09) the publishing gate itself: which run counts as the host suite's evidence, and what a
# release commit may carry on top of the record. Pure decisions, no network.
run "host_suite_gate_test" python3 tests/host_suite_gate_test.py
if command -v node >/dev/null 2>&1; then
    run "web/test_web.mjs" node web/test_web.mjs
    run "web/test_backup.mjs" node web/test_backup.mjs
    run "web/test_pkg_bounds.mjs" node web/test_pkg_bounds.mjs
else
    echo "node tests                         skipped (node not found)"
fi
if [ -n "$CC" ] && [ -f build/gen/preset_pack.h ] && [ -f build/gen/lz4_tables.h ]; then
    run "tests/run_tests.sh" sh tests/run_tests.sh
else
    echo "host C tests                       blocked (needs build/gen/preset_pack.h: ./build.sh, i.e. the"
    echo "                                   pi32v2 toolchain and the SDK -- in CI or under WSL2)"
fi
echo
if [ "$fail" -eq 0 ]; then echo "local session: all checks this host can run passed"
else echo "local session: $fail check(s) failed"; fi
exit "$fail"
