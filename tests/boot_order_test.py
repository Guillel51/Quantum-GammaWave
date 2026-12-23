#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The power-on order of the audio path, checked on the source that implements it.

The pop is an ordering defect and cannot be heard here, but the order that prevents it can be read:

  * `main.c` must hold the output (`audio_boot_hold`) BEFORE `audio_init()`: the codec bring-up starts ALNK0,
    renders 25 ms and only then unmutes the output stage, so a gate armed during it spends the fade behind a
    mute and the unmute meets a DAC already most of the way up.
  * `audio_fade_in()` must come after the second core's start (which runs with interrupts off), i.e. after
    the last stage that can drop halves on silence.
  * `hal/fm1_audio.h` must start the engine (`CON0 |= 0x800`) before it unmutes (`pc_out(6, 1)`), and must
    wait on the zeroed buffer in between.

Class: static check of this tree. What it cannot do is prove the codec settles: that is a measurement on the
unit (docs/VALIDATION_MATRIX.md).
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT / "firmware/src/main.c").read_text()
hal = (ROOT / "firmware/hal/fm1_audio.h").read_text()
audio = (ROOT / "firmware/src/audio.c").read_text()
bad = []


def at(text, needle, what):
    i = text.find(needle)
    if i < 0:
        bad.append(f"missing: {what} ({needle})")
    return i


hold = at(main, "audio_boot_hold();", "the boot's hold in main.c")
init = at(main, "audio_init();", "audio_init() in main.c")
# (FASE 4 2026-12-11) the boot arms with audio_fade_in_settled(): the stage opens on exact zeros and the ramp
# starts BOOT_SETTLE samples later. The older plain call is still the one every other caller uses, and main.c must
# not use it (that would spend the ramp on the stage's own transient).
arm = main.find("audio_fade_in_settled();")
if arm < 0:
    bad.append("missing: main.c arms the boot with audio_fade_in_settled()")
if "audio_fade_in();" in main:
    bad.append("main.c still calls audio_fade_in(): the boot would ramp before the stage has settled")
if -1 not in (hold, init) and hold > init:
    bad.append("main.c arms the engine before holding the output: the fade is spent behind the mute")
if -1 not in (init, arm) and arm < init:
    bad.append("main.c arms the fade before the engine exists")

mc = main.find("fm1_mc_start();")
if mc >= 0 and arm >= 0 and arm < mc:
    bad.append("main.c opens the output before the second core starts: its interrupts-off halves are not on silence")

eng = at(hal, "CON0 |= 0x800u;", "the engine start in fm1_audio_init")
unmute = at(hal, "fm1__pc_out(6, 1);", "the output unmute in fm1_audio_init")
wait = at(hal, "fm1_delay_ms(25);", "the settle wait")
if -1 not in (eng, unmute) and unmute < eng:
    bad.append("fm1_audio_init unmutes before the engine runs: the pop the 1.0.2 note fixed is back")
if -1 not in (wait, unmute) and wait > unmute:
    bad.append("fm1_audio_init unmutes before the settle wait")

# (FASE 4) The three guarantees the pop work rests on, none of them covered by an order alone. The codec's
# DAC gets a settle window between the engine start and the unmute, and the wait has a floor: shortening it to
# a handful of milliseconds is exactly the change that brings the step back, and it still passes an order test.
SETTLE_MS = 20
m = re.search(r"fm1_delay_ms\((\d+)\);\s*/\*[^*]*DAC[^*]*\*/\s*fm1__pc_out\(6, 1\);", hal)
if wait >= 0 and not m:
    bad.append("fm1_audio_init: no readable `fm1_delay_ms(N); /* ... */ fm1__pc_out(6, 1);` pair before the unmute")
elif m and int(m.group(1)) < SETTLE_MS:
    bad.append(f"fm1_audio_init settles {m.group(1)} ms, under the {SETTLE_MS} ms the codec's DAC needs: "
               "the pop comes back and an order check would not see it")

# audio_init must not re-arm the fade: it ran 25 ms of blocks and spent the ramp behind the still-muted amp.
init_body = audio[audio.find("void audio_init("):]
init_body = init_body[:init_body.find("\n}")]
# Setting boot_gain to 0 is fine (the ramp's position, not its permission); arming it is what spent the ramp.
if re.search(r"boot_armed\s*=\s*1", init_body):
    bad.append("audio_init re-arms the fade: 25 ms of its own blocks spend the ramp behind the muted amp")

# The very first thing the bring-up does is mute the output stage; anything earlier would click.
first_mute = hal.find("fm1__pc_out(6, 0);")
first_on = hal.find("fm1__pc_out(0, 1);")
if first_mute < 0:
    bad.append("fm1_audio_init never mutes the output stage first")
elif first_on >= 0 and first_mute > first_on:
    bad.append("fm1_audio_init turns the codec on before muting the output stage")

