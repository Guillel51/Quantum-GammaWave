/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3/9) WHAT THE RED SCREEN MEANS, IN ONE PLACE.
 *
 * The crash record (hal/fm1_irq.h fm1_crash_t) has always carried the raw words: vec, pc, rets, emu,
 * dbg, sp. Reading them needed the bit tables of the AC791N's debug unit, which lived only in
 * fm1_irq.h / fm1_guard.h comments. This header turns the words into a name: which reset, which
 * vector, which class of violation -- the same answer for the red screen, the console (`crash`) and
 * the tests, so the three can never drift.
 *
 * Nothing here touches hardware or state: pure functions over the record, testable on the host
 * (tests/crash_report_test.c).
 */
#pragma once
#include <stdint.h>
#include "../hal/fm1_crash.h"        /* the record's type only: no register access, so the host tests can build it */
#include "../hal/fm1_xip.h"         /* (v3.4.13) the two windows the crash report names a PC against */

/* the reset's cause, from P3_RST (hal/fm1_sys.h fm1_boot.p3_rst) */
enum { CR_RST_POWER = 1u << 0, CR_RST_VDDIO = 1u << 1, CR_RST_WDT = 1u << 2, CR_RST_VCM = 1u << 3,
       CR_RST_LONG = 1u << 4, CR_RST_1V2 = 1u << 5, CR_RST_SOFT = 1u << 6 };
/* (FASE 10b 2026-12-25) THE FOUR RESETS THAT STOP THE CHIP WITHOUT TAKING A VECTOR: the watchdog and the three the
 * supply and the core's own 1.2 V rail can pull. main.c writes the ambient record for any of them (it wrote it for the
 * watchdog alone), and the page names the one that happened. VDDIO, VCM and 1V2 are the bits the unit's P3_RST sets
 * when the rail dipped, sagged or went: three different faults the owner could not tell apart before, because no
 * record was written at all. Long press and soft reset are not here: those are somebody asking for a restart. */
#define CR_RST_AMBIENT (CR_RST_WDT | CR_RST_VDDIO | CR_RST_VCM | CR_RST_1V2)

static const char *cr_reset_name(uint32_t p3)
{
    if (p3 & CR_RST_WDT) return "WATCHDOG";         /* a hang, not a fault: the audio or the main loop stopped */
    if (p3 & CR_RST_SOFT) return "SOFT";            /* fm1_reboot / an update's own reset */
    if (p3 & CR_RST_LONG) return "LONG PRESS";
    if (p3 & CR_RST_VDDIO) return "VDDIO LOW";
    if (p3 & CR_RST_VCM) return "VCM";
    if (p3 & CR_RST_1V2) return "1V2";
    if (p3 & CR_RST_POWER) return "POWER-ON";
    return "?";
}

/* the vector's name: the CPU exception and the two sources the firmware attaches (hal/fm1_timer.h, hal/fm1_audio.h), and
 * a plain number for any other. (FASE 3 2026-12-22) FIVE CASES WERE DEAD: SPI1, UART1, SARADC, SPI2 and SOFT0 are never
 * attached -- an entry that is not attached falls to fm1_fatal_other and the record says 0x7F -- so those names could
 * never be printed, and each case was instructions that the RAM code's reach was paying for. Strings cost nothing here
 * (they live after _ecode); the branches did. */
/* (FASE CRASH 4/1 2026-12-24) ONE BODY, NOT TWO. console.c calls this twice and the page once; at -Oz the two
 * console copies were XIP bytes in `core + unattributed`, the module the gate reports over its cap. Out of line the
 * switch is one body and a call, and the console is typed by a human. */
static __attribute__((noinline)) const char *cr_vec_name(uint32_t vec)
{
    switch (vec) {
    case 1u: return "CPU EXCEPTION";
    case 11u: return "ALNK0 (AUDIO)";
    case 63u: return "TIMER5 (SCAN)";
    /* (FASE CRASH 2/2 2026-12-24) A WATCHDOG TOOK NO VECTOR, AND THE PAGE SAID "IRQ". The unit's capture read
     * `VEC 000000FF IRQ`: the page prints `vec & 0xFF` and a hang is stored as 0xFFFFFFFF, so the fallback named a
     * vector for a reset that never had one. The owner asked for exactly this not to happen. */
    case 0xFFFFFFFFu: return "NO VECTOR";
    default: return "IRQ";
    }
}

