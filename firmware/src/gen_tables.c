/* SPDX-License-Identifier: GPL-3.0-only
 * JIANT (0.6.91) the generator's knowledge, as constant tables (gen.c reads them; included by it). Everything a
 * genre knows is written here, nothing is computed: a genre is a row, its drums a map of priorities (after Mutable
 * Instruments' Grids: a level a step a lane, a hit where the level clears the density), its bass one of ~50 archetypes
 * written against the kick (funk, post punk, jazz, reggae, house, techno, hip hop ..), its chords a progression with a
 * quality a chord, its arp and lead a way of speaking, its sounds a recipe a role, its kit a kit, its space a reverb and
 * a delay. The research behind the tables: reports/ and research_notes/ (practitioner conventions, Grids, Marbles, the
 * FiloBass corpus, Witek on syncopation, Attack's beat dissections). */

/* ---------------------------------------------------------------------------------------------------- roles --- */
enum { GP_DRUMS, GP_BASS, GP_CHORDS, GP_ARP, GP_LEAD, GP_N };   /* the parts the GEN screen weighs */
#define GA_AUTO 255u                                    /* an amount left to the genre */

/* ------------------------------------------------------------------------------------------------ drum maps --- */
/* a lane's 16 steps as levels: '.' 0, '1'..'9' 26 a step (9 = 234), 'X' 255. A step hits when its level > 255 - density;
 * '9' and 'X' are anchors (accented, never dropped by a variation); '1'..'3' ghosts. Lanes: BD SD CP CH OH TM RS CB */
enum { DM_HOUSE, DM_DEEP, DM_MICRO, DM_TECHHOUSE, DM_TECHNO, DM_DETROIT, DM_DUBTECH, DM_HYPNO, DM_HARD, DM_ELECTRO,
       DM_EBM, DM_ITALO, DM_SYNTHPOP, DM_DARKWAVE, DM_POSTPUNK, DM_TRIBAL, DM_RBOX, DM_KLING, DM_MOTORIK, DM_INDIE,
       DM_SHOEGAZE, DM_FUNK, DM_DISCO, DM_BOOMBAP, DM_TRAP, DM_UKG, DM_DUBSTEP, DM_BREAKS, DM_DNB, DM_ONEDROP,
       DM_STEPPERS, DM_ROCKERS, DM_JAZZ, DM_BOSSA, DM_AFRO, DM_SPARSE, DM_IDM, DM_JOYDIV, DM_NEWORDER,
       DM_TRAP_ATL, DM_UK_DRILL, DM_PHONK, DM_RAGE, DM_NONE };
/* (FASE 1/10) THE MAP IS INDICES. The 44 x 8 cells were 352 four-byte pointers (1 408 B) into 116 distinct
 * 16-character lines; a byte each into the line list is 352 B plus the 116 pointers the lines need anyway, the
 * same strings in the same cells (gen.c gen_drums is the only reader: map[l] = DM_PAT[DRUM_MAP[drum][l]]). */
/* (v3.3.24) THE 928 B OF DRUM GRIDS LEAVE XIP. `DM_PAT` is the one table the audit found that is pure bytes
 * (no pointer, no relocation) and still compresses: 928 B -> 621 B with the LZ4 block tools/lz4blk.py already
 * builds for the faces, the icons and the dice's styles. The packing pass compiles this definition; the app links
 * the blob and reads the copy lz4_tables_init() rebuilds in .bss at boot, so gen.c's
 * `DM_PAT[DRUM_MAP[drum][l]]` reads exactly the same bytes through the same expression. */
#ifdef QG_PRESET_SOURCE
static const uint8_t DM_PAT[116][8] = {
    /* (FASE 7 2026-12-02) A SIXTEENTH PER NIBBLE. Each grid was 17 B of text (16 steps and the NUL)
     * read one character at a time by gen.c: fourteen hundred steps of ASCII describing values 0..9. They
     * are packed now, '.' 0, the digit its value, 'X' 10, and an empty grid marks its first nibble 15 so the
     * "is this lane used" test stays exact -- gp_ch()/gp_used() in gen.c are the only readers. */
    {0x0a, 0x00, 0x08, 0x00, 0x0a, 0x00, 0x08, 0x00},
    {0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x09, 0x00},
    {0x07, 0x03, 0x07, 0x03, 0x07, 0x03, 0x07, 0x03},
    {0x00, 0x08, 0x00, 0x08, 0x00, 0x08, 0x00, 0x08},
    {0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x03},
    {0x0a, 0x00, 0x08, 0x00, 0x0a, 0x00, 0x08, 0x20},
    {0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x07, 0x00},
    {0x30, 0x07, 0x30, 0x07, 0x30, 0x07, 0x30, 0x07},
    {0x00, 0x20, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00},
    {0x00, 0x06, 0x00, 0x05, 0x06, 0x05, 0x00, 0x06},
    {0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x06, 0x00},
    {0x20, 0x00, 0x02, 0x00, 0x30, 0x00, 0x20, 0x00},
    {0x37, 0x37, 0x37, 0x37, 0x37, 0x37, 0x37, 0x37},
    {0x00, 0x50, 0x00, 0x05, 0x00, 0x50, 0x00, 0x05},
    {0x0a, 0x00, 0x09, 0x00, 0x0a, 0x00, 0x09, 0x00},
    {0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x05, 0x20},
    {0x66, 0x68, 0x66, 0x68, 0x66, 0x68, 0x66, 0x68},
    {0x00, 0x05, 0x00, 0x05, 0x00, 0x05, 0x00, 0x05},
    {0x00, 0x30, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00},
    {0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55},
    {0x00, 0x06, 0x60, 0x00, 0x00, 0x06, 0x60, 0x00},
    {0x40, 0x00, 0x00, 0x04, 0x04, 0x00, 0x40, 0x00},
    {0x0a, 0x00, 0x0a, 0x00, 0x0a, 0x00, 0x0a, 0x00},
    {0x48, 0x48, 0x48, 0x48, 0x48, 0x48, 0x48, 0x48},
    {0x00, 0x07, 0x00, 0x07, 0x00, 0x07, 0x00, 0x07},
    {0x00, 0x03, 0x30, 0x00, 0x00, 0x03, 0x30, 0x00},
    {0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x03},
    {0x0a, 0x00, 0x00, 0x08, 0x00, 0x08, 0x70, 0x00},
    {0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x0a, 0x00},
    {0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x05, 0x00},
    {0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47},
    {0x06, 0x60, 0x00, 0x06, 0x00, 0x06, 0x06, 0x00},
    {0x0a, 0x06, 0x0a, 0x06, 0x0a, 0x06, 0x0a, 0x06},
    {0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00},
    {0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x44},
    {0x0a, 0x00, 0x00, 0x00, 0x0a, 0x06, 0x00, 0x00},
    {0x07, 0x06, 0x07, 0x06, 0x07, 0x06, 0x07, 0x06},
    {0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x0a, 0x30},
    {0x07, 0x08, 0x07, 0x08, 0x07, 0x08, 0x07, 0x08},
    {0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x30, 0x00},
    {0x0a, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00},
    {0x00, 0x30, 0x00, 0x30, 0x00, 0x30, 0x00, 0x30},
    {0x07, 0x70, 0x00, 0x07, 0x07, 0x70, 0x00, 0x07},
    {0x0a, 0x00, 0x00, 0x00, 0x08, 0x08, 0x00, 0x00},
    {0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x08, 0x00},
    {0x0a, 0x00, 0x00, 0x08, 0x0a, 0x00, 0x00, 0x00},
    {0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x05},
    {0x05, 0x50, 0x00, 0x05, 0x00, 0x05, 0x05, 0x00},
    {0x0a, 0x06, 0x06, 0x00, 0x08, 0x06, 0x06, 0x00},
    {0x07, 0x05, 0x07, 0x05, 0x07, 0x05, 0x07, 0x05},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03},
    {0x0a, 0x00, 0x00, 0x07, 0x08, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04},
    {0x0a, 0x00, 0x00, 0x06, 0x08, 0x00, 0x00, 0x00},
    {0x05, 0x04, 0x05, 0x04, 0x05, 0x04, 0x05, 0x04},
    {0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x0a, 0x60, 0x00, 0x06, 0x08, 0x06, 0x00, 0x00},
    {0x00, 0x30, 0x0a, 0x03, 0x30, 0x30, 0x0a, 0x03},
    {0x47, 0x47, 0x57, 0x47, 0x47, 0x57, 0x47, 0x47},
    {0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58},
    {0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02},
    {0x0a, 0x00, 0x00, 0x60, 0x00, 0x08, 0x08, 0x00},
    {0x00, 0x00, 0x0a, 0x00, 0x30, 0x00, 0x0a, 0x00},
    {0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x03, 0x00},
    {0x0a, 0x00, 0x00, 0x80, 0x00, 0x08, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00},
    {0x0a, 0x00, 0x00, 0x60, 0x00, 0x09, 0x00, 0x00},
    {0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x09, 0x30},
    {0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05},
    {0x30, 0x00, 0x03, 0x03, 0x00, 0x03, 0x30, 0x00},
    {0x0a, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00},
    {0x0a, 0x06, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00},
    {0x00, 0x00, 0x0a, 0x30, 0x30, 0x00, 0x0a, 0x30},
    {0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x05},
    {0x06, 0x05, 0x06, 0x05, 0x06, 0x05, 0x06, 0x05},
    {0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x00},
    {0x06, 0x04, 0x06, 0x04, 0x06, 0x04, 0x06, 0x04},
    {0x00, 0x06, 0x00, 0x06, 0x00, 0x06, 0x00, 0x06},
    {0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00},
    {0x03, 0x00, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00},
    {0x00, 0x20, 0x00, 0x20, 0x20, 0x00, 0x20, 0x00},
    {0x07, 0x00, 0x07, 0x70, 0x07, 0x00, 0x07, 0x70},
    {0x0a, 0x60, 0x0a, 0x60, 0x0a, 0x60, 0x0a, 0x60},
    {0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05},
    {0x06, 0x60, 0x00, 0x06, 0x00, 0x06, 0x60, 0x00},
    {0x6a, 0x00, 0x00, 0x00, 0x6a, 0x00, 0x04, 0x00},
    {0x00, 0x00, 0x0a, 0x00, 0x03, 0x00, 0x0a, 0x03},
    {0x06, 0x65, 0x07, 0x65, 0x07, 0x65, 0x07, 0x65},
    {0x50, 0x00, 0x05, 0x05, 0x50, 0x00, 0x05, 0x05},
    {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x04, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00},
    {0x0a, 0xa0, 0x00, 0x0a, 0x0a, 0xa0, 0x00, 0x0a},
    {0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x05},
    {0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67, 0x67},
    {0x0a, 0x00, 0x00, 0x07, 0x00, 0x09, 0x00, 0x06},
    {0x00, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00},
    {0x68, 0x48, 0x68, 0x88, 0x68, 0x48, 0x88, 0x88},
    {0x0a, 0x00, 0x00, 0x06, 0x00, 0x09, 0x70, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x0a, 0x70, 0x00, 0x00},
    {0x09, 0x80, 0x00, 0x09, 0x08, 0x80, 0x00, 0x09},
    {0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x06},
    {0x00, 0x05, 0x50, 0x00, 0x50, 0x00, 0x05, 0x00},
    {0x0a, 0x00, 0x00, 0x70, 0x00, 0x08, 0x00, 0x06},
    {0x58, 0x58, 0x58, 0x88, 0x58, 0x58, 0x88, 0x88},
    {0x09, 0x70, 0x00, 0x09, 0x07, 0x08, 0x07, 0x00},
    {0x0a, 0x70, 0x00, 0x08, 0x00, 0x09, 0x00, 0x07},
    {0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x50, 0x00},
    {0x08, 0x08, 0x88, 0x08, 0x08, 0x08, 0x88, 0x88},
};
#else
uint8_t *lz4_arena_get(uint32_t which); /* (FASE RECURSOS) lz4_tab.c: blob 3, the grids, shares the arena */
#define DM_PAT ((const uint8_t (*)[8])lz4_arena_get(3u))
#endif

