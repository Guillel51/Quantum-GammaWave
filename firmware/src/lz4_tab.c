/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (v2.40.0) THE PRESETS' NAMES LEFT .bss: SIX BITS A CHARACTER, DECODED ONE AT A TIME.
 *
 * 3 183 B of .bss held the text of 295 names -- every byte of it -- so that a frame could show a dozen of them
 * through PR_NAME(). tools/gen_lz4_tables.py now packs the same bytes at six bits a character (the text uses 34
 * distinct ones) into build/gen/preset_names.h: 2 388 B of XIP and no .bss at all, and because the packing is
 * positional, character i of the text is code i and every offset a preset_t carries still points at its own
 * character. pn_name() below reads the six bits of one name and stops at its NUL, into a ring of PN_RING slots:
 * a pointer it returns is good until PN_RING further calls, which covers a strcmp or a printf of two at once.
 * The XIP pays 26 B less than the LZ4 block it replaces and RAM gets all 3 183 B back; the cost is 35 loads per
 * name drawn, none of them in the audio path (names are text on the LCD, never a sample).
 *
 * (FASE 5c) THE TWO POINTER-FREE TABLES, PACKED WITH LZ4 AND REBUILT IN .bss AT BOOT.
 *
 * FM6_ROMBANK (1 408 B) is eleven 128-byte FM6 banks copied out by fvb_rom_read(): pure bytes, 1 408 B of XIP
 * saved. tools/gen_lz4_tables.py
 * packs them from the compiler's own object (and refuses a table that carries a relocation, which is what a
 * pointer in .rodata is -- the object's bytes would hold the linked address and no memcpy could rebuild it),
 * decompresses its own output to prove the round trip, and writes build/gen/lz4_tables.h. Here the decoder and
 * the two buffers live: 3 142 + 1 408 = 4 550 B of .bss, expanded once at boot by lz4_tables_init(), which
 * voices_boot() calls before anything reads a preset name or a built-in FM6 bank.
 *
 * The .bss is the price and it was measured: RAM goes from 12 232 B free to 7 682 B, above the 4 096 B floor
 * (tests/target_budget.py, tests/resources_test.py). The other three candidates the phase looked at -- DSTYLE,
 * RECIPE, ICON_MAP -- hold 21, 87 and 145 pointers between them and cannot be packed this way at all. */
#if defined(QG_PRESET_SOURCE)
void lz4_tables_need(void) { }          /* (FASE 7) the packing pass has the tables themselves: nothing to wait for */
#endif

#if !defined(QG_PRESET_SOURCE) && !defined(LZ4_TAB_C)   /* the packing pass has the tables themselves (build.py, two steps) */
#define LZ4_TAB_C 1

#include "lz4_tables.h"
/* (DIETA XIP 2026-12-24) A HEADER THAT DOES NOT KNOW THESE THREE YET MEANS "NOT PACKED": 0 B. build/gen is not
 * committed, so a tree whose generated header predates the table (this host's harness, which has no pi32v2
 * compiler to write a new one) would otherwise fail to compile. 0 here keeps the table itself in the image (see
 * gen_tables.c) and lz4_tables_init() skips its expansion, which is the same contract FELUCCA_FLASH=0 uses. A
 * target build always runs the packer and gets the real lengths. */
#ifndef LZ4_GN_LEN
#define LZ4_GN_LEN 0
#define LZ4_GN_CLEN 0
#endif
#ifndef LZ4_RP_LEN
#define LZ4_RP_LEN 0
#define LZ4_RP_CLEN 0
#endif
#include "preset_names.h"                           /* (v2.40.0) PN_ALPHA, PN_PACK, PN_CODES, PN_SLOT */

/* (v2.40.0) the names, decoded on demand: no buffer, only the ring pn_name() hands out of */
#define PN_RING 6
static char pn_ring[PN_RING][PN_SLOT];
static uint8_t pn_next;