/* WHAT KIND OF VIOLATION. Priority: the stack limit first (the EMU's, the one that ends in an
 * overflow), then the core's write / PC limits, then the bus and MMU bits of its own core, then the
 * interrupt itself. 0 = nothing the debug unit flagged: the vector was taken without an EMU/DBG cause
 * (a software interrupt, or a trap the core raised), and the caller says so instead of inventing one. */
enum { CR_K_NONE, CR_K_STACK, CR_K_WRITE, CR_K_PC, CR_K_BUS, CR_K_MMU, CR_K_IRQ, CR_K_CPU, CR_K_HANG };

static uint32_t cr_core(const fm1_crash_t *c)
{
    /* fm1_fault_c records it; a record written before this field existed reads 0 (core 0), which is
     * also the only core that used to report */
    return c->core & 1u;
}

static uint32_t cr_kind(const fm1_crash_t *c)
{
    uint32_t core = cr_core(c);
    /* (v3.4.13) A WATCHDOG RESET IS A HANG AND HAS ITS OWN NAME. The boot log writes one record for it with
     * vec = 0xFFFFFFFF and no PC; without this it fell through to "no cause bits", which reads like a fault the
     * debug unit could not name. It is one compare here instead of a branch in every place that prints a cause. */
    if (c->vec == 0xFFFFFFFFu) return CR_K_HANG;
    uint32_t wr = core ? (1u << 11) : (1u << 13);
    uint32_t pc = core ? (1u << 10) : (1u << 12);
    uint32_t bus = core ? (7u << 16) : (7u << 19);
    uint32_t mmu = core ? (1u << 6) : (1u << 7);
    if (c->emu & (1u << 3)) return CR_K_STACK;      /* EMU_MSG bit 3: sp outside the stacks' window */
    if (c->dbg & wr) return CR_K_WRITE;             /* a write into a stack band or the reserved top */
    if (c->dbg & pc) return CR_K_PC;                /* fetch outside XIP / the RAM code */
    if (c->dbg & bus) return CR_K_BUS;              /* bus-invalid fetch / read / write */
    if (c->dbg & mmu) return CR_K_MMU;
    if (c->vec == 1u) return CR_K_CPU;              /* (P0 FASE 3/5) vector 1 is the CPU exception, not a plain IRQ */
    if (c->vec) return CR_K_IRQ;
    return CR_K_NONE;
}

static const char *cr_kind_name(uint32_t kind)
{
    switch (kind) {
    case CR_K_STACK: return "STACK LIMIT";
    case CR_K_WRITE: return "BAD WRITE (GUARD)";
    case CR_K_PC: return "PC OUT OF RANGE";
    case CR_K_BUS: return "INVALID BUS ACCESS";
    case CR_K_MMU: return "MMU";
    case CR_K_IRQ: return "INTERRUPT";
    case CR_K_CPU: return "CPU EXCEPTION";
    case CR_K_HANG: return "HANG (WDT)";
    default: return "NO CAUSE BITS";
    }
}

/* (FASE 1 2026-12-23) HOW MUCH OF THE RECORD IS THIS INCIDENT'S, AND WHETHER THIS BOOT SHOWS IT.
 *
 * The silence the owner kept reporting had one cause in the code: `fm1_fault_tail()` counted a crash that happened
 * under three seconds after boot in `fm1_crash.early`, and the boot that followed skipped its page whenever that
 * count was not zero. The count is about CONSECUTIVE early crashes, and a first one already reads 1 -- so the very
 * first silent reboot (panel off, a page drawn with the backlight down, a power cut during the hold) was the one
 * that never came back. The page is now decided by two facts that do not overlap: is this a record this unit has
 * not shown yet (count vs the count consumed at the last boot), and has this boot already spent its page? The
 * second is the boot-loop guard, and it does not depend on the XIP tail at all -- which is exactly the case that
 * has no `early`: a capture whose tail never ran. */
