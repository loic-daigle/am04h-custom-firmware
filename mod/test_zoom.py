#!/usr/bin/env python3
"""test_zoom.py - digital zoom (features/zoom.c) on the real display path and key handlers.
The preview scaler registers are given the values the firmware's 0x88C1 writes for the
1920x1080 sensor -> 1024x600 screen; UP/DOWN must change only steps and starts, centred, and
put the firmware's values back at 1x, outside the live view and when the setting is Off.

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
syms = {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}
lv = Live(path)
u, s = lv.u, lv.s
SC = 0xd1300000
try:
    u.mem_map(SC, 0x1000)
except Exception:
    pass
def rd(o): return struct.unpack('<I', bytes(u.mem_read(SC + o, 4)))[0]
def wr(o, v): u.mem_write(SC + o, struct.pack('<I', v))
BASE = {0x10: (1920 << 16) // 1024, 0x14: 0x4400000 // 608, 0x18: 0, 0x1c: 0,
        0x08: 1023, 0x0c: 599, 0x20: 1919, 0x24: 1087}
for o, v in BASE.items(): wr(o, v)
u.mem_write(0x1941c0, struct.pack('<H', 0x100))
KTAB = 0x16a38c
ents = [struct.unpack('<I', bytes(u.mem_read(KTAB + 0x3c + 12 * i, 4)))[0] for i in range(7)]
def key(i, dur=3):
    p = KTAB + 0x3a + 12 * i
    u.mem_write(p, struct.pack('<H', dur))
    s.call(ents[i], p)
def show(): lv.show(1)
def zoom(): return s.call(syms["zoom_x1000"] | 1)

show()
check(all(rd(o) == v for o, v in BASE.items()), "1x: the firmware's scaler values untouched")
key(5); show()
fx, fy, sx, sy = rd(0x10), rd(0x14), rd(0x18), rd(0x1c)
check(zoom() == 1875, f"UP: 1.9x ({zoom()})")
check(abs(fx - 0x10000) < 0x200, f"1.9x: one sensor pixel per screen pixel (x step {fx / 65536:.3f})")
cx = (sx + fx * 1024) / 2 / 65536 + sx / 2 / 65536
check(abs((sx / 65536) * 2 + fx * 1024 / 65536 - 1920) <= 2, f"1.9x: centred horizontally (start {sx >> 16})")
check(abs((sy / 65536) * 2 + fy * 600 / 65536 - 1088) <= 2, f"1.9x: centred vertically (start {sy >> 16})")
for _ in range(5): key(5)
show()
check(zoom() == 4000 and abs(rd(0x10) * 4 - BASE[0x10]) < 8, f"UP x5: stops at 4x (step {rd(0x10) / 65536:.3f})")
Live.image(lv.show(1)).save(os.path.splitext(path)[0] + "_zoom.png")
u.mem_write(0x1941c0, struct.pack('<H', 0x102)); show()   # playback: the picture there is 1x
check(rd(0x10) == BASE[0x10] and rd(0x18) == 0, "outside the live view: firmware values back (zoom kept for later)")
u.mem_write(0x1941c0, struct.pack('<H', 0x100)); show()
check(zoom() == 4000 and rd(0x10) < BASE[0x10], "back in the live view: zoom 4x again")
for _ in range(6): key(4)
show()
check(zoom() == 1000 and all(rd(o) == v for o, v in BASE.items()), "DOWN back to 1x: the firmware's values restored")
key(5); show()
wr(0x10, BASE[0x10] + 1); wr(0x18, 0)                  # the firmware set the scaler up again
show()
check(rd(0x10) < BASE[0x10] and zoom() == 1875, "firmware reconfigures the scaler: zoom applied on the new values")
key(4, 40)
check(zoom() == 1875, "hold DOWN: not a zoom step (freeze)")
lv.cfg(11, 1); show()
check(rd(0x10) == BASE[0x10] + 1 and zoom() == 1000, "setting Off: 1x, firmware values back")
lv.cfg(11, 0)
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
