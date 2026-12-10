#!/usr/bin/env python3
"""
theme_openscope.py - OpenScope-2C23T style sprite theme for the AM04H / DM9H microscope.

  python theme_openscope.py dump1.bin            -> theme_out/ (PNGs, patched dump, gp_cardvr_upgrade.bin)

Palette and shapes follow OpenScope's ui_palette.h: flat dark background, rounded cards,
one accent colour (amber, the OpenScope "settings" colour, which also matches the boot logo).
Sprite sizes and positions are fixed by the stock firmware; only the artwork changes.
"""
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gpres import KNOWN_DIMS, SD_IMAGE_END, replace_sprite  # noqa: E402

# OpenScope palette (src/ui_palette.h)
D_BG = (11, 14, 19)
D_CARD = (21, 26, 34)
D_TRACK = (38, 45, 58)
D_AMBER = (255, 181, 71)
D_AMBER_TINT = (66, 48, 20)
# Accent used for selections, chips and dialog outline (option A: OpenScope blue)
ACCENT = (90, 200, 250)

SS = 4  # supersampling for anti-aliased corners


def canvas(w, h, bg):
    img = Image.new("RGB", (w * SS, h * SS), bg)
    return img, ImageDraw.Draw(img)


def done(img, w, h):
    return img.resize((w, h), Image.BOX)


def rrect(d, box, r, fill, outline=None, width=0):
    x0, y0, x1, y1 = [v * SS for v in box]
    d.rounded_rectangle([x0, y0, x1 - 1, y1 - 1], radius=r * SS, fill=fill,
                        outline=outline, width=width * SS if outline else 0)


KEY = (136, 140, 136)  # packs to RGB565 0x8C71, the firmware's transparent colour (stock uses it)


def keyed(img, mask, w, h):
    """Downscale; pixels less than half covered by `mask` become the transparent key (no AA
    blending toward the key, so no grey fringe on the live image)."""
    out = img.resize((w, h), Image.BOX)
    cov = mask.resize((w, h), Image.BOX)
    px, cv = out.load(), cov.load()
    for y in range(h):
        for x in range(w):
            if cv[x, y] < 128:
                px[x, y] = KEY
    return out


PANEL = (6, 6, 314, 234)   # stock panel bounds: stock BACKGROUND is transparent outside these
PANEL_R = 12


def background():
    # Floating rounded panel like stock (live image visible around it, 6 px border),
    # floating title card, footer band fused into the panel's rounded bottom.
    w, h = KNOWN_DIMS["BACKGROUND"]
    img, d = canvas(w, h, D_BG)
    rrect(d, (10, 16, 310, 44), 10, D_CARD)    # title card, centre y 30 (title text y 26-37)
    rrect(d, (6, 208, 314, 234), 10, D_CARD)   # footer band; bottom corners clipped by the panel
    d.rectangle([6 * SS, 220 * SS, 314 * SS, 234 * SS], fill=D_CARD)  # square-off its bottom before clipping
    mask = Image.new("L", (w * SS, h * SS), 0)
    rrect(ImageDraw.Draw(mask), PANEL, PANEL_R, 255)
    return keyed(img, mask, w, h)


def select_bar(name):
    # Selected menu row: solid amber pill. Stock bars are light (white/yellow), so the
    # firmware almost certainly draws dark text on them; solid amber keeps that readable.
    w, h = KNOWN_DIMS[name]
    img, d = canvas(w, h, D_BG)
    rrect(d, (0, 0, w, h), 8, ACCENT)
    return done(img, w, h)


def sub_box():
    # Sub-menu window: card with a hairline border, like OpenScope dialogs.
    w, h = KNOWN_DIMS["SELECTBOX_SUB"]
    img, d = canvas(w, h, D_BG)
    rrect(d, (0, 0, w, h), 12, D_CARD, outline=D_TRACK, width=1)
    return done(img, w, h)


def insert_sd():
    # "Insert SD card" dialog: card with amber outline (OpenScope confirmation dialog look).
    w, h = KNOWN_DIMS["INSERTSDC"]
    img, d = canvas(w, h, D_BG)
    rrect(d, (0, 0, w, h), 10, D_CARD)  # plain card: with fixed-Huffman packing an outline no longer fits 512 bytes
    return done(img, w, h)


D_ACCENT_TINT = (31, 58, 73)


def tab_chip():
    # Active tab (TOPBAR 48x32). Everything outside the rounded outline is transparent (like
    # stock rows 0-1), so no dark band shows above or around the outline whatever lies under it.
    w, h = KNOWN_DIMS["TOPBAR"]
    img, d = canvas(w, h, ACCENT)
    rrect(d, (1, 10, w - 1, h), 8, D_ACCENT_TINT, outline=ACCENT, width=2)
    mask = Image.new("L", (w * SS, h * SS), 0)
    rrect(ImageDraw.Draw(mask), (1, 10, w - 1, h), 8, 255)
    return keyed(img, mask, w, h)


def chip(name, bg):
    # Date picker / small selections: amber rounded chip.
    w, h = KNOWN_DIMS[name]
    img, d = canvas(w, h, bg)
    rrect(d, (0, 0, w, h), 8, ACCENT)
    return done(img, w, h)


def build_sprites():
    return {
        "BACKGROUND": background(),
        "SELECTBAR_LONG": select_bar("SELECTBAR_LONG"),
        "SELECTBAR_MIDD": select_bar("SELECTBAR_MIDD"),
        "SELECTBOX_SUB": sub_box(),
        "INSERTSDC": insert_sd(),
        "TOPBAR": tab_chip(),
        "YEAR_SELECTBAR": chip("YEAR_SELECTBAR", D_CARD),
        "DAY_SELECTBAR": chip("DAY_SELECTBAR", D_CARD),
    }


def main():
    fw = sys.argv[1] if len(sys.argv) > 1 else "dump1.bin"
    out = sys.argv[2] if len(sys.argv) > 2 else "theme_out"
    os.makedirs(out, exist_ok=True)
    data = open(fw, "rb").read()
    for name, img in build_sprites().items():
        img.save(os.path.join(out, f"{name}.png"))
        data, n, slot = replace_sprite(data, name, img)
        print(f"{name:16s} {n:5d} / {slot:5d} bytes")
    open(os.path.join(out, "dump_theme.bin"), "wb").write(data)
    open(os.path.join(out, "gp_cardvr_upgrade.bin"), "wb").write(data[:SD_IMAGE_END])
    print(f"wrote {out}/dump_theme.bin and {out}/gp_cardvr_upgrade.bin")


if __name__ == "__main__":
    main()