static uint32_t cr_full(const fm1_crash_t *c) { return (c->nested & FM1_CR_FULL) != 0u; }
static uint32_t cr_nested(const fm1_crash_t *c) { return (c->nested & FM1_CR_NESTED) != 0u; }
/* (FASE 1b 2026-12-23) THE FLAG IS ABOUT THE INTERRUPTED STACK, NOT THE HANDLER'S. It tested `sp` against the
 * supervisor window, and `sp` is _sstack_top - 4 by construction on every CPU exception (the hardware reloads the
 * supervisor stack pointer before the stub pushes anything), so the flag was true for every capture and meant
 * nothing. It reads `usp`, the stack the interrupted code was running on. */
static uint32_t cr_usp_bad(const fm1_crash_t *c) { return (c->nested & FM1_CR_USP) != 0u; }
/* (FASE 2/3 P0 2026-12-30) WHETHER THE EXCEPTION INTERRUPTED AN ISR. Written by the RAM block from ssp (f[23]) before
 * the first call, so it is there in a PART capture too; the tail's FM1_CR_USP_SUP cannot be: it classifies usp, and
 * an ISR keeps usp at the interrupted task's stack. */
static uint32_t cr_in_isr(const fm1_crash_t *c) { return (c->nested & FM1_CR_INISR) != 0u; }
/* (v3.5.43) WHY IT WAS OUTSIDE: the interrupted pointer was on the supervisor stack, so an ISR (or a fault inside the
 * handler) was running and the function the report names was not. Read together with cr_usp_bad(): this bit implies
 * that one, because the supervisor stack is outside the user window by construction. */
static uint32_t cr_usp_sup(const fm1_crash_t *c) { return (c->nested & FM1_CR_USP_SUP) != 0u; }
/* (v3.5.43) ONE WORD FOR THE RECORD'S FLAGS, AND IT IS NOT BUILT HERE.
 * The page composed this text itself: one nested ternary over four flags, plus the constants. In v3.5.43 that chain grew
 * by the SP's class and put `graph (the pages)` 10 B over its cap (117 010 of 117 000, measured on the target build). The
 * texts move to the module that HAS the room -- `core + unattributed`, 140 B free, which is where this file's writers
 * lived before FASE 10 moved them -- and the page pays one call instead of four tests and five constants. The page ends
 * smaller than it was before the feature, and the answer does not change: 2ND, PART, SP! and SP^ mean what they did. */
const char *fm1_crash_flag_text(uint32_t nested);
/* 1 = draw the record's page on this boot. `seen` is the record count the last boot consumed (main.c crash_seen);
 * `rounds` is how many pages this boot loop has already drawn. A watchdog reset is not here: its record carries
 * vec 0xFFFFFFFF and the boot's hang path shows it, so this answers for a CPU exception only. */
/* (FASE 5/10 2026-12-25) ONE RULE FOR BOTH PAGES, AND IT IS THE ONE THAT WAS MISSING.
 * This used to refuse a record whose `vec` was `0xFFFFFFFF` -- "the hang path owns that record" -- and main.c drew that
 * one from a test of its own: the reset carried the WDT bit AND `fm1_crash_log[0].vec` read `0xFFFFFFFF`. That test never
 * asked whether the record was one this unit wrote nor whether it had already been shown, so a cold `.noinit` (which
 * reads `0xFFFFFFFF` across RAM that did not survive) drew a hang page with no incident, no PC and no stage, and a boot
 * loop redrew the same one.
 * The hang record is written by the boot BEFORE this is asked (main.c's watchdog block), with its own incident number,
 * so `magic` and `count` already answer for both kinds: a fault's page and a hang's page are the same decision, and the
 * page itself names the vector (`cr_vec_name` says NO VECTOR, `cr_kind` says HANG). Dropping the vector test is what
 * makes main.c's whole watchdog branch unnecessary -- a defect closed and bytes given back at the same time. */
static uint32_t cr_boot_show(const fm1_crash_t *c, uint32_t seen, uint32_t rounds)
{
    if (c->magic != FM1_CRASH_MAGIC) return 0u;      /* nothing from a previous run: a clean power-on */
    if (c->count == seen) return 0u;                 /* this unit already showed this incident */
    return rounds < 2u;                              /* two rounds, then straight up: a boot loop is broken */
}

