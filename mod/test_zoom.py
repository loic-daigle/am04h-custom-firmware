#!/usr/bin/env python3
"""test_zoom.py - digital zoom (features/zoom.c) through the firmware's own preview set-up.

The live picture comes from the preview scaler job the display task sets up in 0x88C1 (message
0x65000000). This test runs that real function (sensor 1920x1080, screen 1024x600) with the
scaler registers mapped, and checks the steps and starts it leaves, plus the re-set-up request
our code posts when the level changes.

    python mod/test_zoom.py out/FW_full.bin"""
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
lv = Live(path)
u, s, syms = lv.u, lv.s, lv.syms
for b in (0xd1300000, 0xd1400000):
    try:
        u.mem_map(b, 0x1000)
    except Exception:
        pass
SC = 0xd1300000
def rd(o): return struct.unpack('<I', bytes(u.mem_read(SC + o, 4)))[0]
u.mem_write(0x16e594 + 0x18, struct.pack('<II', 1920, 1080))     # sensor size
lv.state(0x100); lv.cfg(11, 0)
def setup():
    """the display task's preview set-up, as on message 0x65000000 (0x8F46)"""
    s.call(0x88c1, 0, 0, 2, 0, 0, 0x400, 0x258)
    return rd(0x10), rd(0x14), rd(0x18) >> 16, rd(0x1c) >> 16
def zoom(): return s.call(syms["zoom_x1000"] | 1)
def key(i, dur=3): return lv.key(i, dur)
def posts(): return [m for m, a in s.posted if m == 0x65000000]

fx0, fy0, sx0, sy0 = setup()
check(rd(0x08) & 0x1fff == 1023 and fx0 > 0x10000, f"1x: the firmware's own preview job ({fx0 / 65536:.3f}, {fy0 / 65536:.3f}, start {sx0},{sy0})")
n = len(posts())
key(5)
check(zoom() == 1875 and len(posts()) == n + 1, "UP: 1.9x, and the preview is set up again (message 0x65000000)")
fx, fy, sx, sy = setup()
check(abs(fx * 1875 / 1000 - fx0) < 64 and abs(fy * 1875 / 1000 - fy0) < 64, f"1.9x: steps divided by 1.875 ({fx / 65536:.3f}, {fy / 65536:.3f})")
cx0, cy0 = sx0 + fx0 * 512 / 65536, sy0 + fy0 * 300 / 65536
cx, cy = sx + fx * 512 / 65536, sy + fy * 300 / 65536
check(abs(cx - cx0) <= 1.5 and abs(cy - cy0) <= 1.5, f"1.9x: same centre as 1x ({cx:.0f},{cy:.0f} vs {cx0:.0f},{cy0:.0f})")
for _ in range(5): key(5)
fx, fy, sx, sy = setup()
check(zoom() == 4000 and abs(fx * 4 - fx0) < 8, f"UP x5: stops at 4x (step {fx / 65536:.3f}, start {sx},{sy})")
n = len(posts())
lv.u.mem_write(0x16a3a8, b"\x01")                 # recording
key(4)
check(zoom() == 4000 and len(posts()) == n, "while recording: no zoom change, no set-up")
lv.u.mem_write(0x16a3a8, b"\x00")
for _ in range(6): key(4)
check(setup() == (fx0, fy0, sx0, sy0) and zoom() == 1000, "DOWN back to 1x: the firmware's values")
key(5)
lv.state(0x102)
check(setup() == (fx0, fy0, sx0, sy0), "set-up outside the live view (playback): 1x")
lv.state(0x100)
key(4, 40)
check(zoom() == 1875, "hold DOWN: not a zoom step (freeze)")
lv.cfg(11, 1)
check(setup() == (fx0, fy0, sx0, sy0), "setting Off: 1x")
lv.cfg(11, 0)
Live.image(lv.show(1)).save(os.path.splitext(path)[0] + "_zoom.png")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
