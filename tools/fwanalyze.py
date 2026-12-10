#!/usr/bin/env python3
"""
fwanalyze.py - first-pass analysis of a Generalplus (GPCV) SPI flash dump.

Usage:
    python fwanalyze.py dump1.bin            -> writes dump1_analysis/
    python fwanalyze.py dump1.bin -o outdir

What it produces (in the output folder):
    report.md        summary: layout, images, resources, free space, interesting strings
    map.png          visual map of the flash (1 pixel row = 4 KB block, coloured by type)
    regions.csv      every 4 KB block with its type and entropy
    strings.txt      all ASCII / UTF-16 strings with offsets (menu text lives here)
    extracted/       JPEGs, GPZP blobs, WAV/BMP/PNG found in the dump
    header.txt       hex dump of the first 512 bytes (boot header / vector table)

Requires: pip install pillow
"""
import argparse
import csv
import math
import os
import re
import struct
from collections import Counter

try:
    from PIL import Image, ImageDraw
except ImportError:
    Image = None

BLOCK = 4096


# ------------------------------------------------------------------ helpers
def entropy(buf):
    if not buf:
        return 0.0
    c = Counter(buf)
    n = len(buf)
    return -sum(v / n * math.log2(v / n) for v in c.values())


def hexdump(data, base=0, width=16):
    lines = []
    for i in range(0, len(data), width):
        chunk = data[i:i + width]
        hx = " ".join(f"{b:02X}" for b in chunk)
        asc = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append(f"{base + i:08X}  {hx:<{width * 3}} {asc}")
    return "\n".join(lines)


def human(n):
    for unit in ("B", "KB", "MB"):
        if n < 1024:
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1024
    return f"{n:.1f} GB"


# ------------------------------------------------------------- classification
def arm_score(buf):
    """Fraction of aligned 32-bit words that look like ARM (cond=AL) instructions."""
    n = len(buf) // 4
    if n == 0:
        return 0.0
    hits = 0
    for i in range(n):
        w = struct.unpack_from("<I", buf, i * 4)[0]
        if (w >> 28) == 0xE:
            hits += 1
    return hits / n


def thumb_score(buf):
    """Rough Thumb detector: common push/pop/bl/mov opcodes."""
    n = len(buf) // 2
    if n == 0:
        return 0.0
    hits = 0
    for i in range(n):
        h = struct.unpack_from("<H", buf, i * 2)[0]
        if (h & 0xFE00) in (0xB400, 0xBC00) or (h & 0xF800) in (0xF000, 0xF800, 0x2000, 0x6800, 0x6000, 0x4600 & 0xF800):
            hits += 1
    return hits / n


def classify(buf):
    if buf.count(0xFF) == len(buf):
        return "empty_ff", 0.0
    if buf.count(0x00) == len(buf):
        return "zero", 0.0
    e = entropy(buf)
    a = arm_score(buf)
    if buf.count(0xFF) > len(buf) * 0.85:
        return "mostly_empty", e
    if a > 0.30 and e > 3.0:
        return "arm_code", e
    if e > 7.5:
        return "compressed", e
    printable = sum(1 for b in buf if 32 <= b < 127 or b in (0, 10, 13))
    if printable > len(buf) * 0.75:
        return "text", e
    if thumb_score(buf) > 0.25 and 5.0 < e < 7.3:
        return "thumb_code?", e
    return "data", e


COLOURS = {
    "empty_ff": (40, 40, 46),
    "mostly_empty": (70, 70, 80),
    "zero": (20, 20, 20),
    "arm_code": (60, 170, 255),
    "thumb_code?": (120, 120, 255),
    "compressed": (255, 150, 40),
    "text": (90, 220, 120),
    "data": (200, 200, 200),
    "jpeg": (255, 80, 80),
    "gpzp": (255, 210, 0),
}


# ------------------------------------------------------------------ finders
SOF = {0xC0: "baseline", 0xC1: "extended", 0xC2: "progressive"}


