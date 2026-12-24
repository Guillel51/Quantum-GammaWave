/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (2026-12-24) THE CRASH RECORD SURVIVES A POWER CUT.
 *
 * The record has always lived in `.noinit` (hal/fm1_crash.h): it survives a reset, and that window is exactly full
 * (15 696/15 696 B), so nothing else can be added to it. A power cut clears RAM, so a record that only lived there
 * was gone with the electricity.
 *
 * This is where it goes: the storage layer's own object (`storage.c`, OBJ_CRASH) over its A/B sectors
 * 0xE3000 / 0xE4000 with the 256-byte commit record written LAST and read back (crc32 of the payload, seq of the
 * copies, the newest valid copy wins). That buys the property the layer is built for: a cut in the middle of a
 * save leaves the other copy intact, and a cut in the middle of an erase leaves the other sector untouched.
 *
 * WHY THE WRITE IS HERE AND NOT IN THE FAULT HANDLER. The handler runs from XIP and a flash erase or program
 * switches XIP off for milliseconds, so no fault path may reach it -- `tests/isr_flash_test.py` is the rule that
 * keeps every handler out of the flash, and it stays true: this module is called from `fm1_main()` at boot, once,
 * after the hang record of the last run has been built and before the crash page is decided.
 *
 * The sectors are inside `FL_OTA_LO..FL_OTA_HI`, the update window QG already owns (`fm1_flash.h`), which the
 * staging of the next update overwrites: an update replaces this firmware and clears the record with it. That is
 * the trade for not touching user data, and it is the only pair of sectors QG owns that no project, song, reel,
 * preset, autosave or setting uses. `tests/crash_flash_test.c` runs this module on the host against the
 * repository's simulated NOR: a save, a reboot, a cut in the middle of a save, a cut in the middle of an erase, a
 * corrupt payload and a part that refuses to write. Nothing here touches a physical FM-1.
 */
#if FELUCCA_FLASH

#define CFF_MAGIC 0x46435253u                    /* "SRCF": a blob this file wrote, not random flash */

typedef struct {
    uint32_t magic;                              /* CFF_MAGIC */
    uint32_t ord;                                /* fm1_crash_log_ord at the save, for the console's `crash` */
    fm1_crash_t rec;                             /* the record, word for word */
} cff_t;

/* the words that name ONE incident: two captures of the same fault write the same six, and a second fault of the
 * same vector at the same PC still differs in count */
static int cff_same(const fm1_crash_t *a, const fm1_crash_t *b)
{
    return a->magic == b->magic && a->count == b->count && a->vec == b->vec && a->pc == b->pc &&
           a->nested == b->nested && a->uptime_ms == b->uptime_ms;
}

static int cff_load(fm1_crash_t *out)            /* 1: a record came back, 0: nothing valid there */
{
    cff_t b;
    if (st_load(OBJ_CRASH, &b, sizeof b) != (int)sizeof b)
        return 0;                                /* neither copy valid: no flash, erased by an update, or torn */
    if (b.magic != CFF_MAGIC || b.rec.magic != FM1_CRASH_MAGIC || b.rec.count == 0u)
        return 0;                                /* the blob or the record inside it is not one of ours */
    *out = b.rec;
    return 1;
}

static int cff_save(const fm1_crash_t *c)        /* 0: in the flash; -1: the part refused (reported, not hidden) */
{
    cff_t b;
    b.magic = CFF_MAGIC;
    b.ord = fm1_crash_log_ord;
    b.rec = *c;
    return st_save(OBJ_CRASH, &b, sizeof b) == 0 ? 0 : -1;
}

/* at boot, once, from fm1_main():  the RAM record goes to the flash if it is not there yet, and the flash record
 * comes back to RAM when the power cut took it. Either way the boot that follows reads ONE record, the same one the
 * red page, the console's `crash` and the second page decode. */
static void crash_flash_boot(void)
{
    fm1_crash_t back;
    if (fm1_crash.magic == FM1_CRASH_MAGIC) {
        /* a reset kept the record: it is this run's evidence, so the flash must hold it. Compared word for word
         * first, so a boot that follows a boot of the same incident does not erase a sector for nothing. */
        if (!cff_load(&back) || !cff_same(&back, &fm1_crash))
            (void)cff_save(&fm1_crash);
        return;
    }
    /* a power cut: `.noinit` holds whatever the part left, so the flash copy is the only record there is. Brought
     * back before `cr_boot_show()` and the hang path read it, so the pages and `crash` answer as after a reset. */
    if (cff_load(&back)) {
        *(fm1_crash_t *)(void *)&fm1_crash = back;
        fm1_crash_log_ord++;                     /* one more incident read out of the log, as the write side counts */
    }
}

#else   /* FELUCCA_FLASH=0: no storage at all, so the record stays in .noinit and this boot does nothing */
static void crash_flash_boot(void) { }
#endif
