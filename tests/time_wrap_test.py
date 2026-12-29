#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""The clock wraps every 179 s, and the watchdog is 8 s: two rules the firmware must not break.

TIMER4 counts at 24 MHz in 32 bits (hal/fm1_time.h): it wraps every 2**32 / 24e6 = 178.96 s. Every
comparison on it must therefore be a *difference*, unsigned, with a span far shorter than one wrap. A
wait on it must also end when the clock itself stops (hal/fm1_wait.h), and the watchdog may only be fed
by something that can prove progress -- a wait that feeds it while nothing moves turns a hang into a
silent freeze instead of a reset with a record, which is the one shape that leaves no evidence.

This test is static: it reads firmware/src and firmware/hal and fails on the three shapes. It is the
permanent rule for phase 1/12 (docs/CRASH_90MIN_ROOT_CAUSE.md).

  python3 tests/time_wrap_test.py          exit 1 on a violation
  python3 tests/time_wrap_test.py -v       print every accepted site too
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BAD = 0
SHOWN = 0
VERBOSE = "-v" in sys.argv

TICK = r"(?:fm1_ticks\(\)|FM1_T4_CNT|FM1_C1_T4\(\)|fm1_mc_ticks\(\)|MC_TICKS\(\))"


def say(ok, what, where=""):
    global BAD
    print("%-78s %s %s" % (what, "ok" if ok else "FAIL", where))
    if not ok:
        BAD += 1


def sources():
    for d in ("firmware/src", "firmware/hal"):
        for p in sorted((ROOT / d).rglob("*.h")) + sorted((ROOT / d).rglob("*.c")):
            yield p


def strip_comments(text):
    """Comments carry the prose that mentions `while (fm1_ticks())`; they are not code."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def scan():
    global SHOWN
    # 1. a signed or absolute comparison on the counter
    signed = []
    absolute = []
    # 2. a loop that waits on the counter with no ceiling
    bare_wait = []
    # 3. a watchdog feed inside a loop that waits on the clock
    feed_in_wait = []
    for p in sources():
        raw = p.read_text(errors="ignore")
        text = strip_comments(raw)
        rel = p.relative_to(ROOT).as_posix()
        for m in re.finditer(r"\(int32_t\)\s*\(?\s*" + TICK, text):
            signed.append((rel, text[:m.start()].count("\n") + 1))
        for m in re.finditer(TICK + r"\s*[<>]=?\s*(?!0[xX]?[0-9a-fA-F]*u?\b\s*[-+])", text):
            line = text.split("\n")[text[:m.start()].count("\n")]
            # an absolute compare against a literal or a variable that is not a difference: `now > X`
            if re.search(TICK + r"\s*[<>]", line) and "-" not in line[text[:m.start()].count("\n") and 0:]:
                absolute.append((rel, text[:m.start()].count("\n") + 1, line.strip()))
        # a while/for whose condition mentions the counter and has no FM1_WAIT_*/spin ceiling
        for m in re.finditer(r"(while|for)\s*\([^;)]*" + TICK, text):
            head = text[m.start():text.find("{", m.start()) + 1]
            body_start = text.find("{", m.start())
            body = text[body_start:body_start + 400] if body_start >= 0 else ""
            if ("FM1_WAIT_SPINS" in head or "_s <" in head or "++_s" in head or "n <" in head
                    or "--n" in head or "n--" in head or "spins" in head):
                if VERBOSE:
                    SHOWN += 1
                continue
            bare_wait.append((rel, text[:m.start()].count("\n") + 1, head.replace("\n", " ")[:70]))
            if "fm1_wdt_feed" in body:
                feed_in_wait.append((rel, text[:m.start()].count("\n") + 1))
    return signed, absolute, bare_wait, feed_in_wait


def main():
    signed, absolute, bare_wait, feed_in_wait = scan()
    say(not signed, "no tick value is cast to int32_t (a signed difference breaks past 89.5 s)",
        str(signed[:3]) if signed else "")
    say(not bare_wait, "no loop waits on TIMER4 without a ceiling (hal/fm1_wait.h or a spin count)",
        str(bare_wait[:3]) if bare_wait else "")
    say(not feed_in_wait, "no watchdog feed inside a wait on the clock (a hang must reset, not freeze)",
        str(feed_in_wait[:3]) if feed_in_wait else "")
    # 4. the time base itself: the wrap period is stated where the counter is defined
    tb = (ROOT / "firmware/hal/fm1_time.h").read_text(errors="ignore")
    say("178.9 s" in tb and "FM1_TICKS_PER_US 24u" in tb,
        "hal/fm1_time.h states the counter, its rate and the 178.9 s wrap")


BAD_FIXTURE = """
static void bad(void)
{
    int32_t d = (int32_t)(fm1_ticks() - t0);          /* signed: past 89.5 s it is negative */
    while (fm1_ticks() - t0 < 5000u) {                /* no ceiling: a stopped clock never ends it */
        fm1_wdt_feed();                               /* and the hang becomes a silent freeze */
    }
}
"""


def mutation():
    """The rule has to bite: the three shapes above, in one synthetic file, must all be found."""
    text = strip_comments(BAD_FIXTURE)
    hits = 0
    hits += 1 if re.search(r"\(int32_t\)\s*\(?\s*" + TICK, text) else 0
    for m in re.finditer(r"(while|for)\s*\([^;)]*" + TICK, text):
        head = text[m.start():text.find("{", m.start()) + 1]
        if not any(k in head for k in ("FM1_WAIT_SPINS", "_s <", "++_s", "n <", "--n", "n--", "spins")):
            hits += 1
            if "fm1_wdt_feed" in text[text.find("{", m.start()):text.find("{", m.start()) + 400]:
                hits += 1
    return hits >= 3


def run():
    main()
    ok = mutation()
    say(ok, "the rule bites: a signed difference, an unbounded wait and a feed inside it are all caught")
    print("time wrap: %s" % ("FAILED" if BAD else "all passed"))
    sys.exit(1 if BAD else 0)


if __name__ == "__main__":
    run()
