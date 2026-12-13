#!/usr/bin/env python3
"""
osd_icons.py - OpenScope / Lucide-style camera-view icons for the AM04H (DM9H-MAIN-V7).

The icons live inside the GPZP-compressed main code as raw 32x32 RGB565 blocks with 0x8C71 as
the transparent colour. This script draws replacements, patches them into the decompressed code,
recompresses it (GPZP + CRC32 + size) back at 0x10200, and writes a new SD update file.

  python osd_icons.py firmware_in.bin [outdir]
"""
import os
import struct
import sys
import zlib

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gpres import gpzp_compress, gpzp_decompress, SD_IMAGE_END  # noqa: E402

CODE_AT = 0x10200
CODE_SLOT_END = 0x7D000          # stay inside the stock code footprint (stock stream ends 0x7CB53, zeros to 0x140000)
KEY = 0x8C71                     # transparent colour
W = H = 32
SS = 8                           # supersampling
SIZE = 32                        # render size of Icon() (assetpack sets 48 for the 1.5x OSD)

# OpenScope palette (ui_palette.h)
WHITE = (243, 245, 249)
HALO = (11, 14, 19)              # D_BG, dark outline so icons read over the live image
GREEN = (52, 211, 153)
ACCENT = (90, 200, 250)         # theme.h C_ACCENT
PLAY = (74, 222, 128)           # play / pause green, picked to sit with ACCENT
AMBER = (255, 181, 71)
RED = (255, 92, 108)

SHIFT = -0x40  # icons start one row (0x40 bytes) before the first grid I used
ICONS = {o + SHIFT: n for o, n in {  # offset in decompressed code -> name
    0xF4210: "battery_3", 0xF4A10: "battery_2", 0xF5210: "battery_1", 0xF5A10: "battery_0",
    0xDBA10: "sd_missing", 0xDC210: "sd_ok", 0xDB210: "sd_locked", 0xF3A10: "charging",
}.items()}


# ----------------------------------------------------------------- drawing helpers
class Icon:
    """Draw strokes twice: a wide dark halo, then the coloured stroke on top."""

    def __init__(self, size=None, wide=1):
        self.n = size or SIZE                    # output size in px; designs use 32-unit coordinates
        self.wide = wide                         # 2 = a 64x32 design (OK pills)
        self.col = Image.new("RGB", (self.n * wide * SS, self.n * SS), HALO)
        self.alpha = Image.new("L", (self.n * wide * SS, self.n * SS), 0)      # halo coverage (what is opaque)
        self.dc = ImageDraw.Draw(self.col)
        self.da = ImageDraw.Draw(self.alpha)
        self.ops = []

    def s(self, v):
        return v * SS * self.n / 32

    def rrect(self, box, r, colour, width=2, fill=None):
        self.ops.append(("rrect", box, r, colour, width, fill))

    def line(self, pts, colour, width=2):
        self.ops.append(("line", pts, colour, width))

    def circle(self, c, r, colour, width=2, fill=None):
        self.ops.append(("circle", c, r, colour, width, fill))

    def poly(self, pts, colour, width=2, fill=None):
        self.ops.append(("poly", pts, colour, width, fill))

    def _draw(self, d, op, halo):
        grow = 1.0 if halo else 0  # halo extends the stroke by 1.5 px on each side
        kind = op[0]
        if kind == "rrect":
            _, (x0, y0, x1, y1), r, colour, width, fill = op
            colour = 255 if halo else colour
            f = (255 if halo else fill) if fill else None
            # PIL strokes inward from the box: expand the box by `grow` for the halo so it straddles the stroke
            g = grow
            d.rounded_rectangle([self.s(x0 - g), self.s(y0 - g), self.s(x1 + g), self.s(y1 + g)],
                                radius=self.s(r + g), outline=colour, width=int(self.s(width + 2 * g)), fill=f)
        elif kind == "line":
            _, pts, colour, width = op
            p = [(self.s(x), self.s(y)) for x, y in pts]
            w = int(self.s(width + 2 * grow)) | 1   # odd width: PIL centres even widths differently per direction
            d.line(p, fill=255 if halo else colour, width=w, joint="curve")
            for x, y in p:  # round caps
                rr = w / 2
                d.ellipse([x - rr, y - rr, x + rr, y + rr], fill=255 if halo else colour)
        elif kind == "circle":
            _, (cx, cy), r, colour, width, fill = op
            rr = r + (grow if halo else 0)
            box = [self.s(cx - rr), self.s(cy - rr), self.s(cx + rr), self.s(cy + rr)]
            f = (255 if halo else fill) if fill else None
            d.ellipse(box, outline=255 if halo else colour, width=int(self.s(width + 2 * grow)), fill=f)
        elif kind == "poly":
            _, pts, colour, width, fill = op
            p = [(self.s(x), self.s(y)) for x, y in pts]
            if fill:
                d.polygon(p, fill=255 if halo else fill)
            if width:
                self._draw(d, ("line", pts + [pts[0]], colour, width), halo)

    def render(self):
        self.render_ops()
        return self.finish()

    def render_ops(self):
        for op in self.ops:
            self._draw(self.da, op, True)
        for op in self.ops:
            self._draw(self.dc, op, False)
        self.ops = []
        return None, None

    def finish(self):
        col = quantize(self.col.resize((self.n * self.wide, self.n), Image.BOX))
        a = self.alpha.resize((self.n * self.wide, self.n), Image.BOX)
        return col, a


