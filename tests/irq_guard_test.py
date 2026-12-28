#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""(v3.5.12) THE MASK, THE HALF AND THE MAILBOX: the three places a critical section can be broken from outside.

1. ONE COUNTER. The tree had three ways to hold interrupts off -- `fm1_irq_off()/fm1_irq_on()` (uncounted cli/sti),
   `irq_save()/irq_restore()` in hal/fm1_flash.h (a private counter) and motion/morph's `fm1_icfg_set(f)` (the whole
   register back). Two of them nested inside a third and the inner one re-enabled what the outer one had masked: a
   flash read inside a project load's section, or a save inside a `fm1_irq_off()` block, brought the audio ISR back
   in the middle of a half-published sound. This check pins the single counter and refuses a second one.
2. NO EARLY RETURN INSIDE A SECTION. A `return` or `goto` between `fm1_irq_off()` and its `fm1_irq_on()` leaves the
   mask held for the rest of the run: the display, the keys and the audio stop, and nothing says why.
3. THE FLASH WINDOW REFUSES A BUSY CORE 1. XIP goes off inside fl_enter; a core-1 job in flight fetches its next
   instruction from the image and faults there. The window must check the mailbox before it clears SFC_CON.
4. THE HALF IS ACKED BEFORE IT IS RENDERED, and the two counters that say so stay where they are: a half acked after
   the render loses the next one (`audio_lost`), and a DMA that moved on while rendering is counted (`late`).
5. THE MAILBOX KEEPS ITS CACHE LINES. Core 0's words and core 1's words sit in different lines (pad0/pad1) and every
   publish and consume is fenced with csync; without both, core 1 reads a stale job and refuses it (`bad`).

Source rules only, on the host. The ELF side is the build's own disassembly rule.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HAL = ROOT / "firmware" / "hal"
SRC = ROOT / "firmware" / "src"


def restore_body(text, own):
    """(FASE 4/4 2026-12-28) THE BODY THAT RELEASES THE LEVEL.

    fm1_irq_restore is a macro alias of fm1_irq_on() in hal/fm1_irq.h now: since Fase 2 the restore ignores its handle,
    so the two bodies were the same 28 B of instructions and the ELF carried both (`tools/dup_code.py`). The assertion
    is unchanged -- one release of one level (`fm1_irq_depth--`), never an assignment from a handle -- and when
    restore is the alias, the body checked is fm1_irq_on's plus the alias itself."""
    if "fm1_irq_depth--;" in own:
        return own
    if re.search(r"#define\s+fm1_irq_restore\(d\)\s+fm1_irq_on\(\)", text):
        s = text[text.find("fm1_irq_on(void)"):]
        return s[:s.find(chr(10) + "}")]
    return ""

fails = []


def bad(msg):
    fails.append(msg)
    print("FAIL  " + msg)


def functions(text):
    """(name, body) for each function with a body, by brace matching from its header line."""
    lines = text.splitlines()
    i = 0
    while i < len(lines):
        if re.match(r"^(static\s+)?(inline\s+)?(RAMFN\s+)?[A-Za-z_][\w \*]*\([^{;]*\)\s*$", lines[i]) or \
                re.match(r"^(static\s+)?(inline\s+)?(RAMFN\s+)?[A-Za-z_][\w \*]*\([^{;]*\)\s*\{", lines[i]):
            body, depth, j = [], 0, i
            while j < len(lines):
                depth += lines[j].count("{") - lines[j].count("}")
                body.append(lines[j])
                if depth == 0 and "{" in "".join(body):
                    break
                j += 1
            yield lines[i].strip(), "\n".join(body)
            i = j + 1
        else:
            i += 1


