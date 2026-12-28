#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""FASE 9/10 stability contracts that cannot run on the host without the AC791N.

Reads the source and checks the fixes that prevent lost crash evidence:
- a fault while drawing the report keeps the first record, marks nested and stops (no fall-through);
- the report records the packed diagnostics without growing fm1_crash_t / NOINIT;
- the user stack is painted whole, because boot runs on the supervisor stack;
- the watchdog boot record carries stack high-water and watchdog diagnostics;
- the crash line drawer is not self-recursive and the page has a bounded number of rows.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def read(rel):
    return (ROOT / rel).read_text(errors="ignore")


def main():
    bad = 0
    irq = read("firmware/hal/fm1_irq.h")
    stack = read("firmware/hal/fm1_stack.h")
    main_c = read("firmware/src/main.c")
    crash_c = read("firmware/src/ui_dxb_crash.c")
    info = read("firmware/src/crash_info.h")
    crash_h = read("firmware/hal/fm1_crash.h")

    # Nested fault must not fall through to overwrite the first record. (v3.5.12) the guard is
    # fm1_crash_take(), portable, so tests/crash_record_test.c runs the policy; here the block is still checked
    # to stay before the record and to stop with a reset.
    m = re.search(r"if\s*\(fm1_crash_take\(\)\)\s*\{(.*?)\n    \}", irq, re.S)
    if not m:
        print("crash stability: nested-fault block not found (is the guard still fm1_crash_take()?)")
        return 1
    block = m.group(1)
    if not re.search(r"fm1_crash_take\(void\)\s*\{\s*if \(fm1_crash_in_fault\)", crash_h):
        print("crash stability: fm1_crash_take() no longer reads the flag first")
        bad += 1
    if "fm1_crash_release()" not in irq:
        print("crash stability: the core-1 path does not release the guard")
        bad += 1
    if "static volatile uint32_t in_fault" in irq:
        print("crash stability: the guard is a local again, so the host cannot run it")
        bad += 1
    if "fm1_crash.magic" in block:
        print("crash stability: nested block still rewrites the record magic")
        bad += 1
    if "for (;;)" not in block or "0x10000u" not in block:
        print("crash stability: nested block does not request reset and stop")
        bad += 1
    if "fm1_crash.icfg = fm1_dbg_pack()" not in irq:
        print("crash stability: fault record does not pack the diagnostics")
        bad += 1

    # Record is 25 words / 100 B (NOINIT is exact; the graph breadcrumb added one, `usp` the other: the interrupted
    # user SP, which is the word the two #113 captures needed and the handler's frame base is not); the packed
    # fields decode in crash_info.h.
    if "uint32_t magic, count, vec, pc, rets, emu, dbg, sp, psr, icfg, uptime_ms;" not in crash_h:
        print("crash stability: crash record fields changed shape; check NOINIT")
        bad += 1
    # (FASE 1b 2026-12-23) THE PAGE PRINTS THE INTERRUPTED SP AND THE FLAG ASKS THE USER WINDOW. The old check asked
    # the supervisor window about the handler's own frame base, which is _sstack_top - 4 by construction, so it was
    # true for every capture and taught nothing.
    if "fm1_crash.usp = f[22];" not in irq:
        print("crash stability: the fault record no longer keeps the interrupted user SP")
        bad += 1
    if "if (fm1_crash.usp < FM1_USTACK_LO || fm1_crash.usp > FM1_USTACK_TOP)" not in irq:
        print("crash stability: the stack-lost flag is not measured against the user stack window")
        bad += 1
    if 'af(b, "SP   ", c->usp, CR_HEX);' not in read("firmware/src/ui_dxb_crash.c"):
        print("crash stability: the page prints the handler's SP instead of the interrupted one")
        bad += 1
    for name in ("cr_pack", "cr_ic_eng", "cr_ic_c1", "cr_ic_wdt", "cr_ic_lost", "cr_ic_peak", "cr_ic_in"):
        if name not in info:
            print("crash stability: missing %s" % name)
            bad += 1

    # User stack painted whole; supervisor keeps the margin.
    if "*ub = uhi;" not in stack or "fm1_stk_plan" not in stack:
        print("crash stability: user stack is not painted whole")
        bad += 1

    # Watchdog record carries stack high-water and watchdog control.
    # (FASE 1/7 2026-12-26) THE SPELLING FOLLOWED THE RECORD. FASE 6/6 fills the hang record IN PLACE (`fm1_crash_t
    # *const h = &fm1_crash;`), so the four checks below used to fail on `h.` against a source that says `h->`: the
    # fact is the same store into the same field, and the host suite was red on it. Both spellings count here so the
    # next move of the record does not turn a green fact red.
    if not re.search(r"h(?:->|\.)stk_used = fm1_top_stack_used\(\);", main_c):
        print("crash stability: watchdog record lacks stk_used")
        bad += 1
    # (FASE 1/3 P0 2026-12-27) the wdt byte is still written at icfg[8..15]; the same store now ORs the replaced
    # record's EMU into icfg[16..23] (the hang's own word for the record it overwrote), so the fact checked is the
    # shift and the mask, and the new word has its own check below.
    if not re.search(r"h(?:->|\.)icfg = \(?\(uint32_t\)\(fm1_boot\.wdt_con & 255u\) << 8\)?", main_c):
        print("crash stability: watchdog record lacks wdt diagnostics")
        bad += 1
    if not re.search(r"h(?:->|\.)icfg = .*\| \(pe << 16\)", main_c):
        print("crash stability: the watchdog record no longer keeps the replaced record's EMU")
        bad += 1
    if not re.search(r"h(?:->|\.)early = pv;", main_c) or not re.search(r"h(?:->|\.)gx = pd;", main_c):
        print("crash stability: the watchdog record no longer keeps the replaced record's VEC and DBG")
        bad += 1

    # The report stays one page with a bounded set of crl rows and no self-call.
    if re.search(r"static void crl\([^)]*\)\s*\{\s*crl\(", crash_c, re.S):
        print("crash stability: crl recurses")
        bad += 1
    body = re.search(r"static void crash_page\(.*?\n\}", crash_c, re.S)
    # (2026-12-22) the row writer advances y itself, so the call reads `crl(b, &y)`. Both spellings count: the bound
    # is about how many rows the page can carry, not about how the step is written.
    # (v3.5.45) the row writer keeps the cursor itself: the call is `crl(b)` and the step is inside it, which is what
    # removed nine argument moves and ten `y += 18u` from the tightest page. All three spellings count.
    rows = len(re.findall(r"crl\(b(?:, &?y)?\)", body.group(0))) if body else 0
    if rows < 7 or rows > 12:
        print("crash stability: crash_page row count %d outside 7..12" % rows)
        bad += 1

    # (FASE 6/10 2026-12-25) THE PAGE KEEPS ITS MARGIN. Every row of the red screen was drawn at x = 0 and 240 wide, so
    # the first letter of every line sat on the panel's first pixel column -- against the bezel, on the one screen the
    # owner photographs to send in -- while its own title was centred on the full width. This is the measured defect
    # that fix closed, so it is checked here and not left to the eye: the row writer starts inside the panel and the
    # box it draws stays inside 240. A row drawn at the edge, or wider than the panel, fails.
    mrow = re.search(r"static void crl\(char \*b\)\s*\{\s*draw_text_line\(([^,]+), cr_y, ([^,]+),", crash_c, re.S)
    if not mrow:
        print("crash stability: crl() no longer draws through draw_text_line(x, cr_y, w, ...)")
        bad += 1
    else:
        mx, mw = mrow.group(1).strip(), mrow.group(2).strip()
        vals = {}
        for nm in ("CR_MX", "CR_MW"):
            mdef = re.search(r"#define %s (\d+)u" % nm, crash_c)
            vals[nm] = int(mdef.group(1)) if mdef else None
        mxv = vals["CR_MX"] if mx == "CR_MX" else (int(mx.rstrip("u")) if mx.rstrip("u").isdigit() else None)
        mwv = vals["CR_MW"] if mw == "CR_MW" else (int(mw.rstrip("u")) if mw.rstrip("u").isdigit() else None)
        if mxv is None or mwv is None:
            print("crash stability: crl()'s margin (%s) or width (%s) is not a number" % (mx, mw))
            bad += 1
        elif mxv < 0 or mxv + mwv > 240:
            # (FASE 8/10 2026-12-25) THE MARGIN IS NOT PAID YET, so the floor here is the panel's edge and not the
            # 4 px it should be. The measured reason is in ui_dxb_crash.c: with the rows 5 px in, the target build put
            # `graph (the pages)` 10 B and `ui (the rest)` 4 B over their caps. This test keeps what is true today (no
            # row may start off the panel or run past it); when the module split pays those bytes, the floor goes to 4.
            print("crash stability: the crash rows start at %d or end at %d (must stay inside the panel)" % (mxv, mxv + mwv))
            bad += 1

    # (v3.5.18) NO PAGE INDEX REACHES PAGES[] UNBOUNDED. ui.page and ui.fam_last[] index a 92-entry table; a value
    # left by an older build with more pages read past it, and that fault has no red screen: the address is in
    # neither XIP nor the recorded stacks. Both reads must pass through page_ok().
    ui_c = read("firmware/src/ui.c")
    if "static uint32_t page_ok(uint32_t i) { return i < NPAGES ? i : 0u; }" not in ui_c:
        print("crash stability: page_ok() is gone: a page index can reach PAGES[] unbounded")
        bad += 1
    if not re.search(r"static const page_t \*cur_page\(void\)\s*\{\s*return page_over \? page_over : &PAGES\[page_ok\(ui\.page\)\]",
                     ui_c):
        print("crash stability: cur_page() indexes PAGES[ui.page] without page_ok()")
        bad += 1
    if not re.search(r"uint32_t last = page_ok\(ui\.fam_last\[fam\]\);", ui_c):
        print("crash stability: open_family() reads PAGES[ui.fam_last[fam]] without page_ok()")
        bad += 1

    # (v3.5.18) A STAGED SONG ROW IS BOUNDED TOO. Deleting the row that is staged a bar ahead shrinks the count under
    # it; chain_apply() must clamp instead of reading chain.config.row[] past its end.
    play_c = read("firmware/src/song_play.c")
    if "sec_stage.row < chain.config.count ? sec_stage.row : 0u" not in play_c:
        print("crash stability: chain_apply() indexes chain.config.row[] without bounding the staged row")
        bad += 1

    # (v3.5.18) THE IDLE LOOP NAMES ITS STEP. The owner's report is a reset at random moments with no note playing;
    # the record said 1, 2 or 9 for a whole frame, so a fault in the flash read and one in ui_draw were the same
    # number. Each step must set its code, and crash_info.h must name it, or the screen goes back to a number.
    main_c = read("firmware/src/main.c")
    for code, why in (("1", "input"), ("2", "the queued saves"), ("3", "the song pollers and the bank refresh"),
                      ("5", "the draw"), ("9", "the idle wait")):
        if ("felucca_dbg.stage = %s;" % code) not in main_c:
            print("crash stability: the idle loop lost its stage %s (%s): a fault there names no step" % (code, why))
            bad += 1
    # (v3.5.18) THE IDLE WAIT HAS A CEILING. It leaves only when fm1_ms moves; a lost millisecond interrupt leaves the
    # loop spinning until the watchdog resets the unit, with no red screen to explain it. A million spins without the
    # clock moving must break out and name the step.
    if "while (fm1_ms - m < 15u && ++spins < 1000000u) {" not in main_c:
        print("crash stability: the idle wait has no ceiling: a stopped ms clock hangs the loop until the watchdog")
        bad += 1
    if "felucca_dbg.stage = 10" not in main_c:
        print("crash stability: the idle wait breaks out without naming the stall")
        bad += 1

    flash_h = read("firmware/hal/fm1_flash.h")
    info_c = read("firmware/src/crash_info.h")
    for name in ("INPUT", "SAVE", "SONG", "FLASH", "DRAW", "WAIT", "STALL"):
        if ('"%s"' % name) not in info_c:
            print("crash stability: cr_stage_name() lost %s: the screen cannot name that step" % name)
            bad += 1
    page_c = read("firmware/src/ui_dxb_crash.c")

    if "cr_stage_name(c->stage)" not in page_c:
        print("crash stability: the red screen prints the stage as a number again")
        bad += 1

    # (v3.5.18) A HANG SAYS WHO STOPPED. The loop beats once per iteration and the boot keeps the audio's halves found
    # at the reset; without both, a watchdog record cannot say whether the main loop died with the audio alive.
    if "felucca_dbg.loop_halves = felucca_dbg.halves;" not in main_c:
        print("crash stability: the main loop has no heartbeat: a watchdog hang cannot say what stopped")
        bad += 1
    if not re.search(r"h(?:->|\.)etm\[0\] = felucca_dbg\.loop_ms;", main_c):
        print("crash stability: the hang record does not carry the two heartbeats: who stopped is lost")
        bad += 1
    if "cr_hang_audio_after" not in info_c:
        print("crash stability: crash_info.h lost cr_hang_audio_after")
        bad += 1
    if "cr_hang_audio_after(c->etm[1], c->etm[2])" not in page_c and             "cr_hang_audio_kept(c->etm[1], c->etm[2])" not in page_c:
        print("crash stability: the red screen stopped printing who stopped on a hang")
        bad += 1
    # (FASE CRASH 2/2 2026-12-24) AND IT SAYS WHETHER THE AUDIO STOPPED WITH THE LOOP. The unit's capture read AUD+3
    # -- two milliseconds -- and the page left it as "the audio outlived the loop". The threshold is the record's, the
    # page reads it, and a watchdog is never named as a vector.
    if "cr_hang_audio_kept" not in info_c or "CR_HANG_AUDIO_TOGETHER" not in info_c:
        print("crash stability: a hang no longer separates 'the audio stopped with the loop' from 'it outlived it'")
        bad += 1
    if "TOGETHER" not in page_c:
        print("crash stability: the red screen does not say the audio stopped together with the loop")
        bad += 1
    # (FASE CRASH 3/3 2026-12-24) THE TWO MARKS THAT SEPARATE THE FAMILIES: both bits raised by a flash entry point
    # and lowered when it returns, copied into the record at boot, and printed by the page only when set.
    if "FM1_CR_INFLASH" not in crash_h or "FM1_CR_IROFF" not in crash_h:
        print("crash stability: the flash-window / masked marks are gone from fm1_crash.h")
        bad += 1
    if "fm1_cr_marks = 0;" not in main_c or "fm1_cr_marks & FM1_CR_MARKS" not in main_c:
        print("crash stability: the boot no longer takes the marks before it clears them")
        bad += 1
    # (FASE 1/3 2026-12-24) TWO DEFECTS THE UNIT'S OWN TWO CLASSES OF RESET NEED FIXED, PINNED HERE.
    # (a) A hang that copied the record's count was the previous incident: two hangs in a row shared the page's ID and
    #     the boot's `count != crash_seen` said "already shown". The hang record now takes the next number.
    # (FASE 1/7 2026-12-26) `h->count = fm1_cr_prev[0] + 1u;` is the same fact as the two spellings below: the number
    # comes from the record this one replaces, taken before the record is zeroed, plus one.
    _count_next = [r"h(?:->|\.)count = \(ok \? fm1_crash\.count : 0u\) \+ 1u;",
                   r"h(?:->|\.)count = \(fm1_crash\.magic == FM1_CRASH_MAGIC \? fm1_crash\.count : 0u\) \+ 1u;",
                   r"h(?:->|\.)count = fm1_cr_prev\[0\] \+ 1u;"]
    if not any(re.search(p, main_c) for p in _count_next):
        print("crash stability: a hang reuses the last record's count again (two hangs share one incident)")
        bad += 1
    if re.search(r"h(?:->|\.)count = fm1_crash\.magic == FM1_CRASH_MAGIC \? fm1_crash\.count : 0u;", main_c):
        print("crash stability: the hang record copies the count again")
        bad += 1
    # (b) The marks were stamped only after a SOFT reset, so a run that died with the flash window open and came back
    #     with any other cause (a supply glitch that keeps RAM) lost them in the boot that found them. A record whose
    #     magic survived is the previous run's, whatever ended it.
    if "if ((fm1_boot.p3_rst & CR_RST_SOFT) && fm1_crash.magic == FM1_CRASH_MAGIC)" in main_c:
        print("crash stability: the marks are stamped only after a SOFT reset again")
        bad += 1
    if "if (fm1_crash.magic == FM1_CRASH_MAGIC)\n        fm1_crash.nested |= cr_marks;" not in main_c:
        print("crash stability: the boot does not stamp the marks into a record that survived")
        bad += 1
    # (FASE 2/2 2026-12-24) THE BREADCRUMB ACCESSORS LIVE WITH THE SCREEN. They sat in main.c and were charged to
    # `core + unattributed`, the module that was 10 B over its cap; ui_dxb_crash.c reads felucca_dbg (audio.c, included
    # earlier in the unity build) and the record (hal/fm1_irq.h) calls them from anywhere. If one goes back to main.c the
    # caboose starts growing again without a measurement, so the move is pinned here.
    for fn in ("fm1_dbg_stage", "fm1_dbg_page", "fm1_dbg_home", "fm1_dbg_gx", "fm1_dbg_gx_set"):
        if "%s(void)" % fn not in crash_c and "%s(uint32_t v)" % fn not in crash_c:
            print("crash stability: %s is not defined in ui_dxb_crash.c (the breadcrumb accessors live there)" % fn)
            bad += 1
        if "%s(void)" % fn in main_c or "%s(uint32_t v)" % fn in main_c:
            print("crash stability: %s came back to main.c (core + unattributed was over its cap)" % fn)
            bad += 1
    # (FASE CRASH 4/1 2026-12-24) THE WINDOW'S MARK LIVES IN THE WINDOW. It was raised and lowered in the three
    # entry points, which is four stores each, three copies, and a nesting bug: FL_MARK_OFF cleared the bit even when
    # the call had not raised it. XIP goes off at `SFC_CON = 0` in fl_enter and comes back at `SFC_CON = s->sfc_con`
    # in fl_exit, so the raise is there and the lower is the caller's own restore of the byte it found.
    if "fm1_cr_marks |= (uint8_t)FM1_CR_INFLASH;" not in flash_h:
        print("crash stability: the window no longer says it is open")
        bad += 1
    if "FL_MARK_ON(FM1_CR_INFLASH)" in flash_h:
        print("crash stability: a caller raises the window's mark again")
        bad += 1
    for call in ("fl_erase4k", "fl_read", "fl_write"):
        # the signature is not always `static int`: fl_read is always_inline now, so the name and its first
        # argument are what this looks for, and the body starts at the brace that follows.
        i = flash_h.find(" " + call + "(uint32_t off")
        body = flash_h[i:i + 900] if i >= 0 else ""
        if "uint8_t m0 = fm1_cr_marks;" not in body or "fm1_cr_marks = m0;" not in body:
            print("crash stability: %s does not put back the marks it found" % call)
            bad += 1
        if "FL_MARK_ON(FM1_CR_IROFF)" not in body:
            print("crash stability: %s does not say the interrupts were masked" % call)
            bad += 1
    if "/XIP" not in page_c or "FM1_CR_INFLASH" not in page_c:
        print("crash stability: the red screen does not mark the family on the ID row")
        bad += 1
    # (FASE 5/5 2026-12-28) the family word now rides the SP row, next to the /IRQ mark the ID row keeps
    if "cr_family(c)" not in page_c or "MASCARA" not in page_c or "CHIP DETENIDO" not in page_c:
        print("crash stability: the red screen no longer prints the family cr_family() names")
        bad += 1
    if 'case 0xFFFFFFFFu: return "NO VECTOR";' not in info_c:
        print("crash stability: a watchdog reset is named as a vector again")
        bad += 1
    # (FASE CRASH 3 2026-12-24) THE ROW SHOWS THE WORD THE RECORD HOLDS. It printed `vec & 0xFF`, so the hang record
    # drew `VEC 000000FF` -- a vector that does not exist -- next to the name that says there was none. The name and the
    # number have to agree, and the number is the evidence: it is printed whole.
    if 'af(b, "VEC ", c->vec, CR_HEX)' not in page_c:
        print("crash stability: the VEC row no longer prints the record's own vector word")
        bad += 1
    if 'af(b, "VEC ", c->vec & 0xFFu' in page_c:
        print("crash stability: the VEC row cuts the vector to eight bits again")
        bad += 1

    # (v3.5.18) A RESTORED SONG IS CHECKED BEFORE IT BECOMES THE LIVE ONE. editor_backup.c copied song_idx.rows[cur]
    # straight from the wire; a count past CHAIN_ROWS then had every loop read -- and gen.c write -- past row[].
    bk = read("firmware/src/editor_backup.c")
    if "uint32_t i, ok = c->count <= CHAIN_ROWS;" not in bk:
        print("crash stability: a restored song reaches chain_config without its count checked")
        bad += 1
    if "memset(&chain_config, 0, sizeof chain_config)" not in bk:
        print("crash stability: a rejected restored song is not replaced by an empty one")
        bad += 1

    # (v3.5.19) A DECORATIVE RULE STAYS INSIDE THE PLATE IT BELONGS TO. pg_head's rule was 228 px wide from
    # PANEL_X0 + 2 (the plate is PANEL_W = 220), so its right end fell outside the clip and read as cut. The width
    # comes from PANEL_W now, and a literal wider than the plate fails here.
    deco = read("firmware/src/deco.c")
    if "ux_gradbar(PANEL_X0 + 2, 17, PANEL_W - 4, 1," not in deco:
        print("crash stability: the title's rule is not the plate's width")
        bad += 1

    # (v3.5.19) A FLASH WAIT IS BOUNDED, OR A STUCK BUS IS A HANG. fl_spi_wait() is the one the loader and every
    # program/erase pass through; an unbounded `while (!(SPI0_CON & 0x8000u))` there spins with interrupts off and the
    # watchdog resets in the middle of a write, where no crash screen can run (its code is in XIP, which is off).
    fl = read("firmware/hal/fm1_flash.h")
    if "uint32_t n = 50000u;" not in fl or "if (--n == 0) break;" not in fl:
        print("crash stability: the SPI wait has no bound: a stuck bus would hang the unit")
        bad += 1
    # (v3.5.19) THE BANK'S NAMES DO NOT RE-READ THE FLASH ON A FORCED FRAME. ui.force is set by every detent and every
    # preset load; keying the 500 ms cache on it put four project reads (XIP off) per frame while the owner played.
    gr = read("firmware/src/ui_graph.c")
    if "!ui.force && fm1_ms - graph_pname_ms < 500u" in gr:
        print("crash stability: graph_bank_refresh() reads the flash on every forced frame")
        bad += 1

    # (FASE 1 2026-12-22) EL REGISTRO NO LLAMA A LA IMAGEN CON LA FLASH APAGADA. El unico call out del bloque de RAM es
    # fm1_fault_tail(), que vive en XIP: una excepcion tomada mientras el driver SPI tiene XIP apagado (SFC_CON en cero) o
    # el chip ocupado (bit 31) saltaba a esa direccion y no volvia, sin pedir el reset del nucleo. La condicion tiene que
    # estar en la misma sentencia que la llamada (un load de I/O, no una funcion) y la peticion de reset tiene que existir
    # despues, compartida con el camino de la falla que no puede informar.
    ir = read("firmware/hal/fm1_irq.h")
    gq = ir.find("if ((int32_t)FM1_SFC_CON_R > 0)")
    tq = ir.find("fm1_fault_tail(f);")
    if gq < 0 or tq < gq:
        print("crash stability: the fault record calls into XIP without asking the flash first")
        bad += 1
    if ir.find("0x10000u |= 1u << 4", tq) < 0:
        print("crash stability: a fault with the flash off does not ask for the core reset")
        bad += 1

    # (FASE 3 2026-12-22) UNA ENTRADA AL FLASH CON XIP APAGADO ENMASCARA LAS INTERRUPCIONES. Ese es el mecanismo de
    # `isr_timer5+2`: TIMER5 dispara dentro de una lectura cuyo SFC_CON esta en cero, el vector busca su primera
    # instruccion en una flash que no se esta sirviendo y la excepcion cae en el prologo del ISR. Cada llamada a un
    # lector que corre desde .ram_text con XIP apagado tiene que estar entre irq_save/irq_restore.
    import glob as _glob
    import re as _re
    for fn in _glob.glob("firmware/**/*.c", recursive=True) + _glob.glob("firmware/**/*.h", recursive=True):
        src = read(fn)
        for mt in _re.finditer(r"(fl_jedec_ram|fl_read_ram|fl_write_ram)\s*\)", src):
            head = src[max(0, mt.start() - 1200):mt.start()]
            fnm = head.split("static ")[-1]
            # la unica excepcion probada: flash_identify() corre desde persist_boot(), antes de timer5_start(), asi que
            # no hay ISR que pueda anidarse en su ventana
            if "irq_save" not in fnm and "flash_identify" not in fnm:
                print("crash stability: %s calls a RAM flash reader with XIP off and no irq_save" % fn)
                bad += 1
                break

    # (FASE 3 2026-12-22) LAS DOS VENTANAS DE STACK, EN UN SOLO LUGAR. El tail lee FM1_USTACK_* y FM1_SSTACK_* como
    # numeros (cuatro inmediatos de seis bytes menos); app.ld sigue siendo quien las coloca, asi que este chequeo falla
    # si los dos dejan de coincidir -- ningun valor se inventa y ningun informe puede desviarse en silencio.
    ld = read("firmware/app.ld")
    for nm, val in (("_ustack_lo", "0x01C76900"), ("_ustack_top", "0x01C7A000"),
                    ("_sstack_lo", "0x01C7A100"), ("_sstack_top", "0x01C7BF80")):
        if nm + " = " + val not in ld:
            print("crash stability: app.ld no longer places %s at %s" % (nm, val))
            bad += 1
    # (v3.5.99, P0 2026-12-27) THE STACK'S TOP LEAVES NOINIT OUT OF ITS REACH. The unit's capture shows a supervisor
    # SP 108 B above the top, which put the handler's frame over fm1_crash (NOINIT starts at 0x01C7C000). The link's
    # own ASSERT is the rule; this check says the two numbers it compares are still the ones the tree documents.
    if "ORIGIN(NOINIT) - _sstack_top >= 0x80" not in ld:
        print("crash stability: app.ld no longer keeps a guard band between the supervisor stack and NOINIT")
        bad += 1
    irq0 = read("firmware/hal/fm1_irq.h")
    if "#define FM1_SSTACK_TOP 0x01C7BF80u" not in irq0:
        print("crash stability: FM1_SSTACK_TOP and app.ld no longer name the same supervisor top")
        bad += 1

    # (FASE 1 2026-12-23) EL DIAGNOSTICO NO SE APAGA SOLO. Cinco invariantes del camino de captura, en el fuente porque
    # el host no ejecuta main.c ni el bloque de RAM. Cada una cierra un caso que el dueno reporto como reinicio mudo.
    main_c = read("firmware/src/main.c")
    irq = read("firmware/hal/fm1_irq.h")
    page_c = read("firmware/src/ui_dxb_crash.c")

    # 1. el boot NO puede filtrar por `early`: ese contador ya vale 1 en el PRIMER crash temprano y su pagina se perdia.
    if _re.search(r"!fm1_crash\.early", main_c):
        print("crash stability: main.c gates the report on early again (a first early crash goes silent)")
        bad += 1
    # 2. la decision es una funcion pura y testeable, y el boot la llama.
    if "cr_boot_show(&fm1_crash" not in main_c:
        print("crash stability: main.c does not ask cr_boot_show for the report")
        bad += 1
    # (FASE 5/10 2026-12-25) ONE RULE FOR BOTH PAGES. main.c used to draw the hang page from `p3_rst & WDT` and
    # `vec == 0xFFFFFFFF`, with no magic and no incident number: a cold .noinit drew a hang with no incident and a boot
    # loop redrew it. cr_boot_show() answers for both kinds now, and main.c keeps the two things it must still do --
    # count the boot loop's pages and feed the watchdog only when the previous frame did not stall.
    if "crash_rounds++" not in main_c or "crash_rounds = 0u" not in main_c:
        print("crash stability: the boot-loop guard is gone from main.c")
        bad += 1
    if "fm1_crash_log[0].vec == 0xFFFFFFFFu" in main_c:
        print("crash stability: main.c draws the hang page from the vector alone again (no magic, no incident)")
        bad += 1
    if "if (c->vec == 0xFFFFFFFFu) return 0u;" in read("firmware/src/crash_info.h"):
        print("crash stability: cr_boot_show excludes hang records again, so a hang has no rule that reads its magic")
        bad += 1
    # (FASE 10b 2026-12-25) FOUR RESETS, NOT ONE. main.c wrote the ambient record for the watchdog bit alone, so a rail
    # that dipped (P3_RST VDDIO, VCM) or the core's 1.2 V sagging reset the unit and left no record, no page and no
    # word: the owner saw a unit that restarted by itself and said nothing. The condition asks for the mask now, the
    # mask is the four bits, and the page names the reset that happened for any of them but the watchdog. The tests
    # that read the words are tests/crash_reset_test.c (the boot's rule, the page drawn, the CAUSE row), on the host
    # and with the record the boot really writes; this guard keeps the boot's own source from going back to one bit.
    if "fm1_boot.p3_rst & CR_RST_AMBIENT" not in main_c:
        print("crash stability: the boot writes an ambient record for the watchdog alone again "
              "(a supply or 1V2 reset leaves no record)")
        bad += 1
    # (2026-12-26) THE ONE PLACE THAT MAY TEST THE WATCHDOG BIT ALONE IS THE GUARD'S ARMING, and that is a different
    # question from the record: the record answers "this reset happened" (any of the four bits), the guard answers "this
    # boot failed because of the firmware" (the hang, and the fault path). A rail is recorded and NOT counted, because
    # counting it takes a healthy unit to UBOOT -- a dark screen -- after two supply glitches. So: an arm on the WDT bit
    # is required, an arm on the whole ambient set is forbidden, and any other single-bit test is still a defect.
    _wdt_arms = len(_re.findall(r"p3_rst & CR_RST_WDT\b", main_c))
    _wdt_expected = 1          # the guard's arming line, and nothing else
    if _wdt_arms > _wdt_expected and not _re.search(r"if \(fm1_boot\.p3_rst & CR_RST_WDT\)", main_c):
        print("crash stability: main.c tests the watchdog bit by itself outside the guard's arming line")
        bad += 1
    if _wdt_arms > _wdt_expected:
        _others = [m for m in _re.finditer(r".*p3_rst & CR_RST_WDT\b.*", main_c) if "bootguard.pending" not in m.group(0) \
                   and "if (fm1_boot.p3_rst & CR_RST_WDT)" not in m.group(0)]
        if _others:
            print("crash stability: a watchdog-bit test outside the guard's arming line (the record must ask for "
                  "CR_RST_AMBIENT)")
            bad += 1
    _info = read("firmware/src/crash_info.h")
    _mask = _re.search(r"#define CR_RST_AMBIENT \(([^)]*)\)", _info)
    if not _mask:
        print("crash stability: CR_RST_AMBIENT is gone from crash_info.h (the page and the boot no longer agree)")
        bad += 1
    else:
        for _bit in ("CR_RST_WDT", "CR_RST_VDDIO", "CR_RST_VCM", "CR_RST_1V2"):
            if _bit not in _mask.group(1):
                print("crash stability: CR_RST_AMBIENT lost %s, so that reset writes no record" % _bit)
                bad += 1
        _extra = [_n for _n in ("CR_RST_POWER", "CR_RST_LONG", "CR_RST_SOFT") if _n in _mask.group(1)]
        if _extra:
            print("crash stability: CR_RST_AMBIENT includes %s, which is somebody asking for a restart"
                  % ", ".join(_extra))
            bad += 1
    # (FASE 10b, and since FASE 3/3 2026-12-25 the row names the stop) THE PAGE STILL ASKS FOR THE RESET'S NAME ONCE:
    # a second out-of-line copy cost 90 B and put core + unattributed 70 over (measured on 86e8b188). The CAUSE row
    # prints the stop for a supply reset and the record's kind for a fault and for the watchdog, with the one name the
    # ID row also prints; the bytes that row needed are declared in tests/module_budget.json with their measurement.
    if page_c.count("cr_reset_name(c->reset)") != 1:
        print("crash stability: the page asks for the reset's name more than once "
              "(a second out-of-line copy cost 90 B and put core + unattributed 70 over)")
        bad += 1
    # (FASE 1/7 2026-12-26) THE ROW NAMES THE STOP FOR ALL FOUR, and this is the form that does it: one test of
    # `kind == CR_K_HANG`, the name computed once above. The old form excluded the watchdog with a second test of
    # CR_RST_WDT, and the row carried two vocabularies, `CAUSE HANG (WDT)` and `CAUSE VDDIO LOW`. The bytes came out of
    # this module (the second test is gone), so the row grew nothing.
    if "? rn : cr_kind_name(kind)" not in page_c or "if (kind == CR_K_HANG)" not in page_c:
        print("crash stability: the CAUSE row does not name the stop while keeping the record's "
              "kind for a fault")
        bad += 1
    if "&& !(c->reset & CR_RST_WDT)) ?" in page_c:      # the code form, not the comment that explains it
        print("crash stability: the CAUSE row exempts the watchdog from the stop's name again "
              "(the row reads HANG (WDT) for a watchdog and VDDIO LOW for a rail)")
        bad += 1
    if "ap(d, rn);" not in page_c:
        print("crash stability: the ID row no longer prints the name the CAUSE row computed")
        bad += 1
    # (FASE 9/10 2026-12-25) THE TWO COUNTERS THAT CARRY THE RULES ACROSS A RESET LIVE IN .noinit, AND THAT IS THE
    # PROPERTY, NOT A DETAIL. `crash_seen` says which incident was already shown, so a record from days ago is not
    # news; `crash_rounds` says how many pages this boot loop has spent, so a looping unit is not held hostage at
    # 2.8 s a round. In .bss both are zeroed by every reset: `crash_seen` would re-show every old record forever, and
    # `crash_rounds` would never reach 2, so the loop would draw a page every round and never boot. Neither failure is
    # visible in a build, and neither shows up in any other test. A move out of .noinit fails here.
    for _v, _what in (("crash_seen", "the incident already shown"), ("crash_rounds", "the pages this boot loop spent")):
        if not _re.search(r"static uint32_t %s __attribute__\(\(section\(\"\.noinit\"\)\)\)" % _v, main_c):
            print("crash stability: %s is not in .noinit, so %s is lost at the next reset" % (_v, _what))
            bad += 1
    # the frozen millisecond clock: a stalled frame must not feed the watchdog forever, or the unit freezes with no reset
    if "if (felucca_dbg.stage != 10u)\n            fm1_wdt_feed();" not in main_c:
        print("crash stability: the loop feeds the watchdog through a STALL again (a stopped ms clock never resets)")
        bad += 1
    # 3. el bloque de RAM limpia `nested` ANTES de escribir el magic: una captura cortada no puede leerse como completa.
    stub = irq[irq.find("FM1_RAMFAULT void fm1_fault_c"):]
    stub = stub[:stub.find("static void fm1_fault_tail")]
    # (FASE 1/4 2026-12-27) THE CLEAR IS NOW A VALUE: the RAM block stores the flash/mask marks with FULL taken out,
    # not a bare 0. The property is the same -- an incomplete capture cannot be read as complete -- and stronger: the
    # family that the tail used to be the only writer of is now in the record before the magic, so a PART capture
    # still says whether a flash window or a masked section was open. A bare 0 or a store after the magic fails here.
    i_clear = stub.find("fm1_crash.nested = (uint8_t)(fm1_cr_marks & (uint8_t)~FM1_CR_FULL);")
    i_magic = stub.find("fm1_crash.magic = FM1_CRASH_MAGIC;")
    if i_clear < 0 or i_magic < 0 or i_clear > i_magic:
        print("crash stability: the RAM block no longer writes the flags before the magic")
        bad += 1
    if "fm1_crash.nested = 0u;" in stub:
        print("crash stability: the RAM block clears the flags instead of storing the family with FULL out")
        bad += 1
    # 4. el tail marca FULL como ULTIMO store, y el camino anidado no pisa los bits del primer registro.
    tail = irq[irq.find("static void fm1_fault_tail"):]
    if tail.find("FM1_CR_FULL") < 0 or tail.find("FM1_CR_FULL") > tail.find("fm1_crash_log_add"):
        print("crash stability: the tail no longer commits the record with FM1_CR_FULL")
        bad += 1
    if "fm1_crash.nested = 1u;" in irq:
        print("crash stability: the nested path overwrites the first record's flags instead of OR-ing them")
        bad += 1
    # 5. la pagina dice cuando la captura no termino; y el reset se guarda en RAM, no solo en el tail.
    # (v3.5.43) the word moved to main.c's fm1_crash_flag_text; the page asks for it, so the check follows the text.
    if '" PART"' not in read("firmware/src/ui_dxb_crash.c"):
        print("crash stability: the page shows a partial capture as if it were complete")
        bad += 1
    # (FASE 1/3 P0 2026-12-27) the cause is READ where it lives (fm1_boot.p3_rst, RAM) instead of through a copy of it
    # in main.c; the fact is the same: the minimal capture stores it before anything in the tail can run.
    if not (stub.find("fm1_crash.reset = fm1_boot.p3_rst;") >= 0 or
            stub.find("fm1_crash.reset = fm1_crash_reset_cause;") >= 0):
        print("crash stability: the reset cause left the minimal capture (only the XIP tail writes it)")
        bad += 1


    # (FASE 1b 2026-12-23) LA PAGINA IMPRIME EL SP QUE EL FALLO INTERRUMPIO. `sp` es la base del frame del gestor (la
    # excepcion recarga el SP al tope del stack de supervisor), asi que imprimirlo como si fuera el del fallo no
    # ensenaba nada; el flag se mide sobre la ventana del stack de usuario.
    if "fm1_crash.usp = f[22];" not in irq:
        print("crash stability: the record no longer keeps the interrupted user SP")
        bad += 1
    if "if (fm1_crash.usp < FM1_USTACK_LO || fm1_crash.usp > FM1_USTACK_TOP)" not in irq:
        print("crash stability: the stack-lost flag is not measured on the user window")
        bad += 1
    if 'af(b, "SP   ", c->usp, CR_HEX);' not in page_c:
        print("crash stability: the page prints the handler SP instead of the interrupted one")
        bad += 1

    # (v3.5.43, FASE 2) LA CLASE DEL SP INTERRUMPIDO. Los dos casos abiertos (draw_graph, isr_timer5) leian un `sp` en el
    # tope del stack de supervisor, y ese tope lo produce la recarga de la excepcion en TODA captura: no decidia nada.
    # Lo que decide es donde estaba `usp`. Tres clases y tres respuestas; estas comprobaciones sujetan las tres.
    crash_h = read("firmware/hal/fm1_crash.h")
    if "#define FM1_CR_USP_SUP" not in crash_h:
        print("crash stability: the record has no bit for the interrupted SP's class")
        bad += 1
    if "if (fm1_crash.usp >= FM1_SSTACK_LO && fm1_crash.usp <= FM1_SSTACK_TOP)" not in irq:
        print("crash stability: nothing marks an SP that was running on the supervisor stack")
        bad += 1
    if "static uint32_t cr_usp_sup(" not in info_c:
        print("crash stability: crash_info.h cannot answer whether the fault arrived inside an ISR")
        bad += 1
    # (v3.5.43) THE TEXT OF THE FLAGS LIVES IN main.c NOW, because the chain put the pages module 10 B over its cap on the
    # target build. The page must ask for it (one call) and must not compose it again, and the host's copy in ui_test.c must
    # return the same words or the render sweep draws a screen the unit cannot draw.
    # (FASE CRASH 4/1 2026-12-24) the writer moved to its only reader, the page's own file: main.c was paying 76 B
    # of `core + unattributed` for a function called from ui_dxb_crash.c alone.
    main_c = read("firmware/src/ui_dxb_crash.c")
    if "const char *fm1_crash_flag_text(uint32_t nested)" not in main_c:
        print("crash stability: the flags' text has no writer in the module with room")
        bad += 1
    if "ap(d, fm1_crash_flag_text(c->nested))" not in page_c:
        print("crash stability: the page does not ask for the record's flags as one text")
        bad += 1
    for word in ('" 2ND SP^"', '" SP^"', '" 2ND SP!"', '" SP!"', '" 2ND"', '" PART"'):
        if word not in main_c:
            print("crash stability: the flags' text lost %s" % word)
            bad += 1
    # (FASE 2/2 2026-12-24) ONE COPY, NOT TWO. The host used to spell the same words out in tests/ui_test.c because
    # the function lived in main.c; it lives in the page file now, which the test includes, so a second copy is a
    # redefinition (it was, until it was removed) and nothing to compare. What must stay true is that the words exist
    # once, in the file the unit compiles, and that the host draws with no copy of its own.
    if "const char *fm1_crash_flag_text(uint32_t nested)" in read("tests/ui_test.c"):
        print("crash stability: the host keeps a second copy of the flags' text again")
        bad += 1
    # the false claim: 2ND is returned only under NESTED, never for the SP flag alone. That is the shape of the old chain.
    page_code = _re.sub(r"/\*.*?\*/", "", page_c, flags=_re.S)
    if "(nb & FM1_CR_USP) ?" in page_code:
        print("crash stability: the page composes the flags again, and the old chain claimed 2ND for an SP-only record")
        bad += 1
    if '(nested & FM1_CR_USP_SUP)\n        return (nested & FM1_CR_NESTED) ?' not in main_c:
        print("crash stability: 2ND is not tied to a second fault in the flags' text")
        bad += 1

    # (FASE 3/3 2026-12-25) THE INCIDENT A HANG REPLACES, WITH THE CUT THAT MAKES IT FIT. The pair is written in
    # main.c's watchdog branch, reusing the compare that line already makes -- at the copy site it measured 60 410 /
    # 60 400 in `core + unattributed`, which is 10 B short. The reader must be in the target build: console.c is
    # compiled out there, and a .noinit array whose only reader is there is dropped with its stores (measured on the
    # v3.5.59 ELF: no fm1_cr_prev, no `prev_pc`).
    wdt_c = read("firmware/src/main.c")            # main_c is ui_dxb_crash.c by this point in the file
    # (FASE 1/7 2026-12-26) THREE STORES, NOT TWO ADJACENT LINES. FASE 6/6 put `fm1_crash_t *const h = &fm1_crash;`
    # and the record's own comment between the compare and `fm1_cr_prev[0] =`, and the number now comes from that pair
    # (`h->count = fm1_cr_prev[0] + 1u;`) instead of re-reading `fm1_crash.count`. Both facts are held here and neither
    # depends on how many lines sit between them.
    if not re.search(r"uint32_t ok = fm1_crash\.magic == FM1_CRASH_MAGIC;[\s\S]{0,200}?fm1_cr_prev\[0\] =", wdt_c):
        print("crash stability: main.c does not keep the incident the watchdog record replaces before overwriting it")
        bad += 1
    if not re.search(r"fm1_cr_prev\[1\] = ok \? fm1_crash\.pc : 0u;", wdt_c) or \
            not re.search(r"h(?:->|\.)count = (?:fm1_cr_prev\[0\] \+ 1u|\(ok \? fm1_crash\.count : 0u\) \+ 1u);", wdt_c):
        print("crash stability: the pair is not written with the same compare that numbers the new incident")
        bad += 1
    if '"PV "' not in crash_c:
        print("crash stability: the red page does not print the incident before this one, and the console alone is "
              "compiled out of the target build")
        bad += 1

    # (FASE 2/3 2026-12-25) THE FAULT GUARD IS CLEARED ONCE PER BOOT. `fm1_crash_in_fault` is set by the vector before
    # it writes anything and cleared when the handler returns -- except on the one path that does not return (a fault
    # inside the report, which stops and lets the watchdog reset). It lives in .noinit, so it survived the reset and the
    # NEXT real fault was taken for a nested one: its record was never written. The boot clears it before anything can
    # fault into it.
    if not re.search(r"static void boot_leds\(void\)\s*\n\{\s*\n[\s\S]{0,1600}?fm1_crash_release\(\);", wdt_c):
        print("crash stability: boot_leds does not clear fm1_crash_in_fault, so a fault inside a report swallows the "
              "record of the next crash")
        bad += 1

    # (FASE 1/6 P0 2026-12-26) THE AUDIO SUPERVISOR'S ARMING LINE IS CLEARED IN EVERY BOOT. It arms on
    # `felucca_dbg.ui_frames != 0`, and that counter lives in .noinit: it was never cleared, so on any boot whose RAM
    # survived a run (a watchdog reset, a supply dip, the soft reset) it already held the last run's count and the
    # supervisor judged the bring-up from the first TIMER5 tick -- the window it was written to stay out of. The boot
    # takes it into prev_frames (the record's own word) and sets the live counter to 0.
    _frames = re.search(r"felucca_dbg\.prev_frames = felucca_dbg\.ui_frames;\s*\n\s*felucca_dbg\.ui_frames = 0;", wdt_c)
    if not _frames:
        print("crash stability: the boot does not clear felucca_dbg.ui_frames, so the audio supervisor is armed "
              "during the bring-up of every boot whose RAM survived")
        bad += 1
    if "h->uptime_ms = felucca_dbg.prev_frames;" not in wdt_c and "h.uptime_ms = felucca_dbg.prev_frames;" not in wdt_c:
        print("crash stability: the hang record no longer carries the frames the LAST run drew")
        bad += 1
    if re.search(r"h(?:->|\.)uptime_ms = felucca_dbg\.ui_frames;", wdt_c):
        print("crash stability: the hang record reads the live frame counter again, which the boot now zeroes "
              "(the record would say 0)")
        bad += 1
    if "fm1_audio_sup_step(&audio_sup, fm1_audio_running(), felucca_dbg.halves, felucca_dbg.ui_frames != 0u)" not in wdt_c:
        print("crash stability: the audio supervisor is no longer armed by the loop's own frame counter")
        bad += 1

    # (FASE 1/6 P0 2026-12-26) THE GUARD IS ARMED, AND NOTHING WAS. bootguard.h states that fm1_cstart leaves
    # `pending` up and that only a run reaching its first 30 s clears it. No store raised it -- so `bg_step` answered
    # BG_GO on every boot, the safe boot never happened and UBOOT was never reached: a boot loop retried the same
    # session forever. These three lines are what keeps the rule connected: raise it in fm1_cstart, clear it at 30 s,
    # and keep the decision in the header where bootguard_test.c drives it.
    if "bootguard.pending = 1;" not in wdt_c:
        print("crash stability: nothing arms bootguard.pending, so the boot-loop guard never fires "
              "(bg_step always answers BG_GO)")
        bad += 1
    if not re.search(r"bg_step\(&bootguard\.pending, &bootguard\.failed\)", wdt_c):
        print("crash stability: fm1_cstart no longer asks bg_step for the guard's decision")
        bad += 1
    if not re.search(r"fm1_ms > 30000u && bootguard\.pending", wdt_c):
        print("crash stability: nothing clears bootguard.pending once the run has lived 30 s "
              "(every boot would count as a failure)")
        bad += 1
    if "bootguard.pending = 0;" not in wdt_c:
        print("crash stability: the intentional reset no longer clears the guard")
        bad += 1

    # (2026-12-26) AN INTENTIONAL RESET IS NOT A FAILED BOOT. `fm1_cstart` arms the run on every boot, so every path
    # that leaves on purpose -- the loop's UBOOT entry and the update's commit -- clears it through the helper, and no
    # path does it with a bare store the next refactor can drop. The fault path is the opposite: it arms the run, at
    # any time, and the WDT branch arms it for a hang that happened after the 30 s mark.
    ota_c = read("firmware/src/ota_hw.c")
    if "bg_intentional(&bootguard.pending)" not in wdt_c:
        print("crash stability: the UBOOT exit from the loop does not clear the guard (an intentional reset counts)")
        bad += 1
    if "bg_intentional(&bootguard.pending)" not in ota_c:
        print("crash stability: the update's commit does not clear the guard (the reset it asks for counts as a failure)")
        bad += 1
    if not re.search(r"bootguard\.pending = 1;\s*\n\s*fm1_reboot\(\);?", wdt_c):
        print("crash stability: the fault page no longer arms the guard, so a fault after the 30 s mark boots the "
              "restored session that failed")
        bad += 1
    if not re.search(r"if \(fm1_boot\.p3_rst & CR_RST_WDT\)\s*\n\s*bootguard\.pending = 1;", wdt_c):
        print("crash stability: a watchdog reset no longer arms the guard (a hang after 30 s reads as a clean boot)")
        bad += 1
    # (2026-12-26) A RAIL THAT DIPPED IS NOT A FAILED BOOT. The guard counts what the firmware did -- a hang or a fault --
    # because its escape (safe boot, then UBOOT) is meant for a fault that repeats BECAUSE THE CODE REPEATS IT. Arming it
    # on the whole ambient set sent a healthy unit to UBOOT, a dark screen, after two supply glitches; that is the
    # symptom this phase exists to remove. The rail is evidence in the record, never a counted failure.
    if not re.search(r"else if \(fm1_boot\.p3_rst & \(CR_RST_VDDIO \| CR_RST_VCM \| CR_RST_1V2\)\)\s*\n\s*bootguard\.pending = 0;", wdt_c):
        print("crash stability: a rail reset no longer clears the guard (two supply glitches would reach UBOOT, a dark "
              "screen on a healthy unit)")
        bad += 1
    if re.search(r"if \(fm1_boot\.p3_rst & CR_RST_AMBIENT\)\s*\n\s*bootguard\.pending = 1;", wdt_c):
        print("crash stability: the guard is armed by the whole ambient set again (a supply glitch counts as a failed boot)")
        bad += 1
    if "bg_intentional" not in read("firmware/src/bootguard.h"):
        print("crash stability: bootguard.h has no intentional-reset helper")
        bad += 1

    # (FASE INDEPENDIENTE 1 2026-12-26) THE WATCHDOG IS NOT ARMED FOR 8 s OVER A BRING-UP THAT CAN TAKE LONGER. It used
    # to be the second statement of the boot with the loop's own 8 s window, and the first kick is inside the splash
    # loop: the .bss/pool clears, the panel's init, the flash reads, the crash page after a reset and the audio start
    # all ran unfed inside it. A boot that passes the window resets itself, the splash comes back and the run after it
    # starts from the same place -- a boot loop with nothing on screen to explain it. The chip's longest period covers
    # the bring-up; the loop arms the 8 s contract once the unit is up.
    if "fm1_wdt_arm(0x0F)" not in wdt_c:
        print("crash stability: the boot no longer arms the long watchdog period (a slow bring-up resets itself)")
        bad += 1
    if re.search(r"fm1_cstart\(void\)\s*\{.*?fm1_wdt_arm\(0x0D\)", wdt_c, re.S) and \
            wdt_c.index("fm1_wdt_arm(0x0D)") < wdt_c.index("for (;;)"):
        print("crash stability: the boot arms the loop's 8 s watchdog window again (the bring-up is inside it)")
        bad += 1
    if not re.search(r"fm1_wdt_arm\(0x0D\);\s*\n\s*for \(;;\)", wdt_c):
        print("crash stability: the loop no longer arms its own 8 s watchdog window")
        bad += 1

    if bad:
        print("crash stability: FAIL (%d)" % bad)
        return 1
    print("crash stability: ok (nested fault, diag pack, stack paint, wdt record, report bounds, page bounds, song "
          "row, idle stage names, the flash asked before the one call out, the boot that shows the record, the "
          "supervisor armed only by the loop)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