/* (v3.5.18) WHO STOPPED. A watchdog reset says the loop was not kicking, and nothing more: the audio runs in an
 * ISR of its own and keeps rendering blocks whether the main loop moves or not. The loop writes the audio's half
 * count at every iteration and the boot keeps the count found at the reset, so the difference is what the audio did
 * after the loop stopped. Zero means the audio stopped too -- an ISR storm, a clock that died -- and a positive
 * count means the audio outlived the loop, which puts the hang in the main loop and not in the sound. Halves are a
 * free-running 32-bit count, so the subtraction wraps correctly and never reads a negative. */
static uint32_t cr_hang_audio_after(uint32_t loop_halves, uint32_t reset_halves)
{
    return reset_halves - loop_halves;
}
/* (FASE CRASH 2/2 2026-12-24) THE AUDIO STOPPED WITH THE LOOP, OR OUTLIVED IT. 44 100 Hz over 32-sample blocks is
 * 1 378 halves a second, so a gap under 64 halves (~46 ms) is not an audio that kept rendering after the loop
 * stopped: it is the block that was in flight when both stopped. The unit's capture of 2026-12-24 read AUD+3 and the
 * page left it as "the audio outlived the loop", which points at the wrong half of the machine -- three halves is two
 * milliseconds, not eight seconds. Above the threshold the old reading stands and still means what it says. */
#define CR_HANG_AUDIO_TOGETHER 64u
static int cr_hang_audio_kept(uint32_t loop_halves, uint32_t reset_halves)
{
    return cr_hang_audio_after(loop_halves, reset_halves) >= CR_HANG_AUDIO_TOGETHER;
}

/* (FASE 1/10 2026-12-27) WHO STOPPED, AS ONE NUMBER THE FIRMWARE ITSELF COMPUTES. Until this the rule lived only in
 * tools/fm1_crash.py: a hang wrote two witnesses (main.c: `emu` = the TIMER5 ticks that ran after the loop's last
 * heartbeat, `dbg` = core 1's own mailbox pass count) and the PC read the class, while the unit could not. Same rule,
 * same four answers, now in one place the host test (tests/diag_class_test.c) compiles without a target build.
 *
 * The reading is unchanged from the phase 4/5 rule and it does not guess:
 *   emu > 0 and the audio halves moved >= 64   AUDIO DEAD   the sound's clock outlived the loop; the stall is in the loop
 *   emu > 0 and the halves did not move       LOOP SPIN    the tick kept running inside the same iteration
 *   emu == 0 and core 1's beat is not zero    CORE 1 ONLY  core 0 stopped, the mailbox loop did not
 *   emu == 0 and core 1's beat is zero        CPU GONE     neither clock nor second core: the clock itself or a hard stop
 *   both witnesses zero                       UNKNOWN      a record from before this instrumentation, or a torn capture
 * A record whose vector is not the hang's 0xFFFFFFFF is not a hang and gets NONE: the fault path has its own report. */
enum { CR_STOP_NONE, CR_STOP_CPU_GONE, CR_STOP_LOOP_SPIN, CR_STOP_AUDIO_DEAD, CR_STOP_CORE1_ONLY, CR_STOP_UNKNOWN };
#define CR_STOP_CLASSES 6u
/* (FASE 2/4 2026-12-27) A TICK THAT RAN FOR 1.4 ms IS NOT A TICK THAT OUTLIVED THE LOOP, AND THIS RULE READ IT AS ONE.
 * `emu` is how many TIMER5 ticks ran after the loop's last heartbeat. The rule used `emu != 0` for "the clock is still
 * alive", which is true only if the clock ran on for the whole 8 s the watchdog gives it (80 000 ticks). The unit's
 * capture of v3.6.0 carries emu = 0x0E: fourteen ticks, 1.4 ms, and the rule answered LOOP SPIN -- "the tick kept
 * running inside the same iteration" -- for a run where the clock died with the loop. The threshold is the point where
 * the two readings stop overlapping: past 100 ms of ticks the clock really outlived the loop (a spin, an ISR that
 * never returned, an audio path that died first); before it, the clock and the loop stopped together and what is left
 * to say who survived is core 1's beat. 1 000 ticks is 10 000x the capture's 14 and 1/80 of the watchdog's window, so
 * neither reading is near the line. */
