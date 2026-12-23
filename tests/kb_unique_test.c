/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3, 2026-12-23) THE TWO LED WALKS ARE ONE WALK. ui_input.c's midi_leds and voice_leds each
 * walked the instrument's 27 keys, refused the notes above 127 and kept a 128-bit bitmap so that
 * only the LOWEST key of each note lights, then read one thing per shown key. The walk and the
 * bitmap are kb_unique() now. This test proves the merge changes no bit: for random key maps and
 * random payloads, the two copies' answers and the shared one agree key for key, including the
 * maps where a quantised key rounds onto a note its neighbour already gives.
 *
 * Host only: it tests the decision the two copies made, not the firmware's engine tables. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define NKEY 27u

/* the old midi_leds / voice_leds walk, kept here as the reference: the same lines both copies had */
static uint32_t old_walk(const uint16_t *note_of_key, const uint8_t *payload)
{
    uint32_t k, note, m = 0, seen[4] = {0, 0, 0, 0};
    for (k = 0; k < NKEY; k++) {
        note = note_of_key[k];
        if (note > 127u || ((seen[note >> 5] >> (note & 31u)) & 1u))
            continue;                                   /* (silent, or a lower key gives it) */
        seen[note >> 5] |= 1u << (note & 31u);
        m |= (uint32_t)payload[k] << k;
    }
    return m;
}

/* firmware/src/ui_input.c's kb_unique(), plus the loop each caller keeps */
static uint32_t new_walk(const uint16_t *note_of_key, const uint8_t *payload)
{
    uint8_t out[27];
    uint32_t k, note, n = 0, seen[4] = {0, 0, 0, 0}, m = 0;
    for (k = 0; k < NKEY; k++) {
        note = note_of_key[k];
        out[k] = 128u;
        if (note < 128u && !((seen[note >> 5] >> (note & 31u)) & 1u)) {
            seen[note >> 5] |= 1u << (note & 31u);
            out[k] = (uint8_t)note;
            n++;
        }
    }
    if (!n)
        return 0;
    for (k = 0; k < NKEY; k++)
        if (out[k] < 128u)
            m |= (uint32_t)payload[k] << k;
    return m;
}

static uint32_t rng = 12345u;
static uint32_t rnd(void) { rng = rng * 1103515245u + 12345u; return rng >> 8; }

int main(void)
{
    uint16_t notes[NKEY];
    uint8_t pay[NKEY];
    uint32_t it, k, bad = 0;
    /* the fixed cases first: everything silent, everything one note, one note on every key */
    for (k = 0; k < NKEY; k++) { notes[k] = 128u; pay[k] = 1; }
    if (old_walk(notes, pay) != 0 || new_walk(notes, pay) != 0) { printf("silent map differs\n"); bad++; }
    for (k = 0; k < NKEY; k++) { notes[k] = 60u; pay[k] = 1; }
    if (old_walk(notes, pay) != 1u || new_walk(notes, pay) != 1u) { printf("one note differs\n"); bad++; }
    for (k = 0; k < NKEY; k++) { notes[k] = (uint16_t)(48u + k); pay[k] = 1; }
    if (old_walk(notes, pay) != new_walk(notes, pay)) { printf("chromatic differs\n"); bad++; }
    /* random: notes on a small set so duplicates are common, payload random */
    for (it = 0; it < 20000u; it++) {
        uint32_t span = 3u + rnd() % 40u;
        for (k = 0; k < NKEY; k++) {
            uint32_t r = rnd();
            notes[k] = r % 5u == 0 ? 128u : (uint16_t)(24u + r % span);
            pay[k] = (uint8_t)(rnd() & 1u);
        }
        if (old_walk(notes, pay) != new_walk(notes, pay)) {
            printf("mismatch at %u\n", it);
            bad++;
            break;
        }
    }
    printf("kb_unique: %s\n", bad ? "FAIL" : "ok (the two walks and the shared one agree)");
    return bad ? 1 : 0;
}
