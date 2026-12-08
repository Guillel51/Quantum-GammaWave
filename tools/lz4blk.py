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


def compress_opt(src: bytes, chain: int = 4096) -> bytes:
    """(FASE 3.5) THE SAME BLOCK FORMAT, THE CHEAPEST PARSE.

    The lazy matcher above is greedy: it takes the longest match at a position and only looks one byte ahead. The
    block format allows any parse, so this one plans the whole block: for every position it knows the longest match
    and its offset, then a backward pass over the exact token cost (8 bits, 16 for the offset, the extension bytes)
    picks the cheapest sequence of literals and matches. It only ever makes the output shorter; the decoder is the
    same one, and gen_lz4_tables still round-trips every table through it before writing a header.

    Measured on the firmware's eight packed tables (22 874 B of table): greedy 19 649 B, this 19 549 B.

    (3.3.39) THE CHAIN WAS 256 AND IS NOW 4096. The search is the only knob the block format leaves -- same decoder,
    same blocks -- and on the AA font data (40 KB of it) it takes 13 546 -> 13 106 B, 3.2% of the compressed size.
    The cost is generator time (a build-time tool: tens of seconds), never the target's."""
    n = len(src)
    if n < 16:
        return compress(src)
    limit, maxm = n - 12, n - 5
    table, best = {}, [(0, 0)] * n

    def push(q):
        key = src[q:q + 4]
        lst = table.get(key)
        if lst is None:
            table[key] = [q]
        else:
            lst.append(q)
            if len(lst) > chain:
                del lst[0]

    for q in range(limit):
        lst = table.get(src[q:q + 4])
        if lst:
            room, bl, bc = maxm - q, 0, 0
            for c in reversed(lst):
                if q - c > 65535:
                    break
                m = 4
                while m < room and src[c + m] == src[q + m]:
                    m += 1
                if m > bl:
                    bl, bc = m, c
                    if bl >= room:
                        break
            best[q] = (bl, bc)
        push(q)

    def ext_bytes(extra):
        k = 0
        while extra >= 255:
            extra -= 255
            k += 1
        return k + 1

    INF = 1 << 60
    cost, back = [INF] * (n + 1), [0] * (n + 1)
    cost[n] = 0
    for i in range(n - 1, -1, -1):
        c, b = cost[i + 1] + 8, 1                       # this byte as a literal
        ml, _ = best[i]
        for length in range(4, ml + 1):
            j = i + length
            if j > n:
                break
            bits = 8 + 16 + 8 * (ext_bytes(length - 4 - 15) if length - 4 >= 15 else 0)
            if cost[j] + bits < c:
                c, b = cost[j] + bits, length
        cost[i], back[i] = c, b

    out, i, anchor = bytearray(), 0, 0
    while i < n:
        length = back[i]
        if length <= 1:                                  # a literal: keep collecting
            i += 1
            continue
        ml, mc = best[i]
        lit = src[anchor:i]
        out.append((min(len(lit), 15) << 4) | min(length - 4, 15))
        if len(lit) >= 15:
            out += _len_bytes(len(lit) - 15)
        out += lit
        off = i - mc
        out += bytes((off & 0xFF, off >> 8))
        if length - 4 >= 15:
            out += _len_bytes(length - 4 - 15)
        i += length
        anchor = i
    lit = src[anchor:]
    out.append(min(len(lit), 15) << 4)
    if len(lit) >= 15:
        out += _len_bytes(len(lit) - 15)
    out += lit
    return bytes(out)