#define CR_HANG_CLOCK_ALIVE 1000u   /* 100 ms at the 10 kHz tick */
static uint32_t cr_stop_class(const fm1_crash_t *c)
{
    /* (FASE 7/10 2026-12-28) THE MAGIC FIRST, AS cr_family() ALREADY DID. This function read `vec`, `emu` and `dbg`
     * and never asked whether a record was there. A cold .noinit is 0xFF across RAM that did not survive, and that
     * reads as `vec = 0xFFFFFFFF` -- the hang's own vector -- with `emu = 0xFFFFFFFF`, past any tick count 8 s can
     * produce: a power-on with no incident named AUDIO DEAD or LOOP SPIN. The page was safe (it gates on
     * cr_boot_show, which asks the magic), the function was not, and any other reader would have printed a hang the
     * unit never had. tests/crash_boot_states_test.c fails on this line before the fix and passes after it. The
     * impossible tick count is refused with the same test, so a torn record cannot name a class either. */
    if (c->magic != FM1_CRASH_MAGIC || c->emu == 0xFFFFFFFFu)
        return (uint32_t)CR_STOP_UNKNOWN;
    if (c->vec != 0xFFFFFFFFu)
        return (uint32_t)CR_STOP_NONE;
    if (!c->emu && !c->dbg)
        return (uint32_t)CR_STOP_UNKNOWN;      /* the witnesses were never written: not a class a zero may name */
    if (c->emu >= CR_HANG_CLOCK_ALIVE)         /* the tick outlived the loop: the loop is what stopped */
        return cr_hang_audio_kept(c->etm[1], c->etm[2]) ? (uint32_t)CR_STOP_AUDIO_DEAD : (uint32_t)CR_STOP_LOOP_SPIN;
    /* the tick died with the loop (0..999 ticks): nothing on core 0 ran, so core 1's beat is the only witness left */
    return c->dbg ? (uint32_t)CR_STOP_CORE1_ONLY : (uint32_t)CR_STOP_CPU_GONE;
}
/* (FASE 4/4 2026-12-28) THE FAMILY THE v3.6.0 CAPTURE LEFT OPEN: A MASK LEFT ON, OR A CHIP THAT STOPPED.
 *
 * The two look the same on the page today, and the tick cannot tell them apart: with interrupts masked TIMER5 does not
 * run either, so `emu` stays under the 100 ms line exactly as it does when the core stops taking anything. What CAN tell
 * them apart is an independent witness per core:
 *
 *   marks `/IRQ`  (fm1_cr_marks, raised by the boot from the interrupt depth the dead run left in .noinit): the mask was
 *                 on at the stop. It is the direct answer and it does not depend on any clock.
 *   emu (10 kHz)  >= CR_HANG_CLOCK_ALIVE (100 ms): the tick outlived the loop, so interrupts were being taken and the
 *                 loop is what stopped. Under that line nothing on core 0 ran.
 *   dbg           core 1's pass count: core 1 does not take core 0's mask and does not read core 0's clocks, so a beat
 *                 that moved while the tick did not proves the silicon was alive and core 0 was not.
 *
 * The four answers, and the one thing none of them is: a zero `dbg` on a build before v3.6.5 proves nothing, because
 * `.bss` zeroed it before the boot could read it (the v3.6.0 capture's DBG 00000000 is that defect, not a stopped core). */
#define CR_FAM_UNKNOWN 0u
#define CR_FAM_MASK    1u      /* the mask was on: no clock, no audio, and core 1 may still have moved */
#define CR_FAM_CHIP    2u      /* the tick died and core 1's beat did too: the chip stopped */

/* (FASE 4/4 2026-12-28) the mark, then the class. The mask first, because it explains a dead tick on its own; then the
 * witnesses decide which side of the 100 ms line the run died on. */
static uint32_t cr_family(const fm1_crash_t *c)
{
    if (c->magic != FM1_CRASH_MAGIC)
        return (uint32_t)CR_FAM_UNKNOWN;
    if (c->nested & FM1_CR_IROFF)              /* the boot raised it from the depth the dead run left */
        return (uint32_t)CR_FAM_MASK;
    if (c->vec != 0xFFFFFFFFu)
        return (uint32_t)CR_FAM_UNKNOWN;       /* a fault is a vector, not a hang of this family */
    /* no mark: the tick died under the 100 ms line with core 1's beat also still. Both witnesses dead */
    if (c->emu < CR_HANG_CLOCK_ALIVE && !c->dbg)
        return (uint32_t)CR_FAM_CHIP;
    return (uint32_t)CR_FAM_UNKNOWN;           /* the loop stopped or core 0 did, with the silicon alive */
}

