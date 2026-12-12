/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MASTER (#137): the pot read before the audio starts, so the first block plays at its level (it was 2048, about
 * 70 % of the knob, until the main loop's first read after the splash, then a 1/8-per-frame glide from mid-scale:
 * the keys, live from the audio ISR at once, sounded loud under the splash with the knob turned down).
 * master_knob: the pot x16, smoothed per UI frame (master_poll) */
static int32_t master_knob = 512 * 16;
static void master_poll(void)
{
    int32_t a = fm1_adc_read(FM1_ADC_MASTER);
    if (a >= 0) {
        /* (FASE 3 VISUAL v3.4.10) THE POT RAISES A DISC FOR 1.5 s WHEN IT IS TURNED. Only a real move sets the
         * stamp: the smoothed value is compared with the raw reading, so the glide after a jump, the noise of the
         * converter and the frame where nothing happened do not keep the overlay up. It costs one compare per
         * frame and nothing else: the disc is drawn by ui_graph only while its window is open. */
        if ((a * 16 - master_knob) > 96 || (master_knob - a * 16) > 96) {
            ui.master_pop_ms = fm1_ms ? fm1_ms : 1u;
            ui.master_pop_v = (uint16_t)master_of_pot((uint32_t)a);
        }
        master_knob += (a * 16 - master_knob) / 8;
        song.master_q12 = master_of_pot((uint32_t)(master_knob / 16));
    }
}
/* power-on (main.c), before audio_init: the knob as it stands, no glide */
static void master_boot(void)
{
    uint32_t i;
    (void)fm1_adc_read(FM1_ADC_MASTER);                 /* (the first conversion after the pin setup: dropped) */
    for (i = 0; i < 3u; i++) {
        int32_t a = fm1_adc_read(FM1_ADC_MASTER);
        if (a >= 0) {
            master_knob = a * 16;
            song.master_q12 = master_of_pot((uint32_t)a);
            return;
        }
    }                                                   /* (no reading: felucca_init's level, the loop glides on) */
}
