/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* (FASE 1/6 2026-12-26) THE CHECK ALL THREE QUERIES SHARE.
 *
 * 0x12, 0x13 and 0x14 each open with the same test -- the version byte and the request's own CRC, over a length only the
 * command knows (5, 11, 5) -- and three copies of it cost 120 B of `core + unattributed`, the window that had 12 B of air
 * for a 96-byte record. One copy costs 52 B, and it lives in a HEADER for a reason worth writing down: a function DEFINED
 * in ota.c is charged to `storage + ota` (19 592 of 19 600 B), while a static inline from a header is charged where its
 * callers are -- the dispatcher, in core -- exactly what already happens to the statics of core.h. `noinline` keeps the
 * compiler from copying the body back into the three call sites, which is the duplication this removes.
 *
 * ota.c includes this after ota_dec, OTA_QRY_VER, ota_rd16 and ota_crc16 are defined. No behaviour changes: the three
 * callers test the same bytes, over the same lengths, against the same CRC they tested before, and each keeps its own
 * status (7) and its own reply.
 */
#ifndef OTA_QRY_H
#define OTA_QRY_H

static inline __attribute__((noinline)) int ota_qry_bad(uint32_t n)
{
    return ota_dec[6] != OTA_QRY_VER || ota_crc16(ota_dec + 6, n, 0) != ota_rd16(ota_dec + 6 + n);
}

#endif /* OTA_QRY_H */
