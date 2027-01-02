#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
# Host tests of the Felucca sources (no hardware). Run from the repo root after ./build.sh:
#   tests/run_tests.sh
# Without a package build (CI: generated headers only), NO_PACKAGE=1 runs everything that does not
# need build/felucca.fwsc / build/loader/ota.bin and skips those checks:
#   NO_PACKAGE=1 tests/run_tests.sh
#
# Regression suite (tests/regress.c, tests/target_budget.py; details at the top of regress.c):
#   golden renders  every engine x preset, the GM map on DRUM, voice modes, FX sends, a 4-track mix: one hash
#                   each in tests/golden.txt. A change of the sound fails with the list of renders.
#   health          clipping, DC, peak level, voices free after the release, silence at the end.
#   CPU             instructions / sample per preset and mix (tests/cpu_baseline.txt, +25 %), ns printed;
#                   target: loop instructions of the render functions in the pi32v2 disassembly
#                   (tests/target_budget.txt, +10 %; exact, static).
#   voices          the budget of 8, steal fades, MONO / LEGATO / UNISON keep their note, the VOICE cap,
#                   no hanging notes on any MIDI / key routing.
# UI renders (tests/ui_render.c): every screen in every palette from the real drawing code: the layout lint (no text
#                   off the screen, cut, hidden, overlapping or spilling out of its cell / card; only free text
#                   ellipsised), GREY gray, MONO neutral, the draw cost, the text audit (build/ui_new/text_audit.tsv: every
#                   screen, and every value the page / column sweep draws -- the LFO's divisions, DIV's names -- with its
#                   ink box, its ellipsis and its tight cell, in GREY and again under LARGE);
#                   PNGs of GREY MONO GREEN PAPER NIGHT in build/ui_new (tests/ui_render.py), the findings in build/ui_new/report.txt;
#                   FM6's 32 algorithm charts as drawn (no box overlapping, no route through a box or crossing another);
#                   DIGITAL's screens (its algorithm charts, OP ENV) with FELUCCA_FM4=1 too (build/ui_fm4: lint, GREY, MONO);
#                   every frame of the rolling digits (lint, GREY, MONO), their filmstrips in build/ui_slot;
#                   the alignment: every text / icon / keycap meant to be centred, or on its neighbours' line, by its
#                   ink against its box (cells, chips, buttons, rows, knobs, the roll's strip, the keycaps' pills), every
#                   screen in FLAT and LINE and every palette, over every value it can show; 1 px off or more fails
#                   (build/ui_new/align.txt). MENU > LARGE: every screen again (FLAT, LINE, every palette) and the page / value
#                   sweep with the tall cards, the same lint and alignment; sheet_LARGE_GREY.png, sheet_LARGE_MONO.png.
# UI (tests/ui_test.c): the UI sources against stub display / buttons / knobs: sound loads keep the steps and
#                   the track's ARP / SCL / SLICER, the SEQ > PATTERNS loader and its REPLACE? dialog, the
#                   one-step undo of both (SAVE held), REC on TRACKS / SEQ / ARP, STEP and ARP while recording,
#                   MIDI IN ROUT, saves refused while playing and the OVERWRITE? dialog, MUTE on TRACKS KNOB 1,
#                   the DRUM grid (keys, knobs, LEDs, pages, live recording into it, BEAT from PATTERNS).
# DSP: the polyBLEP residual's one-compare fast path (tests/blep_test.c) against the reference formulation
#                   bit for bit: both window edges, the sub-1 Hz incs whose d is 0, the increments past Nyquist
#                   (where the windows overlap) and 10 000 000 random pairs, so an "almost the same" residual
#                   cannot reach the oscillators unseen.
# Audio / persistence / editor: the real C paths against simulated DMA and NOR flash: bounded overload
#                   fades, shared-voice limits, deferred settings and retries, failed-save rollback, the autosave
#                   (1.2: when it writes, the power-on restore, damaged copies, a write cut short, wear over a session),
#                   malformed transfers, transport-stop timeouts, MIDI and UART recovery; the MENU settings over the
#                   editor (MENU_DESC / MENU_SET: every item, clamping, unknown ids, saving, USB SERIAL applied later).
# RATCH (tests/ratchet_test.c): a step's ratchet (x1..x4): its parts in the sequencer (equal, gated, chords and drum
#                   hits whole, one chance roll, swing, no slide or tie out, STOP), FUN8 round trip and older projects x1,
#                   user preset patterns, SEQ > CHANCE KNOB 3 and the roll / grid drawing.
# FASE 2 (tests/phase2_test.c): the engine CHARACTER bank, LFO SHAPE, ENV VEL, their pages and a project round trip.
# PATTERN LEN (tests/pattern_len_test.c): LEN is per track (src/seq.c P_SLEN): a 4-step and a 6-step pattern wrap
#                   on their own step 0 in the same 60 steps, a project keeps 5 / 7 / 12 / 64 per track, and a track
#                   that never set it loads 16.
# MOD (tests/mod_test.c): the modulation matrix: slots that do nothing are bit-identical, every source on each
#                   kind of destination, clamping, MIDI CC1 / CC11 / aftertouch routing, the cost of 4 active
#                   slots (at most +5 %), demos in build/mod_demo/.
# PERFORM (tests/perform_test.c): the FX hold layer (src/perform.c): 1/16 starts, stereo buffer effects, the
#                   too-long REPEAT, the SLICER interplay, silent layer keys, idle bit-identical, cost; build/perform_demo/;
# DELAY (tests/dly_echo_test.c): the echo train the FX > DLY page draws (src/fx.c fx_dly_rep): silence shows
#                   nothing, a hit lights repeat 1 one TIME later, FEEDBK 0 leaves one pass, FEEDBK 60 falls by
#                   about FEEDBK, MIX 0 nothing, the bars follow the peaks linearly (not a level), PING-PONG too,
#                   and the train ends (no bar left lit after it has died).
# REVERB (tests/reverb_test.c): REVERB TYPE (src/fx.c): ROOM bit for bit as before, SPRING's decay against SIZE,
#                   its chirp (group delay rising with frequency), stability at the corners, level, a model change
#                   without a click, its cost against ROOM (+30 % at most); demos in build/fx_demo/.
#                   sine (builds without the CC0 samples); demos in build/slice_demo/.
# INPUT (tests/input_test.c): the key / button debounce of hal/fm1_input.h against the TIMER5 scan and bouncing
#                   contacts: a press within 2 scans (<= 2.3 ms), one note per bouncy press, no early or hanging
#                   release, stray samples ignored, fast repeats, the encoders' detents; the LED scan: lit LEDs every
#                   frame, dim ones a short pulse (the second line write) every frame, each only on its own column;
#                   the breath (#119): dark .. ~60 % of lit (DIM LO ~30 %), smooth, no dark run over ~10 ms near its peak;
#                   the power-on sweep (1.1, hal/fm1_led_anim.h): its length, every LED every frame at its level, the
#                   head left to right with its tail, the buttons, the end on the idle glow, the tick as before after.
# CLICK (tests/click_test.c, 1.1): the metronome (src/click.c) and the count-in (src/seq.c) through audio.c: each beat at
#                   the first sample of its block, with a 1/16 track's steps 1 5 9 13 (internal and external clock, DIV 1/8
#                   and SWING too), the accent, the frequencies, length, LEVEL, MASTER, OFF / REC / ON, USB audio bit for bit
#                   without it; COUNT-IN 1 / 2 BARS (step 1 exactly N bars after PLAY, STOP cancels, PLAY again nothing,
#                   never with an external clock), notes in its last eighth onto step 1; build/click_demo/.
# USB audio (tests/uac_test.c): the UAC1 descriptors as a host parses them (with and without CDC; 44100 and
#                   48000 Hz), the ring and packetiser: 44.1 frames per packet, every frame in order (bit for bit),
#                   underrun / overrun, restart; SET_CUR; the 44.1 -> 48 kHz resampler (every frame against a
#                   double-precision one, response, SNR, cost); the stream at 48 kHz (47..49 frames per packet,
#                   fast and slow I2S clocks, switching rates mid-stream).
# web (web/test_web.mjs): the editor protocol against its mock device, whose tables must equal the
#                   firmware's (tests/descdump.c -> build/host/desc.json; the MENU settings: tests/editor_test.c -> build/host/menu.json),
#                   the package builder, the updater.
# Browser emulator (web/emu, when emcc is there): the firmware in WebAssembly (build/emu) boots, plays keys and MIDI,
#                   draws, lights its LEDs, keeps a save across instances, plays a song bit for bit as the same file
#                   built with cc (web/emu/native_check.c); the cost of 1 s of a heavy song against real time.
# TONE CACHE (tests/tone_cache_test.c, FASE 5): the delay's TONE and the reverb's FILT keep their coefficients for
#                   the value they were built for (they were rebuilt on every block); a hit is byte-identical to a
#                   first build, a knob turn reaches the DSP, and TONE 0 takes the delay's tone out of the chain.
# BOOT FADE (tests/boot_fade_test.c, FASE 3): the power-on fade as the master gain sees it -- 0 is exact silence
#                   (what the muted output stage plays and what its unmute lands on), the ramp is monotonic and
#                   reaches the same bytes as an unfaded render.
# DIST (tests/dist_models_test.c, FASE 2): the five models of the insert -- SOFT, TAPE, HEARTH, FLUX and the new
#                   FOLD (a triangle wavefolder): each sounds at DRIVE 90, stays inside 16 bits, FOLD's peak matches
#                   SOFT's (loudness-neutral) and carries no DC, the five renders differ, and DRIVE 0 takes TYPE out
#                   of the chain.
# DRUM-X (tests/drumx_test.c): the DRUM engine (src/drumx_voice.c): every lane sounds, stays under full scale and ends,
#                   MORPH A <-> B (also while a hit rings), PITCH, the hat choke, MRPH on the knob; demos in build/drumx_demo/.
# NOISE (tests/noise_test.c): the engine (src/eng_noise.c): COLR's slope (white, pink, brown), the filter and the
# ADDTV (tests/additive_test.c, 1.2.6): the additive engine (src/eng_additive.c): the eight partials, the
#                   profiles and the morph between them, TILT, the spectral DECAY, STRETCH, SUB, the band limit,
#                   health and cost.
# WTABLE (tests/wavetable_test.c): the wavetable engine (src/eng_wavetable.c): the eight frames' spectra and the morph
#                   between them (sine, triangle, saw, vocal), HARM's tilt, SUB, UNI's beating, no aliasing at any octave
#                   from C1 to C8, the presets' DC / clipping / release, determinism, host cost.
#                   register clock following the key, META periodic at the key, no DC, no clipping at the
#                   corners, a note from silence the same twice, the cost per voice; demos in build/noise_demo/.
# DIGITAL -> FM6 (tests/fm4_test.c, built with FELUCCA_FM4=1): the retired four-operator engine against its conversion
#                   (src/fm4_convert.c): routes and carriers per algorithm, the presets' PTCH, and the sound (pitch,
#                   centroid, RMS envelope) of its presets and algorithms; demos in build/fm4_demo/. tests/digital_test.c
#                   (FELUCCA_FM4=1 too): DIGITAL's operator envelopes. Default builds have no DIGITAL (engine 1 reserved).
#                   tests/fm4_div0_test.c (UBSan, #61): the conversion without a divide that can be 0 gives the values the
#                   guarded form gave (every INDEX x FLT ENV, random sounds); a 0.9 project with DIGITAL ORGAN converts.
# FM6 (tests/fm6_test.c): the 6-operator FM engine (src/eng_fm6.c, src/fm6_core.c): the 32 algorithms' carriers, the
#                   operator envelopes (stages, rates, the voice ending), bit-stable notes, a click-free retrigger, no DC /
#                   clipping over the factory patches, the macros' directions, PTCH, pack / unpack and the SysEx
#                   layouts, the 6-voice cap, the cost per voice; demos in build/fm6_demo/.
# FM6 BANK (tests/fm6bank_test.c, JIANT 0.6.11 from Felucca 1.4.1): the voice bank (src/fm6_vbank.c) and its editor
#                   commands against simulated NOR: write / read back, its sectors only, a power cut at any byte or erase
#                   (the old bank or the new one), a wrong CRC, SLOT B1..B32, the SLOT values stored before as before.
# ROBUST (tests/robust_test.c): damaged or crafted stored data and editor requests: engine numbers past the last
#                   refused, a retained older
#                   RAM project bounded, user preset patterns inside their fields, malformed requests never stop PLAY.
# Sanitizers (ASan + UBSan, when the compiler has them; SANITIZE=0 skips): the stored-data and protocol tests again
#                   (loader, M-UPGRADE entry, editor, projects, backup, ROBUST) and two short fuzz runs with fixed
#                   seeds: tests/fuzz_ed.c (editor SysEx and raw USB-MIDI packets), tests/fuzz_proj.c (mutated project
#                   stores -> import -> restore -> render). Longer runs: build/host/asan/fuzz_ed 300000 7 (iterations, seed), the same for the others.
#                   UBSan leaves out the DSP's intended wraps (signed overflow, shifts); bounds, object-size and
#                   pointer-overflow stay off as in Felucca (once for the user zones' XIP rebase).
# Change baseline entries only for reviewed, intentional differences in sound or cost;
# retain every unaffected golden / CPU / target entry. VERBOSE=1: every render.
set -e
# (FASE 5e) THE HOST TESTS COMPILE THE FIRMWARE'S PACKED TABLES. preset_pack.h and lz4_tables.h are written by the
# packing pass inside ./build.sh (they are read out of the target compiler's own object), so a checkout that has
# never been built for the AC791N stopped at "preset_pack.h: No such file or directory" -- the host job in
# c-cpp.yml had no toolchain and no build, so it was red since FASE 1. Build them here when they are missing.
if [ ! -f build/gen/preset_pack.h ] || [ ! -f build/gen/lz4_tables.h ]; then
    echo "tables: build/gen is missing the packed tables (preset_pack.h, lz4_tables.h): building them with ./build.sh"
    mkdir -p build
    ./build.sh > build/tables.log 2>&1 || {
        tail -20 build/tables.log
        echo "::error::tables: ./build.sh failed: the host tests need JIELI_TOOLCHAIN and AC79_SDK to pack the factory tables"
        echo "tables: ./build.sh failed: the host tests need JIELI_TOOLCHAIN and AC79_SDK to pack the factory tables"
        exit 1
    }
fi

export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
# (FASE 1 2026-12-05) -include tests/host_clock.h: llvm-mingw's UCRT has no clock_gettime, and the timing
# suites (hostsim, uac_test, the benches) do not link without it -- the suite stopped at the first one and the
# rest never ran. The header is empty on POSIX hosts, so nothing changes where the symbol already exists.
CC="${CC:-cc} -O1 -Wall -Wno-unused-function -include tests/host_clock.h"
# (FASE 1 2026-12-05) THE SUITES THAT FORK. Nine of them run the firmware in a child process and include
# <sys/wait.h> unguarded, which does not exist on a Windows host: the run stopped at the first one after 827
# green checks and the lint and the golden renders after it never ran. Each is built and run through this
# helper, which reports the block on a host without POSIX headers and changes nothing where they exist.
POSIX_HDRS=0
printf '#include <sys/wait.h>\n' | $CC -E -x c - >/dev/null 2>&1 && POSIX_HDRS=1
posix_test() {   # posix_test BIN SRC DESCRIPTION [extra compiler flags]
    _b=$1; _s=$2; _d=$3; shift 3
    if [ "$POSIX_HDRS" = 1 ]; then
        $CC -O2 -w -Ibuild/gen -Ifirmware/src "$@" -o "$OUT/$_b" "tests/$_s" -lm
        run "$_d" "$OUT/$_b"
    else
        echo "== blocked: $_s needs <sys/wait.h> (POSIX), not available with this host's compiler"
    fi
}
# POLY=10 builds every host test with NVOICE=10 (firmware/src/core.h): the 10-voice profile, which is still
# built and measured. The shipped value is 12. Anything else is refused, so a typo cannot quietly produce a
# build whose voice count nobody wrote down.
case "${POLY:-12}" in
    12) ;;
    10) CC="$CC -DNVOICE=10"; echo "poly: 10 voices (NVOICE=10; the shipped build is 12)" ;;
    *)  echo "poly: POLY=${POLY:?} (the measured profiles are 10 and 12)" >&2; exit 2 ;;
esac
fail=0
mkdir -p build
RUNOUT=$(mktemp build/qg-test.XXXXXX) || { echo "cannot create the run's output file"; exit 1; }
trap 'rm -f "$RUNOUT"' EXIT

# (2.16) A group that did not run is not a green result. Every "skip" here says so in the summary, and
# STRICT_EMU=1 (CI, where emsdk is installed by the workflow) turns a skipped emulator group into a
# failure: a run that cannot build the WASM must not look like a run that did and passed.
skips=""
n_skip=0
skip() { n_skip=$((n_skip + 1)); skips="$(printf '%s\n  - %s' "$skips" "$1")"; echo "== SKIPPED: $1"; }
# (1.3.7) A check that fails says which one, right there: a suite of hundreds of commands whose only trace
# of a failure is a `fail=1` needs the whole log to find it, and in CI that log needs a credential to read.
# The line is plain text on purpose (no GitHub syntax in a test script): anyone greps for FAIL.
# (FASE 5e) A FAILURE NAMES ITSELF where the CI can see it: the log of a GitHub job is not readable without admin
# rights on the repository, and ":error:" is what the run's annotations carry, so a red job says which test failed.
run() {
    n="$1"; echo "== $n"; shift
    # (FASE 2/9) A FAILING TEST IS REPORTED, NOT SWALLOWED BY `set -e`. A plain "$@" here exited the whole
    # script on the first failure (the suite stopped at the CPU-budget gate, and no later test ran, with no
    # summary); the if/else is the same command, the status still reaches `fail`, and the run goes on.
    # (FASE 2/3 2026-12-03) A FILE OF THIS RUN, NOT A PATH OF THE MACHINE. This wrote /tmp/qg-test.out: two runs
    # of the suite at once (a CI matrix, a developer with a second shell) shared it, and on a host where the path
    # already belonged to another user `> ` failed and every group was reported as a FAIL while `cat` printed that
    # other project's output -- a suite that lies in both directions. mktemp makes it this run's own file.
    # (FASE 1/7 2026-12-26) A TEST THAT NEVER ENDS MUST BE NAMED, NOT LEFT RUNNING. Two `host tests` runs of this
    # suite sat in this step for more than half an hour with no line in the log and no failure, and a job that hangs
    # reports nothing: the release package waits for it, the release never publishes, and no test is guilty. With a
    # window, the hung test dies as status 124, `run` prints FAIL with its own name and the job ends red in minutes.
    # The window is generous (20 min; no test of this suite needs 20) and QG_TEST_TIMEOUT overrides it.
    if command -v timeout >/dev/null 2>&1; then
        if timeout "${QG_TEST_TIMEOUT:-1200}" "$@" > "$RUNOUT" 2>&1; then r=0; else r=$?; fi
        [ "$r" = 124 ] && echo "(this test outlived its ${QG_TEST_TIMEOUT:-1200} s window)" >> "$RUNOUT"
    else
        if "$@" > "$RUNOUT" 2>&1; then r=0; else r=$?; fi
    fi
    cat "$RUNOUT"
    [ "$r" = 0 ] && return 0
    fail=1
    echo "FAIL: $n"
    echo "::error::FAIL: $n"                    # the test's name, and the last lines it printed, in the annotations
    tail -8 "$RUNOUT" | while IFS= read -r l; do
        [ -n "$l" ] && echo "::error::$l"
    done
}

