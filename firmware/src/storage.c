/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Persistent storage on the SPI NOR.
 *
 * Every object has an A/B sector pair. A save goes to the copy that is not
 * the current one: erase the sector, program the payload pages (from offset
 * 256), then the 32-byte header at offset 0 LAST. The header is the commit
 * record (magic, seq, length, payload CRC, header CRC); on load the valid
 * copy with the newest seq wins (including wrap), so a write torn at any point leaves the
 * previous copy in charge.
 *
 * Flash access goes through three hooks (also used by the host test):
 *   st_read(off, dst, n)   st_erase(off)   st_prog(off, src, n)
 */
#define ST_MAGIC 0x554C4546u                   /* "FELU" */
#define ST_SECTOR 4096u
#define ST_PAYLOAD_OFF 256u
#define ST_PAYLOAD_MAX (ST_SECTOR - ST_PAYLOAD_OFF)

/* flash map (FL_DATA 0x97000..0xDFFFF, FL_GLOB 0xFC000.., FL_AUTO 0xE5000..0xE6FFF, FL_VBANK 0xE7000): settings 0xFC000, projects
 * 0x97000..0x9EFFF, 0xA0000..0xDBFFF free (Felucca's user sample slots: JIANT's songs, docs/TONIC-SONG-PLAN.md 4d),
 * user preset banks 0xDC000..0xDFFFF (upreset.c),
 * the user presets' FM6 patches (up_fm6.c, since 1.0.3): copy A 0x9F000, copy B 0xFE000; the autosave (project.c,
 * 1.2): A 0xE5000, B 0xE6000, above the OTA staging (0xE0000..0xE4FFF), in the margin the stock firmware's own update
 * stages into (only ever while the stock firmware runs: a later Felucca finds no valid copy and starts as without one).
 * Those two sectors held the FM6 patch bank of 1.0..1.0.2 (OBJ_FM6BANK, retired): both objects use the same pair,
 * told apart by the commit record's type. The bank is only read, once, to move its patches into the user presets
 * (up_fm6.c upf_boot); the first write of the new object goes to the sector that does not hold the bank's newest
 * copy (st_save_to), so a power cut never loses both.
 * The FM6 voice bank (JIANT 0.6.11, from Felucca 1.4.1, fm6_vbank.c): 0xE7000, the sector above the autosave, with a
 * commit record of the same kind (type OBJ_FM6VB, not an st_load object); a new bank is first staged in the
 * autosave's older copy (fm6_vbank.c). */
enum { OBJ_SETTINGS, OBJ_PROJECT0, OBJ_UPRESET0 = OBJ_PROJECT0 + 4, OBJ_FM6BANK = OBJ_UPRESET0 + 2, OBJ_UPFM6,
       OBJ_AUTOSAVE, OBJ_SONGIDX, OBJ_SONG1, OBJ_REEL = OBJ_SONG1 + 7 * 4, OBJ_CRASH, OBJ_COUNT };
/* (2026-12-24) OBJ_CRASH: THE CRASH RECORD, SO A POWER CUT DOES NOT TAKE IT. It is the last object because its
 * sectors are not in the store: the pair lives in the update window QG already owns (0xE3000 / 0xE4000, inside
 * FL_OTA_LO..FL_OTA_HI in fm1_flash.h), which is the only place left. Every sector below 0xE0000 belongs to a
 * project, a song, the index, the reel or a user preset; the autosave, the voice bank, the settings and the FM6
 * bank have their own pairs above; and 0xE8000 onwards is the stock firmware's, which QG never writes. The staging
 * of an update overwrites this pair, which is correct: an update replaces the firmware and its record with it. */
/* JIANT's songs (song_chain.c): song 1's four sections are the four project slots (OBJ_PROJECT0..3, 0x97000..), songs
 * 2..8 four objects each (OBJ_SONG1 + (song - 1) * 4 + section) at 0xA0000..0xD7FFF, the song index (the songs' rows,
 * the current song) at 0xD8000 / 0xD9000; (1.0-GW TAKES v2) the GEN screen's TAKES reel and its SET at 0xDA000 /
 * 0xDB000 (gen_reel_flash.c), the last two free sectors there */
#define OBJ_FM6VB 64u                          /* the voice bank's commit records (fm6_vbank.c; >= OBJ_COUNT, 39 with
                                                * the songs: st_load never takes one, no object takes its sector.
                                                * Felucca's 32 is a song object here) */
_Static_assert(OBJ_FM6VB >= OBJ_COUNT, "the voice bank's record type is no object's");

typedef struct {
    uint32_t magic;
    uint16_t type, slot;
    uint32_t seq, len, crc, rsv[2];
    uint32_t hcrc;
} st_hdr_t;
_Static_assert(sizeof(st_hdr_t) == 32u, "storage commit record layout");

