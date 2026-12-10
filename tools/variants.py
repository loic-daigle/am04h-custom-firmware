"""Rounded, flat boot logo variations for the DM9H / AM04H microscope.
Run: python variants.py   -> writes bootlogo_<name>_<W>x<H>.jpg for each variant + a preview sheet.
Needs the Nunito .woff files next to this script.
"""
from PIL import Image, ImageDraw, ImageFont
import io, os, math

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "fonts")
F800 = os.path.join(HERE, "nunito-latin-800-normal.woff")
F700 = os.path.join(HERE, "nunito-latin-700-normal.woff")
S = 4


class Canvas:
    def __init__(self, W, H, bg):
        self.W, self.H = W, H
        self.w, self.h = W * S, H * S
        self.k = H / 480 * S
        self.img = Image.new("RGB", (self.w, self.h), bg)
        self.d = ImageDraw.Draw(self.img)

    def u(self, v):  # design units (480p) -> pixels
        return int(v * self.k)

    def circle(self, x, y, r, col):
        self.d.ellipse([x - r, y - r, x + r, y + r], fill=col)

    def rrect(self, x0, y0, x1, y1, r, col):
        self.d.rounded_rectangle([x0, y0, x1, y1], radius=r, fill=col)

    def pill_line(self, x0, y0, x1, y1, width, col):
        self.d.line([x0, y0, x1, y1], fill=col, width=width)
        self.circle(x0, y0, width / 2, col)
        self.circle(x1, y1, width / 2, col)

    def text(self, x, y, s, size, col, bold=True, anchor="mm"):
        f = ImageFont.truetype(F800 if bold else F700, self.u(size))
        self.d.text((x, y), s, font=f, fill=col, anchor=anchor)
        return self.d.textlength(s, font=f)

    def chips(self, cx, y, labels, size, bg, fg, align="center"):
        f = ImageFont.truetype(F700, self.u(size))
        padx, ch, gap = self.u(size * 0.95), self.u(size * 2), self.u(size * 0.65)
        ws = [self.d.textlength(c, font=f) + 2 * padx for c in labels]
        x = cx - (sum(ws) + gap * (len(ws) - 1)) / 2 if align == "center" else cx
        for c, cw in zip(labels, ws):
            self.rrect(x, y, x + cw, y + ch, ch // 2, bg)
            self.d.text((x + cw / 2, y + ch / 2), c, font=f, fill=fg, anchor="mm")
            x += cw + gap

    def out(self):
        return self.img.resize((self.W, self.H), Image.LANCZOS)


def lens(c, x, y, r, outer, inner, ring, core, glint):
    c.circle(x, y, r, outer)
    c.circle(x, y, r * 0.80, inner)
    c.circle(x, y, r * 0.58, ring)
    c.circle(x, y, r * 0.36, inner)
    c.circle(x, y, r * 0.18, core)
    c.circle(x - r * 0.30, y - r * 0.30, r * 0.10, glint)


def microscope_glyph(c, cx, cy, s, col, bg):
    """Rounded flat microscope silhouette built from pills. s = scale."""
    u = lambda v: c.u(v * s)
    c.rrect(cx - u(42), cy + u(50), cx + u(42), cy + u(64), u(7), col)            # base
    c.pill_line(cx + u(17), cy + u(52), cx + u(17), cy - u(20), u(14), col)          # arm
    c.d.arc([cx - u(16), cy - u(40), cx + u(24), cy + u(0)], 270, 360, fill=col, width=u(14))          # arm -> tube
    c.pill_line(cx - u(8), cy + u(10), cx - u(26), cy - u(46), u(26), col)          # tube
    c.pill_line(cx - u(26), cy - u(46), cx - u(32), cy - u(64), u(16), col)         # eyepiece
    c.pill_line(cx - u(40), cy + u(24), cx + u(16), cy + u(24), u(8), col)          # stage


# ---------------------------------------------------------------- variants
def v_amber(W, H):
    c = Canvas(W, H, (18, 20, 26))
    cx, cy = c.w // 2, int(c.h * 0.37)
    s = c.u(64)
    c.rrect(cx - s, cy - s, cx + s, cy + s, c.u(36), (255, 190, 30))
    lens(c, cx, cy, c.u(44), (28, 31, 39), (28, 31, 39), (44, 48, 58), (255, 190, 30), (70, 76, 90))
    c.text(cx, int(c.h * 0.66), "Microscope", 46, (242, 244, 247))
    c.chips(cx, int(c.h * 0.755), ["1200x", "1080p"], 15, (32, 35, 44), (150, 156, 168))
    return c.out()


def v_side(W, H):
    """Horizontal layout: icon left, text right. Teal."""
    BG, AC = (14, 22, 26), (46, 212, 190)
    c = Canvas(W, H, BG)
    cy = c.h // 2
    ix = int(c.w * 0.33)
    s = c.u(58)
    c.rrect(ix - s, cy - s, ix + s, cy + s, c.u(32), AC)
    lens(c, ix, cy, c.u(38), BG, BG, (24, 44, 50), AC, (40, 70, 78))
    tx = ix + s + c.u(30)
    c.text(tx, cy - c.u(14), "Microscope", 44, (236, 246, 244), anchor="ls")
    c.chips(tx, cy + c.u(8), ["1200x", "1080p", "7\""], 13, (24, 38, 42), (120, 170, 162), align="left")
    return c.out()


def v_light(W, H):
    """Light mode, coral accent."""
    BG, AC, INK = (246, 244, 240), (255, 99, 72), (30, 32, 38)
    c = Canvas(W, H, BG)
    cx, cy = c.w // 2, int(c.h * 0.38)
    lens(c, cx, cy, c.u(70), AC, BG, (255, 214, 204), AC, (255, 255, 255))
    c.text(cx, int(c.h * 0.68), "Microscope", 46, INK)
    c.chips(cx, int(c.h * 0.775), ["1200x", "1080p"], 15, (232, 228, 222), (120, 116, 110))
    return c.out()


def v_minimal(W, H):
    """Icon only, no text. Big rounded lens on a soft card."""
    BG = (16, 17, 21)
    c = Canvas(W, H, BG)
    cx, cy = c.w // 2, c.h // 2
    s = c.u(110)
    c.rrect(cx - s, cy - s, cx + s, cy + s, c.u(64), (28, 30, 37))
    lens(c, cx, cy, c.u(76), (124, 108, 255), (28, 30, 37), (48, 46, 72), (124, 108, 255), (80, 76, 110))
    return c.out()


def v_glyph(W, H):
    """Rounded microscope silhouette, green 'PCB' vibe."""
    BG, AC = (12, 26, 20), (64, 220, 130)
    c = Canvas(W, H, BG)
    cx, cy = c.w // 2, int(c.h * 0.36)
    c.circle(cx, cy, c.u(92), (18, 40, 30))
    microscope_glyph(c, cx + c.u(8), cy - c.u(4), 1.0, AC, (18, 40, 30))
    c.text(cx, int(c.h * 0.70), "Microscope", 42, (228, 246, 236))
    # rounded "traces"
    for side in (-1, 1):
        x0 = cx + side * c.u(150)
        y = int(c.h * 0.70) - c.u(6)
        c.pill_line(x0, y, x0 + side * c.u(60), y, c.u(5), (30, 70, 50))
        c.circle(x0 + side * c.u(66), y, c.u(7), (30, 70, 50))
    return c.out()


def v_stack(W, H):
    """Playful: colour pills stacked like a status bar, bold wordmark."""
    BG = (20, 20, 24)
    c = Canvas(W, H, BG)
    cx = c.w // 2
    cols = [(255, 92, 92), (255, 190, 30), (64, 220, 130), (60, 170, 255)]
    pw, ph, gap = c.u(64), c.u(18), c.u(10)
    total = len(cols) * pw + (len(cols) - 1) * gap
    x = cx - total / 2
    y = int(c.h * 0.36)
    for col in cols:
        c.rrect(x, y, x + pw, y + ph, ph // 2, col)
        x += pw + gap
    c.text(cx, int(c.h * 0.56), "microscope", 58, (244, 244, 246))
    c.text(cx, int(c.h * 0.70), "1200x  ·  1080p", 15, (120, 120, 132), bold=False)
    return c.out()


VARIANTS = {
    "amber": v_amber,
    "side_teal": v_side,
    "light_coral": v_light,
    "minimal_purple": v_minimal,
    "glyph_green": v_glyph,
    "stack": v_stack,
}


def save_fit(img, path, max_bytes=25 * 1024):
    for q in range(92, 4, -2):
        b = io.BytesIO()
        img.save(b, "JPEG", quality=q, progressive=False, optimize=False, subsampling=2)
        if len(b.getvalue()) <= max_bytes:
            open(path, "wb").write(b.getvalue())
            return q, len(b.getvalue())
    return None, None


if __name__ == "__main__":
    os.makedirs(os.path.join(HERE, "out"), exist_ok=True)
    thumbs = []
    for name, fn in VARIANTS.items():
        for W, H in [(800, 480), (1024, 600)]:
            im = fn(W, H)
            q, n = save_fit(im, os.path.join(HERE, "out", f"bootlogo_{name}_{W}x{H}.jpg"))
            print(f"{name:16s} {W}x{H}: q{q} {n} B")
            if W == 800:
                thumbs.append((name, im))
    # preview sheet 2 x 3
    tw, th, pad = 400, 240, 16
    sheet = Image.new("RGB", (2 * tw + 3 * pad, 3 * (th + 28) + pad), (230, 230, 232))
    dd = ImageDraw.Draw(sheet)
    lab = ImageFont.truetype(F700, 16)
    for i, (name, im) in enumerate(thumbs):
        x = pad + (i % 2) * (tw + pad)
        y = pad + (i // 2) * (th + 28)
        sheet.paste(im.resize((tw, th), Image.LANCZOS), (x, y))
        dd.text((x, y + th + 4), f"{i + 1}. {name}", font=lab, fill=(40, 40, 46))
    sheet.save(os.path.join(HERE, "out", "preview.png"))
