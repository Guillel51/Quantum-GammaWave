/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (3.3.40) THE BOOT BLOCK, EXPANDED BY THE DECODER THAT SHIPS IN THE IMAGE.
 *
 * tools/build.py packs .ram_text and .data into .boot_blob and then proves the blob expands to what the raw link
 * would have copied -- but it proves it with the Python decoder (tools/lz4blk.py), not with the C one main.c
 * calls at boot. This test closes that gap: it links firmware/src/lz4_tab.c with FELUCCA_BOOT_LZ4 (the same code,
 * the same flag the second pass uses), expands the blob that was just generated, and compares the output with the
 * FNV-1a hashes bootpack.py wrote beside it -- the hashes of the raw link's own sections.
 *
 * What it proves: the decoder the image boots with turns today's blob into today's code and data, byte for byte.
 * What it does NOT prove: that the AC791N runs it -- that needs the unit. The class of this run is HOST, on bytes
 * the AC791N link produced.
 *
 * BLOCKED, not passed, when build/gen/boot_blob.h is not there: this host cannot build pi32v2, so there is no blob
 * to test. It only makes sense in CI, after the target build (or on a checkout with one). */
#include <stdint.h>
#include <stdio.h>

#include "boot_blob.h"
#include "../firmware/src/lz4_tab.c"          /* lz4_expand() and lz4_boot_expand() under FELUCCA_BOOT_LZ4 */

static uint32_t fnv(const uint8_t *p, uint32_t n)
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

int main(void)
{
    static uint8_t rt[BOOT_LZ4_RT_LEN], data[BOOT_LZ4_DATA_LEN];
    int bad = 0;
    /* the layout main.c reads: four u32, then the two streams, the second one right after the first */
    lz4_boot_expand(rt, BOOT_LZ4 + 16, BOOT_LZ4_RT_CLEN);
    lz4_boot_expand(data, BOOT_LZ4 + 16 + BOOT_LZ4_RT_CLEN, BOOT_LZ4_DATA_CLEN);
    if (fnv(rt, sizeof rt) != BOOT_LZ4_RT_FNV) {
        printf("boot lz4: FAIL -- .ram_text does not expand to the %u B the raw link had (fnv %08x, want %08x)\n",
               (unsigned)sizeof rt, (unsigned)fnv(rt, sizeof rt), (unsigned)BOOT_LZ4_RT_FNV);
        bad = 1;
    } else
        printf("boot lz4: .ram_text  %u B from %u B, fnv %08x ok\n", (unsigned)sizeof rt,
               (unsigned)BOOT_LZ4_RT_CLEN, (unsigned)BOOT_LZ4_RT_FNV);
    if (fnv(data, sizeof data) != BOOT_LZ4_DATA_FNV) {
        printf("boot lz4: FAIL -- .data does not expand to the %u B the raw link had (fnv %08x, want %08x)\n",
               (unsigned)sizeof data, (unsigned)fnv(data, sizeof data), (unsigned)BOOT_LZ4_DATA_FNV);
        bad = 1;
    } else
        printf("boot lz4: .data      %u B from %u B, fnv %08x ok\n", (unsigned)sizeof data,
               (unsigned)BOOT_LZ4_DATA_CLEN, (unsigned)BOOT_LZ4_DATA_FNV);
    printf("boot lz4: %s -- %u B of boot block in %u B of .boot_blob, expanded by the image's own decoder\n",
           bad ? "FAILED" : "ok", (unsigned)(BOOT_LZ4_RT_LEN + BOOT_LZ4_DATA_LEN), (unsigned)BOOT_LZ4_CLEN);
    return bad;
}
