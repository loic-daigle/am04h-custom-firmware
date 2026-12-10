#!/usr/bin/env python3
"""
fwlogo.py - find and replace JPEG images (boot logo) inside a microscope/dashcam firmware file.

Usage:
  python fwlogo.py list    firmware.bin
  python fwlogo.py extract firmware.bin [outdir]
  python fwlogo.py replace firmware.bin <index> my_logo.png [-o out.bin]

The replacement is resized to the original image's resolution, saved as a
baseline (non-progressive) JPEG, quality lowered until it fits in the original
slot, then padded with 0xFF so the file size and every other offset stay
exactly the same.

Requires: pip install pillow
"""
import argparse
import io
import os
import struct
import sys

from PIL import Image

SOF_MARKERS = {0xC0: "baseline", 0xC1: "extended", 0xC2: "progressive"}


def parse_jpeg(data, start):
    """Walk JPEG segments from `start`. Return (end, width, height, kind) or None."""
    if data[start:start + 3] != b"\xFF\xD8\xFF":
        return None
    i = start + 2
    w = h = None
    kind = "?"
    n = len(data)
    while i + 4 <= n:
        if data[i] != 0xFF:
            return None
        marker = data[i + 1]
        if marker == 0xFF:  # fill byte
            i += 1
            continue
        if marker == 0xD9:
            return (i + 2, w, h, kind)
        if marker in (0x01,) or 0xD0 <= marker <= 0xD7:
            i += 2
            continue
        seglen = struct.unpack(">H", data[i + 2:i + 4])[0]
        if seglen < 2:
            return None
        if marker in SOF_MARKERS and i + 9 <= n:
            h, w = struct.unpack(">HH", data[i + 5:i + 9])
            kind = SOF_MARKERS[marker]
        if marker == 0xDA:  # start of scan: skip entropy-coded data
            j = i + 2 + seglen
            while j + 1 < n:
                if data[j] == 0xFF and data[j + 1] not in (0x00,) and not (0xD0 <= data[j + 1] <= 0xD7):
                    break
                j += 1
            i = j
            continue
        i += 2 + seglen
    return None


def find_jpegs(data):
    out = []
    pos = 0
    while True:
        s = data.find(b"\xFF\xD8\xFF", pos)
        if s < 0:
            break
        r = parse_jpeg(data, s)
        if r and r[1]:
            end, w, h, kind = r
            # slot = jpeg + any 0xFF/0x00 padding right after it
            slot_end = end
            while slot_end < len(data) and data[slot_end] == 0xFF:
                slot_end += 1
            if end < slot_end < len(data):
                slot_end -= 1  # keep the last 0xFF: it may start the next resource
            out.append(dict(start=s, end=end, slot_end=slot_end, w=w, h=h, kind=kind))
            pos = end
        else:
            pos = s + 3
    return out


def cmd_list(data):
    imgs = find_jpegs(data)
    if not imgs:
        print("No JPEGs found. The logo may be compressed or in another format (BMP/RGB565/raw).")
        return
    print(f"{'#':>3}  {'offset':>10}  {'size':>8}  {'slot':>8}  {'res':>11}  type")
    for k, im in enumerate(imgs):
        print(f"{k:>3}  0x{im['start']:08X}  {im['end']-im['start']:>8}  "
              f"{im['slot_end']-im['start']:>8}  {im['w']:>5}x{im['h']:<5}  {im['kind']}")
    print("\nThe boot logo is usually the one matching the screen resolution (e.g. 1024x600 or 800x480).")
    # name hints
    for name in (b"POWER_ON", b"LOGO", b"logo", b"BOOT", b"boot", b"upgrade", b".bin", b".BIN"):
        p = data.find(name)
        if p >= 0:
            s = data[max(0, p - 16):p + 32]
            txt = "".join(chr(c) if 32 <= c < 127 else "." for c in s)
            print(f"hint '{name.decode()}' at 0x{p:X}: {txt}")


def cmd_extract(data, outdir):
    os.makedirs(outdir, exist_ok=True)
    for k, im in enumerate(find_jpegs(data)):
        fn = os.path.join(outdir, f"{k:02d}_0x{im['start']:08X}_{im['w']}x{im['h']}.jpg")
        with open(fn, "wb") as f:
            f.write(data[im["start"]:im["end"]])
        print("wrote", fn)


def encode_to_fit(img, w, h, max_bytes):
    img = img.convert("RGB").resize((w, h), Image.LANCZOS)
    for q in range(90, 4, -5):
        buf = io.BytesIO()
        # baseline, no progressive, no optimize tables quirks, 4:2:0 like most stock logos
        img.save(buf, "JPEG", quality=q, progressive=False, optimize=False, subsampling=2)
        b = buf.getvalue()
        if len(b) <= max_bytes:
            return b, q
    return None, None


def cmd_replace(data, index, newimg, out, use_slot):
    imgs = find_jpegs(data)
    if index >= len(imgs):
        sys.exit(f"Index {index} out of range ({len(imgs)} images found).")
    im = imgs[index]
    limit_end = im["slot_end"] if use_slot else im["end"]
    room = limit_end - im["start"]
    jpg, q = encode_to_fit(Image.open(newimg), im["w"], im["h"], room)
    if jpg is None:
        sys.exit(f"Could not fit image into {room} bytes. Use simpler art (flat colours, less detail).")
    pad = room - len(jpg)
    patched = bytearray(data)
    patched[im["start"]:limit_end] = jpg + b"\xFF" * pad
    assert len(patched) == len(data)
    with open(out, "wb") as f:
        f.write(patched)
    print(f"Replaced image #{index} at 0x{im['start']:X}: {im['w']}x{im['h']}, quality {q}, "
          f"{len(jpg)}/{room} bytes (+{pad} bytes 0xFF padding)")
    print(f"Wrote {out} ({len(patched)} bytes, same size as original)")
    print("Sanity check: run 'list' on the new file and confirm the same images/offsets appear.")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    a = sub.add_parser("list"); a.add_argument("fw")
    b = sub.add_parser("extract"); b.add_argument("fw"); b.add_argument("outdir", nargs="?", default="extracted")
    c = sub.add_parser("replace"); c.add_argument("fw"); c.add_argument("index", type=int); c.add_argument("image")
    c.add_argument("-o", "--out", default=None)
    c.add_argument("--use-padding", action="store_true",
                   help="also use the 0xFF padding after the JPEG (only if you're sure it's free space)")
    args = ap.parse_args()
    data = open(args.fw, "rb").read()
    if args.cmd == "list":
        cmd_list(data)
    elif args.cmd == "extract":
        cmd_extract(data, args.outdir)
    else:
        out = args.out or os.path.splitext(args.fw)[0] + "_patched" + os.path.splitext(args.fw)[1]
        cmd_replace(data, args.index, args.image, out, args.use_padding)


if __name__ == "__main__":
    main()
