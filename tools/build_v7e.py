"""v7c = v7 + header card with EQUAL gaps (4 px) to the panel's top and sides, footer band with a flat
top (only the panel's 2 bottom corners rounded). To keep text centred in the taller header the font
moves up 1 more row (Y_OFF -1) and everything that follows the text moves with it:
  title caps centre 30.5  <- header card y 10-49 (centre 29.5), tab chip outline y 19-40, tab glyphs centre 29.5
  row text centre 65.5    <- LONG pill rows 0-30 (51-81)          sub option centre 61 <- MIDD pill rows 0-21
  page number centre 217.5 <- footer band y 201-234, footer glyphs up 5 rows
python build_v7c.py FW_v6_tight_full.bin FW_v7c_full.bin"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw
import menu_icons as M
import build_v7 as V
import theme_openscope as T
from gpres import KNOWN_DIMS, SD_IMAGE_END, replace_sprite
TS = T.SS
M.TAB_CENTRE = 19.0   # glyph centre screen 29 = chip centre
V.FOOT_UP = 5
PANEL = (0, 6, 320, 235)   # full width; top/bottom 6 px of live image kept like stock


def background():
    w, h = KNOWN_DIMS["BACKGROUND"]
    img, d = T.canvas(w, h, T.D_BG)
    # The firmware right-aligns the title so its last letter ends at x~306 (re-measured on the
    # calibration photo). To leave room after it, the panel now spans the full screen width.
    T.rrect(d, (4, 10, 316, 50), 10, T.D_CARD)               # 4 px from panel top AND sides
    d.rectangle([0, 201 * TS, 320 * TS, 235 * TS], fill=T.D_CARD)   # flat-top footer
    mask = Image.new("L", (w * TS, h * TS), 0)
    T.rrect(ImageDraw.Draw(mask), PANEL, T.PANEL_R, 255)
    return T.keyed(img, mask, w, h)


def tab_chip():
    w, h = KNOWN_DIMS["TOPBAR"]
    box = (3, 7, 48, 32)                                      # screen y 17-41: the sprite ends at 41
    img, d = T.canvas(w, h, T.ACCENT)
    T.rrect(d, box, 8, T.D_ACCENT_TINT, outline=T.ACCENT, width=2)
    mask = Image.new("L", (w * TS, h * TS), 0)
    T.rrect(ImageDraw.Draw(mask), box, 8, 255)
    return T.keyed(img, mask, w, h)


def pill_long():
    w, h = KNOWN_DIMS["SELECTBAR_LONG"]
    box = (0, 0, w, 31)
    img, d = T.canvas(w, h, T.ACCENT)
    T.rrect(d, box, 8, T.ACCENT)
    mask = Image.new("L", (w * TS, h * TS), 0)
    T.rrect(ImageDraw.Draw(mask), box, 8, 255)
    return T.keyed(img, mask, w, h)


def pill_midd():
    w, h = KNOWN_DIMS["SELECTBAR_MIDD"]
    img, d = T.canvas(w, h, T.D_CARD)
    T.rrect(d, (0, 0, w, 22), 8, T.ACCENT)
    return T.done(img, w, h)


def build(src, dst):
    tmp = dst + ".icons"
    V.build_icons(src, tmp, tmp + ".sd")
    data = open(tmp, "rb").read()
    for name, img in {"BACKGROUND": background(), "TOPBAR": tab_chip(),
                      "SELECTBAR_LONG": pill_long(), "SELECTBAR_MIDD": pill_midd()}.items():
        data, n, slot = replace_sprite(data, name, img)
        print(f"{name:16s} {n:5d}/{slot}")
    open(tmp, "wb").write(data)
    os.replace(tmp, dst)            # stock UI font kept (the Spleen bitmap font is no longer used)
    open(dst.replace("_full.bin", "_gp_cardvr_upgrade.bin"), "wb").write(open(dst, "rb").read()[:SD_IMAGE_END])
    os.remove(tmp + ".sd")


if __name__ == "__main__":
    build(sys.argv[1], sys.argv[2])
