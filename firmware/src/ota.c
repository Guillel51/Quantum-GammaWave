/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* M-UPGRADE entry: "step 1 lite".
 *
 * The updater talks SysEx (F0 pack7(00 59 cmd len24 body chk) F7):
 *   cmd 0x11  handshake -> we answer our package identity (FELUCCA_ID)
 *   F0 22 24 35 7F F7  upgrade -> ota_session(): pull parts of the package
 *     with cmd 0x30 read requests, check them, stage the package's update
 *     loader at 0xE0000 (outside Felucca's store), ask 0xE0000000 ("success"),
 *     then write the UPDATA_PARM record (flash 0xE4F00 + RAM 0x01C7FD88) and
 *     reset. The SPL runs the loader, which installs the package.
 * Nothing is committed before the host's "success"; any failure erases the
 * staging area and Felucca carries on.
 *
 * Portable core: the firmware (felucca.c) and the Mac test (ota_test.c)
 * supply these hooks:
 *   ota_wire_send(p, n)        one complete F0..F7 message to the host
 *   ota_frame_get(&p, &n)      next received SysEx (7-bit bytes between F0/F7), 0 if none
 *   ota_frame_done()           release it
 *   ota_now_ms(), ota_idle()   time; called while waiting (watchdog, USB)
 *   ota_erase(off) ota_prog(off, p, n) ota_fread(off, p, n)   flash, 0 = ok
 *   ota_show(step, code)       progress / result for the screen
 *   ota_commit(parm)           write RAM record + reset (never returns on hardware)
 */
#define OTA_AREA 0x000E0000u                     /* staged loader, 5 x 4 KiB */
#define OTA_AREA_LEN 0x5000u
#define OTA_RES (OTA_AREA + OTA_AREA_LEN - 0x100u)  /* 0xE4F00 = 4K boundary - 256: SPL scan */
#define OTA_LDR_HCRC 0xEBAAu                     /* official update loader (usb_hid_ota.bin) */
#define OTA_LDR_DCRC 0x5881u
#define OTA_LDR_LEN 0x4DE1u
#define OTA_FRAME_MAX 640u                       /* 512-B response = 605 wire bytes */
/* (FASE 1/3 2026-12-25) 0x14 (the crash record over SysEx), THE WAY THE OWNER READS A CRASH OUT OF THE UNIT.
 * It shipped disabled in v3.5.70 because +302 B did not fit the drawer (`core + unattributed` 60 702 of 60 400,
 * measured in the AC791N ELF of 2f96d3d8). (FASE 2/3, v3.5.72) It ships ENABLED: the 302 B are declared as the
 * module's authorized growth in .github/workflows/target.yml with their measurement, and the app area keeps its
 * margin (XIP free 3 686 -> ~3 384 B at the build of this change, floor 2 304, recommended 3 072). A crash that
 * cannot be read out is a crash that cannot be fixed; the bytes buy the record, the CRC and the nonce.
 * docs/MASTER_CRASH_RECOVERY.md §20. */
#ifndef FELUCCA_OTA_CRASH
#define FELUCCA_OTA_CRASH 1
#endif
#ifndef FELUCCA_LOADER
#define FELUCCA_LOADER 0                         /* the update loader includes this file: it stays
                                                  * handshake-only, byte for byte as before */
#endif

static int ota_wire_send(const uint8_t *p, uint32_t n);
static int ota_frame_get(const uint8_t **p, uint32_t *n);
static void ota_frame_done(void);
static uint32_t ota_now_ms(void);
static void ota_idle(void);
static int ota_erase(uint32_t off);
static int ota_prog(uint32_t off, const void *p, uint32_t n);
static int ota_fread(uint32_t off, void *p, uint32_t n);
static void ota_show(uint32_t step, int32_t code);
static void ota_commit(const uint8_t *parm);
#if !FELUCCA_LOADER
static uint32_t ota_jedec(void);                 /* NOR id from the SPI driver (0 = no answer) */
static int ota_rawread(uint32_t off, void *p, uint32_t n);   /* raw NOR read, no XIP mapping */
static void ota_qry_ident(void);
static void ota_qry_read(void);
static void ota_qry_crash(uint32_t cmd);   /* (FASE 1/3) 0x14 the .noinit record, (FASE 4/10) 0x15 version + width */
#endif

static uint32_t ota_rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t ota_rd24(const uint8_t *p) { return ota_rd16(p) | (uint32_t)p[2] << 16; }
static uint32_t ota_rd32(const uint8_t *p) { return ota_rd24(p) | (uint32_t)p[3] << 24; }
static void ota_wr16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void ota_wr32(uint8_t *p, uint32_t v) { ota_wr16(p, v); ota_wr16(p + 2, v >> 16); }

static uint32_t ota_crc16(const uint8_t *p, uint32_t n, uint32_t c)   /* poly 0x1021, init 0 */
{
    uint32_t i;
    while (n--) {
        c ^= (uint32_t)*p++ << 8;
        for (i = 0; i < 8u; i++)
            c = c & 0x8000u ? (c << 1) ^ 0x1021u : c << 1;
        c &= 0xFFFFu;
    }
    return c;
}

static void ota_jl_enc(uint8_t *p, uint32_t n)   /* UFW header cipher, key 0xFFFF */
{
    uint32_t k = 0xFFFFu;
    while (n--) {
        *p++ ^= (uint8_t)k;
        k = ((k << 1) ^ (k & 0x8000u ? 0x1021u : 0u)) & 0xFFFFu;
    }
}

/* 8-to-7, LSB first */
static uint32_t ota_pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 8u;
        while (nb >= 7u) {
            out[o++] = (uint8_t)(acc & 0x7Fu);
            acc >>= 7;
            nb -= 7u;
        }
    }
    if (nb)
        out[o++] = (uint8_t)(acc & 0x7Fu);
    return o;
}

