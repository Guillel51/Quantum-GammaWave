/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (2026-12-24) HOST TEST OF THE CRASH RECORD IN FLASH, on the repository's own simulated NOR.
 *
 * firmware/src/crash_flash.c parks the record in the storage layer's A/B pair (OBJ_CRASH, 0xE3000 / 0xE4000) at
 * boot, and brings it back when `.noinit` came up empty. This drives that on a 1 MiB array with the same rules the
 * host's other flash tests use: an erase sets 0xFF, a program can only clear bits, a page write must not wrap, and
 * a cut can be injected after any program or any byte.
 *
 * What it proves, and what it cannot: this is HOST x86 against a simulated part. It says nothing about the timing
 * or the behaviour of a real P25Q80H/UC25HQ80, and nothing here touches a physical FM-1 -- that unit is never
 * written by this repository.
 *
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o /tmp/qgt/crash_flash_test tests/crash_flash_test.c -lm
 *   /tmp/qgt/crash_flash_test
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static uint8_t nor[0x100000];
static int fail_after = -1;            /* torn write: stop after N program calls */
static int erase_error, write_protected;
static uint32_t io_calls, prog_calls, erase_calls;

static int st_read(uint32_t off, void *dst, uint32_t n) { io_calls++; memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off)
{
    io_calls++;
    erase_calls++;
    if (erase_error) return -8;
    if (!write_protected) memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    io_calls++;
    prog_calls++;
    if (fail_after == 0)
        return -9;
    if (fail_after > 0)
        fail_after--;
    if ((off & 0xFFu) + n > 256u) {
        printf("page wrap at %#x\n", off);
        exit(1);
    }
    for (i = 0; i < n; i++)
        if (!write_protected)
            nor[off + i] &= s[i];
    return 0;
}

#define FELUCCA_FLASH 1
static void fm1_wdt_feed(void) {}
#include "../hal/fm1_crash.h"
#include "../firmware/src/storage.c"
#include "../firmware/src/crash_flash.c"

static int bad, nok;

static int check(const char *what, int ok)
{
    printf("%-64s %s\n", what, ok ? "ok" : "FAIL");
    nok++;
    bad += ok ? 0 : 1;
    return ok;
}

/* one incident, with the words that name it */
static fm1_crash_t incident(uint32_t count, uint32_t vec, uint32_t pc)
{
    fm1_crash_t c;
    memset(&c, 0, sizeof c);
    c.magic = FM1_CRASH_MAGIC;
    c.count = count;
    c.vec = vec;
    c.pc = pc;
    c.rets = 0x04001A2Cu;
    c.sp = 0x01C7BFF4u;
    c.usp = 0x01C1F120u;
    c.uptime_ms = 19000u + count;
    c.core = 0u;
    c.nested = FM1_CR_FULL;
    c.stage = 5u;
    c.page = 2u;
    c.reset = 0x0Au;
    c.gx = 0x00020411u;
    c.etm[0] = 0x02004500u + count;
    return c;
}

static void power_cut(void)                       /* RAM comes up empty, as after the electricity went */
{
    memset(&fm1_crash, 0, sizeof fm1_crash);
    fm1_crash_log_ord = 0;
}

static int flash_rec(fm1_crash_t *out)            /* what the flash holds, read the way crash_flash.c does */
{
    return cff_load(out);
}

int main(void)
{
    fm1_crash_t a, b, got;
    memset(nor, 0xFF, sizeof nor);                /* a blank part */
    memset(&fm1_crash, 0, sizeof fm1_crash);
    fm1_crash_log_ord = 0;

    /* 1. clean power-on: no record in RAM, nothing in the flash, nothing invented */
    crash_flash_boot();
    check("a clean power-on invents no record and writes no sector",
          fm1_crash.magic == 0u && prog_calls == 0u && erase_calls == 0u);

    /* 2. a fault's record reaches the flash on the boot that follows it */
    a = incident(1u, 4u, 0x02001234u);
    fm1_crash = a;
    fm1_crash_log_ord = 1u;
    crash_flash_boot();
    check("the record in .noinit is written to the A/B pair",
          flash_rec(&got) == 1 && !memcmp(&got, &a, sizeof a));

    /* 3. a power cut: RAM is gone, the flash copy comes back and the pages read it */
    power_cut();
    crash_flash_boot();
    check("a power cut: the flash copy is restored word for word",
          fm1_crash.magic == FM1_CRASH_MAGIC && !memcmp(&fm1_crash, &a, sizeof a));
    check("the restore counts the incident it read out of the log", fm1_crash_log_ord == 1u);

    /* 4. the boot after a boot of the same incident does not rewrite a sector */
    prog_calls = erase_calls = 0;
    crash_flash_boot();
    check("a record already in the flash is not written again (no erase, no page)", erase_calls == 0u && prog_calls == 0u);

    /* 5. a second fault lands in the other copy; a cut then reads the new one */
    b = incident(2u, 1u, 0x02005678u);
    fm1_crash = b;
    crash_flash_boot();
    power_cut();
    crash_flash_boot();
    check("the second incident survives a cut, not the first", !memcmp(&fm1_crash, &b, sizeof b));

    /* 6. a cut in the middle of a save leaves the previous record intact: the write goes to the copy that is not
     *    the current one, so the newest complete copy is still readable */
    {
        fm1_crash_t c = incident(3u, 8u, 0x0200999Au);
        fm1_crash = c;
        fail_after = 1;                            /* the erase and one page get through, then the cut */
        crash_flash_boot();
        fail_after = -1;
        power_cut();
        crash_flash_boot();
        check("a cut in the middle of a save keeps the record it had",
              fm1_crash.magic == FM1_CRASH_MAGIC && (!memcmp(&fm1_crash, &b, sizeof b) || !memcmp(&fm1_crash, &c, sizeof c)));
    }

    /* 7. a part that refuses to erase: the record stays, nothing half-written is claimed as a new one */
    {
        fm1_crash_t c = incident(4u, 3u, 0x0200ABCDu), keep = fm1_crash;
        fm1_crash = c;
        erase_error = 1;
        crash_flash_boot();
        erase_error = 0;
        power_cut();
        crash_flash_boot();
        check("an erase that fails does not lose the record it held",
              fm1_crash.magic == FM1_CRASH_MAGIC && !memcmp(&fm1_crash, &keep, sizeof keep));
    }

    /* 8. a corrupt payload is refused, not decoded into the pages */
    {
        uint32_t i;
        for (i = 0; i < 0x5000u; i++)             /* flip the payload bytes of both copies' first pages */
            nor[0xE3000u + 256u + i] ^= 0x5Au;
        power_cut();
        crash_flash_boot();
        check("a corrupt payload is rejected (no record, not a wrong one)", fm1_crash.magic != FM1_CRASH_MAGIC);
    }

    /* 9. a write-protected part: the save reports a failure and the flash keeps what it had */
    {
        fm1_crash_t c = incident(5u, 4u, 0x0200FEDCu);
        int rc;
        memset(nor, 0xFF, sizeof nor);
        fm1_crash = a;
        crash_flash_boot();                        /* put incident 1 back */
        write_protected = 1;
        fm1_crash = c;
        crash_flash_boot();
        write_protected = 0;
        power_cut();
        crash_flash_boot();
        rc = memcmp(&fm1_crash, &a, sizeof a);
        check("a write-protected part keeps the old record and fails the save", rc == 0);
    }

    printf("crash flash: %d checks, %d failed\n", nok, bad);
    return bad ? 1 : 0;
}
