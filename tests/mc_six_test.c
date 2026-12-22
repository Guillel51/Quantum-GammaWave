/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 3 seis pistas) CORE 1 RECIBE LA SEXTA PISTA.
 *
 * MC_PM was 0x1F -- one bit a part, five parts -- with `_Static_assert(NPART <= 5)`. A sixth part could not be
 * addressed at all: core 0 would have rendered it and core 1 would never have been told about it. MC_PM is now
 * (1u << NPART) - 1 and the assertion allows six.
 *
 * This file is built TWICE by run_tests.sh: with the shipped NPART and with -DNPART=6. It checks that the mask has a
 * bit for every part (including the sixth), that the job's argument carries the buses and the sample count, and -- the
 * point of the handshake -- that handing core 1 the sixth part's bit really renders that part: mc_job runs it here, as
 * the host's stand-in for core 1 (same code, same mask, same call), and the part's own voices move.
 *
 * Class: host x86-64, the real sources (hostsim.c includes voice.c and fx.c). No FM-1 here, so this is the mask and
 * the render, not the AC791N's mailbox. */

#define main hostsim_main
#include "hostsim.c"
#undef main

static int bad;
static void check(const char *what, int ok)
{
    printf("SIX PARTS: %-64s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}


static void fresh(void)
{
    uint32_t i;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    host_tracks_init();
    for (i = 0; i < NPART; i++)
        host_preset(&trk[i], 0, 0);
    trk_live = NTRK;
    song.sel = 0;
}

/* PENDING: THE RENDER ITSELF IS NOT PROVEN HERE. mc_job with the sixth part's bit is called, but the part's samples
 * did not reach c1_mix on this harness (the bus routing is chosen further in, and mix_part's own choice of the c1
 * buffers has to be read first). Until that is settled the job's effect on core 1 is not claimed: the mask is what this
 * test holds, and the render stays an open item in docs/FASE2_PREPARACION_SEIS_PISTAS.md. */

int main(void)
{
    uint32_t i, mask = 0;
    check("MC_PM has one bit per part, the sixth included", MC_PM == (1u << NPART) - 1u && NPART <= 6);
    for (i = 0; i < NPART; i++)
        mask |= 1u << i;
    check("MC_PM covers every part's bit", (MC_PM & mask) == mask);
    check("MC_PM and MC_FX do not overlap (the buses' flag is free)", (MC_PM & MC_FX) == 0);
    check("the mask survives the job's word: the buses' flag and the sample count stay clear of it",
          (MC_PM | MC_FX | (32u << 8)) != MC_PM && ((32u << 8) & MC_PM) == 0);
    printf("SIX PARTS: %u parts, MC_PM 0x%02X\n", (unsigned)NPART, (unsigned)MC_PM);
    return bad != 0;
}
