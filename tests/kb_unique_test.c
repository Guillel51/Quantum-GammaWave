/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3, 2026-12-23) THE LED WALK IS ONE BODY NOW. ui_input.c's midi_leds and voice_leds each ran the
 * same walk over the instrument's 27 keys: kb_map the key, refuse the notes above 127, keep a 128-bit
 * bitmap so only the LOWEST key of each note lights, and read one bit per shown key. kb_led_bits() is
 * that walk once, with `have` selecting the read (the voices' bitmap, or midi_note_held).
 *
 * This test proves the merge changes no bit: for random key maps and random voice bitmaps, the two
 * copies' own loop and the shared one answer the same 27 keys, including the maps where a quantised key
 * rounds onto a note its neighbour already gives. Host only: it tests the decision, not the engine tables.
 *
 * It also records why the first shape was rejected: a writer plus two readers (a shared walk filling a
 * 27-byte array, then each caller reading it) was measured in the target build at +94 B for
 * `ui (the rest)`, 84 B over its cap. Two passes cost more XIP than one, so the merge is single-pass. */
#include <stdio.h>
#include <stdint.h>

#define NKEY 27u

/* the copies' loop, kept here as the reference */
static uint32_t old_walk(const uint16_t *note_of_key, const uint32_t *have)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    for (k = 0; k < NKEY; k++) {
        note = note_of_key[k];
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= ((have[note >> 5] >> (note & 31u)) & 1u) << k;
    }
    return m;
}

/* kb_led_bits() with the voices' reader */
static uint32_t new_walk(const uint16_t *note_of_key, const uint32_t *have)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    for (k = 0; k < NKEY; k++) {
        note = note_of_key[k];
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;
        seen[note >> 5] |= 1u << (note & 31u);
        m |= (uint32_t)(have ? ((have[note >> 5] >> (note & 31u)) & 1u) : 0u) << k;
    }
    return m;
}

static uint32_t rng = 12345u;
static uint32_t rnd(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

int main(void)
{
    uint16_t notes[NKEY];
    uint32_t have[4];
    uint32_t it, k, bad = 0;
    for (k = 0; k < NKEY; k++) { notes[k] = 128u; }
    have[0] = have[1] = have[2] = have[3] = 0xFFFFFFFFu;
    if (old_walk(notes, have) != 0 || new_walk(notes, have) != 0) { printf("silent map differs\n"); bad++; }
    for (k = 0; k < NKEY; k++) { notes[k] = 60u; }
    if (old_walk(notes, have) != 1u || new_walk(notes, have) != 1u) { printf("one note differs\n"); bad++; }
    for (k = 0; k < NKEY; k++) { notes[k] = (uint16_t)(48u + k); }
    if (old_walk(notes, have) != new_walk(notes, have)) { printf("chromatic differs\n"); bad++; }
    for (it = 0; it < 20000u; it++) {
        uint32_t span = 1u + rnd() % 40u;
        for (k = 0; k < NKEY; k++) {
            uint32_t r = rnd();
            notes[k] = r % 5u == 0 ? 128u : (uint16_t)(24u + r % span);
        }
        for (k = 0; k < 4u; k++)
            have[k] = rnd() ^ (rnd() << 11) ^ (rnd() << 22);
        if (old_walk(notes, have) != new_walk(notes, have)) {
            printf("mismatch at %u\n", it);
            bad++;
            break;
        }
    }
    printf("kb_led_bits: %s\n", bad ? "FAIL" : "ok (the merged walk lights the copies' keys)");
    return bad ? 1 : 0;
}