const char *pn_name(unsigned int off)
{
    char *d = pn_ring[pn_next];
    unsigned int i;
    if (++pn_next == PN_RING)
        pn_next = 0;
    for (i = 0; i + 1u < (unsigned int)PN_SLOT && off + i < (unsigned int)PN_CODES; i++) {
        unsigned int bit = (off + i) * 5u, r = bit & 7u;
        const uint8_t *p = PN_PACK + (bit >> 3);
        /* five bits, MSB first, from bit offset r of this byte: either all inside it (r <= 3) or split with the next */
        unsigned int code = r <= 3u ? ((unsigned int)*p >> (3u - r)) & 31u
                                    : (((unsigned int)*p & ((1u << (8u - r)) - 1u)) << (r - 3u))
                                          | ((unsigned int)p[1] >> (11u - r));
        if (code == 31u) {                         /* (v3.3.40) the escape: a byte the 31 codes do not hold, by
                                                    * the position it has in the text (PN_EXC, 5 rows) */
            unsigned int k;
            for (k = 0; k < (unsigned int)PN_NEXC && PN_EXC_POS[k] != off + i; k++)
                ;
            if (k == (unsigned int)PN_NEXC)
                d[i] = 0;
            else
                d[i] = PN_EXC_CH[k];
        } else {
            d[i] = PN_ALPHA[code];                 /* PN_ALPHA[0] is the NUL: a code of 0 ends the name */
        }
        if (!d[i])
            return d;
    }
    d[i] = 0;                                      /* PN_CODES 0 (no table this build) lands here: "" */
    return d;
}

/* (FASE RECURSOS 2026-12-15) TRES BLOBOS, UN SOLO ARENA. FM6_ROMBANK_B (1 408 B), FM6_FACTORY_B (1 024 B) y
 * DM_PAT_B (928 B) se expandian al arrancar y se quedaban en RAM para siempre: 3 360 B. Los tres se leen igual --
 * copiar un registro y analizarlo, en el lazo principal -- y ninguno se lee en el medio de otro: el que necesita
 * el suyo lo pide y lo copia en la misma expresion (fvb_rom_read, FM6_FACTORY, gen_drums->DM_PAT[...]). Asi que
 * comparten un arena del tamano del mayor, y el que llega segundo pisa al primero. Medido en el ELF AC791N:
 * .data+.bss -1 952 B; el precio es una expansion LZ4 cuando cambia el blob que se lee, nunca por cuadro ni por
 * muestra. La tabla de offsets y longitudes evita los tres cuerpos de switch (XIP); ver docs/FASE4_15_RECURSOS. */
#define LZ4_ARENA_LEN ((LZ4_FM6_LEN > LZ4_FM6F_LEN) ? ((LZ4_FM6_LEN > LZ4_DM_LEN) ? LZ4_FM6_LEN : LZ4_DM_LEN)                                                      : ((LZ4_FM6F_LEN > LZ4_DM_LEN) ? LZ4_FM6F_LEN : LZ4_DM_LEN))
static uint8_t lz4_arena[LZ4_ARENA_LEN ? LZ4_ARENA_LEN : 1];
static uint8_t lz4_arena_has;                    /* 0 none, 1 rom bank, 2 factory, 3 drum grids */
_Static_assert(LZ4_ARENA_LEN >= LZ4_FM6_LEN && LZ4_ARENA_LEN >= LZ4_FM6F_LEN && LZ4_ARENA_LEN >= LZ4_DM_LEN,
               "the arena holds the largest of the three blobs whole");
/* (FASE 7) the 26 px face's bitmaps and FM6's factory patches: 1 264 B less XIP, 5 972 B of .bss in all with the
 * two above (ui_fonts.h and felucca_fm6.h point at these when the pass that packs them is not the one compiling) */
/* (FASE 8/9) was in .bss: RAMTEXT keeps 9 008 B of .ramdata besides the RAM code and only 1 772 B were left
 * there, and the 26 px face needs 4 948.
 * (FASE 3/8 2026-12-02) THE 26 PX FACE GOES TO LOWBUF, WHICH IS WHERE MAIN-LOOP BUFFERS BELONG. Measured
 * before the move: the 96 KiB .data+.bss window was 89 524 of 98 304 (8 780 free, 4 KiB of floor) while LOWBUF
 * was 25 248 of 32 768 with 7 520 free -- the face's 4 948 B cost the SDK budget and left more than a third of
 * the main-loop window idle. The face is only ever read by the drawing code (gfx.c, core 0's main loop; the audio
 * ISR draws nothing), and it is decoded by lz4_tables_init() from voices_boot(), which runs *after* main.c has
 * cleared _low_start.._low_end, so the boot order does not lose it. The section is NOLOAD like every other
 * .lowbuf buffer and the build's ASSERT fails the link if LOWBUF ever fills. */