# ---- 1. one counter -----------------------------------------------------------------------------------
def one_counter():
    irq = (HAL / "fm1_irq.h").read_text(encoding="utf-8", errors="replace")
    flash = (HAL / "fm1_flash.h").read_text(encoding="utf-8", errors="replace")
    ok = True
    # (FASE 2 2026-12-23) volatile joined the declaration: without it a later "is it zero" could read a cached copy.
    # (FASE 1/3 2026-12-29) ONE DECLARATION, AND ONE DEFINITION ELSEWHERE. The header declares the counter `extern`;
    # the byte is defined once in audio.c, so the linker -- not the preprocessor -- owns "one counter for the image".
    if len(re.findall(r"^\s*(?:(?:static|extern)\s+)?volatile uint8_t fm1_irq_depth[^;]*;", irq, re.M)) != 1:
        bad("fm1_irq.h: the depth counter is gone or declared more than once")
        ok = False
    if "extern volatile uint8_t fm1_irq_depth;" not in irq or "static volatile uint8_t fm1_irq_depth" in irq:
        bad("fm1_irq.h: the counter is defined in the header again (one copy per translation unit)")
        ok = False
    aud = (ROOT / "firmware" / "src" / "audio.c").read_text(encoding="utf-8", errors="replace")
    if len(re.findall(r"^volatile uint8_t fm1_irq_depth[^;]*;", aud, re.M)) != 1:
        bad("audio.c: the counter has no single definition in .noinit")
        ok = False
    off = re.search(r"static inline void fm1_irq_off\(void\)\s*\{(.*?)\n\}", irq, re.S)
    on = re.search(r"static inline void fm1_irq_on\(void\)\s*\{(.*?)\n\}", irq, re.S)
    if not off or not on:
        bad("fm1_irq.h: fm1_irq_off/fm1_irq_on are gone; the counted mask cannot be read")
        return False
    if "__asm__ volatile(\"cli\"" not in off.group(1) or "fm1_irq_depth++" not in off.group(1):
        bad("fm1_irq.h: fm1_irq_off does not count the nesting")
        ok = False
    # (FASE 2 2026-12-23) THE MASK COMES FIRST NOW, ON EVERY CALL. The old rule wanted cli only on the outermost
    # call, which left the counter's read-modify-write outside the mask: an interrupt that nested its own save between
    # the read and the write lost one update and the counter never reached zero. cli is one instruction and the line is
    # already masked, so paying it on every call is what makes the counter atomic.
    if off.group(1).find("cli") > off.group(1).find("fm1_irq_depth"):
        bad("fm1_irq.h: fm1_irq_off changes the counter before it masks")
        ok = False
    if "fm1_irq_depth--" not in on.group(1) or "sti" not in on.group(1):
        bad("fm1_irq.h: fm1_irq_on does not count down or does not enable")
        ok = False
    if "fm1_irq_save" not in irq or "fm1_irq_restore" not in irq:
        bad("fm1_irq.h: fm1_irq_save/fm1_irq_restore are gone (the pair a caller puts back what it found with)")
        ok = False
    # the update loader builds fm1_flash.h without the HAL: its own counter is allowed there and nowhere else
    if re.search(r"static uint8_t (?!fl_loader_depth;)\w*depth;", flash):
        bad("fm1_flash.h: a second depth counter is back; it cannot nest against fm1_irq_on()")
        ok = False
    if not re.search(r"static inline uint32_t irq_save\(void\)\s*\{\s*return fm1_irq_save\(\);", flash):
        bad("fm1_flash.h: irq_save no longer uses the HAL's counter")
        ok = False
    if not re.search(r"static inline void irq_restore\(uint32_t f\)\s*\{\s*fm1_irq_restore\(f\);", flash):
        bad("fm1_flash.h: irq_restore no longer uses the HAL's counter")
        ok = False
    for p in list(SRC.glob("*.c")) + list(SRC.glob("*.h")):
        t = p.read_text(encoding="utf-8", errors="replace")
        if "fm1_icfg_set(" in t:
            bad("%s: writes the icfg register itself (the third mask); use fm1_irq_save/fm1_irq_restore"
                % p.relative_to(ROOT).as_posix())
            ok = False
    return ok