# A merge that left its markers behind compiles anyway when FELUCCA_VERSION comes in with -D, which is how the
# host tests build; the AC791N build does not define it, so `firmware/src/felucca.c` with a `<<<<<<< HEAD` inside
# its #ifndef failed there and only there, named as a build step and not as a file (v2.7.1 merge, 2026-11-11).
# Checked first, by file and line, so the next one is named here.
markers=$(grep -rn -e '^<<<<<<< ' -e '^>>>>>>> ' --include='*.c' --include='*.h' --include='*.py' --include='*.sh' \
    --include='*.yml' --include='*.json' firmware tests tools web .github 2>/dev/null || true)
if [ -n "$markers" ]; then
    echo "$markers"
    run "no source file carries a merge conflict marker" false
else
    run "no source file carries a merge conflict marker" true
fi

run "release gate: a 3.x tag needs an explicit repository approval" python3 tests/release_gate_test.py
# (FASE 1, 2026-12-10) the gate that decides whether a package may be published: absent, cancelled, red, another
# SHA, another workflow, a manifest of another commit and a source change after the suite all have to say no.
run "host suite gate: no run, cancelled, red, another SHA, another workflow, another manifest or a source change after the tests never open the gate" python3 tests/host_suite_gate_test.py
# (4.0.0) the hub card: every published rule, and the sounds line that keeps the listing from stopping
run "the Firmware Hub card: every published rule holds, sounds declared, dropping it fails" python3 tests/fmhub_card_test.py
# The release set is one package described by six files; a release used to be assembled by hand and the sums
# drifted from 1.3.5 to 1.3.8. This is the same check tag-and-publish runs before it creates a tag.
# (3.3.40) THE SET IS CHECKED WHERE THERE IS ONE, AS docs/RELEASE_POLICY.md SAYS: "tests/run_tests.sh runs
# the check in warning mode: the suite does not go red for work in progress, but it says it every time".
# A tree whose FELUCCA_VERSION has no package (v3.3.39 while main publishes v3.3.38) made --check answer only
# "release/felucca-v3.3.39.fwsc is missing", and that turned the warning into a red. The check that owns that
# state is tests/release_due.py, which names how many commits wait for a release. With a package on disk the
# full six-file check runs, and so do coherence.yml, release_package.yml and tag-and-publish.yml: the gate on
# publishing never depended on this line.
_v=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c | head -1)
if [ -f "release/felucca-$_v.fwsc" ]; then
    run "release set: package, both SHA256SUMS, the site's versions.json and the installer's meta describe one package" python3 tools/make_release.py --check
else
    run "release set: this tree carries $_v and has no package yet: the release is due, not broken" python3 tests/release_due.py
fi
# (CIERRE 2026-12-27) THE RULE ASKS THE FIRMWARE. release_due.py failed the tree with three commits that
# touch only tests, docs and .gitignore; a version invented to green it is what AGENTS §10 forbids. The
# classification that fixed it is pinned here: what the image is built from owes a release, the rest does not.
run "release due: a firmware path (firmware/, build.sh, tools/build.py, tools/gen_*) owes a release; a test, a document, .gitignore, a workflow, the site and the emulator do not; a mixed commit does" \
    python3 tests/release_due_test.py
# The matrix is the record and the index is generated from it: a row that goes back to PENDING, or a fixed
# row nobody re-read, fails here instead of being discovered by whoever reads the gate next.
run "evidence index: docs/EVIDENCE.md is exactly what docs/VALIDATION_MATRIX.md says" python3 tools/evidence_index.py --check

# A preset carries six more values; a seventh is dropped by the compiler in silence (AURORA DRIFT named an
# aftertouch its matrix never got, 1.5.19 to 1.12.11). The tables are read, so the count is a test.
run "factory presets: every x[] fits its six slots" python3 tests/preset_slots_test.py
run "XIP off: every SFC entry point runs with interrupts masked" python3 tests/xip_off_test.py
    # (FASE CRASH 1/2 2026-12-24) THE FLASH WINDOW RUNS WITH XIP OFF: a loop in there that does not end stops the
    # main loop and the audio ISR at once and the watchdog resets the unit with nothing to read -- the shape of the
    # capture of 2026-12-24 (HANG (WDT), LOOP 139924 ms, AUD+3). Every wait in the driver must be counted, not only
    # timed by a clock that can itself fail. Self-checked with a clock-only wait and an empty loop it must reject.
    run "FLASH WAITS: every wait in the flash driver is counted, not only timed" python3 tests/flash_wait_bound_test.py
    # (FASE 4/6 2026-12-26) THE RULE FOR THE WHOLE TREE, not only the flash driver: a wait on hardware or on state
    # another task publishes needs a second exit, and the nine intentional infinite loops are declared with their
    # reason and must still exist. It found ed_flash_stop, whose only bound was the TIMER5 clock and which fed the
    # watchdog on every pass. Self-checked with an unbounded poll and with a declared hold.
    run "WAIT AUDIT: every wait on hardware or state has a second exit (9 declared holds)" python3 tests/wait_audit_test.py
# (v3.5.12) THE MASK, THE HALF AND THE MAILBOX. One counted mask for the whole tree (a nested save inside
# fm1_irq_off used to re-enable what the outer section had masked), no return inside an IRQ-off section, the
# flash window refusing a core-1 job in flight, the half acked before it is rendered, and the mailbox's cache
# lines and csync fences kept.
run "IRQ guard: one counted mask, no early exit, the XIP window refuses a busy core 1, the half acked first, the mailbox fenced" \
    python3 tests/irq_guard_test.py
    python3 tests/irq_pairs_test.py          # (FASE 4/10) no section is left open by an early return
    python3 tests/soak_count_test.py         # (FASE 8/10) the soak counts 36 for 54 -> 90, wraps, gaps, error classes
    python3 tests/soak_matrix_test.py        # (FASE 13/13) the soak's matrix plan and its 12 rows, booked against
                                             # a port that does not exist: the bookkeeping, never the hardware
# (v3.5.13) CASE A: THE RENDER PATH NEVER TOUCHES THE FLASH. PAGE 68 (PROJECT) read the project bank from inside
# draw_graph -- a flash window in the frame, and proj_scratch under a save in flight. The names are read by the main
# loop now; this fails if any drawing function reaches the driver or the scratch again.
run "Render flash: no drawing function reaches the flash or the project scratch; the loop reads the bank"  \
    python3 tests/render_flash_test.py
    python3 tests/p0_v3630_sequence_test.py
# (v3.5.15) CASE B: no interrupt handler reaches the flash. The walk starts at the handlers the tree attaches and
# follows the linked image's call graph; the forbidden set is built from where the code lives, not from its spelling
# (seq.c has its own fl_* and st_* and neither is the flash).
run "ISR flash: no handler reaches the flash, the stored state or SFC_CON (linked image)"     python3 tests/isr_flash_test.py
run "exception frame: the pushes, the reads and the return pop agree on one layout" python3 tests/vec_frame_test.py
run "RAM fault block: stubs and the handler run from RAM and record before they call" python3 tests/ram_fault_test.py

# (FASE 5/8) THE LEVELS, NOT ONLY AT C4 AND VELOCITY 100. tests/preset_levels was a measurement nobody ran in
# this suite: one note, one velocity, one second and a half, and a sound could be silent at the bottom of the
# keyboard, dead to velocity or past full scale and the run stayed green. --scan renders every preset at C2 / C4 /
# C6 and at velocity 1 / 100 / 127 on a clean pool and a clean FX state, and gates the three things the bank must
# not do: clip, go silent on a note, or ignore the player (one DX pad with KVS 0 is listed with its reason).
$CC -O2 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/preset_levels" tests/preset_levels.c -lm
run "factory presets: C2 / C4 / C6 and velocity 1..127, nothing clips, nothing is silent, velocity is not ignored (level scan)" \
    "$OUT/preset_levels" --scan

$CC -Ibuild/gen -Ifirmware/src -o "$OUT/storage_test" tests/storage_test.c
run "flash storage (A/B, torn writes)" "$OUT/storage_test"

$CC -Ibuild/gen -Ifirmware/src -o "$OUT/upreset_test" tests/upreset_test.c
run "user presets (UP_PUT parser, bank round trip, versions, PHYS DRUM and SAMPLE PERC -> DRUM, grid records, DIGITAL kept)" "$OUT/upreset_test"

$CC -Ibuild/gen -Ifirmware/src -o "$OUT/input_test" tests/input_test.c
run "keys and buttons: fast press, long release, bouncy contacts (one note each), glitches, encoders" "$OUT/input_test"

$CC -Ibuild/gen -Ifirmware/src -o "$OUT/midi_uart_test" tests/midi_uart_test.c
run "TRS MIDI parser" "$OUT/midi_uart_test"

$CC -Ibuild/gen -Ifirmware/src -o "$OUT/flash_id_test" tests/flash_id_test.c
run "flash identification: allowlist, two agreeing reads, 1 MiB capacity, protection -> RAM-only" "$OUT/flash_id_test"

    $CC -Ibuild/gen -Ifirmware/src -o "$OUT/mc_selftest_test" tests/mc_selftest_test.c
run "second core: the boot self-test refuses a misread shared mailbox" "$OUT/mc_selftest_test"
    # (FASE 2/3 2026-12-27) the mailbox's predicate, run on the host: -DFM1_MC_HOST gives the struct and
    # fm1_mc_job_busy() without the pi32v2 registers. A given-up core (fm1_mc_on = 0, job != done for ever) must
    # answer "not busy": fl_enter used to refuse every flash operation from then on.
    $CC -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/mc_box_test" tests/mc_box_test.c
run "second core: the mailbox's 'is a job in flight?' predicate, including the given-up core" "$OUT/mc_box_test"

HALF=$(sed -n 's/^#define HALF_FRAMES \([0-9]*\).*/\1/p' firmware/src/core.h)
$CC -O2 -Ibuild/gen -Ifirmware/src -DT_CDC=1 -DHALF_FRAMES=$HALF -o "$OUT/uac_test" tests/uac_test.c -lm
run "USB audio input: descriptors (with CDC), ring and packets, 44.1 -> 48 kHz resampler, 48 kHz stream" "$OUT/uac_test"
$CC -O2 -Ibuild/gen -Ifirmware/src -DT_CDC=0 -DHALF_FRAMES=$HALF -o "$OUT/uac_test_nocdc" tests/uac_test.c -lm
run "USB audio input: descriptors (without CDC), ring and packets, resampler, 48 kHz stream" "$OUT/uac_test_nocdc"
# USB descriptor layouts (#67): CDC UAC LAYOUT CDC-presented 48K; layout 0 and the console left out = 1.0's bytes
# (+ the 48 kHz rate with 48K = 1, the default; 48K = 0: byte for byte)
for v in 1.1.0.1.1 1.1.1.1.1 1.1.2.1.1 1.1.3.1.1 1.1.0.0.1 1.1.2.0.1 0.1.0.1.1 1.1.0.1.0 1.1.0.0.0 1.1.2.1.0 0.1.0.1.0 \
         1.0.0.1.1 1.0.1.1.1 1.0.0.0.1 0.0.0.1.1; do
    IFS=. read -r t_cdc t_uac t_lay t_on t_48 <<EOF
$v
EOF
    $CC -DT_CDC="$t_cdc" -DT_UAC="$t_uac" -DT_LAYOUT="$t_lay" -DT_ON="$t_on" -DT_48K="$t_48" -o "$OUT/usb_desc_test" \
        tests/usb_desc_test.c
    run "USB descriptors: CDC $t_cdc (presented $t_on), UAC $t_uac (48 kHz $t_48), layout $t_lay" "$OUT/usb_desc_test"
done

if [ "${NO_PACKAGE:-0}" = 1 ]; then
    echo "== skip the package / loader tests (NO_PACKAGE=1: no ./build.sh package)"
elif [ ! -f "$AC79_SDK/cpu/wl82/tools/uboot.boot" ]; then
    # (FASE 1 2026-12-05) `fm1pkg_make.py` needs the vendor SDK's uboot.boot to build the .fwsc these tests
    # read, and a Windows host without the SDK used to abort the whole suite here, after 615 checks had passed
    # and before the lint and the golden renders ran. It is a blocked requirement and it is reported as one;
    # with the SDK present (CI, WSL2) the block runs exactly as before.
    echo "== blocked: the package / loader tests need $AC79_SDK/cpu/wl82/tools/uboot.boot (set AC79_SDK, or NO_PACKAGE=1)"
else
    PKG="$(ls build/felucca*.fwsc 2>/dev/null | head -1)"    # a release build names it felucca-X.Y.fwsc
    [ -n "$PKG" ] && [ -f "$PKG" ] || { echo "run ./build.sh first (or NO_PACKAGE=1 for the host-only run)"; exit 1; }

    $CC -DOWN_PKG=1 -o "$OUT/ota_test" tests/ota_test.c
    run "M-UPGRADE entry (own loader)" "$OUT/ota_test" "$PKG"

    # (FASE 1/3 2026-12-25) 0x14: the crash record of .noinit over the same SysEx channel. The hooks that touch flash,
    # commit or the screen fail the test if 0x14 ever calls one of them, so "a read" stays a read.
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -DFELUCCA_OTA_CRASH=1 -o "$OUT/ota_crash" tests/ota_crash_test.c 2>/dev/null || \
        $CC -O1 -w -Ifirmware/src -Ifirmware/hal -DFELUCCA_OTA_CRASH=1 -o "$OUT/ota_crash" tests/ota_crash_test.c
    run "0x14: the crash record over SysEx (frame, statuses, crc, no flash touched)" "$OUT/ota_crash"         "$OUT/fm1_crash_frame.hex"
    # (FASE 2/3 2026-12-26) the same frame, decoded by the tool the PC runs: 24 words, CRC, nonce, and a flipped byte
    # must be refused. This is the C encoder and the Python decoder proved against each other.
    run "0x14 frame: the firmware's own bytes decode word for word with tools/fm1_crash.py"         python3 tests/fm1_crash_frame_test.py "$OUT/fm1_crash_frame.hex"

    head -c 200000 build/felucca.bin > "$OUT/old_app.bin"
    python3 tools/fm1pkg_make.py "$OUT/old_app.bin" build/loader/ota.bin "$OUT/old.fwsc" >/dev/null
    $CC -o "$OUT/ldr_test" tests/ldr_test.c
    run "update loader: other app -> this build" "$OUT/ldr_test" "$OUT/old.fwsc" "$PKG"
fi