static const uint8_t DRUM_MAP[][8] = {
    [DM_HOUSE] = {0, 1, 2, 3, 4, 1, 5, 1},
    [DM_DEEP] = {6, 1, 7, 8, 4, 1, 9, 1},
    [DM_MICRO] = {0, 1, 1, 10, 1, 1, 11, 12},
    [DM_TECHHOUSE] = {0, 1, 2, 13, 4, 1, 14, 1},
    [DM_TECHNO] = {15, 1, 11, 4, 1, 1, 16, 1},
    [DM_DETROIT] = {15, 1, 7, 17, 4, 1, 1, 1},
    [DM_DUBTECH] = {0, 1, 1, 18, 1, 1, 19, 1},
    [DM_HYPNO] = {15, 1, 1, 20, 1, 21, 22, 1},
    [DM_HARD] = {23, 1, 7, 24, 25, 1, 26, 27},
    [DM_ELECTRO] = {28, 29, 30, 31, 1, 1, 1, 32},
    [DM_EBM] = {33, 29, 34, 25, 1, 1, 1, 1},
    [DM_ITALO] = {0, 2, 1, 35, 25, 36, 1, 1},
    [DM_SYNTHPOP] = {37, 29, 34, 38, 1, 1, 1, 1},
    [DM_DARKWAVE] = {23, 39, 11, 4, 1, 1, 1, 1},
    [DM_POSTPUNK] = {0, 29, 1, 40, 1, 1, 41, 1},
    [DM_TRIBAL] = {42, 29, 1, 43, 1, 44, 1, 1},
    [DM_RBOX] = {45, 46, 1, 31, 1, 1, 1, 1},
    [DM_KLING] = {47, 46, 1, 48, 1, 1, 49, 50},
    [DM_MOTORIK] = {51, 46, 1, 52, 53, 1, 1, 1},
    [DM_INDIE] = {54, 39, 1, 52, 55, 1, 1, 1},
    [DM_SHOEGAZE] = {56, 46, 1, 57, 58, 1, 1, 1},
    [DM_FUNK] = {59, 60, 1, 61, 55, 1, 1, 1},
    [DM_DISCO] = {15, 2, 11, 62, 4, 1, 1, 63},
    [DM_BOOMBAP] = {64, 65, 66, 52, 53, 1, 1, 1},
    [DM_TRAP] = {67, 68, 69, 35, 70, 1, 1, 1},
    [DM_UKG] = {71, 72, 1, 25, 73, 1, 74, 1},
    [DM_DUBSTEP] = {75, 68, 76, 48, 1, 1, 1, 1},
    [DM_BREAKS] = {77, 78, 1, 38, 79, 1, 1, 1},
    [DM_DNB] = {75, 39, 1, 80, 1, 1, 81, 1},
    [DM_ONEDROP] = {68, 1, 1, 82, 55, 1, 68, 1},
    [DM_STEPPERS] = {23, 1, 1, 83, 1, 1, 84, 1},
    [DM_ROCKERS] = {42, 29, 1, 82, 1, 1, 1, 1},
    [DM_JAZZ] = {85, 86, 1, 11, 87, 1, 1, 1},
    [DM_BOSSA] = {88, 1, 1, 89, 1, 1, 90, 1},
    [DM_AFRO] = {91, 92, 1, 93, 70, 79, 1, 94},
    [DM_SPARSE] = {95, 1, 1, 1, 1, 1, 96, 97},
    [DM_IDM] = {1, 1, 1, 1, 1, 1, 1, 1},
    [DM_JOYDIV] = {98, 29, 1, 99, 1, 100, 1, 1},
    [DM_NEWORDER] = {23, 29, 30, 101, 83, 36, 1, 1},
    [DM_TRAP_ATL] = {102, 68, 103, 104, 1, 1, 1, 1},
    [DM_UK_DRILL] = {105, 106, 84, 107, 108, 1, 109, 1},
    [DM_PHONK] = {110, 68, 84, 111, 1, 1, 1, 112},
    [DM_RAGE] = {113, 68, 114, 115, 1, 1, 1, 1},
    [DM_NONE] = {1, 1, 1, 1, 1, 1, 1, 1},
};
/* (0.6.97) a throw's own hats and percussion: a hat pattern, an open hat pattern and a percussion line from these pools
 * now and then instead of the map's, so a genre's throws differ in their top end */
static const uint8_t HAT_POOL[8][8] = {
    /* (FASE 7 2026-12-02) A SIXTEENTH PER NIBBLE. Each grid was 17 B of text (16 steps and the NUL)
     * read one character at a time by gen.c: fourteen hundred steps of ASCII describing values 0..9. They
     * are packed now, '.' 0, the digit its value, 'X' 10, and an empty grid marks its first nibble 15 so the
     * "is this lane used" test stays exact -- gp_ch()/gp_used() in gen.c are the only readers. */
    {0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07},
    {0x37, 0x37, 0x37, 0x37, 0x37, 0x37, 0x37, 0x37},
    {0x00, 0x08, 0x00, 0x08, 0x00, 0x08, 0x00, 0x08},
    {0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x77, 0x70},
    {0x07, 0x73, 0x30, 0x07, 0x73, 0x30, 0x07, 0x03},
    {0x08, 0x05, 0x08, 0x05, 0x08, 0x05, 0x08, 0x55},
    {0x07, 0x70, 0x00, 0x07, 0x07, 0x70, 0x00, 0x07},
    {0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66},
};

static const uint8_t OH_POOL[6][8] = {
    /* (FASE 7 2026-12-02) A SIXTEENTH PER NIBBLE. Each grid was 17 B of text (16 steps and the NUL)
     * read one character at a time by gen.c: fourteen hundred steps of ASCII describing values 0..9. They
     * are packed now, '.' 0, the digit its value, 'X' 10, and an empty grid marks its first nibble 15 so the
     * "is this lane used" test stays exact -- gp_ch()/gp_used() in gen.c are the only readers. */
    {0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x07, 0x00, 0x07, 0x00, 0x07, 0x00, 0x07},
    {0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x07},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07},
    {0x00, 0x07, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00},
    {0x00, 0x70, 0x00, 0x70, 0x00, 0x70, 0x00, 0x70},
};

static const uint8_t RS_POOL[6][8] = {
    /* (FASE 7 2026-12-02) A SIXTEENTH PER NIBBLE. Each grid was 17 B of text (16 steps and the NUL)
     * read one character at a time by gen.c: fourteen hundred steps of ASCII describing values 0..9. They
     * are packed now, '.' 0, the digit its value, 'X' 10, and an empty grid marks its first nibble 15 so the
     * "is this lane used" test stays exact -- gp_ch()/gp_used() in gen.c are the only readers. */
    {0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x50, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00},
    {0x40, 0x00, 0x00, 0x04, 0x04, 0x00, 0x40, 0x00},
    {0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x05, 0x00},
    {0x00, 0x05, 0x00, 0x05, 0x00, 0x05, 0x00, 0x05},
    {0x00, 0x30, 0x00, 0x03, 0x00, 0x30, 0x00, 0x03},
};

static const uint8_t CB_POOL[4][8] = {
    /* (FASE 7 2026-12-02) A SIXTEENTH PER NIBBLE. Each grid was 17 B of text (16 steps and the NUL)
     * read one character at a time by gen.c: fourteen hundred steps of ASCII describing values 0..9. They
     * are packed now, '.' 0, the digit its value, 'X' 10, and an empty grid marks its first nibble 15 so the
     * "is this lane used" test stays exact -- gp_ch()/gp_used() in gen.c are the only readers. */
    {0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x05, 0x50, 0x00, 0x05, 0x00, 0x05, 0x05, 0x00},
    {0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04},
    {0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02},
};

static const uint8_t TM_POOL[4][8] = {
    /* (FASE 7 2026-12-02) A SIXTEENTH PER NIBBLE. Each grid was 17 B of text (16 steps and the NUL)
     * read one character at a time by gen.c: fourteen hundred steps of ASCII describing values 0..9. They
     * are packed now, '.' 0, the digit its value, 'X' 10, and an empty grid marks its first nibble 15 so the
     * "is this lane used" test stays exact -- gp_ch()/gp_used() in gen.c are the only readers. */
    {0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x44},
    {0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x05},
    {0x00, 0x06, 0x60, 0x00, 0x00, 0x06, 0x60, 0x00},
};

/* the snare's ghost positions, the best first (the sixteenth before 2 and 4, then the "a"s, the "e"s, the "&"s) */
static const uint8_t GHOST_RANK[12] = {3, 7, 11, 15, 13, 5, 9, 1, 14, 6, 10, 2};
/* the hats' accent cells (percent of the hit's velocity on the four sixteenths of a beat) */
enum { HC_FLAT, HC_HOUSE, HC_FUNK, HC_GARAGE, HC_MACHINE };
static const uint8_t HAT_CELL[5][4] = {{100, 100, 100, 100}, {100, 55, 80, 55}, {90, 50, 70, 65}, {110, 40, 60, 90}, {100, 70, 100, 70}};
/* fills on the phrase's last bar */
enum { FL_NONE, FL_ROLL, FL_TOM, FL_DROP, FL_HAT, FL_LINEAR, FL_KICK16, FL_DUB, FL_BREAK };
/* the kits: offsets on the factory kit's {PITCH PMOD DECAY NOISE COLOR} a lane (both patches), then the DRUM track's
 * TONE DECY NOIS DRV */
enum { KIT_DEF, KIT_909, KIT_808, KIT_CLICK, KIT_INDUS, KIT_SOFT, KIT_DUB, KIT_BREAKS, KIT_N };
typedef struct { int8_t d[8][5]; int8_t tone, decy, nois, drv; } gkit_t;
static const gkit_t KIT[KIT_N] = {
    [KIT_DEF]    = {{{0}}, 0, 0, 0, 0},
    [KIT_909]    = {{{-2, 25, -6, 0, 25}, {0, 0, 6, 10, 10}, {0, 0, 4, 0, 0}, {4, 0, -4, 0, 6}, {4, 0, 0, 0, 6}, {0, 10, 0, 0, 10}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}, 6, 0, 0, 6},
    [KIT_808]    = {{{-4, -20, 22, -4, -10}, {-4, -10, -8, 10, -20}, {-2, 0, 0, 0, -10}, {-6, 0, -6, 0, -20}, {-6, 0, -4, 0, -20}, {-4, -10, 10, 0, -10}, {0, 0, 0, 0, -10}, {0, 0, 4, 0, 0}}, -10, 6, 0, 0},
    [KIT_CLICK]  = {{{2, 10, -16, 0, 0}, {6, 0, -20, 20, 10}, {4, 0, -10, 0, 10}, {6, 0, -10, 0, 10}, {6, 0, -16, 0, 10}, {4, 0, -16, 0, 0}, {6, 0, -6, 0, 10}, {4, 0, -10, 0, 10}}, 10, -16, -6, 0},
    [KIT_INDUS]  = {{{-2, 30, 6, 12, 40}, {0, 20, 10, 20, 30}, {0, 0, 6, 10, 20}, {0, 0, 8, 10, 20}, {0, 0, 10, 10, 20}, {0, 20, 8, 10, 30}, {0, 10, 4, 10, 20}, {0, 0, 0, 10, 20}}, 12, 6, 10, 40},
    [KIT_SOFT]   = {{{0, -10, 6, 6, -25}, {-2, 0, 8, 14, -18}, {-2, 0, 6, 0, -20}, {-4, 0, 2, 0, -30}, {-4, 0, 6, 0, -30}, {-2, -10, 6, 6, -20}, {-2, 0, 4, 0, -20}, {-2, 0, 4, 0, -20}}, -20, 4, 4, 0},
    [KIT_DUB]    = {{{-6, -10, 18, 0, -20}, {-6, 0, 12, 8, -10}, {-2, 0, 6, 0, -10}, {-2, 0, 0, 0, -20}, {-2, 0, 6, 0, -20}, {-4, 0, 10, 0, -10}, {-4, 0, 10, 0, 0}, {0, 0, 6, 0, -10}}, -16, 8, 0, 0},
    [KIT_BREAKS] = {{{2, 6, -4, 8, 10}, {2, 6, 2, 16, 20}, {0, 0, 2, 4, 10}, {0, 0, 4, 6, 0}, {0, 0, 8, 6, 0}, {2, 6, 0, 8, 10}, {0, 0, 0, 4, 10}, {0, 0, 0, 0, 0}}, 4, 0, 6, 10},
};

/* ----------------------------------------------------------------------------------------------- bass archetypes --- */
/* 16 steps a bar, a character a step: '.' rest, '=' the note before held on, 'R' root, 'r' root soft, 'x' a dead
 * note (the root, very soft and short), '2' '3' '5' '6' '7' '9' the chord's degrees (in the scale), 'L' the fifth
 * below, '8' the octave, 'A' an approach a semitone under the next chord's root (the fifth when the chord stays),
 * 'B' from a semitone above, 'N' the next chord's root early, 'S' a scale step towards the next root. The flags, a
 * character a step: 'a' accent, 's' slide into the next note, 'g' ghost (soft), '.' nothing. bars: 1, 2 or 4 */
enum { BA_OFFBEAT, BA_OFFOCT, BA_BOUNCE, BA_DEEPWALK, BA_ROLL16, BA_OCTBNC, BA_DETROIT, BA_EBM, BA_ITALO, BA_ITALO16,
       BA_SYNTHW, BA_PSY, BA_PUMP8, BA_UKG, BA_SPEEDG, BA_JAMERSON, BA_AROUND, BA_ONTHEONE, BA_SLAP, BA_GOODTIME,
       BA_WALK, BA_WALK2, BA_TWOFEEL, BA_BOOGIE, BA_COUNTRY, BA_SKA, BA_TUMBAO, BA_BOSSA, BA_ROCK8, BA_ROOT5,
       BA_PUNK16, BA_DUST, BA_MCCART, BA_HOOK, BA_MOTORIK, BA_ANGULAR, BA_INDIE, BA_ONEDROP, BA_ONEDROP2, BA_STEPPERS,
       BA_ROCKERS, BA_DUB, BA_BOOMBAP, BA_TRAP, BA_DNB, BA_JUNGLE, BA_WOBBLE, BA_PEDAL, BA_FIFTHS, BA_NEOARP,
       BA_SUICIDE, BA_DARK8, BA_SEQ16, BA_ACID, BA_NITZER1, BA_NITZER2, BA_NITZER3, BA_RADIO, BA_HOOK2, BA_BLUEMON,
       BA_CEREMONY, BA_ATL808, BA_UKDRILL, BA_RAGE808, BA_N };
