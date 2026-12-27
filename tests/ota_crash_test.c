/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/3 2026-12-25) HOST TEST OF 0x14: the crash record read over the update SysEx channel.
 *
 * firmware/src/ota.c is included here with the hooks it asks for. Every flash hook (erase, prog, fread, rawread,
 * jedec, commit, show) fails the test the moment it is called: 0x14 is a read of RAM and must never touch the NOR,
 * open a session or write anything. A fixed 96-byte record stands in for .noinit.
 *
 *   cases: a well-formed request answers status 0, the nonce back, the record byte for byte and a CRC that holds;
 *          a wrong CRC answers status 7 with no payload; no record answers status 1 (never 92 bytes of zeroes);
 *          a frame that is not 14 bytes is not answered at all.
 *   host x86-64; not measured on the AC791N, not on the unit.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FELUCCA_ID "FM-1_965"
#define FELUCCA_LOADER 0
#define FELUCCA_OTA_CRASH 1      /* the code under test: off by default in the release firmware (see ota.c) */
#define OTA_CRASH_COPY 1
static uint8_t rec[96];
static int have_rec = 1;
static int ota_crash_copy(uint8_t *dst)
{
    if (!have_rec) return 0;
    memcpy(dst, rec, sizeof rec);
    return (int)sizeof rec;
}

static uint8_t rx[1024];
static uint32_t rx_len, rx_full, now_ms, bad_flash;
static uint8_t reply[1024];
static uint32_t reply_len, reply_cmd;
static uint32_t pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 8;
        while (nb >= 7) { out[o++] = (uint8_t)(acc & 0x7F); acc >>= 7; nb -= 7; }
    }
    if (nb) out[o++] = (uint8_t)(acc & 0x7F);
    return o;
}
static uint32_t unpack7h(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 7;
        if (nb >= 8) { out[o++] = (uint8_t)acc; acc >>= 8; nb -= 8; }
    }
    return o;
}
static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    uint8_t u[1024];
    uint32_t d;
    if (p[0] != 0xF0 || p[n - 1] != 0xF7) { printf("bad wire framing\n"); exit(1); }
    d = unpack7h(p + 1, n - 2u, u);
    if (d < 7u || u[0] != 0 || u[1] != 0x59) { printf("bad reply head\n"); exit(1); }
    reply_cmd = u[2];
    reply_len = d;
    memcpy(reply, u, d);
    return 0;
}
static int ota_frame_get(const uint8_t **p, uint32_t *n) { if (!rx_full) return 0; *p = rx; *n = rx_len; return 1; }
static void ota_frame_done(void) { rx_full = 0; }
static uint32_t ota_now_ms(void) { return now_ms; }
static void ota_idle(void) { now_ms++; }
static int ota_erase(uint32_t off) { (void)off; bad_flash++; return -8; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; bad_flash++; return -8; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; bad_flash++; return -8; }
static void ota_show(uint32_t step, int32_t code) { (void)step; (void)code; bad_flash++; }
static void ota_commit(const uint8_t *parm) { (void)parm; bad_flash++; }
static uint32_t ota_jedec(void) { bad_flash++; return 0; }
static int ota_rawread(uint32_t off, void *p, uint32_t n) { (void)off; (void)p; (void)n; bad_flash++; return -1; }

/* (FASE 4/10 2026-12-27) 0x15 REPORTS THE VERSION AND THE RECORD'S WIDTH, and the firmware's own values come from
 * felucca.c (OTA_VERSION_STR) and hal/fm1_crash.h (OTA_CRASH_WIDTH); a host build that includes ota.c directly has
 * neither. Here both are fixed to values a test can see, so the layout of the reply is proved and not just its length. */
#define OTA_CRASH_WIDTH 96u
#define OTA_VERSION_STR "v9.9.9"

#include "../firmware/src/ota.c"

