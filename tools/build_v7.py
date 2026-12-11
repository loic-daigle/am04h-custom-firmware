#!/usr/bin/env python3
"""build_v7.py - layout fixed from on-device calibration photos (CALIB firmware, 2026-12-09).

Measured on the device (320x240 UI coordinates):
  title text      cell top y=25 (stock caps 30-39)       TOPBAR sprite  x=12 (video) / 62 (setup), y=10
  menu row i      SELECTBAR_LONG at (13, 51+40i)          item icon      (19, 54+40i), text cell (55, 60+40i)
  sub-menu        SELECTBOX_SUB at (56, 46)               SELECTBAR_MIDD (76, 51+39i), option caps centre 65+39i
  footer          icons block y~207 (glyph centre ~222)   page number caps centre ~221.5
Design for v7 (font moved up 3 rows, Y_OFF 0):
  title caps 27-36 (centre 31.5)  -> title card y 17-46, tab chip outline y 21-41
  row text centre 66.5            -> pill rows 0-31 of SELECTBAR_LONG (51-82), icon tile 26x26 at block rows 0-25
  sub option centre 62            -> MIDD pill rows 0-23 (51-74), rest = sub-box colour (no black corners)
  page number centre 218.5        -> footer glyphs up 4 rows, footer band y 203-234
python build_v7.py FW_v6_tight_full.bin FW_v7_full.bin
"""
import os
import struct
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import menu_icons as M  # noqa: E402
import theme_openscope as T  # noqa: E402
from build_v4 import build as build_icons  # noqa: E402
from gpres import KNOWN_DIMS, SD_IMAGE_END, replace_sprite  # noqa: E402

SS = M.SS

# ---------------------------------------------------------------- icons
TILE = (2, 0, 28, 26)            # new tile box in block px: 26x26, centre (15, 13)
_old_block = M.Glyph.block


def _tile_flag(self):
    self._menu = True


def _block(self, white_only=False):
    if getattr(self, "_menu", False):
        k = 26 / 30
        cxo, cyo = 16 * SS, 16 * SS
        cxn, cyn = 15 * SS, 13 * SS
        # output (u,v) -> input ((u-cxn)/k + cxo, (v-cyn)/k + cyo)
        a = (1 / k, 0, cxo - cxn / k, 0, 1 / k, cyo - cyn / k)
        self.white = self.white.transform(self.white.size, Image.AFFINE, a, Image.BILINEAR)
        self.black = Image.new("L", self.white.size, 0)
        ImageDraw.Draw(self.black).rounded_rectangle(
            [TILE[0] * SS, TILE[1] * SS, TILE[2] * SS - 1, TILE[3] * SS - 1], radius=7 * SS, fill=255)
        self._menu = False
    return _old_block(self, white_only)


M.Glyph.tile = _tile_flag
M.Glyph.block = _block


def _shift_up(raw, rows, w):
    n = w * 2
    assert all(v == 0x8C71 for v in struct.unpack_from("<%dH" % (w * rows), raw, 0)), "ink in rows to drop"
    return raw[rows * n:] + struct.pack("<H", 0x8C71) * (w * rows)


FOOT_UP = 4
_old_build_all = M.build_all


def build_all():
    out = _old_build_all()
    for off, name in M.FOOTER_ICONS.items():
        if name in ("key_ok", "arrow_up", "arrow_down"):
            out[off] = _shift_up(out[off], FOOT_UP, 32)
    out[M.MODE_ICON_AT] = _shift_up(out[M.MODE_ICON_AT], FOOT_UP, 64)
    return out


M.build_all = build_all

# ---------------------------------------------------------------- sprites
TS = T.SS   # sprite supersampling (theme), not the icon one
KEY = T.KEY
D_BG, D_CARD, D_TRACK, ACCENT, TINT = T.D_BG, T.D_CARD, T.D_TRACK, T.ACCENT, T.D_ACCENT_TINT
rrect, canvas, keyed = T.rrect, T.canvas, T.keyed


def background():
    w, h = KNOWN_DIMS["BACKGROUND"]
    img, d = canvas(w, h, D_BG)
    rrect(d, (10, 17, 310, 47), 10, D_CARD)                 # title card, centre 31.5 = title caps centre
    rrect(d, (6, 203, 314, 234), 10, D_CARD)                # footer band, centre 218.5 = page number centre
    d.rectangle([6 * TS, 215 * TS, 314 * TS, 234 * TS], fill=D_CARD)
    mask = Image.new("L", (w * TS, h * TS), 0)
    rrect(ImageDraw.Draw(mask), T.PANEL, T.PANEL_R, 255)
    return keyed(img, mask, w, h)


def tab_chip():
    # sprite at y=10; outline rows 11-31 -> screen 21-41 (centre 31, title caps centre 31.5).
    # cols 3-47: compromise between video tab (chip x12, icon x~21) and setup tab (chip x62, icon x~72).
    w, h = KNOWN_DIMS["TOPBAR"]
    box = (3, 11, 48, 32)
    img, d = canvas(w, h, ACCENT)
    rrect(d, box, 8, TINT, outline=ACCENT, width=2)
    mask = Image.new("L", (w * TS, h * TS), 0)
    rrect(ImageDraw.Draw(mask), box, 8, 255)
    return keyed(img, mask, w, h)


def select_long():
    # sprite (13, 51+40i), 296x40: pill rows 0-31 (centre 66.5 = row text centre); rest transparent
    # (stock SELECTBAR_LONG itself uses the transparent key in its corners).
    w, h = KNOWN_DIMS["SELECTBAR_LONG"]
    box = (0, 0, w, 32)
    img, d = canvas(w, h, ACCENT)
    rrect(d, box, 8, ACCENT)
    mask = Image.new("L", (w * TS, h * TS), 0)
    rrect(ImageDraw.Draw(mask), box, 8, 255)
    return keyed(img, mask, w, h)


def select_midd():
    # sprite (76, 51+39i) inside the sub box: pill rows 0-23 (centre 62.5); outside = sub-box colour
    w, h = KNOWN_DIMS["SELECTBAR_MIDD"]
    img, d = canvas(w, h, D_CARD)
    rrect(d, (0, 0, w, 24), 8, ACCENT)
    return T.done(img, w, h)


def build(src, dst):
    tmp = dst + ".icons"
    build_icons(src, tmp, tmp + ".sd")
    data = open(tmp, "rb").read()
    for name, img in {"BACKGROUND": background(), "TOPBAR": tab_chip(),
                      "SELECTBAR_LONG": select_long(), "SELECTBAR_MIDD": select_midd()}.items():
        img.save(os.path.join(os.path.dirname(dst) or ".", f"v7_{name}.png"))
        data, n, slot = replace_sprite(data, name, img)
        print(f"{name:16s} {n:5d}/{slot}")
    open(tmp, "wb").write(data)
    os.replace(tmp, dst)            # stock UI font kept (the Spleen bitmap font is no longer used)
    full = open(dst, "rb").read()
    open(dst.replace("_full.bin", "_gp_cardvr_upgrade.bin"), "wb").write(full[:SD_IMAGE_END])
    os.remove(tmp + ".sd")


if __name__ == "__main__":
    build(sys.argv[1], sys.argv[2])
