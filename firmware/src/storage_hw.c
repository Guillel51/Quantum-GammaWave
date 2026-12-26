/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The firmware side of storage.c (FELUCCA_FLASH): flash reads in short IRQ-off windows so the
 * audio keeps up, erases and writes only inside the storage areas, the audio buffer silenced
 * first. The host tests (storage_test.c) provide their own st_* on a simulated NOR. */
static uint8_t flash_ok;                 /* JEDEC id matched at boot (persist_boot) */
static int st_read(uint32_t off, void *dst, uint32_t n)   /* 256-byte IRQ-off windows: audio keeps up */
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = fl_read(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
static void audio_silence(void)                 /* IRQs off: the DMA would loop stale audio (buzz) */
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}
/* (FASE 2/10 2026-12-26) THE ERASE CALLS THE RAM ENTRY POINT, SO IT OWES THE MARK PAIR.
 * fl_enter() raises FM1_CR_INFLASH and fl_exit() leaves the restore to the caller (fl_erase4k, fl_read, fl_write
 * do it). This one did not, so one erase -- which happens on every settings, autosave and reel write -- left the
 * byte saying "flash window open" for the rest of the run, and the boot stamps /XIP on the next record from it. */
static int st_erase(uint32_t off)
{
    uint32_t f;
    uint8_t m0;
    int rc;
    if (!FL_STORE_OK(off, 0x1000u))
        return -8;
    f = irq_save();
    m0 = fm1_cr_marks;
    audio_silence();
    rc = FL_FAR(fl_erase4k_ram)(off);
    irq_restore(f);
    fm1_cr_marks = m0;
    return rc;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    if (!FL_STORE_OK(off, n))                   /* only inside the storage areas */
        return -8;
    return fl_write(off, src, n);
}
