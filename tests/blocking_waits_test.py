#!/usr/bin/env python3
"""Blocking waits outside the main loop, against the 8 s watchdog.

The splash had the defect this test exists for: a loop that ran for seconds without feeding the
watchdog, so a slow NOR made the boot pass 8 s and the unit reset itself twice and then went to UBOOT
-- the "restarts with nothing touched" report. v3.5.44 fixed that loop with one feed per frame.

The same question for every other blocking wait in the tree, one by one:

  wait                     bound                                   worst case   feeds   can it pass 8 s
  fm1_lcd_wait()           count: 200 + bytes * 160 iterations    ~390 ms      no      no, it is counted
  usb_retry()/usb_start()  once a second from the loop, 25 ms     ~30 ms       no      no
  con_putc() ring full     time: 20 ms AND count: 400 000 passes   ~20 ms       yes     no (the count is why)
  fm1_delay_ms in audio    5 ms + 25 ms at init                    ~30 ms       no      no
  the FAILED screen        15 x 100 ms, fed each                  ~1 500 ms    yes     no

Two rules, both checked here:

  1. A wait that FEEDS the watchdog must also be able to stop by something that cannot stop itself.
     `fm1_ms - t0 > 20u` is a clock, not a bound: with the tick frozen it never fires, and a loop that
     feeds forever without moving is worse than a reset -- it defeats the watchdog. That was con_putc,
     and the pass count is the fix.
  2. A delay of a second or more must be fed: it is time that proves nothing, and it adds to whatever
     came before it.

Source rule, on the host. It cannot prove the hardware timing; it proves the shapes that could hang.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
WDT_MS = 8000                      # fm1_wdt_arm(0x0D): reset mode, 8 s (hal/fm1_sys.h)


def read(root, rel):
    return (root / "firmware" / rel).read_text(encoding="utf-8", errors="replace")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def body(text, header):
    i = text.find(header)
    if i < 0:
        return None
    j = text.find("{", i)
    depth, k = 0, j
    while k < len(text):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[j:k + 1]
        k += 1
    return None


def check_lcd(root, notes):
    t = read(root, "hal/fm1_lcd_hw.h")
    b = body(t, "static void fm1_lcd_wait(void)")
    if not b:
        return ["fm1_lcd_wait() is gone: this audit no longer covers the panel wait"]
    p = []
    if "for (n = 0; n < bound &&" not in b or "n == bound" not in b:
        p.append("fm1_lcd_wait(): the wait is no longer counted (it would wait forever on a dead SPI)")
    if "fm1_lcd_bytes * 160u" not in b:
        p.append("fm1_lcd_wait(): the bound is no longer the transfer's own")
    if "fm1_wdt_feed" in b:
        p.append("fm1_lcd_wait(): it feeds now, and a counted hardware wait must not feed")
    # the panel's largest transfer is a full 240x320 frame clear (153 600 B); ~16 ns an iteration
    worst = (200 + 153600 * 160) * 16 // 1000000
    notes.append(("fm1_lcd_wait", "count 200 + bytes*160", worst, "no"))
    if worst >= WDT_MS:
        p.append("fm1_lcd_wait(): worst case %d ms reaches the %d ms watchdog" % (worst, WDT_MS))
    return p


def check_usb(root, notes):
    t = read(root, "src/usb.c")
    main = read(root, "src/main.c")
    p = []
    r = body(t, "static void usb_retry(uint32_t now_ms)")
    if not r:
        return ["usb_retry() is gone: this audit no longer covers the USB retry"]
    if "now_ms - t < 1000u" not in r:
        p.append("usb_retry(): no longer at most once a second")
    if "usb_start()" not in r:
        p.append("usb_retry(): no longer restarts the controller")
    if "usb_retry(" not in main:
        p.append("usb_retry(): no longer called from the main loop")
    s = body(t, "static void usb_start(void)")
    if not s or "fm1_delay_ms(25)" not in s:
        p.append("usb_start(): the reset settle is no longer a single bounded 25 ms")
    notes.append(("usb_retry/usb_start", "1 per second, 25 ms each", 30, "no"))
    return p


def check_console(root, notes):
    t = read(root, "src/console.c")
    b = body(t, "static void con_putc(char c)")
    if not b:
        return ["con_putc() is gone: this audit no longer covers the console's DTR wait"]
    p = []
    if "fm1_wdt_feed()" not in b:
        p.append("con_putc(): the ring-full wait no longer feeds")
    counts = [int(x) for x in re.findall(r"n\s*>=\s*(\d+)u", b)]
    if not counts:
        p.append("con_putc(): the ring-full wait has no pass count; with the tick frozen it feeds forever")
    for c in counts:
        if c < 10000:
            p.append("con_putc(): the pass count %d is too small to cover a 20 ms wait" % c)
    if not re.search(r"fm1_ms - t0 >\s*\d+u", b):
        p.append("con_putc(): the 20 ms bound is gone")
    notes.append(("con_putc (ring full)", "%d ms + counted passes" % 20, 20, "yes"))
    return p


def check_audio(root, notes):
    t = read(root, "hal/fm1_audio.h")
    p = []
    worst = 0
    for ms in re.findall(r"fm1_delay_ms\((\d+)\)", t):
        worst += int(ms)
        if int(ms) >= WDT_MS:
            p.append("hal/fm1_audio.h: a %s ms delay in the audio bring-up" % ms)
    notes.append(("audio bring-up", "5 ms + 25 ms", worst, "no"))
    if worst >= WDT_MS:
        p.append("hal/fm1_audio.h: the bring-up delays add up to %d ms" % worst)
    return p


def check_long_delays(root, notes):
    """rule 2: a delay of a second or more must be fed, in every firmware source"""
    p = []
    src = sorted(list((root / "firmware" / "src").glob("*.c")) + list((root / "firmware" / "hal").glob("*.h")))
    for f in src:
        text = strip_comments(f.read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(r"fm1_delay_ms\((\d+)u?\)", text):
            if int(m.group(1)) < 1000:
                continue
            if "fm1_wdt_feed()" not in text[max(0, m.start() - 900):m.end() + 400]:
                p.append("%s: fm1_delay_ms(%s) with no watchdog feed around it" % (f.name, m.group(1)))
    ota = read(root, "src/ota_hw.c")
    b = body(ota, "static void ota_show(uint32_t step, int32_t code)")
    if not b or "fm1_wdt_feed()" not in b:
        p.append("ota_hw.c: the FAILED screen's wait is no longer fed")
    notes.append(("OTA FAILED screen", "15 x 100 ms, fed", 1500, "yes"))
    return p


CHECKS = (check_lcd, check_usb, check_console, check_audio, check_long_delays)


def run(root):
    notes, bad = [], []
    for c in CHECKS:
        bad.extend(c(root, notes))
    return bad, notes


def selfcheck():
    """each rule must fail on the shape it exists for"""
    import tempfile
    problems = []
    with tempfile.TemporaryDirectory() as d:
        root = pathlib.Path(d)
        for sub in ("hal", "src"):
            (root / "firmware" / sub).mkdir(parents=True)
        for rel in ("hal/fm1_lcd_hw.h", "hal/fm1_audio.h", "src/usb.c", "src/console.c", "src/ota_hw.c", "src/main.c"):
            (root / "firmware" / rel).write_text(read(ROOT, rel), encoding="utf-8")

        def mutate(rel, fn, checker, what):
            path = root / "firmware" / rel
            good = path.read_text(encoding="utf-8")
            path.write_text(fn(good), encoding="utf-8")
            notes = []
            bad = checker(root, notes)
            path.write_text(good, encoding="utf-8")
            if not bad:
                problems.append("self-check: %s was not caught" % what)

        mutate("src/console.c", lambda s: re.sub(r"\|\|\s*n\s*>=\s*400000u", "", s, count=1),
               check_console, "con_putc without the pass count")
        mutate("src/ota_hw.c", lambda s: s.replace("fm1_wdt_feed();", ""),
               check_long_delays, "the FAILED screen's wait unfed")
        mutate("hal/fm1_lcd_hw.h", lambda s: s.replace("for (n = 0; n < bound &&", "for (n = 0; 0 &&", 1),
               check_lcd, "an uncounted panel wait")
        mutate("src/usb.c", lambda s: s.replace("now_ms - t < 1000u", "0", 1),
               check_usb, "a USB retry with no period")
    return problems


def main():
    bad = selfcheck()
    more, notes = run(ROOT)
    bad.extend(more)
    print("%-22s %-30s %-10s %s" % ("wait", "bound", "worst ms", "feeds"))
    for name, bound, ms, feeds in notes:
        print("%-22s %-30s %-10d %s" % (name, bound, ms, feeds))
    print("\nwatchdog: %d ms (fm1_wdt_arm(0x0D), reset mode)" % WDT_MS)
    if bad:
        for m in bad:
            print("FAIL", m)
        print("\nblocking waits: %d problem(s)" % len(bad))
        return 1
    print("blocking waits: ok (every wait outside the loop is bounded and none reaches the watchdog)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
