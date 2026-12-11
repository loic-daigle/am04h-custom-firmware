#!/usr/bin/env python3
"""test_uvc.py - PC camera JPEG quality (features/uvc.c) through the firmware's own MJPEG
header setup 0x6160C, whose two calls to the quality function 0x6AF5C are hooked.
The luminance table the firmware writes into the JPEG header (DQT at header +0x27) shows the
quality really used: its first entry is 16 at quality 50 (stock), 5 at 85 and 2 at 95.

    python mod/test_uvc.py out/FW_full.bin"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from live import Live  # noqa: E402

fails = 0
def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok

path = sys.argv[1]
syms = {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}
lv = Live(path)
u, s = lv.u, lv.s
ENC = 0x18af28
HDR = 0x1f0000            # scratch for the JPEG header the firmware writes
def w32(a, v): u.mem_write(a, struct.pack('<I', v))
def lum0(): return u.mem_read(HDR + 0x27, 1)[0]
def encode(q=50):
    u.mem_write(0x18bda8, b"\0\0")       # the firmware skips the work when the quality is cached
    u.mem_write(HDR, bytes(0x100))
    s.call(0x6160d, q, q, HDR)            # firmware: MJPEG header with quality q (stock 50)
    return lum0()
def stream(on): w32(syms["streaming"], on)
def setting(v): s.call(syms["cfg_set"] | 1, 12, v)

w32(ENC + 0x38, 0x96000); w32(ENC + 0x58, 1280); w32(ENC + 0x5c, 720)
stream(0); setting(0)
check(encode() == 16, f"not streaming: photos / videos keep the firmware quality 50 ({lum0()})")
stream(1)
check(encode() == 5, f"PC camera, High: quality 85 ({lum0()})")
setting(2)
check(encode() == 2, f"PC camera, Max with the 600 KB buffer: quality 95 ({lum0()})")
w32(ENC + 0x38, 0x57800)
check(encode() == 5, f"PC camera, Max with the 350 KB buffer: capped at 85 ({lum0()})")
setting(1)
check(encode() == 16, f"PC camera, Stock: firmware quality ({lum0()})")
u.mem_write(syms["have_log"], b"\1")    # set by the UVC start hook (posts to the OS, not run here)
buf = 0x1f1000
s.call(syms["uvc_info"] | 1, buf)
txt = bytes(u.mem_read(buf, 48)).split(b"\0")[0].decode()
check(txt == "PC camera 1280x720 q50>50 buf 350K", f"Version page line: '{txt}'")
stream(0); setting(0)
check(encode() == 16, "streaming stopped: firmware quality again")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