static void sendq(uint8_t cmd, const uint8_t *body, uint32_t n)
{
    uint8_t f[64];
    uint32_t s = 0, i;
    f[0] = 0; f[1] = 0x59; f[2] = cmd; f[3] = (uint8_t)n; f[4] = (uint8_t)(n >> 8); f[5] = 0;
    for (i = 0; i < n; i++) { f[6 + i] = body[i]; s += body[i]; }
    f[6 + n] = (uint8_t)~s;
    rx_len = pack7(f, 7u + n, rx);
    rx_full = 1;
    reply_cmd = reply_len = 0;
    ota_service();
}
static void send14(const uint8_t *body, uint32_t n) { sendq(0x14, body, n); }
static void mk_req(uint8_t *b, uint32_t nonce, int good_crc)
{
    b[0] = 1;
    b[1] = (uint8_t)nonce; b[2] = (uint8_t)(nonce >> 8); b[3] = (uint8_t)(nonce >> 16); b[4] = (uint8_t)(nonce >> 24);
    uint32_t c = ota_crc16(b, 5, 0);
    if (!good_crc) c ^= 1u;
    b[5] = (uint8_t)c; b[6] = (uint8_t)(c >> 8);
}

/* (FASE 2/3 2026-12-26) THE FRAME THE FIRMWARE BUILT, KEPT AS THE PIPE THE PC READS. With a path as argv[1] the
 * successful reply body -- ver, status, nonce, the 96-byte record, the CRC: the 104 bytes the unit sends -- is written
 * as hex. tests/fm1_crash_frame_test.py hands that file to tools/fm1_crash.py --hex: the C encoder and the Python
 * decoder are proved against each other, not against their own copy of the layout. */
static void dump_frame(const char *path, const uint8_t *b, uint32_t n)
{
    FILE *f = fopen(path, "w");
    uint32_t i;
    if (!f) { printf("FAIL cannot write %s\n", path); exit(1); }
    for (i = 0; i < n; i++) fprintf(f, "%02X\n", b[i]);
    fclose(f);
    printf("ok  frame written to %s (%u bytes)\n", path, n);
}

