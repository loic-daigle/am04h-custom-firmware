#!/usr/bin/env python3
"""assetpack.py - high-resolution assets for the full-screen UI (phase B).

Pack format (little endian), stored in flash at PACK_FLASH (outside the app area):
  header  : 'MODP' u32 count u32 total_size u32 reserved
  entries : u32 key, u16 type, u16 w, u16 h, u16 extra, u32 offset, u32 csize, u32 usize   (24 bytes)
  data    : one GPZP stream per entry (fixed Huffman: the firmware inflater 0x5015D only does that)

Types:
  1 ICON2  : w*h * 2 bytes: white coverage, tile/outline (black) coverage, 0..255
  3 ICONC  : w*h * 3 bytes: u16 RGB565, u8 alpha 0..255 (colour icons with their own halo: live-view OSD)
  2 FONT   : u16 line_h, u16 ascent, u16 first, u16 count, then count * {u8 w,h; s8 xoff,yoff; u8 adv,0; u16 0;
             u32 off} glyph records, then 8-bit alpha rows (1 byte per px)
Keys: icons = RAM address of the stock 32x32 icon (what the firmware passes to blit),
      font = 'FONT' (0x544E4F46).
"""
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
import menu_icons as M  # noqa: E402
from gpres import gpzp_compress  # noqa: E402

PACK_FLASH = 0x109000
PACK_MAX = 0x140000 - PACK_FLASH
DATA_IMG, DATA_RAM = 0xBA4A4, 0x120000
SCALE = 2.5
T_ICON2, T_FONT, T_ICONC = 1, 2, 3
KEY_FONT = 0x544E4F46


def ram(code_off):
    return code_off - DATA_IMG + DATA_RAM


# ------------------------------------------------------------------ icons
class _Capture(Exception):
    pass


def _layers(fn, w_px):
    """Run a menu_icons drawing function and capture its two supersampled layers."""
    cap = {}

    def grab(self, white_only=False):
        cap["w"], cap["b"], cap["wo"] = self.white, self.black, white_only
        raise _Capture
    old = M.Glyph.block
    M.Glyph.block = grab
    try:
        fn()
    except _Capture:
        pass
    finally:
        M.Glyph.block = old
    W = int(round(w_px * SCALE)); H = int(round(32 * SCALE))
    white = cap["w"].resize((W, H), Image.BOX)
    black = cap["b"].resize((W, H), Image.BOX) if not cap["wo"] else Image.new("L", (W, H), 0)
    return white, black


def _mode_back_layers():
    """Same drawing as menu_icons.mode_back (64x32 MODE chip + back arrow), but keep the layers."""
    g = M.Glyph()
    SS = M.SS
    g.white = Image.new("L", (64 * SS, 32 * SS), 0)
    g.black = Image.new("L", (64 * SS, 32 * SS), 0)
    g.dw, g.db = ImageDraw.Draw(g.white), ImageDraw.Draw(g.black)
    M.key_chip(g, (3, 9, 41, 23), "MODE", 8)
    g.line([(47, 14), (51, 10.5)], 2)
    g.line([(47, 14), (51, 17.5)], 2)
    g.line([(47.5, 14), (55, 14)], 2)
    g.arc((55, 18), 4, 270, 450, 2)
    g.line([(55, 22), (50, 22)], 2)
    W, H = int(64 * SCALE), int(32 * SCALE)
    return g.white.resize((W, H), Image.BOX), Image.new("L", (W, H), 0)


def icon2(white, black):
    w, h = white.size
    out = bytearray(w * h * 2)
    for i, (a, b) in enumerate(zip(white.get_flattened_data(), black.get_flattened_data())):
        out[2 * i], out[2 * i + 1] = a, b
    return bytes(out)


def build_icons():
    items = []
    for off, name in M.MENU_ICONS.items():
        items.append((ram(off), name, 32, lambda n=name: M.menu_icon(n)))
    tabs = {"setup_tab": M.tab_setup, "camera_photo": M.tab_photo, "camera_video": M.tab_video}
    for off, name in M.TAB_ICONS.items():
        items.append((ram(off), name, 32, tabs[name]))
    foot = {"key_ok": M.key_ok, "arrow_right": lambda: M.chevron("right"), "arrow_left": lambda: M.chevron("left"),
            "arrow_down": lambda: M.chevron("down"), "arrow_up": lambda: M.chevron("up")}
    for off, name in M.FOOTER_ICONS.items():
        items.append((ram(off), name, 32, foot[name]))
    items.append((ram(M.MODE_ICON_AT), "mode_back", 64, None))
    # icons the stock UI never had (keys outside RAM, see USB_ICON in ui_menu.c)
    for key, name in ((0x55534230, "usb_storage"), (0x55534231, "usb_camera"), (0x55534232, "usb_charge")):
        items.append((key, name, 32, lambda n=name: M.menu_icon(n)))
    # our menu (menu.c): Tools rows 'TL'00.., the Tools tab 'TL'10
    for i, name in enumerate(("crosshair", "grid", "status", "values", "freeze", "scale", "calibrate", "wb", "lineassist", "motion", "zoom", "uvc", "pcview")):
        items.append((0x544C0000 + i, name, 32, lambda n=name: M.menu_icon(n)))
    items.append((0x544C0010, "tools_tab", 32, M.tab_tools))
    items.append((0x156D2C, "playback_tab", 32, M.tab_playback))   # Playback page tab (stock image address)
    out = []
    for key, name, wpx, fn in items:
        wl, bl = _layers(fn, wpx) if fn else _mode_back_layers()
        out.append((key, T_ICON2, wl.size[0], wl.size[1], 0, icon2(wl, bl), name))
    return out


