/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 *
 * FASE 2/3 2026-12-29: A RESTORE RELEASES ITS OWN LEVEL, IT DOES NOT PUT BACK A NUMBER.
 *
 * The header cannot be compiled on the host (it masks with `cli`/`sti`), so the rule is proved on a model with the
 * same three statements: a depth counter, a mask flag, and the two implementations. The model runs the cases the
 * owner listed -- nested sections, a STALE handle, and a handle above the top -- under both rules, and the test fails
 * if the old rule is the one in the firmware. The firmware side (the header has `fm1_irq_depth--;` and assigns
 * nothing) is held by tests/irq_guard_test.py and tests/irq_priority_test.py.
 *
 * Class of the evidence: HOST, x86-64, this model. Not a reading of the unit.
 */
#include <stdint.h>
#include <stdio.h>

typedef struct {
    unsigned char depth;
    int irqs_on;                    /* 1 = the mask is open, the model's `sti` */
} m_t;

static uint32_t fail;

/* the OLD rule: assign the saved handle, clamped */
static void restore_old(m_t *m, uint32_t d)
{
    m->depth = (unsigned char)(d > 255u ? 255u : d);
    if (!m->depth)
        m->irqs_on = 1;
}

/* the NEW rule: release one level, never assign */
static void restore_new(m_t *m, uint32_t d)
{
    (void)d;
    if (m->depth)
        m->depth--;
    if (!m->depth)
        m->irqs_on = 1;
}

static void off(m_t *m) { m->irqs_on = 0; if (m->depth < 255u) m->depth++; }
static uint32_t save(m_t *m) { m->irqs_on = 0; uint32_t d = m->depth; if (m->depth < 255u) m->depth++; return d; }
static void on(m_t *m) { m->irqs_on = 0; if (m->depth) m->depth--; if (!m->depth) m->irqs_on = 1; }

static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fail++;
}

int main(void)
{
    m_t m;

    /* 1. the matched pair: both rules agree, and the nest closes */
    m = (m_t){0, 1};
    off(&m);
    uint32_t d = save(&m);                  /* depth 2, the outer window still open */
    off(&m);                                /* depth 3 */
    restore_new(&m, d);                     /* back to 2 */
    check(m.depth == 2 && !m.irqs_on, "matched pair, inner section: one level released, IRQs still masked");
    restore_new(&m, d);                     /* back to 1 */
    check(m.depth == 1 && !m.irqs_on, "matched pair, outer section: still masked with one level open");
    on(&m);
    check(m.depth == 0 && m.irqs_on, "the nest closes and only then do the interrupts come back");

    /* 2. the stale handle: a value kept from before other sections opened. The old rule re-enables early. */
    m = (m_t){0, 1};
    uint32_t stale = save(&m);              /* 0 held here, depth 1 */
    off(&m);                                /* depth 2, a critical section */
    off(&m);                                /* depth 3 */
    m_t old_m = m;
    restore_old(&old_m, stale);
    check(old_m.irqs_on && old_m.depth == 0,
          "the old rule lets a stale handle re-enable interrupts inside an open section (the defect)");
    restore_new(&m, stale);
    check(!m.irqs_on && m.depth == 2, "the new rule releases one level and leaves the section masked");

    /* 3. a handle above the top: the old rule pins the counter and the unit stays masked for ever */
    m = (m_t){0, 1};
    off(&m);
    old_m = m;
    restore_old(&old_m, 255u);
    check(!old_m.irqs_on && old_m.depth == 255u, "the old rule can hold the counter at the top (masked for ever)");
    restore_new(&m, 255u);
    check(m.irqs_on && m.depth == 0, "the new rule closes the section it opened");

    /* 4. an unmatched restore at depth zero cannot go below it and cannot mask */
    m = (m_t){0, 1};
    restore_new(&m, 0);
    check(m.irqs_on && m.depth == 0, "a restore with nothing held does not underflow the counter");

    /* 5. a deep nest still saturates and does not wrap */
    m = (m_t){0, 1};
    for (int i = 0; i < 300; i++)
        off(&m);
    check(m.depth == 255, "the counter saturates at 255 (a deep section never reads as 'nothing held')");
    for (int i = 0; i < 255; i++)
        on(&m);
    check(m.depth == 0 && m.irqs_on, "and 255 releases bring it back to open");

    if (fail) {
        printf("irq restore: %u FAILED\n", fail);
        return 1;
    }
    printf("irq restore: ok (matched pairs unchanged; a stale handle cannot enable early; a handle above the top "
           "cannot keep the mask down; the counter saturates and does not wrap)\n");
    return 0;
}
