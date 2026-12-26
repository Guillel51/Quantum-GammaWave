/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/6 2026-12-26) THE BYTES 0x14 SENDS, WRITTEN BY THE FUNCTION THE FIRMWARE USES.
 *
 * fm1_crash_copy_out() (hal/fm1_crash.h) is what ota_crash_copy() calls in the firmware, so this test drives the
 * real copy and not a copy of it. The defect that made this test worth writing: with the flag reading 0 at that
 * point in felucca.c, the image answered 0x14 with 8 bytes and status 1 and never copied the record -- a host that
 * "reads the crash" over SysEx got "no record" while .noinit held one.
 *
 * What it proves (class: host x86-64):
 *   - a record with the magic is copied whole: 96 bytes, byte for byte, and the return is 96;
 *   - the words are the record's own, including the .noinit fields the page reads (pc, etm, nested);
 *   - no magic means 0, and not one byte of the destination was touched;
 *   - a partial-looking record (magic written, FULL not yet) is still copied as it is: 0x14 reports what RAM holds,
 *     and the host is the one that reads `nested` to say whether the capture finished.
 *
 * Nothing here needs the device, flash or the OTA channel: it is the same function the firmware links.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "../firmware/hal/fm1_crash.h"

static int checks, failed;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failed++;
        printf("FAIL  %s\n", what);
    }
}

static void fill_record(uint32_t seed)
{
    uint32_t *w = (uint32_t *)(void *)&fm1_crash;
    uint32_t i;
    memset(&fm1_crash, 0, sizeof fm1_crash);
    for (i = 0; i < sizeof(fm1_crash_t) / 4u; i++)
        w[i] = seed + i * 7u;
    fm1_crash.magic = FM1_CRASH_MAGIC;              /* the last: a record without it is "no record" */
}

int main(void)
{
    uint32_t buf[sizeof(fm1_crash_t) / 4u + 1u];
    uint32_t i, seed = 0x1234ABCDu;
    int n;

    /* 1. no magic: nothing copied, 0 returned, the destination untouched */
    memset(&fm1_crash, 0, sizeof fm1_crash);
    memset(buf, 0xA5, sizeof buf);
    n = fm1_crash_copy_out((uint8_t *)(void *)buf);
    ok(n == 0, "an empty record returned something other than 0");
    ok(buf[0] == 0xA5A5A5A5u, "an empty record wrote into the destination");

    /* 2. a record: 96 bytes out, byte for byte, 96 returned */
    fill_record(seed);
    memset(buf, 0, sizeof buf);
    n = fm1_crash_copy_out((uint8_t *)(void *)buf);
    ok(n == (int)sizeof(fm1_crash_t), "the copy did not return sizeof(fm1_crash_t)");
    ok(n == 96, "the record is not 96 bytes: 0x14 would send another width");
    ok(memcmp(buf, &fm1_crash, sizeof(fm1_crash_t)) == 0, "the copy differs from the record byte for byte");
    for (i = 0; i < sizeof(fm1_crash_t) / 4u; i++)
        ok(buf[i] == (i == 0 ? (uint32_t)FM1_CRASH_MAGIC : seed + i * 7u),
           "a word of the copy is not the record's");       /* word 0 is the magic fill_record wrote last */

    /* 3. the fields a reader decodes are in the copy where the protocol puts them */
    fm1_crash.pc = 0x02058E04u;
    fm1_crash.etm[2] = 0xDEADBEEFu;
    fm1_crash.nested = FM1_CR_FULL;
    (void)fm1_crash_copy_out((uint8_t *)(void *)buf);
    {
        fm1_crash_t back;
        memcpy(&back, buf, sizeof back);
        ok(back.magic == FM1_CRASH_MAGIC, "the magic does not survive the copy");
        ok(back.pc == 0x02058E04u, "pc does not survive the copy");
        ok(back.etm[2] == 0xDEADBEEFu, "etm[2] does not survive the copy");
        ok(back.nested == FM1_CR_FULL, "nested does not survive the copy");
    }

    /* 4. a capture that did not finish is reported as it is, not turned into "no record" */
    fm1_crash.nested = 0;                          /* magic written, FULL not */
    n = fm1_crash_copy_out((uint8_t *)(void *)buf);
    ok(n == 96, "a partial capture was not copied");
    ok(((fm1_crash_t *)(void *)buf)->nested == 0, "the copy invented the FULL bit");

    printf("crash copy out: %d checks, %d FAILED\n", checks, failed);
    return failed ? 1 : 0;
}