if [ -f build/gen/felucca_tables.h ]; then
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/hostsim" tests/hostsim.c -lm
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/scale_test" tests/scale_test.c -lm
    run "scales: white-key mapping and note lifecycle" "$OUT/scale_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/speaker_test" tests/speaker_test.c -lm
    run "SPEAKER EQ: FLAT / LOWCUT / BASS+ responses, BASS+ harmonics of the bass, the sub cut, no offset after" "$OUT/speaker_test"
    run "DSP render (ANALOG preset 0)" "$OUT/hostsim" 0 0 1 "$OUT/render.wav"
    mkdir -p build/tracks_demo
    run "TRACKS: 4-track pattern, live recording (lengths, swing), voice budget, engine switch, cost" env TRACKS=build/tracks_demo "$OUT/hostsim" 0 0 1 "$OUT/tracks.wav"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/project_test" tests/project_test.c -lm
    run "project formats (FUN1..FUN5 -> FUN6, the grid and song chain; DIGITAL tracks -> FM6, SAMPLE PERC -> DRUM)" "$OUT/project_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/pattern_len_test" tests/pattern_len_test.c -lm
    run "pattern length per track (LEN 4 and 6 wrap on their own step 0; 5 / 7 / 12 / 64 through a project)" "$OUT/pattern_len_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/motion_test" tests/motion_test.c -lm
    run "motion, whole-step chance, FUN7 migration, song restore, ARP repeat and the 1.2 ARP modes" "$OUT/motion_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/morph_audible_test" tests/morph_audible_test.c -lm
    run "MORPH moves the samples: every engine with a morph path renders a different waveform when P_MORPH moves under a held note (and without a click)" "$OUT/morph_audible_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/microstart_test" tests/microstart_test.c -lm
    run "M.STRT: a note waits a random 0..20 ms and no two notes wait the same (audio), the wait is silence and does not click, the level holds; N.RATE: the random wander holds 46 ms or a tempo division, down to 1/16" "$OUT/microstart_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/lofi_tclk_test" tests/lofi_tclk_test.c -lm
    run "LOFI T.CLK: NOTE restarts the formula every note, FREE joins it where the track clock is (audio, not a screen), keeps the level, survives a sound change and does not click" "$OUT/lofi_tclk_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/pm_test" tests/pm_test.c -lm
    run "(FASE 2) PM: ANALOG's WAVE = PM and PHASE's LINE = PM bend the phase, move with MORPH / DCW, brighten and are not SIN / MIX / RING" "$OUT/pm_test"
    posix_test phase2_test phase2_test.c "FASE 2: every engine's CHARACTER bank moves the sound, LFO SLEW / INVERT, ENV VEL, the pages and a project round trip"
    # (FASE 3) PHASE's tenth wave: RECT. Ten renders, one per WAVE value, ten different sounds; RECT in range,
    # DC-blocked and deterministic; the nine waves of before keep their names (and so their stored numbers).
    posix_test phase_wave_test phase_wave_test.c "FASE 3: PHASE's ten waves are ten different sounds, RECT in range and DC-free, the old nine unchanged" -Itests
    posix_test phase5_test phase5_test.c "FASE 5: BAR is the bar's phase as a matrix source (silent when stopped, an arc inside the bar) and ATK DEC REL are the envelope's times as destinations (VEL -> ATK lengthens the loud note, nothing leaks)" -Itests

    posix_test morph_test morph_test.c "FASE 6: MORPH SCENES: four captured states of one sound, the position between a pair interpolates (0 is A, 127 is B), a jump walks 3 a frame, and a preset load leaves the scenes alone" -Itests

    # (FASE 1 2026-12-05) this one builds without <sys/wait.h> but NEEDS it: the two renders of every transition
    # run in separate processes, and without fork it falls back to one process, prints "THE RUNS ARE NOT
    # COMPARABLE" and fails five checks it cannot decide. A check that cannot be decided is blocked, not red.
    posix_test morph_five_test morph_five_test.c "MORPH under load: five parts, the FX buses, MIDI notes and a preset load -- every transition measured (latency, slew to 90%, click) with the two renders bit-identical before the turn" -O1 -DNPART=5
    run "the particle pool bays: EDIT ribbon draws none, HOME and the visualizer keep theirs inside their own rect, no allocation" python3 tests/particle_bounds_test.py
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/ratchet_test" tests/ratchet_test.c -lm
    run "RATCH: x1..x4 in a step (notes, chords, drum hits), gates, chance, swing, projects, user presets, CHANCE page" "$OUT/ratchet_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/chord_scale_test" tests/chord_scale_test.c -lm
    run "CHORD: the 16 scales x 12 roots x 11 modes x 4 voicings stay in the key; the seven-note walk unchanged" "$OUT/chord_scale_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/midi_control_test" tests/midi_control_test.c -lm
    run "USB/TRS clock, bend, sustain, ownership and panic recovery" "$OUT/midi_control_test"
    $CC -O1 -w -DFELUCCA_FM4=1 -Ibuild/gen -Ifirmware/src -o "$OUT/digital_test" tests/digital_test.c -lm
    run "DIGITAL (retired, built here with FELUCCA_FM4=1): operator envelopes/levels" "$OUT/digital_test"
    $CC -O2 -w -DFELUCCA_FM4=1 -Ibuild/gen -Ifirmware/src -o "$OUT/fm4_test" tests/fm4_test.c -lm
    mkdir -p build/fm4_demo
    run "DIGITAL -> FM6: the conversion against DIGITAL (FELUCCA_FM4=1): pitch, centroid, RMS envelope; demos" \
        "$OUT/fm4_test" build/fm4_demo
    $CC -O2 -w -fsanitize=integer-divide-by-zero -fno-sanitize-recover=all -Ibuild/gen -Ifirmware/src \
        -o "$OUT/fm4_div0_test" tests/fm4_div0_test.c -lm
    run "DIGITAL -> FM6 without a divide by zero (#61): the same values as before, a 0.9 ORGAN project (UBSan)" \
        "$OUT/fm4_div0_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/theme_test" tests/theme_test.c -lm
    run "themes: contrast, text blending and font metrics" "$OUT/theme_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/text_ref_test" tests/text_ref_test.c -lm
    run "text: pens, kerning and pixels equal the reference renderer" "$OUT/text_ref_test"
    if python3 -c "import PIL" 2>/dev/null; then
        run "text spacing: glyph gaps against the font's own (16x supersampled), S M <= 0.25 px, L <= 1.0 px (one phase in the XIP budget)" \
            python3 tests/text_spacing_test.py build/gen/ui_fonts.h
    fi
    $CC -O1 -w -Ibuild/gen -o "$OUT/settings_test" tests/settings_test.c
    run "settings: PER1..PER4 migration, palette ids and preference preservation" "$OUT/settings_test"
    # (FASE 6/7 2026-12-27) THE BACKUP AND THE RESTORE PATHS NAME THE BACKEND THE HAL ACTUALLY HAS.
    run "tools: MidoBackend is the class, backup and restore build it" python3 tests/backend_name_test.py
    # (3.3.40) THROUGH posix_test: ui_test runs the firmware in forked children (scr_session_fork, the two cores
    # of the second test) and calls pipe/fork/waitpid unguarded, so on a host without <sys/wait.h> it used to stop
    # the run at "call to undeclared function 'pipe'" -- six compile errors and no UI checks at all. The helper
    # reports it as blocked there, which is what a requirement this host cannot meet is, and builds it where the
    # headers exist with the same sources.
    posix_test ui_test ui_test.c "UI: sounds keep steps, undo, recording, MIDI overflow, pending saves, panel recovery, drum grid, song chain, GREY gray, MONO neutral"
    # (FASE 2, BUG 113, 2026-12-20) THE RESTORE PATH UNDER THE SANITIZERS. UI_ONLY=load_draw draws all 92 pages after
    # three projects come back through the path the boot restores from; UI_ONLY=load_fuzz mutates a field of 400
    # records to any value its type can hold and keeps the ones the writer and the reader both accept, then restores
    # and draws them. A value the loader lets through that a drawer or an engine indexes with is a fault here.
    if [ "$POSIX_HDRS" = 1 ]; then
        $CC -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w -Ibuild/gen -Ifirmware/src -Itests \
            -o "$OUT/ui_test_asan" tests/ui_test.c -lm
        ASAN_OPTIONS=detect_leaks=0 run "FASE 2: all 92 pages drawn after each of three restores (ASan/UBSan)" \
            env UI_ONLY=load_draw "$OUT/ui_test_asan"
        ASAN_OPTIONS=detect_leaks=0 run "FASE 2: records with wild values that the writer accepts, restored and drawn (ASan/UBSan)" \
            env UI_ONLY=load_fuzz "$OUT/ui_test_asan"
    else
        echo "== blocked: the UI restore/draw sanitizer sessions need <sys/wait.h> (POSIX)"
    fi
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/planets_test" tests/planets_test.c -lm
    run "HOME worlds: a tap reaches each of the five bodies, and only there" "$OUT/planets_test"
    if [ "$POSIX_HDRS" = 1 ]; then   # (3.3.40) the same binary as the line above: blocked where it is
        run "UI: DICE ALL on its own, 50 throws in a row in one process (no state left by the test before)" \
            env UI_ONLY=dice_all UI_REPEAT_DICE=50 "$OUT/ui_test"
    else
        echo "== blocked: UI_ONLY=dice_all needs the ui_test binary, which needs <sys/wait.h> (POSIX)"
    fi
    FV=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c)   # (the splash, ABOUT: the real version)
    # (FASE 6 2026-12-05) THE SWEEP NEEDS A REAL STACK ON WINDOWS. Windows hands the main thread 1 MiB and Linux
    # hands it 8 MiB, so this binary died with 139 before writing a single line: it is the tool's own stack (the
    # harness keeps whole framebuffers as locals), not the firmware's, and the flag is PE-only. There was a second
    # fault behind it -- mod_dst_icon asked track_desc for ids past P_E7 and got a garbage descriptor whose label
    # was (const char *)-1, fixed in icons.c -- and with both the sweep exits 0 here: 219 screens x 22 palettes,
    # 0 lint findings, 4 192 036 alignment measurements with 0 off by 1 px.
    UISTACK=""
    case $(uname -s) in MINGW* | MSYS* | CYGWIN*) UISTACK="-Wl,--stack,67108864" ;; esac
    # (FASE 6 2026-12-10) EL BARRIDO DIBUJA UNA VERSION QUE NO SE MUEVE. Los frames llevaban FELUCCA_VERSION, asi que
    # cada subida de version reescribia los que muestran la version y el gate de pixeles se ponia rojo en un release
    # cuyo dibujo no habia cambiado: la re-base pedia un dispatch a mano antes de poder publicar. Este binario compila
    # con un token fijo, del mismo largo que una version real para no mover el layout: el baseline solo cambia cuando
    # cambia el dibujo. ui_test.c y las herramientas de captura siguen con la version de verdad.
    FV_SWEEP=$(python3 -c "import sys; sys.path.insert(0, 'tests'); import ui_pixels; print(ui_pixels.SWEEP_VERSION)")
    $CC -O1 -w $UISTACK "-DFELUCCA_VERSION=\"$FV_SWEEP\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_render" tests/ui_render.c -lm
    rm -rf build/ui_new/ppm           # (FASE 5) from empty: a frame left by an older run cannot stand in for one the
    mkdir -p build/ui_new/ppm build/ui_slot   # sweep failed to write, so the pixel gate below sees exactly this run's
    # (v1.5.14) the faces lost nine Latin-1 extras and the '~' no string draws: 2 480 B of the app slot. This is
    # what keeps that sound -- gfx.c falls back to '?' for a code a face does not have, which is a wrong pixel no
    # test would see. Static, over the generated faces and every literal in firmware/src.
    run "font charset: S and M cover every character the firmware draws (a glyph trimmed from the faces fails)" \
        python3 tests/font_charset_test.py
    run "UI renders: layout lint (every screen and palette, every page, engine and column value), GREY gray, MONO neutral, alignment by ink (1 px fails), draw cost" \
        "$OUT/ui_render" build/ui_new build/ui_slot
    # (v1.5.5) the phase-2 report's three UI defects, on the RECTANGLES they touch: the preset pop-up's close leaves
    # no fragment in the MIXER's dB zone, the tempo's ink shares no pixel with the T3/T4 cushions (six columns and
    # LARGE), and a track change (ALGORITHM's encoder) writes only what changed -- with the frame identical.
    run "UI regions: pop-up close, the tempo against the T3/T4 cushions, a track change's cost" \
        "$OUT/ui_render" --regions
    # (v1.5.6) and what an untouched frame costs: over the 201 scenes of the sweep, the pixels the drawer sends to the
    # panel with nothing changed. It was 1 485 216 (29 280 on every page, the whole 240 x 122 band again) and is 109 056
    # with gfx's identical-band skip; a page that starts re-sending what the panel has fails this step.
    run "UI idle: an untouched frame sends the panel nothing it already has (201 scenes)" \
        "$OUT/ui_render" --idle
    # (v1.5.15) and what ONE STEP of HOME's ambient layer (and the MIXER's meters) costs the panel: gfx.c keeps a
    # hash a row now, so a step writes the rows that changed instead of the whole body (48 480 px). The mode also
    # proves the rows it did not send were the ones the panel already had, pixel for pixel, and that the step still
    # animates something (a fix that freezes the embers would pass the first two and fail this one).
    run "UI bands: a step of HOME's ambience / the MIXER's meters writes only the rows that changed AND leaves the frame a whole redraw leaves" \
        "$OUT/ui_render" --bands
    # (v1.5.20) issue #106's first symptom, measured where it was: the HEADERS of HOME 2..5, drawn twice with one step
    # of the clock between, in FLAT and LINE, with ANIM and with it off. A pixel that changes in the header band with
    # no value changing is the flicker; the mode also moves the tempo on purpose, so a header that simply stopped
    # repainting cannot pass (`--regions` B proves the same ink shares no pixel with T3/T4, `--bands` that the body
    # writes only what changed).
    run "UI headers: HOME 2..5 stand still in FLAT and LINE, with ANIM and without it, and the tempo still lands in the header" \
        "$OUT/ui_render" --headers
    # (v1.5.20, issue #105) what the instrument would SAY, through the real path (ui.c ann_ui -> announce.c): nothing
    # with no reader, the page on HELLO, the row of MENU with its tab, name and value as the selection moves, its
    # value once a turn settles, and WHERE answering with both. The voice is the reader's; this is the bytes.
    run "Screen reader: silence without a reader, the page, the MENU row said and its value announced once it settles" \
        "$OUT/ui_render" --announce
    # (FASE FX 2026-11-27) the pages that must MOVE, measured in pixels: the chorus answering its four knobs, the
    # FX page's meters at 0.9 / 10 / 60 %, the six blocks of FX > BUSES and the ADSR's attack (before and after).
    run "FX animation: chorus, the FX meters, the six BUSES blocks and the ADSR's attack, in pixels" \
        "$OUT/ui_render" --fxanim
    # (FASE 1 FX 2, 2026-12-06) THE TWO DELAY PAGES, EACH ON ITS OWN: a still picture in silence, the hit lighting
    # on the frame it is struck, the playhead walking through the window, the lit repeat following fx_dly_gen, and
    # TIME / FEEDBK / TONE / MIX (1/3) and WIDE / PITCH / SPRAY / MOD (2/3) each changing its own part of it.
    run "DELAY pages: DLY 1/3 and DLY 2/3 follow the bus, frame by frame, and every knob of each moves its own part"         "$OUT/ui_render" --dlyanim
    # (FASE 2, 2026-12-06) HOME's five bodies and the six parts: with the drift live (-DUI_NO_DRIFT=0, the frozen
    # build has no excitation to measure) a note on part 1 or 4 lights planet 1, the two outer worlds stay scenery,
    # a muted part excites nothing and the next note adds to the body instead of resetting it.
    $CC -O1 -w -DUI_NO_DRIFT=0 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_render_live" tests/ui_render.c -lm
    run "HOME planets: each body answers its own part, muted parts are silent, and notes add"         "$OUT/ui_render_live" --planets
    # (FASE 7) the FX mini icons do not move on their own: the DLY emblem on pages 1/3 and 2/3 over five frames in
    # every palette, and the four card icons of every FX page. The report was that they wobbled; before the fix the
    # first check counted 518 changed pixels, and a test that cannot fail is not a test.
    run "FX icons: the DELAY emblem and the cards hold their position, frame to frame, every palette" \
        "$OUT/ui_render" --fxicons
    if python3 -c "import PIL" 2>/dev/null; then python3 tests/ui_render.py build/ui_new build/ui_slot; fi
    # (AUDITORIA EDIT 2026-12-18) cada mando con descriptor de las paginas EDIT de los diez motores activos
    # debe mover el panel dibujado (hash aislado del grafico); una pagina o mando que no responde falla.
    run "EDIT audit: every control on every EDIT page of the ten active engines moves the drawn panel" \
        "$OUT/ui_render" --editaudit
    # (AUDITORIA FX/SEQ/HOME 2026-12-18) las paginas visibles FX y SEQ y las cinco pantallas HOME: cada mando
    # con descriptor mueve el dibujo (hash del panel); las acciones sin historial y los slots vacios se omiten.
    run "FX/SEQ/HOME audit: every control on the visible FX and SEQ pages and HOME screens moves the drawing" \
        "$OUT/ui_render" --sectionaudit
    # (FASE 5) and the pixels themselves against the tracked baseline: the lint above cannot see a glyph table, a
    # palette or a 1 px offset that still parses as aligned. `ui_pixels.py --update` only when it was meant.
    run "UI pixels: every frame the sweep draws is byte-identical to tests/ui_pixels.txt (a moved pixel fails)" \
        python3 tests/ui_pixels.py build/ui_new/ppm
    # (ETAPA 2 2026-12-11) THE BASELINE'S OWN PAPERS. The list is 7 505 hashes drawn on ubuntu-24.04 by the
    # suite's clang: it does not name the commit, the run or the renderer, and a local --update could accept a
    # regression as "the new truth". ui_baseline.py keeps the sidecar honest and refuses a mass move; the test
    # proves the refusal, so the next broken palette is reported instead of re-baselined.
    run "UI baseline: the list names its commit, run and renderer, and a mass move is refused" \
        python3 tools/ui_baseline.py verify
    run "UI baseline: verify, compare and the mass-change guard behave (the guard cannot be walked around)" \
        python3 tests/ui_baseline_test.py
    # (FASE 7) the perf log's host side: the CSV the console prints, read back from a capture made by hand. What it
    # cannot prove is what the unit does -- that is the unit's -- but it pins the shape of the line and the grouping.
    # (mini 3/7) THE PERF LOG DRAWS ITS THREE PICTURES WITH PILLOW. The suite ran it with the system `python3`, which
    # on a clean host has no Pillow while the project's own interpreter does, so the test failed on the environment
    # instead of on the code (ModuleNotFoundError: PIL, from tools/perf_log.py _canvas). It now prefers an
    # interpreter that has Pillow and falls back to python3, which skips nothing: if no interpreter has it, the test
    # still says so.
    PYPERF=python3
    for cand in .venv/bin/python python3; do
        if "$cand" -c "import PIL" >/dev/null 2>&1; then PYPERF="$cand"; break; fi
    done
    run "perf log: a captured stream is parsed, grouped by screen and by song, and its three pictures are written" \
        $PYPERF tests/perf_log_test.py
    mkdir -p build/capture            # (a clean build/ has no capture dir: the sed below used to fail first)
    sed 's/^int main(/int ui_render_main(/' tests/ui_render.c > build/capture/ui_render_nomain.c
    mkdir -p build/capture/ppm
    $CC -O1 -w -DUI_NO_DRIFT=0 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/capture_pokes" tests/capture_home_pokes.c -lm
    run "HOME's five touch reactions as drawn (UI_NO_DRIFT=0): each body's answer, five distinct ones, a tap off the bay is nothing, a second touch restarts" \
        "$OUT/capture_pokes" build/capture
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/home_roundtrip" tests/home_roundtrip_test.c -lm
    run "HOME round trip (UI_NO_DRIFT=1, fixed clock): 50 entries into and out of each of the five views, twice, entry by entry -- a page that does not come back the same fails" \
        "$OUT/home_roundtrip"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_sweep_order" tests/ui_sweep_order_test.c -lm
    run "the sweep's order is not state (FASE ADICIONAL 4): every screen drawn after the AUTO PAN page is the picture it was drawn first, in two palettes -- a clock, a decay or a seed that crosses screens fails" \
        "$OUT/ui_sweep_order"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/mix_peak_test" tests/mix_peak_test.c -lm
    run "HOME > MIXER: the peak tick stands at the level it reached (50 % and 88 % in different places, nothing left at the old fixed dot)" \
        "$OUT/mix_peak_test"
    # (FASE 4/5 P0) THE MIXER'S TITLE FEEDBACK ON ITS PIXELS: the voice load counts real active voices
    # in the shared pool (/12) and LIM lights from the real limiter envelope, with hv_view_sig() noticing
    # the change without ui.force.
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/mix_feedback_test" tests/mix_feedback_test.c -lm
    run "HOME > MIXER: real pool load (0/12 -> 5/12) and LIM from the real limiter envelope in the title row, no forced redraw" \
        "$OUT/mix_feedback_test"
    # (FASE 4/5 P0) THE INTEGRAL STABILITY MATRIX: a deterministic golden render, then 12 000 blocks with
    # five parts, DRUM-X, dense chords, stealing, FX, automation, MIDI, sequencer, recording, preset/engine
    # changes, UI navigation/knobs/redraws and project save/load cycles; then DRUM-X alone against the other
    # parts. No sample out of range, no clip, no voice over NVOICE, no lane out of 0..7.
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/p0_stability_matrix" tests/p0_stability_matrix_test.c -lm
    run "P0 stability matrix: golden render (hash, peak, RMS, DC, 0 clips) + 12 000 blocks of full-load stress and DRUM-X isolation" \
        "$OUT/p0_stability_matrix"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/scl_test" tests/scl_test.c -lm
    run "SCL as a player's tool (FASE 3): every chord shape recognised, the inversions named from the bass, ambiguity marked, the keybed's picture and its hit test agree, a tapped chord reaches the panel" \
        "$OUT/scl_test"
    # (FASE 5b) ANALOG's SYNC / SUB and ADDITIVE's DRAW, each knob measured: the neutral render, the octave
    # below, the hard sync, the descriptors, and every one of the ten knobs moving the audio by 1 % or more
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/analog_sync_test" tests/analog_sync_test.c -lm
    run "FASE 5b: ANALOG SYNC / SUB and ADDITIVE DRAW, each knob moves the audio (neutral is bit for bit)" \
        "$OUT/analog_sync_test"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/tune_test" tests/tune_test.c -lm
    run "QUANTUM TUNING (FASE 7): the cents a temperament asks for are the cents the engine plays (measured as a frequency ratio, 99 cents included), the class follows the note through transposition and octaves, pitch bend rides on top, the standard tuning is bit for bit what it was, USER slots keep what they are saved with, a corrupt or older settings record recovers to EQUAL" \
        "$OUT/tune_test"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_nav" tests/ui_nav_test.c -lm
    run "Navigation across HOME, VISUALIZER and the sections (UI_NO_DRIFT=1): 14 states walked twice, each compared with a full repaint of the same state -- a cached header, card or strip left stale fails" \
        "$OUT/ui_nav"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/crash_reset" tests/crash_reset_test.c -lm
    run "Crash reset causes (FASE 10b): VDDIO, VCM, 1V2 and the watchdog -- the boot shows the record once, the red page is drawn, and the CAUSE row names the stop" \
        "$OUT/crash_reset"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_flicker" tests/ui_flicker_test.c -lm
    run "Flicker (v1.7.20): HOME's visualizer, HOME's cards and the preset browser over eight detents each -- an element or band erased for one frame and back, or a row written twice inside a frame, fails" \
        "$OUT/ui_flicker"
    $CC -O1 -w -DGFX_MIX_COUNT=1 -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/blend_budget" tests/blend_budget_test.c -lm
    run "Blend budget (v1.7.21): blends a frame, counted -- the visualizer's veil is a table, not a mix a pixel (19 052 -> 4 396), and no screen may come back to mixing a big area dot by dot" \
        "$OUT/blend_budget"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/viz_worlds" tests/viz_worlds_test.c -lm
    run "VISUALIZER's two deep worlds: the giant reads tracks 1-3 and the rock 4-6 -- a loud half moves its own world only, and both carry a surface" \
        "$OUT/viz_worlds"
    $CC -O1 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/viz_layers" tests/viz_layers_test.c -lm
    run "VISUALIZER's deep field does not depend on the frame's timing: the band, its dust and the giant are drawn on every frame (late=0 vs late=1, 0 px apart), at every quality, and for 200 frames of music"         "$OUT/viz_layers"
    posix_test ui_test_fm4 ui_test.c "UI built with FELUCCA_FM4=1 (DIGITAL, kept in the tree): its OP pages, EDIT cycle, algorithm charts" -DFELUCCA_FM4=1
    $CC -O1 -w -DFELUCCA_FM4=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/ui_render_fm4" tests/ui_render.c -lm
    mkdir -p build/ui_fm4/ppm build/ui_fm4_slot
    run "UI renders with FELUCCA_FM4=1: DIGITAL's screens (EDIT, OP ENV, the 8 algorithm charts), lint, GREY gray, MONO neutral" \
        "$OUT/ui_render_fm4" build/ui_fm4 build/ui_fm4_slot
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/audio_test" tests/audio_test.c -lm
    run "audio: overload protection, bounded fades and DMA diagnostics" "$OUT/audio_test"
    # (1.4.4) POLY from the output: three keys on one part, three voices, three fundamentals in the spectrum, with
    # and without the load governor set (the owner's "no polyphony" is pinned here as behaviour that must hold)
    $CC -w -O2 -Ibuild/gen -Ifirmware/src -o "$OUT/poly_test" tests/poly_test.c -lm
    run "POLY: three keys give three voices and three notes in the output" "$OUT/poly_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_voices_test" tests/poly_voices_test.c -lm
    run "POLY (voices): eight and twelve notes on one part, five parts sharing the pool, LOAD LITE / ECO, MENU VOICES, the keybed, and the mix itself" "$OUT/poly_voices_test"
    # (FASE 3/6 2026-12-26) the note as the OUTPUT has it, in samples: a held key's onset and release, chords of 3,
    # 4, 6 and 8 keys starting in the same block, the sequencer's chord with STRUM 0 and set, the same pitch twice,
    # two parts of six on the pool of twelve, and a five-key chord recorded into a step that holds four
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/timing_out_test" tests/timing_out_test.c -lm
    run "TIMING (output): onset and length of a held note in samples, chords 3/4/6/8 together, STRUM 0 and set, repeats, 6+6 across two parts" "$OUT/timing_out_test"
    # (FASE 2, issue #107) the report's own path: the engine's preset, the keybed, 1..12 keys one at a time and at
    # once, SUSTAIN, the load budget, DUAL CORE, a long chord, fast on/off, and the voice states the monitor prints
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_report_test" tests/poly_report_test.c -lm
    run "POLY (issue #107): 1..12 keys on ANALOG BRASS / PLUCK and POLY, at once and one by one, SUSTAIN, LOAD TIGHT, DUAL CORE, long chord, fast on/off, release vs sounding and the peak" "$OUT/poly_report_test"
    # (FASE 2) a preset change on a silent track must not reset the instrument-wide performance layer
    run "PRESET CHANGE: perf_reset and fx_preset_flush are gated on the changed track having a voice, so a preset change from GLO MIXER on a silent track cannot cut the rest of the instrument" python3 tests/preset_change_order_test.py
    # (FASE 2) the power-on order of the audio path: held before the engine, opened after the second core
    python3 tests/boot_order_test.py
    run "BOOT ORDER: main.c holds the output before audio_init (the unmute lands on zeros, the fade is not spent behind the mute), opens it after the second core, and the HAL starts the engine before it unmutes" python3 tests/boot_order_test.py
    # (FASE 3, 2026-12-23) the splash's own defect, class by class: every blocking wait outside the main loop
    # must be bounded by something that cannot stop, and a wait that feeds must not feed without progress.
    run "BLOCKING WAITS: the panel wait, usb_retry, the console DTR wait and the audio bring-up cannot pass the 8 s watchdog unfed" python3 tests/blocking_waits_test.py
    # (FASE 2/10 2026-12-28) the same class, as a rule instead of a list of names: every `fm1_wdt_feed()` in the
    # firmware is registered with the exit that is not the clock, so a new wait cannot land with only a deadline.
    run "WDT FEED BOUND: every watchdog feed is registered with an exit that does not depend on TIMER5, and a registered one that loses it fails (mutation tested)" python3 tests/wdt_feed_bound_test.py
    # (FASE 2/10) the third mechanism of the together-stopped family: a loop inside a masked section that waits on
    # the clock the mask just stopped, or has no trip count. Mutation tested in the file itself.
    run "IRQ MASKED SPIN: no masked section in the firmware holds a loop that cannot end without the clock the mask stopped" python3 tests/irq_masked_spin_test.py
    # (FASE 4/10) the three stack tools answer one question: they must give one number, on a fixture shaped like the
    # jump table that made two of them say 4 288 B where the third said 7 632 B, and on the real listing when there is one.
    run "STACK TOOLS AGREE: stack_worst, stack_depth and stack_scan give the same worst chain (a jump table does not split a function)" python3 tests/stack_tools_agree_test.py
    # (P1 2026-12-29) TIMER4 envuelve cada 178.9 s y el watchdog son 8 s: diferencias sin signo, esperas con techo,
    # y el watchdog nunca alimentado desde una espera que no demuestra progreso.
    run "TIME WRAP: no signed tick difference, no wait without a ceiling, no watchdog feed inside a clock wait" python3 tests/time_wrap_test.py
    # (FASE 3) six parts, six engines, effects, chords, fast attacks, preset changes: the allocator's counters
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_stress_test" tests/poly_stress_test.c -lm
    run "POLY STRESS: 24 notes into 12 voices never exceed the pool, no part starved, no note denied, peak == what sounded, five parts + FX inside the block budget, an engine change under a held chord leaves nothing, 20 notes into 12 count their steals, 40 hanging notes clear without a reboot, a preset change on one part leaves the other part's shared window and its note, 30 preset changes under a chord leave no voice and 16-bit output" "$OUT/poly_stress_test"
    # (v1.5.13) the budget itself, measured: 8 / 10 / 12 held notes on one part all sound, the setting 10 / 8 is the
    # cap the allocator applies, LOAD ECO's 6 voices (4 a part) are what the monitor now prints, FM6's own 4, four
    # tracks at once, the release queue, and a preset change under a held chord that neither cuts the audio nor leaves
    # a voice behind. The class of every figure is this host's, not the unit's.
    # (v1.5.18) SEQ > TOOLS' OPERATORS, driven directly (firmware/src/seq.c seq_tool_apply): the four the page gained
    # (EUCLID, MIRROR, THIN, CRESC) and the ones it had, each checked on the pattern it produces, and on what it must
    # not touch (a step's timing, its gate, its chance).
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/seq_tools_test" tests/seq_tools_test.c -lm
    run "SEQ TOOLS: DUP HALF ROT REV CLEAR still as they were, EUCLID spreads the same notes over even onsets, MIRROR inverts the line around the tonic inside the scale, THIN takes every n-th onset out, CRESC gives the phrase a direction, and none of them writes past the length or moves a gate or a chance" "$OUT/seq_tools_test"
    # (v1.5.17) THE WHOLE INSTRUMENT: five live tracks and twelve voices together, concentrated, distributed and
    # saturated, with releases, the load governor, the FX, a preset change under the chord, TRACKS 4's sleep, and the
    # cost of waking T5 measured on the same machine in the same run.
    $CC -O2 -w -DNPART=5 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_five_test" tests/poly_five_test.c -lm
    run "POLY FIVE: five tracks 3+3+2+2+2 = twelve sounding, twelve in one part, 4+4+2+1+1, releases (six ringing), at the cap the released voice goes not a held one, the load governor does not cut a tail with room in the budget, ten with the FX on, a preset change under the chord, TRACKS 4 sleeps, saturation refuses nothing, and the host cost of 4 vs 5 tracks" "$OUT/poly_five_test"
    # (FASE 1/9) WHAT THE ALLOCATOR GIVES UP AND HOW: twelve at once, saturation, sixty rounds of stealing, long
    # releases (the inaudible tail goes, the audible one rings), a chord's fundamental, MONO / LEGATO / UNISON,
    # the sustain pedal, MIDI and the ARP, the in-place steal's amplitude/pitch/phase (no click) and the slots after.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/voice_steal_test" tests/voice_steal_test.c -lm
    run "VOICE STEALING: twelve at once, saturation, repeated stealing, long releases (the inaudible tail goes first), a chord's bass, MONO / LEGATO / UNISON leads kept, sustain pedal, MIDI + ARP bounded, the in-place steal ramps instead of jumping (amplitude and phase kept), every slot free and every kill booked" "$OUT/voice_steal_test"
    # (FASE 2/9) THE LOAD OF REFERENCE: five parts, five engines, twelve voices, the sends and their buses, the master
    # EQ, LFO + matrix, an ARP step and the sequencer, knobs and presets moving, a release and a steal together;
    # each part soloed and its output checked, no clip, no silence, p99 inside the block, steals and refusals counted.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/load_test" tests/load_test.c -lm
    run "LOAD: five tracks, five engines, twelve voices, FX on four parts and their buses, master EQ, LFO + matrix, ARP + SEQ playing, knobs and presets under load, a release and a steal together: no block clips or falls silent, every part carries signal on its own, the buses ring with every part muted, twelve still gated, nothing refused, p99 inside the audio deadline (host clock)" "$OUT/load_test"

    # (FASE 2 de esta ronda) WHO LOST THE VOICE: the per-part counters (taken / refused), a part with no window,
    # twelve released at once, a long session with engines moving under it, and the saturation of the counters
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_parts_test" tests/poly_parts_test.c -lm

    # (FASE 4 de esta ronda) the eight voicings, the four of before untouched
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/chord_voicing_test" tests/chord_voicing_test.c -lm
    run "VOICINGS: CLOSE LEAD OPEN +BASS give the notes they always gave, DROP2 and DROP3 move the second and third voice from the top an octave down, QUART stacks fourths, SPREAD lifts every other tone, and all eight keep every shape in range and in order on every key" "$OUT/chord_voicing_test"
    run "POLY PARTS: a full pool names the part that gave the voice, a part with no window is the one blamed, a release is not a steal, a long session with engines moving keeps sum(taken)=voices the pool took and ends empty and whole, and the counters saturate" "$OUT/poly_parts_test"

    # (FASE 3 de esta ronda) a step remembers the length the key was really held for
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/seq_dur_test" tests/seq_dur_test.c -lm
    run "SEQ DUR: playback ends the note where the recorded length says and dur 0 is the GATE, recording measures a quarter of the step as 4/16 and a chord keeps its longest key, a note that crosses steps keeps the tail it really held in the last TIE step (recorded and played back), and a project carries the lengths in the step itself (no byte when there is none)" "$OUT/seq_dur_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/seq_hold_test" tests/seq_hold_test.c -lm
    run "SEQ HOLD: a held note ties across the loop boundary (step 14 of 16 through 15, 0, 1, 2, 3), a twenty-step hold on a 32-step pattern is nineteen ties (the cap is the pattern's LEN, not sixteen), a hold that covers the whole pattern stops where it started and leaves its own step's note, and playback does not re-trigger it at step 0" "$OUT/seq_hold_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/seq_overdub_test" tests/seq_overdub_test.c -lm
    run "SEQ OVERDUB: the same pitch pressed twice in one step is one slot, two pitches are a chord, and a full step replaces its last slot (the shared st_add_note keeps the overdub rules)" "$OUT/seq_overdub_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/timing_fidelity_test" tests/timing_fidelity_test.c -lm
    run "TIMING FIDELITY: key/MIDI arrival timestamps, 1/32-step microtiming (old 1/16 values read at the same time), chords and fast passages without loss/duplicate/reorder, playback at step + micro within a block, and project round trip" "$OUT/timing_fidelity_test"
    # (FASE 4/6 2026-12-27) THE DURATION ITSELF, MEASURED IN SAMPLES: a key held 2 s, 500 ms, 100 ms and
    # 30 ms sounds for exactly that, a 3/4/5-note chord starts and ends in one block, the same pitch twice
    # keeps each note's own length, a release on a block boundary ends the note there, and a preset change
    # under a held note does not end it. Every number in its table is read from the gate, not assigned.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/note_duration_test" tests/note_duration_test.c -lm
    run "NOTE DURATION: live keys into one POLY part -- a key held 2 s / 500 ms / 100 ms / 30 ms sounds for that long within one block, chords of 3, 4 and 5 start and end in one block, the same pitch twice keeps each note's own length, a boundary release ends it there, a preset change under a note does not cut it" "$OUT/note_duration_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/note_duration_load_test" tests/note_duration_load_test.c -lm
    run "NOTE DURATION UNDER LOAD: MIDI note-on/off sounds for the gap asked for within one block; the same pitch on two parts releases independently; a 3-note chord under nine held voices starts in one block and steals nothing; three synth parts hold their gate while DRUM hits every block and end on their own release; a full pool keeps twelve gated voices when a new note arrives" "$OUT/note_duration_load_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/stress_live_test" tests/stress_live_test.c -lm
    run "STRESS LIVE: an engine and a preset changed under the player every third block, DIST type/tone, chorus, delay and reverb every fifth, MIDI-shaped notes every seventh, the transport toggling, five parts and the twelve-voice pool for four thousand blocks -- the pool never exceeds NVOICE, no sample leaves the 24-bit field, fx_bad never trips, no key is left gated, and the release decays" "$OUT/stress_live_test"
    # (v1.5.23, FASE 2) the situations the earlier poly tests do not reach: a twelve-note chord through a sound load
    # that changes engine (xp_note held four), twelve keys on a MONO / LEGATO part with PRIO LOW (mono_stack held
    # eight), a 24-note burst, twelve accumulated releases against a new chord, six parts competing, a preset change
    # under the chord with the FX on, and three saturation/recovery cycles.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_phase2_test" tests/poly_phase2_test.c -lm
    run "POLY FASE 2: a twelve-note chord re-struck whole on the new engine after a load, twelve keys in a LEGATO stack with PRIO LOW still playing the low one, a 24-note burst with every steal counted and no stuck note, twelve accumulated tails paying for a new chord, five parts competing without starving, a preset change under the chord with the FX on, and three saturation/recovery cycles leaving the pool whole" "$OUT/poly_phase2_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/env_test" tests/env_test.c -lm
    run "ENV: OFF / LOOP / ONE differ (ONE frees a held voice, LOOP still cycles), a short note does not jump, two parts and two voices keep their own envelopes, and the steal fade only goes down" "$OUT/env_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/lfo_test" tests/lfo_test.c -lm
    run "LFO CURVE: the bent phase never runs backwards, every wave keeps its range, 0 is the identity, +60 arrives earlier and -60 later, a smooth wave under it has no step of its own" "$OUT/lfo_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/tilt_test" tests/tilt_test.c -lm
    run "TILT: the per-voice tilt moves the top and leaves the body (bright doubles the top, dark takes it away), a peak is bounded by its gain, a lent slot starts with no pole and one voice's cost stays small" "$OUT/tilt_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_budget_test" tests/poly_budget_test.c -lm
    run "POLY BUDGET: 8, 10 and 12 notes held on one part all sound with nothing stolen, the VOICES setting is the cap applied, LOAD ECO caps at 6 (4 a part) and says so, FM6 gives its engine cap, four tracks fill the pool, releases ring as releases, and a preset change under a chord keeps the audio" "$OUT/poly_budget_test"
    # (v1.5.13) the GLO MONITOR rows, built with a bounded appender: the diag page's POLYPHONY row outgrew its 48-byte
    # array while a sequence ran, str_len() walked past it and the next append wrote beyond the array -- the fields
    # reported as overlapping. The builder is driven here with every counter at its worst, under ASan/UBSan.
    $CC -O1 -w -fsanitize=address,undefined -o "$OUT/rowb_test" tests/rowb_test.c -lm
    run "ROWB: every GLO MONITOR row stays inside its buffer with the counters at their worst (ASan/UBSan), a row that does not fit is cut short but stays a string" "$OUT/rowb_test"
    # (FASE 1) the note the key scan keeps while core 1 renders: the pool is never touched mid-job
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/voice_defer_test" tests/voice_defer_test.c -lm
    run "CORE SYNC: a note while the other core renders is postponed (never allocated mid-job), replayed at the block start, note-offs never dropped, a burst over the queue loses only note-ons" "$OUT/voice_defer_test"
    # (FASE 3, issue #105) the screen reader's protocol (announce.c) and the USB-MIDI framing usb.c uses
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/announce_test" tests/announce_test.c
    run "SCREEN READER (issue #105): silent until HELLO, the HELLO answer with the words link, SAY/WHERE/BYE, the 5 s timeout, a line cut at a word, and USB-MIDI CIN 4/5/6/7" "$OUT/announce_test"
    # (FASE 8) the pronunciations: firmware/words.tsv -> the JSON the reader fetches, named after its own content,
    # published with the site, and the exact file announce.c's ANN_WORDS_URL links to (a stale link fails here)
    run "SCREEN READER words: words.tsv, the published JSON and announce.c's ANN_WORDS_URL name the same file, and it fits one HELLO frame" python3 tools/gen_words.py --check
    # (FASE 3) how long a note takes to start: prints, never fails (a comparison tool, not a budget)
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/alloc_bench" tests/alloc_bench.c -lm
    "$OUT/alloc_bench" | sed 's/^/  /'
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/control_map_test" tests/control_map_test.c -lm
    run "RAM / flash map: every object over 1 KiB with its section, and no two rodata objects holding the same bytes (the same flash paid twice)" python3 tools/ram_flash_map.py --dups --check --min 1024
    run "pages: every knob of every page, in every engine and at every state a computed page can be in, edits its own value and no two share one (MASTER > STEREO M/S is the master width, not a track's release)" "$OUT/control_map_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/master_test" tests/master_test.c -lm
    run "FX > MASTER: CLIP, PUNCH, DUCK and DREL each change the rendered mix" "$OUT/master_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fx_meter_test" tests/fx_meter_test.c
    run "FX meters: attack, release, peak hold (30 frames then a pixel a frame) and clamping" "$OUT/fx_meter_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o "$OUT/clamp_sym_test" tests/clamp_sym_test.c -lm
    run "DSP: the SVF's one-compare clamp is exactly clamp(v, -150000, 150000) over all of int32" "$OUT/clamp_sym_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/blep_test" tests/blep_test.c -lm
    run "DSP: the polyBLEP fast path is the reference, bit for bit (both window edges, the increments past Nyquist, 10 M pairs)" "$OUT/blep_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/click_test" tests/click_test.c -lm
    run "metronome and count-in: beats sample for sample (internal and external clock), accent, level, MASTER, not in USB, count-in timing, notes onto step 1" "$OUT/click_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/persistence_test" tests/persistence_test.c -lm
    run "persistence: deferred settings, retry and failed-save rollback" "$OUT/persistence_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/startup_test" tests/startup_test.c -lm
    run "startup: saved arrangement survives initialization and idle saving (by @workeffortwaste, #134)" "$OUT/startup_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/lcd_st7789_test" tests/lcd_st7789_test.c
    run "LCD: the ST7789's 240x320 frame memory written whole before DISPON and the backlight (the four black lines)" \
        "$OUT/lcd_st7789_test"
    # (FASE 2, 2026-12-20) param_format over its whole domain: every descriptor x 65536 values into a guarded
    # 12-byte buffer. It found LEVEL_DB_X10[v] past the table's end and N_NOTE[v % 12] with a negative index.
    $CC -O1 -g -fsanitize=address,undefined -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/param_format_test" tests/param_format_test.c -lm
    ASAN_OPTIONS=detect_leaks=0 run "param_format: every TP and GP descriptor over the int16 range writes at most 9 bytes and reads inside its tables (ASan/UBSan)" "$OUT/param_format_test"
    # (FASE 2, 2026-12-20) params_by_count with every np a record can hold: below 8 the old nc underflowed and
    # read in[nc + i] far outside the caller's array. ASan turns that into a named fault instead of a bus fault.
    $CC -O1 -g -fsanitize=address,undefined -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/params_count_test" tests/params_count_test.c -lm
    ASAN_OPTIONS=detect_leaks=0 run "params_by_count: np 0..7 takes the defaults and reads inside the array, 8/69/P_COUNT map by place (ASan)" "$OUT/params_count_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/backup_test" tests/backup_test.c -lm
    run "full backup: CRC before writes, stale runtime, USB reset / timeout, malformed objects, older projects" "$OUT/backup_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/editor_test" tests/editor_test.c -lm
    run "editor: real C protocol, malformed transfers, queue recovery, MENU settings (writes build/host/menu.json)" \
        env MENU_JSON="$OUT/menu.json" "$OUT/editor_test"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/robust_test" tests/robust_test.c -lm
    run "robustness: engine numbers, retained old projects, preset patterns, malformed requests" \
        "$OUT/robust_test"
    $CC -O2 -w -DMOD_TSRC_COUNT=1 -Ibuild/gen -Ifirmware/src -o "$OUT/mod_test" tests/mod_test.c -lm
    mkdir -p build/mod_demo
    run "modulation matrix: off = bit-identical, the math, MIDI CC1 / CC11 / aftertouch, cost, demos" "$OUT/mod_test" build/mod_demo
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/slicer_test" tests/slicer_test.c -lm
    mkdir -p build/slicer_demo
    run "SLICER: no clicks, timing, sync with the sequencer, STUT, cost, demos" "$OUT/slicer_test" build/slicer_demo
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/swing_test" tests/swing_test.c -lm
    run "SWING: track + global at most 100, sequencer and SLICER step lengths, the SWG display" "$OUT/swing_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/perform_test" tests/perform_test.c -lm
    mkdir -p build/perform_demo build/fx_demo
    run "FX layer effects: on the 1/16, stereo, too-long REPEAT, SLICER, silent keys, idle bit-identical, clicks, cost, demos" "$OUT/perform_test" build/perform_demo
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/reverb_test" tests/reverb_test.c -lm
    run "REVERB TYPE: ROOM bit-identical, SPRING decay / chirp / stability / level, model change, cost, demos" "$OUT/reverb_test" build/fx_demo
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/dly_echo_test" tests/dly_echo_test.c -lm
    run "DELAY echo train: the repeats FX > DLY draws, one TIME apart, falling by FEEDBK, none without echoes" "$OUT/dly_echo_test"
    # (FASE ADICIONAL 3) the feedback loop cannot run away, and a ringing loop does not outlive its preset:
    # FEEDBK 0..127 never reaches unity; 120 decays; 100 still rings; the loop's guard holds; a preset change
    # and MIX 0 clear the line; an ordinary tail survives (issue #106).
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/delay_stability_test" tests/delay_stability_test.c -lm
    run "DELAY feedback: no runaway, no drone, high feedback still rings, the line clears when it must" "$OUT/delay_stability_test"
    # (FASE ADICIONAL 3) the transitions the crash report calls random, run as audio: TRACKS 4 and 5, twelve
    # voices, high feedback, presets/engines/FX changed under the sequencer, the delay toggled 200 times.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/stress_test" tests/stress_test.c -lm
    run "STRESS: 4 and 5 tracks, 12 voices, preset/engine/FX churn, high feedback, delay toggled 200 times" "$OUT/stress_test"
    # (FASE ADICIONAL 4) THE BREADCRUMBS THEMSELVES: the ring, the decoder the red screen and `crash` use, and the
    # preset/engine/FX/page/voice/transport trail under 3 200 blocks of load. It exists because the FX one was
    # recording the audio's heartbeat and a twelve-voice steal pushed the rest out of eight slots.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/crash_trace_test" tests/crash_trace_test.c -lm
    run "CRASH TRACE: the ring, cr_evt_short and the six transitions' trail under load" "$OUT/crash_trace_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fx_probe" tests/fx_probe.c -lm
    run "FX measured: the phaser's and flanger's comb depth and sweep, the buses' routing, M-WIDE mono/wide/level, the low cut, the master EQ's shelves and peak" "$OUT/fx_probe"
    # (FASE 4/6 2026-12-26) PER TRACK, not just the master: a different pitch on every part, found in the mix with a
    # Goertzel bin, with the buses fed and the pool at its budget; a preset change on one part; a long run with stops,
    # starts and a sound load on every part at once
    # (FASE 1/6 P0 2026-12-26) `-DNPART=6` IS NOT OPTIONAL HERE. This test measures "five synth parts and the drum
    # part" and walks `trk[0..5]`; the shipped image has NPART 5 (`track_t trk[NTRK]`), so without the six-part build
    # the loop wrote `trk[5]` -- a whole track_t PAST the array -- on every setup. On the Ubuntu runner gcc's default
    # -D_FORTIFY_SOURCE caught the corruption later, in test D, as `*** buffer overflow detected ***: terminated`,
    # and the job went red naming no cause. The corruption was the test's own; the six-part profile is the one this
    # file was written for (run_tests.sh already builds mc_six_test with it).
    $CC -O1 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/multitrack_out_test" tests/multitrack_out_test.c -lm
    run "MULTITRACK (output): six parts on six engines, every part's own pitch in the mix, the pool at its budget with every part kept, a preset change that cuts no other part, no NaN / ceiling / click, no hanging voice" "$OUT/multitrack_out_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/audio_stress" tests/audio_stress.c -lm
    run "AUDIO STRESS: five parts, every engine, every bus fed, MIDI and preset changes under the notes: no NaN, no clip, no DC, no click" \
        "$OUT/audio_stress" 8
    # (FASE 3/9) THE RED SCREEN'S WORDS AND THE MOVES THAT MAKE IT APPEAR. crash_report checks the decoder
    # (cause priority, vector and reset names, the six words), the four-entry log and the boot stack paint on
    # the host; churn switches engine, preset, voice mode and FX model under held notes with ASan and UBSan
    # strict, which is where the signed overflows of the noise poles and the wavetable's tilt were found.
    # (FASE 1/3 P0 2026-12-27) the trace's bound is `_ecode` on the unit and the XIP window on a host, and a host has
    # no `_ecode` to read it from: the test declares the boundary it wants to test with -DCR_CODE_HI, so the rule
    # (a word at or above the end of .text is data) is still proven here.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -DCR_CODE_HI=0x02080000u -o "$OUT/crash_report" tests/crash_report_test.c -lm
    run "CRASH REPORT: the cause's priority, the vector and reset names, the six words, the log ring, the stack scan" \
        "$OUT/crash_report"
    # (FASE 3/3 2026-12-25) THE PREVIOUS INCIDENT IS NOT IN THIS BUILD, AND THIS NOTE IS WHY. Three target builds
    # measured it: the pair plus a page row costs +40 B of `core + unattributed` (60 410 against a 60 400 cap) with
    # the writes at the copy site, 60 422 through a noinline helper, and the page row alone fits (116 998 / 117 000).
    # The firmware was reverted rather than shipping over a cap; the numbers and the next cut are in docs §15.
    run "CRASH STABILITY: nested fault keeps the first record, packed diagnostics, whole user-stack paint, watchdog record" \
        python3 tests/crash_stability_test.py
    run "CRASH FAMILY PAGE: the red page prints MASCARA or CHIP DETENIDO on the SP row, inside 240 px"         python3 tests/crash_family_page_test.py
    # (FASE 1/3 2026-12-29) one byte for the whole image: the header `static` gives one copy per object, the
    # extern + one definition gives one, and a second definition does not link. Compiled and read with nm.
    run "IRQ CROSS TU: a header `static` is one byte per object; the extern shape is one for the image"         env CC="${CC:-clang}" NM="${NM:-llvm-nm}" python3 tests/irq_cross_tu_test.py
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/irq_restore" tests/irq_restore_test.c -lm
    run "IRQ RESTORE: matched pairs unchanged; a stale handle cannot enable early; the mask cannot stay down" "$OUT/irq_restore"
    run "WATCHDOG MARKS: core 1 beat survives the .bss clear, and the mask carries its own /IRQ witness" \
        python3 tests/watchdog_marks_test.py
    # (FASE 9/10) ONE LINE, LIKE THE FLASH WINDOW ABOVE. This was committed with a literal backslash and `n` between
    # the description and the command, so the suite ran `n python3 ...` and reported the group as
    # `Error: xinvalid version 'python3'`: the test itself never ran, here or in CI.
    run "IRQ DEPTH WITNESS: the counter survives in .noinit, the boot reads it before the .bss clear" python3 tests/irq_depth_boot_test.py
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/hang_family" tests/hang_family_test.c -lm
    run "HANG FAMILY: mask left on vs a stopped chip -- /IRQ, the 100 ms tick line and core 1's beat" "$OUT/hang_family"
    # (FASE 9/10) the same defect as the line above: the literal backslash-n ran `n python3 ...`.
    run "C1 STACK PAINT: core 0 paints it in .text, once, from the 256 B guard; .c1_text carries none" python3 tests/c1_stack_paint_test.py
    # (FASE 2/6 2026-12-26) THE INTERRUPT RULES NO HOST BINARY CAN RUN: TIMER5 above ALNK0 (the key scan nests into the
    # render), fm1_irq_attach writing one nibble, and the one mask counter -- volatile, saturating, updated behind cli
    # and pinned at 255 by the fault handler. Read as text, like crash_stability_test.py reads main.c.
    run "IRQ PRIORITY AND NESTING: TIMER5 above ALNK0, one nibble per source, a volatile saturating mask counter pinned by the fault handler" \
        python3 tests/irq_priority_test.py
    # (FASE 2/3 2026-12-25) the second core's wait is bounded by a clock AND a count: a frozen TIMER4 inside the audio
    # ISR used to leave the loop and the audio stopped together, which is a watchdog reset with nothing on screen.
    run "MULTICORE WAIT: fm1_mc_wait and the boot wait carry a counted bound, not only TIMER4" \
        python3 tests/mc_wait_bound_test.py
    # (FASE 2/3 2026-12-26) a second job handed while the first is in flight reads as done + 2 on core 1, which counts
    # it as a misread and spins for ever: one overlapping hand-off and the unit plays on one core for the rest of the
    # session. The guard in fm1_mc_run refuses it, and the checker rejects a sample with the guard removed.
    run "MULTICORE BUSY: fm1_mc_run refuses a job while the last one is in flight, and one job per block in fx.c" \
        python3 tests/mc_busy_test.py
    # (FASE 1/10 2026-12-26) the unit's own 0x14 replies of that day carry `nested` 0x10 (no FM1_CR_FULL) and a DBG1
    # word: they are not records of this firmware, and the tool used to name a WATCHDOG reset from them anyway.
    run "CRASH TOOL LAYOUT: 0x14 replies without FULL or holding DBG1 are flagged, not read as fields" \
        python3 tests/crash_tool_layout_test.py
    # (FASE 2/10 2026-12-26) every caller of a fl_*_ram() entry point owes the fm1_cr_marks pair: the pointer that
    # raises FM1_CR_INFLASH cannot lower it from RAM. Boot's own ID probe, st_erase and ota_jedec did not, so /XIP was
    # stamped on every later record. The checker rejects a sample with no save and one that saves but never restores.
    run "FLASH MARKS: callers, the three XIP wrappers, the unity order and the loader's private byte" \
        python3 tests/flash_marks_test.py
    # (FASE 2/2 2026-12-26) the calibration waits feed the watchdog, so a stopped TIMER5 froze the unit with no reset.
    run "CALIBRATION WAITS: panel_setup has a counted bound, and the checker rejects three defective samples" \
        python3 tests/blocking_waits_test.py
    # (FASE 2026-12-26) CI could not reach JieLi or gitee, so every job died before compiling: the inputs come
    # from the build-inputs mirror now, and a mirror that serves other bytes is refused before anything is written.
    run "BUILD INPUTS: the mirror is used, only pinned bytes are written, a wrong archive is refused" \
        python3 tests/mirror_fetch_test.py
    # (FASE 1/3 2026-12-26) the descriptor the unit sent: one problem (MS header wTotalLength), and the one-byte fix.
    run "USB DESCRIPTOR READ: the unit's block breaks one rule (the 0x41 byte), the tree's breaks none, and five defects are each rejected"         python3 tests/usb_desc_read_test.py
    # (FASE 2/3 2026-12-26) which build the unit runs: the source's MIDI-only descriptor against the unit's bytes.
    $CC -O1 -w -Ifirmware/src -Ifirmware/hal -o "$OUT/usb_unit_emit" tests/usb_unit_desc_emit.c
    "$OUT/usb_unit_emit" > "$OUT/usb_unit.emit"
    run "USB UNIT DESC: the unit's 101 bytes are this source's MIDI-only build, minus the correction" \
        python3 tests/usb_unit_desc_match_test.py "$OUT/usb_unit.emit"
    # (FASE 2/2 2026-12-26) the audio's stall detector runs in TIMER5 and reads ALNK0, not the audio ISR.
    run "AUDIO SUPERVISOR: outside the audio ISR, gated by ALNK0, with a window and a record path" \
        python3 tests/audio_supervisor_test.py
    # (FASE 1/6 2026-12-25) THE DECISION ITSELF, DRIVEN: the halted stream, the never-rendered one, the slow one,
    # the stop/start cycle and the wrap of the half count. A static check says the shape; this says the answers.
    $CC -O2 -w -Ifirmware/hal -o "$OUT/audio_sup" tests/audio_sup_test.c
    run "AUDIO SUPERVISOR STATES: stopped, never rendered, slow, stop/start, wrap, and the exact window tick" \
        "$OUT/audio_sup"
    # (FASE 6/6 2026-12-26) THE TEST ABOVE HAS TO BE ABLE TO FAIL: four defects are written into a copy of the header
    # (no arm gate, the off window off by one, the off stream never reported, a moved count ignored) and the suite
    # requires the test to reject every one. A green detector nothing can break proves nothing.
    run "AUDIO SUPERVISOR MUTATION: four defects written into the header, all four killed by the state test" \
        python3 tests/audio_sup_mutation_test.py --compiler=$CC
    # (P0 2026-12-26) THE BOOT-LOOP GUARD'S SEQUENCE: one failure buys the defaults, two in a row the writer path, and
    # the count clears at UBOOT so the unit is never latched there. The decision is firmware/src/bootguard.h.
    $CC -O2 -w -Ifirmware/src -o "$OUT/bootguard" tests/bootguard_test.c
    run "BOOT GUARD: SAFE after one failed boot, UBOOT after two, the count cleared at UBOOT, no latch in a loop" \
        "$OUT/bootguard"
    # (FASE 1/3 2026-12-25) the other half of 0x14: tools/fm1_crash.py reads those bytes back into the right fields and
    # refuses a body whose CRC or nonce is not its own. No unit, no MIDI port: the frame is built here.
    run "0x14 host tool: the record decoded by field, bad crc and stale nonce refused" \
        python3 tests/fm1_crash_tool_test.py
    # (FASE 2/6) the WinUSB path opens the interface itself, so the outcomes that do not need a bound driver are
    # checked here: the requests it names, an unopenable path, no unit, and no file written on failure.
    run "WINUSB CLI: three requests, an unopenable path and a missing unit reported, no traceback, no file" \
        python3 tests/fm1_winusb_cli_test.py
    # (FASE CRASH 3/3 2026-12-24) THE REPRODUCIBLE CASE FOR A FLASH CALL THAT DOES NOT RETURN: the shipped
    # fm1_flash.h compiled on x86 with the SFRs in RAM, a chip that never answers and TIMER4 frozen. The old wait
    # never returned from that state; this one returns, restores XIP and the mask, and a reset in the middle of the
    # call (a longjmp) leaves FM1_CR_INFLASH and FM1_CR_IROFF up for the next boot to read.
    $CC -O2 -w -Ifirmware/hal -Itests -o "$OUT/flash_window" tests/flash_window_test.c
    # (2026-12-24) THE CONTINUATION IS A REAL BACKSLASH AND A NEWLINE. This line was committed with the two characters
    # `\` `n` between the description and the binary, so the suite ran `n build/host/flash_window` and reported the
    # group as `Error: xinvalid version 'build/host/flash_window'` -- a red in CI that read like a firmware failure
    # and was this line. Kept on one line so it cannot break again.
    run "FLASH WINDOW: a stuck chip returns with XIP and the mask restored, and a reset inside leaves both marks up" "$OUT/flash_window"
    # (v3.5.19) THE TWO CRASH CLASSES THAT LEAVE NO TRACE, ON THE PATHS THAT READ SAVED STATE: a table read whose
    # index came from a project, a song, a preset or the settings block, and a division whose divisor came from
    # one of them. The tool reports every division by a value in a loader (reviewed by hand) and enforces the
    # guards; removing one of them is red.
    run "SAVED STATE: no table index or divisor from a project, a song, a preset or the settings goes unbounded" \
        python3 tools/saved_state_audit.py --check
    # (v3.5.12) THE CRASH INSTRUMENTATION, RUN AND NOT ONLY READ: the first-fault guard, the graph breadcrumb's
    # round trip (draw_graph writes it, the record carries it, the report reads it) and the page/graph/engine
    # index checks. crash_stability reads the source; this one exercises the portable halves of the same policy.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/crash_record" tests/crash_record_test.c -lm
    run "CRASH RECORD: the first fault survives the second, the graph breadcrumb reaches the record, every index is checked" \
        "$OUT/crash_record"
    # (FASE 7/10 2026-12-28) SIX POWER-ONS, ONE FIRMWARE: what the boot may say about the run before it.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/crash_boot_states" tests/crash_boot_states_test.c -lm
    run "CRASH BOOT STATES: a cold 0xFF RAM names no record, class or page; a torn one names no class; the mask, the witnesses and the two rounds decide as documented" \
        "$OUT/crash_boot_states"
    # (FASE 1/10 2026-12-27) THE proj_slot CACHE POLICY, MEASURED BEFORE THE FIRMWARE PAYS FOR IT: reads per session,
    # per slot change and per chain pass, plus the two rules that cannot break (pinned, dirty never lost).
    $CC -O2 -w -Itests -o "$OUT/proj_cache" tests/proj_cache_sim_test.c
    run "PROJ CACHE SIM: reads per session, pinned slot, dirty slot never lost" "$OUT/proj_cache"
    # (FASE 1/10 2026-12-27) THE STOP CLASS, FROM THE FIRMWARE'S OWN RULE: the four answers, the 64-half threshold,
    # the wraparound of the halves counter, NOT DETERMINED for a record without witnesses and AFTER FAULT.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/hang_capture" tests/hang_capture_test.c -lm
    run "watchdog record: the unit's v3.6.0 capture, the 14-tick clock and the class it names" "$OUT/hang_capture"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/c1_stack" tests/c1_stack_test.c -lm
    run "core 1 stack: the paint, the first changed word and the bytes it means" "$OUT/c1_stack"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/crash_part" tests/crash_part_test.c -lm
    run "crash record: the unit's PART capture of v3.6.0, and the marks a PART record can now carry" "$OUT/crash_part"
    # (FASE 1/3 P0 2026-12-30) THE v3.6.17 CAPTURE: PC 02071310 XIP* / RETS 0201407A / PART. crash_info.h's contract over
    # the photo's own words, and the addresses against the exact ELF's symbol table and committed disassembly.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/crash_v3617" tests/crash_v3617_forensics_test.c -lm
    run "crash record: the v3.6.17 PART capture (PC graph_slicer+0x128, RETS fm1_alnk0_irq+0x18, ID/PV decode)" "$OUT/crash_v3617"
    run "crash record: v3.6.17's PC/RETS against its exact ELF symbols and disassembly" python3 tests/crash_v3617_symbols_test.py
    # (FASE 1/5 P0 2026-12-31) THE v3.6.30 CAPTURE: literal transcript, exact ELF/MAP/DIS, PC/RETS/TR resolution
    # and DBG/EMU/GR/PAGE/ID decode through tools/fm1_tr.py --capture; no firmware change.
    run "forensics v3.6.30: exact capture decoded and symbolized against its ELF; fm1_tr.py reproduces it" \
        python3 tests/forensics_v3630_test.py
    # (FASE 2/3 P0 2026-12-30) THE PART CAPTURE FIX: INISR from ssp, rete/retx in etm[1..2], raw SFC_CON in icfg,
    # second fault at every capture point, and the page's PART/ISR/"--" contract over the sources.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/crash_part_ctx" tests/crash_part_ctx_test.c -lm
    run "crash record: PART keeps its ISR context, rete/retx and the raw SFC word; second fault at every point" "$OUT/crash_part_ctx"
    run "crash page: PART capture, FULL raw copy (28 B), CPU vs IRQ and ISR context (source contract)" python3 tests/crash_part_ctx_source_test.py
    # (FASE 3/3 2026-12-30) THE OLD HANDLER FAILS THESE CHECKS, THE NEW ONE PASSES THEM: the v3.6.17 condition
    # (SFC busy + XIP on) under both store orders, the bounded wait (20 000 reads), XIP off, and the tail's INISR.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/crash_v3617_fix" tests/crash_v3617_fix_test.c -lm
    run "crash fix: old v3.6.17 handler loses PART context/rete-retx/raw SFC; the v3.6.19 handler keeps them [HOST]" "$OUT/crash_v3617_fix"
    # (FASE 3/3 2026-12-30) DIAGNOSTIC MATRIX: fm1_crash.py and fm1_tr.py against the real saved records and the
    # synthetic cases (PC out of range, invalid RETS, PART/FULL, 2ND, in/out ISR, invalid TR, PV high, cold NOINIT).
    run "CRASH DIAG MATRIX: fm1_crash.py and fm1_tr.py read the 13 cases without inventing a class from partial data" \
        python3 tests/crash_diag_matrix_test.py
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/diag_class" tests/diag_class_test.c -lm
    run "DIAG CLASS: AUDIO DEAD, LOOP SPIN, CORE 1 ONLY, CPU GONE, NOT DETERMINED and AFTER FAULT" \
        "$OUT/diag_class"
    # (FASE 1/6 2026-12-26) THE BYTES 0x14 SENDS come from fm1_crash_copy_out() (hal/fm1_crash.h), the same function the
    # firmware links: 96 bytes word by word with the magic checked, 0 and an untouched buffer without it.
    $CC -O2 -w -Ifirmware/hal -Itests -o "$OUT/crash_copy" tests/crash_copy_test.c -lm
    run "CRASH COPY: 0x14's 96 bytes come from the firmware's own copy, and no magic means no record" \
        "$OUT/crash_copy"
    # (FASE 1/6) THE FLAG ITSELF: `#if FELUCCA_OTA_CRASH` in felucca.c read an undefined macro, so the copy was left out
    # of the image while ota.c's handler shipped. The default is now above its use, and six defects are rejected.
    run "OTA CRASH CONFIG: the FELUCCA_OTA_CRASH default is read before the block that needs it (six defects rejected)" \
        python3 tests/ota_crash_config_test.py
    # (FASE 7 2026-12-10) THE REPORT MUST SAY WHICH BUILD DREW IT: a photo of page 2 could not be resolved against
    # any ELF because nothing on it named the firmware. The title now carries FELUCCA_VERSION; this holds it.
    run "CRASH TITLE: the report's first page names the build (FELUCCA_VERSION), not a fixed title" \
        python3 tests/crash_title_test.py
    $CC -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -w -Ibuild/gen -Ifirmware/src \
        -o "$OUT/churn" tests/churn_test.c -lm
    UBSAN_OPTIONS=halt_on_error=1 run "CHURN: engine + preset + voice mode + FX model + MIDI churn under held notes, ASan/UBSan strict, structure and samples checked" \
        "$OUT/churn" 150
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fx_bench" tests/fx_bench.c -lm      # (7.0) built, not run: it measures
    # (ETAPA 4/10) THE AUDIO'S OWN QUALITY DOOR: eight fixed scenes through the real block renderer, compared sample
    # by sample (hash) and against its ceilings (peak, DC, step, clicks), with the release scene required to die.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/audio_quality" tests/audio_quality.c -lm
    run "AUDIO QUALITY: six parts and twelve voices, preset / engine / sends changed under sounding notes, rapid notes, maximum load, a release that dies: the samples match tests/audio_quality.txt and no ceiling moved (host x86-64, fixed point)" \
        python3 tests/audio_quality_check.py --bin "$OUT/audio_quality"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/isr_bench" tests/isr_bench.c          # (FASE 1) the TIMER5 tick: built, not run
    $CC -O2 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests \
        -o "$OUT/frame_bench" tests/frame_bench.c -lm                                     # (FASE 2/9) the idle main loop: built, not run
    $CC -O2 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests \
        -o "$OUT/ui_work" tests/ui_work.c -lm                                             # (FASE 5/8) what a forced repaint asks for, counted: built, not run
    $CC -O2 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests \
        -o "$OUT/morph_depth" tests/morph_depth.c -lm                                   # (FASE 5) reads the depth off the panel
    # (FASE 5) MORPH's depth stack, proved on the panel it is drawn on: the geometry each pass drew (the state
    # graph_morph keeps and morph_y computes) against the pixels that came out of it, column by column.
    run "MORPH DEPTH: four layers at every value, the back waves 3 px away at the median, and the pixels where the geometry says" \
        "$OUT/morph_depth"
    # (v2.0.3) HOW DEEP THE STACK GOES, measured: the plumbing the firmware's compiler cannot report
    # (the JieLi clang rejects -fstack-usage). Host x86-64 frames, not the unit's -- the number is the
    # shape of the C and a gate against a change that deepens it. Each scene runs in a thread whose
    # stack is an allocated, painted buffer, so the boundary read back is exact.
    $CC -O2 -w -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Ibuild/gen -Ifirmware/src -Itests \
        -o "$OUT/stack_watermark" tests/stack_watermark.c -lm -lpthread
    run "stack: the deepest frame chain of the mix, a project capture/pack and the UI stays in budget" \
        "$OUT/stack_watermark"
    $CC -O2 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -o "$OUT/eng_bench" tests/eng_bench.c -lm  # (FASE 7) one engine at polyphony: built, not run
    $CC -O2 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/drum_bench" tests/drum_bench.c -lm  # (FASE 5/10) DRUM per block: built, not run
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/tempo_test" tests/tempo_test.c -lm
    run "tempo: the cached beat, div_samples and div_by_n equal the divisions they replaced" "$OUT/tempo_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/tempo_live_test" tests/tempo_live_test.c -lm
    run "TEMPO live: BPM changes mid-step keep the step, gate and ARP phase (same rescale as external clock)" "$OUT/tempo_live_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/preset_audit_test" tests/preset_audit_test.c -lm
    run "PRESETS: all of them loaded and rendered (structure, silence, level, duplicates, DC)" "$OUT/preset_audit_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/param_sweep_test" tests/param_sweep_test.c -lm
    run "PARAMS: every engine's eight EDIT knobs move the audio (a knob the DSP never reads fails here)" "$OUT/param_sweep_test"
    run "PARAMS: every track parameter (envelope, filter, LFO, sends, CHARACTER) moves the audio" "$OUT/param_sweep_test" all
    "$OUT/preset_audit_test" --fingerprint > "$OUT/preset_fingerprint.jsonl"
    run "PRESETS: no two of them measure as the same sound (ten bands, level and envelope, per engine)" \
        python3 tools/preset_audit.py --gate-sound 0.05 --fingerprint "$OUT/preset_fingerprint.jsonl"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/engine_param_test" tests/engine_param_test.c -lm
    run "ENGINES: every EDIT knob at both ends of its range moves the rendered note" "$OUT/engine_param_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fm6_exp2_test" tests/fm6_exp2_test.c -lm
    run "FM6: the 1025 exp2 points are stored as a second difference and decode to the generator's integers exactly (2054 B of XIP instead of 4100)" \
        "$OUT/fm6_exp2_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/sine_table_test" tests/sine_table_test.c -lm
    run "SINE: the 1025 points are stored as int8 second differences and decode to the generator's integers exactly (1025 B of XIP instead of 2050)" \
        "$OUT/sine_table_test"
    san7="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -w"
    $CC $san7 -Ibuild/gen -Ifirmware/src -o "$OUT/etapa7_audit_test" tests/etapa7_audit_test.c -lm
    ASAN_OPTIONS=detect_leaks=0 run "ETAPA 7: ARP indices, PHASE waves, the SCL/LFO/MOD tables and their bounds" "$OUT/etapa7_audit_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/etapa5_tools_test" tests/etapa5_tools_test.c -lm
    run "ETAPA 5: ARP PEDAL/ALBERTI, SCL HIJAZ/HUNG MINOR and LFO 1/2D, 1/16D are new and exact" "$OUT/etapa5_tools_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/pd_sync_test" tests/pd_sync_test.c -lm
    run "PHASE: wave 8 SYNC is a new sound (9 distinct waves on one note) and DCW is its ratio" "$OUT/pd_sync_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/engine_options_test" tests/engine_options_test.c -lm
    run "ENGINES: PHASE LINE = FOLD and LOFI WAVE = SYNC sound, differ from every other value of their knob, and no preset uses them" \
        "$OUT/engine_options_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/chorus_rate_test" tests/chorus_rate_test.c -lm
    run "CHORUS RATE: 0.05..6.00 Hz on every path, the DSP's own rate at the top, a corrupt stored byte, the merged pages" "$OUT/chorus_rate_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/cloud_hot_test" tests/cloud_hot_test.c -lm
    run "CLOUD driven hot (JIANT): the loop never runs away, its line never clamps, no grain across the write head, SIZE 127 from silence" "$OUT/cloud_hot_test" build/fx_demo
    posix_test tone_cache_test tone_cache_test.c "TONE cache: a hit is a first build's bytes, a knob turn reaches the DSP, TONE 0 is out of the chain"
    posix_test boot_fade_test boot_fade_test.c "BOOT FADE: gain 0 is exact silence, the ramp never goes back, 32768 is the unfaded render"
    posix_test boot_silence_test boot_silence_test.c "BOOT SILENCE (FASE 4): held output is exact zeros with a note sounding, the fade's gain is smooth and reaches unity in BOOT_FADE, no DC"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/boot_settle_test" tests/boot_settle_test.c -lm
    run "BOOT SETTLE (FASE 4): the stage opens on exact zeros for BOOT_SETTLE samples, the ramp then starts small and reaches unity, no DC, and a plain audio_fade_in still ramps at once" "$OUT/boot_settle_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/poly_fase5_test" tests/poly_fase5_test.c -lm
    run "POLY 5/7: 12 at once, 13 requested, long chords, six parts, repeats, held, pedal, legato, fast runs -- and no stuck note after all notes off" "$OUT/poly_fase5_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/steal_strategy_test" tests/steal_strategy_test.c -lm
    run "STEAL: the four policies cut one note each on the same thirteen-note sequence (auto / release / quietest / oldest / hybrid)" "$OUT/steal_strategy_test"

    # (FASE 3 2026-12-23) THE HOLD BEFORE THE RESET, AGAINST A CLOCK THAT DOES NOT COME: the same macro main.c
    # uses, with a frozen clock, a moving one and one too slow for the request. crash_hold() waited on fm1_ticks()
    # alone in the path that runs after a fault, which is a wait with no end when a timer is what failed.
    $CC -O1 $UISTACK -Ibuild/gen -Ifirmware/src -o "$OUT/crash_hold_test" tests/crash_hold_test.c

    # (FASE 3 2026-12-23) THE TWO WAITS ON TIMER4: fm1__wait (the key scan) and fm1_delay_us/ms, through the same
    # macros the HAL uses, with a clock the test owns. A counter that stops used to mean an endless loop, a
    # watchdog reset and no record.
    $CC -O1 $UISTACK -Ifirmware/hal -Ifirmware/src -o "$OUT/hal_wait_test" tests/hal_wait_test.c
    run "HAL WAIT: a counter that reaches the span is not cut, one that does not move is cut instead of spinning forever, a span too slow is cut, a span of zero is met at once, the delay's shape reports its cut, a flag that never arrives is cut" "$OUT/hal_wait_test"
    run "HOLD: a frozen clock cuts the hold instead of spinning forever, a clock that reaches the target is not cut, one too slow is cut by the ceiling, and the ceiling is a real hold" "$OUT/crash_hold_test"
    # (FASE 2 2026-12-05) the worst block of every acceptance scenario, not the average: the report that opened
    # the phase is an underrun with several instruments, and a mean cannot see it. Host class, stated as such.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/load_max_test" tests/load_max_test.c -lm
    run "LOAD MAX: five parts on five engines, every bus fed, preset changes, MIDI, twelve voices and the sequencer's dense material -- the WORST block of each, against the budget" "$OUT/load_max_test"
    # (FASE 4/4 2026-12-25) THE LADDER FROM ONE TRACK TO SIX, IN SAMPLES. For each rung the fold is printed and the
    # field, the DC ceiling (audio_stress's 0.02) and the click limit are enforced; after every note off the last
    # block must be exactly zero (no voice held); a preset change under load must not click. Mute is reported, not
    # asserted: P_MUTE gates the sequencer (seq.c:97) and mix_part never reads it, which is a named pending.
    # (FASE 9/10 2026-12-30) -DNPART=6: this bench walks six tracks (scene(6)); built at the shipped five it
    # read trk[5] out of bounds. Six is measured here, five stays in every other suite of the run.
    $CC -O2 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/mix_sum_test" tests/mix_sum_test.c -lm
    run "MIX SUM (FASE 4/4, -DNPART=6): one to six tracks in the 16-bit field, no DC over 0.02, nothing held after a note off, no click on a preset change under load" "$OUT/mix_sum_test"
    # (FASE 4/10 2026-12-25) THE SOAK: eight minutes of audio in four scenarios -- idle, playing, playing while sounds
    # load and keys arrive, and playing under 1 kHz MIDI. Per block: nothing leaves the 16-bit field, no part sounds
    # more voices than it has slots; per second: the idle output is silence and the playing output is not. The physical
    # soak on the unit is a separate, pending validation and is not stood in for by this one.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/soak_test" tests/soak_test.c -lm
    run "SOAK (FASE 4/10): 480 s and 661 660 blocks across idle, playing, loading and MIDI -- no sample out of the field, no part over its voice slots, silence when idle" "$OUT/soak_test"
    posix_test pops_test pops_test.c "POPS (FASE 4): 19 moves measured sample by sample (preset, engine, FX type, models, poly, steal, bend, glide, mute) with a self-checked detector"
    posix_test dist_models_test dist_models_test.c "DIST: the five models (SOFT TAPE HEARTH FLUX FOLD) sound, stay in 16 bits, FOLD loudness-neutral and DC-free, TYPE out at DRIVE 0"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/comb_rings_test" tests/comb_rings_test.c -lm
    run "COMB RINGS (FASE 3): one, two and three parts on the COMB are the fixed-line build's samples, and more parts than rings stay a signal" "$OUT/comb_rings_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/mc_six_test" tests/mc_six_test.c -lm
    run "SIX PARTS (FASE 3): MC_PM has a bit a part and the sixth fits the job's word" "$OUT/mc_six_test"
    $CC -O2 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/mc_six6_test" tests/mc_six_test.c -lm
    run "SIX PARTS (FASE 3) built -DNPART=6: the mask reaches the sixth part and nothing else claims its bits" "$OUT/mc_six6_test"
    # (FASE 11/12 2026-12-29) SIX PARTS READY: the sixth part under MIDI, dense chords, an engine change, the
    # sequencer and recording. Built -DNPART=6; the shipped image is six (core.h, six_parts_shipped_test.py).
    $CC -O1 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/six_parts_ready_test" tests/six_parts_ready_test.c -lm
    run "SIX PARTS READY: MIDI note-ons into all six channels sound on six engines with the pool at 12 and no click; 18 notes asked keep a gated voice on every part; an engine change on part six cuts nobody; the sequencer reaches all six; recording armed on part six writes only part six; a reverb send on part six reaches the FX bus; a six-part project packs and imports with the sixth track intact" "$OUT/six_parts_ready_test"
    # (FASE 4/4 2027-01-02) SIX TRACK READINESS: layout, six-row HOME OVERVIEW/MIXER and HOME1 selector,
    # MIDI routing, automation/locks on T6, all ten engines across two six-part combinations, dense chords,
    # voice stealing, DRUM-X lanes, six-track save/load and EDIT/SEQ selection/page memory.
    $CC -O1 -w -DNPART=6 -DUI_NO_DRIFT=1 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/six_tracks_phase4_test" tests/six_tracks_phase4_test.c -lm
    run "SIX TRACKS PHASE 4/4: layout/defaults, UI T1..T6 (OVERVIEW, MIXER, HOME selector), MIDI routing, T6 automation/locks, 24-note stealing, DRUM-X + all ten engines, save/load six tracks" "$OUT/six_tracks_phase4_test"
    # (FASE 9/10 2026-12-30) the old project formats and the current store in a six-part build: every FUN1..FUN8
    # converts into six parts, the packed record stays one 3 840 B flash sector, and the matrix survives six.
    $CC -O1 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/project6_test" tests/project_test.c -lm
    run "PROJECT FORMATS in a -DNPART=6 build: FUN1..FUN8 load into six parts, damaged files refused, the matrix round-trips, the store stays 3 840 B" "$OUT/project6_test"
    $CC -O1 -w -DNPART=5 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/six_parts_sz5" tests/six_parts_size.c -lm
    $CC -O1 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/six_parts_sz6" tests/six_parts_size.c -lm
    "$OUT/six_parts_sz5" > "$OUT/six_parts_sz5.txt"      # (FASE 12/12) the test reads the printed tables, not the binaries
    "$OUT/six_parts_sz6" > "$OUT/six_parts_sz6.txt"
    run "SIX PARTS COST (HOST sizeof): a sixth part adds the measured bytes to every part-sized array and at least 4 000 B in all" python3 tests/six_parts_size_test.py "$OUT/six_parts_sz5.txt" "$OUT/six_parts_sz6.txt"
    # (FASE 1/6 2026-12-28) NINE TESTS THAT EXISTED AND NOBODY RAN. `tests/*.c` was searched by this suite and by
    # every workflow: these nine were named by neither, so a regression in the EQ, the filter types, the semitone
    # mapping, the storage cut, the DSP battery or the wavetable's equivalence could not turn a run red. All nine
    # build and pass on the host (checked one by one before wiring them). They are deterministic -- no wall clock, no
    # percentile -- which is why they belong here and not in a bench.
    #   not wired, and why: five_track_test and five_track_live_test measure WALL-CLOCK block deadlines, which on a
    #   busy host fail for load and not for code (the same rule tests/cpu_ns_baseline.txt states: NOT MEASURED, never
    #   a pass); ota_cut_test needs a package argument; part_scale_test and load_bench are measurements, not tests;
    #   usb_midi_open_test needs the Windows profile API.
    for t in eq_dc_test eq_response_test eq_state_test eq_sweep_test filter_types_test semi_test storage_cut_test \
             test_dsp_eq wt_equiv_test; do
        $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/$t" "tests/$t.c" -lm
        run "$t (FASE 1/6: wired to the suite; it ran nowhere before)" "$OUT/$t"
    done
    # (FASE 2/3 2026-12-24) THE JOIN, IN SAMPLES: the same six-part scene rendered with every part on core 0 and with
    # mc_split handing parts to the host's core-1 stand-in must fold to the same hash and peak. Two processes, because
    # the sources keep their state in file statics and a second scene() in one process compares warm against cold.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o "$OUT/mc_join_test" tests/mc_join_test.c -lm
    run "TWO CORES, ONE SOUND (FASE 2/3): one core and two cores render the same samples, and core 1 really took parts" python3 tests/mc_join_test.py "$OUT/mc_join_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/regress" tests/regress.c -lm
    run "regression: golden renders, health, voices, CPU budget" "$OUT/regress" tests/golden.txt tests/cpu_baseline.txt
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/preset_swap" tests/preset_swap_test.c -lm
    run "PRESET SWAP: every preset loads from a dirty state (no inheritance, MOD 5..8 reset), 600 changes with notes held (no NaN, nothing left holding)" "$OUT/preset_swap"
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/descdump" tests/descdump.c -lm
    echo "== parameter and engine tables as JSON (for the editor mock test)"
    "$OUT/descdump" > "$OUT/desc.json" || fail=1
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/drumx_test" tests/drumx_test.c -lm
    # (P1 FASE 2/12) el mailbox en un host: un trabajo que core 1 no devuelve deja la sesion en un core,
    # y la vuelta acotada lo recupera. Antes del arreglo este archivo no compila: ese es el test que falla.
    $CC -O2 -fsanitize=undefined -fno-sanitize-recover=undefined -Wno-unused-function -o "$OUT/mc_revive_test" tests/mc_revive_test.c
    run "MC REVIVE: an 8 ms job timeout leaves core 1 lost for the session; the bounded retry brings it back" "$OUT/mc_revive_test"
    mkdir -p build/drumx_demo
    run "DRUM-X: every lane sounds and ends, MORPH, PITCH, NOIS, hat choke, group mutes, demos" "$OUT/drumx_test" build/drumx_demo
    # (FASE 5/12 2026-12-29) los 25 WAV del motor DRUM, byte a byte contra la lista que vio nacer la puerta: una
    # optimizacion que mueva un byte de audio falla aqui y dice el archivo. Medida de host, no de la unidad.
    run "DRUM WAV: the 25 rendered WAVs of the DRUM engine are byte-identical to tests/data/drumx_wav.sha256" python3 tests/drum_wav_test.py build/drumx_demo
    # (FASE 2/4 2027-01-01) DRUM-X con mas de tres pistas: matriz A-F, ocho lanes, ownership, FX, grabacion,
    # ciclos, extremos y el repro exacto del prestamo de ventana que perdia una lane activa. Build de 5 y 6.
    $CC -O2 -w -DWAV_MT=1 -DNPART=5 -Ibuild/gen -Ifirmware/src -o "$OUT/drumx_multitrack" tests/drumx_multitrack_test.c -lm
    $CC -O2 -w -DNPART=6 -Ibuild/gen -Ifirmware/src -o "$OUT/drumx_multitrack6" tests/drumx_multitrack_test.c -lm
    mkdir -p build/drumx_mt
    run "DRUM-X MULTITRACK: matrix A-E, 8 lanes, ownership, FX, record/play, cycles, extremes (host, 5 parts)" "$OUT/drumx_multitrack" build/drumx_mt
    run "DRUM-X MULTITRACK: experimental six-part build (NPART=6), matrix A-F and long cycles (host)" "$OUT/drumx_multitrack6" build/drumx_mt
    run "DRUM-X MULTITRACK WAV: golden WAVs of the multitrack matrix are byte-identical" python3 tests/drumx_multitrack_wav_test.py build/drumx_mt
    # (FASE 3/4 2027-01-01) BENCHMARK MULTIPISTA: coste por bloque con NPART=3/4/5/6, motores, DRUM-X,
    # FX, asignacion de voces y estructuras. Medida HOST x86-64; falla si el audio deja de ser finito,
    # se pasa del techo de pico o un bloque supera los 725 us del presupuesto del dispositivo.
    for _np in 3 4 5 6; do
        $CC -O2 -ffp-contract=off -w -DNPART=$_np -Ibuild/gen -Ifirmware/src -o "$OUT/multitrack_bench$_np" tests/multitrack_bench.c -lm
        run "MULTITRACK BENCH: audio, timing, engines, DRUM-X, FX, allocation and structs (host, NPART=$_np)" "$OUT/multitrack_bench$_np" 160
    done
    # (FASE 6/12 2026-12-29) los hechos del mapa de memoria: las cuatro imagenes de proyecto, los tamanos congelados,
    # los dos ASSERT de ventana y las longitudes de app.ld contra tools/memmap.py. Sin ELF: lee el snapshot y el fuente.
    run "MEMORY LAYOUT: the four project images, the frozen sizes, the window ASSERTs and app.ld vs memmap" python3 tests/memory_layout_test.py
    # (FASE 4/16 2026-12-31) POOL/LOWBUF: OTA staging inside qg_scratch.b and scope_snap inside main_scratch,
    # limits/alignment/overlap/ownership checks (host, reads the sources and the frozen constants).
    run "POOL/LOWBUF: OTA staging and scope snapshot share the main-loop scratch, limits and ownership" python3 tests/pool_lowbuf_test.py
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/noise_test" tests/noise_test.c -lm
    mkdir -p build/noise_demo
    run "NOISE: colour slopes, key-tracked filter and clock, META period, DC, clipping, retrigger, cost, demos" "$OUT/noise_test" build/noise_demo
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/wavetable_test" tests/wavetable_test.c -lm
    run "WTABLE: the frames and the morph, HARM, SUB, UNI, aliasing at every octave, health, cost" "$OUT/wavetable_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/additive_test" tests/additive_test.c -lm
    run "ADDTV: the profiles and the morph, TILT, spectral DECAY, STRETCH, SUB, band limit, health, cost" "$OUT/additive_test"
    $CC -O1 -w -Ibuild/gen -Ifirmware/src -o "$OUT/engine_arena_test" tests/engine_arena_test.c -lm
    run "ARENA: per-track FM6/DRUM and per-slot WHEEL/ADDITIVE/NOISE state, engine switches under held notes, 6 tracks, stealing, unison" "$OUT/engine_arena_test"
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -o "$OUT/fm6_test" tests/fm6_test.c -lm
    mkdir -p build/fm6_demo
    run "FM6: algorithms, envelopes, retrigger, DC, clipping, macros, patch formats, voices, cost, demos" "$OUT/fm6_test" build/fm6_demo
    $CC -w -Ibuild/gen -Ifirmware/src -o "$OUT/fm6bank_test" tests/fm6bank_test.c -lm
    run "FM6 voice bank: write / read, power cuts, CRC, SLOT B1..B32, stored SLOT values as before; GW-1 KEYS built in, the 1.2 presets" "$OUT/fm6bank_test"