def quantize(col, levels=16):
    """Limit edge blending to `levels` steps between the halo and each palette colour.
    Keeps edges smooth but makes the code stream compress small enough to stay inside the
    stock code footprint (end of stream <= 0x7D000)."""
    pal = [WHITE, HALO, GREEN, AMBER, RED, ACCENT, PLAY]
    out = []
    for p in col.get_flattened_data():
        # each pixel is a blend HALO -> colour; pick the colour whose blend line fits best
        best = None
        for c in pal[:1] + pal[2:]:
            den = sum((ci - h) ** 2 for ci, h in zip(c, HALO)) or 1
            t = max(0.0, min(1.0, sum((a - h) * (ci - h) for a, h, ci in zip(p, HALO, c)) / den))
            res = sum((a - (h + (ci - h) * t)) ** 2 for a, h, ci in zip(p, HALO, c))
            if best is None or res < best[0]:
                best = (res, c, t)
        _, c, t = best
        t = round(t * (levels - 1)) / (levels - 1)
        out.append(tuple(int(h + (ci - h) * t) for h, ci in zip(HALO, c)))
    im = col.copy()
    im.putdata(out)
    return im


def to_rgb565_block(col, alpha):
    out = bytearray()
    for (r, g, b), a in zip(col.get_flattened_data(), alpha.get_flattened_data()):
        if a < 110:                       # outside the halo: transparent
            v = KEY
        else:
            v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            if v == KEY:
                v ^= 0x0001
        out += struct.pack("<H", v)
    return bytes(out)


# ----------------------------------------------------------------- the icons (Lucide-like)
def battery(level):
    ic = Icon()
    ic.rrect((3, 9, 26, 23), 3, WHITE, 2)          # body
    ic.rrect((27, 13, 29, 19), 1, WHITE, 1, fill=WHITE)  # terminal
    colour = {3: GREEN, 2: GREEN, 1: AMBER, 0: RED}[level]
    # inner area of the body is x 5..24; keep the same 1.5 px gap on both ends and between segments
    gap, x_in0, x_in1 = 1.5, 5.0, 24.0
    seg = (x_in1 - x_in0 - 4 * gap) / 3
    for i in range(level):
        x0 = x_in0 + gap + i * (seg + gap)
        ic.rrect((x0, 12.5, x0 + seg, 19.5), 1, colour, 1, fill=colour)
    if level == 0:
        ic.rrect((3, 9, 26, 23), 3, RED, 2)
        ic.line([(11, 12.5), (18, 19.5)], RED, 2)
        ic.line([(18, 12.5), (11, 19.5)], RED, 2)
    return ic.render()


def _arc_pts(cx, cy, r, a0, a1, n=8):
    import math
    return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def sd_outline():
    """Closed outline of the SD card, x 9..24, y 5..27, cut corner at top-right, r=3 corners."""
    x0, y0, x1, y1, r, cut = 9, 5, 24, 27, 3, 5
    pts = []
    pts += _arc_pts(x0 + r, y0 + r, r, 180, 270)              # top-left
    pts += [(x1 - cut - 1, y0)]                                # top edge to the cut
    pts += _arc_pts(x1 - cut - 1, y0 + 1.2, 1.2, 270, 315, 3)  # soften cut start
    pts += [(x1, y0 + cut + 0.5)]                              # 45 degree cut
    pts += _arc_pts(x1 - 1.2, y0 + cut + 1.2, 1.2, 315, 360, 3)
    pts += _arc_pts(x1 - r, y1 - r, r, 0, 90)                  # bottom-right
    pts += _arc_pts(x0 + r, y1 - r, r, 90, 180)                # bottom-left
    pts += [pts[0]]
    return pts


