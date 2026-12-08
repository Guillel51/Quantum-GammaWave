/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * (3.3.39) THE DRUM BARS AS DATA, NOT AS POINTERS. song_dice.c's DRUM_BAR was 128 `const char *` (512 B of
 * 32-bit pointers in XIP) pointing at 128 literals of 17 bytes; a bar is 16 steps and each step is one of four
 * symbols ('.' nothing, 'x' a hit, 'a' accented, 'g' a ghost: three times in four), so a bar is 32 bits. The
 * bars that repeat are stored once (44 of the 128), and the table is an 8-bit index into them: 304 B instead
 * of 1 260 B, and the reader is one shift and a table of four characters.
 *
 * The strings this was made from are kept in tests/drum_bars_test.c, which decodes every entry and compares it
 * with the bar it must play: a wrong bit here changes the drums, so it is checked rather than trusted.
 */
#ifndef DRUM_BARS_H
#define DRUM_BARS_H

#include <stdint.h>

#define NBAR_BITS 44u

/* the 44 distinct bars, step 0 in the two lowest bits */
static const uint32_t BAR_BITS[NBAR_BITS] = {
    0x01010101u, 0x01000100u, 0x00000000u, 0x11111111u,
    0x00110010u, 0x00104002u, 0x02000200u, 0x41000100u,
    0xDDDDDDDDu, 0x10000000u, 0x00001000u, 0x00100002u,
    0xC20CC200u, 0x10001000u, 0x00110041u, 0x020CC200u,
    0x11D111D1u, 0x00004000u, 0x01020102u, 0x03000300u,
    0x1013D013u, 0x10101010u, 0x04103040u, 0x00003000u,
    0x03000000u, 0x10301030u, 0x100C400Cu, 0x02020202u,
    0x0C300C30u, 0x30003000u, 0x00121002u, 0x00124002u,
    0xC2000200u, 0xD1D1D1D1u, 0x00000001u, 0x01003000u,
    0x00300000u, 0x21212121u, 0x00110001u, 0x00100010u,
    0x00011001u, 0x10100000u, 0x01101041u, 0x20202020u,
};
/* the rows the compiler's table had: [style][lane] -> a bar */
static const uint8_t BAR_IDX[16][8] = {
    {0, 1, 2, 3, 2, 2, 4, 2},
    {5, 6, 7, 8, 2, 9, 2, 10},
    {11, 12, 2, 3, 13, 2, 2, 2},
    {14, 15, 2, 16, 17, 2, 2, 2},
    {18, 2, 19, 20, 21, 2, 22, 23},
    {18, 2, 24, 21, 25, 2, 26, 2},
    {27, 2, 1, 8, 21, 2, 28, 29},
    {30, 6, 2, 3, 2, 2, 2, 2},
    {31, 32, 2, 33, 9, 2, 2, 2},
    {34, 2, 2, 2, 2, 2, 35, 36},
    {18, 6, 2, 37, 2, 2, 2, 2},
    {38, 1, 2, 8, 2, 2, 2, 2},
    {27, 2, 6, 8, 39, 2, 2, 2},
    {40, 1, 2, 3, 2, 2, 41, 42},
    {27, 6, 1, 21, 2, 2, 2, 2},
    {27, 6, 1, 43, 2, 2, 2, 2},
};
#define BAR_SYMBOLS ".xag"

/* step p of bar w: '.', 'x', 'a' or 'g' */
static char bar_ch(uint32_t w, uint32_t p) { return BAR_SYMBOLS[(w >> (2u * (p & 15u))) & 3u]; }

#endif
