"""Calibration sprites: background = coordinate grid, every sprite = flat distinct colour,
1 px white outline and its own 4 px tick grid, so photos give exact placement.
python calib.py in.bin out.bin"""
import sys
from PIL import Image, ImageDraw
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gpres import KNOWN_DIMS, replace_sprite


def grid_bg():
    w, h = KNOWN_DIMS["BACKGROUND"]
    im = Image.new("RGB", (w, h), (24, 24, 24))
    d = ImageDraw.Draw(im)
    for x in range(0, w, 10):
        col = (0, 220, 0) if x % 100 == 0 else (230, 40, 40) if x % 50 == 0 else (90, 90, 90)
        d.line([x, 0, x, h], fill=col)
    for y in range(0, h, 10):
        col = (0, 220, 0) if y % 100 == 0 else (230, 40, 40) if y % 50 == 0 else (90, 90, 90)
        d.line([0, y, w, y], fill=col)
    d.rectangle([0, 0, w - 1, h - 1], outline=(255, 255, 0))
    return im


def box(name, col, tick=None):
    w, h = KNOWN_DIMS[name]
    im = Image.new("RGB", (w, h), col)
    d = ImageDraw.Draw(im)
    if tick:
        for x in range(0, w, tick):
            d.line([x, 0, x, 3], fill=(0, 0, 0))
        for y in range(0, h, tick):
            d.line([0, y, 3, y], fill=(0, 0, 0))
    d.rectangle([0, 0, w - 1, h - 1], outline=(255, 255, 255))
    return im


SPRITES = {
    "BACKGROUND": grid_bg(),
    "SELECTBAR_LONG": box("SELECTBAR_LONG", (200, 0, 200), 8),
    "SELECTBAR_MIDD": box("SELECTBAR_MIDD", (0, 180, 200), 8),
    "SELECTBOX_SUB": box("SELECTBOX_SUB", (230, 120, 0), 16),
    "INSERTSDC": Image.new("RGB", KNOWN_DIMS["INSERTSDC"], (120, 0, 200)),
    "TOPBAR": box("TOPBAR", (230, 200, 0), 4),
    "YEAR_SELECTBAR": box("YEAR_SELECTBAR", (0, 160, 60), 4),
    "DAY_SELECTBAR": box("DAY_SELECTBAR", (0, 60, 200), 4),
}

if __name__ == "__main__":
    data = open(sys.argv[1], "rb").read()
    for n, im in SPRITES.items():
        data, size, slot = replace_sprite(data, n, im)
        print(f"{n:16s} {size:5d}/{slot}")
    open(sys.argv[2], "wb").write(data)
