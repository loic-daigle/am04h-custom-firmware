#!/usr/bin/env python3
"""ui_preview.py - simulate the AM04H screens from a firmware image, using its real sprites and icons.
Element positions were measured on photos of the device (320x240 UI coordinates)."""
import io
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gpres import find_pack, gpzp_decompress, parse_pack, split_name, KNOWN_DIMS  # noqa: E402
import menu_icons as M  # noqa: E402
import osd_icons as O  # noqa: E402

KEY = 0x8C71
def _font(paths, size):
    for p in paths:
        try:
            return ImageFont.truetype(p, size)
        except OSError:
            pass
    return ImageFont.load_default()


MONO = _font(["/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", "DejaVuSansMono-Bold.ttf", "consolab.ttf"], 12)
WHITE = (243, 245, 249)
SEL_TEXT = (40, 90, 210)          # selected item text is drawn in blue by the firmware (seen on photos)


def rgb565(v):
    return (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)


class FW:
    def __init__(self, path):
        self.d = open(path, "rb").read()
        self.code, _ = gpzp_decompress(self.d, 0x10200)
        self.sprites = {}
        for e in parse_pack(self.d, find_pack(self.d)):
            nm, ext = split_name(e["name"])
            if ext == "GPZP" and nm in KNOWN_DIMS:
                raw, _ = gpzp_decompress(self.d, e["start"])
                w, h = KNOWN_DIMS[nm]
                im = Image.new("RGBA", (w, h))
                im.putdata([(0, 0, 0, 0) if v == KEY else rgb565(v) + (255,)
                             for v in struct.unpack("<%dH" % (w * h), raw)])
                self.sprites[nm] = im
            if nm == "POWER_ON_LOGO":
                end = self.d.find(b"\xFF\xD9", e["start"]) + 2
                self.logo = Image.open(io.BytesIO(self.d[e["start"]:end])).convert("RGB")

    def icon(self, off, w=32, selected=False):
        px = struct.unpack_from("<%dH" % (w * 32), self.code, off)
        im = Image.new("RGBA", (w, 32))
        out = []
        for v in px:
            if v == KEY:
                out.append((0, 0, 0, 0))
            elif v == 0xFFFF and selected:
                out.append((40, 110, 255, 255))      # measured on device: selected row turns the WHITE glyph blue
            else:
                out.append(rgb565(v) + (255,))
        im.putdata(out)
        return im


def paste(dst, im, xy):
    dst.paste(im, xy, im if im.mode == "RGBA" else None)


def menu_screen(fw, tab, title, items, sel, page):
    s = live_image()
    paste(s, fw.sprites["BACKGROUND"], (0, 0))
    d = ImageDraw.Draw(s)
    tabs = [(20, 0xF21D0), (70, 0xF09D0)]          # video tab, setup tab
    for i, (x, off) in enumerate(tabs):
        if i == tab:
            paste(s, fw.sprites["TOPBAR"], (x - 8, 8))
        paste(s, fw.icon(off), (x, 8))
    d.text((300, 26), title, font=MONO, fill=WHITE, anchor="ra")
    for i, (name, icon_off) in enumerate(items):
        y = 48 + i * 40
        if i == sel:
            paste(s, fw.sprites["SELECTBAR_LONG"], (12, y))
        paste(s, fw.icon(icon_off, selected=(i == sel)), (16, y + 4))
        d.text((56, y + 13), name, font=MONO, fill=SEL_TEXT if i == sel else WHITE)
    paste(s, fw.icon(M.MODE_ICON_AT, 64), (10, 205))
    paste(s, fw.icon(0xE11D0), (146, 205))         # up
    paste(s, fw.icon(0xE09D0), (166, 205))         # down
    paste(s, fw.icon(0xDF1D0), (212, 205))         # OK
    d.text((302, 214), page, font=MONO, fill=WHITE, anchor="ra")
    return s


def sub_screen(fw, base, title, options, sel):
    s = base.copy()
    d = ImageDraw.Draw(s)
    paste(s, fw.sprites["SELECTBOX_SUB"], (32, 60))
    d.text((160, 70), title, font=MONO, fill=WHITE, anchor="ma")
    for i, o in enumerate(options):
        y = 92 + i * 34
        if i == sel:
            paste(s, fw.sprites["SELECTBAR_MIDD"], (52, y))
        d.text((160, y + 9), o, font=MONO, fill=SEL_TEXT if i == sel else WHITE, anchor="ma")
    return s