else
    echo "== skip hostsim (run ./build.sh once)"
fi

# (v1.9.0) EQ and DSP, and the host-side security tools. These tests existed but no script ran them, so a
# regression in the master biquad, the six-track load, the chip gates, the raw restore, the signature
# check or the installer preflight could not fail anything. They include hostsim.c, like the rest.
# (FASE 3) filter_types_test: the part filter's NOTCH and SHELF measured through track_filter, with
# LP and HP as the reference and a full-resonance sweep that must stay finite.
for t in eq_dc_test eq_response_test eq_state_test eq_sweep_test filter_types_test five_track_test five_track_live_test; do
    if [ "$t" = filter_types_test ]; then
        $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/$t" "tests/$t.c" -lm
        run "filter types (FASE 3): NOTCH takes the cutoff out, SHELF lifts the bass, both from the SVF's own outputs" \
            "$OUT/$t"
        continue
    fi
    # (v3.7.8) five_track_test and five_track_live_test are the five-part profile (-DNPART=5), with their
    # golden; the six-part live loads are load_test, stress_test and soak_test at the shipped NPART 6.
    _np=""; { [ "$t" = five_track_test ] || [ "$t" = five_track_live_test ]; } && _np="-DNPART=5"
    $CC $_np -w -Ibuild/gen -Ifirmware/src -o "$OUT/$t" "tests/$t.c" -lm
    run "EQ / load ($t): DC gain against the coefficients, 11-bit state, stability, response, six tracks, and the six-track live scene" \
        "$OUT/$t"