/* A hang whose predecessor left a vector did not come from nothing: the run before it died taking a fault, and its PC
 * is fm1_cr_prev[1]. `early` carries that predecessor's VEC in a hang record (main.c packs it before the memset), so
 * the test is one field and no state. */
static int cr_stop_after_fault(const fm1_crash_t *c) { return c->vec == 0xFFFFFFFFu && c->early != 0u; }

/* (v3.5.18) WHICH STEP OF THE IDLE LOOP. main.c writes the code before each step; the numbers used to be 1, 2 and
 * 9 for a whole 15 ms frame, so a fault in the flash read of the bank refresh and one in ui_draw printed the same
 * thing. A code this build does not know reads as its number, never as a name it might not be. */
static const char *cr_stage_name(uint32_t stage)
{
    switch (stage) {
    case 1u: return "INPUT";
    case 2u: return "SAVE";
    case 3u: return "SONG";
    case 5u: return "DRAW";
    case 4u: return "FLASH";                     /* still nameable: a record survives a version and can carry it */
    case 9u: return "WAIT";
    case 10u: return "STALL";                     /* the idle spin hit its ceiling: the ms clock did not move */
    default: return "?";
    }
}

/* (FASE ADICIONAL 3) THE BREADCRUMBS, NAMED. felucca_dbg's last eight events (audio.c, dbg_evt) are the things
 * the instrument was asked to do before it stopped; three letters each so the red screen's second page can print
 * four of them on one line of AF_S, and the console can print the same words. */
/* (v3.5.51) THE NAMES ARE A TABLE NOW, ONE COPY FOR EVERY READER: the console's evt= line and the red screen's
 * second page call the same array, so a code's word cannot drift between them and the switch that built it (40 B of
 * branches, emitted once per inlining site) is gone. A code this build does not know reads "---". */
static const char *const CR_EVT3[10] = {"---", "---", "PST", "ENG", "FX", "SCR", "VOI", "---", "---", "TRA"};
/* always_inline: called from two places (the console's evt= line and, later, the red screen's page 2), and out of
 * line the compiler was emitting a 30 B copy that landed in `voice + mod`, a module this has nothing to do with.
 * The body is a load and a compare; it belongs at its call sites. */
static __attribute__((always_inline)) inline const char *cr_evt_short(uint32_t c)
{
    return CR_EVT3[c < 10u ? c : 0u];
}
/* (v3.5.6) THE PC THE CORE REALLY FETCHED. TWO REAL CAPTURES, TWO DIFFERENT VERSIONS (v3.4.64 bug #113 and v3.5.5),
 * both read 0x02858E04 and 0x02872F24: an XIP address with bit 23 set, which no instruction of the image and no
 * load in the tree ever writes. With that one bit cleared they land on real code (0x02058E04 = draw_graph+0xd8,
 * 0x02072F24 = isr_timer5+2, resolved against the exact ELF of each release), so the value the report printed was
 * the execution address with a flag in it, and the screen said "?" for a place it could have named. Reading it
 * back is one mask: a record whose top half is the flag is still the XIP address underneath, and the region says
 * so with a star instead of hiding it. The raw word stays in the record (cr_incident and the console print it), so
 * nothing here loses evidence. */
#define CR_PC_FLAG 0x00800000u
static uint32_t cr_pc_norm(uint32_t pc)
{
    uint32_t v = pc & ~CR_PC_FLAG;
    return (pc & CR_PC_FLAG) && fm1_addr_in_xip(v) ? v : pc;
}
static int cr_pc_flagged(uint32_t pc) { return (pc & CR_PC_FLAG) && fm1_addr_in_xip(pc & ~CR_PC_FLAG); }

/* (v3.4.13) WHERE THE PC WAS, IN THE ONLY TERMS THIS FIRMWARE CAN PROVE: the XIP window the code runs from
 * (0x02000000..0x020FFFFF), the RAM code's window (0x01C00000..0x01C7FFFF), and anything else, said as it is.
 * A region name is not a symbol: without the matching ELF it does not say which function, and the report does
 * not pretend it does. */
