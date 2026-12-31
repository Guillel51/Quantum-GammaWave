/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 2, 2026-12-20) THE DRAWING PATH'S VALUE BUFFER, TESTED OVER ITS WHOLE DOMAIN.
 *
 * param_format() writes a parameter's value string and its unit into a buffer the *caller* declares, and every
 * caller in the drawing path declares 12 bytes (ui.c ann_card, ui_draw.c, ui_graph.c, ui_layer.c, ui_tech.c)
 * except one numeric-only site that declares 8. The write is bounded at 9 bytes (F_ENUM keeps the name whole up
 * to eight characters). This test drives every descriptor of params.c against EVERY value a parameter can hold
 * -- the whole int16 range, because a project or a preset record stores int16 and a restored value is not
 * clamped in every path -- into a guarded 12-byte buffer and fails if one byte past the ninth is written.
 *
 * That is the class the Bug #113 report points at: a local array in the stage-5 drawing path overrun by a
 * restored value would put a wrong word on the stack, and the return would then go to an address no image has.
 * A pass here says this buffer is not how that happens; a failure names the descriptor and the value.
 *
 * build: cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests tests/param_format_test.c -lm
 */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define GUARD 0xA5
static int fails;
static const char *g_where = "?";

/* one call: nine bytes are the contract, the last three stay as they were */
static void one(const param_desc_t *d, int32_t v)
{
    unsigned char buf[12];
    const char *unit = 0;
    int32_t i;
    memset(buf, GUARD, sizeof buf);
    param_format(d, v, (char *)buf, &unit);
    if (buf[11] != GUARD || buf[10] != GUARD || buf[9] != GUARD) {
        if (fails++ < 12)
            printf("FAIL %s: %s = %d overwrote past 9 bytes (9..11 = %02X %02X %02X)\n",
                   g_where, param_label(d) ? param_label(d) : "?", (int)v, buf[9], buf[10], buf[11]);
        return;
    }
    for (i = 0; i < 9 && buf[i] != 0; i++)
        ;
    if (i == 9) {
        if (fails++ < 12)
            printf("FAIL %s: %s = %d left no terminator inside 9 bytes\n", g_where,
                   param_label(d) ? param_label(d) : "?", (int)v);
        return;
    }
    if (!unit) {
        if (fails++ < 12)
            printf("FAIL %s: %s = %d left the unit pointer unset\n", g_where, param_label(d) ? param_label(d) : "?", (int)v);
    }
}

/* the every-value sweep of one table */
static void sweep(const param_desc_t *t, uint32_t n, const char *where)
{
    uint32_t i;
    int32_t v;
    g_where = where;
    for (i = 0; i < n; i++) {
        if (!param_label(&t[i]))
            continue;
        for (v = -32768; v <= 32767; v++)
            one(&t[i], v);
    }
}

int main(void)
{
    sweep(TP, P_COUNT, "TP");
    sweep(GP, G_COUNT, "GP");

    if (fails)
        printf("param_format: %d FAIL (descriptor and value named above)\n", fails);
    else
        printf("param_format: ok (%u TP + %u GP descriptors x 65536 values, 9-byte contract held)\n",
               (unsigned)P_COUNT, (unsigned)G_COUNT);
    return fails != 0;
}
