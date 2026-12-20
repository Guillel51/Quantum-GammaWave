/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1, 2026-12-20) HOW DEEP THE RESTORE + DRAW PATH GOES ON THE STACK, MEASURED ON HOST.
 *
 * The Bug #113 report has the CPU taking a return to an address no image has, with SP 01C7BFFC and STK 1312.
 * A stack that overflows its window is one way for a return word to be gone, so the question is concrete: how
 * many bytes does the path a project load runs -- restore_runtime, the engines, the sequencer, the pages and the
 * sweep that draws them -- put under the caller's frame?
 *
 * Method: a function paints a 256 KiB region BELOW the current stack pointer with 0xA5 and returns; the region is
 * dead but still mapped, and the stack pointer is back above it. The path then runs and its frames reuse that
 * region from the top down. Afterwards the painted bytes are scanned from the top: the deepest one that changed
 * is how much the path used. The paint itself is the deepest frame of the run, so it is not counted.
 *
 * The user stack on the unit is 14 080 B (tools/memmap.py: USTACK_LO 0x01C76900 .. USTACK_TOP 0x01C7A000). This
 * prints the host figure next to it. Host class: the frame sizes of llvm-mingw x86-64 are not pi32v2's, so this
 * says what the C uses, not what the unit spends; it is the number the unit has to be compared against, and a
 * chain that is many times the window here is a defect worth fixing before anything else is blamed.
 *
 * build: cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests tests/stack_probe_test.c -lm
 */
#define EDITOR_TEST_NO_MAIN 1
#include "editor_test.c"                                 /* hostsim, the stubs, RAM flash, project.c, the pages */

#define PAINT (256u * 1024u)
static unsigned char *probe_base, *probe_top;

/* paint PAINT bytes below the current stack pointer and return: the region stays as it was written */
static __attribute__((noinline)) void paint(void)
{
    unsigned char buf[PAINT];
    uint32_t i;
    for (i = 0; i < PAINT; i++)
        buf[i] = 0xA5;
    probe_base = buf;
    probe_top = buf + PAINT;
}

/* bytes the path used, counting from the top of the painted region down to the deepest changed one */
static uint32_t used(void)
{
    unsigned char *p = probe_top;
    while (p > probe_base && p[-1] == 0xA5)
        p--;
    return (uint32_t)(probe_top - p);
}

int main(void)
{
    uint32_t depth, before;

    host_tracks_init();
    paint();                                             /* the deepest frame of the run: not counted */
    before = used();
    project_capture(&proj_scratch);
    undo_mark();                                         /* the load's own first step: an image kept */
    project_restore_runtime(&proj_scratch);              /* restore: engines, sequencer, mixer */
    ui.force = 1;
    up_load(0);                                          /* a user preset: the deepest chain on the unit */
    depth = used();

    printf("stack_probe: painted %u B, %u B untouched before the path, %u B used by restore + a preset load\n",
           (unsigned)PAINT, (unsigned)before, (unsigned)depth);
    printf("stack_probe: the unit's user stack is 14080 B (tools/memmap.py USTACK_LO..USTACK_TOP)\n");
    if (depth >= 14080u)
        printf("FAIL: the host path alone passes the unit's whole user stack\n");
    else if (depth > 14080u / 2u)
        printf("note: the host path uses more than half the unit's user stack\n");
    else
        printf("stack_probe: ok, inside the unit's window with room\n");
    return 0;
}