done
run "transport gate: the image bytes leave only from #serve, behind requireProof(), install/write/resume" \
    python3 tests/transport_gate_test.py
run "chip identification: 0x12/0x13 gates, no write frame without a verified part" python3 tests/chip_test.py
run "flash evidence: a read bundle verifies only against its own bytes and its read-only frame log" \
    python3 tests/flash_evidence_test.py
run "external read: the first backup of a stock unit, two reads, and the restore hand-off" \
    python3 tests/flash_read_test.py
run "flash image: boot/app tables, CRC16s and the identity decoded from the stock layout" \
    python3 tests/mflasher_test.py
run "raw restore: geometry, identifiers, sector alignment, readback, refusal before any erase" \
    python3 tests/restore_test.py
# (PR #73) the gate's refusal matrix and the backup audit: both import tools/fm1_gate.py and
# tools/fm1_image.py and assert on the real refusal codes, so a regression in either fails here.
run "install gate: read-only chips, unknown JEDEC, model and identity refusals before any write" \
    python3 tests/negative_write_test.py
run "backup audit: region bounds, bootloader never written, dump and restore evidence agree" \
    python3 tests/backup_audit_test.py
if [ "${NO_PACKAGE:-0}" = 1 ]; then
    echo "== skip installer preflight (NO_PACKAGE=1: needs build/felucca.fwsc)"