static const char *cr_pc_region(uint32_t pc)
{
    if ((pc & CR_PC_FLAG) && fm1_addr_in_xip(pc & ~CR_PC_FLAG))
        return "XIP*";                      /* (v3.5.6) the flag bit was set: the address is the XIP one */
    if (fm1_addr_in_xip(pc)) return "XIP";
    if (fm1_addr_in_ram(pc)) return "RAM";
    if (pc >= 0x100u) return "?";
    return "N/A";                    /* 0: the record carries no PC (a hang, or a record from an older build) */
}

/* (v3.4.13) ONE NUMBER PER INCIDENT, so a photo of the red screen can be matched to a photo of the boot
 * screen and to a console log: the boot count, the PC it died at and the uptime that led there. Two runs that
 * fault at the same place for the same time after the same boot are the same incident by construction. */
static uint32_t cr_incident(const fm1_crash_t *c)
{
    return (c->count << 24) ^ ((c->pc >> 2) * 2654435761u) ^ (c->uptime_ms & 0xFFFFu);
}

/* (FASE 9/10) THE ONE-PAGE REPORT NO LONGER SHOWS RAW ICFG. The record keeps its 32-bit width (NOINIT is
 * exact and cannot grow), so the icfg slot carries a packed diagnostic word: engine (4 bits), core-1 fault
 * count (4), watchdog control (8), lost audio halves (8), audio load peak % (7) and in_audio (1). */
static uint32_t cr_pack(uint32_t eng, uint32_t c1, uint32_t wdt, uint32_t lost, uint32_t peak, uint32_t in)
{
    return (eng & 15u) | ((c1 & 15u) << 4) | ((wdt & 255u) << 8) | ((lost & 255u) << 16) |
           ((peak & 127u) << 24) | ((in & 1u) << 31);
}
static uint32_t cr_ic_eng(uint32_t p) { return p & 15u; }

/* (v3.5.12) THE RECORD'S INDICES ARE CHECKED BEFORE THEY ARE PRINTED OR COMPARED. The packed engine field has four
 * bits and the firmware has twelve engines, so 12..15 fit the field and mean nothing; a page number can outrun the
 * table it indexes after a restore from another version; and the graph id in the breadcrumb word is a byte that a
 * corrupt record can fill with anything. Each reader now answers CR_ID_UNKNOWN (0xFF) instead of inventing a name,
 * and tests/crash_record_test.c proves the boundaries on the host. */
#define CR_ID_UNKNOWN 0xFFu
#define CR_ENG_N 12u                 /* ENGI_* 0..11 (core.h): the engines the DSP can run */
#define CR_GX_MAX 63u                /* GR_* ids are 0..52 (params.c); 63 leaves room to add seven without a move */
/* (2026-12-22) ONE BOUNDS TEST, THREE READERS. A page, an engine and a graph id were checked by three functions with
 * the same compare-and-select; the crash page then repeated the "?" branch at each print site. One predicate and one
 * writer (ui_dxb_crash.c crid) say the same thing in fewer instructions, and a caller that grows a fourth index pays
 * for a call and not for a fourth copy. */
static uint32_t cr_ok(uint32_t v, uint32_t n) { return v < n ? v : CR_ID_UNKNOWN; }
static uint32_t cr_page_ok(uint32_t page, uint32_t pages) { return cr_ok(page, pages); }
static uint32_t cr_eng_ok(uint32_t eng) { return cr_ok(eng, CR_ENG_N); }
/* the graph breadcrumb (fm1_crash.gx): one word, written by draw_graph and read here */
static uint32_t cr_gx_pack(uint32_t gr, uint32_t h, uint32_t lk)
{
    return (gr & 0xFFu) | ((h & 0x1FFu) << 8) | ((lk & 3u) << 17);
}
static uint32_t cr_gx_id(uint32_t gx) { return cr_ok(gx & 0xFFu, CR_GX_MAX + 1u); }
static uint32_t cr_gx_h(uint32_t gx) { return (gx >> 8) & 0x1FFu; }
static uint32_t cr_gx_kind(uint32_t gx) { uint32_t v = (gx >> 17) & 3u; return v <= 2u ? v : 3u; }
static uint32_t cr_ic_c1(uint32_t p) { return (p >> 4) & 15u; }
static uint32_t cr_ic_wdt(uint32_t p) { return (p >> 8) & 255u; }
static uint32_t cr_ic_lost(uint32_t p) { return (p >> 16) & 255u; }
static uint32_t cr_ic_peak(uint32_t p) { return (p >> 24) & 127u; }
static uint32_t cr_ic_in(uint32_t p) { return (p >> 31) & 1u; }