# ---- 2. no early exit inside a section ----------------------------------------------------------------
def guard_pairs(text):
    """Yield (function name, index of off, index of the matching on, body lines) for every balanced pair."""
    for name, body in functions(text):
        lines = body.splitlines()
        offs = [k for k, l in enumerate(lines)
                if re.search(r"fm1_irq_off\(\)\s*;", l) and not l.strip().startswith(("*", "/*"))]
        ons = [k for k, l in enumerate(lines)
               if re.search(r"fm1_irq_on\(\)\s*;", l) and not l.strip().startswith(("*", "/*"))]
        if not offs:
            continue
        if len(offs) != len(ons):
            yield name, -1, -1, lines
            continue
        for a, b in zip(offs, ons):
            yield name, a, b, lines


def sections_closed(extra_texts=(), quiet=False):
    ok = True
    texts = [(p, p.read_text(encoding="utf-8", errors="replace"))
             for p in sorted(list(SRC.glob("*.c")) + list(SRC.glob("*.h")) + list(HAL.glob("*.h")))]
    texts += [(pathlib.Path("<sample>"), t) for t in extra_texts]
    # the HAL's own pair is where the mask is taken and given back; it is the mechanism, not a section
    mechanism = ("fm1_irq_off", "fm1_irq_on", "fm1_irq_save", "fm1_irq_restore")
    for path, text in texts:
        for name, a, b, lines in guard_pairs(text):
            if any(name.split("(")[0].endswith(m) or name.endswith(m + "()") for m in mechanism):
                continue
            where = path.as_posix() if not str(path).startswith("<") else str(path)
            if a < 0:
                if not quiet:
                    bad("%s: %s takes the mask %d time(s) and gives it back %d: use fm1_irq_save/fm1_irq_restore"
                    % (where, name, sum(1 for l in lines if "fm1_irq_off()" in l),
                       sum(1 for l in lines if "fm1_irq_on()" in l)))
                ok = False
                continue
            for k in range(a + 1, b):
                if re.search(r"\breturn\b|\bgoto\b", lines[k]):
                    if not quiet:
                        bad("%s: %s leaves ' %s ' inside its IRQ-off section (line %d): the mask stays held"
                            % (where, name, lines[k].strip()[:60], k + 1))
                    ok = False
    return ok


# ---- 3. the flash window refuses a busy core 1 ---------------------------------------------------------
def window_refuses_core1():
    flash = (HAL / "fm1_flash.h").read_text(encoding="utf-8", errors="replace")
    m = re.search(r"RAMFN int fl_enter\(fl_saved_t \*s\)\s*\{(.*?)\n\}", flash, re.S)
    if not m:
        bad("fm1_flash.h: fl_enter is gone; the XIP window cannot be checked")
        return False
    body = m.group(1)
    # (FASE 2/3 2026-12-27) the guard asks the mailbox's predicate: the raw pair stays apart for ever after a
    # given-up core and closed the flash window until power-off. fm1_mc_job_busy() starts with fm1_mc_on.
    job = body.find("fm1_mc_job_busy()")
    sfc = body.find("SFC_CON = 0")
    if job < 0:
        bad("fm1_flash.h: fl_enter turns XIP off without checking that core 1 is idle")
        return False
    if sfc < 0:
        bad("fm1_flash.h: fl_enter no longer clears SFC_CON; where did the window go?")
        return False
    if job > sfc:
        bad("fm1_flash.h: the core-1 check sits after SFC_CON = 0 (the window is already open)")
        return False
    if "-6" not in body.split("SFC_CON = 0")[0]:
        bad("fm1_flash.h: a busy core 1 does not fail the window (no distinct error; the operation would proceed)")
        return False
    mc = (HAL / "fm1_multicore.h").read_text(encoding="utf-8", errors="replace")
    if "#define FM1_MC_HDR 1" not in mc:
        bad("fm1_multicore.h: FM1_MC_HDR is not defined, so the flash window compiles without the mailbox")
        return False
    return True


