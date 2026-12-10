#!/usr/bin/env python3
"""verify.py - render every menu screen of a firmware build with the REAL firmware code in the
emulator, fail on any emulation error, and save a contact sheet.

    python mod/verify.py build_full.bin [sheet.png] [--ref stock_full.bin]

Screens: USB page, menu pages for tabs 0x100 (video) / 0x101 (photo) / 0x102 (playback) with
several selections, sub-menu, date/time, insert-SD pop-up.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import screens  # noqa: E402
from PIL import Image, ImageDraw, ImageFont  # noqa: E402

PAGE_FN = {0x100: 0x18ce9, 0x101: 0x18cfd, 0x102: 0x18d11, 0x103: 0x18d25}


def frame(s, n, fallback=None):
    shown = [b for a, b in s.posted[n:] if a in (0x1000000, 0x62000000)]
    return shown[-1] if shown else fallback


def run_all(path):
    out = []

    def page(tab, sel):
        s = screens.boot(path)
        st = s.alloc(64, bytes([sel] + [0] * 63))
        for t, fn in enumerate(PAGE_FN.values()):       # per-tab table setters (set at boot on the device)
            s.u.mem_write(0x16a664 + 0x24 + 4 * t, struct.pack("<I", fn))
        s.call(0x19c69, tab, 0, st, max_insn=300_000_000)
        s.call(PAGE_FN[tab])
        s.u.mem_write(0x16a677, b"\0")
        n = len(s.posted)
        s.call(0x19b8d, tab, 0, st, max_insn=300_000_000)
        return s, frame(s, n)

    def usb(sel):
        s = screens.boot(path)
        cv = s.canvas(0x4208)
        s.u.mem_write(0x16a670, struct.pack("<I", cv))
        st = s.alloc(16, bytes([sel, 0, 0, 0]))
        s.call(0x1945d, 0, 0, st, cv)
        return s, cv

    def other(fn, args):
        s = screens.boot(path)
        st = s.alloc(64, bytes(64))
        s.call(0x19c69, 0x100, 0, st, max_insn=300_000_000)
        s.call(0x18ce9)
        s.u.mem_write(0x16a677, b"\0")
        n = len(s.posted)
        s.call(fn, *args, max_insn=300_000_000)
        return s, frame(s, n, struct.unpack("<I", s.read(0x16a670, 4))[0])

    jobs = [("USB", lambda: usb(1))]
    for tab, name in ((0x100, "Video"), (0x101, "Photo"), (0x102, "Playback"), (0x103, "Setup")):
        for sel in (0, 1, 2):
            jobs.append((f"{name} sel{sel}", lambda t=tab, sl=sel: page(t, sl)))
    jobs += [("Sub-menu", lambda: other(0x1a209, (0x100, 0))),
             ("Date/time", lambda: other(0x1a98d, (0x100,))),
             ("Insert SD", lambda: other(0x193b5, ()))]
    errors = 0
    for name, job in jobs:
        try:
            s, cv = job()
            im = s.canvas_png(cv, "/tmp/_v.png")
            bad = [l for l in s.log if "fail" in l.lower() or "error" in l.lower()]
            out.append((name, im, "; ".join(x.strip() for x in bad[:2])))
        except Exception as e:  # emulation error = verification failure
            errors += 1
            out.append((name, Image.new("RGB", (1024, 600), (120, 0, 0)), f"EMULATION ERROR {e}"[:160]))
    return out, errors


def sheet(results, path):
    W, H, cols = 512, 300, 3
    rows = (len(results) + cols - 1) // cols
    im = Image.new("RGB", (cols * (W + 10) + 10, rows * (H + 34) + 10), (240, 240, 242))
    d = ImageDraw.Draw(im)
    try:
        f = ImageFont.truetype(os.path.join(os.path.dirname(__file__), "..", "assets", "fonts", "Inter-Bold.otf"), 16)
    except OSError:
        f = ImageFont.load_default()
    for i, (name, shot, note) in enumerate(results):
        x, y = 10 + (i % cols) * (W + 10), 10 + (i // cols) * (H + 34)
        im.paste(shot.resize((W, H)), (x, y + 24))
        d.text((x, y + 2), name + (f"  [{note}]" if note else ""), font=f, fill=(160, 0, 0) if note else (30, 30, 36))
    im.save(path)


if __name__ == "__main__":
    fw = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else "/tmp/verify.png"
    res, errors = run_all(fw)
    sheet(res, out)
    print(f"{len(res)} screens rendered, {errors} emulation errors -> {out}")
    sys.exit(1 if errors else 0)
