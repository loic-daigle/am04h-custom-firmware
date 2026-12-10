"""gpfont.py - decode/encode the GPRS.pak bitmap fonts of the AM04H/DM9H firmware.

Font block: N entries of 8 bytes <B w, B h, B bytes_per_row, B 0, u32 offset (from block start)>,
then glyph bitmaps, rows MSB-first, `bytes_per_row` bytes each. English UI font = 96 glyphs
(ASCII 0x20-0x7F), 11x19, 2 bytes/row, at GPRS.pak+0x164C6 (descriptor table at +0x322E2).
"""
import struct

GPRS_IN_FLASH = 0x157800          # GPRS.pak start in the 2 MB flash image
UI_FONT = 0x164C6                 # English UI font block, relative to GPRS.pak
UI_FONT_SIZE = 0x1140
N_GLYPHS = 96


def read_font(pak, base, n=N_GLYPHS):
    glyphs = []
    for i in range(n):
        w, h, bpr, z, off = struct.unpack_from("<BBBBI", pak, base + i * 8)
        rows = [int.from_bytes(pak[base + off + y * bpr: base + off + (y + 1) * bpr], "big") for y in range(h)]
        glyphs.append({"w": w, "h": h, "bpr": bpr, "z": z, "off": off, "rows": rows})
    return glyphs


def write_font(glyphs, size):
    """Re-encode with the SAME table (w/h/bpr/offsets) - only bitmap bits come from `rows`."""
    out = bytearray(size)
    for i, g in enumerate(glyphs):
        struct.pack_into("<BBBBI", out, i * 8, g["w"], g["h"], g["bpr"], g["z"], g["off"])
        for y, r in enumerate(g["rows"]):
            assert r < (1 << (8 * g["bpr"])), "row overflow"
            out[g["off"] + y * g["bpr"]: g["off"] + (y + 1) * g["bpr"]] = r.to_bytes(g["bpr"], "big")
    return bytes(out)


def load_bdf(path):
    """{codepoint: (bbx_w, bbx_h, xoff, yoff, [row ints, MSB = leftmost])} + ascent."""
    glyphs, ascent, cur = {}, None, None
    lines = open(path, encoding="latin-1").read().splitlines()
    i = 0
    while i < len(lines):
        t = lines[i].split()
        if not t:
            i += 1
            continue
        if t[0] == "FONT_ASCENT":
            ascent = int(t[1])
        elif t[0] == "ENCODING":
            cur = {"enc": int(t[1])}
        elif t[0] == "BBX":
            cur["bbx"] = tuple(map(int, t[1:5]))
        elif t[0] == "BITMAP":
            w, h, xo, yo = cur["bbx"]
            nb = (w + 7) // 8
            rows = []
            for k in range(h):
                v = int(lines[i + 1 + k], 16)
                rows.append(v << (8 * ((len(lines[i + 1 + k]) // 2) - nb)) >> 0 if False else v)
            # normalise each row to exactly nb*8 bits, MSB = leftmost pixel
            hexlen = len(lines[i + 1]) if h else 2 * nb
            rows = [int(lines[i + 1 + k], 16) >> (4 * hexlen - 8 * nb) for k in range(h)]
            glyphs[cur["enc"]] = (w, h, xo, yo, rows, nb)
            i += h
        i += 1
    return glyphs, ascent