# ---- 4. the half is acked before it is rendered --------------------------------------------------------
def half_acked_first():
    a = (SRC / "audio.c").read_text(encoding="utf-8", errors="replace")
    m = re.search(r"void fm1_alnk0_irq\(void\).*?\n\}", a, re.S)
    if not m:
        bad("audio.c: fm1_alnk0_irq is gone; the half's order cannot be read")
        return False
    body = m.group(0)
    ack = body.find("fm1_audio_ack_half()")
    render = body.find("audio_block(ob, CTL)")
    if ack < 0 or render < 0:
        bad("audio.c: the ack or the render is gone from the ISR")
        return False
    if ack > render:
        bad("audio.c: the half is acked after it is rendered (a late render loses the next half)")
        return False
    if "audio_lost++" not in body:
        bad("audio.c: the counter of lost halves is gone")
        return False
    if "felucca_dbg.late++" not in body:
        bad("audio.c: a DMA that moved on during the render is no longer counted")
        return False
    return True


# ---- 5. the mailbox keeps its lines and its fences -----------------------------------------------------
def mailbox_lines():
    mc = (HAL / "fm1_multicore.h").read_text(encoding="utf-8", errors="replace")
    ok = True
    if "uint32_t pad0[12];" not in mc or "uint32_t pad1[12];" not in mc:
        bad("fm1_multicore.h: the two cache-line paddings are gone; both cores would share a line")
        ok = False
    if "aligned(64)" not in mc:
        bad("fm1_multicore.h: the mailbox is no longer aligned to a cache line")
        ok = False
    loop = re.search(r"void __attribute__\(\(section\(\"\.c1_text\"\)[^\n]*\n\{\n(.*?)\n\}\n", mc, re.S)
    if not loop:
        bad("fm1_multicore.h: fm1_c1_main is gone or its shape changed")
        return False
    fences = loop.group(1).count("FM1_C1_SYNC()")
    if fences < 5:
        bad("fm1_multicore.h: fm1_c1_main has %d csync fences; a publish/consume without one reads a stale job"
            % fences)
        ok = False
    pub = re.search(r"static inline int fm1_mc_run\(void \(\*fn\)\(uint32_t\), uint32_t arg\)\s*\{(.*?)\n\}",
                    mc, re.S)
    if not pub or pub.group(1).count("FM1_C1_SYNC()") < 2:
        bad("fm1_multicore.h: fm1_mc_run publishes the job without both fences")
        ok = False
    if "fm1_mc_box.check = FM1_C1_CHECK(fn, arg, job);" not in mc:
        bad("fm1_multicore.h: the job's check word is gone (the units that read a word wrong would run it)")
        ok = False
    return ok


# ---- self-checks ---------------------------------------------------------------------------------------
def self_checks():
    ok = True
    sample = ("static void g(void)\n{\n    fm1_irq_off();\n    if (x)\n        return;\n    fm1_irq_on();\n}\n")
    if sections_closed((sample,), quiet=True):
        bad("self-check: a return inside an IRQ-off section passed")
        ok = False
    sample2 = ("static void h(void)\n{\n    fm1_irq_off();\n    fm1_irq_off();\n    fm1_irq_on();\n}\n")
    if sections_closed((sample2,), quiet=True):
        bad("self-check: an unbalanced guard passed")
        ok = False
    return ok


