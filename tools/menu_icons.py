#!/usr/bin/env python3
"""
menu_icons.py - OpenScope/Lucide-style icons for the AM04H menus, tabs and camera view.

Hard rule found on the stock firmware: menu icons use ONLY three RGB565 values
    0xFFFF white (glyph), 0x0000 black (tile / outline), 0x8C71 transparent.
When an item is selected the firmware recolours black -> blue, so the black tile becomes
the blue "selected" tile. Any other colour would break that highlight.

Battery and SD icons are camera-view only and may use colour (green/amber/red).
"""
import math
import os
import struct
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

W = H = 32
SS = 8
WHITE565, BLACK565, KEY = 0xFFFF, 0x0000, 0x8C71

# Offsets of 32x32 icons inside the decompressed main code.
# Verified on stock framed icons (black row, 30 white-frame rows, black row): every icon starts
# 0x40 bytes (one 32-px row) BEFORE the first grid I used. Writing at the old grid put the previous
# icon's last row on top of ours (black line) and shifted everything 1 px down.
SHIFT = -0x40
MENU_ICONS = {o + SHIFT: n for o, n in {
    0xF0210: "resolution", 0xEF210: "exposure", 0xEE210: "date_tag", 0xE7A10: "date_time",
    0xE7210: "auto_off", 0xE6A10: "screen_protect", 0xE5210: "language", 0xE4210: "light_freq",
    0xE9210: "line_assist", 0xE3A10: "format", 0xE3210: "default", 0xE2A10: "version",
    # playback / photo menus (stock icons found by tracing the emulator)
    0xE8210: "protect", 0xE8A10: "delete", 0xEA210: "iso", 0xEB210: "sharpness",
    0xEBA10: "quality", 0xEC210: "burst",
}.items()}
TAB_ICONS = {o + SHIFT: n for o, n in {0xF0A10: "setup_tab", 0xF1A10: "camera_photo", 0xF2210: "camera_video"}.items()}
FOOTER_ICONS = {o + SHIFT: n for o, n in {
    0xDF210: "key_ok", 0xDFA10: "arrow_right", 0xE0210: "arrow_left", 0xE0A10: "arrow_down", 0xE1210: "arrow_up",
}.items()}
MODE_ICON_AT = 0xE1A10 + SHIFT          # 64x32 "MODE + back arrow" (spans two 32x32 slots)
CAMERA_ICONS = {}                         # kept for compatibility