static uint32_t ota_unpack7(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t max)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)(*in++ & 0x7Fu) << nb;
        nb += 7u;
        if (nb >= 8u) {
            if (o < max)
                out[o] = (uint8_t)acc;
            o++;
            acc >>= 8;
            nb -= 8u;
        }
    }
    return o;
}

/* (QG-1 v1.8.7) one 1 MiB part: every offset a package names must fit in it, without
 * wrapping. off <= MAX && len <= MAX - off is the only form that cannot overflow. */
#define OTA_FLASH_MAX 0x00100000u
static int ota_in_flash(uint32_t off, uint32_t len)
{
    return len != 0u && off <= OTA_FLASH_MAX && len <= OTA_FLASH_MAX - off;
}

static uint8_t ota_msg[8 + 32], ota_wire[2 + 48];
static uint8_t ota_dec[OTA_FRAME_MAX];           /* decoded host message */

static int ota_send_msg(uint32_t cmd, const uint8_t *body, uint32_t n)   /* n <= 32 */
{
    uint32_t i, s = 0, w;
    ota_msg[0] = 0;
    ota_msg[1] = 0x59;
    ota_msg[2] = (uint8_t)cmd;
    ota_msg[3] = (uint8_t)n;
    ota_msg[4] = 0;
    ota_msg[5] = 0;
    for (i = 0; i < n; i++) {
        ota_msg[6 + i] = body[i];
        s += body[i];
    }
    ota_msg[6 + n] = (uint8_t)~s;
    ota_wire[0] = 0xF0;
    w = 1u + ota_pack7(ota_msg, 7u + n, ota_wire + 1);
    ota_wire[w++] = 0xF7;
    return ota_wire_send(ota_wire, w);
}

static void ota_reply_identity(void)
{
    static const char ID[] = FELUCCA_ID;         /* == the package marker string */
    uint8_t id[27];
    uint32_t i;
    for (i = 0; i < sizeof id; i++)
        id[i] = i < sizeof ID - 1u ? (uint8_t)ID[i] : 0;
    ota_send_msg(0x11, id, sizeof id);
}

/* decode the pending frame; returns its decoded length (0 = not ours) */
static uint32_t ota_take(void)
{
    const uint8_t *p;
    uint32_t n, d, s = 0, i;
    if (!ota_frame_get(&p, &n))
        return 0;
    d = ota_unpack7(p, n, ota_dec, sizeof ota_dec);
    ota_frame_done();
    if (d < 7u || d > sizeof ota_dec || ota_dec[0] != 0 || ota_dec[1] != 0x59 || ota_rd24(ota_dec + 3) + 7u != d)
        return 0;
    for (i = 6; i + 1u < d; i++)
        s += ota_dec[i];
    if ((uint8_t)~s != ota_dec[d - 1u])
        return 0;
    return d;
}

/* main loop, outside a session: handshake, identification, read-only flash */
static void ota_service(void)
{
    uint32_t d = ota_take();
    if (d < 7u)
        return;
    if (ota_dec[2] == 0x11 && d == 7u)
        ota_reply_identity();
#if !FELUCCA_LOADER
    else if (ota_dec[2] == 0x12 && d == 14u)
        ota_qry_ident();
    else if (ota_dec[2] == 0x13 && d == 20u)
        ota_qry_read();
#if FELUCCA_OTA_CRASH
    else if ((ota_dec[2] & 0xFEu) == 0x14u && d == 14u)   /* 0x14 and 0x15: one compare, not two */
        ota_qry_crash(ota_dec[2]);                   /* (FASE 1/3) the record, (FASE 4/10) version + width: read-only */
#endif
#endif /* !FELUCCA_LOADER */
}