/* (FASE 1/9) THE 64 ARCHETYPE STRINGS ARE ONE BLOB EACH: rows carry uint16 offsets from a leading NUL
 * (offset 0 = none, as the old null pointer) instead of two 4-byte pointers; gen.c adds the offset to the blob. */
static const char BASS_N_BLOB[] =
    "\0""..R...R...R...R.\0""..8...R...8...R.\0""R.8.R.8.R.8.R.8A\0""R..R..5..7.8..5R\0"
    "RRRRRRRRRRRRRRRR\0""R.8.R.8.R.8.R.85\0""R..R..5.7..8....R..R..5.6..5..3.\0""R.8RR.8RR.8RR8R8\0"
    "R.8.R.8.R.8.R.8.\0""RR88RR88RR88RR88\0""R585R585R585R585\0"".RRR.RRR.RRR.RRR\0""R=R=R=R=R=R=R=R=\0"
    "R..R..5...R..7.N\0""R.8...8.R.8...58\0""R.xR.5.67.x8.5A.\0""R..x3.R.x5.5..NR\0""R..R..R......R.x\0"
    "Rx8xR.x8Rx7x8.xR\0""R...R.5.6..7.8..N...R.5.6.7.8..8\0""R===3===5===A===\0""R===2===5===6=A=\0"
    "R=======5=====A.\0""R.3.5.6.7.6.5.3.R.3.5.6.7.6.5.A.\0""R=======L=======R===L===S===A===\0"
    "R.3.5.6.8.6.5.3.\0""R......5====N====......5====N===\0""R=====L.R=====L.\0""R.R.R.R.R.R.R.Sx\0"
    "R.R.5.5.R.R.5.A.\0""R..R.R........78\0""3=5=6=5=3=2=R=A=\0""8.8.9.8.7.8.5.5.\0""R.R.R.R.R.R.5.5.\0"
    "R..R..7..R..5..8\0""R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.R.3.5.6.8.A.\0"
    "..R.5..R..R.7.....R.5..R..8.5.3.\0""R.....8.R....5..\0""R.xR.5x.R.xR.5.x\0""R.R...5.R.R.7...\0"
    "R=====....5R===.\0""R==...R=5=.....A\0""R=========R=====R=====5=7=====R=\0""R=====..R==...7=\0"
    "R..R..R...R.R...\0""R=========R===5=\0"
    "R===============================================================\0""R=======L=======\0"
    "R==5==8===5===R=\0""R.R.5.R.R.R.7.5.\0""R.R.R.R.R.R.R.R.\0""R858R858R858R858\0""R.R8R.R8R.R3R8R8\0"
    "RR8RRR8RRR8RRR3RRR8RRR8RRR8RR2R8\0""R.RR.R8.R.RR.R3.\0""R===============R=======5===7===\0"
    "R.5.8.7.R.5.8.5.R.5.8.7.8.7.5.3.\0""R8R8R8R8R8R8R8R8R8R8R8R8R8R85858\0"
    "R.R.R.3.5.5.5.3.R.R.R.3.5.5.7.8.\0""R=====..R===8=5=R=====..R=8=7=R=\0"
    "R=========..8=5=R=======..8=9=8=\0""R==R==8.R==5==2=R==R==8.R==8=52=\0";
static const char BASS_F_BLOB[] =
    "\0""a...............\0""a.............s.\0""..a...a...a...a.\0""a...a...a...a...\0"
    "..............s.\0""..g.......g.....\0""...g....g.....s.\0""a..............g\0""ag.ga.g.ag.g..g.\0"
    "a.......a......g\0""..g...g...g....g\0""..........s.....\0""......................s.......s.\0"
    "a.......a.......\0""a...a...a...a...a...a...a...a...\0""a.....a.a.....a.\0"
    "a.......a.......a.......a.......\0""a...........s.s.a.........s.s...\0"
    "a...........s.s.a.........s.s.s.\0""a.....s.a.....s.a.....s.a....ss.\0";
typedef struct { uint16_t n, f; uint8_t bars; } barch_t;
static const barch_t BASS_ARCH[BA_N] = {
    [BA_OFFBEAT]  = {1, 0, 1},
    [BA_OFFOCT]   = {18, 0, 1},
    [BA_BOUNCE]   = {35, 1, 1},
    [BA_DEEPWALK] = {52, 18, 1},
    [BA_ROLL16]   = {69, 35, 1},
    [BA_OCTBNC]   = {86, 0, 1},
    [BA_DETROIT]  = {103, 0, 2},
    [BA_EBM]      = {136, 52, 1},
    [BA_ITALO]    = {153, 0, 1},
    [BA_ITALO16]  = {170, 0, 1},
    [BA_SYNTHW]   = {187, 0, 1},
    [BA_PSY]      = {204, 0, 1},
    [BA_PUMP8]    = {221, 0, 1},
    [BA_UKG]      = {238, 69, 1},
    [BA_SPEEDG]   = {255, 69, 1},
    [BA_JAMERSON] = {272, 86, 1},
    [BA_AROUND]   = {289, 103, 1},
    [BA_ONTHEONE] = {306, 120, 1},
    [BA_SLAP]     = {323, 137, 1},
    [BA_GOODTIME] = {340, 0, 2},
    [BA_WALK]     = {373, 0, 1},
    [BA_WALK2]    = {390, 0, 1},
    [BA_TWOFEEL]  = {407, 0, 1},
    [BA_BOOGIE]   = {424, 0, 2},
    [BA_COUNTRY]  = {457, 0, 2},
    [BA_SKA]      = {490, 0, 1},
    [BA_TUMBAO]   = {507, 0, 2},
    [BA_BOSSA]    = {540, 0, 1},
    [BA_ROCK8]    = {557, 154, 1},
    [BA_ROOT5]    = {574, 0, 1},
    [BA_PUNK16]   = {69, 52, 1},
    [BA_DUST]     = {591, 0, 1},
    [BA_MCCART]   = {608, 0, 1},
    [BA_HOOK]     = {625, 0, 1},
    [BA_MOTORIK]  = {642, 0, 1},
    [BA_ANGULAR]  = {659, 0, 1},
    [BA_INDIE]    = {676, 0, 4},
    [BA_ONEDROP]  = {741, 0, 2},
    [BA_ONEDROP2] = {774, 0, 1},
    [BA_STEPPERS] = {791, 171, 1},
    [BA_ROCKERS]  = {808, 0, 1},
    [BA_DUB]      = {825, 188, 1},
    [BA_BOOMBAP]  = {842, 0, 1},
    [BA_TRAP]     = {859, 205, 2},
    [BA_DNB]      = {892, 69, 1},
    [BA_JUNGLE]   = {909, 0, 1},
    [BA_WOBBLE]   = {926, 69, 1},
    [BA_PEDAL]    = {943, 0, 4},
    [BA_FIFTHS]   = {1008, 0, 1},
    [BA_NEOARP]   = {1025, 0, 1},
    [BA_SUICIDE]  = {1042, 238, 1},
    [BA_DARK8]    = {1059, 52, 1},
    [BA_SEQ16]    = {1076, 0, 1},
    [BA_ACID]     = {0, 0, 1},                          /* (procedural: the 303's rules) */
    [BA_NITZER1]  = {1093, 52, 1},
    [BA_NITZER2]  = {1110, 255, 2},
    [BA_NITZER3]  = {1143, 288, 1},
    [BA_RADIO]    = {1160, 0, 2},
    [BA_HOOK2]    = {1193, 305, 2},
    [BA_BLUEMON]  = {1226, 255, 2},
    [BA_CEREMONY] = {1259, 305, 2},
    [BA_ATL808]   = {1292, 338, 2},
    [BA_UKDRILL]  = {1325, 371, 2},
    [BA_RAGE808]  = {1358, 404, 2},
};
enum { KM_DOUBLE, KM_ANSWER, KM_SUSTAIN, KM_INTERLOCK, KM_808 };   /* the bass against the kick (808: the bass IS the
                                                         * kick's rhythm, a long note a kick: trap, drill, rage) */

/* ------------------------------------------------------------------------------------------------- harmony --- */
/* a chord's quality: its notes as steps of the scale from its root (a stack), POWER in semitones */
enum { Q_TRI, Q_7, Q_9, Q_ADD9, Q_SUS2, Q_SUS4, Q_6, Q_QUART, Q_POWER, Q_11, Q_7NO5, Q_N };
static const int8_t QSTACK[Q_N][4] = {{0, 2, 4, 127}, {0, 2, 4, 6}, {0, 2, 6, 8}, {0, 2, 4, 8}, {0, 1, 4, 127}, {0, 3, 4, 127},
                                      {0, 2, 4, 5}, {0, 3, 6, 9}, {0, 127, 127, 127}, {0, 2, 6, 10}, {0, 2, 6, 127}};
#define CQ_DOM 0x80u                                    /* the quality's bit 7: the third raised (a dominant in minor) */
typedef struct { uint8_t n; int8_t deg[4]; uint8_t q[4]; } gprog_t;
enum { PR_ONE, PR_I_VII, PR_I_VI, PR_I_IV, PR_I_V, PR_AEOL, PR_CYCLE, PR_POP, PR_AXIS, PR_50S, PR_JAZZ, PR_ANDAL,
       PR_MINOR4, PR_I_II, PR_I_III, PR_PLAGAL, PR_IV_I, PR_DESC, PR_SUS, PR_NEOCL, PR_TRANCE, PR_DORIAN, PR_RADIO,
       PR_PYRAMID, PR_N };
static const gprog_t PROG[PR_N] = {
    [PR_ONE]    = {1, {0}, {Q_7}},
    [PR_I_VII]  = {2, {0, 6}, {Q_TRI, Q_TRI}},
    [PR_I_VI]   = {2, {0, 5}, {Q_7, Q_7}},
    [PR_I_IV]   = {2, {0, 3}, {Q_7, Q_7}},
    [PR_I_V]    = {2, {0, 4}, {Q_TRI, Q_TRI}},
    [PR_AEOL]   = {4, {0, 5, 2, 6}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_CYCLE]  = {4, {0, 3, 4, 0}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_POP]    = {4, {0, 4, 5, 3}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_AXIS]   = {4, {5, 3, 0, 4}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_50S]    = {4, {0, 5, 3, 4}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_JAZZ]   = {4, {1, 4, 0, 0}, {Q_7, Q_7, Q_9, Q_6}},
    [PR_ANDAL]  = {4, {0, 6, 5, 4}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI | CQ_DOM}},
    [PR_MINOR4] = {4, {0, 3, 6, 2}, {Q_7, Q_7, Q_TRI, Q_TRI}},
    [PR_I_II]   = {2, {0, 1}, {Q_9, Q_9}},
    [PR_I_III]  = {2, {0, 2}, {Q_7, Q_7}},
    [PR_PLAGAL] = {4, {0, 3, 0, 4}, {Q_7, Q_7, Q_7, Q_7NO5}},
    [PR_IV_I]   = {2, {3, 0}, {Q_7, Q_7}},
    [PR_DESC]   = {4, {0, 6, 5, 6}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_SUS]    = {2, {0, 4}, {Q_SUS4, Q_SUS2}},
    [PR_NEOCL]  = {4, {0, 4, 5, 3}, {Q_7, Q_7, Q_7, Q_ADD9}},
    [PR_TRANCE] = {4, {0, 5, 6, 3}, {Q_TRI, Q_TRI, Q_TRI, Q_TRI}},
    [PR_DORIAN] = {2, {0, 3}, {Q_7, Q_7}},
    [PR_RADIO]  = {4, {0, 5, 6, 3}, {Q_ADD9, Q_7, Q_SUS2, Q_ADD9}},   /* (0.6.95) i add9, VI7, VII sus2, iv add9 */
    [PR_PYRAMID] = {4, {0, 2, 5, 4}, {Q_7, Q_TRI, Q_7, Q_SUS4}},
};
/* how the chords are voiced: PAD led to the nearest voicing in C3..G5 as written; PLAIN the same but triads whatever
 * the progression says; RICH sevenths and ninths added; SUS suspensions; QUART fourths; POWER root fifth octave;
 * PLANE the same shape moved in parallel (techno, impressionism) */
enum { VM_PAD, VM_PLAIN, VM_RICH, VM_SUS, VM_QUART, VM_POWER, VM_PLANE };
/* how the chord track plays: held, swelling, stabbed on offbeats, pulsed, dubbed (a stab or two a bar through the
 * delay), skanked (reggae's offbeat eighths), comped (jazz, syncopated), power (a push on the bar), a drone, sparse,
 * broken sixteenths (UKG), trance (gated sixteenths) */
enum { CS_HOLD, CS_SWELL, CS_STAB, CS_PULSE, CS_DUB, CS_SKANK, CS_COMP, CS_POWER, CS_DRONE, CS_SPARSE, CS_BROKEN,
       CS_TRANCE };
