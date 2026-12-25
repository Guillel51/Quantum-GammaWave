/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 5/10 2026-12-25) WHERE THE AUDIO BLOCK'S CALLS GO, COUNTED ON THE REAL SOURCES.
 *
 * The phase asks what the block spends its time on. A clock on the host deschedules the process (load_max_test.c
 * documents why one run's maximum is noise), so this measures the thing that does not depend on the scheduler: HOW
 * MANY TIMES EACH FUNCTION IS CALLED per block. A helper called once per frame per part is 192 calls per block with
 * six parts; one called once per block is 1.
 *
 * Built with -finstrument-functions and -fno-inline, every function announces itself. -fno-inline is the tool's own
 * distortion and is stated: the real build inlines some of these away, so this ranks the calls, it does not time them.
 *
 *   clang -O1 -w -fno-inline -finstrument-functions -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests \
 *         -o build/host/prof_calls tests/prof_calls.c -lm
 *   build/host/prof_calls > /tmp/calls.txt && llvm-nm -n --defined-only build/host/prof_calls > /tmp/nm.txt
 *   (then tools/prof_calls_report.py pairs them)
 *
 * Class: HOST CALL COUNTS, not device time. It does not assert anything and it does not fail.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PROF_MAX 40000u
static uintptr_t prof_addr[PROF_MAX];
static uint32_t prof_n[PROF_MAX];
static uint32_t prof_used;
static int prof_on;

void __cyg_profile_func_enter(void *fn, void *caller) __attribute__((no_instrument_function));
void __cyg_profile_func_exit(void *fn, void *caller) __attribute__((no_instrument_function));

static void prof_anchor(void) __attribute__((no_instrument_function));  /* the image moves at every run (ASLR): the
                                                                       * address kept is the OFFSET from here, so the
                                                                       * report can turn it back into a name */
void __cyg_profile_func_enter(void *fn, void *caller)
{
    uint32_t i;
    uintptr_t off = (uintptr_t)fn - (uintptr_t)&prof_anchor;
    (void)caller;
    if (!prof_on)
        return;
    for (i = (uint32_t)((off >> 3) * 2654435761u) % PROF_MAX;
         prof_addr[i] && prof_addr[i] != off; i = (i + 1u) % PROF_MAX)
        ;
    if (!prof_addr[i]) {
        if (prof_used == PROF_MAX)
            return;
        prof_addr[i] = off;
        prof_used++;
    }
    prof_n[i]++;
}
void __cyg_profile_func_exit(void *fn, void *caller)
{
    (void)fn;
    (void)caller;
}
static void prof_anchor(void)
{
}

#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t o[2 * CTL];

int main(void)
{
    static uint32_t i, blocks = 64u, ntop = 0, k, total = 0;
    static struct { uintptr_t a; uint32_t n; } top[40];
    setvbuf(stdout, NULL, _IONBF, 0);
    host_tracks_init();
    for (i = 0; i < NPART; i++) {
        host_preset(&trk[i], i % 6u, 0u);
        trk[i].p[P_LEVEL] = 100;
    }
    transport_req = 1;                       /* the sequencer running, every part busy */
    for (i = 0; i < 12u; i++)                /* and the pool full: keys held across the parts */
        input_on(&trk[i % NPART], (uint32_t)(48 + i), 110);
    for (i = 0; i < 8u; i++)                 /* a warm-up block outside the count (first-touch, caches) */
        mix_block(o, CTL);
    prof_on = 1;
    for (i = 0; i < blocks; i++)
        mix_block(o, CTL);
    prof_on = 0;
    for (i = 0; i < PROF_MAX; i++) {
        if (!prof_addr[i])
            continue;
        total += prof_n[i];
        if (ntop < 40u) {
            top[ntop].a = prof_addr[i];
            top[ntop].n = prof_n[i];
            ntop++;
        } else {
            uint32_t lo = 0;
            for (k = 1; k < ntop; k++)
                if (top[k].n < top[lo].n)
                    lo = k;
            if (prof_n[i] > top[lo].n) {
                top[lo].a = prof_addr[i];
                top[lo].n = prof_n[i];
            }
        }
    }
    for (i = 1; i < ntop; i++) {
        uintptr_t a = top[i].a;
        uint32_t n = top[i].n;
        for (k = i; k > 0u && top[k - 1u].n < n; k--) {
            top[k].a = top[k - 1u].a;
            top[k].n = top[k - 1u].n;
        }
        top[k].a = a;
        top[k].n = n;
    }
    printf("blocks %u  calls %u  distinct %u\n", blocks, total, prof_used);
    for (i = 0; i < ntop; i++)
        printf("%08lx %9u %8.1f\n", (unsigned long)(uint32_t)(int32_t)(intptr_t)top[i].a, top[i].n,
               (double)top[i].n / (double)blocks);
    return 0;
}