/* one read request (3 tries x 5 s); data -> dst */
static uint32_t ota_deadline;                    /* 0 = none; else ota_now_ms() limit of the session */
/* (P0 2027-01-01) INDEPENDENT EXIT OF THE HOST-REPLY WAIT. The 5 s deadline uses ota_now_ms() (TIMER5); if that
 * clock stops, ota_idle() stops feeding the watchdog too, but the loop must still return instead of spinning on a
 * frozen clock. This count resets whenever the millisecond clock advances; a pass with neither clock movement nor
 * a valid reply is a stall, and 1 000 000 stalled passes end the try with -1 (~12 ms at 50 MHz, far below 8 s). */
#ifndef OTA_RX_STALL_SPINS
#define OTA_RX_STALL_SPINS 1000000u
#endif

static int ota_read(uint32_t addr, uint8_t *dst, uint32_t len)
{
    uint8_t q[8];
    uint32_t tries, t, d, i;
    if (ota_deadline && (int32_t)(ota_now_ms() - ota_deadline) > 0)
        return -1;                                  /* the whole session took too long: give up */
    q[0] = 0;
    ota_wr32(q + 1, addr);
    q[5] = (uint8_t)len;
    q[6] = (uint8_t)(len >> 8);
    q[7] = 0;
    for (tries = 0; tries < 3u; tries++) {
        uint32_t last = ota_now_ms(), stalled = 0u;
        if (ota_send_msg(0x30, q, 8))
            return -1;
        t = last;
        for (;;) {
            uint32_t now;
            ota_idle();
            d = ota_take();
            now = ota_now_ms();
            if (now - t >= 5000u)
                break;
            if (now != last) {
                last = now;
                stalled = 0u;
            } else if (++stalled >= OTA_RX_STALL_SPINS) {
                break;                              /* clock frozen and no reply: do not spin for ever */
            }
            if (!d)
                continue;
            if (d == 7u && ota_dec[2] == 0x11) {
                ota_reply_identity();
                continue;
            }
            if (d == len + 15u && ota_dec[2] == 0x30 && ota_rd24(ota_dec + 3) == len + 8u &&
                ota_dec[6] == 0u &&                    /* the flags byte we asked with: no stray frame */
                ota_rd32(ota_dec + 7) == addr && ota_rd24(ota_dec + 11) == len) {
                for (i = 0; i < len; i++)
                    dst[i] = ota_dec[14 + i];
                return 0;
            }
        }
    }
    return -1;
}

static int ota_memeq(const uint8_t *a, const uint8_t *b, uint32_t n)
{
    while (n--)
        if (*a++ != *b++)
            return 0;
    return 1;
}

/* JLFS head "LOADER.BIN" in front of the staged loader (vm_update_defrag), written last */
static int ota_stage_head(uint32_t len)
{
    static const char NAME[16] = "LOADER.BIN";
    uint8_t h[32];
    uint32_t i;
    for (i = 0; i < 32u; i++)
        h[i] = 0;
    ota_wr16(h + 2, 0xFFFFu);
    ota_wr32(h + 4, OTA_AREA);
    ota_wr32(h + 8, len + 32u);
    h[12] = 0x41u;
    h[13] = 0xFFu;
    ota_wr16(h + 14, 0xFFFFu);
    for (i = 0; i < 16u; i++)
        h[16 + i] = (uint8_t)NAME[i];
    ota_wr16(h, ota_crc16(h + 2, 30, 0));
    return ota_prog(OTA_AREA, h, 32);
}

/* (FASE 2/8 2026-11-27) HOW MUCH HEADER THERE IS: 0x40 of it and up to eleven 0x50 entries, which ends at
 * 944 B. The staging area was 1 KiB because the reads were two 512 B halves; the second one is now exactly
 * what is left, so 80 B of LOWBUF go back to the window that has 4 280 free instead of being held for a
 * header nobody can write. The bound is checked here, not assumed: a format with more entries fails the
 * static assert before it can run past the buffer. */
#define OTA_UFW_HDR 944u
#define OTA_UFW_ENT 11u
_Static_assert(0x40u + OTA_UFW_ENT * 0x50u == OTA_UFW_HDR, "the UFW header is its own size");
/* UFW header + entry list (hdr: OTA_UFW_HDR) from the host -> offset / length of
 * flash.bin (entry type 0) and ota.bin (type 100), 0 if absent; -1 read, -2 CRC */