/* the arp: an order over the chord's notes (indices, +4 an octave up, -1 the end), its rate in steps, its gate */
enum { AP_UP, AP_UPDOWN, AP_DOWN, AP_ALBERTI, AP_GLASS, AP_PULSE, AP_SEQ, AP_WALK, AP_CYCLE3, AP_CYCLE5, AP_TRANCE,
       AP_BROKEN, AP_OCTAVES, AP_N };
typedef struct { int8_t ord[8]; uint8_t rate, gate; uint16_t mask; } garp_t;
static const garp_t ARP[AP_N] = {
    [AP_UP]      = {{0, 1, 2, 3, 4, 5, 6, 7}, 1, 50, 0xFFFF},
    [AP_UPDOWN]  = {{0, 1, 2, 3, 2, 1, -1}, 2, 60, 0xFFFF},
    [AP_DOWN]    = {{3, 2, 1, 0, 7, 6, 5, 4}, 1, 50, 0xFFFF},
    [AP_ALBERTI] = {{0, 3, 1, 3, -1}, 1, 70, 0xFFFF},
    [AP_GLASS]   = {{0, 1, 2, 0, 1, 2, 3, 2}, 1, 75, 0xFFFF},
    [AP_PULSE]   = {{0, 0, 0, 0, 0, 0, 0, 2}, 1, 40, 0xFFFF},
    [AP_SEQ]     = {{0, 3, 1, 3, -1}, 1, 45, 0xFFFF},
    [AP_WALK]    = {{0, 2, 1, 3, 2, 0, 3, 1}, 1, 55, 0xFFFF},
    [AP_CYCLE3]  = {{0, 2, 5, -1}, 1, 55, 0xFFFF},
    [AP_CYCLE5]  = {{0, 1, 2, 3, 6, -1}, 1, 55, 0xFFFF},
    [AP_TRANCE]  = {{0, 4, 1, 5, 2, 6, 3, 7}, 1, 35, 0xDB6D},   /* (a trance gate: x.xx.xx.xx.xx.xx) */
    [AP_BROKEN]  = {{0, 2, 1, 3, -1}, 2, 60, 0xB6DB},
    [AP_OCTAVES] = {{0, 4, 0, 4, 1, 5, 0, 4}, 1, 45, 0xFFFF},
};
/* the lead: a motif in phrases, an ostinato cell on an euclid, sparse long chord tones, Part's scale line, a machine's
 * figure, a two-bar hook (call and answer), none */
enum { LD_MOTIF, LD_OSTINATO, LD_SPARSE, LD_TINTI, LD_MECH, LD_HOOK, LD_NONE };

/* ------------------------------------------------------------------------------------------ sounds and mix --- */
#define EG_WH 7u                                        /* WHEEL (the others: song_dice.c) */
/* a recipe: three engines it may take (the first the likeliest), words of the factory presets that fit (any engine),
 * then what the role asks of the sound: ADSR ranges, the filter (type: LP HP BP, 255 the engine's own), its cutoff and
 * resonance, the envelope on it, a slow LFO on it, drive and chorus, glide, the voice mode */
typedef struct {
    uint8_t eng[3];
    uint16_t w[3];                                        /* offset in RECIPE_W, 0 none */
    uint8_t atk[2], dec[2], sus[2], rel[2];
    uint8_t ftype, cut[2], res[2], envf[2], lfo[2], lfo_rate[2], dist[2], chor[2], glide, voice;
} grecipe_t;
enum { SR_SUB, SR_ACID, SR_REESE, SR_FMBASS, SR_ROCKBASS, SR_HOOK, SR_WOW, SR_PAD, SR_STRINGS, SR_CHOIR, SR_ORGAN,
       SR_EP, SR_STAB, SR_DUBCHORD, SR_PLUCK, SR_BELL, SR_LEAD, SR_VOXLEAD, SR_CHIP, SR_KEYS, SR_DRONE, SR_NOISE,
       SR_TEXTURE, SR_HOOVER, SR_WALL, SR_GTR, SR_SINEKEY, SR_EBMBASS, SR_808GLIDE, SR_N };
/* (FASE 8 2026-12-02) ONE COPY OF EACH RECIPE WORD. The thirty recipes named ninety words, sixty-five of them already
 * named by another recipe: ninety pointers of four bytes became one blob and a 16-bit offset each. Offset 0 is
 * the empty string, so `w[k]` is 0 exactly where it used to be a NULL pointer. */
static const char RECIPE_W[] =
    "\0""INGOT SUB\0""SUB BASS\0""TRI BASS\0""ACID\0""FERAL 303\0""SQR BASS\0""WORM REESE\0"
    "REESE\0""GRAVE GROWL\0""REACTOR SUB\0""FM BASS\0""HARD BASS\0""REED BASS\0""FAT BASS\0"
    "SYN BASS\0""WRAITH GROW\0""WOW BASS\0""TALK BOX\0""WITCH PAD\0""JUNO PAD\0""CHERENKOV\0"
    "STRINGS\0""FM STRINGS\0""VOX PAD\0""BLACK CHOIR\0""CHOIR\0""DEAD SAINT\0""DOOM CATH\0"
    "DUB ORGAN\0""BLOOD ORGAN\0""TINE EP\0""DX KEYS\0""CZ PIANO\0""PLASMA CORE\0""DUB STAB\0"
    "DIGI STAB\0""PWM STR\0""ARP PLUCK\0""FM PLUCK\0""PLUCK\0""CRYPT BELL\0""SOFT BELL\0"
    "ICE BELL\0""HEARTH LEAD\0""MOOG LEAD\0""GHOUL VOX\0""VOX LEAD\0""DATAMOSH\0""GB ARP\0"
    "PULSE LD\0""GLASS KEYS\0""RING KEYS\0""SOFT KEYS\0""DARK PAD\0""ASH CLOUD\0""GEIGER HISS\0"
    "SEA\0""TAPE AIR\0""HISS PAD\0""CRACKLE\0""HOOVER\0""RAVE\0""HARP\0""WOOD\0""SINE KEY\0";
#define recipe_word(r, k) ((r)->w[k] ? RECIPE_W + (r)->w[k] : (const char *)0)
static const grecipe_t RECIPE_SRC[SR_N] = {
    [SR_SUB]      = {{EG_A, EG_A, EG_LO}, {1, 11, 20}, {0, 1}, {55, 75}, {90, 120}, {15, 35}, 0, {30, 48}, {0, 10}, {0, 10}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, 0, V_LEGATO},
    [SR_ACID]     = {{EG_A, EG_A, EG_PH}, {29, 34, 44}, {0, 2}, {38, 60}, {0, 30}, {20, 40}, 0, {40, 64}, {55, 90}, {40, 62}, {0, 0}, {0, 0}, {12, 36}, {0, 0}, 30, V_LEGATO},
    [SR_REESE]    = {{EG_A, EG_A, EG_PH}, {53, 64, 70}, {2, 8}, {70, 90}, {100, 120}, {30, 45}, 0, {40, 62}, {15, 35}, {0, 10}, {0, 0}, {0, 0}, {10, 30}, {20, 40}, 20, V_LEGATO},
    [SR_FMBASS]   = {{EG_FM, EG_PH, EG_LO}, {82, 94, 102}, {0, 2}, {45, 70}, {40, 90}, {18, 35}, 0, {50, 80}, {10, 30}, {10, 30}, {0, 0}, {0, 0}, {0, 15}, {0, 0}, 0, V_LEGATO},
    [SR_ROCKBASS] = {{EG_A, EG_A, EG_PH}, {44, 112, 122}, {0, 3}, {50, 75}, {70, 110}, {20, 40}, 0, {50, 76}, {10, 30}, {10, 25}, {0, 0}, {0, 0}, {15, 40}, {0, 0}, 0, V_LEGATO},
    [SR_HOOK]     = {{EG_A, EG_A, EG_PH}, {44, 131, 122}, {0, 2}, {60, 85}, {90, 115}, {30, 50}, 0, {60, 86}, {10, 24}, {5, 15}, {0, 0}, {0, 0}, {5, 20}, {35, 65}, 0, V_LEGATO},
    [SR_WOW]      = {{EG_VO, EG_A, EG_PH}, {140, 152, 161}, {0, 2}, {60, 75}, {60, 80}, {25, 35}, 0, {70, 100}, {10, 30}, {10, 30}, {0, 0}, {0, 0}, {10, 20}, {0, 0}, 0, V_LEGATO},
    [SR_PAD]      = {{EG_A, EG_FM, EG_PH}, {170, 180, 189}, {55, 100}, {80, 100}, {100, 120}, {80, 115}, 0, {44, 68}, {10, 25}, {5, 20}, {8, 20}, {4, 16}, {0, 0}, {25, 60}, 0, V_POLY},
    [SR_STRINGS]  = {{EG_A, EG_PH, EG_FM}, {199, 207, 218}, {40, 80}, {80, 100}, {105, 125}, {70, 100}, 0, {50, 76}, {8, 20}, {0, 12}, {6, 16}, {4, 14}, {0, 0}, {40, 70}, 0, V_POLY},
    [SR_CHOIR]    = {{EG_VO, EG_VO, EG_FM}, {226, 238, 244}, {60, 100}, {90, 100}, {105, 120}, {85, 115}, 0, {60, 90}, {0, 10}, {0, 8}, {6, 12}, {3, 10}, {0, 0}, {50, 80}, 0, V_POLY},
    [SR_ORGAN]    = {{EG_WH, EG_WH, EG_PH}, {255, 265, 275}, {0, 2}, {64, 64}, {127, 127}, {25, 45}, 0, {60, 90}, {0, 10}, {0, 0}, {0, 0}, {0, 0}, {0, 15}, {0, 20}, 0, V_POLY},
    [SR_EP]       = {{EG_FM, EG_PH, EG_FM}, {287, 295, 303}, {0, 2}, {70, 90}, {20, 50}, {50, 75}, 0, {60, 90}, {0, 15}, {5, 20}, {0, 0}, {0, 0}, {0, 0}, {10, 30}, 0, V_POLY},
    [SR_STAB]     = {{EG_A, EG_PH, EG_FM}, {312, 324, 333}, {0, 6}, {55, 72}, {30, 70}, {25, 45}, 0, {50, 78}, {15, 40}, {15, 40}, {0, 0}, {0, 0}, {0, 15}, {15, 40}, 0, V_POLY},
    [SR_DUBCHORD] = {{EG_A, EG_PH, EG_FM}, {324, 265, 343}, {0, 8}, {50, 70}, {20, 60}, {30, 50}, 2, {46, 66}, {25, 45}, {10, 30}, {0, 0}, {0, 0}, {0, 0}, {20, 50}, 0, V_POLY},
    [SR_PLUCK]    = {{EG_A, EG_FM, EG_PH}, {351, 361, 370}, {0, 3}, {40, 66}, {0, 20}, {35, 60}, 0, {58, 86}, {20, 50}, {30, 55}, {0, 0}, {0, 0}, {0, 0}, {0, 20}, 0, V_POLY},
    [SR_BELL]     = {{EG_FM, EG_PH, EG_A}, {376, 387, 397}, {0, 2}, {80, 100}, {0, 10}, {70, 100}, 0, {70, 100}, {0, 20}, {0, 10}, {0, 0}, {0, 0}, {0, 0}, {0, 20}, 0, V_POLY},
    [SR_LEAD]     = {{EG_A, EG_PH, EG_FM}, {406, 312, 418}, {2, 20}, {50, 85}, {30, 90}, {30, 70}, 0, {56, 84}, {15, 40}, {15, 40}, {0, 14}, {6, 24}, {0, 25}, {0, 30}, 15, V_LEGATO},
    [SR_VOXLEAD]  = {{EG_VO, EG_A, EG_FM}, {428, 438, 161}, {4, 20}, {55, 85}, {40, 95}, {35, 70}, 0, {60, 90}, {10, 30}, {10, 25}, {0, 10}, {6, 20}, {0, 10}, {10, 35}, 20, V_LEGATO},
    [SR_CHIP]     = {{EG_LO, EG_LO, EG_PH}, {447, 456, 463}, {0, 4}, {45, 75}, {25, 80}, {20, 50}, 0, {70, 110}, {10, 30}, {10, 30}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, 0, V_LEGATO},
    [SR_KEYS]     = {{EG_A, EG_FM, EG_PH}, {472, 483, 493}, {0, 4}, {65, 85}, {20, 50}, {45, 70}, 0, {60, 90}, {5, 20}, {5, 20}, {0, 0}, {0, 0}, {0, 0}, {10, 30}, 0, V_POLY},
    [SR_DRONE]    = {{EG_A, EG_FM, EG_PH}, {189, 503, 512}, {90, 120}, {90, 100}, {120, 127}, {100, 125}, 0, {36, 60}, {15, 35}, {0, 10}, {10, 24}, {2, 8}, {0, 0}, {30, 60}, 0, V_POLY},
    [SR_NOISE]    = {{EG_NO, EG_NO, EG_LO}, {522, 534, 538}, {80, 120}, {90, 100}, {110, 127}, {80, 120}, 255, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, 0, V_POLY},
    [SR_TEXTURE]  = {{EG_NO, EG_LO, EG_VO}, {512, 547, 556}, {70, 110}, {90, 100}, {110, 127}, {90, 120}, 2, {40, 70}, {20, 50}, {0, 10}, {10, 30}, {2, 10}, {0, 0}, {20, 50}, 0, V_POLY},
    [SR_HOOVER]   = {{EG_A, EG_A, EG_PH}, {564, 571, 343}, {4, 12}, {60, 90}, {60, 110}, {35, 60}, 0, {60, 90}, {10, 25}, {10, 30}, {0, 0}, {0, 0}, {15, 35}, {40, 60}, 0, V_POLY},
    [SR_WALL]     = {{EG_A, EG_A, EG_PH}, {503, 180, 199}, {30, 60}, {90, 100}, {110, 127}, {80, 110}, 0, {50, 70}, {0, 10}, {0, 10}, {6, 14}, {3, 9}, {30, 55}, {40, 70}, 0, V_POLY},
    [SR_GTR]      = {{EG_PH, EG_A, EG_FM}, {576, 333, 370}, {2, 10}, {70, 90}, {60, 100}, {50, 80}, 2, {56, 80}, {15, 35}, {5, 20}, {0, 0}, {0, 0}, {5, 25}, {20, 40}, 0, V_POLY},
    [SR_SINEKEY]  = {{EG_A, EG_FM, EG_PH}, {472, 581, 586}, {0, 4}, {70, 90}, {30, 60}, {50, 80}, 0, {60, 90}, {0, 15}, {0, 15}, {0, 0}, {0, 0}, {0, 0}, {0, 20}, 0, V_POLY},
    /* (0.6.95) the EBM bass: a square, short and punchy, the filter's envelope on it, driven */
    [SR_EBMBASS]  = {{EG_A, EG_A, EG_PH}, {131, 102, 44}, {0, 1}, {34, 50}, {10, 40}, {12, 25}, 0, {58, 80}, {15, 35}, {25, 45}, {0, 0}, {0, 0}, {18, 40}, {0, 0}, 0, V_LEGATO},
    /* Trap / UK Drill 808 sub with portamento glide and warm saturation */
    [SR_808GLIDE] = {{EG_A, EG_FM, EG_LO}, {1, 82, 11}, {0, 1}, {65, 90}, {80, 115}, {25, 45}, 0, {36, 56}, {8, 22}, {12, 28}, {0, 0}, {0, 0}, {15, 38}, {0, 0}, 38, V_LEGATO},
};
/* (0.6.95) a throw its own: the neighbours a throw may take instead (the drum map's family, the chords' play, a role's
 * recipe), so two throws of a genre are not the same piece in another key */