def parse_jpeg(data, start):
    if data[start:start + 3] != b"\xFF\xD8\xFF":
        return None
    i, n = start + 2, len(data)
    w = h = None
    kind = "?"
    while i + 4 <= n:
        if data[i] != 0xFF:
            return None
        m = data[i + 1]
        if m == 0xFF:
            i += 1
            continue
        if m == 0xD9:
            return i + 2, w, h, kind
        if m == 0x01 or 0xD0 <= m <= 0xD7:
            i += 2
            continue
        seg = struct.unpack(">H", data[i + 2:i + 4])[0]
        if seg < 2:
            return None
        if m in SOF and i + 9 <= n:
            h, w = struct.unpack(">HH", data[i + 5:i + 9])
            kind = SOF[m]
        if m == 0xDA:
            j = i + 2 + seg
            while j + 1 < n:
                if data[j] == 0xFF and data[j + 1] != 0x00 and not (0xD0 <= data[j + 1] <= 0xD7):
                    break
                j += 1
            i = j
            continue
        i += 2 + seg
    return None


def find_jpegs(data):
    out, pos = [], 0
    while True:
        s = data.find(b"\xFF\xD8\xFF", pos)
        if s < 0:
            break
        r = parse_jpeg(data, s)
        if r and r[1]:
            end, w, h, kind = r
            slot = end
            while slot < len(data) and data[slot] == 0xFF:
                slot += 1
            if end < slot < len(data):
                slot -= 1  # keep the last 0xFF: it may be the first byte of the next marker
            out.append(dict(start=s, end=end, slot_end=slot, w=w, h=h, kind=kind))
            pos = end
        else:
            pos = s + 3
    return out


def find_magic(data, magic):
    out, pos = [], 0
    while True:
        p = data.find(magic, pos)
        if p < 0:
            return out
        out.append(p)
        pos = p + 1


def find_riff(data):
    out = []
    for p in find_magic(data, b"RIFF"):
        if p + 12 <= len(data):
            size = struct.unpack_from("<I", data, p + 4)[0] + 8
            fmt = data[p + 8:p + 12]
            if 12 < size <= len(data) - p and fmt in (b"WAVE", b"AVI "):
                out.append(dict(start=p, end=p + size, fmt=fmt.decode()))
    return out


def find_bmp(data):
    out = []
    for p in find_magic(data, b"BM"):
        if p + 30 > len(data):
            continue
        size, _, off, hdr = struct.unpack_from("<IIII", data, p + 2)
        if hdr in (40, 108, 124) and 54 <= off < size <= len(data) - p and size < 4 * 1024 * 1024:
            w, h, planes, bpp = struct.unpack_from("<iiHH", data, p + 18)
            if planes == 1 and bpp in (1, 4, 8, 16, 24, 32) and 0 < w < 4096 and 0 < abs(h) < 4096:
                out.append(dict(start=p, end=p + size, w=w, h=abs(h), bpp=bpp))
    return out


def find_png(data):
    out = []
    for p in find_magic(data, b"\x89PNG\r\n\x1a\n"):
        e = data.find(b"IEND", p)
        if e > 0:
            w, h = struct.unpack_from(">II", data, p + 16)
            out.append(dict(start=p, end=e + 8, w=w, h=h))
    return out


def find_gpzp(data):
    """GPZP = Generalplus compressed resource (UI sprites). Size unknown -> extract up to next resource/padding."""
    hits = find_magic(data, b"GPZP")
    out = []
    for i, p in enumerate(hits):
        nxt = hits[i + 1] if i + 1 < len(hits) else len(data)
        end = p
        # stop at a long FF run or next GPZP
        ff = data.find(b"\xFF" * 64, p + 4)
        end = min(nxt, ff if ff > 0 else len(data))
        head = data[p:p + 32]
        out.append(dict(start=p, end=end, head=head))
    return out


def find_strings(data, minlen=4):
    res = []
    for m in re.finditer(rb"[\x20-\x7e]{%d,}" % minlen, data):
        res.append((m.start(), "ascii", m.group().decode("ascii")))
    for m in re.finditer(rb"(?:[\x20-\x7e]\x00){%d,}" % minlen, data):
        res.append((m.start(), "utf16", m.group().decode("utf-16le")))
    res.sort()
    return res


def free_runs(data, minlen=4096):
    runs, i, n = [], 0, len(data)
    while i < n:
        if data[i] == 0xFF:
            j = i
            while j < n and data[j] == 0xFF:
                j += 1
            if j - i >= minlen:
                runs.append((i, j - i))
            i = j
        else:
            i += 1
    return runs