static int ota_ufw(uint8_t *hdr, uint32_t *fl_off, uint32_t *fl_len, uint32_t *ota_off, uint32_t *ota_len)
{
    uint32_t i, nent;
    *fl_off = *fl_len = *ota_off = *ota_len = 0;
    if (ota_read(0, hdr, 512) || ota_read(512, hdr + 512, OTA_UFW_HDR - 512u))
        return -1;
    ota_jl_enc(hdr, 0x40);
    nent = ota_rd16(hdr + 8);
    if (ota_crc16(hdr + 2, 0x3E, 0) != ota_rd16(hdr) || nent == 0 || nent > OTA_UFW_ENT ||
        ota_crc16(hdr + 0x40, nent * 0x50u, 0) != ota_rd16(hdr + 2))
        return -2;
    for (i = 0; i < nent; i++) {
        uint8_t *e = hdr + 0x40 + i * 0x50u;
        ota_jl_enc(e, 0x50);
        if (ota_rd16(e) == 0) {                             /* flash.bin */
            *fl_off = ota_rd32(e + 8);
            *fl_len = ota_rd32(e + 12);
        }
        if (ota_rd16(e) == 100) {                           /* ota.bin */
            *ota_off = ota_rd32(e + 8);
            *ota_len = ota_rd32(e + 12);
        }
    }
    /* (QG-1 v1.8.7) both entries must live inside one part, without wrapping, and a flash.bin
     * must at least cover the app window. Checked here, before anything is erased or written. */
    if ((*fl_off && !ota_in_flash(*fl_off, *fl_len)) || (*ota_off && !ota_in_flash(*ota_off, *ota_len)))
        return -3;                                          /* outside the 1 MiB part */
    if (*fl_len && *fl_len < 0x93000u)
        return -3;                                          /* too short to hold the app area */
    return 0;
}

static int ota_stage(void)                       /* steps 1..6; 0 = host said success */
{
    /* (FASE 4/16 POOL/LOWBUF) the update's staging (hdr 944 B + b 512 B + mine 512 B = 1 968 B)
       lives in main_scratch (ui.c: 1 368 B, .pool, aligned(4)), the main loop's transient scratch,
       instead of its own .pool arrays. ota_session() runs blocking inside the main loop (main.c:
       ota_service -> ota_session -> ota_stage), draws no graph page and calls no other main_scratch
       user (GEN/SEQ tools, project drop, editor backup, scope snapshot); the audio ISR never reads it.
       hdr is parsed by ota_ufw before b/mine start, so the 944 B header shares the first 512 B with b;
       mine follows at +512 (1 024 B <= 1 368 B). Host tests that include ota.c without ui.c keep one
       private 1 024 B .pool staging here: QG_MAIN_SCRATCH_BYTES is defined by ui.c. */
#ifdef QG_MAIN_SCRATCH_BYTES
#define OTA_HDR main_scratch
#define OTA_B main_scratch
#define OTA_MINE (main_scratch + 512)
    _Static_assert(QG_MAIN_SCRATCH_BYTES >= OTA_UFW_HDR && QG_MAIN_SCRATCH_BYTES >= 1024u,
                   "the OTA staging fits main_scratch");
#else
    static uint8_t ota_stg[1024] __attribute__((section(".pool")));
#define OTA_HDR ota_stg
#define OTA_B ota_stg
#define OTA_MINE (ota_stg + 512)
#endif
    uint32_t i, n, ota_off, ota_len, fl_off, fl_len, c, len, own, official;
    int rc;
    /* 1. UFW header + entry list */
    ota_show(1, 0);
    if ((rc = ota_ufw(OTA_HDR, &fl_off, &fl_len, &ota_off, &ota_len)) != 0)
        return rc;
    if (!fl_off || !ota_off)
        return -3;
    /* 2. which loader: the official one (known CRCs; it rewrites the whole flash.bin
     *    including the head) or Felucca's own (app area only, checks the chip key) */
    if (ota_read(ota_off, OTA_B, 512))
        return -6;
    len = ota_rd32(OTA_B + 8);
    if (ota_crc16(OTA_B + 2, 30, 0) != ota_rd16(OTA_B) || ota_rd32(OTA_B + 4) != 0x20u || OTA_B[12] != 0x41u ||
        ota_len != len + 0x20u || len > OTA_AREA_LEN - 0x200u || ota_crc16(OTA_B + 0x22, 30, 0) != ota_rd16(OTA_B + 0x20) ||
        ota_rd32(OTA_B + 0x20 + 8) != 0x01C0A800u)
        return -7;
    official = ota_rd16(OTA_B) == OTA_LDR_HCRC && ota_rd16(OTA_B + 2) == OTA_LDR_DCRC && len == OTA_LDR_LEN;
    for (i = 0x48, own = 0; i + 16u <= 0x48u + 64u && !own; i++)    /* first LZ4 literals: crt0_ldr.S */
        own = ota_memeq(OTA_B + i, (const uint8_t *)"FELUCCA-LOADER-1", 16) && ota_rd32(OTA_B + 0x20 + 4) <= 0x14000u;
    if (!official && !own)
        return -7;
    if (official) {                    /* the official loader writes the head: it must equal ours */
        ota_show(2, 0);
        for (i = 0; i < 0x4000u; i += 512u) {
            if (ota_read(fl_off + i, OTA_B, 512) || ota_fread(i, OTA_MINE, 512))
                return -4;
            if (!ota_memeq(OTA_B, OTA_MINE, 512))
                return -5;
        }
    }
    /* 4. stage the package's loader: erase, body, verify, head last */
    ota_show(3, 0);
    if (ota_read(ota_off, OTA_B, 512))
        return -6;
    c = ota_rd16(OTA_B + 2);                                    /* outer dcrc of the body */
    for (i = 0; i < OTA_AREA_LEN; i += 0x1000u)
        if (ota_erase(OTA_AREA + i))
            return -8;
    {
        uint32_t crc = 0;
        for (i = 0; i < len; i += n) {
            n = len - i > 512u ? 512u : len - i;
            if (ota_read(ota_off + 0x20u + i, OTA_B, n))
                return -9;
            crc = ota_crc16(OTA_B, n, crc);
            if (ota_prog(OTA_AREA + 32u + i, OTA_B, n))
                return -10;
        }
        if (crc != c)
            return -11;
        for (i = 0, crc = 0; i < len; i += n) {             /* read back from flash */
            n = len - i > 512u ? 512u : len - i;
            if (ota_fread(OTA_AREA + 32u + i, OTA_B, n))
                return -11;
            crc = ota_crc16(OTA_B, n, crc);
        }
        if (crc != c)
            return -11;
    }
    if (ota_stage_head(len))
        return -12;
    /* 6. the host confirms: nothing is committed without it */
    ota_show(4, 0);
    for (i = 0; i < 4u; i++)
        if (!ota_read(0xE0000000u, OTA_B, 8) && ota_memeq(OTA_B, (const uint8_t *)"success", 8))
            return 0;
    return -13;
}
#undef OTA_HDR
#undef OTA_B
#undef OTA_MINE