static const uint8_t DM_ALT[DM_NONE][2] = {
    [DM_HOUSE] = {DM_DEEP, DM_TECHHOUSE}, [DM_DEEP] = {DM_HOUSE, DM_MICRO}, [DM_MICRO] = {DM_DEEP, DM_DUBTECH},
    [DM_TECHHOUSE] = {DM_HOUSE, DM_TECHNO}, [DM_TECHNO] = {DM_DETROIT, DM_HYPNO}, [DM_DETROIT] = {DM_TECHNO, DM_HOUSE},
    [DM_DUBTECH] = {DM_MICRO, DM_HYPNO}, [DM_HYPNO] = {DM_TECHNO, DM_DUBTECH}, [DM_HARD] = {DM_TECHNO, DM_EBM},
    [DM_ELECTRO] = {DM_RBOX, DM_KLING}, [DM_EBM] = {DM_HARD, DM_DARKWAVE}, [DM_ITALO] = {DM_DISCO, DM_SYNTHPOP},
    [DM_SYNTHPOP] = {DM_ITALO, DM_RBOX}, [DM_DARKWAVE] = {DM_POSTPUNK, DM_EBM}, [DM_POSTPUNK] = {DM_JOYDIV, DM_NEWORDER},
    [DM_JOYDIV] = {DM_POSTPUNK, DM_NEWORDER}, [DM_NEWORDER] = {DM_POSTPUNK, DM_JOYDIV},
    [DM_TRIBAL] = {DM_POSTPUNK, DM_AFRO}, [DM_RBOX] = {DM_SYNTHPOP, DM_KLING}, [DM_KLING] = {DM_RBOX, DM_MOTORIK},
    [DM_MOTORIK] = {DM_KLING, DM_INDIE}, [DM_INDIE] = {DM_MOTORIK, DM_SHOEGAZE}, [DM_SHOEGAZE] = {DM_INDIE, DM_SPARSE},
    [DM_FUNK] = {DM_AFRO, DM_BOOMBAP}, [DM_DISCO] = {DM_ITALO, DM_HOUSE}, [DM_BOOMBAP] = {DM_FUNK, DM_TRAP},
    [DM_TRAP] = {DM_TRAP_ATL, DM_UK_DRILL}, [DM_UKG] = {DM_BREAKS, DM_HOUSE}, [DM_DUBSTEP] = {DM_TRAP, DM_DNB},
    [DM_BREAKS] = {DM_UKG, DM_DNB}, [DM_DNB] = {DM_BREAKS, DM_DUBSTEP}, [DM_ONEDROP] = {DM_STEPPERS, DM_ROCKERS},
    [DM_STEPPERS] = {DM_ONEDROP, DM_ROCKERS}, [DM_ROCKERS] = {DM_ONEDROP, DM_STEPPERS}, [DM_JAZZ] = {DM_BOSSA, DM_SPARSE},
    [DM_BOSSA] = {DM_JAZZ, DM_AFRO}, [DM_AFRO] = {DM_FUNK, DM_TRIBAL}, [DM_SPARSE] = {DM_JAZZ, DM_IDM}, [DM_IDM] = {DM_SPARSE, DM_BREAKS},
    [DM_TRAP_ATL] = {DM_TRAP_ATL, DM_TRAP}, [DM_UK_DRILL] = {DM_UK_DRILL, DM_UK_DRILL},
    [DM_PHONK] = {DM_PHONK, DM_TRAP_ATL}, [DM_RAGE] = {DM_RAGE, DM_TRAP_ATL},
};
/* (DIETA XIP 2026-12-24) THE THIRTY RECIPES AND THEIR WORDS LIVE PACKED, exactly like the genre rows below.
 * grecipe_t holds no pointer since FASE 8 replaced them with 16-bit offsets into RECIPE_W, so both tables are
 * pure bytes and LZ4 gives XIP back: RECIPE_SRC and RECIPE_W_SRC are the compiler's own copies, the packer reads
 * them, and --gc-sections drops them from the image because nothing takes their address once the lengths are in
 * the header. RECIPE_B is expanded into the pool by lz4_tables_init() at boot (lz4_tab.c), so recipe_word() and
 * &RECIPE[i] keep working. RECIPE_W stays in XIP: its 596 B would need a fourth buffer and no window has that
 * much left over a floor. A build without the packed header (this host, which has no pi32v2 compiler) keeps the
 * tables themselves: same behaviour, no blob to decode. */
#if !defined(QG_PRESET_SOURCE) && defined(LZ4_RP_LEN) && LZ4_RP_LEN
extern uint8_t RECIPE_B[];
static const grecipe_t *const RECIPE = (const grecipe_t *)(const void *)RECIPE_B;
#else
static const grecipe_t *const RECIPE = RECIPE_SRC;
#endif
static const uint8_t CS_ALT[CS_TRANCE + 1][2] = {
    [CS_HOLD] = {CS_SWELL, CS_PULSE}, [CS_SWELL] = {CS_HOLD, CS_PULSE}, [CS_STAB] = {CS_PULSE, CS_DUB}, [CS_PULSE] = {CS_STAB, CS_HOLD},
    [CS_DUB] = {CS_STAB, CS_SPARSE}, [CS_SKANK] = {CS_DUB, CS_STAB}, [CS_COMP] = {CS_STAB, CS_BROKEN}, [CS_POWER] = {CS_PULSE, CS_HOLD},
    [CS_DRONE] = {CS_HOLD, CS_SWELL}, [CS_SPARSE] = {CS_HOLD, CS_DUB}, [CS_BROKEN] = {CS_COMP, CS_STAB}, [CS_TRANCE] = {CS_PULSE, CS_STAB},
};
static const uint8_t SR_ALT[SR_N][2] = {
    [SR_SUB] = {SR_808GLIDE, SR_REESE}, [SR_ACID] = {SR_SUB, SR_FMBASS}, [SR_REESE] = {SR_FMBASS, SR_808GLIDE}, [SR_FMBASS] = {SR_SUB, SR_ROCKBASS},
    [SR_ROCKBASS] = {SR_FMBASS, SR_HOOK}, [SR_HOOK] = {SR_ROCKBASS, SR_FMBASS}, [SR_WOW] = {SR_FMBASS, SR_REESE}, [SR_PAD] = {SR_STRINGS, SR_CHOIR},
    [SR_STRINGS] = {SR_PAD, SR_ORGAN}, [SR_CHOIR] = {SR_PAD, SR_STRINGS}, [SR_ORGAN] = {SR_EP, SR_KEYS}, [SR_EP] = {SR_KEYS, SR_ORGAN},
    [SR_STAB] = {SR_DUBCHORD, SR_HOOVER}, [SR_DUBCHORD] = {SR_STAB, SR_PAD}, [SR_PLUCK] = {SR_BELL, SR_KEYS}, [SR_BELL] = {SR_PLUCK, SR_SINEKEY},
    [SR_LEAD] = {SR_VOXLEAD, SR_HOOVER}, [SR_VOXLEAD] = {SR_LEAD, SR_CHOIR}, [SR_CHIP] = {SR_PLUCK, SR_LEAD}, [SR_KEYS] = {SR_EP, SR_SINEKEY},
    [SR_DRONE] = {SR_PAD, SR_TEXTURE}, [SR_NOISE] = {SR_TEXTURE, SR_DRONE}, [SR_TEXTURE] = {SR_NOISE, SR_DRONE}, [SR_HOOVER] = {SR_STAB, SR_LEAD},
    [SR_WALL] = {SR_STRINGS, SR_PAD}, [SR_GTR] = {SR_PLUCK, SR_KEYS}, [SR_SINEKEY] = {SR_KEYS, SR_BELL}, [SR_EBMBASS] = {SR_ROCKBASS, SR_ACID},
    [SR_808GLIDE] = {SR_808GLIDE, SR_SUB},
};
/* the names the generator never picks (the cheerful, the odd), whatever the role */
static const char *const GEN_NEVER[] = {"ARCADE", "BYTEBEAT", "GOSPEL", "ROCK DRIVE", "METAL", "BYTE VAR", "FLOAT FM",
                                        "FLOAT ARP", "BYTE TONE"};

/* -------------------------------------------------------------------------------------------------- forms --- */
enum { FM_LOOP, FM_PARTS, FM_CLUB, FM_ARC };            /* one loop; A B A C; intro build drop break; a slow arc */

/* -------------------------------------------------------------------------------------------------- genres --- */
/* (DIETA XIP 2026-12-24) THE PACKED TABLES' LENGTHS. gen_lz4_tables.py packs this file's GENRE, RECIPE and
 * RECIPE_W from the compiler's own bytes when the packing pass runs, and writes build/gen/lz4_tables.h with
 * LZ4_GN_LEN / LZ4_RP_LEN / LZ4_RW_LEN -- 0 when this configuration does not compile them. The header is not in
 * the packing pass's include path (the pass produces it), so that pass always keeps the tables themselves, which
 * is exactly what the packer is reading. A build without the header (this host's harness) keeps them too. */
#if !defined(QG_PRESET_SOURCE)
#include "lz4_tables.h"
#endif
#define SC_BLUE 12u                                     /* (the other scales: song_dice.c) */
typedef struct {
    uint16_t name;                                      /* offset in GENRE_N, 0 none */
    uint8_t bpm_lo, bpm_hi, swing;                      /* swing: G_SWING, 0..100 */
    uint8_t scale[4];
    uint8_t drum, drum_pct, kit, ghosts, hats, fills;   /* the map, how often drums play, the kit, snare ghosts a bar
                                                         * at full amount, the hats' cell, the fill */
    int8_t  sd_micro;                                   /* the snare laid back (sixteenths of a step) */
    uint8_t bass[3], bass_lo, kick_mode, bass_gate;     /* three archetypes, the root's lowest note, the kick rule, GATE */
    uint8_t prog[3], cbars, pads, voicing;              /* three progressions, bars a chord, the chords' play, voicing */
    uint8_t arp[2], lead;
    uint8_t amt[GP_N];                                  /* the parts' default amounts (0: the part sleeps) */
    uint8_t snd[GP_N];                                  /* the kit (GP_DRUMS) and a recipe a role */
    uint8_t tex;                                        /* the sixth track's recipe (TRACKS 6) */
    uint8_t rtype, dtime, wet, dtype;                   /* reverb type, delay time (N_DTIME), 0..100 wet, delay type bit 0
                                                         * ANALOG / DIGITAL, bit 1 PING-PONG */
    uint8_t form;
    uint8_t human;                                      /* 0 a machine .. 100 a band: HUMAN and TIMING */
} ggenre_t;
#define AMT(d, b, c, a, l) {d, b, c, a, l}
/* (FASE 8 2026-12-02) THE GENRE NAMES IN ONE BLOB, addressed by offset instead of by pointer. */
static const char GENRE_N[] =
    "\0""GAMMAWAVE\0""WRAITHWAVE\0""TRAP ATL\0""UK DRILL\0""DARK TRAP\0""RAGE TRAP\0""HOUSE\0"
    "DEEP HOUSE\0""MICRO HOUSE\0""TECH HOUSE\0""ACID HOUSE\0""TECHNO\0""DETROIT\0""DUB TECHNO\0"
    "HARD TECHNO\0""HYPNOTIC\0""TRANCE\0""ELECTRO\0""EBM\0""ITALO\0""SYNTH POP\0""DARKWAVE\0"
    "POST PUNK\0""TRIBAL PUNK\0""MINIMAL SYNTH\0""MAN MACHINE\0""MOTORIK\0""INDIE\0""SHOEGAZE\0"
    "POST ROCK\0""FUNK\0""DISCO\0""BOOM BAP\0""TRAP\0""UK GARAGE\0""DUBSTEP\0""BREAKS\0"
    "DRUM & BASS\0""DUB\0""STEPPERS\0""JAZZ\0""BOSSA\0""AFROBEAT\0""AMBIENT\0""NEO CLASSIC\0"
    "IMPRESSION\0""SOUNDTRACK\0""IDM\0""BROKEN\0";