class Glyph:
    """Two 1-bit layers at SS x resolution: 'white' (glyph) and 'black' (tile or outline)."""

    def __init__(self):
        self.white = Image.new("L", (W * SS, H * SS), 0)
        self.black = Image.new("L", (W * SS, H * SS), 0)
        self.dw = ImageDraw.Draw(self.white)
        self.db = ImageDraw.Draw(self.black)

    @staticmethod
    def s(v):
        return v * SS

    # --- primitives on the white layer -------------------------------------------------
    def line(self, pts, w=2.0, d=None):
        d = d or self.dw
        p = [(self.s(x), self.s(y)) for x, y in pts]
        ww = int(self.s(w))
        d.line(p, fill=255, width=ww, joint="curve")
        for x, y in p:
            r = ww / 2
            d.ellipse([x - r, y - r, x + r, y + r], fill=255)

    def rrect(self, box, r, w=2.0, fill=False, d=None):
        d = d or self.dw
        x0, y0, x1, y1 = [self.s(v) for v in box]
        if fill:
            d.rounded_rectangle([x0, y0, x1, y1], radius=self.s(r), fill=255)
        else:
            d.rounded_rectangle([x0, y0, x1, y1], radius=self.s(r), outline=255, width=int(self.s(w)))

    def circle(self, c, r, w=2.0, fill=False, d=None):
        d = d or self.dw
        cx, cy = c
        box = [self.s(cx - r), self.s(cy - r), self.s(cx + r), self.s(cy + r)]
        if fill:
            d.ellipse(box, fill=255)
        else:
            d.ellipse(box, outline=255, width=int(self.s(w)))

    def arc(self, c, r, a0, a1, w=2.0):
        cx, cy = c
        box = [self.s(cx - r), self.s(cy - r), self.s(cx + r), self.s(cy + r)]
        self.dw.arc(box, a0, a1, fill=255, width=int(self.s(w)))
        for a in (a0, a1):  # round caps
            x = cx + (r - w / 2) * math.cos(math.radians(a))
            y = cy + (r - w / 2) * math.sin(math.radians(a))
            rr = self.s(w) / 2
            self.dw.ellipse([self.s(x) - rr, self.s(y) - rr, self.s(x) + rr, self.s(y) + rr], fill=255)

    def poly(self, pts, fill=True):
        self.dw.polygon([(self.s(x), self.s(y)) for x, y in pts], fill=255 if fill else None,
                        outline=None if fill else 255)

    def erase(self, shape, *a, **k):
        """Draw `shape` in black on the white layer (cut-outs)."""
        d = ImageDraw.Draw(self.white)
        if shape == "circle":
            cx, cy, r = a
            d.ellipse([self.s(cx - r), self.s(cy - r), self.s(cx + r), self.s(cy + r)], fill=0)
        elif shape == "rect":
            x0, y0, x1, y1 = a
            d.rectangle([self.s(x0), self.s(y0), self.s(x1), self.s(y1)], fill=0)

    # --- backgrounds ---------------------------------------------------------------------
    def tile(self):
        # rounded square, OpenScope icon tile; black -> turns blue when the item is selected
        self.db.rounded_rectangle([self.s(1), self.s(1), self.s(31) - 1, self.s(31) - 1], radius=self.s(8), fill=255)

    def outline_from_white(self, grow=1):
        # 1 px black outline around the white glyph so it reads over the live image
        from PIL import ImageFilter
        self.black = self.white.filter(ImageFilter.MaxFilter(2 * grow * SS + 1))

    # --- output --------------------------------------------------------------------------
    def block(self, white_only=False):
        w = self.white.resize((W, H), Image.BOX)
        b = self.black.resize((W, H), Image.BOX)
        out = bytearray()
        for wv, bv in zip(w.getdata(), b.getdata()):
            if wv >= 128:
                v = WHITE565
            elif not white_only and (bv >= 128 or wv >= 64):
                v = BLACK565
            else:
                v = KEY
            out += struct.pack("<H", v)
        return bytes(out)


# ------------------------------------------------------------------ menu glyphs (Lucide-like)
C = 16  # centre


def g_resolution(g):   # Lucide "scan" corners + inner frame
    for (x, y, dx, dy) in ((8, 8, 1, 1), (24, 8, -1, 1), (8, 24, 1, -1), (24, 24, -1, -1)):
        g.line([(x, y + 4 * dy), (x, y), (x + 4 * dx, y)])
    g.rrect((12, 13, 20, 19), 1.5, 2)


def g_exposure(g):     # Lucide "contrast": circle, right half filled (exposure)
    g.circle((C, C), 8, 2)
    g.dw.pieslice([g.s(C - 7), g.s(C - 7), g.s(C + 7), g.s(C + 7)], 270, 450, fill=255)


def g_date_tag(g):     # Lucide "stamp"
    g.line([(12, 22), (20, 22)])
    g.rrect((8, 16, 24, 21), 1.5, 2)
    g.line([(14, 16), (14, 13), (12.5, 10.5)])
    g.line([(18, 16), (18, 13), (19.5, 10.5)])
    g.arc((C, 10), 3.6, 180, 360, 2)


def g_date_time(g):    # Lucide "clock"
    g.circle((C, C), 8, 2)
    g.line([(C, 11), (C, C), (19.5, 18)])


def g_auto_off(g):     # Lucide "power"
    g.arc((C, 17), 7.5, 305, 595, 2)   # open at the top
    g.line([(C, 8), (C, 15)])


def g_screen_protect(g):  # Lucide "moon"
    g.circle((15, 17), 7.5, fill=True)
    g.erase("circle", 19.5, 12.5, 6)


def g_language(g):     # Lucide "globe"
    g.circle((C, C), 8, 2)
    g.line([(8.5, C), (23.5, C)], 1.8)
    g.dw.ellipse([g.s(12.5), g.s(8), g.s(19.5), g.s(24)], outline=255, width=int(g.s(1.8)))


