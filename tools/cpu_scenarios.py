#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 9/13 2026-12-29) THE COST OF A SCENARIO, SPLIT INTO ITS THREE PARTS.

`tests/target_budget.py` counts one function. `tools/cpu_profile.py` multiplies one count by one rate. Neither answers
the question this phase asks: what does a *scenario* cost, and how much of it is fixed per tick, fixed per block, or
per sounding voice.

This tool adds the rows the model knows about, with the same count as the budget (the pi32v2 listing,
`build/felucca.dis`, loop detection, x4 per nesting level, a divide x9), and the rate each one is fixed at:

  tick    TIMER5, 10 kHz: the key scan, the millisecond counter, the audio supervisor, the sequencer's hand-off
  block   one audio block, 44 100 / 32 = 1 378 Hz: events, the split, the buses, the punch-in
  voice   one render per sounding part per block, times the part's voices

What it is NOT: cycles, time, or a device reading. A scenario here is "this code runs this many times a second",
never "the CPU is at this percentage". The unit figures -- worst block, P99, late blocks, underruns -- need the
instrument, and the firmware already stamps block durations with TIMER4 for exactly that.

  python3 tools/cpu_scenarios.py build/felucca.dis [--json out.json]
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
import target_budget as tb  # noqa: E402

TICK = 10000
BLOCK = 44100 // 32

# the classes, by the file that owns the work. A name missing from the listing counts 0 and says so.
TICK_FN = ("fm1_timer5_irq", "t5_key_scan", "t5_ms_account", "fm1_input_tick", "t5_audio_sup",
           "midi_clock_advance", "chain_tick", "seq_tick", "click_tick")
BLOCK_FN = ("fm1_alnk0_irq", "events_block", "mix_block", "mc_split", "pfx_block", "fx_run", "fx_buses",
            "keyboard_block", "mo_block", "voice_defer_flush", "beat_samples", "div_samples", "dx_mix")
VOICE_FN = ("fm6_render", "wt_render", "add_render", "formant_render", "wheel_render", "noise_render",
            "text_run", "lofi_render", "analog_render", "tf_run", "lofi_byte_render", "lofi_float_render",
            "drum_mix", "dx_run", "dx_run_sn")


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("dis", nargs="?", default="build/felucca.dis")
    ap.add_argument("--json")
    a = ap.parse_args(argv)
    funcs = tb.functions(a.dis, names=tb.ALL)

    def cost(name):
        insns = funcs.get(name)
        return tb.cost(insns)["cost"] if insns else 0

    def group(names, label):
        rows = [(n, cost(n)) for n in names]
        rows = [(n, c) for n, c in rows if c]
        rows.sort(key=lambda r: -r[1])
        return {"label": label, "functions": rows, "sum": sum(c for _, c in rows)}

    tick, block = group(TICK_FN, "tick"), group(BLOCK_FN, "block")
    voices = group(VOICE_FN, "voice")

    # one voice is the dearest engine's render: the model cannot say which engine a preset uses, so the ceiling uses
    # the most expensive render in the listing and the scenarios below say "up to".
    per_voice = voices["functions"][0][1] if voices["functions"] else 0
    scenarios = [
        {"name": "idle (no note, no sequence)", "tick": 1, "block": 1, "voices": 0},
        {"name": "one track, one note", "tick": 1, "block": 1, "voices": 1},
        {"name": "five tracks sounding", "tick": 1, "block": 1, "voices": 5},
        {"name": "twelve voices (the pool)", "tick": 1, "block": 1, "voices": 12},
        {"name": "twelve voices + FX + sequencer", "tick": 1, "block": 1, "voices": 12, "fx": True},
    ]
    for s in scenarios:
        per_s = tick["sum"] * TICK * s["tick"] + block["sum"] * BLOCK * s["block"] + per_voice * BLOCK * s["voices"]
        s["weighted_per_second"] = per_s

    out = {"tick": tick, "block": block, "voice": voices, "per_voice_cost": per_voice,
           "scenarios": scenarios,
           "class": "AC791N estatico: conteo del desensamblado x la tasa que fija el firmware. No son ciclos."}

    if a.json:
        Path(a.json).write_text(json.dumps(out, indent=1) + "\n", encoding="utf-8")
    print("cpu_scenarios: fixed per tick %.0f/s, fixed per block %.0f/s, worst render per voice %.0f/s"
          % (tick["sum"] * TICK, block["sum"] * BLOCK, per_voice * BLOCK))
    for s in scenarios:
        print("  %-38s %8.2f M weighted/s" % (s["name"], s["weighted_per_second"] / 1e6))
    print("  (static count x the rates main.c and fx.c fix: not cycles, not a device, not a CPU percentage)")
    missing = [n for n in TICK_FN + BLOCK_FN + VOICE_FN if n not in funcs]
    if missing:
        print("  not in this listing (counted 0): " + ", ".join(missing))
    return 0


if __name__ == "__main__":
    sys.exit(main())