uint8_t AF_L_DATA_B[LZ4_AFL_LEN ? LZ4_AFL_LEN : 1] __attribute__((section(".lowbuf")));
/* the 15 px face: 6 316 B, in the pool -- the 96 KiB window has 1 512 B left and the pool 16 672, and AGENTS.md's
 * floor for the pool is 8 KiB: 16 672 - 6 316 = 10 356 B still there. Read-only after the boot expansion. */
uint8_t AF_M_DATA_B[LZ4_AFM_LEN ? LZ4_AFM_LEN : 1] __attribute__((section(".pool")));
/* (FASE 8, 2026-12-02) THE ICONS AND THE KEYCAPS, OUT OF XIP. Their bit-blobs are already Huffman-coded, so
 * LZ4 only gives 504 B back -- but it is 504 B the app slot had nowhere else to find, and the copies cost
 * 7 956 B of a window that has 13 244 free since the preset names left .bss (v2.40.0). Same contract as the
 * faces: the pack pass compiles the bytes, the image points here, cv_alpha_hc() calls lz4_tables_need() before
 * it reads a cell, and the boot expansion runs in voices_boot(). */
/* (FASE 3 2026-12-05) THE 12 PX ICON CELLS MOVE OUT OF .bss. 4 024 B that only cv_alpha_hc reads while drawing
 * (main loop, never the audio ISR) sat in the 96 KiB window, which is the one that had 608 B of margin and needs
 * 3 224 B for the sixth part. LOWBUF has the room once st_buf shares its scratch with proj_scratch (core.h), and the
 * boot expansion fills it as before (lz4_tables_need). */
uint8_t AI12_DATA_B[LZ4_AI12_LEN ? LZ4_AI12_LEN : 1] __attribute__((section(".lowbuf"), aligned(4)));
uint8_t AI16_DATA_B[LZ4_AI16_LEN ? LZ4_AI16_LEN : 1];
/* (2026-12-14) THE KEYCAP GLYPHS LEAVE THE 96 KiB WINDOW. KC_DATA_B (1 982 B) is drawn by gfx.c's cv_keycap
 * (cv_alpha_hc, main loop only: the audio ISR draws nothing) and is read-only after the boot expansion, exactly
 * like AI12_DATA_B beside it. LOWBUF keeps 3 624 B above its 1 024 B floor, so the 1 982 B fit with 1 642 left,
 * and .data+.bss keeps 4 728 + 1 982 = 6 710 B over its 4 096 B floor instead of 632 B over it. No XIP moves. */
uint8_t KC_DATA_B[LZ4_KC_LEN ? LZ4_KC_LEN : 1] __attribute__((section(".lowbuf")));
/* (FASE 1/3 2026-12-03) THE DICE'S STYLES. 21 x 60 B of pure numbers that sat in XIP because one pointer in the
 * struct made the section a relocation. LOWBUF has room (the styles are read by the main loop's dice, never by the
 * audio ISR) and the boot expansion fills them; song_dice.c calls lz4_tables_need() before reading one. */
uint8_t DSTYLE_B[LZ4_DS_LEN ? LZ4_DS_LEN : 1] __attribute__((section(".lowbuf")));
/* (v3.3.24) THE DRUM GRIDS. 928 B of pure bytes read by gen.c's gen_drums (main loop: the dice and a preset's
 * patterns, never the audio ISR) and by nothing else. RAM has 18 592 B free of the 96 KiB window and POOL only
 * 1 120 above its floor, LOWBUF 148, so the copy goes where the room is: 928 B here leave 17 664 B and the floor
 * at 4 096. */
/* (v3.3.25) THE 26 PX FACE LEAVES XIP. 8 920 B of text bitmaps, the most drawn and least compressible face, pack
 * to 8 488 -- 432 B of the app area for a copy that lands where the room is since v3.3.24's DM_PAT move left
 * 17 664 B in the 96 KiB window: 8 920 here, 8 744 left over the 4 096 floor. Same contract as L and M: the pack
 * pass compiles the bytes, the glyph decoder calls lz4_tables_need() before it reads a cell, and the boot
 * expansion runs in voices_boot(). */