def g_light_freq(g):   # Lucide "audio-waveform" (flicker frequency)
    pts = []
    for i in range(41):
        x = 8 + i * 16 / 40
        pts.append((x, C - 5 * math.sin((x - 8) / 16 * 2 * math.pi * 1.5)))
    g.line(pts, 2)


def g_line_assist(g):  # guide lines: Lucide-style converging lane lines
    g.line([(9, 24), (13.5, 8)])
    g.line([(23, 24), (18.5, 8)])
    g.line([(C, 23), (C, 20)], 1.6)
    g.line([(C, 16), (C, 13.5)], 1.6)
    g.line([(C, 10), (C, 9)], 1.6)


def g_format(g):       # Lucide "eraser"-like: card with sweep line -> format
    g.poly([(10, 8), (19, 8), (23, 12), (23, 24), (10, 24)], fill=False)
    g.line([(10, 8), (19, 8), (23, 12), (23, 24), (10, 24), (10, 8)])
    g.line([(13, 19), (20, 19)], 1.8)
    g.line([(13, 15), (17, 15)], 1.8)


def g_default(g):      # Lucide "rotate-ccw" (reset to defaults)
    g.arc((C, C), 7.5, 200, 520, 2)
    g.poly([(7.2, 8.8), (12.8, 13.8), (7.2, 14.8)])


def g_version(g):      # Lucide "info"
    g.circle((C, C), 8.5, 2)
    g.line([(C, 15.5), (C, 20.5)], 2)
    g.circle((C, 11.2), 1.2, fill=True)


def g_setup(g):        # Lucide "settings" gear
    teeth = 8
    pts = []
    for i in range(teeth * 4):
        a = i / (teeth * 4) * 2 * math.pi
        r = 8.6 if (i % 4) in (0, 1) else 6.6
        pts.append((C + r * math.cos(a + 0.2), C + r * math.sin(a + 0.2)))
    g.poly(pts, fill=True)
    g.erase("circle", C, C, 3.2)


def g_protect(g):      # Lucide "key-round"
    g.circle((11.5, 20.5), 4, 2)
    g.line([(14.5, 17.5), (23, 9)])
    g.line([(19.5, 12.5), (22, 15)])
    g.line([(22, 10), (24.5, 12.5)])


def g_delete(g):       # Lucide "trash-2"
    g.line([(8, 11), (24, 11)])
    g.line([(13, 11), (13, 8.5), (19, 8.5), (19, 11)])
    g.line([(10, 11), (11, 24), (21, 24), (22, 11)])
    g.line([(14, 15), (14, 20)], 1.8)
    g.line([(18, 15), (18, 20)], 1.8)


def g_iso(g):          # "ISO" in a rounded frame
    g.rrect((6.5, 9.5, 25.5, 22.5), 3, 2)
    f = _font(8.5)
    g.dw.text((g.s(C), g.s(C + 0.3)), "ISO", font=f, fill=255, anchor="mm")


def g_sharpness(g):    # Lucide "sparkle"
    pts = []
    for i in range(8):                       # 4-point star, concave sides
        a = i / 8 * 2 * math.pi - math.pi / 2
        r = 8.8 if i % 2 == 0 else 2.6
        pts.append((C + r * math.cos(a), C + r * math.sin(a)))
    g.line(pts + [pts[0]], 2)


def g_quality(g):      # Lucide "image"
    g.rrect((7.5, 8.5, 24.5, 23.5), 2.5, 2)
    g.circle((12.5, 13.5), 1.8, fill=True)
    g.line([(8.5, 22), (15, 16), (19, 19.5), (24, 15)], 1.9)


def g_burst(g):        # Lucide "layers" (burst = stack of frames)
    g.line([(C, 7.5), (24.5, 12), (C, 16.5), (7.5, 12), (C, 7.5)], 1.9)
    g.line([(7.5, 16), (C, 20.5), (24.5, 16)], 1.9)
    g.line([(7.5, 20), (C, 24.5), (24.5, 20)], 1.9)


def g_usb_storage(g):  # Lucide "hard-drive"
    g.rrect((5.5, 9, 26.5, 23), 3, 2)
    g.line([(6.5, 17), (25.5, 17)])
    g.circle((10.5, 20), 1.2, fill=True)
    g.circle((14.5, 20), 1.2, fill=True)