def counter_is_race_safe():
    """(FASE 2 2026-12-23) THE COUNTER ITSELF, NOT JUST ITS BALANCE. The test above proves that off/on pairs close;
    this one proves the counter survives the two ways it used to break: a stale copy (not volatile), a lost update
    (a read-modify-write outside the mask), and a wrap at 255 that re-enables interrupts inside a section."""
    src = (HAL / "fm1_irq.h").read_text(encoding="utf-8")
    ok = True
    if not re.search(r"(?:static\s+)?volatile uint8_t fm1_irq_depth[^;]*;", src):
        bad("the depth counter is not volatile: a later test of it can read a stale copy")
        ok = False
    off, on = src[src.find("fm1_irq_off(void)"):], src[src.find("fm1_irq_on(void)"):]
    off, on = off[:off.find("}")], on[:on.find("}")]
    for name, body in (("off", off), ("on", on)):
        if body.find("cli") < 0 or body.find("cli") > body.find("fm1_irq_depth"):
            bad("fm1_irq_%s changes the counter before it masks" % name)
            ok = False
    if "if (fm1_irq_depth < 255u)" not in off:
        bad("the increment can wrap at 255 and re-enable interrupts inside a section")
        ok = False
    save = src[src.find("fm1_irq_save(void)"):]
    if save.find("cli") < 0 or save.find("cli") > save.find("d = fm1_irq_depth;"):
        bad("fm1_irq_save reads the counter outside the mask")
        ok = False
    # (FASE 2/3 2026-12-29) restore releases its own level; it never assigns the handle, so it can neither raise the
    # count nor enable interrupts early with a stale one. tests/irq_restore_test.py runs the three cases.
    rsrc = src[src.find("fm1_irq_restore(uint32_t d)"):]
    rbody = rsrc[:rsrc.find(chr(10) + "}")]
    rbody = restore_body(src, rbody)
    if "fm1_irq_depth--;" not in rbody or "fm1_irq_depth =" in rbody:
        bad("fm1_irq_restore assigns the saved handle instead of releasing one level")
        ok = False
    return ok


def fault_pins_the_mask():
    """(FASE 3/10 2026-12-25) `cli` IN THE HANDLER IS NOT A CRITICAL SECTION.
    The tree's mask is a counter: `fm1_irq_save` reads it and `fm1_irq_restore(0)` runs `sti`. A fault taken from
    normal code finds the counter at 0, so a flash read inside the capture (or any other save/restore pair) re-enabled
    interrupts with the record half written -- the audio ISR, TIMER5 and a second fault inside the handler, with no
    page drawn yet. The handler must pin the counter at its top before the first call out, and the pair saturates there
    so nothing can bring interrupts back while the record is being written."""
    irq = (HAL / "fm1_irq.h").read_text(encoding="utf-8", errors="replace")
    start = irq.find("FM1_RAMFAULT void fm1_fault_c")
    if start < 0:
        bad("fm1_irq.h: fm1_fault_c is gone; the mask in the handler cannot be read")
        return False
    body = irq[start:]
    body = body[:body.find("static void fm1_fault_tail")]
    cli = body.find('__asm__ volatile("cli"')
    pin = body.find("fm1_irq_depth = 255u;")
    call = body.find("fm1_fault_tail(f);")
    ok = True
    if pin < 0:
        bad("fm1_irq.h: the handler does not pin the mask counter: a save/restore inside the capture runs sti")
        ok = False
    elif cli < 0 or pin < cli or (call >= 0 and pin > call):
        bad("fm1_irq.h: the mask is pinned outside the handler's masked block (cli .. first call out)")
        ok = False
    rsrc = irq[irq.find("fm1_irq_restore(uint32_t d)"):]
    if "fm1_irq_depth--;" not in restore_body(irq, rsrc[:rsrc.find(chr(10) + "}")]):
        bad("fm1_irq.h: fm1_irq_restore no longer releases a level, so the pinned 255 would not survive")
        ok = False
    if "if (fm1_irq_depth < 255u)" not in irq:
        bad("fm1_irq.h: fm1_irq_save no longer saturates at 255, so the pin can be counted past the top")
        ok = False
    return ok


def main():
    ok = [sections_closed(), one_counter(), window_refuses_core1(), half_acked_first(), mailbox_lines()]
    ok.append(counter_is_race_safe())
    ok.append(fault_pins_the_mask())
    ok.append(self_checks())
    if not all(ok):
        print("irq guard: FAIL (%d)" % len(fails))
        return 1
    print("irq guard: ok (one counted mask, no early exit, the window refuses a busy core 1, "
          "the half acked first, the mailbox fenced, the counter race-safe, the handler's mask pinned)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
