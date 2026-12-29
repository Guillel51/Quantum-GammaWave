#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Target-side cost estimate of the hot DSP code, from the pi32v2 objdump listing tools/build.py writes
(build/felucca.dis). For each engine's render function and the audio ISR: the instructions
inside loops (every address range closed by a backward branch: the per-sample loops and what they
contain), and the hardware divides and calls in them. cost = the loop instructions, each weighted 4 per
level of nesting (an inner loop runs several times per sample) and 1 + 8 for a divide (many cycles). A static count, not a cycle count: it changes only when the compiled code changes,
so it is exact run to run, and it catches a render loop that grew (more work per sample, a new divide,
something not inlined any more).

(FASE 4/8) THE BODY IS WHAT THE LOOP RUNS, NOT WHAT IT SPANS. A span was every instruction between a loop's head
and the branch back to it; code the compiler placed inside that range and the function reaches by a jump from
before the head was charged as a per-iteration instruction. The body is now the set reachable from the head by
fallthrough and by branches that stay inside the span -- a branch out of it ends that path. Measured on the
v2.42.7 image, that corrected nine functions (BLOCK_PATH -29 %, lofi_render -26 %, drum_out -47 %); the budgets
were re-taken from the corrected numbers, except fm1_timer5_irq's 500, which is kept (its line still reads over:
the tick's pulse path IS reachable from its loop's head, so the 2.6x is not placement). Compared with tests/target_budget.txt at +10 %. The host
CPU check (regress.c) is the primary one; this one sees the target compiler's code.