def g_usb_camera(g):   # Lucide "webcam"
    g.circle((C, 13.5), 8, 2)
    g.circle((C, 13.5), 3, 2)
    g.line([(11, 21.5), (9.5, 26), (22.5, 26), (21, 21.5)])


def g_usb_charge(g):   # Lucide "battery-charging": battery + bolt
    g.line([(12, 10), (7.5, 10), (5.5, 12), (5.5, 21), (7.5, 23), (10, 23)])
    g.line([(19.5, 23), (23.5, 23), (25.5, 21), (25.5, 12), (23.5, 10), (21.5, 10)])
    g.line([(28.5, 14), (28.5, 19)])
    g.line([(17.5, 9), (13.5, 16.5), (18.5, 16.5), (14.5, 24)])


def g_crosshair(g):    # Lucide "crosshair"
    g.circle((C, C), 8, 2)
    for a, b in (((C, 5), (C, 10)), ((C, 22), (C, 27)), ((5, C), (10, C)), ((22, C), (27, C))):
        g.line([a, b])


def g_grid(g):         # Lucide "grid-3x3"
    g.rrect((6, 6, 26, 26), 3, 2)
    for v in (12.7, 19.3):
        g.line([(v, 7), (v, 25)])
        g.line([(7, v), (25, v)])


def g_status(g):       # Lucide "layers": stacked overlays (status icons)
    g.poly([(C, 6), (27, 11.5), (C, 17), (5, 11.5)], fill=False)
    g.line([(C, 6), (27, 11.5), (C, 17), (5, 11.5), (C, 6)])
    g.line([(5, 16.5), (C, 22), (27, 16.5)])
    g.line([(5, 21.5), (C, 27), (27, 21.5)])


def g_values(g):       # Lucide "list": rows with a value
    for y in (10, 16, 22):
        g.circle((7.5, y), 1.4, fill=True)
        g.line([(12, y), (25, y)])


def g_freeze(g):       # Lucide "snowflake"
    for a in (0, 60, 120):
        ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
        g.line([(C - 10 * ca, C - 10 * sa), (C + 10 * ca, C + 10 * sa)])
        for sgn in (1, -1):
            ex, ey = C + sgn * 7 * ca, C + sgn * 7 * sa
            for b in (a + 45, a - 45):
                cb, sb = math.cos(math.radians(b)), math.sin(math.radians(b))
                g.line([(ex, ey), (ex - sgn * 3.5 * cb, ey - sgn * 3.5 * sb)])


def g_scale(g):        # Lucide "ruler": ruler with ticks
    g.rrect((4, 10, 28, 22), 2, 2)
    for x, h in ((9, 4.5), (13, 3), (17, 4.5), (21, 3), (25, 4.5)):
        g.line([(x, 10), (x, 10 + h)])


def g_calibrate(g):    # calipers: two jaws on a beam, arrows between
    g.line([(5, 8), (27, 8)])
    g.line([(8, 8), (8, 25)])
    g.line([(24, 8), (24, 25)])
    g.line([(12, 17), (20, 17)])
    g.line([(14.5, 14.5), (12, 17), (14.5, 19.5)])
    g.line([(17.5, 14.5), (20, 17), (17.5, 19.5)])


def g_wb(g):           # white balance: Lucide "sun" (rays) with a half-filled centre
    g.circle((C, C), 5, 2)
    for k in range(8):
        a = math.radians(45 * k)
        g.line([(C + 8.5 * math.cos(a), C + 8.5 * math.sin(a)), (C + 11.5 * math.cos(a), C + 11.5 * math.sin(a))])


def g_lineassist(g):   # Line assist: the screen with one centred horizontal and vertical line
    g.rrect((4, 6, 28, 26), 3, 2)
    g.line([(16, 6), (16, 26)])
    g.line([(4, 16), (28, 16)])


def g_motion(g):       # Lucide "move": four arrows from the centre
    g.line([(16, 5), (16, 27)])
    g.line([(5, 16), (27, 16)])
    for a, b, c in (((12.5, 8.5), (16, 5), (19.5, 8.5)), ((12.5, 23.5), (16, 27), (19.5, 23.5)),
                    ((8.5, 12.5), (5, 16), (8.5, 19.5)), ((23.5, 12.5), (27, 16), (23.5, 19.5))):
        g.line([a, b, c])


