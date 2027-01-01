/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from MIDI clock contributions by ChanceTheMaker and keremimo (2026).
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Audio ISR state. Input timestamps keep USB/TRS jitter outside the render loop. */
static struct {
    uint32_t pos, rendered, last_ms, start_ms, rem, interval_ms;
    uint32_t pulse_samples, interp_q8, tempo_ms;
    uint8_t mode, have_pulse, tempo_valid, tempo_n;
} midi_clock;

/* (FASE 8) LIVE TEMPO CHANGE: keep the phase of what counts samples at the beat's rate when the
 * tempo moves while playing. ratio = new/old in Q12; protected positions only; a product fits 32
 * bits (slowest step 66 150 samples at BPM 40 x 24 576 max ratio < 2^32). The internal BPM and the
 * external clock pulse share it. */
static __attribute__((noinline)) void tempo_rescale(uint32_t old_beat, uint32_t new_beat)
{
    uint32_t i, r = (new_beat << 12) / old_beat;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if (t->seq_pos < (uint32_t)FS * 2u) t->seq_pos = (t->seq_pos * r + 2048u) >> 12;
        if (t->seq_off) t->seq_off = (t->seq_off * r + 2048u) >> 12;
        if (t->arp_pos && t->arp_pos < 0xFFFFFFFu) t->arp_pos = (t->arp_pos * r + 2048u) >> 12;
        if (t->arp_off) t->arp_off = (t->arp_off * r + 2048u) >> 12;
    }
    if (beat_pos < old_beat) beat_pos = (beat_pos * r + 2048u) >> 12;
    if (clk_pos < (uint32_t)FS * 2u) clk_pos = (clk_pos * r + 2048u) >> 12;
}
static __attribute__((noinline)) void midi_clock_transport(uint32_t status, uint32_t ms)
{
    if (status == 0xFAu) {                         /* Start: step zero */
        midi_clock.pos = midi_clock.rendered = midi_clock.rem = 0;
        midi_clock.have_pulse = midi_clock.tempo_valid = 0;
        midi_clock.interval_ms = 0;
        midi_clock.start_ms = ms;
        seq_start();
    } else if (status == 0xFBu) {                  /* Continue: preserve the step */
        midi_clock.pos = midi_clock.rendered;
        midi_clock.rem = 0;
        midi_clock.have_pulse = midi_clock.tempo_valid = 0;
        midi_clock.interval_ms = 0;
        midi_clock.start_ms = ms;
        if (!song.playing)
            motion_begin();
        song.playing = 1;
    } else if (status == 0xFCu) {
        seq_stop();
    }
}

static __attribute__((noinline)) void midi_clock_pulse(uint32_t ms)
{
    uint32_t q;
    if (!midi_clock.tempo_valid) {
        midi_clock.tempo_valid = 1;
        midi_clock.tempo_ms = ms;
        midi_clock.tempo_n = 0;
    } else if (++midi_clock.tempo_n == 6u) {
        uint32_t dt = ms - midi_clock.tempo_ms;
        midi_clock.tempo_ms = ms;
        midi_clock.tempo_n = 0;
        /* Six clocks are a quarter of a beat. Reject gaps and corrupt bursts. */
        if (dt >= 62u && dt <= 375u) {
            uint32_t old_beat = beat_samples(), new_beat = (uint32_t)FS * dt / 250u;
            if (song.playing && new_beat != old_beat)   /* (FASE 8: the same rescale as the internal tempo) */
                tempo_rescale(old_beat, new_beat);
            midi_beat_samples = new_beat;
            song.g[G_BPM] = (int16_t)clamp((int32_t)((15000u + dt / 2u) / dt), 40, 240);
        }
    }
    uint32_t beat = beat_samples();                 /* (FASE 6) one cache read for the three users below */
    if (song.playing) {
        if (midi_clock.have_pulse) {
            uint32_t interval = ms - midi_clock.last_ms;
            if (interval >= 8u && interval <= 80u)
                midi_clock.interval_ms = interval;
            uint32_t d;
            q = beat + midi_clock.rem;
            d = q / 24u;
            midi_clock.pos += d;
            midi_clock.rem = q - d * 24u;           /* one divide, no modulo */
        }
        midi_clock.have_pulse = 1;
    }
    midi_clock.pulse_samples = beat / 24u;
    if (!midi_clock.interval_ms)
        midi_clock.interval_ms = beat * 1000u / ((uint32_t)FS * 24u);
    midi_clock.interp_q8 = midi_clock.pulse_samples * 256u / midi_clock.interval_ms;
    midi_clock.last_ms = ms;
}

static uint32_t midi_clock_advance(uint32_t now)
{
    uint32_t target, elapsed, offset, n;
    if (!midi_clock.have_pulse)
        return 0;
    elapsed = now - midi_clock.last_ms;
    /* Interpolate to the next pulse, never across it before it arrives. */
    if (elapsed > midi_clock.interval_ms)
        elapsed = midi_clock.interval_ms;
    offset = elapsed * midi_clock.interp_q8 >> 8;
    if (offset >= midi_clock.pulse_samples)
        offset = midi_clock.pulse_samples - 1u;
    target = midi_clock.pos + offset;
    n = (int32_t)(target - midi_clock.rendered) > 0 ? target - midi_clock.rendered : 0u;
    if (n > (uint32_t)FS / 8u)
        n = (uint32_t)FS / 8u;
    midi_clock.rendered += n;
    return n;
}

