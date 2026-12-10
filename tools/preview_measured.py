"""Screen simulator using the positions MEASURED on the device (calibration photos) and the
firmware's own font + icons + sprites read from the image.  python preview_measured.py fw.bin out.png"""
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ui_preview as U  # noqa: E402
import menu_icons as M  # noqa: E402
from gpfont import read_font, GPRS_IN_FLASH, UI_FONT  # noqa: E402

# ---- measured layout (320x240) ----
TAB = {"video": dict(icon=(21, 11), chip=(12, 10), off=0xF21D0), "setup": dict(icon=(72, 11), chip=(62, 10), off=0xF09D0)}
TITLE_RIGHT, TITLE_Y = 308, 25   # re-measured: "Setup" cells 263-308
ROW_BAR, ROW_ICON, ROW_TEXT, ROW_PITCH = (13, 51), (19, 54), (55, 60), 40
SUB_BOX, SUB_BAR, SUB_TEXT_CX, SUB_TEXT_Y, SUB_PITCH = (56, 46), (76, 51), 184, 56, 39
FOOT_Y = 207
FOOT = [(M.MODE_ICON_AT, 64, 9), (0xE11D0, 32, 142), (0xE09D0, 32, 168), (0xDF1D0, 32, 215)]
PAGE_RIGHT, PAGE_Y = 303, 212
WHITE, SEL = (243, 245, 249), (40, 90, 210)


class Text:
    def __init__(self, fw_bytes):
        self.g = read_font(fw_bytes[GPRS_IN_FLASH:GPRS_IN_FLASH + 0x32800], UI_FONT)

    def width(self, s):
        return sum(self.g[ord(c) - 32]["w"] for c in s)

    def draw(self, img, x, y, s, col):
        px = img.load()
        for c in s:
            g = self.g[ord(c) - 32]
            for yy, r in enumerate(g["rows"]):
                for xx in range(g["w"]):
                    if r >> (15 - xx) & 1 and 0 <= x + xx < 320 and 0 <= y + yy < 240:
                        px[x + xx, y + yy] = col
            x += g["w"]


def menu(fw, T, tab, title, items, sel, page):
    s = U.live_image()
    U.paste(s, fw.sprites["BACKGROUND"], (0, 0))
    for name, t in TAB.items():
        if name == tab:
            U.paste(s, fw.sprites["TOPBAR"], t["chip"])
        U.paste(s, fw.icon(t["off"]), t["icon"])
    T.draw(s, TITLE_RIGHT - T.width(title), TITLE_Y, title, WHITE)
    for i, (name, off) in enumerate(items):
        dy = i * ROW_PITCH
        if i == sel:
            U.paste(s, fw.sprites["SELECTBAR_LONG"], (ROW_BAR[0], ROW_BAR[1] + dy))
        U.paste(s, fw.icon(off, selected=(i == sel)), (ROW_ICON[0], ROW_ICON[1] + dy))
        T.draw(s, ROW_TEXT[0], ROW_TEXT[1] + dy, name, SEL if i == sel else WHITE)
    for off, w, x in FOOT:
        U.paste(s, fw.icon(off, w), (x, FOOT_Y))
    T.draw(s, PAGE_RIGHT - T.width(page), PAGE_Y, page, WHITE)
    return s


def sub(fw, T, base, options, sel):
    s = base.copy()
    U.paste(s, fw.sprites["SELECTBOX_SUB"], SUB_BOX)
    for i, o in enumerate(options):
        if i == sel:
            U.paste(s, fw.sprites["SELECTBAR_MIDD"], (SUB_BAR[0], SUB_BAR[1] + i * SUB_PITCH))
        T.draw(s, SUB_TEXT_CX - T.width(o) // 2, SUB_TEXT_Y + i * SUB_PITCH, o, SEL if i == sel else WHITE)
    return s


def main(path, out):
    fw = U.FW(path)
    T = Text(open(path, "rb").read())
    V = [("Resolution", 0xF01D0), ("Exposure Compensation", 0xEF1D0), ("Date Tag", 0xEE1D0)]
    S1 = [("Date/Time", 0xE79D0), ("Automatic shut-down", 0xE71D0), ("Screen Protection", 0xE69D0),
          ("Language Settings", 0xE51D0)]
    S2 = [("Light Source Frequency", 0xE41D0), ("Line Assist", 0xE91D0), ("Formatting", 0xE39D0),
          ("Default Setting", 0xE31D0)]
    a = menu(fw, T, "video", "Video", V, 0, "1/1")
    b = menu(fw, T, "setup", "Setup", S1, 1, "1/3")
    c = sub(fw, T, menu(fw, T, "setup", "Setup", S2, 0, "2/3"), ["50Hz", "60Hz"], 0)
    d = sub(fw, T, menu(fw, T, "video", "Video", V, 0, "1/1"), ["1080FHD 1920X1080", "720P 1280X720", "VGA 640X480"], 1)
    Z, P = 3, 16
    sheet = Image.new("RGB", (2 * 320 * Z + 3 * P, 2 * 240 * Z + 3 * P), (244, 245, 248))
    for k, im in enumerate((a, b, c, d)):
        sheet.paste(im.resize((320 * Z, 240 * Z), Image.NEAREST), (P + (k % 2) * (320 * Z + P), P + (k // 2) * (240 * Z + P)))
    sheet.save(out)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