def g_zoom(g):         # Lucide "zoom-in": magnifier with a plus
    g.circle((14, 14), 8.5, 2)
    g.line([(20.5, 20.5), (27, 27)])
    g.line([(14, 10), (14, 18)])
    g.line([(10, 14), (18, 14)])


def g_pcview(g):       # Lucide "monitor": the screen stays live in PC camera mode
    g.rrect((4, 5, 28, 21), 2.5)
    g.line([(C, 21), (C, 26)])
    g.line([(10.5, 27), (21.5, 27)])
    g.circle((C, 13), 3.5, 2)


def g_tools(g):        # Lucide "sliders-horizontal"
    for y, k in ((9, 20), (16, 11), (23, 17)):
        g.line([(5, y), (27, y)])
        g.circle((k, y), 3, fill=True)


MENU_GLYPHS = {
    "crosshair": g_crosshair, "grid": g_grid, "status": g_status, "values": g_values, "freeze": g_freeze,
    "scale": g_scale, "calibrate": g_calibrate, "wb": g_wb, "lineassist": g_lineassist, "motion": g_motion, "zoom": g_zoom, "uvc": g_usb_camera, "pcview": g_pcview, "tools": g_tools,
    "resolution": g_resolution, "exposure": g_exposure, "date_tag": g_date_tag, "date_time": g_date_time,
    "auto_off": g_auto_off, "screen_protect": g_screen_protect, "language": g_language,
    "light_freq": g_light_freq, "line_assist": g_line_assist, "format": g_format, "default": g_default,
    "version": g_version, "setup_tab": g_setup,
    "protect": g_protect, "delete": g_delete, "iso": g_iso, "sharpness": g_sharpness,
    "quality": g_quality, "burst": g_burst,
    "usb_storage": g_usb_storage, "usb_camera": g_usb_camera, "usb_charge": g_usb_charge,
}


def menu_icon(name):
    g = Glyph()
    MENU_GLYPHS[name](g)
    g.tile()
    return g.block()


# ------------------------------------------------------------------ tabs (white only, no black edge)
TAB_CENTRE = 21.0   # tab icons are drawn at screen y 8; the active-tab chip interior is centred on y 29


def _centre_on_chip(g):
    """Move the glyph so its bounding box is centred on block row TAB_CENTRE and column 16."""
    from PIL import ImageChops
    bb = g.white.getbbox()
    cy = (bb[1] + bb[3]) / 2 / SS
    cx = (bb[0] + bb[2]) / 2 / SS
    g.white = ImageChops.offset(g.white, int(round((16 - cx) * SS)), int(round((TAB_CENTRE - cy) * SS)))
    g.dw = ImageDraw.Draw(g.white)


def tab_setup():
    g = Glyph()
    g_setup(g)
    _centre_on_chip(g)
    return g.block(white_only=True)


def tab_playback():
    g = Glyph()
    g.rrect((5, 7, 27, 25), 4, fill=True)               # screen
    g.dw.polygon([(g.s(13), g.s(11.5)), (g.s(21.5), g.s(16)), (g.s(13), g.s(20.5))], fill=0)   # play cut-out
    _centre_on_chip(g)
    return g.block(white_only=True)


def tab_tools():
    g = Glyph()
    for y, k in ((9, 20), (16, 11), (23, 17)):
        g.line([(5, y), (27, y)], 2.6)
        g.circle((k, y), 3.6, fill=True)
    _centre_on_chip(g)
    return g.block(white_only=True)


def tab_photo():
    g = Glyph()
    g.rrect((5, 10, 27, 25), 4, fill=True)               # body
    g.rrect((11.5, 7, 20.5, 12), 2.5, fill=True)         # top bump
    g.erase("circle", C, 17.5, 4.8)
    g.circle((C, 17.5), 2.8, fill=True)
    _centre_on_chip(g)
    return g.block(white_only=True)


