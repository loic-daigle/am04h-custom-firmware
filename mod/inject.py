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
CAVE2_START, CAVE2_END = 0x72270, 0x731B8
CAVE2_STOCK_SHA1 = "66d857c558c097f98c5494631ecb52ba43fab7a5"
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
    bin2 = os.path.join(tmp, "mod2.bin")
    subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text2", elf, bin2], check=True)
    syms["__blob2__"] = open(bin2, "rb").read() if os.path.exists(bin2) else b""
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
    blob2 = syms.pop("__blob2__")
    assert len(blob2) <= CAVE2_END - CAVE2_START, "second cave overflow"
    import hashlib
    prev2 = open(a.base + ".cave2", "rb").read() if os.path.exists(a.base + ".cave2") else None
    cur2 = bytes(code[CAVE2_START:CAVE2_END])
    assert hashlib.sha1(cur2).hexdigest() == CAVE2_STOCK_SHA1 or \
        (prev2 is not None and cur2.rstrip(b"\0") == prev2.rstrip(b"\0")), "second cave holds unknown data: refusing"
    code[CAVE2_START:CAVE2_END] = b"\0" * (CAVE2_END - CAVE2_START)
    code[CAVE2_START:CAVE2_START + len(blob2)] = blob2
    print(f"blob2 {len(blob2)} bytes at {CAVE2_START:#x} (second cave free {CAVE2_END - CAVE2_START - len(blob2)})")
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
        if stock[i] != code[i] and not (CAVE_START <= i < CAVE_END) and not (CAVE2_START <= i < CAVE2_END) \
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
    open(a.out + ".cave2", "wb").write(blob2)
    with open(a.out + ".syms", "w") as f:   # symbol table of our code (tests, debugging)
        for k, v in sorted(syms.items(), key=lambda kv: kv[1]):
            if CAVE_START <= v < CAVE_END or CAVE2_START <= v < CAVE2_END:
                f.write(f"{v:#x} {k}\n")
    open(a.out.replace("_full.bin", "") + "_gp_cardvr_upgrade.bin", "wb").write(out[:SD_IMAGE_END])
    print(f"ok: code stream ends {new_end:#x}, fixed Huffman, CRC ok -> {a.out}")
    return out, code, syms


if __name__ == "__main__":
    main()