uint8_t AF_S_DATA_B[LZ4_AFS_LEN ? LZ4_AFS_LEN : 1];
/* (DIETA XIP 2026-12-24) THE GENERATOR'S THREE TABLES, OUT OF XIP. GENRE (49 rows of 48 B), RECIPE (30 role
 * recipes) and RECIPE_W (their words' text) are pure bytes since FASE 8 replaced their pointers with 16-bit
 * offsets, so LZ4 can copy them back at boot. The destinations are chosen by what each window has over its
 * floor, measured in the linked ELF: LOWBUF kept 3 624 B above 1 024, so GENRE's 2 352 B go there (1 272 left);
 * the pool kept 9 312 above its 8 KiB floor, so RECIPE's 1 044 B go there (76 left). .data+.bss keeps 4 212 above
 * its 4 096 floor, which is not enough for RECIPE_W's 596 B, so that table stays in XIP. Both are read by gen.c's
 * main-loop screens, never by the audio ISR, and lz4_tables_init() fills them in voices_boot() before any read. */
uint8_t GENRE_B[LZ4_GN_LEN ? LZ4_GN_LEN : 1] __attribute__((section(".lowbuf")));
uint8_t RECIPE_B[LZ4_RP_LEN ? LZ4_RP_LEN : 1] __attribute__((section(".pool"), aligned(4)));
/* the blob's offsets, in the order gen_lz4_tables.py concatenates them: every table before one keeps the offset
 * it already had, so only these three are new */
#define LZ4_OFF_GN (LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN + LZ4_AI12_CLEN + LZ4_AI16_CLEN \
                    + LZ4_KC_CLEN + LZ4_DS_CLEN + LZ4_DM_CLEN + LZ4_AFS_CLEN)
#define LZ4_OFF_RP (LZ4_OFF_GN + LZ4_GN_CLEN)
_Static_assert(LZ4_OFF_RP + LZ4_RP_CLEN == LZ4_BLOB_LEN, "every blob in the table is in the offsets");

static uint8_t lz4_tab_done;

/* LZ4 block format: token (4 bits of literal length, 4 of match length - 4), the literals, a 2-byte
 * little-endian offset back into the output and the match itself, which may overlap what it is copying
 * (hence byte by byte, not memcpy). */
static void lz4_expand(uint8_t *dst, const uint8_t *src, uint32_t clen)
{
    const uint8_t *ip = src, *iend = src + clen;
    uint8_t *op = dst;
    while (ip < iend) {
        uint32_t tok = *ip++, lit = tok >> 4, mlen, b, off;
        if (lit == 15)
            do { b = *ip++; lit += b; } while (b == 255);
        while (lit--)
            *op++ = *ip++;
        if (ip >= iend)                             /* the block ends on its last literal run */
            break;
        off = (uint32_t)ip[0] | (uint32_t)ip[1] << 8;
        ip += 2;
        mlen = tok & 15u;
        if (mlen == 15)
            do { b = *ip++; mlen += b; } while (b == 255);
        mlen += 4;
        {
            const uint8_t *m = op - off;
            while (mlen--)
                *op++ = *m++;                       /* overlaps on purpose: the match may reach the copy */
        }
    }
}

/* (3.3.40) THE BOOT BLOCK'S DECODER, for main.c. `.ram_text` and `.data` are linked with their load address in
 * XIP and copied to RAM by a word loop; tools/bootpack.py measures what packing them costs (4 644 B -> 2 517 B on
 * the fff3a5b9 image, 2 127 B of XIP, round trip verified). This is the same block decoder, exposed so that copy
 * can expand instead: it takes two pointers and no global, so it is safe to call before .data and .ram_text
 * exist, which is exactly when it is called. app.ld carries the blob (.boot_blob), tools/build.py writes it in two
 * passes and main.c's FELUCCA_BOOT_LZ4 branch calls this instead of the copy loops; tests/boot_lz4_test.c runs
 * this same function on the shipped blob in CI. */
#ifdef FELUCCA_BOOT_LZ4
void lz4_boot_expand(uint8_t *dst, const uint8_t *src, uint32_t clen)
{
    lz4_expand(dst, src, clen);
}
#endif

/* (FASE RECURSOS) Los tres lectores del arena: expande su blob si el arena tiene otro y devuelve el puntero. La
 * copia se hace en la misma expresion que la lectura (una fila, un parche), asi que nadie guarda un puntero de un
 * blob que la proxima expansion puede pisar. */