def tab_video():
    g = Glyph()
    g.rrect((3, 9, 20, 23), 4, fill=True)                # body
    g.dw.rounded_rectangle([g.s(21.5), g.s(10.5), g.s(29), g.s(21.5)], radius=g.s(3), fill=255)  # lens block
    g.erase("circle", 8.5, 13.5, 1.8)
    _centre_on_chip(g)
    return g.block(white_only=True)


# ------------------------------------------------------------------ footer (white only)
def _font(px):
    from PIL import ImageFont
    for f in (os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "fonts", "Inter-Bold.otf"),
              "/usr/share/fonts/opentype/inter/Inter-Bold.otf", "C:/Windows/Fonts/arialbd.ttf"):
        try:
            return ImageFont.truetype(f, int(px * SS))
        except OSError:
            pass
    return ImageFont.load_default()


def key_chip(g, box, label, size=9):
    """Rounded key chip: white outline pill with the label inside (OpenScope key hints)."""
    g.rrect(box, (box[3] - box[1]) / 2 - 0.5, 2)
    x0, y0, x1, y1 = box
    g.dw.text((g.s((x0 + x1) / 2), g.s((y0 + y1) / 2 + 0.3)), label, font=_font(size), fill=255, anchor="mm")


def key_ok():
    g = Glyph()
    key_chip(g, (4, 10, 28, 22), "OK", 8.5)
    return g.block()


def chevron(direction):
    g = Glyph()
    pts = {"right": [(13, 10), (19, 16), (13, 22)], "left": [(19, 10), (13, 16), (19, 22)],
           "down": [(10, 13), (16, 19), (22, 13)], "up": [(10, 19), (16, 13), (22, 19)]}[direction]
    g.line(pts, 2.4)
    return g.block()


def back_arrow(g):
    """Lucide 'undo-2' at x 47..59: arrow head, then shaft, half circle and return as ONE path.
    The curve is sampled on its centreline (radius 4): a PIL arc's width goes inward from its
    box, so the old arc sat at radius 3 and left a step at both joints (device: not smooth)."""
    g.line([(51, 10.5), (47, 14), (51, 17.5)], 2)
    path = [(47.5, 14), (55, 14)]
    path += [(55 + 4 * math.cos(math.radians(a)), 18 + 4 * math.sin(math.radians(a))) for a in range(-90, 91, 6)]
    path += [(50, 22)]
    g.line(path, 2)


def mode_back():
    """64x32: [MODE] chip + Lucide 'undo-2' back arrow, white only."""
    g = Glyph()
    g.white = Image.new("L", (64 * SS, 32 * SS), 0)
    g.black = Image.new("L", (64 * SS, 32 * SS), 0)
    g.dw, g.db = ImageDraw.Draw(g.white), ImageDraw.Draw(g.black)
    key_chip(g, (3, 9, 41, 23), "MODE", 8)
    back_arrow(g)
    w = g.white.resize((64, 32), Image.BOX)
    out = bytearray()
    for v in w.getdata():
        out += struct.pack("<H", WHITE565 if v >= 128 else KEY)
    return bytes(out)


def build_all():
    out = {off: menu_icon(n) for off, n in MENU_ICONS.items()}
    tabs = {"setup_tab": tab_setup, "camera_photo": tab_photo, "camera_video": tab_video}
    out.update({off: tabs[n]() for off, n in TAB_ICONS.items()})
    foot = {"key_ok": key_ok, "arrow_right": lambda: chevron("right"), "arrow_left": lambda: chevron("left"),
            "arrow_down": lambda: chevron("down"), "arrow_up": lambda: chevron("up")}
    out.update({off: foot[n]() for off, n in FOOTER_ICONS.items()})
    out[MODE_ICON_AT] = mode_back()     # 4096 bytes
    return out


def render_block(raw, bg=(128, 132, 128), selected=False, S=4, w=W):
    h = len(raw) // 2 // w
    px = struct.unpack("<%dH" % (w * h), raw)
    img = Image.new("RGB", (w, h), bg)
    cols = []
    for v in px:
        if v == KEY:
            cols.append(bg)
        elif v == BLACK565:
            cols.append((40, 110, 255) if selected else (0, 0, 0))
        elif v == WHITE565:
            cols.append((255, 255, 255))
        else:
            cols.append((((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
    img.putdata(cols)
    return img.resize((w * S, h * S), Image.NEAREST)
