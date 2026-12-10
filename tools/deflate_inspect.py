#!/usr/bin/env python3
"""Minimal raw-deflate parser that reports block structure and match statistics."""
import sys


class Bits:
    def __init__(self, data, pos=0):
        self.d, self.p, self.b, self.n = data, pos, 0, 0

    def get(self, k):
        while self.n < k:
            self.b |= self.d[self.p] << self.n
            self.p += 1
            self.n += 8
        v = self.b & ((1 << k) - 1)
        self.b >>= k
        self.n -= k
        return v

    def align(self):
        self.b = 0
        self.n = 0

    def bitpos(self):
        return self.p * 8 - self.n


def build(lengths):
    codes = {}
    maxl = max(lengths) if lengths else 0
    bl = [0] * (maxl + 1)
    for l in lengths:
        if l:
            bl[l] += 1
    code = 0
    nxt = [0] * (maxl + 2)
    for b in range(1, maxl + 1):
        code = (code + bl[b - 1]) << 1
        nxt[b] = code
    for sym, l in enumerate(lengths):
        if l:
            codes[(l, nxt[l])] = sym
            nxt[l] += 1
    return codes, maxl


def decode(bs, table):
    codes, maxl = table
    code = 0
    for l in range(1, maxl + 1):
        code = (code << 1) | bs.get(1)
        if (l, code) in codes:
            return codes[(l, code)]
    raise ValueError("bad code")


LBASE = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258]
LEXT = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0]
DBASE = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073,
         4097, 6145, 8193, 12289, 16385, 24577]
DEXT = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13]


def inspect(data, start=0, limit_blocks=None):
    bs = Bits(data, start)
    out_len = 0
    blocks = []
    maxdist = 0
    maxlen = 0
    fixed = build([8] * 144 + [9] * 112 + [7] * 24 + [8] * 8), build([5] * 30)
    while True:
        bstart_bits = bs.bitpos()
        bstart_out = out_len
        final = bs.get(1)
        btype = bs.get(2)
        if btype == 0:
            bs.align()
            ln = bs.d[bs.p] | (bs.d[bs.p + 1] << 8)
            bs.p += 4 + ln
            out_len += ln
        else:
            if btype == 1:
                lt, dt = fixed
            else:
                hlit = bs.get(5) + 257
                hdist = bs.get(5) + 1
                hclen = bs.get(4) + 4
                order = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15]
                cl = [0] * 19
                for i in range(hclen):
                    cl[order[i]] = bs.get(3)
                ct = build(cl)
                lens = []
                while len(lens) < hlit + hdist:
                    s = decode(bs, ct)
                    if s < 16:
                        lens.append(s)
                    elif s == 16:
                        lens += [lens[-1]] * (3 + bs.get(2))
                    elif s == 17:
                        lens += [0] * (3 + bs.get(3))
                    else:
                        lens += [0] * (11 + bs.get(7))
                lt, dt = build(lens[:hlit]), build(lens[hlit:])
            while True:
                s = decode(bs, lt)
                if s < 256:
                    out_len += 1
                elif s == 256:
                    break
                else:
                    i = s - 257
                    L = LBASE[i] + bs.get(LEXT[i])
                    ds = decode(bs, dt)
                    D = DBASE[ds] + bs.get(DEXT[ds])
                    maxdist = max(maxdist, D)
                    maxlen = max(maxlen, L)
                    out_len += L
        blocks.append((btype, bstart_out, out_len - bstart_out, bstart_bits // 8))
        if final or (limit_blocks and len(blocks) >= limit_blocks):
            break
    return blocks, maxdist, maxlen, out_len, bs.p


if __name__ == "__main__":
    data = open(sys.argv[1], "rb").read()
    start = int(sys.argv[2], 0)
    blocks, md, ml, ol, end = inspect(data, start)
    from collections import Counter
    print(f"blocks={len(blocks)} types={Counter(b[0] for b in blocks)} out={ol} maxdist={md} maxlen={ml} end=0x{end:X}")
    for b in blocks[:40]:
        print(f"  type{b[0]} out@{b[1]:7d} len{b[2]:6d} in@0x{b[3]:X}")