static void ota_unstage(void)
{
    uint32_t i;
    for (i = 0; i < OTA_AREA_LEN; i += 0x1000u)
        ota_erase(OTA_AREA + i);
}

/* returns only when nothing was committed (refused, failed, or dry run) */
static int ota_session(void)
{
    static uint8_t parm[112];
    uint8_t back[112];
    uint32_t i;
    int rc;
    ota_deadline = ota_now_ms() + 120000u;          /* step 1 normally takes ~5 s; a stalled host gives up after 2 min */
    rc = ota_stage();
    if (rc) {
        ota_unstage();
        ota_show(9, rc);
        return rc;
    }
    /* 5./7. UPDATA_PARM (update_mode_api_v2 layout), flash copy first */
    for (i = 0; i < sizeof parm; i++)
        parm[i] = 0;
    ota_wr16(parm + 2, 0x5A0Du);
    ota_wr16(parm + 4, 0x5A01u);
    ota_wr16(parm + 6, 0x5441u);
    for (i = 0; i < 12u; i++)
        parm[8 + i] = (uint8_t)"ota-FM-1_015"[i];    /* the loader's own USB identity */
    ota_wr32(parm + 72, OTA_AREA);
    ota_wr16(parm, ota_crc16(parm + 2, 78, 0));
#if FELUCCA_OTA_DRYRUN
    ota_unstage();
    ota_show(9, 1);                                 /* 1 = dry run complete */
    return 1;
#endif
#ifndef FELUCCA_OTA_RAMONLY
#define FELUCCA_OTA_RAMONLY 0                       /* 1: RAM record only, no power-loss resume (a power
                                                     * cycle leaves a broken loader behind) */
#endif
    if (!FELUCCA_OTA_RAMONLY && (ota_prog(OTA_RES, parm, sizeof parm) || ota_fread(OTA_RES, back, sizeof back) ||
        !ota_memeq(back, parm, sizeof parm))) {
        ota_unstage();
        ota_show(9, -14);
        return -14;
    }
    ota_show(5, 0);
    ota_commit(parm);
    return 0;
}

#if !FELUCCA_LOADER
/* ---- 0x12: the NOR's own identity. 0x13: read-only flash (no erase, no
 * program, no status-register write: both are pure reads). ----
 *
 * 0x12 body: ver(1) nonce(4) crc16(2)                        -> 24-byte reply
 * 0x13 body: ver(1) addr(4) len(2) session(4) crc16(2)       -> 14 + len bytes
 * Both replies carry a crc16; a wrong crc, a stale session or a range that
 * the part does not have are answered with a status, never with invented data. */