static int st_read(uint32_t off, void *dst, uint32_t n);
static int st_erase(uint32_t off);
static int st_prog(uint32_t off, const void *src, uint32_t n);

static uint32_t st_crc32_add(uint32_t c, const void *p, uint32_t n)   /* zlib CRC-32, 4 bits per step; running:
                                                                         * from 0xFFFFFFFF, the CRC is ~c */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return c;
}
static uint32_t st_crc32(const void *p, uint32_t n) { return ~st_crc32_add(0xFFFFFFFFu, p, n); }

static uint32_t st_sector(uint32_t obj, uint32_t copy)  /* flash offset of copy A (0) / B (1) */
{
    if (obj == OBJ_SETTINGS)
        return 0xFC000u + copy * ST_SECTOR;
    if (obj == OBJ_FM6BANK || obj == OBJ_UPFM6)          /* (the same pair: see the flash map) */
        return copy ? 0xFE000u : 0x9F000u;
    if (obj == OBJ_AUTOSAVE)
        return 0xE5000u + copy * ST_SECTOR;
    if (obj == OBJ_SONGIDX)
        return 0xD8000u + copy * ST_SECTOR;
    if (obj == OBJ_REEL)
        return 0xDA000u + copy * ST_SECTOR;
    if (obj == OBJ_CRASH)                                /* (2026-12-24) the crash record's pair, in QG's update window */
        return 0xE3000u + copy * ST_SECTOR;
    if (obj >= OBJ_SONG1)
        return 0xA0000u + (obj - OBJ_SONG1) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_UPRESET0)
        return 0xDC000u + (obj - OBJ_UPRESET0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    return 0x97000u + (obj - OBJ_PROJECT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
}

/* (FASE 3 2026-12-05) THE MAIN LOOP'S LOWBUF SCRATCH IS ONE BUFFER. proj_scratch (project.c: the decoded project,
 * 8 140 B measured on the AC791N link) and st_buf (below: the flash driver's payload staging, 3 840 B) are never
 * live at the same time, so they share the storage of the larger one and LOWBUF gives 3 840 B back. The proof, path
 * by path:
 *   - st_load(obj, dst, n) reads the sector into st_buf and copies it out to dst; the decode into proj_scratch
 *     (proj_import) runs after that copy, from the caller's own buffer (proj_wire_u);
 *   - st_save(obj, src, n) copies src (proj_wire_u, up_bank, song_idx, proj_slot, upf...) into st_buf and programs
 *     it; proj_scratch is never one of those sources -- project.c packs proj_scratch into proj_wire first;
 *   - editor_backup's PUT path imports into proj_scratch from ED_BK_RAW (proj_wire_u.raw), never from st_buf, and
 *     its GET path hands st_buf out for a flash song section while nothing touches proj_scratch;
 *   - gen_reel_flash stages the reel in st_buf; the reel takes no project.
 * `may_alias` is on the union: the bytes are addressed as project_t by project.c and as uint8_t here, and the
 * compiler must not assume the two never meet. QG_SCRATCH_BYTES is the measured sizeof(project_t): project.c holds
 * the _Static_assert that fails the link if the struct grows past it. */
/* (FASE 4 2026-12-24) 8 140 -> 9 644 B, measured (sizeof(project_t) with six tracks, host print): the decoded
 * project carries one track more -- proj_trk_t 1 368 B, its FM6 patch 128 B and its FUGUE heads 6 B. LOWBUF has
 * the room: the window was 26 840 of 32 768 B used and the growth is 1 504 B. The union is unchanged, so the flash
 * driver's staging still shares these bytes and costs nothing extra. */
#define QG_SCRATCH_BYTES 9644u
typedef union __attribute__((may_alias)) {
    uint64_t align;
    uint8_t b[QG_SCRATCH_BYTES];
} qg_scratch_t;
static qg_scratch_t qg_scratch __attribute__((aligned(4), section(".lowbuf")));

/* (1.4.5) the flash driver's staging buffer is main-loop only (the audio ISR never reads across a write): it lives
 * in LOWBUF, below the RAM code, so its 3 840 B are not part of the 96 KiB .data+.bss budget. (FASE 3) and it is
 * the shared scratch above, not a buffer of its own. */
#define st_buf (qg_scratch.b)
_Static_assert(ST_PAYLOAD_MAX <= QG_SCRATCH_BYTES, "the storage payload fits the main loop's shared scratch");

static int st_head(uint32_t obj, uint32_t copy, st_hdr_t *h)   /* commit record valid: 0 */
{
    if (obj >= OBJ_COUNT || copy > 1u)
        return -1;
    if (st_read(st_sector(obj, copy), h, sizeof *h))
        return -1;
    if (h->magic != ST_MAGIC || h->type != obj || h->slot != copy || h->len > ST_PAYLOAD_MAX ||
        h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return 0;
}

static int st_body(uint32_t obj, uint32_t copy, const st_hdr_t *h)   /* payload -> st_buf, CRC ok: 0 */
{
    if (st_read(st_sector(obj, copy) + ST_PAYLOAD_OFF, st_buf, h->len) || st_crc32(st_buf, h->len) != h->crc)
        return -1;
    return 0;
}

/* the current copy: the newest valid sequence (A on a tie), -1 when
 * neither is valid. Headers first, so only the winner's payload is read (it
 * is left in st_buf); *h gets its header. */
static int st_current(uint32_t obj, st_hdr_t *h)
{
    st_hdr_t a, b;
    int va = st_head(obj, 0, &a) == 0, vb = st_head(obj, 1, &b) == 0;
    if (vb && (!va || (b.seq != a.seq && b.seq - a.seq < 0x80000000u))) {
        if (st_body(obj, 1, &b) == 0) {
            *h = b;
            return 1;
        }
        vb = 0;
    }
    if (va && st_body(obj, 0, &a) == 0) {
        *h = a;
        return 0;
    }
    if (vb && st_body(obj, 1, &b) == 0) {
        *h = b;
        return 1;
    }
    return -1;
}

/* load the whole object into dst; returns its length, or -1 if it does not fit */
static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    uint32_t i;
    st_hdr_t h;
    /* (v3.5.46) THE BOOT'S SAVED OBJECTS ARE READ UNDER A WATCHDOG THAT IS NOT KICKED INSIDE THIS CALL. The splash loop
     * feeds once per frame, but `autosave_boot` and `reel_boot` each run their whole read inside one of those frames: a
     * part that is slow to answer holds the CPU here with the 8 s window counting, and nothing else kicks it. One feed at
     * the entry bounds the read to its own length instead of to the frame's. */
    fm1_wdt_feed();
    if (obj >= OBJ_COUNT || st_current(obj, &h) < 0 || h.len > max)
        return -1;
    /* (v3.5.46) THE COPY STAYS A LOOP, AND THAT IS A MEASURED DECISION. `memcpy` looked like the cheap way to delete
     * this body (the tree's own is 22 B in libc.c), but the target build fails on it: pi32v2 has no <string.h>, and the
     * tree's libc declares nothing, so the call only compiles where a header happens to exist. The loop is portable and
     * the bytes it costs are real; the cut is not taken on a guess. */
    for (i = 0; i < h.len; i++)
        ((uint8_t *)dst)[i] = st_buf[i];
    return (int)h.len;
}

/* save into copy `to` (0 A, 1 B; -1: the one that is not the current copy, as st_save) */
static int st_save_to(uint32_t obj, const void *src, uint32_t len, int to)
{
    uint32_t seq, base, off;
    int cur, rc;
    st_hdr_t h;
    if (obj >= OBJ_COUNT || len > ST_PAYLOAD_MAX || to > 1)
        return -1;
    cur = st_current(obj, &h);
    seq = cur < 0 ? 0u : h.seq;
    if (to < 0)
        to = cur == 0 ? 1 : 0;                        /* write the other copy */
    base = st_sector(obj, (uint32_t)to);
    for (off = 0; off < len; off++)
        st_buf[off] = ((const uint8_t *)src)[off];    /* the driver wants RAM sources */
    /* (v3.5.46) THE WRITE PATH IS THE OTHER ONE-CALL TRAP. The erase waits up to 500 ms for the part and each 256 B page
     * waits up to 10 ms: an 8 KB autosave is 32 pages plus three erases, and a worn part that answers at its limit runs
     * all of it inside a single splash frame. A feed before the erase and one per page bound it to one page plus one
     * erase instead of to the whole object. */
    fm1_wdt_feed();
    if ((rc = st_erase(base)) != 0)
        return rc;
    for (off = 0; off < len; off += 256u) {
        uint32_t n = len - off > 256u ? 256u : len - off;
        fm1_wdt_feed();
        if ((rc = st_prog(base + ST_PAYLOAD_OFF + off, st_buf + off, n)) != 0)
            return rc;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)obj;
    h.slot = (uint16_t)to;
    h.seq = seq + 1u;
    h.len = len;
    h.crc = st_crc32(st_buf, len);
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if ((rc = st_prog(base, &h, sizeof h)) != 0)       /* the commit record, last */
        return rc;
    {   /* read back: a write-protected or failing part must not report SAVED */
        st_hdr_t chk;
        uint32_t c = (uint32_t)to;
        if (st_head(obj, c, &chk) || memcmp(&chk, &h, sizeof h) || st_body(obj, c, &chk))
            return -7;
    }
    return 0;
}

static int st_save(uint32_t obj, const void *src, uint32_t len) { return st_save_to(obj, src, len, -1); }