def sd_shape(ic, colour):
    # Lucide "sd-card": card with cut top-right corner and three contact lines
    # Lucide "sd-card": rounded corners (r=3) and a softened cut corner, closed 2 px outline
    ic.line(sd_outline(), colour, 2)
    for x in (13, 16, 19):
        ic.rrect((x - 1, 8, x + 1, 12), 0.5, colour, 1, fill=colour)


def sd(kind):
    ic = Icon()
    if kind == "ok":
        sd_shape(ic, WHITE)
    elif kind == "missing":
        sd_shape(ic, RED)
        ic.line([(12.5, 15.5), (20.5, 23.5)], RED, 2)
        ic.line([(20.5, 15.5), (12.5, 23.5)], RED, 2)
    else:  # locked / error: white card + red "no entry" badge
        sd_shape(ic, WHITE)
        ic.circle((24, 24), 6, RED, 0, fill=RED)
        ic.line([(21, 24), (27, 24)], WHITE, 2)
    return ic.render()


def camera_photo():
    ic = Icon()
    # Lucide "camera"
    ic.poly([(4, 11), (9, 11), (11.5, 7.5), (20.5, 7.5), (23, 11), (28, 11), (28, 25), (4, 25)], WHITE, 2)
    ic.circle((16, 17.5), 4.5, WHITE, 2)
    return ic.render()


def camera_video():
    ic = Icon()
    # Lucide "video"
    ic.rrect((3, 9, 21, 23), 3, WHITE, 2)
    ic.poly([(21, 14), (29, 10), (29, 22), (21, 18)], WHITE, 2)
    return ic.render()


def charging():
    # Lucide "battery-charging": battery outline with a green bolt
    ic = Icon()
    ic.rrect((3, 9, 26, 23), 3, WHITE, 2)
    ic.rrect((27, 13, 29, 19), 1, WHITE, 1, fill=WHITE)
    # rounded bolt: filled, then traced with a round-joined line so every corner is soft
    bolt = [(16.3, 12.5), (11.7, 16.5), (14.8, 16.5), (13.7, 19.5), (18.3, 15.5), (15.2, 15.5)]
    ic.poly(bolt, GREEN, 0, fill=GREEN)
    ic.line(bolt + [bolt[0]], GREEN, 1.2)
    return ic.render()


def record_dot():
    ic = Icon()
    ic.circle((16, 16), 7, RED, 0, fill=RED)
    return ic.render()


def play():
    ic = Icon()
    ic.poly([(11, 8), (25, 16), (11, 24)], WHITE, 2, fill=WHITE)
    return ic.render()


def pause():
    ic = Icon()
    ic.rrect((9, 8, 13.5, 24), 1.5, WHITE, 1, fill=WHITE)
    ic.rrect((18.5, 8, 23, 24), 1.5, WHITE, 1, fill=WHITE)
    return ic.render()


def playback():
    # Lucide "square-play"
    ic = Icon()
    ic.rrect((5, 5, 27, 27), 4, WHITE, 2)
    ic.poly([(13, 11), (21, 16), (13, 21)], WHITE, 2, fill=WHITE)
    return ic.render()


def _text(ic, xy, txt, size, colour):
    """Text drawn into both layers (halo + colour), centred on xy (32-unit coordinates)."""
    from PIL import ImageFont
    f = ImageFont.truetype(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "fonts",
                                        "Inter-Bold.otf"), int(ic.s(size)))
    x, y = ic.s(xy[0]), ic.s(xy[1])
    ic.da.text((x, y), txt, font=f, fill=255, anchor="mm", stroke_width=int(ic.s(1.2)), stroke_fill=255)
    ic.dc.text((x, y), txt, font=f, fill=colour, anchor="mm")


def timer(label):
    # Lucide "timer" + the seconds / count as a badge
    ic = Icon()
    ic.circle((13, 17), 9, WHITE, 2)
    ic.line([(13, 17), (13, 12)], WHITE, 2)
    ic.line([(10, 4.5), (16, 4.5)], WHITE, 2)
    col, a = ic.render_ops()
    _text(ic, (24.5, 24), label, 11, AMBER)
    return ic.finish()