INTERESTING = re.compile(
    r"(upgrade|update|logo|power|version|ver\.?|v\d+\.\d|20\d{6}|gp_|cardvr|generalplus|gplus|"
    r"menu|setting|language|english|resolution|1080|720|exposure|white|bright|"
    r"microscope|annlov|tomlov|hdmi|uvc|msdc|camera|sensor|gc\d{4}|sc\d{4}|ov\d{4}|"
    r"\.jpg|\.bmp|\.wav|\.bin|\.avi|\.mp4|\.mov|dcim|lane|adas|parking|gps)",
    re.I,
)


# ------------------------------------------------------------------- main
def analyse(path, outdir):
    data = open(path, "rb").read()
    os.makedirs(outdir, exist_ok=True)
    ex = os.path.join(outdir, "extracted")
    os.makedirs(ex, exist_ok=True)

    # block map
    blocks = []
    for off in range(0, len(data), BLOCK):
        t, e = classify(data[off:off + BLOCK])
        blocks.append([off, t, e])

    jpegs = find_jpegs(data)
    gpzp = find_gpzp(data)
    riff = find_riff(data)
    bmps = find_bmp(data)
    pngs = find_png(data)
    strings = find_strings(data)
    free = free_runs(data)

    # overlay resource types on the map
    def mark(start, end, label):
        for b in blocks:
            if b[0] < end and b[0] + BLOCK > start:
                b[1] = label

    for j in jpegs:
        mark(j["start"], j["end"], "jpeg")
    for g in gpzp:
        mark(g["start"], g["end"], "gpzp")

    # merge consecutive blocks into regions
    regions = []
    for off, t, e in blocks:
        if regions and regions[-1]["type"] == t:
            regions[-1]["end"] = off + BLOCK
            regions[-1]["e"].append(e)
        else:
            regions.append(dict(start=off, end=off + BLOCK, type=t, e=[e]))

    # extraction
    for k, j in enumerate(jpegs):
        open(os.path.join(ex, f"jpg_{k:02d}_0x{j['start']:06X}_{j['w']}x{j['h']}.jpg"), "wb").write(data[j["start"]:j["end"]])
    for k, g in enumerate(gpzp):
        open(os.path.join(ex, f"gpzp_{k:03d}_0x{g['start']:06X}.bin"), "wb").write(data[g["start"]:g["end"]])
    for k, r in enumerate(riff):
        open(os.path.join(ex, f"riff_{k:02d}_0x{r['start']:06X}.{'wav' if r['fmt']=='WAVE' else 'avi'}"), "wb").write(data[r["start"]:r["end"]])
    for k, b in enumerate(bmps):
        open(os.path.join(ex, f"bmp_{k:02d}_0x{b['start']:06X}_{b['w']}x{b['h']}.bmp"), "wb").write(data[b["start"]:b["end"]])
    for k, p in enumerate(pngs):
        open(os.path.join(ex, f"png_{k:02d}_0x{p['start']:06X}.png"), "wb").write(data[p["start"]:p["end"]])

    # strings file
    with open(os.path.join(outdir, "strings.txt"), "w", encoding="utf-8") as f:
        for off, kind, s in strings:
            f.write(f"0x{off:06X}  {kind:5s}  {s}\n")

    # header
    with open(os.path.join(outdir, "header.txt"), "w") as f:
        f.write(hexdump(data[:512]))

    # csv
    with open(os.path.join(outdir, "regions.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["offset", "type", "entropy"])
        for off, t, e in blocks:
            w.writerow([f"0x{off:06X}", t, f"{e:.2f}"])

    # map image: 1 row per block, 16 blocks wide -> each row = 64 KB
    if Image:
        cols = 16
        rows = math.ceil(len(blocks) / cols)
        cell = 14
        img = Image.new("RGB", (cols * cell + 90, rows * cell + 140), (15, 15, 18))
        d = ImageDraw.Draw(img)
        for i, (off, t, e) in enumerate(blocks):
            x, y = 80 + (i % cols) * cell, 10 + (i // cols) * cell
            d.rectangle([x, y, x + cell - 2, y + cell - 2], fill=COLOURS.get(t, (255, 0, 255)))
            if i % cols == 0:
                d.text((4, y), f"0x{off:06X}", fill=(160, 160, 170))
        ly = rows * cell + 20
        for k, (name, col) in enumerate(COLOURS.items()):
            x = 10 + (k % 3) * 100
            yy = ly + (k // 3) * 18
            d.rectangle([x, yy, x + 12, yy + 12], fill=col)
            d.text((x + 16, yy), name, fill=(220, 220, 220))
        img.save(os.path.join(outdir, "map.png"))

    # report
    size = len(data)
    counts = Counter(t for _, t, _ in blocks)
    interesting = [s for s in strings if INTERESTING.search(s[2])]
    first_word = struct.unpack_from("<I", data, 0)[0] if size >= 4 else 0
    r = []
    r.append(f"# Firmware analysis: `{os.path.basename(path)}`\n")
    r.append(f"- Size: **{size} bytes ({human(size)})**")
    r.append(f"- First word: `0x{first_word:08X}`" + ("  (ARM branch: likely a vector table / boot code)" if (first_word >> 24) == 0xEA else ""))
    r.append(f"- Free space (0xFF runs >= 4 KB): **{human(sum(l for _, l in free))}** in {len(free)} runs")
    r.append("")
    r.append("## Block types (4 KB blocks)\n")
    r.append("| Type | Blocks | Size |\n|---|---|---|")
    for t, c in counts.most_common():
        r.append(f"| {t} | {c} | {human(c * BLOCK)} |")
    r.append("\n## Layout (merged regions)\n")
    r.append("| Start | End | Size | Type | Avg entropy |\n|---|---|---|---|---|")
    for g in regions:
        r.append(f"| 0x{g['start']:06X} | 0x{g['end']:06X} | {human(g['end'] - g['start'])} | {g['type']} | {sum(g['e']) / len(g['e']):.2f} |")
    r.append("\n## JPEG images (boot/shutdown logos, backgrounds)\n")
    if jpegs:
        r.append("| # | Offset | Size | Slot (incl. FF padding) | Resolution | Type |\n|---|---|---|---|---|---|")
        for k, j in enumerate(jpegs):
            r.append(f"| {k} | 0x{j['start']:06X} | {j['end'] - j['start']} | {j['slot_end'] - j['start']} | {j['w']}x{j['h']} | {j['kind']} |")
    else:
        r.append("None found.")
    r.append(f"\n## GPZP resources (compressed UI sprites): {len(gpzp)}\n")
    for k, g in enumerate(gpzp[:40]):
        r.append(f"- #{k} at 0x{g['start']:06X}, ~{g['end'] - g['start']} bytes, header `{g['head'][:16].hex(' ')}`")
    if len(gpzp) > 40:
        r.append(f"- ... {len(gpzp) - 40} more (all extracted)")
    r.append("\n## Other embedded files\n")
    for x in riff:
        r.append(f"- {x['fmt']} at 0x{x['start']:06X}, {x['end'] - x['start']} bytes")
    for x in bmps:
        r.append(f"- BMP {x['w']}x{x['h']} {x['bpp']}bpp at 0x{x['start']:06X}")
    for x in pngs:
        r.append(f"- PNG {x['w']}x{x['h']} at 0x{x['start']:06X}")
    if not (riff or bmps or pngs):
        r.append("None found.")
    r.append("\n## Free space (largest 0xFF runs)\n")
    for off, ln in sorted(free, key=lambda t: -t[1])[:10]:
        r.append(f"- 0x{off:06X} - 0x{off + ln:06X}: {human(ln)}")
    r.append(f"\n## Interesting strings ({len(interesting)} of {len(strings)}; all in strings.txt)\n")
    r.append("```")
    for off, kind, s in interesting[:300]:
        r.append(f"0x{off:06X} {kind:5s} {s[:100]}")
    r.append("```")
    r.append("\n## First 128 bytes\n```\n" + hexdump(data[:128]) + "\n```")
    open(os.path.join(outdir, "report.md"), "w", encoding="utf-8").write("\n".join(r))

    print(f"Analysed {path} ({human(size)})")
    print(f"  JPEGs: {len(jpegs)}  GPZP: {len(gpzp)}  WAV/AVI: {len(riff)}  BMP: {len(bmps)}  PNG: {len(pngs)}")
    print(f"  strings: {len(strings)} ({len(interesting)} interesting)  free: {human(sum(l for _, l in free))}")
    for t, c in counts.most_common():
        print(f"  {t:13s} {human(c * BLOCK)}")
    print(f"Output: {outdir}{os.sep}report.md, map.png, strings.txt, extracted/")


def main():
    ap = argparse.ArgumentParser(description="Analyse a Generalplus SPI flash dump")
    ap.add_argument("dump")
    ap.add_argument("-o", "--out")
    a = ap.parse_args()
    out = a.out or os.path.splitext(a.dump)[0] + "_analysis"
    analyse(a.dump, out)


if __name__ == "__main__":
    main()