void lz4_tables_need(void);
static const uint16_t LZ4_ARENA_OFF[3] = {
    0,
    (uint16_t)(LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN),
    (uint16_t)(LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN + LZ4_AI12_CLEN + LZ4_AI16_CLEN
               + LZ4_KC_CLEN + LZ4_DS_CLEN),
};
static const uint16_t LZ4_ARENA_CLEN[3] = { LZ4_FM6_CLEN, LZ4_FM6F_CLEN, LZ4_DM_CLEN };
__attribute__((noinline)) uint8_t *lz4_arena_get(uint32_t which)  /* 1: FM6 ROM bank, 2: factory, 3: drum grids */
{
    if (lz4_arena_has != which) {
        lz4_tables_need();
        if (LZ4_ARENA_CLEN[which - 1u])
            lz4_expand(lz4_arena, LZ4_TAB_BLOB + LZ4_ARENA_OFF[which - 1u], LZ4_ARENA_CLEN[which - 1u]);
        lz4_arena_has = (uint8_t)which;
    }
    return lz4_arena;
}

/* (FASE 7) THE FACE'S BITMAPS ARE .bss NOW, so anything that decodes a glyph needs them up. voices_boot() brings
 * them, but a harness that draws text without going through it (tests/text_ref_test, ui_nav_test, theme_test,
 * scl_test, the capture tools) would read zeros. This is the one place every glyph decode passes through, and the
 * cost is a flag read per glyph, not per pixel. */
void lz4_tables_init(void);

void lz4_tables_need(void)
{
    if (!lz4_tab_done)
        lz4_tables_init();
}

void lz4_tables_init(void)
{
    if (lz4_tab_done)
        return;
    lz4_tab_done = 1;
    /* (v2.40.0) the names are not here: they stay packed in XIP and pn_name() reads them on demand */
    /* (FASE RECURSOS) FM6_ROMBANK, FM6_FACTORY y DM_PAT ya no se expanden aca: comparten lz4_arena y se
     * expanden la primera vez que lz4_arena_get() los pide. */
    if (LZ4_AFL_CLEN)
        lz4_expand(AF_L_DATA_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN, LZ4_AFL_CLEN);
    if (LZ4_AFM_CLEN)
        lz4_expand(AF_M_DATA_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN + LZ4_AFL_CLEN, LZ4_AFM_CLEN);
    /* (FASE 8) the same order gen_lz4_tables.py concatenates them in, each one after the last */
    if (LZ4_AI12_CLEN)
        lz4_expand(AI12_DATA_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN,
                   LZ4_AI12_CLEN);
    if (LZ4_AI16_CLEN)
        lz4_expand(AI16_DATA_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN
                   + LZ4_AI12_CLEN, LZ4_AI16_CLEN);
    if (LZ4_KC_CLEN)
        lz4_expand(KC_DATA_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN
                   + LZ4_AI12_CLEN + LZ4_AI16_CLEN, LZ4_KC_CLEN);
    if (LZ4_DS_CLEN)
        lz4_expand(DSTYLE_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN
                   + LZ4_AI12_CLEN + LZ4_AI16_CLEN + LZ4_KC_CLEN, LZ4_DS_CLEN);
    if (LZ4_AFS_CLEN)                                 /* (v3.3.25) the 26 px face, last in the blob */
        lz4_expand(AF_S_DATA_B, LZ4_TAB_BLOB + LZ4_FM6_CLEN + LZ4_AFL_CLEN + LZ4_AFM_CLEN + LZ4_FM6F_CLEN
                   + LZ4_AI12_CLEN + LZ4_AI16_CLEN + LZ4_KC_CLEN + LZ4_DS_CLEN + LZ4_DM_CLEN, LZ4_AFS_CLEN);
    /* (DIETA XIP 2026-12-24) the generator's three, appended after the face so nothing above moves */
    if (LZ4_GN_CLEN)
        lz4_expand(GENRE_B, LZ4_TAB_BLOB + LZ4_OFF_GN, LZ4_GN_CLEN);
    if (LZ4_RP_CLEN)
        lz4_expand(RECIPE_B, LZ4_TAB_BLOB + LZ4_OFF_RP, LZ4_RP_CLEN);
}

#endif
