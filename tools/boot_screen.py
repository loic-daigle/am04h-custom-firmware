#!/usr/bin/env python3
"""Boot screen artwork, drawn by our code at the panel's own 1024x600 (no JPEG, no stretching).

Same design as the boot logo (assets/boot_logo_640x480.png): blue card with the lens, the
"Microscope" wordmark and the two chips. Rendered 4x and downsampled (anti-aliased), cropped to
its bounding box; the firmware draws it centred on black and adds the firmware version below
(mod/src/screens.c, hk_boot_post).

    python boot_screen.py preview.png     -> the whole screen as the device will show it
"""
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from variants import Canvas, lens  # noqa: E402

BG, AC = (0, 0, 0), (90, 200, 250)
W, H = 1024, 600


def artwork():
    """-> (RGB image, alpha image, top y on the screen); centred horizontally"""
    c = Canvas(W, H, BG)
    cx, cy = c.w // 2, int(c.h * 0.37)
    s = c.u(64)
    c.rrect(cx - s, cy - s, cx + s, cy + s, c.u(36), AC)
    lens(c, cx, cy, c.u(44), BG, BG, (56, 56, 56), AC, (103, 103, 103))
    c.text(cx, int(c.h * 0.66), "Microscope", 46, (252, 252, 252))
    c.chips(cx, int(c.h * 0.735), ["1200x", "1080p"], 15, (44, 44, 48), (210, 212, 218))
    img = c.out()
    box = img.getbbox()
    x0, y0, x1, y1 = box
    half = max(W // 2 - x0, x1 - W // 2)             # symmetric about the centre
    crop = img.crop((W // 2 - half, y0, W // 2 + half, y1))
    alpha = Image.new("L", crop.size, 255)            # opaque: the screen behind it is black
    return crop, alpha, y0


if __name__ == "__main__":
    col, a, y0 = artwork()
    scr = Image.new("RGB", (W, H), BG)
    scr.paste(col, ((W - col.size[0]) // 2, y0))
    scr.save(sys.argv[1] if len(sys.argv) > 1 else "boot_preview.png")
    print(col.size, "top", y0)