def key_protect():
    # Lucide "lock"
    ic = Icon()
    ic.rrect((7, 14, 25, 27), 3, WHITE, 2)
    ic.line([(11, 14), (11, 10), (12.2, 7), (16, 5.5), (19.8, 7), (21, 10), (21, 14)], WHITE, 2)
    return ic.render()


def speaker():
    # Lucide "volume-2"
    ic = Icon()
    ic.poly([(5, 12.5), (10, 12.5), (16, 7), (16, 25), (10, 19.5), (5, 19.5)], WHITE, 2)
    ic.line(list(_arc_pts(16, 16, 5, -45, 45)), WHITE, 2)
    ic.line(list(_arc_pts(16, 16, 10, -50, 50)), WHITE, 2)
    return ic.render()


def volume_bar(on):
    ic = Icon()
    c = AMBER if on else WHITE
    ic.rrect((14, 7, 18, 25), 2, c, 1, fill=c)
    return ic.render()


def ok_pill(playing):
    # "OK ▶" / "OK ❚❚": the play triangle and pause bars use rounded corners / round ends,
    # in a green picked to sit with the UI accent blue (theme.h C_ACCENT)
    ic = Icon(wide=2)
    ic.rrect((3, 6, 61, 26), 10, WHITE, 2)
    if playing:
        ic.poly([(40.5, 11.5), (48.5, 16), (40.5, 20.5)], PLAY, 2.5, fill=PLAY)
    else:
        for x in (41, 47):
            ic.line([(x, 11.5), (x, 20.5)], PLAY, 3.5)
    ic.render_ops()
    _text(ic, (20, 16.5), "OK", 12, WHITE)
    return ic.finish()


def loop_rec():
    # Lucide "repeat": two arrows round a loop (loop / cyclic recording)
    ic = Icon()
    ic.line([(6, 15), (6, 12), (8, 10), (24, 10)], WHITE, 2)
    ic.line([(20, 6), (24, 10), (20, 14)], WHITE, 2)
    ic.line([(26, 17), (26, 20), (24, 22), (8, 22)], WHITE, 2)
    ic.line([(12, 26), (8, 22), (12, 18)], WHITE, 2)
    return ic.render()


def night():
    # crescent moon (filled) + a small star
    from PIL import Image as _I, ImageDraw as _D
    ic = Icon()
    ic.render_ops()
    def disc(d, cx, cy, r, v):
        d.ellipse([ic.s(cx - r), ic.s(cy - r), ic.s(cx + r), ic.s(cy + r)], fill=v)
    for layer, grow, val in ((ic.da, 1.2, 255), (None, 0, None)):
        m = _I.new("L", ic.alpha.size, 0); dm = _D.Draw(m)
        disc(dm, 15, 17, 10 + grow, 255)
        disc(dm, 20.5, 12, 8 - grow, 0)
        if layer is ic.da:
            ic.alpha.paste(255, mask=m)
        else:
            ic.col.paste(WHITE, mask=m)
    ic.line([(25.5, 4), (25.5, 9)], AMBER, 1.6)
    ic.line([(23, 6.5), (28, 6.5)], AMBER, 1.6)
    ic.render_ops()
    return ic.finish()


def stabilizer():
    # Lucide "hand" with two shake marks (anti-shake)
    ic = Icon()
    ic.line([(10, 17), (10, 9), (11.5, 7.5), (13, 9), (13, 15)], WHITE, 2)
    ic.line([(13, 15), (13, 6), (14.5, 4.5), (16, 6), (16, 15)], WHITE, 2)
    ic.line([(16, 15), (16, 7), (17.5, 5.5), (19, 7), (19, 16)], WHITE, 2)
    ic.line([(19, 16), (19, 11), (20.5, 9.5), (22, 11), (22, 20), (20, 25), (13, 27), (9, 23), (6, 18), (7, 16), (9, 16), (10, 17)], WHITE, 2)
    ic.line([(26, 12), (28, 16), (26, 20)], AMBER, 1.6)
    ic.line([(4, 9), (3, 12)], AMBER, 1.6)
    return ic.render()


def burst():
    # three stacked frames (burst / continuous shooting)
    ic = Icon()
    ic.rrect((11, 5, 28, 18), 2.5, WHITE, 2)
    ic.line([(8, 21), (8, 9)], WHITE, 2)
    ic.line([(8, 21), (24, 21)], WHITE, 2)
    ic.line([(4, 25), (4, 13)], WHITE, 2)
    ic.line([(4, 25), (20, 25)], WHITE, 2)
    return ic.render()