# -----------------------------------------------------------------------------------------------------------
# (v3.5.44, FASE 2) THE BOOT AND THE WATCHDOG. fm1_cstart arms a reset-mode watchdog first, and the only feed before
# the main loop was the one at the top of that loop: the splash, which runs span / 4 + 400 frames of 4 ms and one
# flash stage per frame, was outside it. The arithmetic is the check: the full splash is 4 500 ms and the loop's bound
# is 6 100 ms, so with an 8 s window the whole boot -- picture, three flash stages, LCD and audio bring-up -- had under
# 1.9 s of slack. A feed per frame turns that into a bound of one frame plus one stage, and the rule below keeps it.
sys_file = (ROOT / "firmware/hal/fm1_sys.h").read_text()
if "fm1_wdt_arm(0x0D)" not in main:
    bad.append("main.c no longer arms the watchdog with 0x0D (~8 s): the boot's window changed and this test is stale")
else:
    WDT_MS = 8000
    splash = main.find("for (n = 0; n < span / 4u + 400u; n++) {")
    if splash < 0:
        bad.append("main.c: the splash loop is gone, so there is nothing to bound")
    else:
        feed = main.find("fm1_wdt_feed();", splash)
        if feed < 0 or feed > main.find("if (stage == 0u)", splash):
            bad.append("the boot's splash loop runs to the main loop without feeding the 8 s watchdog")
    # the numbers the loop is built from, so the claim above is arithmetic and not a memory
    write_ms = 2500
    hold_ms = 2000
    ui = (ROOT / "firmware/src/ui_draw.c").read_text()
    m = re.search(r"#define SPL_WRITE (\d+)u", ui)
    h = re.search(r"#define SPL_HOLD (\d+)u", ui)
    if not m or not h:
        bad.append("ui_draw.c: SPL_WRITE / SPL_HOLD are gone, so the splash's span cannot be checked")
    else:
        write_ms, hold_ms = int(m.group(1)), int(h.group(1))
    span_ms = write_ms + hold_ms
    loop_ms = (span_ms // 4 + 400) * 4
    print(f"boot order: watchdog 8 000 ms; splash span {span_ms} ms; loop bound {loop_ms} ms")
    if span_ms >= WDT_MS:
        bad.append(f"the splash alone ({span_ms} ms) is longer than the watchdog's window ({WDT_MS} ms)")
    if loop_ms >= WDT_MS:
        bad.append(f"one splash loop ({loop_ms} ms) outlives the watchdog ({WDT_MS} ms) even with a feed per frame")

# -----------------------------------------------------------------------------------------------------------
# (v3.5.46, FASE 2) THE KEEPALIVE GOES INSIDE THE FLASH STAGES TOO. A feed per splash frame bounds the boot to one frame
# plus one stage -- but the stage itself is a single call that reads or writes a whole object: `autosave_boot` and
# `reel_boot` run their read wholly inside it, and a save erases (up to 500 ms) and programs page by page (up to 10 ms
# each), so a worn part at its limit covers 8 KB inside one frame. The rule the source has to keep: the load feeds before
# it reads, and the save feeds before its erase and once per page.
storage = (ROOT / "firmware/src/storage.c").read_text()
load = storage.find("static int st_load(")
if load < 0:
    bad.append("storage.c: st_load is gone, so the boot's read path cannot be checked")
else:
    body = storage[load:storage.find("\n}", load)]
    if "fm1_wdt_feed();" not in body:
        bad.append("st_load runs the whole object read inside a call that never kicks the 8 s watchdog")
    # (v3.5.46) the copy stays a loop on purpose: pi32v2 has no <string.h> and the tree's libc declares no memcpy, so
    # the call compiles on the host and not on the part. The check records the decision instead of the wish.
    if "((uint8_t *)dst)[i] = st_buf[i];" not in body:
        bad.append("st_load no longer copies with the portable loop: memcpy needs a header the part does not have")
save = storage.find("static int st_save_to(")
if save < 0:
    bad.append("storage.c: st_save_to is gone, so the boot's write path cannot be checked")
else:
    body = storage[save:storage.find("\n}", save) + 2000]
    erase = body.find("st_erase(base)")
    page = body.find("for (off = 0; off < len; off += 256u)")
    if erase < 0 or page < 0:
        bad.append("st_save_to no longer erases then programs page by page: this check is stale")
    else:
        if body.find("fm1_wdt_feed();") < 0 or body.find("fm1_wdt_feed();") > erase:
            bad.append("st_save_to never feeds before its 500 ms erase")
        if body.find("fm1_wdt_feed();", page) < 0:
            bad.append("st_save_to programs a whole object without a feed per page")

for label, i in (("hold", hold), ("init", init), ("arm", arm), ("engine", eng), ("settle", wait), ("unmute", unmute)):
    print(f"boot order: {label:8s} {'missing' if i < 0 else 'ok'}")
print(f"boot order: {'FAILED' if bad else 'ok'}" + ("" if not bad else ": " + "; ".join(bad)))
sys.exit(1 if bad else 0)