What it measures: the work per sample of one function's own loops, as the target compiler emitted it.
What it does not: a callee's loops (they are that callee's line: DRUM_PATH adds the path's lines up, it
still does not run them), the cost of the calls themselves, memory / cache / DMA behaviour, or the
device's real load (a cycle count needs the hardware: none of these numbers is a measurement on an FM-1,
and none of them is a CPU margin).
  tests/target_budget.py [DIS [BUDGET]]      BUDGET_UPDATE=1 rewrites BUDGET (reviewed changes only)"""
import os
import re
import sys

ALL = object()       # (FASE 4/12) functions(path, names=ALL): the whole image, for tools/cpu_profile.py
FUNCS = ["mix_block",
         "t5_ms_account", "t5_audio_sup", "t5_key_scan", "drw_bars",   # (mini 3/7) the tick split into its two jobs, and the band loop
         # that wheel_block had inlined; each is measured on its own line with its own budget                     # (1.4.5) the whole block: fx_buses, master_out, the leveler and the
         # power-on fade, all inlined into it -- the audio ISR's cost minus the engines
         "trk_preset_changed",             # (FASE 8/9) seq.c: the preset-change teardown of one track, its own
         # function now (it sat in three of events_block's loop spans, 17 344 of that line); a member of BLOCK_PATH,
         # so the block's total still carries it
         "events_block",                   # (1.8) the sequencer's block (seq.c): its own function now, so the
         # step scan / MOTION / FUGUE / RATCHET / arp are measured here and not folded into mix_block. It is
         # checked together with the block: BLOCK_PATH below
         "analog_render", "digital_render", "digital_render_legacy", "digital_render_custom", "phase_render", "phase_render_impl", "phase_harm",   # (v3.3.40) phase_render is the wrapper that picks the
         # amount; phase_render_impl is the loop itself (the NOISE copy was folded into it, so the name it had is gone), "lofi_render", "formant_render",
         "wheel_render", "wheel_block", "analog_ext", "analog_morph", "lofi_byte_render",   # (JIANT 0.4: SYNC RING SAW3,
         # BYTE; 1.0-GW: TUBE FOLD, and (3/10) the same loop as analog_morph's with `dt`)
         "drum_render", "noise_render", "fm6_render", "fm6_op_run", "fm6_op_fb",
         # (FASE 4/8) the rest of the FM6 render path as the image has it TODAY: fm6_note_compute is inlined into
         # fm6_render, but fm6_env_advance, fm6_penv_advance, fm6_mant, fm6_note_of, fm6_carriers and fm6_done are
         # calls (an inline decision, not a saving). Tracked, so the work cannot leave fm6_render's line unnoticed.
         "fm6_env_advance", "fm6_penv_advance", "fm6_mant", "fm6_note_of", "fm6_carriers", "fm6_done",
         "dx_run", "dx_layer", "dx_run_sn",                 # DRUM-X (drumx_voice.c): a hit, osc + noise; (0.6.49) LAYER;
         # (1.0-GW) SNARE / CLAP
         "drum_out", "drum_side_ramp",                       # (QG-1 audit) the hit's output, and IMAGE pan moving:
         # noinline, on their own so drum_render keeps only PUNCH's loop; both were outside the budget
         "drum_side_add", "drum_add", "drum_mix",                       # (JIANT 0.6.48) DRUM-X IMAGE and SENDs
         "slicer_bus",                                      # (JIANT 0.6.3) the SLICER, one on a bus
         "fm1_alnk0_irq", "fm1_timer5_irq",               # the audio ISR; TIMER5: the key / LED scan (hal/fm1_input.h)
         "uac_tap48",                                       # the USB audio input at 48 kHz: the 44.1 -> 48 resampler (usb.c)
         "click_render",                                    # the metronome's click (click.c), while it sounds
         "mod_begin", "mod_voice", "mod_end",                 # the modulation matrix (mod.c), called when active
         "perf_begin", "perf_mute", "perf_pre", "perf_block", "perf_master",   # the FX layer (perform.c), when busy
         "rev_room", "rev_room_mod", "rev_room_mod_soft",   # (FASE 4/8) the four ROOM
         # networks as the image has them (the plain and the knee, each plain and modulated)
         "rev_spring",
         "mc_split"]                                # (FASE 4) the two cores' split, every block (fx.c)                # the reverb bus (fx.c): REVERB TYPE ROOM / SPRING
# built only with FELUCCA_FM4=1 (DIGITAL, src/eng_digital.c; not in the default build, so not in BUDGET): absent,
# they are skipped; present, checked against these (their budget lines until the engine was retired in 1.0)
OPTIONAL = {"digital_render": 12, "digital_render_legacy": 333, "digital_render_custom": 558,
            "uac_tap48": 504}           # (absent from a FELUCCA_UAC_48K=0 or FELUCCA_UAC=0 build)
# (QG-1 audit) the DRUM path as a whole: one hit's render, its output (plain / IMAGE / SEND) and the bus. The
# per-function lines can each sit under their budget while the path grows (a call added, work moved between them),
# so the total is printed every run; BUDGET_UPDATE=1 writes its baseline as DRUM_PATH. A path member that is
# missing already fails the FUNCS check above.
DRUM_PATH = ["dx_run", "dx_layer", "dx_run_sn", "drum_render", "drum_out", "drum_side_ramp",
             "drum_side_add", "drum_add", "drum_mix"]
# (1.8) The audio block as a whole: what the ISR spends between two buffers, whichever function the compiler
# chose to inline into which. The two lines are checked on their own AND as this sum, so work moved from one to
# the other (an inline decision, a helper split out) cannot hide a grown total.
BLOCK_PATH = ["mix_block", "trk_preset_changed", "events_block",
              "rev_room", "rev_room_mod", "rev_room_mod_soft"]   # (FASE 4/8) the reverb networks run inside fx_run, inside the
              # block, but as calls: they were outside this sum and the phase that cut their loop could not show
              # it here. They are weighted like the rest now (mix_block -> fx_run -> rev_room is three levels).
# (FASE 4/8) The FM6 voice block as a whole. fm6_render is the block loop; fm6_note_compute is inlined into it,
# and the operator loop, the envelopes and the two mantissa helpers are calls. The sum is what a budget can hold
# when the compiler decides which of them is a loop and which is not: it moved once already (see the fm6_render
# note in target_budget.txt) and the individual lines cannot see work move between them.
FM6_PATH = ["fm6_render", "fm6_op_run", "fm6_op_fb", "fm6_env_advance", "fm6_penv_advance", "fm6_mant",
            "fm6_note_of", "fm6_carriers", "fm6_done"]
# the sums that are printed and checked: (the line's name, its members, what it adds up)
PATHS = [("DRUM_PATH", DRUM_PATH, "(hit, out, IMAGE / SEND, bus)"),
         ("BLOCK_PATH", BLOCK_PATH, "(the mix block and the events it runs)"),
         ("FM6_PATH", FM6_PATH, "(the FM6 voice block: render, its operator loop, the envelopes)")]
TOL = 0.10                      # exact (no noise): small edits pass, a grown render loop does not
DIV_W = 8                       # a divide weighs 1 + 8 instructions
NEST = 4                        # an instruction in a loop inside a loop weighs 4, two deep 16, ...
MAXD = 4

dis = sys.argv[1] if len(sys.argv) > 1 else "build/felucca.dis"
budget = sys.argv[2] if len(sys.argv) > 2 else "tests/target_budget.txt"
LABEL = re.compile(r"^([A-Za-z_][A-Za-z_0-9.]*):$")
INSN = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)$")
TARGET = re.compile(r"goto -?\d+ <[^>]*: ([0-9a-f]+) >")


def functions(path, names=None):
    """{name: [(addr, text)]}: a function runs to the next label not starting with '.' (the compiler's
    jump-table labels are inside functions); jump-table data ('< n : 0x.. >') is left out.

    (FASE 4/12 2026-12-29) `names=None` reads EVERY function instead of the budget's FUNCS list. tools/cpu_profile.py
    needs the whole image to say where a second goes; the budget keeps its own list, so this changes no line it reads.
    """
    want = FUNCS if names is None else names
    out, cur = {}, None
    with open(path) as f:
        for line in f:
            m = LABEL.match(line.strip())
            if m:
                name = m.group(1)
                if not name.startswith("."):
                    cur = out.setdefault(name, []) if (want is ALL or name in want) else None
                continue
            m = INSN.match(line)
            if cur is not None and m and not m.group(3).lstrip().startswith("<"):
                cur.append((int(m.group(1), 16), m.group(3).strip()))
    return out


def _has_exit(insns, lo, hi):
    """Does [lo, hi] hold a conditional branch that lands outside it? (the `break` of a `for (;;)`)"""
    for a, t in insns:
        if lo <= a <= hi and t.startswith("if"):
            m = TARGET.search(t)
            if m and not (lo <= int(m.group(1), 16) <= hi):
                return True
    return False


def cost(insns):
    """loops: one span per loop head (the farthest backward branch to it); an instruction inside d
    spans weighs NEST ** (d - 1) (an inner loop runs several times per pass of the outer one)"""
    lo = insns[0][0]
    # (FASE 8 2026-12-10) A BACKWARD BRANCH IS A LOOP ONLY IF IT CAN GO BACK AND FORTH. `-tail-dup-size=0` (the
    # flag tools/build.py has used since v3.3.39 to keep the image inside its slot) stops the inliner from copying a
    # function's common tail into every path: the paths end in a plain `goto` back to the single copy, which often
    # sits at the START of the block. A plain `goto` back looks exactly like a loop from the outside, and the span it
    # closes covers the rest of the function, so every instruction in it was charged x4 per nesting level. Measured
    # on dx_run (ac791n-d94f2840): the function has the same 1 089-1 090 instructions and the same 6 calls as before
    # the flag, and twelve loops that match the old image one for one, plus one `goto` back to 0x02066144 whose span
    # is 460 instructions -- DRUM_PATH read 1 425 instead of 427 and the path 1 999 instead of 1 001 for no work at
    # all. The branch that closes a loop here is always `if (cc) goto ...` (17 085 of them in the image, every real
    # loop among them), so an unconditional backward branch is a control-flow join until proven otherwise.
    #
    # It is not simply dropped, because a `for (;;)` whose only exit is a `break` compiles to a plain goto back
    # with a conditional jump out of the body. That case keeps its span: a backward `goto` counts as a loop when the
    # span it closes holds a conditional branch that leaves it (the break) -- and only when it does.
    back = []
    for a, t in insns:
        m = TARGET.search(t)
        if m and lo <= int(m.group(1), 16) < a:
            back.append((int(m.group(1), 16), a, t))
    span = {}
    for h, a, _t in back:
        span[h] = max(span.get(h, a), a)
    heads = {}
    for h, a, t in back:
        if not t.startswith("if") and not _has_exit(insns, h, span[h]):
            continue                                # a tail the paths jump back to: a join, not a loop
        heads[h] = max(heads.get(h, a), a)
    # (FASE 4/8) WHAT THE LOOP RUNS, NOT WHAT IT SPANS. A span was "every instruction between the head
    # and the branch back", so straight-line code the compiler placed inside the range and the entry
    # reaches by a jump from before the head was counted as a per-iteration instruction. That is how
    # fm1_timer5_irq read 2.77x its budget while its loop ran a third of what the line charged (see
    # docs/FASE_ADICIONAL_1_PISTAS_2026-12-01.md): block placement, not work. The body is now the set
    # reachable from the head by fallthrough and by branches that stay inside the span -- a branch out
    # of it ends that path, so the code it lands on is not charged to the loop.
    at = {a: t for a, t in insns}
    order = [a for a, _ in insns]
    nxt = {order[i]: (order[i + 1] if i + 1 < len(order) else None) for i in range(len(order))}
    body = {}
    for h, e in heads.items():
        seen, stack = set(), [h]
        while stack:
            a = stack.pop()
            if a in seen or a not in at:
                continue
            seen.add(a)
            t = at[a]
            m = re.search(r"goto -?\d+ <[^>]*: ([0-9a-f]+) >", t)
            if m:
                tg = int(m.group(1), 16)
                if h <= tg <= e:
                    stack.append(tg)
            if t.startswith("goto") or "{pc," in t or t.startswith("return"):
                continue
            nx = nxt.get(a)
            if nx is not None and nx <= e:
                stack.append(nx)
        body[h] = seen
    n = divs = calls = 0
    w = 0
    for a, t in insns:
        d = min(sum(1 for h, e in heads.items() if h <= a <= e and a in body[h]), MAXD)
        if not d:
            continue
        k = NEST ** (d - 1)
        n += 1
        if re.search(r"= r\d+ / r\d+", t):
            divs += 1
            k *= 1 + DIV_W
        calls += t.startswith("call")
        w += k
    return {"insns": len(insns), "loop": n, "div": divs, "call": calls, "cost": w}


def main():
    if not os.path.exists(dis):
        print(f"target: skip ({dis} missing: run ./build.sh)")
        return 0
    fns = functions(dis)
    res = {n: cost(fns[n]) for n in FUNCS if fns.get(n)}
    missing = [n for n in FUNCS if n not in res and n not in OPTIONAL]
    base = {}
    if os.path.exists(budget):
        for line in open(budget):
            p = line.split()
            if len(p) >= 2 and not line.startswith("#"):
                base[p[0]] = int(p[1])
    if os.environ.get("BUDGET_UPDATE"):
        # the numbers are regenerated; the hand-written notes on what they mean are kept, so an
        # update cannot quietly drop the explanation that makes the file readable
        keep = []
        if os.path.exists(budget):
            for l in open(budget):
                if not l.startswith("#") or l.startswith("# FELUCCA target cost budget") \
                        or l.startswith("# function in build/felucca.dis,") \
                        or l.strip() == "# Rewritten by BUDGET_UPDATE=1.":
                    continue
                keep.append(l.rstrip("\n"))
        with open(budget, "w") as f:
            f.write("# FELUCCA target cost budget (tests/target_budget.py): instructions in the loops of each\n"
                    f"# function in build/felucca.dis, x{NEST} per nesting level, divides x{1 + DIV_W}. The check allows "
                    f"+{TOL * 100:.0f} %.\n")
            if not any(l.startswith("# Rewritten by BUDGET_UPDATE=1") for l in keep):
                f.write("# Rewritten by BUDGET_UPDATE=1.\n")
            for l in keep:
                f.write(l + "\n")
            for n, r in res.items():
                if n not in OPTIONAL:
                    f.write(f"{n} {r['cost']}\n")
            for pname, plist, _what in PATHS:
                path = [n for n in plist if n in res]
                if path:
                    f.write(f"{pname} {sum(res[n]['cost'] for n in path)}\n")
        print(f"target: budget {budget} rewritten ({len(res)} functions)")
    fail = 0
    for n in missing:
        print(f"target: FAIL {n} not found in {dis} (renamed? inlined? update FUNCS)")
        fail += 1
    for n, r in res.items():
        b = base.get(n, OPTIONAL.get(n))
        state = "ok"
        if b is None:
            # (QG-1 stage 2) a function in FUNCS with no line used to pass as "no budget": a new render loop
            # would then run unchecked. One has to be measured and reviewed once, by hand or BUDGET_UPDATE=1
            if os.environ.get("BUDGET_UPDATE"):
                state = "no budget (written by BUDGET_UPDATE=1)"
            else:
                state = "FAIL no budget line (measure it, then BUDGET_UPDATE=1; review the cost first)"
                fail += 1
        elif not os.environ.get("BUDGET_UPDATE"):
            if r["cost"] > b * (1 + TOL):
                over = "any loop" if b == 0 else f"+{(r['cost'] / b - 1) * 100:.0f} %"
                state = f"OVER BUDGET ({over}, limit +{TOL * 100:.0f} %)"
                fail += 1
            elif b and r["cost"] < b * (1 - TOL):
                state = f"note: {(r['cost'] / b - 1) * 100:.0f} % (BUDGET_UPDATE=1 to keep it)"
            elif b:
                # (QA) a line that reads "cost 238 (budget 229) ok" is a misreading waiting to happen: the
                # number printed is the baseline, and the check allows TOL on top of it. Say both, and say
                # when the margin is thin, so nobody has to open this file to know why it passed.
                d = (r["cost"] / b - 1) * 100
                left = (b * (1 + TOL) - r["cost"]) / (b * (1 + TOL)) * 100
                state = f"ok ({d:+.0f} % of the baseline, limit +{TOL * 100:.0f} %"
                state += ", AT THE CEILING)" if left < 2 else ")"
        print(f"target: {n:15s} {r['insns']:5d} instructions, {r['loop']:4d} in loops, {r['div']} divides, "
              f"{r['call']:2d} calls there: cost {r['cost']:5d} (budget {b if b is not None else '-'}) {state}")
    for pname, plist, what in PATHS:
        path = [n for n in plist if n in res]
        if path:
            total = sum(res[n]["cost"] for n in path)
            b = base.get(pname)
            state = "ok"
            if b is None:
                if os.environ.get("BUDGET_UPDATE"):
                    state = "no budget (written by BUDGET_UPDATE=1)"
                else:                           # (QG-1 stage 2) the path as a whole must be watched too
                    state = f"FAIL no {pname} line (measure it, then BUDGET_UPDATE=1)"
                    fail += 1
            elif not os.environ.get("BUDGET_UPDATE"):
                if total > b * (1 + TOL):
                    over = "any cost" if b == 0 else f"+{(total / b - 1) * 100:.0f} %"
                    state = f"OVER BUDGET ({over}, limit +{TOL * 100:.0f} %)"
                    fail += 1
                elif b and total < b * (1 - TOL):
                    state = f"note: {(total / b - 1) * 100:.0f} % (BUDGET_UPDATE=1 to keep it)"
                elif b:
                    d = (total / b - 1) * 100
                    left = (b * (1 + TOL) - total) / (b * (1 + TOL)) * 100
                    state = f"ok ({d:+.0f} % of the baseline, limit +{TOL * 100:.0f} %"
                    state += ", AT THE CEILING)" if left < 2 else ")"
            print(f"target: {pname:15s} {what}: cost {total:5d} "
                  f"(budget {b if b is not None else '-'}) {state}")
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
