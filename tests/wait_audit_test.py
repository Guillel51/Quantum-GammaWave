#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(FASE 4/6 2026-12-26) EVERY WAIT HAS AN END THAT DOES NOT DEPEND ON WHAT IT WAITS FOR.

The owner's report is a unit that reboots with nothing on the screen, or freezes. A wait whose only exit is the
thing it is waiting for turns either into a watchdog reset with no record (when the wait is on a clock or a flag
that stopped) or into a freeze nobody sees. The tree learned this one wait at a time -- `fl_wait_ready`,
`fm1_mc_wait`, `panel_setup`, the flash waits, the idle spin with its stage 10 -- and what was missing is the rule
itself: a gate that reads every loop in `firmware/` and says which ones wait on hardware or state, and which of
those have a second exit.

A second exit is one of these, found in the loop's own text:
  * a count that the loop body or condition decrements/increments and compares (`--n`, `n--`, `++_s`, `< 1000000u`,
    `FM1_WAIT_SPINS`, `SPINS`, `_s <`, `n >= 400000u`, `1000000u`);
  * a deadline read from a *different* source than the one being waited for, compared in the loop (`- t0 >`,
    `< t0`, `TICKS`, `lim`), or a bounded helper that owns one (`FM1_WAIT_TICKS`, `FM1_WAIT_UNTIL`);
  * a `break`/`return` guarded by such a bound.
The waits that are meant to be infinite are listed with their reason and must still exist: the reset requests (the
register is asked for and the loop is what runs if the core ignores it, with the watchdog armed), the second core's
held loop, and the crash guard that must not fall through. Anything else is a finding, named by file and line.

Class: host, static, over this tree. It cannot measure a spin's duration on the unit; it proves that no loop in the
tree has the waited-for thing as its only exit.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FW = ROOT / "firmware"

# a loop that waits on hardware or on state another task publishes. Not a bare `FM1_` name: `i < FM1_NCOL` is a
# counted loop, and a for loop with three clauses is bounded by its own counter (see `loops`).
POLLS = re.compile(
    r"(T4_CNT|T5_CNT|SFC_CON|SPI0_CON|CACHE_CON|FM1_LCD_SPI_CON|_done\s*\(|_ready\b|_busy\b|\bbusy\b|ready\b|"
    r"fm1_ms\b|\busb\.|mc_box|chain_busy|song\.playing|flash_ok\b|cdc\.|_pending\b|\brunning\b|_queue\b|\bdma\b)")
BODY_POLLS = re.compile(r"\bfm1_ticks\s*\(")

BOUNDS = re.compile(
    r"(--\s*\w+|\w+\s*--|\+\+\s*_\w+|_s\s*<|\bSPINS\b|FM1_WAIT_SPINS|FM1_WAIT_TICKS|FM1_WAIT_UNTIL|"
    r"FM1_INPUT_DIM_SPINS|OTA_RX_STALL_SPINS|OTA_TX_STALL_SPINS|"
    r"\bt0\b|\blim\b|\bTICKS\b|\btimeout\b|< *\d+u)")
# the count forms are the ones this tree writes; see hal/fm1_wait.h and hal/fm1_flash.h

# intentional infinite loops: (file, function, why). They are checked to still be there.
HOLDS = [
    ("hal/fm1_sys.h", "fm1_reset_now",
     "the reset is requested by a store; the loop is what runs if the core ignores it, and the watchdog is armed"),
    ("hal/fm1_sys.h", "fm1_reboot", "PR_PWR store asked for; same reason as fm1_reset_now"),
    ("hal/fm1_sys.h", "fm1_enter_uboot", "PR_PWR store asked for; same reason as fm1_reset_now"),
    ("hal/fm1_sys.h", "fm1_core_reset", "PWR_CON store asked for; same reason as fm1_reset_now"),
    ("hal/fm1_multicore.h", "fm1_c1_main", "the second core's held loop: nothing left for it, and core 0 watches `alive`"),
    ("hal/fm1_irq.h", "fm1_fault_c", "the nested-fault guard: falling through would overwrite the first record"),
    ("src/main.c", "fm1_cstart", "the boot hands over to fm1_main(); reaching the spin means it returned"),
    ("src/main.c", "fm1_main",
     "the firmware's own frame loop: it never returns by design. The wait inside it that can stall is the idle spin,\n     and that one is checked on its own because it breaks out"),
    ("loader/loader.c", "ldr_main",
     "the update loader's own loop: it polls USB and feeds the watchdog in ldr_poll, and every way out resets the core"),
]