else
    run "installer preflight: read-only, refuses before the first write frame" python3 tests/preflight_test.py "$PKG"
fi

# ASan + UBSan: the stored-data and protocol paths, and short fuzz runs (fixed seeds: the same inputs every run)
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize=signed-integer-overflow,shift,bounds,object-size,pointer-overflow"
SAN="$SAN -fno-sanitize-recover=undefined -w"
san_ok() {
    printf 'int main(void){return 0;}\n' > "$OUT/san_probe.c" &&
        ${CC%% *} $SAN -o "$OUT/san_probe" "$OUT/san_probe.c" 2>/dev/null && "$OUT/san_probe"
}
if [ "${SANITIZE:-1}" = 0 ]; then
    echo "== skip the sanitizer runs (SANITIZE=0)"
elif [ ! -f build/gen/felucca_tables.h ]; then
    echo "== skip the sanitizer runs (run ./build.sh once)"
elif ! san_ok; then
    echo "== skip the sanitizer runs (the compiler has no ASan / UBSan)"
else
    mkdir -p "$OUT/asan"
    A="$OUT/asan"
    SCC="${CC%% *} $SAN -Ibuild/gen -Ifirmware/src"
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
    if [ "${NO_PACKAGE:-0}" != 1 ]; then
        $SCC -o "$A/ldr_test" tests/ldr_test.c
        run "ASan/UBSan: update loader (other app -> this build)" "$A/ldr_test" "$OUT/old.fwsc" "$PKG"
        $SCC -DOWN_PKG=1 -o "$A/ota_test" tests/ota_test.c
        run "ASan/UBSan: M-UPGRADE entry (own loader)" "$A/ota_test" "$PKG"
    fi
    for t in editor_test project_test pattern_len_test backup_test robust_test fm6bank_test crash_trace_test drum_bars_test; do
        $SCC -o "$A/$t" tests/$t.c -lm
        run "ASan/UBSan: $t" "$A/$t"
    done
    $SCC -o "$A/drumx_multitrack" tests/drumx_multitrack_test.c -lm
    run "ASan/UBSan: DRUM-X multitrack matrix, fuzz seeds, ownership and extremes (host)" "$A/drumx_multitrack" "$A"
    $SCC -o "$A/fuzz_ed" tests/fuzz_ed.c -lm
    run "ASan/UBSan fuzz: editor SysEx and raw USB-MIDI packets (20000, seed 7)" "$A/fuzz_ed" 20000 7
    $SCC -o "$A/fuzz_proj" tests/fuzz_proj.c -lm
    run "ASan/UBSan fuzz: project stores -> import -> restore -> render (5000, seed 13)" "$A/fuzz_proj" 5000 13
    # (FASE 6) the seed that found it: a project whose track window is 0 reached a % 0 in voice_alloc.
    run "ASan/UBSan fuzz: projects, the seed that found the vn=0 divide (20000, seed 7)" "$A/fuzz_proj" 20000 7
    # (v3.5.48) THE RESTORED INDICES AS INVARIANTS, not only as an ASan hit: an index over its table that lands
    # inside another object reads fine and never trips the sanitizer. Engine numbers through every helper, and the
    # engine, the selected track and every parameter of garbage and mutated records, with and without a valid hash.
    $SCC -o "$A/restore_bounds_test" tests/restore_bounds_test.c -lm
    run "ASan/UBSan: restored indices and engines stay inside their tables (restore_bounds_test)" "$A/restore_bounds_test"
    # (v1.5.16) THE ARITHMETIC ITSELF, STRICT. The SAN above excludes signed-integer-overflow and shift on purpose:
    # this code is full of shifts on Q15 values and the suite would drown. ui_test drives every engine, the FX, the
    # sequencer and every screen, so the ones that really are undefined -- a left shift of a negative, an overflow a
    # product hits at full scale -- are named here instead of shipping. v1.5.16 fixed 14 of them, all silent on the
    # host and all reachable from the unit's own controls.
    UBSCC="${CC%% *} -O1 -g -fsanitize=undefined,bounds -fno-sanitize-recover=all -w -Ibuild/gen -Ifirmware/src"
    $UBSCC -o "$A/ub_ui" tests/ui_test.c -lm
    UBSAN_OPTIONS=halt_on_error=1 run "UBSan strict: ui_test, every engine and screen (no signed overflow, no shift of a negative, no OOB)" "$A/ub_ui"
    # (FASE 2/6 2026-12-26) THE CHURN RUN IN THE SAME CONFIGURATION. tests/stress_live_test.c moves every engine,
    # the voice pool, the FX and the sequencer under sustained notes, and it is the run that found the overflow
    # family of this phase (voice.c tilt, eng_analog's SVF state, the wavetable's pole, DIST's poles, fm6's
    # pitch envelope, the sends and the fades). "live: all passed" is the same line the suite already reads;
    # with the strict flags a single undefined operation stops it.
    $UBSCC -o "$A/ub_live" tests/stress_live_test.c -lm
    UBSAN_OPTIONS=halt_on_error=1 run "UBSan strict: stress_live, every engine under sustained notes (the churn run)" "$A/ub_live"
    # (FASE 4/5 P0) THE SAME INTEGRAL MATRIX UNDER ASan/UBSan: every note, UI redraw, DRUM-X hit, preset
    # and engine change and project save/load of the host stress run, with the sanitizers watching memory
    # and undefined arithmetic.
    FV=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c)
    $SCC -DUI_NO_DRIFT=1 "-DFELUCCA_VERSION=\"$FV\"" -Itests -o "$A/p0_stability_matrix_san" tests/p0_stability_matrix_test.c -lm
    run "ASan/UBSan: P0 stability matrix, 12 000 blocks of combined load and DRUM-X isolation" "$A/p0_stability_matrix_san"
