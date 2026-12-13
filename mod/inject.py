#!/usr/bin/env python3
"""inject.py - compile our C code, put it in the code cave and redirect firmware calls to it.

    python mod/inject.py base_full.bin out_full.bin mod/src/file.c [...] --hook 0x197a4=hook_footer_ok

--hook CALLSITE=SYMBOL   the BL instruction at CALLSITE (must currently be a BL) now calls SYMBOL
--expect CALLSITE=TARGET optional: refuse unless that BL currently targets TARGET (default: any BL)

Safety checks (the build fails if any is not met):
  * the cave 0xB4B50-0xBA4A0 holds only zeros or a previous injection (nothing else is overwritten)
  * the blob fits the cave; nothing outside the cave and the patched BLs changes in the code
  * every patched site really was a BL; the new BL decodes back to the intended target
  * code recompressed with fixed-Huffman blocks only, CRC/size checked, stream ends <= 0x7D000
  * flash identical outside the code stream
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))
from gpres import gpzp_compress, gpzp_decompress, SD_IMAGE_END  # noqa: E402
from deflate_inspect import inspect  # noqa: E402

CODE_AT = 0x10200
# The app header at 0x10000 declares 0x7C8 sectors (0xF9000 bytes): the bootloader reads the app
# area 0x10000-0x109000 as one block (it does not know the compressed size). The stock stream ends
# at 0x7CB53 and the rest of that block is zeros, so the stream may grow up to the block end.
CODE_LIMIT = 0x108E00
CAVE_START, CAVE_END = 0xB4B50, 0xBA4A0
# Second cave: the stock USB-host stack (usbh_*, OHCI, hub), which nothing can ever call: no branch,
# pointer word, adr or movw/movt anywhere in the image refers into it, and recursive-descent
# disassembly from every root never reaches it (docs/dead_code.md, tools/deadcode/).
# Its stock bytes are checked by hash before we overwrite them.
# More caves in the same dead stack. Each: (output section in cave.ld, start, end, SHA1 of the stock
# bytes). They hold code and constants only (the stock bytes are there until we write them).
EXTRA_CAVES = [
    (".text2", 0x72270, 0x731B8, "66d857c558c097f98c5494631ecb52ba43fab7a5"),   # usbh_* core
    (".text3", 0x71E4C, 0x7221E, "cc03ded32f15164a1c03b3173095ff5865b7df0a"),   # usbh_disconnect_device
    (".text4", 0x73588, 0x73944, "f18036031ec5dc6a31d53331a8c4e72b274d290d"),   # hub port enable/disable
    (".text5", 0x75154, 0x75458, "f3fb1f0b70ef734d453e9dc05b27716b1f1ba4c4"),
    (".text8", 0x7AE90, 0x7B360, "64c57d88d506c342a37eb336d755d6973ba38f8d"),   # dashcam GPS helpers (with the GPS parser of cave 6)
    (".text7", 0x48A44, 0x48E38, "e91b14ac1933ea21c82522456234c4e847dd6e06"),   # unused FreeRTOS task-notify functions
    (".text6", 0x75C2C, 0x75EF8, "cbb1bbc60730f715c263055ca31f35508876571c"),   # dashcam GPS (LIGOGPSINFO) parser
]


def in_extra(v):
    return any(s <= v < e for _, s, e, _ in EXTRA_CAVES)
CFLAGS = ["-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=soft", "-Os", "-ffreestanding", "-fno-builtin",
          "-nostdlib", "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
          "-fno-common", "-fno-pic"]


def branch_kind(code, at):
    """'bl' (T1 BL), 'b' (T4 B.W, tail call) or None."""
    h1, h2 = struct.unpack_from("<HH", code, at)
    if (h1 & 0xF800) != 0xF000:
        return None
    return {0xD000: "bl", 0x9000: "b"}.get(h2 & 0xD000)


def bl_decode(code, at):
    h1, h2 = struct.unpack_from("<HH", code, at)
    if branch_kind(code, at) is None:
        return None
    s = (h1 >> 10) & 1
    imm10, imm11 = h1 & 0x3FF, h2 & 0x7FF
    j1, j2 = (h2 >> 13) & 1, (h2 >> 11) & 1
    i1, i2 = 1 - (j1 ^ s), 1 - (j2 ^ s)
    off = (s << 24) | (i1 << 23) | (i2 << 22) | (imm10 << 12) | (imm11 << 1)
    if s:
        off -= 1 << 25
    return at + 4 + off


def bl_encode(at, target, kind="bl"):
    off = (target & ~1) - (at + 4)
    assert -(1 << 24) <= off < (1 << 24) and off % 2 == 0, "BL out of range"
    off &= (1 << 25) - 1
    s = (off >> 24) & 1
    i1, i2 = (off >> 23) & 1, (off >> 22) & 1
    j1, j2 = (1 - i1) ^ s, (1 - i2) ^ s
    h1 = 0xF000 | (s << 10) | ((off >> 12) & 0x3FF)
    h2 = (0xD000 if kind == "bl" else 0x9000) | (j1 << 13) | (j2 << 11) | ((off >> 1) & 0x7FF)
    return struct.pack("<HH", h1, h2)


def compile_blob(sources, keep=(), defines=()):
    tmp = tempfile.mkdtemp()
    objs = []
    for s in sources:
        o = os.path.join(tmp, os.path.basename(s) + ".o")
        subprocess.run(["arm-none-eabi-gcc", *CFLAGS, *[f"-D{d}" for d in defines], "-I", HERE, "-c", s, "-o", o], check=True)
        objs.append(o)
    elf = os.path.join(tmp, "mod.elf")
    subprocess.run(["arm-none-eabi-gcc", "-mcpu=cortex-m4", "-mthumb", "-nostdlib", "-T",
                    os.path.join(HERE, "cave.ld"), *objs, "-o", elf, "-lgcc",
                    "-Wl,--gc-sections,-Map," + os.path.join(tmp, "mod.map"),
                    *[f"-Wl,--undefined={k}" for k in keep]], check=True)
    syms = {}
    for line in subprocess.run(["arm-none-eabi-nm", elf], check=True, capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if len(p) == 3:
            syms[p[2]] = int(p[0], 16)
    binf = os.path.join(tmp, "mod.bin")
    subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", "-j", ".data", elf, binf], check=True)
    blob = open(binf, "rb").read()
    for sec, *_ in EXTRA_CAVES:
        b = os.path.join(tmp, "mod" + sec + ".bin")
        subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", sec, elf, b], check=True)
        syms["__blob" + sec + "__"] = open(b, "rb").read() if os.path.exists(b) else b""
    hdr = subprocess.run(["arm-none-eabi-objdump", "-h", elf], check=True, capture_output=True, text=True).stdout
    return blob, syms, elf, hdr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("base"); ap.add_argument("out"); ap.add_argument("sources", nargs="+")
    ap.add_argument("--hook", action="append", default=[])
    ap.add_argument("--expect", action="append", default=[])
    ap.add_argument("-D", dest="defines", action="append", default=[], help="C define, e.g. SC_NUM=3")
    ap.add_argument("--keep", action="append", default=[], help="keep this symbol (not called by a hook)")
    ap.add_argument("--assets", help="asset pack written to flash 0x109000 (outside the app area)")
    a = ap.parse_args()

    fw = open(a.base, "rb").read()
    stock, used = gpzp_decompress(fw, CODE_AT)
    code = bytearray(stock)
    blob, syms, elf, hdr = compile_blob(a.sources, keep=sorted({h.split('=')[1] for h in a.hook} | set(a.keep)), defines=a.defines)
    import hashlib
    extra = {}
    for sec, c0, c1, sha in EXTRA_CAVES:
        bx = syms.pop("__blob" + sec + "__")
        assert len(bx) <= c1 - c0, f"cave {sec} overflow"
        side = a.base + ".cave" + sec[5:]
        prevx = open(side, "rb").read() if os.path.exists(side) else None
        cur = bytes(code[c0:c1])
        assert hashlib.sha1(cur).hexdigest() == sha or (prevx is not None and cur.rstrip(b"\0") == prevx.rstrip(b"\0")), \
            f"cave {sec} at {c0:#x} holds unknown data: refusing"
        code[c0:c1] = b"\0" * (c1 - c0)
        code[c0:c0 + len(bx)] = bx
        extra[sec] = bx
        print(f"blob{sec[5:]} {len(bx)} bytes at {c0:#x} (free {c1 - c0 - len(bx)})")
    end = CAVE_START + len(blob)
    print(f"blob {len(blob)} bytes at {CAVE_START:#x}-{end:#x} (cave free {CAVE_END - CAVE_START})")
    assert end <= CAVE_END, "blob does not fit the cave"
    hi = max(v for v in syms.values() if CAVE_START <= v < 0x100000)
    assert hi < CAVE_END, f"symbol past cave end {hi:#x}"
    cave = bytes(code[CAVE_START:CAVE_END])
    # the cave must be zeros (first injection) - previous injections are replaced as a whole
    prev = open(a.base + ".cave", "rb").read() if os.path.exists(a.base + ".cave") else b""
    assert cave == b"\0" * len(cave) or cave.rstrip(b"\0") == prev.rstrip(b"\0"), \
        "cave contains unknown data: refusing"
    code[CAVE_START:CAVE_END] = b"\0" * (CAVE_END - CAVE_START)
    code[CAVE_START:end] = blob

    patched = {}
    expects = {int(k, 16): int(v, 16) for k, v in (e.split("=") for e in a.expect)}
    for h in a.hook:
        site, sym = h.split("=")
        site = int(site, 16)
        cur = bl_decode(stock, site)
        assert cur is not None, f"{site:#x} is not a BL / B.W"
        if site in expects:
            assert (cur | 1) == (expects[site] | 1), f"{site:#x} calls {cur:#x}, expected {expects[site]:#x}"
        tgt = syms[sym] | 1
        kind = branch_kind(stock, site)
        code[site:site + 4] = bl_encode(site, tgt, kind)
        assert bl_decode(code, site) == tgt & ~1 and branch_kind(code, site) == kind
        patched[site] = (cur, tgt)
        print(f"{kind.upper():2s} {site:#x}: {cur:#x} -> {sym} @ {tgt & ~1:#x}")

    # only the cave and the patched BLs may differ
    for i in range(len(stock)):
        if stock[i] != code[i] and not (CAVE_START <= i < CAVE_END) and not in_extra(i) \
                and not any(s <= i < s + 4 for s in patched):
            raise SystemExit(f"unexpected change at {i:#x}")

    packed = gpzp_compress(bytes(code))
    old_end = CODE_AT + 4 + used + 8
    new_end = CODE_AT + len(packed)
    assert new_end <= CODE_LIMIT, f"code stream ends at {new_end:#x}"
    assert all(b == 0 for b in fw[old_end:max(old_end, new_end)])
    out = bytearray(fw)
    out[CODE_AT:max(old_end, new_end)] = b"\0" * (max(old_end, new_end) - CODE_AT)
    out[CODE_AT:new_end] = packed
    out = bytes(out)
    back, u = gpzp_decompress(out, CODE_AT)
    crc, size = struct.unpack_from("<II", out, CODE_AT + 4 + u)
    blk, maxdist, _, _, _ = inspect(out, CODE_AT + 4)
    assert back == bytes(code) and crc == zlib.crc32(back) & 0xFFFFFFFF and size == len(back)
    assert {b[0] for b in blk} == {1} and maxdist <= 32768
    PACK_AT, PACK_END = 0x109000, 0x140000
    if a.assets:
        blob_a = open(a.assets, "rb").read()
        assert blob_a[:4] == b"MODP" and len(blob_a) <= PACK_END - PACK_AT, "bad asset pack"
        old = out[PACK_AT:PACK_END]
        assert old == b"\0" * len(old) or old[:4] == b"MODP", "asset area holds unknown data"
        out = bytearray(out)
        out[PACK_AT:PACK_END] = b"\0" * (PACK_END - PACK_AT)
        out[PACK_AT:PACK_AT + len(blob_a)] = blob_a
        out = bytes(out)
        print(f"asset pack {len(blob_a)} B at {PACK_AT:#x}")
    assert out[:CODE_AT] == fw[:CODE_AT] and out[0x10000:0x10200] == fw[0x10000:0x10200]
    assert out[CODE_LIMIT:PACK_AT] == fw[CODE_LIMIT:PACK_AT] and out[PACK_END:] == fw[PACK_END:]
    open(a.out, "wb").write(out)
    open(a.out + ".cave", "wb").write(blob)
    for sec, bx in extra.items():
        open(a.out + ".cave" + sec[5:], "wb").write(bx)
    with open(a.out + ".syms", "w") as f:   # symbol table of our code (tests, debugging)
        for k, v in sorted(syms.items(), key=lambda kv: kv[1]):
            if CAVE_START <= v < CAVE_END or in_extra(v):
                f.write(f"{v:#x} {k}\n")
    open(a.out.replace("_full.bin", "") + "_gp_cardvr_upgrade.bin", "wb").write(out[:SD_IMAGE_END])
    print(f"ok: code stream ends {new_end:#x}, fixed Huffman, CRC ok -> {a.out}")
    return out, code, syms


if __name__ == "__main__":
    main()