def code_only(body):
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return re.sub(r"//[^\n]*", "", body)


def blank_comments(text):
    """the same text with every comment replaced by spaces, newlines kept: the line numbers stay, and a comment that
    spells `while (x) {` is not a loop"""
    def blank(m):
        return "".join("\n" if c == "\n" else " " for c in m.group(0))
    text = re.sub(r"/\*.*?\*/", blank, text, flags=re.S)
    return re.sub(r"//[^\n]*", blank, text)


def strip_strings(body):
    return re.sub(r"\"(?:[^\"\\]|\\.)*\"", "\"\"", body)


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def functions(text):
    """(name, start, body) for every function-shaped block: the last identifier before the argument list"""
    out = []
    # the args may not contain parentheses: that is what stops the match at `__attribute__((..))` and lets it find the
    # function's own name instead (it swallowed fm1_reset_now and fm1_c1_main whole before)
    for m in re.finditer(r"^[^\n{};]*?\b([A-Za-z]\w*)\s*\(([^;{}()]*)\)\s*\{", text, re.M):
        if m.group(1) in ("if", "for", "while", "switch", "do", "else") or m.group(1).startswith("__"):
            continue
        depth, i = 0, m.end() - 1
        while i < len(text):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        out.append((m.group(1), m.start(), text[m.start():i + 1]))
    return out