#define genre_name(g) (GENRE_N + (g)->name)
static const ggenre_t GENRE_SRC[] = {
    /* ---- signature Pocket GammaWave / Wraith & Trap / Drill genres */
    {1, 118, 134, 4, {SC_MIN, SC_PHRY, SC_HARM, SC_DOR}, DM_EBM, 100, KIT_INDUS, 1, HC_MACHINE, FL_ROLL, 0,
     {BA_SYNTHW, BA_NITZER1, BA_ACID}, 33, KM_DOUBLE, 50, {PR_ONE, PR_I_VI, PR_MINOR4}, 2, CS_HOLD, VM_RICH,
     {AP_SEQ, AP_OCTAVES}, LD_MOTIF, AMT(95, 95, 75, 65, 55), {KIT_INDUS, SR_REESE, SR_CHOIR, SR_PLUCK, SR_LEAD}, SR_DRONE,
     2, 2, 60, 2, FM_CLUB, 10},
    {11, 104, 126, 6, {SC_PHRY, SC_HARM, SC_MIN, SC_DOR}, DM_DARKWAVE, 100, KIT_808, 1, HC_FLAT, FL_TOM, 1,
     {BA_DARK8, BA_WOBBLE, BA_DUB}, 31, KM_SUSTAIN, 65, {PR_I_VI, PR_MINOR4, PR_ONE}, 2, CS_SWELL, VM_RICH,
     {AP_CYCLE3, AP_GLASS}, LD_HOOK, AMT(85, 95, 85, 55, 50), {KIT_808, SR_SUB, SR_CHOIR, SR_BELL, SR_VOXLEAD}, SR_TEXTURE,
     4, 4, 75, 2, FM_ARC, 20},
    {22, 136, 150, 0, {SC_PHRY, SC_MIN, SC_HARM, SC_MIN}, DM_TRAP_ATL, 100, KIT_808, 0, HC_MACHINE, FL_HAT, 0,
     {BA_ATL808, BA_TRAP, BA_RAGE808}, 29, KM_808, 110, {PR_I_VI, PR_ONE, PR_MINOR4}, 2, CS_SPARSE, VM_RICH,
     {AP_BROKEN, AP_CYCLE3}, LD_OSTINATO, AMT(95, 100, 50, 55, 45), {KIT_808, SR_808GLIDE, SR_PAD, SR_BELL, SR_KEYS}, SR_CHOIR,
     2, 1, 55, 2, FM_PARTS, 5},
    {31, 140, 145, 8, {SC_MIN, SC_PHRY, SC_HARM, SC_MIN}, DM_UK_DRILL, 100, KIT_808, 0, HC_GARAGE, FL_HAT, 0,
     {BA_UKDRILL, BA_ATL808, BA_TRAP}, 29, KM_808, 115, {PR_I_VI, PR_MINOR4, PR_ANDAL}, 2, CS_SWELL, VM_RICH,
     {AP_BROKEN, AP_ALBERTI}, LD_SPARSE, AMT(95, 100, 65, 45, 40), {KIT_808, SR_808GLIDE, SR_CHOIR, SR_KEYS, SR_STRINGS}, SR_DRONE,
     2, 2, 60, 2, FM_CLUB, 10},
    {40, 130, 148, 4, {SC_PHRY, SC_HARM, SC_MIN, SC_PHRY}, DM_PHONK, 100, KIT_808, 0, HC_MACHINE, FL_HAT, 0,
     {BA_ATL808, BA_DARK8, BA_WOBBLE}, 29, KM_808, 105, {PR_ONE, PR_I_II, PR_I_VI}, 2, CS_HOLD, VM_SUS,
     {AP_CYCLE3, AP_OCTAVES}, LD_HOOK, AMT(95, 100, 60, 50, 55), {KIT_808, SR_808GLIDE, SR_CHOIR, SR_BELL, SR_VOXLEAD}, SR_TEXTURE,
     4, 2, 65, 2, FM_PARTS, 10},
    {50, 138, 156, 0, {SC_MIN, SC_PHRY, SC_MIN, SC_HARM}, DM_RAGE, 100, KIT_INDUS, 0, HC_MACHINE, FL_HAT, 0,
     {BA_RAGE808, BA_ATL808, BA_SYNTHW}, 31, KM_808, 95, {PR_I_VI, PR_TRANCE, PR_ONE}, 2, CS_STAB, VM_POWER,
     {AP_TRANCE, AP_OCTAVES}, LD_OSTINATO, AMT(100, 100, 75, 75, 65), {KIT_INDUS, SR_808GLIDE, SR_HOOVER, SR_PLUCK, SR_LEAD}, SR_NOISE,
     2, 1, 45, 3, FM_CLUB, 0},
    /* ---- the club: house */
    {60, 122, 127, 8, {SC_MIN, SC_DOR, SC_MAJ, SC_MIN}, DM_HOUSE, 100, KIT_909, 0, HC_HOUSE, FL_ROLL, 0,
     {BA_OFFBEAT, BA_BOUNCE, BA_OFFOCT}, 36, KM_ANSWER, 45, {PR_I_IV, PR_I_VI, PR_MINOR4}, 1, CS_STAB, VM_RICH,
     {AP_BROKEN, AP_UP}, LD_HOOK, AMT(80, 70, 60, 30, 40), {KIT_909, SR_FMBASS, SR_STAB, SR_PLUCK, SR_KEYS}, SR_NOISE,
     0, 1, 40, 0, FM_CLUB, 10},
    {66, 118, 124, 20, {SC_MIN, SC_DOR, SC_MIN, SC_MPEN}, DM_DEEP, 100, KIT_808, 0, HC_HOUSE, FL_DROP, 1,
     {BA_DEEPWALK, BA_OFFBEAT, BA_UKG}, 36, KM_ANSWER, 50, {PR_I_IV, PR_JAZZ, PR_MINOR4}, 2, CS_DUB, VM_RICH,
     {AP_BROKEN, AP_UPDOWN}, LD_SPARSE, AMT(70, 75, 70, 30, 30), {KIT_808, SR_SUB, SR_EP, SR_KEYS, SR_SINEKEY}, SR_TEXTURE,
     0, 1, 55, 0, FM_CLUB, 20},
    {77, 122, 128, 10, {SC_MIN, SC_DOR, SC_MIN, SC_PHRY}, DM_MICRO, 100, KIT_CLICK, 0, HC_FLAT, FL_DROP, 0,
     {BA_OFFBEAT, BA_DEEPWALK, BA_ROLL16}, 36, KM_ANSWER, 40, {PR_ONE, PR_I_VII, PR_I_IV}, 2, CS_SPARSE, VM_QUART,
     {AP_CYCLE3, AP_WALK}, LD_SPARSE, AMT(70, 65, 40, 45, 20), {KIT_CLICK, SR_FMBASS, SR_PLUCK, SR_PLUCK, SR_CHIP}, SR_TEXTURE,
     0, 1, 45, 0, FM_CLUB, 0},
    {89, 124, 128, 10, {SC_MIN, SC_PHRY, SC_DOR, SC_MIN}, DM_TECHHOUSE, 100, KIT_909, 0, HC_HOUSE, FL_ROLL, 0,
     {BA_OFFBEAT, BA_OFFOCT, BA_BOUNCE}, 36, KM_ANSWER, 40, {PR_ONE, PR_I_VII, PR_I_VI}, 2, CS_STAB, VM_SUS,
     {AP_BROKEN, AP_SEQ}, LD_SPARSE, AMT(85, 80, 40, 30, 25), {KIT_909, SR_FMBASS, SR_STAB, SR_PLUCK, SR_LEAD}, SR_NOISE,
     0, 1, 35, 0, FM_CLUB, 0},
    {100, 122, 130, 8, {SC_MIN, SC_PHRY, SC_DOR, SC_MIN}, DM_HOUSE, 100, KIT_909, 0, HC_HOUSE, FL_ROLL, 0,
     {BA_ACID, BA_ACID, BA_BOUNCE}, 36, KM_SUSTAIN, 60, {PR_ONE, PR_I_VII, PR_I_IV}, 2, CS_STAB, VM_SUS,
     {AP_UP, AP_SEQ}, LD_NONE, AMT(85, 90, 30, 20, 0), {KIT_909, SR_ACID, SR_STAB, SR_PLUCK, SR_LEAD}, SR_NOISE,
     0, 1, 35, 0, FM_CLUB, 0},
    /* ---- the club: techno */
    {111, 128, 136, 4, {SC_MIN, SC_PHRY, SC_MIN, SC_MIN}, DM_TECHNO, 100, KIT_909, 0, HC_MACHINE, FL_DROP, 0,
     {BA_ROLL16, BA_OCTBNC, BA_OFFBEAT}, 33, KM_SUSTAIN, 45, {PR_ONE, PR_ONE, PR_I_VII}, 4, CS_STAB, VM_PLANE,
     {AP_PULSE, AP_SEQ}, LD_OSTINATO, AMT(90, 80, 35, 35, 25), {KIT_909, SR_REESE, SR_STAB, SR_PLUCK, SR_LEAD}, SR_NOISE,
     0, 2, 35, 0, FM_CLUB, 0},
    {118, 124, 132, 8, {SC_MIN, SC_DOR, SC_MIN, SC_MAJ}, DM_DETROIT, 100, KIT_909, 0, HC_HOUSE, FL_ROLL, 0,
     {BA_DETROIT, BA_OCTBNC, BA_SYNTHW}, 36, KM_SUSTAIN, 50, {PR_I_VI, PR_MINOR4, PR_I_IV}, 1, CS_STAB, VM_RICH,
     {AP_UPDOWN, AP_BROKEN}, LD_MOTIF, AMT(85, 80, 60, 45, 45), {KIT_909, SR_FMBASS, SR_STRINGS, SR_PLUCK, SR_LEAD}, SR_PAD,
     0, 1, 45, 0, FM_CLUB, 5},
    {126, 116, 124, 6, {SC_MIN, SC_DOR, SC_MIN, SC_MPEN}, DM_DUBTECH, 100, KIT_DUB, 0, HC_FLAT, FL_DUB, 0,
     {BA_DUB, BA_PEDAL, BA_OFFBEAT}, 31, KM_SUSTAIN, 70, {PR_ONE, PR_I_IV, PR_I_VI}, 4, CS_DUB, VM_RICH,
     {AP_PULSE, AP_CYCLE3}, LD_SPARSE, AMT(60, 60, 75, 20, 15), {KIT_DUB, SR_SUB, SR_DUBCHORD, SR_PLUCK, SR_SINEKEY}, SR_TEXTURE,
     4, 4, 85, 0, FM_ARC, 0},
    {137, 138, 150, 0, {SC_PHRY, SC_MIN, SC_HARM, SC_PHRY}, DM_HARD, 100, KIT_INDUS, 0, HC_MACHINE, FL_DROP, 0,
     {BA_ROLL16, BA_PSY, BA_OCTBNC}, 33, KM_SUSTAIN, 40, {PR_ONE, PR_I_VII, PR_ONE}, 4, CS_STAB, VM_POWER,
     {AP_PULSE, AP_OCTAVES}, LD_OSTINATO, AMT(100, 85, 30, 30, 25), {KIT_INDUS, SR_REESE, SR_STAB, SR_PLUCK, SR_HOOVER}, SR_NOISE,
     1, 2, 25, 0, FM_CLUB, 0},
    {149, 128, 134, 2, {SC_PHRY, SC_MIN, SC_DOR, SC_HARM}, DM_HYPNO, 100, KIT_CLICK, 0, HC_FLAT, FL_NONE, 0,
     {BA_ROLL16, BA_PSY, BA_OFFBEAT}, 33, KM_SUSTAIN, 40, {PR_ONE, PR_ONE, PR_I_II}, 4, CS_DUB, VM_PLANE,
     {AP_CYCLE5, AP_CYCLE3}, LD_OSTINATO, AMT(90, 80, 30, 50, 30), {KIT_CLICK, SR_FMBASS, SR_STAB, SR_PLUCK, SR_PLUCK}, SR_TEXTURE,
     0, 4, 50, 0, FM_ARC, 0},
    {158, 134, 140, 0, {SC_MIN, SC_MIN, SC_HARM, SC_DOR}, DM_TECHHOUSE, 100, KIT_909, 0, HC_FLAT, FL_ROLL, 0,
     {BA_PSY, BA_PUMP8, BA_OFFBEAT}, 36, KM_ANSWER, 45, {PR_TRANCE, PR_AEOL, PR_MINOR4}, 2, CS_TRANCE, VM_RICH,
     {AP_TRANCE, AP_UP}, LD_MOTIF, AMT(85, 85, 70, 70, 50), {KIT_909, SR_REESE, SR_STRINGS, SR_PLUCK, SR_LEAD}, SR_NOISE,
     2, 4, 55, 3, FM_CLUB, 0},
    /* ---- electro, EBM, italo, synth pop, the wave */
    {165, 112, 128, 2, {SC_MIN, SC_PHRY, SC_MIN, SC_MPEN}, DM_ELECTRO, 100, KIT_808, 0, HC_MACHINE, FL_KICK16, 0,
     {BA_SYNTHW, BA_ITALO16, BA_ANGULAR}, 36, KM_DOUBLE, 40, {PR_I_VII, PR_ONE, PR_MINOR4}, 2, CS_STAB, VM_SUS,
     {AP_SEQ, AP_OCTAVES}, LD_MECH, AMT(90, 85, 40, 50, 45), {KIT_808, SR_FMBASS, SR_STAB, SR_CHIP, SR_LEAD}, SR_NOISE,
     1, 2, 35, 1, FM_PARTS, 0},
    {173, 118, 132, 0, {SC_PHRY, SC_MIN, SC_PHRY, SC_MIN}, DM_EBM, 100, KIT_INDUS, 0, HC_MACHINE, FL_NONE, 0,
     {BA_NITZER1, BA_NITZER2, BA_NITZER3}, 33, KM_DOUBLE, 45, {PR_ONE, PR_I_VII, PR_I_II}, 4, CS_STAB, VM_POWER,
     {AP_SEQ, AP_PULSE}, LD_SPARSE, AMT(95, 100, 30, 25, 30), {KIT_INDUS, SR_EBMBASS, SR_STAB, SR_PLUCK, SR_VOXLEAD}, SR_NOISE,
     1, 1, 25, 0, FM_PARTS, 0},
    {177, 114, 124, 0, {SC_MIN, SC_MIN, SC_MAJ, SC_DOR}, DM_ITALO, 100, KIT_808, 0, HC_MACHINE, FL_TOM, 0,
     {BA_ITALO, BA_ITALO16, BA_SYNTHW}, 36, KM_DOUBLE, 40, {PR_AEOL, PR_50S, PR_POP}, 1, CS_STAB, VM_PLAIN,
     {AP_OCTAVES, AP_UP}, LD_HOOK, AMT(90, 90, 60, 60, 60), {KIT_808, SR_FMBASS, SR_STAB, SR_PLUCK, SR_LEAD}, SR_PAD,
     0, 1, 40, 2, FM_PARTS, 0},
    {183, 112, 128, 0, {SC_MIN, SC_MAJ, SC_DOR, SC_MIN}, DM_SYNTHPOP, 100, KIT_808, 0, HC_MACHINE, FL_TOM, 0,
     {BA_ITALO, BA_HOOK, BA_ROCK8}, 36, KM_DOUBLE, 50, {PR_AEOL, PR_POP, PR_AXIS}, 1, CS_HOLD, VM_PLAIN,
     {AP_SEQ, AP_UPDOWN}, LD_HOOK, AMT(85, 85, 65, 55, 60), {KIT_808, SR_FMBASS, SR_PAD, SR_PLUCK, SR_LEAD}, SR_STRINGS,
     0, 1, 45, 2, FM_PARTS, 5},
    {193, 124, 136, 0, {SC_MIN, SC_PHRY, SC_DOR, SC_MIN}, DM_DARKWAVE, 100, KIT_808, 0, HC_MACHINE, FL_NONE, 0,
     {BA_DARK8, BA_PUNK16, BA_OCTBNC}, 31, KM_DOUBLE, 40, {PR_ONE, PR_I_VI, PR_I_VII}, 4, CS_HOLD, VM_PLAIN,
     {AP_PULSE, AP_SEQ}, LD_SPARSE, AMT(90, 95, 60, 25, 40), {KIT_808, SR_ROCKBASS, SR_PAD, SR_PLUCK, SR_LEAD}, SR_TEXTURE,
     0, 1, 50, 0, FM_PARTS, 0},
    {202, 118, 148, 0, {SC_MIN, SC_DOR, SC_MIN, SC_MAJ}, DM_POSTPUNK, 100, KIT_SOFT, 1, HC_FLAT, FL_TOM, 1,
     {BA_HOOK2, BA_BLUEMON, BA_CEREMONY}, 40, KM_DOUBLE, 70, {PR_AEOL, PR_I_VI, PR_POP}, 2, CS_PULSE, VM_PLAIN,
     {AP_OCTAVES, AP_UPDOWN}, LD_HOOK, AMT(95, 100, 55, 45, 50), {KIT_SOFT, SR_HOOK, SR_STRINGS, SR_PLUCK, SR_LEAD}, SR_CHOIR,
     1, 2, 45, 0, FM_PARTS, 35},   /* (0.6.97: after Joy Division and New Order: Hook's bass, Morris's drums, Sumner's
                                    * pulsed chords, a sequenced octave arp, strings and choir behind) */
    {212, 140, 165, 0, {SC_MIN, SC_PHRY, SC_MIN, SC_DOR}, DM_TRIBAL, 100, KIT_SOFT, 0, HC_FLAT, FL_TOM, 1,
     {BA_ANGULAR, BA_ROCK8, BA_HOOK}, 36, KM_SUSTAIN, 60, {PR_ONE, PR_I_VII, PR_I_VI}, 4, CS_POWER, VM_POWER,
     {AP_PULSE, AP_UP}, LD_OSTINATO, AMT(95, 95, 40, 10, 45), {KIT_SOFT, SR_ROCKBASS, SR_GTR, SR_PLUCK, SR_VOXLEAD}, SR_NOISE,
     0, 1, 55, 0, FM_PARTS, 40},
    {224, 104, 132, 0, {SC_MIN, SC_DOR, SC_MIN, SC_PHRY}, DM_RBOX, 100, KIT_SOFT, 0, HC_MACHINE, FL_NONE, 0,
     {BA_SUICIDE, BA_SEQ16, BA_DARK8}, 33, KM_DOUBLE, 40, {PR_ONE, PR_ONE, PR_I_IV}, 4, CS_DRONE, VM_POWER,
     {AP_PULSE, AP_SEQ}, LD_SPARSE, AMT(85, 95, 55, 20, 45), {KIT_SOFT, SR_ROCKBASS, SR_ORGAN, SR_CHIP, SR_VOXLEAD}, SR_NOISE,
     1, 2, 50, 0, FM_LOOP, 0},
    {238, 100, 124, 0, {SC_MIN, SC_MAJ, SC_DOR, SC_MIN}, DM_KLING, 100, KIT_CLICK, 0, HC_MACHINE, FL_NONE, 0,
     {BA_SEQ16, BA_SYNTHW, BA_MOTORIK}, 36, KM_DOUBLE, 45, {PR_ONE, PR_I_IV, PR_CYCLE}, 4, CS_HOLD, VM_PLAIN,
     {AP_SEQ, AP_OCTAVES}, LD_MECH, AMT(85, 90, 50, 60, 60), {KIT_CLICK, SR_FMBASS, SR_PAD, SR_PLUCK, SR_LEAD}, SR_VOXLEAD,
     0, 0, 15, 1, FM_PARTS, 0},
    /* ---- kraut, indie, shoegaze, post rock */
    {250, 118, 140, 0, {SC_MAJ, SC_MIX, SC_DOR, SC_MIN}, DM_MOTORIK, 100, KIT_SOFT, 0, HC_FLAT, FL_NONE, 0,
     {BA_MOTORIK, BA_ROCK8, BA_PUMP8}, 33, KM_DOUBLE, 60, {PR_ONE, PR_I_IV, PR_I_V}, 4, CS_PULSE, VM_PLAIN,
     {AP_UPDOWN, AP_GLASS}, LD_TINTI, AMT(90, 95, 45, 50, 35), {KIT_SOFT, SR_ROCKBASS, SR_GTR, SR_PLUCK, SR_LEAD}, SR_DRONE,
     0, 1, 45, 0, FM_ARC, 30},
    {258, 110, 140, 0, {SC_MAJ, SC_MIN, SC_MIX, SC_MAJ}, DM_INDIE, 100, KIT_BREAKS, 1, HC_FLAT, FL_TOM, 1,
     {BA_INDIE, BA_ROOT5, BA_MCCART}, 36, KM_DOUBLE, 70, {PR_POP, PR_AXIS, PR_50S}, 1, CS_POWER, VM_PLAIN,
     {AP_UPDOWN, AP_ALBERTI}, LD_HOOK, AMT(85, 90, 70, 20, 55), {KIT_BREAKS, SR_ROCKBASS, SR_GTR, SR_PLUCK, SR_KEYS}, SR_STRINGS,
     0, 1, 45, 0, FM_PARTS, 50},
    {264, 100, 130, 0, {SC_MAJ, SC_LYD, SC_MIX, SC_MIN}, DM_SHOEGAZE, 100, KIT_SOFT, 0, HC_FLAT, FL_ROLL, 1,
     {BA_ROCK8, BA_PUMP8, BA_ROOT5}, 36, KM_DOUBLE, 90, {PR_POP, PR_I_IV, PR_I_II}, 2, CS_SWELL, VM_RICH,
     {AP_UPDOWN, AP_GLASS}, LD_SPARSE, AMT(75, 85, 100, 30, 40), {KIT_SOFT, SR_ROCKBASS, SR_WALL, SR_PLUCK, SR_VOXLEAD}, SR_DRONE,
     2, 0, 90, 0, FM_ARC, 40},
    {273, 84, 118, 0, {SC_MIN, SC_MAJ, SC_DOR, SC_MIN}, DM_INDIE, 85, KIT_BREAKS, 2, HC_FLAT, FL_TOM, 1,
     {BA_RADIO, BA_PUMP8, BA_FIFTHS}, 36, KM_SUSTAIN, 100, {PR_RADIO, PR_PYRAMID, PR_I_II}, 2, CS_SWELL, VM_PAD,
     {AP_GLASS, AP_UPDOWN}, LD_MOTIF, AMT(60, 75, 80, 75, 45), {KIT_BREAKS, SR_ROCKBASS, SR_EP, SR_GTR, SR_VOXLEAD}, SR_STRINGS,
     4, 0, 70, 0, FM_ARC, 45},   /* (0.6.95: after Radiohead: add9 / sus chords, a clean arpeggio, long roots) */
    /* ---- funk, disco, hip hop, UK */
    {283, 96, 112, 14, {SC_DOR, SC_MIX, SC_MPEN, SC_BLUE}, DM_FUNK, 100, KIT_BREAKS, 4, HC_FUNK, FL_LINEAR, 1,
     {BA_JAMERSON, BA_SLAP, BA_AROUND}, 33, KM_INTERLOCK, 40, {PR_DORIAN, PR_ONE, PR_I_IV}, 2, CS_COMP, VM_RICH,
     {AP_BROKEN, AP_WALK}, LD_HOOK, AMT(90, 100, 55, 20, 45), {KIT_BREAKS, SR_ROCKBASS, SR_EP, SR_PLUCK, SR_LEAD}, SR_ORGAN,
     0, 1, 30, 0, FM_PARTS, 60},
    {288, 114, 122, 8, {SC_MIN, SC_DOR, SC_MAJ, SC_MIN}, DM_DISCO, 100, KIT_BREAKS, 1, HC_HOUSE, FL_ROLL, 0,
     {BA_ITALO, BA_GOODTIME, BA_BOUNCE}, 36, KM_DOUBLE, 40, {PR_DORIAN, PR_I_IV, PR_JAZZ}, 2, CS_COMP, VM_RICH,
     {AP_UP, AP_BROKEN}, LD_HOOK, AMT(90, 100, 65, 35, 45), {KIT_BREAKS, SR_ROCKBASS, SR_STRINGS, SR_PLUCK, SR_LEAD}, SR_STRINGS,
     0, 1, 40, 0, FM_PARTS, 30},
    {294, 86, 96, 16, {SC_MIN, SC_DOR, SC_MPEN, SC_MIN}, DM_BOOMBAP, 100, KIT_SOFT, 1, HC_FUNK, FL_NONE, 2,
     {BA_BOOMBAP, BA_JUNGLE, BA_DUB}, 33, KM_DOUBLE, 65, {PR_I_IV, PR_MINOR4, PR_I_VI}, 2, CS_SPARSE, VM_RICH,
     {AP_BROKEN, AP_WALK}, LD_SPARSE, AMT(90, 85, 60, 20, 35), {KIT_SOFT, SR_SUB, SR_EP, SR_KEYS, SR_BELL}, SR_TEXTURE,
     0, 1, 40, 0, FM_LOOP, 50},
    {303, 136, 146, 0, {SC_MIN, SC_PHRY, SC_HARM, SC_MIN}, DM_TRAP, 100, KIT_808, 0, HC_FLAT, FL_HAT, 0,
     {BA_TRAP, BA_WOBBLE, BA_DUB}, 29, KM_808, 110, {PR_I_VI, PR_ONE, PR_MINOR4}, 2, CS_SPARSE, VM_RICH,
     {AP_BROKEN, AP_UPDOWN}, LD_SPARSE, AMT(90, 100, 45, 40, 35), {KIT_808, SR_SUB, SR_PAD, SR_BELL, SR_BELL}, SR_CHOIR,
     2, 1, 55, 0, FM_PARTS, 0},
    {308, 128, 134, 24, {SC_MIN, SC_DOR, SC_MIN, SC_MAJ}, DM_UKG, 100, KIT_909, 2, HC_GARAGE, FL_KICK16, 1,
     {BA_UKG, BA_SPEEDG, BA_DEEPWALK}, 33, KM_INTERLOCK, 45, {PR_I_IV, PR_JAZZ, PR_MINOR4}, 1, CS_BROKEN, VM_RICH,
     {AP_BROKEN, AP_SEQ}, LD_HOOK, AMT(90, 90, 60, 35, 45), {KIT_909, SR_REESE, SR_EP, SR_PLUCK, SR_VOXLEAD}, SR_TEXTURE,
     0, 1, 40, 0, FM_CLUB, 10},
    {318, 138, 142, 0, {SC_MIN, SC_PHRY, SC_HARM, SC_MIN}, DM_DUBSTEP, 100, KIT_808, 1, HC_FLAT, FL_BREAK, 0,
     {BA_WOBBLE, BA_DUB, BA_TRAP}, 29, KM_SUSTAIN, 110, {PR_ONE, PR_I_VI, PR_MINOR4}, 2, CS_SPARSE, VM_SUS,
     {AP_PULSE, AP_BROKEN}, LD_SPARSE, AMT(85, 100, 40, 20, 30), {KIT_808, SR_REESE, SR_PAD, SR_PLUCK, SR_BELL}, SR_NOISE,
     2, 1, 55, 1, FM_CLUB, 0},
    {326, 126, 140, 6, {SC_MIN, SC_DOR, SC_PHRY, SC_MIN}, DM_BREAKS, 100, KIT_BREAKS, 3, HC_FUNK, FL_LINEAR, 1,
     {BA_ACID, BA_JUNGLE, BA_AROUND}, 33, KM_INTERLOCK, 50, {PR_ONE, PR_I_IV, PR_I_VI}, 2, CS_STAB, VM_RICH,
     {AP_UPDOWN, AP_BROKEN}, LD_OSTINATO, AMT(95, 90, 45, 30, 40), {KIT_BREAKS, SR_ACID, SR_STAB, SR_PLUCK, SR_LEAD}, SR_NOISE,
     1, 1, 40, 0, FM_PARTS, 20},
    {333, 170, 176, 0, {SC_MIN, SC_DOR, SC_MIN, SC_MPEN}, DM_DNB, 100, KIT_BREAKS, 2, HC_FLAT, FL_LINEAR, 0,
     {BA_DNB, BA_JUNGLE, BA_WOBBLE}, 29, KM_DOUBLE, 90, {PR_ONE, PR_I_VI, PR_MINOR4}, 2, CS_SPARSE, VM_RICH,
     {AP_BROKEN, AP_CYCLE3}, LD_SPARSE, AMT(95, 95, 50, 20, 30), {KIT_BREAKS, SR_REESE, SR_PAD, SR_PLUCK, SR_LEAD}, SR_NOISE,
     2, 4, 50, 1, FM_CLUB, 0},
    /* ---- dub, reggae */
    {345, 70, 80, 20, {SC_MIN, SC_MAJ, SC_DOR, SC_MIN}, DM_ONEDROP, 100, KIT_DUB, 1, HC_FLAT, FL_DUB, 1,
     {BA_ONEDROP, BA_DUB, BA_ONEDROP2}, 33, KM_SUSTAIN, 50, {PR_I_IV, PR_I_VI, PR_ONE}, 2, CS_SKANK, VM_PLAIN,
     {AP_PULSE, AP_BROKEN}, LD_SPARSE, AMT(80, 100, 60, 10, 25), {KIT_DUB, SR_SUB, SR_DUBCHORD, SR_ORGAN, SR_ORGAN}, SR_TEXTURE,
     1, 4, 80, 0, FM_ARC, 40},
    {349, 76, 88, 16, {SC_MIN, SC_MIN, SC_DOR, SC_MAJ}, DM_STEPPERS, 100, KIT_DUB, 1, HC_FLAT, FL_DUB, 1,
     {BA_STEPPERS, BA_ROCKERS, BA_ONEDROP2}, 33, KM_DOUBLE, 45, {PR_I_VII, PR_I_IV, PR_ONE}, 2, CS_SKANK, VM_PLAIN,
     {AP_PULSE, AP_UP}, LD_SPARSE, AMT(90, 100, 65, 15, 30), {KIT_DUB, SR_SUB, SR_ORGAN, SR_ORGAN, SR_ORGAN}, SR_TEXTURE,
     1, 4, 70, 0, FM_PARTS, 40},
    /* ---- jazz, latin */
    {358, 110, 150, 40, {SC_MAJ, SC_DOR, SC_MIN, SC_MIX}, DM_JAZZ, 90, KIT_BREAKS, 2, HC_FLAT, FL_NONE, 1,
     {BA_WALK, BA_WALK2, BA_TWOFEEL}, 33, KM_SUSTAIN, 95, {PR_JAZZ, PR_PLAGAL, PR_I_III}, 1, CS_COMP, VM_RICH,
     {AP_WALK, AP_UPDOWN}, LD_MOTIF, AMT(60, 95, 75, 20, 55), {KIT_BREAKS, SR_ROCKBASS, SR_EP, SR_EP, SR_VOXLEAD}, SR_ORGAN,
     0, 1, 40, 0, FM_LOOP, 70},
    {363, 120, 136, 6, {SC_MAJ, SC_LYD, SC_DOR, SC_MIN}, DM_BOSSA, 100, KIT_SOFT, 0, HC_FLAT, FL_NONE, 0,
     {BA_BOSSA, BA_TUMBAO, BA_TWOFEEL}, 33, KM_DOUBLE, 80, {PR_JAZZ, PR_I_II, PR_PLAGAL}, 2, CS_COMP, VM_RICH,
     {AP_ALBERTI, AP_UPDOWN}, LD_MOTIF, AMT(75, 90, 70, 30, 50), {KIT_SOFT, SR_ROCKBASS, SR_GTR, SR_EP, SR_SINEKEY}, SR_STRINGS,
     0, 1, 40, 0, FM_LOOP, 50},
    {369, 112, 126, 10, {SC_DOR, SC_MIX, SC_MPEN, SC_MIN}, DM_AFRO, 100, KIT_BREAKS, 3, HC_FUNK, FL_LINEAR, 1,
     {BA_AROUND, BA_SKA, BA_ANGULAR}, 33, KM_INTERLOCK, 45, {PR_DORIAN, PR_ONE, PR_I_IV}, 2, CS_COMP, VM_RICH,
     {AP_BROKEN, AP_CYCLE3}, LD_HOOK, AMT(100, 100, 55, 40, 45), {KIT_BREAKS, SR_ROCKBASS, SR_ORGAN, SR_GTR, SR_LEAD}, SR_ORGAN,
     0, 1, 30, 0, FM_ARC, 50},
    /* ---- the night, the room */
    {378, 60, 90, 0, {SC_LYD, SC_MAJ, SC_MIN, SC_DOR}, DM_SPARSE, 25, KIT_SOFT, 0, HC_FLAT, FL_NONE, 0,
     {BA_PEDAL, BA_FIFTHS, BA_NEOARP}, 31, KM_SUSTAIN, 120, {PR_I_II, PR_I_IV, PR_SUS}, 4, CS_SWELL, VM_RICH,
     {AP_GLASS, AP_UPDOWN}, LD_TINTI, AMT(20, 50, 100, 40, 30), {KIT_SOFT, SR_SUB, SR_PAD, SR_BELL, SR_SINEKEY}, SR_DRONE,
     4, 0, 95, 0, FM_ARC, 20},
    {386, 70, 112, 0, {SC_MIN, SC_DOR, SC_MAJ, SC_MEL}, DM_NONE, 0, KIT_SOFT, 0, HC_FLAT, FL_NONE, 0,
     {BA_NEOARP, BA_PEDAL, BA_FIFTHS}, 36, KM_SUSTAIN, 100, {PR_NEOCL, PR_CYCLE, PR_AEOL}, 1, CS_HOLD, VM_RICH,
     {AP_GLASS, AP_ALBERTI}, LD_TINTI, AMT(0, 60, 70, 90, 55), {KIT_SOFT, SR_SINEKEY, SR_STRINGS, SR_EP, SR_BELL}, SR_CHOIR,
     0, 1, 70, 0, FM_ARC, 30},
    {398, 60, 92, 0, {SC_LYD, SC_MAJ, SC_LYD, SC_MPEN}, DM_SPARSE, 25, KIT_SOFT, 0, HC_FLAT, FL_NONE, 0,
     {BA_FIFTHS, BA_PEDAL, BA_NEOARP}, 36, KM_SUSTAIN, 110, {PR_I_II, PR_I_III, PR_SUS}, 2, CS_SWELL, VM_PLANE,
     {AP_UPDOWN, AP_GLASS}, LD_TINTI, AMT(15, 50, 85, 75, 40), {KIT_SOFT, SR_SINEKEY, SR_PAD, SR_EP, SR_BELL}, SR_CHOIR,
     4, 0, 90, 0, FM_ARC, 30},
    {409, 64, 92, 0, {SC_MIN, SC_DOR, SC_MEL, SC_MPEN}, DM_SPARSE, 40, KIT_DUB, 0, HC_FLAT, FL_NONE, 0,
     {BA_PEDAL, BA_FIFTHS, BA_DUB}, 29, KM_SUSTAIN, 120, {PR_MINOR4, PR_I_VI, PR_ANDAL}, 2, CS_SWELL, VM_RICH,
     {AP_ALBERTI, AP_GLASS}, LD_SPARSE, AMT(30, 60, 100, 30, 35), {KIT_DUB, SR_SUB, SR_STRINGS, SR_BELL, SR_CHOIR}, SR_DRONE,
     4, 0, 90, 0, FM_ARC, 20},
    {420, 86, 140, 10, {SC_PHRY, SC_HARM, SC_MIN, SC_DOR}, DM_IDM, 100, KIT_CLICK, 2, HC_FLAT, FL_KICK16, 0,
     {BA_JUNGLE, BA_ANGULAR, BA_DUST}, 33, KM_INTERLOCK, 50, {PR_MINOR4, PR_I_VI, PR_I_II}, 2, CS_SPARSE, VM_QUART,
     {AP_WALK, AP_CYCLE5}, LD_MOTIF, AMT(85, 70, 50, 60, 45), {KIT_CLICK, SR_FMBASS, SR_EP, SR_BELL, SR_CHIP}, SR_TEXTURE,
     4, 5, 60, 1, FM_PARTS, 10},
    {424, 80, 100, 14, {SC_DOR, SC_MIN, SC_MEL, SC_DOR}, DM_BREAKS, 90, KIT_SOFT, 3, HC_FUNK, FL_LINEAR, 2,
     {BA_AROUND, BA_DUST, BA_JUNGLE}, 33, KM_INTERLOCK, 55, {PR_I_IV, PR_JAZZ, PR_MINOR4}, 2, CS_COMP, VM_QUART,
     {AP_WALK, AP_BROKEN}, LD_MOTIF, AMT(80, 85, 60, 30, 45), {KIT_SOFT, SR_FMBASS, SR_EP, SR_KEYS, SR_VOXLEAD}, SR_TEXTURE,
     4, 4, 65, 0, FM_PARTS, 50},
};
/* (DIETA XIP 2026-12-24) THE GENRE ROWS LIVE PACKED. 49 rows of 48 B, no pointer in the struct (the name is a
 * 16-bit offset into GENRE_N), so LZ4 takes it: 2 352 B of XIP for the blob plus 2 352 B of .lowbuf, which has
 * 3 624 free over its 1 024 floor. lz4_tables_init() expands it at boot, before gen.c can read a row, so
 * &GENRE[gs.gi] and genre_name() are unchanged.
 *
 * RECIPE and RECIPE_W are packed for the same reason and stay bound to the role they had: RECIPE_SRC and
 * RECIPE_W_SRC are referenced by the packer's object only (see above). */
#if !defined(QG_PRESET_SOURCE) && defined(LZ4_GN_LEN) && LZ4_GN_LEN
extern uint8_t GENRE_B[];
static const ggenre_t *const GENRE = (const ggenre_t *)(const void *)GENRE_B;
#else
static const ggenre_t *const GENRE = GENRE_SRC;
#endif
#define NGENRE (sizeof GENRE_SRC / sizeof GENRE_SRC[0])