fi

# (v1.5.12) the RAM windows, when there is a target build to read: the map is what the linker wrote, and a
# feature that eats the headroom has to say so in tests/mem_budget.json instead of failing on the unit
if [ -f build/felucca.map ]; then
    run "memory: every RAM window keeps its floor (AC791N link map)" python3 tools/mem_budget.py
fi
# (3.3.39) THE DRUM BARS AGAINST THE IMAGE THAT SHIPPED THE POINTER TABLE. tests/drum_bars_test.c checks the
# packed header against the strings; this reads DRUM_BAR out of an AC791N ELF built before the change and
# compares all 128 bars, so the claim is about the firmware and not about a copy of it. Only an ELF that still
# has the table can answer (any build before df4d735e), so it runs where such an ELF was kept and says so when
# there is none: a missing artefact is a skipped check, never a pass.
if [ -f build/curx/felucca.elf ]; then
    run "drum bars: the packed table plays what the pre-packing ELF shipped (2 048 steps)" \
        python3 tools/drum_bars_elf.py --elf build/curx/felucca.elf
else
    echo "drum bars: skipped, no pre-packing ELF at build/curx/felucca.elf (an AC791N build before df4d735e)"
fi
# (FASE 8 2026-12-10) THE DETECTOR ITSELF: a plain `goto` back to a shared tail is a join, not a loop. `-tail-dup-size=0`
# makes the compiler emit exactly that shape, and the old detector charged the whole function x4 for it. The shapes are
# synthetic, so this runs before the real one and says which of the four failed.
run "TARGET COST: a shared tail is not a loop, a real loop costs, growth still shows (synthetic listings)" \
    python3 tests/target_budget_test.py