int main(int argc, char **argv)
{
    uint8_t req[7], bad;
    uint32_t i, fails = 0;
    for (i = 0; i < sizeof rec; i++) rec[i] = (uint8_t)(i * 7u + 3u);

    /* 1. a well-formed request: status 0, nonce back, the record byte for byte, the CRC over it */
    mk_req(req, 0xDEADBEEFu, 1);
    send14(req, 7);
    if (reply_cmd != 0x14) { printf("FAIL no 0x14 reply\n"); fails++; }
    else {
        const uint8_t *b = reply + 6, *rb = reply;
        uint32_t n = (uint32_t)rb[3] | (uint32_t)rb[4] << 8;
        uint16_t want = (uint16_t)ota_crc16(b, n - 2u, 0);
        if (n != 104u) { printf("FAIL body length %u (want 104)\n", n); fails++; }
        if (b[0] != 1u || b[1] != 0u) { printf("FAIL ver/status %u/%u\n", b[0], b[1]); fails++; }
        if (((uint32_t)b[2] | (uint32_t)b[3] << 8 | (uint32_t)b[4] << 16 | (uint32_t)b[5] << 24) != 0xDEADBEEFu) {
            printf("FAIL nonce not echoed (%08x)\n", (uint32_t)b[2] | (uint32_t)b[3] << 8 | (uint32_t)b[4] << 16 | (uint32_t)b[5] << 24); fails++;
        }
        if (memcmp(b + 6, rec, sizeof rec)) { printf("FAIL record bytes differ\n"); fails++; }
        if ((uint16_t)(b[n - 2] | b[n - 1] << 8) != want) { printf("FAIL reply crc\n"); fails++; }
        printf("ok  status 0, nonce 0xDEADBEEF back, 96 B record identical, crc %04x\n", want);
        if (argc > 1)
            dump_frame(argv[1], b, n);
    }
    if (bad_flash) { printf("FAIL a flash hook ran during 0x14 (%u)\n", bad_flash); fails++; }

    /* 2. a wrong request CRC is answered with status 7 and no payload */
    mk_req(req, 0x01020304u, 0);
    send14(req, 7);
    if (reply_cmd != 0x14 || reply[7] != 7u) { printf("FAIL bad crc not answered 7 (cmd %02x st %u)\n", reply_cmd, reply[7]); fails++; }
    else if (((uint32_t)reply[3] | (uint32_t)reply[4] << 8) != 8u) { printf("FAIL bad crc reply carries a payload\n"); fails++; }
    else printf("ok  a wrong crc: status 7, no payload\n");

    /* 3. no record in .noinit: status 1, never 96 bytes of zeroes */
    have_rec = 0;
    mk_req(req, 0x11111111u, 1);
    send14(req, 7);
    if (reply[7] != 1u || ((uint32_t)reply[3] | (uint32_t)reply[4] << 8) != 8u) {
        printf("FAIL no record answered st %u len %u\n", reply[7], (uint32_t)reply[3] | (uint32_t)reply[4] << 8); fails++;
    } else printf("ok  no record: status 1, no payload\n");

    /* 4. a frame of another length is not answered at all */
    have_rec = 1;
    bad = 0;
    mk_req(req, 0x22222222u, 1);
    send14(req, 6);
    if (reply_len) { printf("FAIL a 13-byte frame was answered\n"); fails++; }
    else printf("ok  a wrong length goes unanswered\n");

    /* 5. (FASE 4/10) 0x15: the version and the width of the record this build sends, with the same header and CRC */
    mk_req(req, 0x5A5A1234u, 1);
    sendq(0x15, req, 7);
    if (reply_cmd != 0x15) { printf("FAIL no 0x15 reply (cmd %02x)\n", reply_cmd); fails++; }
    else {
        const uint8_t *b = reply + 6;
        uint32_t n = (uint32_t)reply[3] | (uint32_t)reply[4] << 8, vs = sizeof OTA_VERSION_STR - 1u;
        uint16_t want = (uint16_t)ota_crc16(b, n - 2u, 0);
        if (n != 6u + 4u + vs + 2u) { printf("FAIL 0x15 body length %u (want %u)\n", n, (unsigned)(6u + 4u + vs + 2u)); fails++; }
        if (b[0] != 1u || b[1] != 0u) { printf("FAIL 0x15 ver/status %u/%u\n", b[0], b[1]); fails++; }
        if (((uint32_t)b[2] | (uint32_t)b[3] << 8 | (uint32_t)b[4] << 16 | (uint32_t)b[5] << 24) != 0x5A5A1234u) {
            printf("FAIL 0x15 nonce not echoed\n"); fails++;
        }
        if (((uint32_t)b[6] | (uint32_t)b[7] << 8 | (uint32_t)b[8] << 16 | (uint32_t)b[9] << 24) != 96u) {
            printf("FAIL 0x15 width is not 96\n"); fails++;
        }
        if (memcmp(b + 10, OTA_VERSION_STR, vs)) { printf("FAIL 0x15 version string differs\n"); fails++; }
        if ((uint16_t)(b[n - 2] | b[n - 1] << 8) != want) { printf("FAIL 0x15 reply crc\n"); fails++; }
        printf("ok  0x15: nonce back, width 96, version %s, crc %04x, no flash call\n", OTA_VERSION_STR, want);
    }
    if (bad_flash) { printf("FAIL a flash hook ran during 0x15 (%u)\n", bad_flash); fails++; }

    /* 6. 0x15 with a wrong request CRC: status 7 and no payload, like 0x14 */
    mk_req(req, 0x00000007u, 0);
    sendq(0x15, req, 7);
    if (reply_cmd != 0x15 || reply[7] != 7u) { printf("FAIL 0x15 bad crc not answered 7\n"); fails++; }
    else if (((uint32_t)reply[3] | (uint32_t)reply[4] << 8) != 8u) { printf("FAIL 0x15 bad crc reply carries a payload\n"); fails++; }
    else printf("ok  0x15 wrong crc: status 7, no payload\n");

    /* 7. an old firmware without 0x14 has nothing to answer with: the opcode is only ours */
    (void)bad;
    printf("ota_crash_test: %s\n", fails ? "FAILED" : "all checks ok");
    return fails ? 1 : 0;
}