def live_image():
    # stand-in for the live microscope image: blurred PCB-like pattern
    import random
    random.seed(3)
    img = Image.new("RGB", (320, 240), (32, 92, 60))
    d = ImageDraw.Draw(img)
    for _ in range(60):
        x, y = random.randint(0, 320), random.randint(0, 240)
        d.rectangle([x, y, x + random.randint(8, 40), y + random.randint(3, 10)], fill=(196, 160, 90))
    for _ in range(25):
        x, y = random.randint(0, 320), random.randint(0, 240)
        d.ellipse([x, y, x + 10, y + 10], fill=(210, 210, 200))
    return img.filter(ImageFilter.GaussianBlur(1.2))


def camera_screen(fw, sd="ok", batt=3, mode=0xF21D0):
    img = live_image()
    d = ImageDraw.Draw(img)
    paste(img, fw.icon(mode), (8, 6))
    sd_off = {"ok": 0xDC1D0, "missing": 0xDB9D0, "locked": 0xDB1D0}[sd]
    batt_off = {3: 0xF41D0, 2: 0xF49D0, 1: 0xF51D0, 0: 0xF59D0, "chg": 0xF39D0}[batt]
    paste(img, fw.icon(sd_off), (244, 6))
    paste(img, fw.icon(batt_off), (280, 6))
    d.text((160, 222), "00:10:00", font=MONO, fill=WHITE, anchor="ma", stroke_width=1, stroke_fill=(0, 0, 0))
    return img


def build(fw_path, out_path):
    fw = FW(fw_path)
    V = [("Resolution", 0xF01D0), ("Exposure Compensation", 0xEF1D0), ("Date Tag", 0xEE1D0)]
    S1 = [("Date/Time", 0xE79D0), ("Automatic shut-down", 0xE71D0), ("Screen Protection", 0xE69D0),
          ("Language Settings", 0xE51D0)]
    S2 = [("Light Source Frequency", 0xE41D0), ("Line Assist", 0xE91D0), ("Formatting", 0xE39D0),
          ("Default Setting", 0xE31D0)]
    S3 = [("Version", 0xE29D0)]
    screens = [
        ("Video menu", menu_screen(fw, 0, "Video", V, 0, "1/1")),
        ("Setup 1/3", menu_screen(fw, 1, "Setup", S1, 0, "1/3")),
        ("Setup 2/3", menu_screen(fw, 1, "Setup", S2, 1, "2/3")),
        ("Setup 3/3", menu_screen(fw, 1, "Setup", S3, 0, "3/3")),
    ]
    screens.append(("Sub-menu (Resolution)", sub_screen(fw, screens[0][1], "Resolution", ["1080P", "720P", "VGA"], 0)))
    ins = screens[1][1].copy()
    paste(ins, fw.sprites["INSERTSDC"], (52, 48))
    ImageDraw.Draw(ins).text((160, 112), "Please insert SD card", font=MONO, fill=WHITE, anchor="ma")
    screens.append(("Insert SD message", ins))
    screens.append(("Camera view (video, SD ok, full)", camera_screen(fw, "ok", 3)))
    screens.append(("Camera view (no SD, charging)", camera_screen(fw, "missing", "chg", 0xF19D0)))
    logo = fw.logo.resize((427, 240))
    S = 2
    cols = 2
    cw, ch = 320 * S, 240 * S
    head = _font([os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "fonts", "Inter-Bold.otf")], 20)
    rows = (len(screens) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (cw + 30) + 30, rows * (ch + 50) + 50 + 240 * S + 60), (245, 245, 247))
    d = ImageDraw.Draw(sheet)
    for i, (name, im) in enumerate(screens):
        x = 30 + (i % cols) * (cw + 30)
        y = 20 + (i // cols) * (ch + 50)
        d.text((x, y), name, font=head, fill=(20, 20, 24))
        sheet.paste(im.resize((cw, ch), Image.NEAREST), (x, y + 30))
    y = 20 + rows * (ch + 50)
    d.text((30, y), "Boot logo (as stretched on the 1024x600 panel)", font=head, fill=(20, 20, 24))
    sheet.paste(logo.resize((427 * S, 240 * S)), (30, y + 30))
    sheet.save(out_path)
    return sheet.size


if __name__ == "__main__":
    print(build(sys.argv[1], sys.argv[2]))
