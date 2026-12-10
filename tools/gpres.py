#!/usr/bin/env python3
"""
gpres.py - Generalplus GPRSPAK resource tool (AM04H / DM9H-MAIN-V7 and similar)

  python gpres.py list    dump.bin                 list resources in the pack
  python gpres.py export  dump.bin [outdir]        decode every resource (sprites -> PNG, wav, jpg)
  python gpres.py code    dump.bin [out.bin]       decompress the main firmware code (for Ghidra)

GPZP = b"GPZP" + raw deflate stream. Sprites decode to RGB565 little-endian, no header;
the width is guessed by looking for the most "image-like" row length.
"""
import os
import struct
import sys
import zlib

PACK_MAGIC = b"GP\x12\x00"
SECTOR = 512


def gpzp_decompress(data, off):
    if data[off:off + 4] != b"GPZP":
        raise ValueError("no GPZP magic")
    o = zlib.decompressobj(-15)
    raw = o.decompress(data[off + 4:])
    used = len(data) - off - 4 - len(o.unused_data)
    return raw, used


def gpzp_compress(raw):
    """GPZP = b'GPZP' + raw deflate + CRC32(raw) + len(raw)  (gzip-style trailer, little endian).

    IMPORTANT: every stock GPZP stream uses ONLY fixed-Huffman blocks (deflate type 1).
    The device's decompressor does not accept dynamic-Huffman blocks (zlib's default):
    a code image packed with dynamic blocks bricked the microscope (no boot, no LED).
    So we force Z_FIXED and then verify the block types before returning.
    """
    c = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_FIXED)
    stream = c.compress(raw) + c.flush()
    check_fixed_only(stream, len(raw))
    return b"GPZP" + stream + struct.pack("<II", zlib.crc32(raw) & 0xFFFFFFFF, len(raw))


def check_fixed_only(stream, expected_len):
    """Raise unless the raw deflate stream uses only fixed-Huffman blocks, a 32 KB window, and inflates to expected_len."""
    from deflate_inspect import inspect
    blocks, maxdist, _, out_len, _ = inspect(stream, 0)
    bad = [b for b in blocks if b[0] != 1]
    if bad:
        raise ValueError(f"deflate stream has non-fixed blocks: {[b[0] for b in bad][:5]}")
    if maxdist > 32768:
        raise ValueError(f"match distance {maxdist} > 32768")
    if out_len != expected_len:
        raise ValueError("inflated length mismatch")


def find_pack(data):
    p = data.find(PACK_MAGIC)
    while p >= 0:
        if data[p + 0x18:p + 0x18 + 4].isalpha() or data[p + 0x18:p + 0x19].isupper():
            return p
        p = data.find(PACK_MAGIC, p + 1)
    raise SystemExit("GPRSPAK table not found")


def parse_pack(data, base):
    """Entries: 20-byte name (NAME + EXT, NUL padded) + u32 start sector, from base+0x18, stride 0x18."""
    entries = []
    off = base + 0x18
    while True:
        name = data[off:off + 20].split(b"\0")[0]
        if not name or not all(32 < c < 127 for c in name):
            break
        sec = struct.unpack_from("<I", data, off + 20)[0]
        entries.append(dict(name=name.decode(), sector=sec, start=base + sec * SECTOR))
        off += 0x18
    # sizes = distance to the next resource (sorted by start)
    order = sorted(entries, key=lambda e: e["start"])
    for i, e in enumerate(order):
        e["slot"] = (order[i + 1]["start"] if i + 1 < len(order) else None)
        e["slot"] = (e["slot"] - e["start"]) if e["slot"] else None
    return entries


def split_name(n):
    for ext in ("GPZP", "JPG", "WAV", "BIN", "BMP", "PAK", "FNT", "TXT"):
        if n.endswith(ext) and len(n) > len(ext):
            return n[:-len(ext)], ext
    return n, ""


