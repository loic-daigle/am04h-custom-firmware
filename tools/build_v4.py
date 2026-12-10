#!/usr/bin/env python3
"""build_v4.py - v3 theme + coloured camera-view icons (battery, SD) + 3-colour menu/tab/camera icons."""
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import menu_icons as M  # noqa: E402
import osd_icons as O  # noqa: E402
from deflate_inspect import inspect  # noqa: E402
from gpres import SD_IMAGE_END, gpzp_compress, gpzp_decompress  # noqa: E402

CODE_AT, CODE_LIMIT = 0x10200, 0x7D000


def build(base_path, out_full, out_sd):
    fw = open(base_path, "rb").read()
    stock_code, used = gpzp_decompress(fw, CODE_AT)
    code = bytearray(stock_code)
    blocks = {}
    osd = O.build_icons()
    for off, name in O.ICONS.items():               # battery + SD (colour allowed, camera view only)
        blocks[off] = O.to_rgb565_block(*osd[name])
    blocks.update(M.build_all())                    # menu icons, setup tab, photo/video (3 colours only)
    # no two blocks may overlap
    spans = sorted((off, off + len(raw)) for off, raw in blocks.items())
    for (a0, a1), (b0, b1) in zip(spans, spans[1:]):
        assert a1 <= b0, f"overlap {a0:#x}-{a1:#x} / {b0:#x}"
    for off, raw in blocks.items():
        assert len(raw) in (2048, 4096)
        code[off:off + len(raw)] = raw
    # 3-colour rule for everything coming from menu_icons (menus, tabs, footer)
    for off in list(M.MENU_ICONS) + list(M.TAB_ICONS) + list(M.FOOTER_ICONS) + [M.MODE_ICON_AT]:
        n = len(blocks[off]) // 2
        vals = set(struct.unpack_from("<%dH" % n, code, off))
        assert vals <= {0xFFFF, 0x0000, 0x8C71}, (hex(off), vals)
    packed = gpzp_compress(bytes(code))
    old_end = CODE_AT + 4 + used + 8
    end = CODE_AT + len(packed)
    assert end <= CODE_LIMIT, f"code stream ends at {end:#x} > {CODE_LIMIT:#x}"
    assert all(b == 0 for b in fw[old_end:end])
    out = bytearray(fw)
    out[CODE_AT:old_end] = b"\x00" * (old_end - CODE_AT)
    out[CODE_AT:end] = packed
    out = bytes(out)
    back, u = gpzp_decompress(out, CODE_AT)
    crc, size = struct.unpack_from("<II", out, CODE_AT + 4 + u)
    blk, maxdist, _, _, _ = inspect(out, CODE_AT + 4)
    assert back == bytes(code) and crc == (zlib.crc32(back) & 0xFFFFFFFF) and size == len(back)
    assert {b[0] for b in blk} == {1} and maxdist <= 32768
    diff = [i for i in range(len(stock_code)) if stock_code[i] != back[i]]
    assert all(any(o <= i < o + len(blocks[o]) for o in blocks) for i in diff)
    assert out[:CODE_AT] == fw[:CODE_AT] and out[CODE_LIMIT:] == fw[CODE_LIMIT:]
    open(out_full, "wb").write(out)
    open(out_sd, "wb").write(out[:SD_IMAGE_END])
    print(f"icons patched: {len(blocks)}  code end {end:#x} (limit {CODE_LIMIT:#x})  fixed blocks only, CRC ok")
    return blocks, stock_code


if __name__ == "__main__":
    build(sys.argv[1], sys.argv[2], sys.argv[3])
