/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
#include "bootguard.h"       /* (2026-12-26) bg_intentional: this TU is included at felucca.c:201, BEFORE main.c's
                             * include of the same header, so ota_commit could not see the helper without it */
/* The firmware side of ota.c (FELUCCA_OTA): clock and watchdog, erases and writes only inside the
 * OTA area, the progress screen, the commit (record into RAM, core reset). The host test
 * (ota_test.c) provides its own. */
/* (P0 2027-01-01) A WATCHDOG FEED IS A PROGRESS CLAIM. Feeding on every spin kept the unit alive while the main loop
 * sat in ota_read()/ota_wire_send() with TIMER5 frozen and the millisecond clock stopped. Every wait calls ota_now_ms()
 * on each pass, so the feed lives here and only happens when fm1_ms has moved: a live clock is real progress of the OTA
 * wait; a stopped one lets the watchdog act. ota_idle() stays the test/target hook that advances time in host tests. */
static uint32_t ota_now_ms(void)
{
    static uint32_t last;
    uint32_t now = fm1_ms;
    if (now != last) fm1_wdt_feed();
    last = now;
    return now;
}
static void ota_idle(void) {}
static int ota_in_area(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t off)
{
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu))
        return -8;
    audio_silence();
    return fl_erase4k(off);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    if (!ota_in_area(off, n))
        return -8;
    return fl_write(off, p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return st_read(off, p, n); }
/* 0x12/0x13: the NOR's own id and a raw read. fl_read_ram runs from .ram_text,
 * so it is safe while XIP is off; IRQs are off for one 256-byte read (~40 us at
 * 50 MHz SPI), well inside the 725 us render block. Read-only: no WEL, no erase. */
/* (v3.5.6) IRQs OFF, LIKE EVERY OTHER SFC ENTRY POINT. fl_jedec_ram runs with SFC_CON cleared -- no XIP at all --
 * and this call had no irq_save: the 10 kHz TIMER5 tick fired inside that window (~40 us) and fetched its own
 * first instruction from a flash the SFC was not serving. That fetch fails as "PC out of range" at the handler's
 * entry, which is the shape of the two red screens this build is chasing (pc = isr_timer5+2). The window is one
 * 256-byte read, so the render block loses nothing: it is the same mask st_read and st_erase already take. */
/* (FASE 2/10 2026-12-26) THE WINDOW THIS CALL OPENS IS ALSO ONE IT CLOSES.
 * fl_enter() raises FM1_CR_INFLASH after SFC_CON = 0 and fl_exit() documents that the CALLER restores the byte it
 * found -- fl_erase4k, fl_read and fl_write all do. This call went straight to the RAM entry point and restored
 * nothing, so one 0x12 (or one JEDEC read by the loader) left INFLASH up for the rest of the run. The boot ORs that
 * byte into the record's `nested` (main.c) and the crash page prints /XIP from it, so every later record claimed a
 * flash window whether or not one was open when the unit stopped -- the stale mark the owner asked about, and enough
 * to make the /XIP of a capture unreadable. The pair is the same one the other three entry points keep. */
static uint32_t ota_jedec(void)
{
    uint32_t f = irq_save();
    uint8_t m0 = fm1_cr_marks;
    uint32_t id = FL_FAR(fl_jedec_ram)();
    irq_restore(f);
    fm1_cr_marks = m0;
    return id;
}
/* (FASE 2/10 2026-12-26) ONE MASK PAIR, NOT TWO. This wrapper took the mask and fl_read took it again inside (it
 * saves the flag, marks IROFF and restores the byte it found). The outer pair masked nothing the inner one did not,
 * and `storage + ota` is the module that pays: the pairs around fl_jedec and st_erase of this phase put it at
 * 19 602 of 19 600 B, and this duplicate is 8 of them. */
static int ota_rawread(uint32_t off, void *p, uint32_t n)
{
    return fl_read(off, p, n);
}
static void ota_show(uint32_t step, int32_t code)
{
    static const char *const STEP[] = {"", "PACKAGE", "CHECK HEAD", "LOADER", "CONFIRM", "RESTART"};
    char b[24];
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 92, 240, &AF_M, "UPDATE", T_TEXT, 1);
    if (step < 9u) {
        draw_text_box(0, 124, 240, &AF_S, STEP[step < 6u ? step : 0], T_THEME, 1);
        return;
    }
    if (code == 1)
        str_cpy(b, "DRY RUN OK", sizeof b);
    else {
        uint32_t k = 0, v = (uint32_t)-code;
        str_cpy(b, "FAILED  -", sizeof b);
        while (b[k])
            k++;
        if (v >= 10u)
            b[k++] = (char)('0' + v / 10u);
        b[k++] = (char)('0' + v % 10u);
        b[k] = 0;
    }
    draw_text_box(0, 124, 240, &AF_S, b, T_THEME, 1);
    /* (FASE 3, 2026-12-23) THE FAILED SCREEN'S SECOND AND A HALF IS FED. This was one fm1_delay_ms(1500)
     * with no watchdog feed: 1.5 s of a wait that proves nothing, on the one path where a reset loses the
     * screen the owner is reading. 1 500 ms is below the 8 s window on its own, so it could not reset the
     * unit by itself -- but it added a second and a half to whatever came before it, and nothing fed in
     * between. Fifteen 100 ms steps with a feed each: the same 1 500 ms, and a bound of 100 ms on any one
     * unfed stretch. tests/blocking_waits_test.py checks that no delay of a second or more is unfed. */
    {
        uint32_t k;
        for (k = 0; k < 15u; k++) {
            fm1_delay_ms(100u);
            fm1_wdt_feed();
        }
    }
}
static void ota_commit(const uint8_t *parm)
{
    bg_intentional(&bootguard.pending);                 /* intentional reset: the loader's own reset is not a failure */
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);                             /* record into RAM, core reset (fm1_sys.h) */
}