def rgb565_to_img(raw, w, h, swap=False):
    from PIL import Image
    px = []
    for i in range(0, w * h * 2, 2):
        v = struct.unpack_from("<H", raw, i)[0]
        r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
        if swap:
            r, b = b, r
        px.append((r * 255 // 31, g * 255 // 63, b * 255 // 31))
    img = Image.new("RGB", (w, h))
    img.putdata(px)
    return img


def guess_width(raw, hint_widths=(320, 296, 288, 256, 240, 216, 200, 192, 160, 144, 128, 120, 96, 80, 64, 48, 40, 32, 24, 16, 8)):
    n = len(raw) // 2
    pix = struct.unpack("<%dH" % n, raw[:n * 2])
    best = None
    cands = [w for w in range(8, min(n, 641)) if n % w == 0 and n // w >= 2]
    for w in cands:
        h = n // w
        diff = 0
        rows = min(h - 1, 64)
        step = max(1, (h - 1) // rows)
        cnt = 0
        for y in range(0, h - 1, step):
            a = pix[y * w:(y + 1) * w]
            b = pix[(y + 1) * w:(y + 2) * w]
            diff += sum(1 for x in range(0, w, max(1, w // 64)) if a[x] != b[x])
            cnt += len(range(0, w, max(1, w // 64)))
        score = diff / max(1, cnt)
        # prefer common UI widths on ties
        score -= 0.02 if w in hint_widths else 0
        if best is None or score < best[0]:
            best = (score, w)
    if best is None:
        return n, 1
    return best[1], n // best[1]


def cmd_list(data):
    base = find_pack(data)
    print(f"GPRSPAK at 0x{base:06X}")
    print(f"{'name':24s} {'type':5s} {'offset':>9s} {'slot':>7s}  info")
    for e in parse_pack(data, base):
        nm, ext = split_name(e["name"])
        info = ""
        if ext == "GPZP":
            try:
                raw, used = gpzp_decompress(data, e["start"])
                info = f"packed {used} -> {len(raw)} bytes"
            except Exception as ex:
                info = f"decode error {ex}"
        print(f"{nm:24s} {ext:5s} 0x{e['start']:06X} {e['slot'] or 0:7d}  {info}")


def cmd_export(data, outdir):
    from PIL import Image, ImageDraw
    os.makedirs(outdir, exist_ok=True)
    base = find_pack(data)
    thumbs = []
    for e in parse_pack(data, base):
        nm, ext = split_name(e["name"])
        s = e["start"]
        if ext == "GPZP":
            raw, used = gpzp_decompress(data, s)
            open(os.path.join(outdir, f"{nm}.raw"), "wb").write(raw)
            if data[s + 4:s + 4 + 0] == b"" and len(raw) >= 32:
                w, h = guess_width(raw)
                img = rgb565_to_img(raw, w, h)
                fn = os.path.join(outdir, f"{nm}_{w}x{h}.png")
                img.save(fn)
                thumbs.append((f"{nm} {w}x{h}", img))
                print(f"{nm:22s} {w}x{h}")
        elif ext == "JPG":
            end = data.find(b"\xFF\xD9", s) + 2
            open(os.path.join(outdir, f"{nm}.jpg"), "wb").write(data[s:end])
            print(f"{nm:22s} jpg")
        elif ext == "WAV":
            size = struct.unpack_from("<I", data, s + 4)[0] + 8
            open(os.path.join(outdir, f"{nm}.wav"), "wb").write(data[s:s + size])
            print(f"{nm:22s} wav {size} B")
        else:
            ln = e["slot"] or 4096
            open(os.path.join(outdir, f"{nm}.{ext.lower() or 'bin'}"), "wb").write(data[s:s + ln])
            print(f"{nm:22s} {ext} {ln} B (raw)")
    if thumbs:
        W = 680
        rows = []
        y = 10
        for label, im in thumbs:
            sc = min(2, 640 / im.width)
            rows.append((label, im.resize((int(im.width * sc), int(im.height * sc)), 0), y))
            y += int(im.height * sc) + 30
        sheet = Image.new("RGB", (W, y), (230, 230, 232))
        dd = ImageDraw.Draw(sheet)
        for label, im, yy in rows:
            dd.text((10, yy), label, fill=(20, 20, 20))
            sheet.paste(im, (10, yy + 14))
        sheet.save(os.path.join(outdir, "_sprites.png"))


KNOWN_DIMS = {
    "BACKGROUND": (320, 240), "INSERTSDC": (216, 144), "SELECTBAR_LONG": (296, 40),
    "SELECTBAR_MIDD": (216, 32), "SELECTBOX_SUB": (256, 160), "TOPBAR": (48, 32),
    "YEAR_SELECTBAR": (64, 32), "DAY_SELECTBAR": (32, 32),
}
SD_IMAGE_END = 0x1A7000  # gp_cardvr_upgrade.bin = flash[0:SD_IMAGE_END]


def img_to_rgb565(img):
    img = img.convert("RGB")
    out = bytearray()
    for r, g, b in img.getdata():
        out += struct.pack("<H", ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
    return bytes(out)


def replace_sprite(data, name, img):
    """Return new firmware bytes with sprite `name` replaced. Raises if it does not fit its slot."""
    from PIL import Image  # noqa
    data = bytearray(data)
    base = find_pack(bytes(data))
    ent = {split_name(e["name"])[0]: e for e in parse_pack(bytes(data), base)}
    if name not in ent:
        raise KeyError(name)
    e = ent[name]
    w, h = KNOWN_DIMS[name]
    if img.size != (w, h):
        raise ValueError(f"{name} must be {w}x{h}, got {img.size}")
    old_raw, _ = gpzp_decompress(bytes(data), e["start"])
    raw = img_to_rgb565(img)
    if len(raw) != len(old_raw):
        raise ValueError("size mismatch with stock sprite")
    packed = gpzp_compress(raw)
    slot = e["slot"] or 512  # last entry: one sector, keep the zero padding after it untouched
    if len(packed) > slot:
        raise ValueError(f"{name}: {len(packed)} bytes compressed > slot {slot}. Simplify the artwork.")
    data[e["start"]:e["start"] + slot] = packed + b"\xFF" * (slot - len(packed))
    # verify: stream decodes and trailer matches
    back, used = gpzp_decompress(bytes(data), e["start"])
    crc, size = struct.unpack_from("<II", data, e["start"] + 4 + used)
    assert back == raw and crc == (zlib.crc32(raw) & 0xFFFFFFFF) and size == len(raw)
    return bytes(data), len(packed), slot


def cmd_code(data, out):
    raw, used = gpzp_decompress(data, 0x10200)
    open(out, "wb").write(raw)
    print(f"main code: 0x010200, {used} packed -> {len(raw)} bytes -> {out}")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(1)
    cmd, fw = sys.argv[1], sys.argv[2]
    d = open(fw, "rb").read()
    if cmd == "list":
        cmd_list(d)
    elif cmd == "export":
        cmd_export(d, sys.argv[3] if len(sys.argv) > 3 else "resources")
    elif cmd == "code":
        cmd_code(d, sys.argv[3] if len(sys.argv) > 3 else "main_code.bin")
