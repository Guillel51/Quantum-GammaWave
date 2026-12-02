# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Minimal LZ4 *block* format (no frame), written for the Felucca loader
wrapper: greedy hash-chain-free compressor and a decoder for self-checks.
Spec: https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md
(min match 4, last 5 bytes literals, last match starts >= 12 bytes before the end)."""


def _len_bytes(n):
    out = bytearray()
    while n >= 255:
        out.append(255)
        n -= 255
    out.append(n)
    return out


CHAIN = 96                                          # (FASE 1 2026-12-02) candidates kept per 4-byte key


def compress(src: bytes) -> bytes:
    """(FASE 1 2026-12-02) THE SAME BLOCK FORMAT, A BETTER SEARCH.

    The encoder kept ONE candidate per 4-byte key -- the most recent one -- and took it if it matched four
    bytes, then extended it. On the firmware's tables that leaves a lot on the table: the same run appears
    several times (the same face byte sequence in two rows, the same zero tail in two banks) and only the last
    occurrence was ever tried, with no second look when the shorter candidate would have cost more literals.
    Two changes, decoder untouched (the format is the same and the generator still round-trips its own
    output byte for byte):

      * a bounded chain of the last CHAIN positions per key, and the longest of them wins;
      * one lazy step: if the match found at i is short, i+1 is tried and preferred when it is longer.

    It is slower in the generator (a build-time tool) and free on the target: the same blocks, fewer bytes."""
    n, out, table = len(src), bytearray(), {}
    anchor, i = 0, 0
    limit = n - 12                                  # matches must start before this
    maxm_all = n - 5                                # leave the last 5 bytes as literals

    def push(q):
        key = src[q:q + 4]
        lst = table.get(key)
        if lst is None:
            table[key] = [q]
        else:
            lst.append(q)
            if len(lst) > CHAIN:
                del lst[0]

    def search(q):
        lst = table.get(src[q:q + 4])
        if not lst:
            return 0, 0
        best, bp = 0, 0
        room = maxm_all - q
        if room < 4:
            return 0, 0
        for c in reversed(lst):
            off = q - c
            if off > 65535:
                break
            m = 4
            while m < room and src[c + m] == src[q + m]:
                m += 1
            if m > best:
                best, bp = m, c
                if best >= room:
                    break
        return best, bp

    while i < limit:
        mlen, cand = search(i)
        if mlen < 4:
            push(i)
            i += 1
            continue
        while True:                                 # the lazy step: one byte further, a longer match?
            push(i)
            if mlen >= 64 or i + 1 >= limit:
                break
            m2, c2 = search(i + 1)
            if m2 > mlen + 1:
                i += 1
                mlen, cand = m2, c2
                continue
            break
        lit = src[anchor:i]
        tok = (min(len(lit), 15) << 4) | min(mlen - 4, 15)
        out.append(tok)
        if len(lit) >= 15:
            out += _len_bytes(len(lit) - 15)
        out += lit
        off = i - cand
        out += bytes((off & 0xFF, off >> 8))
        if mlen - 4 >= 15:
            out += _len_bytes(mlen - 4 - 15)
        i += mlen
        anchor = i
    lit = src[anchor:]                              # final literal run
    out.append(min(len(lit), 15) << 4)
    if len(lit) >= 15:
        out += _len_bytes(len(lit) - 15)
    out += lit
    return bytes(out)


def decompress(blk: bytes, prefix: bytes = b"") -> bytes:
    out, i = bytearray(prefix), 0
    while i < len(blk):
        tok = blk[i]
        i += 1
        ll = tok >> 4
        if ll == 15:
            while True:
                b = blk[i]
                i += 1
                ll += b
                if b != 255:
                    break
        out += blk[i:i + ll]
        i += ll
        if i >= len(blk):
            break
        off = blk[i] | blk[i + 1] << 8
        i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = blk[i]
                i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        for _ in range(ml):
            out.append(out[-off])
    return bytes(out[len(prefix):])