/* (FASE 2, BUG 113, 2026-12-20) THE TRACE THE DEBUG UNIT DID NOT KEEP. The record's four etm words come from the
 * unit's branch trace. The record of the crash being chased carried none: pc outside the image, rets inside
 * graph_h, and nothing to say which frame came next, so the chain could not be rebuilt -- that is the
 * contradiction the report left open. The interrupted stack still holds the return address of every live frame,
 * so when the unit's trace is not a code address the same four words are read from the user stack instead,
 * nearest frame first. `cr_trace_scan` is the whole of it: pure, no registers, no state, so the host can prove
 * it picks what it says it picks (tests/crash_report_test.c) and the HAL only hands it the pointer. */
/* (FASE 1/3 P0 2026-12-27) THE BOUND IS THE CODE'S, NOT THE WINDOW'S. Until this the filter asked only whether a
 * word was inside the XIP window (hal/fm1_xip.h), and the image's strings live in that same window: the capture of
 * 2026-12-27 came back with `etm1 = 0x02086CDA`, which is the byte ".TR.PING. M-WIDE..." of eng_analog's wave names
 * and not a return address of anything. The linker already marks the boundary: app.ld puts `_ecode` after the last
 * .text byte and the .rodata that follows it (0x020732D0 in the build of this change), so a word at or above it is
 * data. One more compare, and the four etm words name code or nothing.
 * A host or emulator build has no image and no `_ecode` (the same split hal/fm1_cc.h makes for its sync
 * instructions): there the bound is the window, and the test that proves the rule compiles this header with its own
 * `-DCR_CODE_HI` (tests/run_tests.sh, tests/crash_report_test.c) rather than the rule being unprovable off target. */
#ifndef CR_CODE_HI
#if defined(__x86_64__) || defined(__i386__) || defined(__aarch64__) || defined(__arm__) || defined(__EMSCRIPTEN__)
#define CR_CODE_HI FM1_XIP_HI
#else
extern char _ecode[];                     /* app.ld: the last byte of .text; .rodata follows it */
#define CR_CODE_HI ((uint32_t)(uintptr_t)_ecode)
#endif
#endif
static int cr_trace_addr(uint32_t v)
{
    /* 2-byte aligned because pi32v2 has 16-bit instructions. Every instruction of the image lives in the XIP window
     * before `_ecode` except the 3 940 B of .ram_text, whose return addresses are not traced: a trace that names
     * three of four frames beats none. */
    return v >= FM1_XIP_LO && v < CR_CODE_HI && !(v & 1u);
}
/* up to n code addresses out of `words` words of stack, nearest first; returns how many */
uint32_t cr_trace_scan(uint32_t *out, uint32_t n, const uint32_t *sp, uint32_t words)
{
    uint32_t i, k = 0;
    if (!out || !sp)
        return 0;
    for (i = 0; i < words && k < n; i++)
        if (cr_trace_addr(sp[i]))
            out[k++] = sp[i];
    return k;
}

/* the words worth printing in hex, in the order the red screen and the console print them (tests/crash_report_test.c
 * reads them; nothing in the firmware does, so the linker does not keep them) */
static const char *cr_field_name(uint32_t i)
{
    static const char *const N[6] = {"VEC", "PC", "RETS", "EMU", "DBG", "SP"};
    return i < 6u ? N[i] : "?";
}
static uint32_t cr_field(const fm1_crash_t *c, uint32_t i)
{
    switch (i) {
    case 0: return c->vec;
    case 1: return c->pc;
    case 2: return c->rets;
    case 3: return c->emu;
    case 4: return c->dbg;
    default: return c->sp;
    }
}
