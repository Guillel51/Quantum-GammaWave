#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# ONE COMMAND FOR EVERY TOOL THIS REPOSITORY NEEDS, AND THE PATHS IT PUT THEM IN.
#
#   tools/setup_env.sh [--check] [--print]
#
# --check   only report (never installs, never clones), exit 1 if something is missing
# --print   print the exports and nothing else (for `eval "$(tools/setup_env.sh --print)"`)
#
# What it puts where, and why those paths: the build looks for them in the same places, so a fresh
# checkout needs no configuration at all.
#
#   ~/.jieli/toolchain          JieLi pi32v2 clang 4.0.1 (tools/get_toolchain.sh, SHA-256 pinned in
#                               tools/toolchain.sha256). Firmware: `./build.sh`, `./build.sh --release`.
#                               Also takeable from a tarball with JIELI_TOOLCHAIN_ARCHIVE=/path/archive.tar.gz
#   ~/fw-AC79_AIoT_SDK          JieLi AC79 SDK (gitee, branch AC79NN_SDK_V1.2.1_2023-12-13): the SPL,
#                               cfg_tool.bin, eq_cfg_hw.bin, i.e. everything the .fwsc package carries.
#   ~/emsdk                     Emscripten 6.0.11 (web/emu/build.sh, the browser emulator). Not needed for
#                               the firmware: tools/check_build_env.py --firmware skips it, and so do the
#                               host tests.
#
# The three inputs are independent: host tests need none of them, the firmware needs the first two, the
# emulator needs the third. That is why a missing one is reported with the exact path and the command,
# never as "build broken".
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
JIELI_TOOLCHAIN=${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}
AC79_SDK=${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}
EMSDK_DIR=${EMSDK:-$HOME/emsdk}
SDK_BRANCH=AC79NN_SDK_V1.2.1_2023-12-13
SDK_URL=https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git

MODE=install
for a in "$@"; do
    case "$a" in
        --check) MODE=check ;;
        --print) MODE=print ;;
        *) echo "usage: $0 [--check] [--print]" >&2; exit 2 ;;
    esac
done

if [ "$MODE" = print ]; then
    echo "export JIELI_TOOLCHAIN=$JIELI_TOOLCHAIN"
    echo "export AC79_SDK=$AC79_SDK"
    echo "export EMSDK=$EMSDK_DIR"
    echo "export PATH=\"$EMSDK_DIR:\$PATH\""
    exit 0
fi

missing=0
say() { printf '%-22s %s\n' "$1" "$2"; }

# ---- 1. the firmware toolchain (clang for pi32v2)
if [ -x "$JIELI_TOOLCHAIN/pi32v2/bin/clang" ]; then
    say toolchain "ok  $JIELI_TOOLCHAIN  ($("$JIELI_TOOLCHAIN/pi32v2/bin/clang" --version 2>/dev/null | head -1))"
else
    missing=$((missing + 1))
    if [ "$MODE" = install ]; then
        say toolchain "installing into $JIELI_TOOLCHAIN"
        sh "$ROOT/tools/get_toolchain.sh" "$(dirname "$JIELI_TOOLCHAIN")"
    else
        say toolchain "MISSING  sh tools/get_toolchain.sh   (then export JIELI_TOOLCHAIN=$JIELI_TOOLCHAIN)"
    fi
fi

# ---- 2. the SDK the package carries (SPL, cfg_tool, eq table)
if [ -f "$AC79_SDK/cpu/wl82/tools/uboot.boot" ]; then
    say sdk "ok  $AC79_SDK"
else
    missing=$((missing + 1))
    if [ "$MODE" = install ] && command -v git >/dev/null 2>&1; then
        say sdk "cloning $SDK_URL ($SDK_BRANCH) into $AC79_SDK"
        git clone --depth 1 -b "$SDK_BRANCH" "$SDK_URL" "$AC79_SDK"
    else
        say sdk "MISSING  git clone --depth 1 -b $SDK_BRANCH $SDK_URL $AC79_SDK"
    fi
fi

# ---- 3. emscripten (the browser emulator only)
if [ -x "$EMSDK_DIR/upstream/emscripten/emcc" ] || command -v emcc >/dev/null 2>&1; then
    say emscripten "ok  $(command -v emcc || echo "$EMSDK_DIR/upstream/emscripten/emcc")"
else
    missing=$((missing + 1))
    if [ "$MODE" = install ] && command -v git >/dev/null 2>&1; then
        say emscripten "installing 6.0.11 into $EMSDK_DIR"
        [ -d "$EMSDK_DIR" ] || git clone --depth 1 https://github.com/emscripten-core/emsdk.git "$EMSDK_DIR"
        ( cd "$EMSDK_DIR" && ./emsdk install 6.0.11 && ./emsdk activate 6.0.11 ) >/dev/null
    else
        say emscripten "MISSING  git clone --depth 1 https://github.com/emscripten-core/emsdk.git $EMSDK_DIR && cd $EMSDK_DIR && ./emsdk install 6.0.11 && ./emsdk activate 6.0.11"
    fi
fi

# ---- 4. the Python modules the asset generators import
if python3 -c "import PIL, fontTools, numpy" 2>/dev/null; then
    say "python assets" "ok  $(python3 -c 'import PIL, fontTools, numpy; print("Pillow", PIL.__version__, "fontTools", fontTools.version)')"
else
    missing=$((missing + 1))
    if [ "$MODE" = install ]; then
        say "python assets" "installing  pillow fonttools numpy"
        python3 -m pip install --quiet --user pillow fonttools numpy || missing=$((missing + 1))
    else
        say "python assets" "MISSING  python3 -m pip install --user pillow fonttools numpy"
    fi
fi

echo
echo "exports (put them in your shell, or use: eval \"\$(tools/setup_env.sh --print)\"):"
echo "  export JIELI_TOOLCHAIN=$JIELI_TOOLCHAIN"
echo "  export AC79_SDK=$AC79_SDK"
echo "  export EMSDK=$EMSDK_DIR"
echo
echo "then:  python3 tools/check_build_env.py     (what this host has)"
echo "       ./build.sh                            (the firmware: needs 1 and 2)"
echo "       sh web/emu/build.sh                   (the emulator: needs 3)"
echo "       NO_PACKAGE=1 ./tests/run_tests.sh     (every host test: needs none of the three)"
[ "$missing" -eq 0 ] || { echo; echo "$missing input(s) still missing"; [ "$MODE" = check ] && exit 1; }
exit 0