run "regression: target cost of the render loops (pi32v2 disassembly)" python3 tests/target_budget.py \
    build/felucca.dis tests/target_budget.txt
# (v2.42.11) THE LABEL WAS THE WRONG TEST'S. This gate has been printing the ST7789's name while running the resource
# map -- so the slot's XIP floor failed twice (v2.42.10, "XIP free 1402 < floor 2048") under a title about the panel,
# and the panel test itself was never a gate. Each one says what it runs now.
run "the resource map passes its ceilings (96 KiB RAM, 8 KiB pool spare, XIP and window floors)" \
    python3 tests/resources_test.py
    python3 tests/asset_budget.py                  # (FASE 2/8) fonts, icons, graphics and preset data in bytes
run "the ST7789's init table: the published sequence, no gamma, no brightness, no VCOM (the 1.4 black-screen class)" \
    python3 tests/panel_table_test.py firmware/src/lcd.c
# (3.3.40) ONE TRUTH FOR THE FLASH MAP. resource_map.py read STOCK_APP_SIZE out of web/fm1pkg.js -- the
# VENDOR's V1.5 app.bin size, 583 612 B -- and printed it as "an app slot of 583 612 B" while the packer writes
# 584 306 B. This gate fails the moment any file states a different limit or a different floor.
run "one truth: app.ld, the packer, budget.py, resource_map and the site state the same limits" \
    python3 tests/memmap_test.py
run "target memory map: 1 MiB flash, RAM / pool / stacks / noinit do not overlap" python3 tests/memory_map_test.py
run "target memory map: the ELF's RAM windows report their used and free bytes (tools/mem_map.py)" python3 tools/mem_map.py --top 3
run "engine size: which symbol belongs to which engine, XIP vs RAM, the map cross-check" python3 tests/engine_size_test.py
run "engine size of this build: XIP and .data+.bss per engine (skips without build/felucca.syms)" \
    python3 tools/engine_size.py --strict --map --no-image
# (ETAPA 5/10) THE BUDGET: every window with its expansion reserve, the cost of a voice and of each group of
# modules, and the host CPU baseline -- one table, from one build. --gate fails when a reserve is gone.
run "BUDGET: XIP, RAMTEXT/reach, .data+.bss, LOWBUF, POOL and NOINIT each keep their expansion reserve" \
    python3 tools/budget.py --gate
    # (FASE 4 2026-12-11) EL GATE DE MARGEN SE PRUEBA CONTRA DOS IMAGENES REALES. Las dos viven comprimidas en
    # tests/data/ (v3.3.45 y v3.4.0) y el test corre resource_map y budget sobre ellas: el par real demuestra que
    # 3.4.0 gasta 140 B de margen de XIP y que el gate lo ve, que con --allow-growth pasa, y que una ventana bajo
    # su piso, bajo su reserva, o un modulo sobre su cap fallan. Sin readelf en el host, se reporta bloqueado.
    run "memory: the margin gate sees a real spend, a floor, a reserve and a module cap (two real AC791N images)" \
        python3 tests/margin_gate_test.py
    # (FASE 2 2026-12-11) EL PADDING ANÓNIMO DEL .bss SE MIDE Y SE COMPARA. Los huecos entre símbolos no son de
    # nadie: ningún inventario los suma. El test corre el gate con dos imágenes AC791N reales y exige los números
    # medidos (3.3.45: 262 B, 3.4.0: 258 B): que difieran demuestra que mide la imagen y no una constante.
    run "memory: the anonymous padding in .bss/.pool is measured on two real images" \
        python3 tests/ram_holes_test.py
    # (FASE 5 2026-12-11) UN MOTOR NUEVO PIDE UN PARAMETRO, Y NO HAY. P_COUNT vive en el campo de 7 bits de un
    # registro de movimiento; el arbol lo impone al compilar y al cargar un proyecto. Este test verifica esa
    # imposicion y fija las dos listas que la UI y la matriz nombran (17 fuentes, 35 destinos) y la del TIPO de
    # filtro (8 valores), que es la unica via por la que un filtro nuevo entra sin gastar un id.
    run "synthesis: the 7-bit parameter budget and its two lists are enforced" \
        python3 tests/param_budget_test.py
    # (FASE 3/6 2026-12-11) EL ANCHO DEL MASTER LEE SUS TERMINOS UNA VEZ POR BLOQUE. master_out leia
    # song.g[G_MWIDTH], lo clampeaba, lo multiplicaba por 512 y buscaba la compensacion en MW_COMP en CADA
    # muestra; mw_prep() lo hace una vez. El test renderiza seis partes con el ancho barrido por todo su rango
    # y exige el hash exacto del arbol anterior: si una muestra se movio, falla con los dos numeros.
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/mwide_hoist_test" tests/mwide_hoist_test.c -lm
    run "MASTER WIDTH: the terms are read once a block, and the samples are bit-identical to the per-sample tree" \
        "$OUT/mwide_hoist_test"
    # (ETAPA 2 2026-12-11) XIP IS SPENT ONCE PER TABLE. The linker merges identical strings, not two `static const`
    # bodies, so a table a second module compiles for itself costs flash twice and no gate notices. Measured on
    # v3.3.45: 0 B duplicated at 64 B, 192 B at 32 B (incidental instruction sequences, not data). The gate holds
    # the 64 B case at zero from here on, so the next copied table is reported instead of paid for twice.
    run "XIP: no constant table of 64 B or more is carried twice in the image" python3 tools/dupdata.py --gate
# (ETAPA 6/10) THE FORMULA PROTOTYPE, kept out of the production image on purpose: its gates still run, because a
# prototype that clips, drifts between runs or reports a size it does not have would be a bad basis for a decision.
run "FORMULA prototype: five integer-formula algorithms, bounded, deterministic, and 264 B of pi32v2 render" \
    python3 tests/formula_proto_test.py
# (FASE 3.5) THE XIP DOOR: the image against the snapshot in the tree, section by section, and .text byte by byte.
# A change that grows .text, .data, .bss, the pool, the low buffer or the noinit stops here; one that wins XIP
# passes and updates tests/xip_snapshot.json (tools/xip_audit.py --save) in its own commit.
run "XIP audit: no section grew against tests/xip_snapshot.json (tools/xip_audit.py)" \
    python3 tests/xip_gate.py

# (FASE 4/10 2026-12-27) THE WALK'S OWN BLIND SPOT, TESTED. A `call rN` has no static target; before this check the
# edge vanished and a chain through the graph dispatcher read as complete. The tool now counts it, marks the chain `~`
# and says LOWER BOUND, and `target build` prints the same on the real image.
run "stack scan: a call through a register is counted and warned, never a silent 0 B" \
    python3 tests/stack_scan_test.py

# (JIANT 0.6.83) the audio path's CPU where proc_pid_rusage is missing (Linux): callgrind's exact counts, section by
# section (each engine's heaviest preset, every REVERB TYPE, a full mix, the sequencer at its heaviest), against
# tests/cpu_baseline_vg.txt (x86-64 gcc; another compiler: BUDGET_UPDATE=1 once, then it watches from there)
if command -v valgrind >/dev/null 2>&1 && [ "$(uname -s)" = Linux ] && [ "$(uname -m)" = x86_64 ]; then
    $CC -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/cpu_vg" tests/cpu_vg.c -lm
    run "CPU under valgrind: engines, reverbs, full mix, the sequencer's heaviest (exact counts, +8 %)" \
        python3 tests/cpu_vg.py "$OUT/cpu_vg" tests/cpu_baseline_vg.txt
else
    echo "== skip CPU under valgrind (no valgrind, or not Linux x86-64)"
fi

run "preset library: factory sounds, per-engine counts, DRUM's indices, names" python3 tests/preset_library_test.py
run "installer CLI (fm1_install.py) against a simulated FM-1" python3 tests/install_test.py
# the two official M-VAVE releases (V15 V16) as both installers pin them: one digest, one layout,
# one loader window, so a page and a terminal never disagree about which file is official
run "stock profile: V15/V16 pins agree in both installers" python3 tests/stock_profile_test.py
run "backup tool (fm1_archive.py): two independent passes, manifest, classification, verified restore" \
    python3 tests/backup_tool_test.py
run "README navigation contract (WEB SITE first and double width, names, links, palette)" \
    python3 tests/readme_nav_test.py

if command -v node >/dev/null 2>&1; then
    # (v1.5.21) AND THE WEB STUDIO'S DEVICE IS THE FIRMWARE'S. v1.5.19 added three presets and left web/editor.html's
    # mock lists behind: the simulator answered with 22 WTABLE sounds where the device has 23, and only the full web
    # test (the mirror of build/host/desc.json) noticed, after the release. This step fails the build instead.
    run "Web Studio: the mock device's preset lists and PATTERNS are the firmware's (no drift)" \
        python3 tools/sync_editor_mock.py --check
    run "web pages: editor protocol, package builder, update protocol" node web/test_web.mjs
    run "web backup: capture, validation before writes, restore order" node web/test_backup.mjs
    # (1.9) Verify Only is a read: the real Updater against a simulated FM-1, every frame it receives
    # counted -- handshake and one INFO read, never UPGRADE, a PUT or a resume
    run "web verify-only: identity reads only, zero write frames" node web/test_verify_only.mjs
    # V15 and V16 are the stock releases this project has read: both are origins for a first
    # install, and neither may answer as the installed identity afterwards.
    run "web donor: V15/V16 are origins, an unread stock number is not" node web/test_donor.mjs
    # the pinned official files: digests, the measured V16 layout, and the loader-window rule that
    # makes a vendor V16 file a restore target rather than something a QG package is patched from
    run "web stock releases: V15/V16 pins, the V16 layout and the loader window" node web/test_stock_releases.mjs
    run "web V16 path: the unit's own version, the echo/partial chip diagnosis, and the copy a V16 needs" node web/test_v16_path.mjs
    # (first install) the chip fact a stock unit cannot give over MIDI: the record M-Flasher wrote,
    # its dump hashed in the page, and the donor install path that accepts them -- with the wire
    # assertions that nothing is sent without them.
    # (first install) a unit sitting in its update mode answers the handshake and not 0x12, so the
    # chip gate on the loader link comes from the same attempt or from the record -- and a unit's own
    # update mode is never fed a Felucca image.
    run "web update mode: loader links, foreign loaders, and the resume path" node web/test_update_mode.mjs
    # (state machine) the seventeen named states: each one tied to an observation this page can make,
    # or declared unreachable with its reason -- WebMIDI cannot see the ROM mode, and the loader has no
    # separate erase or verify phase.
    run "web state: the named states, the four blind spots, and who may unplug" node web/test_state.mjs
    # authenticity: the Ed25519 manifest the page checks before it enables INSTALL, against the key
    # pinned in tools/fm1_keys.json -- and every way a tampered one must be refused
    run "web signing: Ed25519 against the pinned key, and what it refuses" node web/test_sign.mjs
    # what M-Flasher itself will check before its first erase, on the package this repository releases
    if [ -f release/felucca-2.0.0.fwsc ]; then run "web acceptance: M-Flasher's own checks and the sector plan" node web/test_accept.mjs; fi
    # (PR #73) the production pipeline against the real release package the build record names:
    # requireChip, requireProof and Updater.install refuse every partial authorisation, on the wire.
    run "web installer pipeline: the real package, and a refusal for every partial authorisation" \
        node tests/installer_pipeline_production_test.mjs
    [ -n "${PKG:-}" ] || PKG="$(ls build/felucca*.fwsc 2>/dev/null | head -1)"
    run "web package parser: malformed .fwsc refused, never loops, the built one parses" \
        node web/test_pkg_bounds.mjs $PKG
else
    echo "== skip web tests (no node)"
fi

# (v2.0.2) THE EMULATOR GROUP IS NO LONGER SILENTLY SKIPPED HERE. emcc is not on PATH in this project's own
# setup -- it lives in $HOME/emsdk and is reached by sourcing emsdk_env.sh -- so the suite used to print
# "skip the browser emulator" on a machine that has Emscripten installed, and the parity check ("= native",
# 88 200 frames bit for bit) never ran as part of the suite. A skipped group is a gap in the evidence, not a
# green result: if emcc is not on PATH but an SDK is where this repository puts it, source it and run the group.
# shellcheck source=../tools/emu_env.sh
. tools/emu_env.sh
emu_find_emcc || true

if ! command -v emcc >/dev/null 2>&1; then
    skip "browser emulator (no emcc: Emscripten builds web/emu; looked on PATH, \$EMSDK, ~/emsdk, /opt/emsdk)"
    [ "${STRICT_EMU:-0}" = 1 ] && { echo "FAIL: STRICT_EMU=1 and the emulator group did not run"; fail=1; }
elif ! command -v node >/dev/null 2>&1 || [ ! -f build/gen/felucca_tables.h ]; then
    skip "browser emulator (needs node and build/gen)"
    [ "${STRICT_EMU:-0}" = 1 ] && { echo "FAIL: STRICT_EMU=1 and the emulator group did not run"; fail=1; }
else
    run "browser emulator: the firmware to WebAssembly (web/emu/build.sh -> build/emu)" sh web/emu/build.sh
    cc -O2 -ffp-contract=off -w -Ibuild/gen -Ifirmware/src -o "$OUT/emu_native" web/emu/native_check.c -lm
    run "browser emulator: the same song from the native build" "$OUT/emu_native" "$OUT/emu_native.f32"
    run "browser emulator: boot, keys, MIDI, screen, LEDs, PLAY, a save kept across instances, = native, cost" \
        node web/emu/emu_test.mjs build/emu/felucca.wasm "$OUT/emu_native.f32"
fi

# (v1.9.0) last, so the emulator's manifest has just been refreshed: the artefacts, the version, the
# commit, the configuration and the WASM have to describe one another, and the verifier is tested too.
if [ "${NO_PACKAGE:-0}" = 1 ]; then
    echo "== skip the build manifest (NO_PACKAGE=1: no artefacts)"
else
    run "build manifest: artefacts, version, commit, config and the emulator agree (and a wrong one fails)" \
        python3 tests/manifest_test.py
fi

run "release policy: nothing on the version line is committed and unshipped (a warning, not a failure)" \
    python3 tests/release_due.py

if [ "$n_skip" -gt 0 ]; then
    echo ""
    echo "$n_skip group(s) NOT RUN (a skip is not a pass):$skips"
    echo ""
fi
[ $fail -eq 0 ] && echo "ALL HOST TESTS PASSED" || { echo "HOST TESTS FAILED"; exit 1; }