# ------------------------------------------------------------------ live-view OSD (colour icons)
def osd_entries():
    import osd_icons as O
    O.SIZE = int(round(32 * SCALE))
    designs = {
        0x15B52C: lambda: O.battery(0), 0x15AD2C: lambda: O.battery(1), 0x15A52C: lambda: O.battery(2),
        0x159D2C: lambda: O.battery(3), 0x15952C: O.charging,
        0x141D2C: lambda: O.sd("ok"), 0x14152C: lambda: O.sd("missing"), 0x140D2C: lambda: O.sd("locked"),
        0x15752C: O.camera_photo, 0x157D2C: O.camera_video, 0x129E2C: O.camera_video, 0x156D2C: O.playback,
        0x143D2C: O.record_dot, 0x15BD2C: O.play, 0x158D2C: O.pause,
        0x14052C: lambda: O.timer("1"), 0x13FD2C: lambda: O.timer("2"), 0x13F52C: lambda: O.timer("3"),
        0x13ED2C: lambda: O.timer("5"), 0x13E52C: lambda: O.timer("10"),
        0x15852C: O.key_protect, 0x12962C: O.speaker,
        0x12862C: lambda: O.volume_bar(False), 0x128E2C: lambda: O.volume_bar(True),
        0x12B62C: lambda: O.ok_pill(True), 0x12A62C: lambda: O.ok_pill(False),
        0x14452C: O.loop_rec, 0x14252C: O.night, 0x14F52C: O.stabilizer, 0x151D2C: O.burst,
        0x1275AC: O.parking,
    }
    out = []
    for key, fn in designs.items():
        col, a = fn()
        raw = bytearray()
        for y in range(col.size[1]):
            for x in range(col.size[0]):
                r, g, b = col.getpixel((x, y))
                v = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
                raw += struct.pack("<HB", v, a.getpixel((x, y)))
        # extra: transparent border around the glyph (left | top << 4 | right << 8 | bottom << 12),
        # so the firmware can put the visible glyph, not its cell, at the screen margin
        bb = a.point(lambda v: 255 if v >= 128 else 0).getbbox() or (0, 0, col.size[0], col.size[1])
        ins = [min(15, bb[0]), min(15, bb[1]), min(15, col.size[0] - bb[2]), min(15, col.size[1] - bb[3])]
        extra = ins[0] | ins[1] << 4 | ins[2] << 8 | ins[3] << 12
        out.append((key, T_ICONC, col.size[0], col.size[1], extra, bytes(raw), f"osd_{key:x}"))
    return out


def boot_entry():
    """the boot screen artwork (tools/boot_screen.py), colour + alpha; extra = its top y"""
    import boot_screen as B
    col, a, y0 = B.artwork()
    raw = bytearray()
    for y in range(col.size[1]):
        for x in range(col.size[0]):
            r, g, b = col.getpixel((x, y))
            raw += struct.pack("<HB", (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3), a.getpixel((x, y)))
    return [(0x544F4F42, T_ICONC, col.size[0], col.size[1], y0, bytes(raw), "boot")]   # 'BOOT'


# ------------------------------------------------------------------ font
def build_font(path, size, first=32, count=96, bdf=False):
    if bdf:
        from PIL import BdfFontFile
        tmp = "/tmp/_modfont"
        BdfFontFile.BdfFontFile(open(path, "rb")).save(tmp)
        f = ImageFont.load(tmp + ".pil")
    else:
        f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics() if not bdf else (size * 3 // 4, size // 4)
    recs, data = [], bytearray()
    for c in range(first, first + count):
        ch = chr(c) if c < 127 else "?"
        bbox = f.getbbox(ch) if hasattr(f, "getbbox") else (0, 0, 0, 0)
        adv = int(round(f.getlength(ch))) if hasattr(f, "getlength") else f.getsize(ch)[0]
        x0, y0, x1, y1 = bbox
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        im = Image.new("L", (max(w, 1), max(h, 1)), 0)
        if w and h:
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255)
        off = len(data)
        for y in range(h):
            data += bytes(im.getpixel((x, y)) for x in range(w))
        recs.append(struct.pack("<BBbbBBHI", w, h, x0, y0, adv, 0, 0, off))
    hdr = struct.pack("<HHHH", asc + desc, asc, first, count)
    return hdr + b"".join(recs) + bytes(data), asc + desc


# ------------------------------------------------------------------ pack
def pack(entries):
    hdr_size = 16 + 24 * len(entries)
    body, table = bytearray(), bytearray()
    for key, typ, w, h, extra, raw, _ in entries:
        z = gpzp_compress(raw)
        table += struct.pack("<IHHHHIII", key, typ, w, h, extra, hdr_size + len(body), len(z), len(raw))
        body += z
        body += b"\0" * (-len(body) % 4)
    total = hdr_size + len(body)
    blob = b"MODP" + struct.pack("<III", len(entries), total, 0) + bytes(table) + bytes(body)
    assert len(blob) <= PACK_MAX, f"pack {len(blob)} > {PACK_MAX}"
    return blob


def default_entries(font_path=None, font_size=34):
    e = build_icons() + osd_entries() + boot_entry()
    fp = font_path or os.path.join(HERE, "..", "assets", "fonts", "Inter-Bold.otf")
    fdata, lh = build_font(fp, font_size)
    e.append((KEY_FONT, T_FONT, 0, lh, 0, fdata, "font"))
    return e


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "/tmp/modpack.bin"
    if len(sys.argv) > 2:                      # menu scale, e.g. 1.5
        SCALE = float(sys.argv[2])
    ents = default_entries(font_size=int(round(34 * SCALE / 2.5)))
    blob = pack(ents)
    open(out, "wb").write(blob)
    raw = sum(len(e[5]) for e in ents)
    print(f"{len(ents)} assets, raw {raw} B -> pack {len(blob)} B (max {PACK_MAX})")
