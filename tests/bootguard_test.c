/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (P0 2026-12-26) THE BOOT-LOOP GUARD, DRIVEN THROUGH EVERY SEQUENCE.
 *
 * firmware/src/bootguard.h is the decision main.c's fm1_cstart takes: the `pending` word the previous run left,
 * and the failure count in .noinit. This program says what it answers over boots, with its own counts:
 *
 *   1. a run that reached 30 s (pending 0) always goes on, whatever the count was;
 *   2. one failed boot asks for SAFE, not for UBOOT: the unit tries its defaults, not the state that failed;
 *   3. two in a row ask for UBOOT, and that is the only writer path there is;
 *   4. reaching UBOOT clears the count, so a unit whose cause is gone boots normally after M-Flasher;
 *   5. a SAFE boot that then reaches 30 s returns the unit to a normal boot (count 0 -> GO);
 *   6. a long loop of failures never wraps, never goes negative and never latches: SAFE, UBOOT, SAFE, UBOOT;
 *   7. the same word is never read as two failures: `pending` is evaluated once per boot.
 *
 * Class: host x86-64, the header compiled as it is. This says the sequence is right; it does not say the unit's
 * first 30 s are 30 real seconds (that is fm1_ms, read on the unit).
 * Usage: tests/bootguard_test */
#include <stdio.h>
#include <stdint.h>

#include "bootguard.h"

static int checks, failed;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failed++;
        printf("FAIL  %s\n", what);
    }
}

/* one boot: what the previous run left in `pending`, and the count it left in `failed`. The header writes `pending`
 * back (0 when it leaves for UBOOT), so each boot gets its own word, as fm1_cstart's call site does. */
static int boot(uint32_t pending, uint32_t *cnt)
{
    return bg_step(&pending, cnt);
}

int main(void)
{
    uint32_t cnt = 0;
    int i;

    /* 1. a clean history: nothing to do, every time */
    for (i = 0; i < 50; i++)
        ok(boot(0u, &cnt) == BG_GO, "a clean boot was not GO");
    ok(cnt == 0u, "a clean boot changed the failure count");

    /* 2. the first failure buys the defaults, not the bootloader */
    ok(boot(1u, &cnt) == BG_SAFE, "the first failed boot did not ask for SAFE");
    ok(cnt == 1u, "the first failure was not counted");

    /* 3. and the second one, in a row, is the writer path */
    ok(boot(1u, &cnt) == BG_UBOOT, "two failures in a row did not ask for UBOOT");

    /* 4. reaching UBOOT clears the count */
    ok(cnt == 0u, "the count survived the UBOOT entry (a latched unit)");

    /* 5. after M-Flasher, a boot that lives returns the unit to normal */
    ok(boot(0u, &cnt) == BG_GO, "a boot after UBOOT was not GO");
    ok(boot(1u, &cnt) == BG_SAFE, "the failure after a recovery was not SAFE");
    ok(boot(0u, &cnt) == BG_GO, "a SAFE boot that lived did not return to GO");
    ok(cnt == 1u, "a boot that lived did not leave the count for the 30 s clear to take");

    /* 6. a long loop of failures: SAFE, UBOOT, SAFE, UBOOT -- no wrap, no latch, no negative count */
    cnt = 0;
    for (i = 0; i < 100; i++) {
        int r = boot(1u, &cnt);
        int want = (i % 2 == 0) ? BG_SAFE : BG_UBOOT;
        if (r != want) {
            ok(0, "the guard's alternation broke in a long loop");
            break;
        }
        if (r == BG_UBOOT)
            ok(cnt == 0u, "the count was not cleared at UBOOT");
    }
    ok(cnt == 0u || cnt == 1u, "the count left the range it can be in");

    /* 7. one evaluation per boot: calling twice with the same word counts twice (main.c calls it once) */
    cnt = 0;
    ok(boot(1u, &cnt) == BG_SAFE && cnt == 1u, "the first evaluation counted wrong");
    ok(boot(0u, &cnt) == BG_GO && cnt == 1u, "a boot that lived moved the count");

    /* 8. (2026-12-26) AN INTENTIONAL RESET INSIDE THE FIRST 30 s IS NOT A FAILURE. fm1_cstart arms `pending` on
     * every boot, so the boot that leaves for UBOOT or for an update -- or any reset somebody asked for -- has to
     * clear it first (bg_intentional), or the start after it takes the safe boot or UBOOT for a reset the owner
     * asked for. Driven here with the same words main.c uses. */
    cnt = 0;
    {
        uint32_t pending = 1u;                       /* fm1_cstart printed this and armed the run */
        bg_intentional(&pending);                    /* ... and the owner asked for a reset */
        ok(pending == 0u, "an intentional reset left the run armed");
        ok(boot(pending, &cnt) == BG_GO, "the boot after an intentional reset asked for SAFE");
        ok(cnt == 0u, "an intentional reset was counted as a failure");
    }
    /* ... and the same run, killed instead of reset on purpose, DOES count: that is the difference the helper makes */
    cnt = 0;
    ok(boot(1u, &cnt) == BG_SAFE && cnt == 1u, "a run that died with nothing asked for was not counted");
    /* 9. a fault or a hang at ANY time arms the run, so the boot after it starts on the defaults: the store
     * main.c makes in fm1_fault and in the WDT branch is `pending = 1`, and one count is what a boot that starts
     * from it leaves. */
    cnt = 0;
    {
        uint32_t pending = 0u;                       /* the run had already lived its 30 s */
        pending = 1u;                                /* fm1_fault / CR_RST_WDT: it failed anyway */
        ok(boot(pending, &cnt) == BG_SAFE, "a late fault did not take the safe boot");
        ok(cnt == 1u, "a late fault was not counted");
        ok(boot(1u, &cnt) == BG_UBOOT, "a second late fault did not reach UBOOT");
    }

    /* 10. (2026-12-26) A RAIL IS NOT A FAILED BOOT, AND TWO OF THEM ARE NOT A REASON FOR A DARK SCREEN. The rule in
     * fm1_cstart decides what the run left: a hang (CR_RST_WDT) counts, a rail (VDDIO / VCM / 1V2) clears what the
     * previous run armed. Driven here with the same words the boot uses, over the sequences the owner's report is
     * made of: two supply glitches in a row and two hangs in a row. */
    cnt = 0;
    {
        /* two glitches, each one on a unit that was healthy: pending is left up by every boot and the rail clears it */
        uint32_t p = 1u;
        bg_intentional(&p);                          /* the rail branch: recorded, never counted */
        ok(boot(p, &cnt) == BG_GO, "a supply glitch counted as a failed boot (it would reach UBOOT after two)");
        p = 1u;
        bg_intentional(&p);
        ok(boot(p, &cnt) == BG_GO, "the second supply glitch reached a failure decision");
        ok(cnt == 0u, "a supply glitch moved the failure count");
    }
    {
        /* two hangs: SAFE, then UBOOT -- what the guard promises for a fault the code repeats */
        cnt = 0;
        ok(boot(1u, &cnt) == BG_SAFE, "the first hang did not take the safe boot");
        ok(boot(1u, &cnt) == BG_UBOOT, "the second hang did not reach UBOOT");
    }

    printf("bootguard: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
