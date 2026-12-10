"""Put Spleen 8x16 into the English UI font slot. Table (w/h/bpr/offsets) untouched; only glyph bits change.
python build_font.py in.bin out.bin"""
import sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gpfont import *

SPLEEN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "fonts", "spleen-8x16.bdf")
Y_OFF = 3          # Spleen row 0 -> cell row 3 (caps rows 5-14, centred like stock caps 3-15)


def build(src, dst, width=None):
    full = bytearray(open(src, "rb").read())
    pak = bytes(full[GPRS_IN_FLASH:GPRS_IN_FLASH + 0x32800])
    assert pak[:4] == b"GPRS"
    stock = read_font(pak, UI_FONT)
    assert write_font(stock, UI_FONT_SIZE) == pak[UI_FONT:UI_FONT + UI_FONT_SIZE], "round-trip failed"
    bdf, _ = load_bdf(SPLEEN)
    # horizontal: centre Spleen ink on the stock ink centre (stock letters use cell x 1-8)
    def xs(rows, bits):
        return [x for r in rows for x in range(bits) if r >> (bits - 1 - x) & 1]
    st = [x for g in stock[33:95] for x in xs(g["rows"], 16)]
    sp = [x for c in range(33, 127) for x in xs(bdf[c][4], 8)]
    x_off = round(sum(st) / len(st) - sum(sp) / len(sp)) if width is None else 0
    new = []
    for i, g in enumerate(stock):
        c = 32 + i
        g = dict(g)
        if c in bdf and c != 127:
            if width is not None:
                assert 9 <= width <= 16      # keeps bytes-per-row = 2 consistent with the width
                g["w"] = width
            w, h, xo, yo, rows, nb = bdf[c]
            assert nb == 1 and h == 16
            cell = [0] * g["h"]
            for y, r in enumerate(rows):
                if r:
                    yy = y + Y_OFF
                    assert 0 <= yy < g["h"], (c, y)
                    v = (r << (16 - 8)) >> x_off       # 8-bit row into the 16-bit cell row
                    assert v >> (16 - g["w"]) << (16 - g["w"]) == v, ("past cell width", c)
                    assert (r << 8 >> x_off) == v and x_off >= 0
                    cell[yy] = v
            g["rows"] = cell
        new.append(g)
    blob = write_font(new, UI_FONT_SIZE)
    for i in range(N_GLYPHS):                 # only the width byte may differ in the table
        t0, t1 = pak[UI_FONT + i * 8:UI_FONT + i * 8 + 8], blob[i * 8:i * 8 + 8]
        assert t0[1:] == t1[1:] and (width is not None or t0 == t1), "table changed"
    a = GPRS_IN_FLASH + UI_FONT
    full[a:a + UI_FONT_SIZE] = blob
    # every changed byte must be inside the UI font bitmaps
    old = open(src, "rb").read()
    diff = [i for i in range(len(old)) if old[i] != full[i]]
    assert all(a <= i < a + UI_FONT_SIZE for i in diff), "change outside font"
    assert width is not None or all(i >= a + N_GLYPHS * 8 for i in diff), "table touched"
    open(dst, "wb").write(full)
    print(f"x_off {x_off}, {len(diff)} bytes changed, all in 0x{a + N_GLYPHS*8:X}-0x{a + UI_FONT_SIZE:X}")


if __name__ == "__main__":
    build(sys.argv[1], sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else None)