#define OTA_QRY_VER 1u
#define OTA_QRY_CHUNK 256u            /* payload per 0x13 reply: pack7(276) = 316 wire bytes */
#define OTA_CAP_1M (0x1000u * 256u)   /* one 1 MiB part */
#define OTA_BLK_64K (0x1000u * 16u)

/* JEDEC -> geometry. Only parts whose capacity and layout are known; anything
 * else is refused rather than guessed. */
typedef struct {
    uint32_t jedec, cap, page, sector, block;
} ota_part_t;

static const ota_part_t OTA_PARTS[] = {
    {0x856014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* Puya P25Q80H */
    {0xB36014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* UCUN UC25HQ80 */
    {0xC84014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* GigaDevice GD25Q80 */
    {0xEF4014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* Winbond W25Q80 */
    {0x5E4014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* Zbit ZB25VQ80 */
    {0x684014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* BoyaMicro BY25D80 */
    {0x204014u, OTA_CAP_1M, 256u, 0x1000u, OTA_BLK_64K},   /* XMC XM25QH80B */
};
#define OTA_NPARTS (sizeof OTA_PARTS / sizeof OTA_PARTS[0])

/* ota_send_big() writes 6 header bytes, n body bytes and one checksum byte: the buffer is
 * 6 + n + 1. Both were declared 6 + n, so the checksum landed one byte past the array. On the
 * 0x12 reply (n = 24) ASan reports a global-buffer-overflow; on a bare part the same write
 * silently corrupted whatever the linker put next. */
static uint8_t ota_qbuf[6u + 24u + 1u], ota_qwire[40u];      /* 0x12 reply (38 wire bytes) */
/* (FASE 1/6 2026-12-26) aligned(4): ota_crash_copy (felucca.c) copies the record into this buffer 32 bits at a time,
 * and `static uint8_t[]` only promises byte alignment. The attribute states the promise the copy relies on; before it,
 * whether the word copy was safe depended on where the linker happened to place the array (0x01c0b4e0 in the AC791N
 * ELF of 61debdad -- aligned by luck, not by declaration). */
static uint8_t ota_rbuf[6u + 14u + OTA_QRY_CHUNK + 1u] __attribute__((aligned(4)));   /* 0x13 reply (+ checksum) */
static uint8_t ota_rwire[320u];                              /* 6 + 14 + 256 -> 319 */
static uint32_t ota_sess, ota_sess_seq;
static const ota_part_t *ota_sess_part;

static int ota_send_big(uint32_t cmd, const uint8_t *body, uint32_t n, uint8_t *buf, uint8_t *wire)
{
    uint32_t i, s = 0, w;
    buf[0] = 0;
    buf[1] = 0x59;
    buf[2] = (uint8_t)cmd;
    buf[3] = (uint8_t)n;
    buf[4] = (uint8_t)(n >> 8);
    buf[5] = 0;
    for (i = 0; i < n; i++) {
        buf[6 + i] = body[i];
        s += body[i];
    }
    buf[6 + n] = (uint8_t)~s;
    wire[0] = 0xF0;
    w = 1u + ota_pack7(buf, 7u + n, wire + 1);
    wire[w++] = 0xF7;
    return ota_wire_send(wire, w);
}

static const ota_part_t *ota_part_of(uint32_t jedec)
{
    uint32_t i;
    for (i = 0; i < OTA_NPARTS; i++)
        if (OTA_PARTS[i].jedec == jedec)
            return &OTA_PARTS[i];
    return 0;
}

/* the readable window must end exactly at the part's capacity: a read just
 * below it works and gives the same bytes twice, a read at it fails */
static int ota_cap_ok(uint32_t cap)
{
    uint8_t a[16], b[16];
    if (ota_rawread(cap - 16u, a, sizeof a) || ota_rawread(cap - 16u, b, sizeof b))
        return 0;
    if (!ota_memeq(a, b, sizeof a))
        return 0;
    return ota_rawread(cap, b, sizeof b) != 0;
}

#include "ota_qry.h"      /* (FASE 1/6) ota_qry_bad(): the request check 0x12, 0x13 and 0x14 share, after ota_dec */

/* status: 0 ok, 1 no answer from the NOR, 2 part not known, 3 capacity not
 * corroborated, 4 no/stale session, 5 range, 6 length or read error, 7 request
 * malformed (version or crc) */
static void ota_qry_ident(void)
{
    uint8_t r[24];
    uint32_t i, nonce, jedec, st = 0, cap = 0, page = 0, sector = 0, block = 0;
    const ota_part_t *p = 0;
    ota_sess = 0;                            /* any failed re-identification kills the old session */
    ota_sess_part = 0;
    if (ota_qry_bad(5)) {
        st = 7;
        jedec = 0;
        nonce = 0;
    } else {
        nonce = ota_rd32(ota_dec + 7);
        jedec = ota_jedec();
        if (!jedec)
            st = 1;
        else if (!(p = ota_part_of(jedec)))
            st = 2;
        else if (!ota_cap_ok(p->cap))
            st = 3;
        else {
            cap = p->cap;
            page = p->page;
            sector = p->sector;
            block = p->block;
            /* a fresh token per answered request: an old reply cannot be replayed */
            ota_sess = (nonce * 0x9E3779B1u) ^ ota_now_ms() ^ (++ota_sess_seq * 0x85EBCA77u);
            if (!ota_sess)
                ota_sess = 0xA5A50001u;
            ota_sess_part = p;
        }
    }
    for (i = 0; i < sizeof r; i++)
        r[i] = 0;
    /* (FASE 1/6 2026-12-26) THE SAME BYTES, WRITTEN FOUR AT A TIME. ota_wr16/ota_wr32 store little endian, byte by
     * byte (ota.c:68), so these four calls replace twelve shift-and-store statements with an identical reply: r[5..8] is
     * cap, r[13..16] is block. This handler is inlined into the dispatcher, which is charged to `core + unattributed`, and
     * that window is where the 96-byte record had to fit. */
    r[0] = OTA_QRY_VER;
    r[1] = (uint8_t)st;
    r[2] = (uint8_t)(jedec >> 16);
    r[3] = (uint8_t)(jedec >> 8);
    r[4] = (uint8_t)jedec;
    ota_wr32(r + 5, cap);
    ota_wr16(r + 9, page);
    ota_wr16(r + 11, sector);
    ota_wr32(r + 13, block);
    ota_wr32(r + 17, st ? 0u : ota_sess);
    ota_wr16(r + 21, ota_crc16(r, 21, 0));
    (void)ota_send_big(0x12, r, sizeof r, ota_qbuf, ota_qwire);
}

static void ota_qry_read(void)
{
    static uint8_t h[14];
    uint32_t addr, len, st = 0;
    const ota_part_t *p;
    if (ota_qry_bad(11)) {
        st = 7;
        addr = len = 0;
    } else {
        addr = ota_rd32(ota_dec + 7);
        len = ota_rd16(ota_dec + 11);
        p = ota_sess_part;                     /* the part 0x12 validated: one SPI id, not two */
        if (!ota_sess || ota_rd32(ota_dec + 13) != ota_sess)
            st = 4;
        else if (!p)
            st = 2;
        else if (!len || len > OTA_QRY_CHUNK)
            st = 6;                                  /* the host chunks; never a short surprise */
        else if (addr >= p->cap || len > p->cap - addr)
            st = 5;
        else if (ota_rawread(addr, ota_rbuf + 6 + 14, len))
            st = 6;
    }
    h[0] = OTA_QRY_VER;
    h[1] = (uint8_t)st;
    ota_wr16(h + 2, st ? 0u : len);
    ota_wr32(h + 4, st ? 0u : addr);
    ota_wr32(h + 8, st ? 0u : ota_sess);
    ota_wr16(h + 12, ota_crc16(h, 12, 0));
    /* header in front of the payload, which was read straight into 6+14 */
    {
        uint32_t i;
        for (i = 0; i < 14u; i++)
            ota_rbuf[6 + i] = h[i];
    }
    (void)ota_send_big(0x13, ota_rbuf + 6, st ? 14u : 14u + len, ota_rbuf, ota_rwire);
}

/* ---- 0x14 (FASE 1/3 2026-12-25): THE CRASH RECORD OF `.noinit`, READ OVER THE SAME SysEx CHANNEL. ----
 * The record of the last crash or hang lives in RAM and until now only the red page could show it: no COM port, no
 * console, no way to take it off the unit. This is a read of RAM and nothing else: no flash call, no erase, no
 * program, no session token, no state change. A unit that has never crashed answers status 1 rather than zeros, so
 * "no record" can never be read as a record of zeroes.
 *
 * 0x14 body: ver(1) nonce(4) crc16(2)                        -> ver(1) status(1) nonce(4) record(96) crc16(2)
 * The nonce comes back as sent: a reply that arrives late is not this request's, and a replayed one carries the old
 * nonce. Status: 0 ok, 1 no record (the RAM did not survive or nothing was written), 7 malformed request.
 * The copy is the firmware's (`OTA_CRASH_COPY`, felucca.c), because the record's type and its window are its
 * business; a host build that does not define it answers 1 instead of inventing 92 bytes. */
#if FELUCCA_OTA_CRASH
#ifndef OTA_CRASH_COPY
static int ota_crash_copy(uint8_t *dst) { (void)dst; return 0; }
#endif
#ifndef OTA_CRASH_WIDTH                     /* (FASE 4/10) the width 0x15 reports: felucca.c's, so this file stays
                                             * portable (it has no fm1_crash_t); a build with no record sends 0 */
#define OTA_CRASH_WIDTH 0u
#endif
#ifndef OTA_VERSION_STR                     /* (FASE 4/10) and the version string: felucca.c's too, for the same
                                             * reason (a host build has no built-in version, so the field is empty) */
#define OTA_VERSION_STR ""
#endif
#define OTA_VERSION_LEN (sizeof OTA_VERSION_STR - 1u)
/* (FASE 4/10 2026-12-27) 0x15: WHICH BUILD IS RUNNING, AND HOW WIDE ITS RECORD IS. 0x14 hands out the record of the
 * unit's own build and the reader has to know which fm1_crash_t shaped it: the struct has changed shape more than once
 * in this tree. 0x11 answers the MODEL and 0x12 the NOR; neither names the version. 0x15 adds the one fact that settles
 * a layout -- the width of the record that same build sends -- and it shares this handler's header, nonce echo, crc and
 * send with 0x14, because both replies start with ver, status, nonce and both end with a crc16. Read-only: a string out
 * of the image and a sizeof, no flash call, no state.
 *
 * 0x15 body: ver(1) nonce(4) crc16(2)  ->  ver, st, nonce(4), width(4), the version string, crc16(2). */
static void ota_qry_crash(uint32_t cmd)
{
    /* (FASE 1/6 2026-12-26) `n` STARTS AT 0 AND THE LATE `if (st) n = 0` IS GONE. The old shape left `n` unset on the
     * malformed path and then forced it back to 0 with a second branch; one initialiser says the same thing for less
     * code, and `storage + ota` -- where this lands -- is the second-tightest window of the image (19 592 of 19 600 B).
     * The nonce is written with a select instead of a branch, for the same reason. Behaviour is unchanged: a malformed
     * request still answers status 7, nonce 0, no record. */
    uint8_t *b = ota_rbuf + 6;
    uint32_t n = 0, st = 0;
    if (ota_qry_bad(5))
        st = 7;
    b[0] = OTA_QRY_VER;
    b[1] = (uint8_t)st;
    ota_wr32(b + 2, st ? 0u : ota_rd32(ota_dec + 7));   /* the nonce, echoed unless the request was malformed */
    if (!st) {
        if (cmd == 0x15u) {                          /* the version and the record's width. The string is the
                                                      * literal felucca.c already carries (the banner's), so this
                                                      * does not keep a second copy of it: that copy was an 8 B
                                                      * symbol plus a byte loop, and `core + unattributed` -- where
                                                      * this lands, inlined into fm1_main -- had 14 B free. */
            ota_wr32(b + 6, OTA_CRASH_WIDTH);
            memcpy(b + 10, OTA_VERSION_STR, OTA_VERSION_LEN);
            n = 4u + OTA_VERSION_LEN;
        } else {
            n = (uint32_t)ota_crash_copy(b + 6);
            if (!n)
                b[1] = 1;                            /* no record: not a record of zeroes */
        }
    }
    ota_wr16(b + 6 + n, ota_crc16(b, 6 + n, 0));
    (void)ota_send_big((uint8_t)cmd, b, 8u + n, ota_rbuf, ota_rwire);
}
#endif /* FELUCCA_OTA_CRASH */
#endif /* !FELUCCA_LOADER */

/* boot: a staging area left over (we are running, so the update finished or
 * never started): erase it so the SPL does not re-enter the loader */
static int ota_boot_cleanup(void)
{
    uint8_t h[32], body[32], r[8];
    uint32_t i, used = 0;
    /* (QG-1 v1.8.7) the head and the first body page, not four bytes: a half-written loader
     * whose first word happens to be 0xFFFFFFFF still has to be cleared, or the SPL finds a
     * LOADER.BIN it should not run. OTA_RES holds the record: any non-erased byte there counts. */
    if (ota_fread(OTA_AREA, h, sizeof h) || ota_fread(OTA_AREA + 32u, body, sizeof body) ||
        ota_fread(OTA_RES, r, sizeof r))
        return -1;
    for (i = 0; i < sizeof h; i++)
        used |= h[i] != 0xFFu;
    for (i = 0; i < sizeof body; i++)
        used |= body[i] != 0xFFu;
    for (i = 0; i < sizeof r; i++)
        used |= r[i] != 0xFFu;
    if (used)
        ota_unstage();
    return (int)used;
}