def loops(body):
    """(line_in_body, condition, loop_text) for the loops that can wait: while, do, and for with no bound of its own.
    A `for (i = 0; i < N; i++)` is counted by construction and is not a wait."""
    out = []
    for m in re.finditer(r"\b(while|for|do)\s*\(", body):
        kind = m.group(1)
        j, depth = m.end() - 1, 0
        while j < len(body):
            if body[j] == "(":
                depth += 1
            elif body[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        cond = body[m.end():j]
        if kind == "for" and cond.strip() != ";;" and re.match(r"^\s*[^;]*;[^;]*;", cond):
            continue                                     # a counted loop: its second clause is the bound
        k = j + 1
        while k < len(body) and body[k] in " \t\r\n":
            k += 1
        if kind == "do":
            start = m.start()
            end = body.find("while", k)
            end = body.find(";", end) + 1 if end > 0 else k
            out.append((body.count("\n", 0, start) + 1, cond or "do{}while", body[start:end]))
            continue
        if k >= len(body):
            continue
        if body[k] == "{":
            d, e = 0, k
            while e < len(body):
                if body[e] == "{":
                    d += 1
                elif body[e] == "}":
                    d -= 1
                    if d == 0:
                        break
                e += 1
            text = body[m.start():e + 1]
        else:
            e = body.find(";", k)
            text = body[m.start():e + 1 if e > 0 else k]
        out.append((body.count("\n", 0, m.start()) + 1, cond, text))
    return out


def audit(text, name, filekey):
    found, unbounded = [], []
    for fn, _pos, body in functions(text):
        clean = strip_strings(code_only(body))
        for line, cond, loop in loops(clean):
            # a `for (;;)` / `while (1)` has no condition to read: what it waits on is in its body, and that is the
            # shape of the two waits this phase is about (fl_wait_ready, fm1_mc_wait)
            bare = cond.strip() in ("", "1", "1u", ";", ";;")
            # (P0 2027-01-01) the LED dim-pulse loop waits on TIMER4 through fm1_ticks() in its BODY, not in its
            # condition (`while (k == 16u && d < T)`); a poll anywhere in a non-counted loop is a wait too.
            if not (POLLS.search(cond) or (bare and POLLS.search(loop)) or BODY_POLLS.search(loop)):
                continue
            bounded = bool(BOUNDS.search(loop))
            # a declared hold covers the loop only when the loop has no way out of its own: a `break` or a `return`
            # inside it makes it a wait, and a wait needs its bound even when the function is listed
            exempt = any(f == filekey and fn == h for f, h, _ in HOLDS) and not re.search(r"\b(break|return)\b", loop)
            found.append((fn, line, cond.strip(), bounded, exempt))
            if not bounded and not exempt:
                unbounded.append((fn, line, cond.strip()))
    return found, unbounded


def sample_checks():
    """two samples: an unbounded poll must be found, a bounded one must not be a finding"""
    bad = []
    one = "static void w(void)\n{\n    while (!fm1_usb_sie_done())\n        ;\n}\n"
    two = "static void w(void)\n{\n    uint32_t n = 20000u;\n    while (!fm1_usb_sie_done() && --n)\n        ;\n}\n"
    hold = "static void fm1_reset_now(void)\n{\n    for (;;)\n        ;\n}\n"
    _, unb = audit(one, "sample", "sample.c")
    if not unb:
        bad.append("self-check: an unbounded poll on fm1_usb_sie_done() passed")
    _, unb = audit(two, "sample", "sample.c")
    if unb:
        bad.append("self-check: a poll with --n was reported as unbounded")
    _, unb = audit(hold, "sample", "hal/fm1_sys.h")
    if unb:
        bad.append("self-check: the declared hold fm1_reset_now was reported")
    led_bad = ("static void tick(void)\n{\n    uint32_t k = 16u, d = 0u, T = 76u, t1 = 0u, b;\n"
               "    while (k == 16u && d < T)\n        d = fm1_ticks() - t1;\n}\n")
    led_ok = ("static void tick(void)\n{\n    uint32_t k = 16u, d = 0u, T = 76u, t1 = 0u, b = 0u;\n"
              "    while (k == 16u && d < T && b < FM1_INPUT_DIM_SPINS) {\n"
              "        d = fm1_ticks() - t1;\n        b++;\n    }\n}\n")
    _, unb = audit(led_bad, "sample", "sample.c")
    if not unb:
        bad.append("self-check: the unbounded LED dim-pulse wait on fm1_ticks() passed")
    _, unb = audit(led_ok, "sample", "sample.c")
    if unb:
        bad.append("self-check: the bounded LED dim-pulse wait was reported")
    return bad


def main():
    fails = sample_checks()
    total = 0
    listed = set()
    rows = []
    for path in sorted(list(FW.rglob("*.c")) + list(FW.rglob("*.h"))):
        key = path.relative_to(FW).as_posix()
        text = blank_comments(path.read_text(encoding="utf-8", errors="replace"))
        for fn, _ in [(f, 0) for f, _, _ in functions(text)]:
            for f, h, _why in HOLDS:
                if f == key and fn == h:
                    listed.add((f, h))
        found, unbounded = audit(text, path.stem, key)
        total += len(found)
        for fn, line, cond in unbounded:
            fails.append("%s:%d: %s() waits on `%s` with no second exit" % (key, line, fn, cond[:70]))
        for fn, line, cond, bounded, exempt in found:
            rows.append((key, line, fn, cond[:48], "bound" if bounded else "hold" if exempt else "OPEN"))
    for f, h, _why in HOLDS:
        if (f, h) not in listed:
            fails.append("the declared hold %s() in %s is gone: update this list with it" % (h, f))
    if "-v" in sys.argv:
        for r in rows:
            print("  %-24s:%-5d %-28s %-34s %s" % r)
    if fails:
        for f in fails:
            print("FAIL  " + f)
        return 1
    print("wait audit: %d waits on hardware or state, every one with a second exit (%d declared holds)"
          % (total, len(HOLDS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