def parking():
    # car + a "P" badge (parking guard)
    ic = Icon()
    ic.rrect((3, 15, 25, 23), 3, WHITE, 2)
    ic.poly([(7, 15), (9.5, 9.5), (18.5, 9.5), (21, 15)], WHITE, 2)
    ic.circle((8.5, 24), 2.2, WHITE, 0, fill=WHITE)
    ic.circle((19.5, 24), 2.2, WHITE, 0, fill=WHITE)
    col, a = ic.render_ops()
    _text(ic, (26.5, 8), "P", 11, AMBER)
    return ic.finish()


def build_icons():
    return {
        "charging": charging(),
        "battery_3": battery(3), "battery_2": battery(2), "battery_1": battery(1), "battery_0": battery(0),
        "sd_ok": sd("ok"), "sd_missing": sd("missing"), "sd_locked": sd("locked"),
        "camera_photo": camera_photo(), "camera_video": camera_video(),
    }


# ----------------------------------------------------------------- patching
def patch_firmware(fw, icons):
    code, used = gpzp_decompress(fw, CODE_AT)
    code = bytearray(code)
    for off, name in ICONS.items():
        col, a = icons[name]
        code[off:off + W * H * 2] = to_rgb565_block(col, a)
    packed = gpzp_compress(bytes(code))
    old_end = CODE_AT + 4 + used + 8
    if CODE_AT + len(packed) > CODE_SLOT_END:
        raise SystemExit("recompressed code does not fit")
    if any(b != 0 for b in fw[old_end:CODE_AT + len(packed)]):
        raise SystemExit("area after the stock stream is not empty")
    fw = bytearray(fw)
    fw[CODE_AT:old_end] = b"\x00" * (old_end - CODE_AT)          # stock padding after stream is zeros
    fw[CODE_AT:CODE_AT + len(packed)] = packed
    back, u2 = gpzp_decompress(bytes(fw), CODE_AT)
    crc, size = struct.unpack_from("<II", fw, CODE_AT + 4 + u2)
    assert back == bytes(code) and crc == (zlib.crc32(back) & 0xFFFFFFFF) and size == len(back)
    return bytes(fw), len(packed), old_end - CODE_AT


def preview(icons, stock_code, path):
    """Before/after sheet, icons shown over a mid-grey 'camera image' and over black."""
    names = list(ICONS.items())
    S = 4
    cell = W * S + 16
    img = Image.new("RGB", (len(names) * cell + 20, 2 * (H * S + 40) + 60), (245, 245, 247))
    d = ImageDraw.Draw(img)

    def show(block_rgb_alpha, x, y, bg):
        col, a = block_rgb_alpha
        base = Image.new("RGB", (W, H), bg)
        base.paste(col, (0, 0), a.point(lambda v: 255 if v >= 110 else 0))
        img.paste(base.resize((W * S, H * S), 0), (x, y))

    def stock(off):
        px = struct.unpack_from("<%dH" % (W * H), stock_code, off)
        col = Image.new("RGB", (W, H))
        a = Image.new("L", (W, H))
        col.putdata([(((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31) for v in px])
        a.putdata([0 if v == KEY else 255 for v in px])
        return col, a

    d.text((10, 8), "Stock (over a camera-like grey)", fill=(0, 0, 0))
    d.text((10, H * S + 48), "New, OpenScope / Lucide style", fill=(0, 0, 0))
    for i, (off, name) in enumerate(names):
        x = 10 + i * cell
        show(stock(off), x, 24, (128, 132, 128))
        show(icons[name], x, H * S + 64, (128, 132, 128))
        d.text((x, 2 * (H * S) + 70), name, fill=(60, 60, 60))
    img.save(path)


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "dump_theme.bin"
    out = sys.argv[2] if len(sys.argv) > 2 else "osd_out"
    os.makedirs(out, exist_ok=True)
    fw = open(src, "rb").read()
    icons = build_icons()
    stock_code, _ = gpzp_decompress(fw, CODE_AT)
    preview(icons, stock_code, os.path.join(out, "osd_icons_preview.png"))
    new_fw, n, old = patch_firmware(fw, icons)
    open(os.path.join(out, "dump_osd.bin"), "wb").write(new_fw)
    open(os.path.join(out, "gp_cardvr_upgrade.bin"), "wb").write(new_fw[:SD_IMAGE_END])
    print(f"code recompressed: {n} bytes (stock {old}); icons patched: {len(ICONS)}")


if __name__ == "__main__":
    main()
