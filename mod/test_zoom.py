#!/usr/bin/env python3
"""test_zoom.py - digital zoom (features/zoom.c) through the firmware's own per-frame scaler job.

The firmware sets the preview scaler up again for every frame: 0xCD19(job) resets the channel
(0x54A20: steps and starts to 0), sets the input size (0x54A98) and the steps (0x54ABD, hooked),
then starts it. This test runs that real function with the scaler registers mapped, the way it
runs on the device, and checks the registers the job leaves for the hardware.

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
for base in (0xd1300000, 0xd1400000):
    try:
        u.mem_map(base, 0x1000)
    except Exception:
        pass
SC = 0xd1300000
def rd(o, b=SC): return struct.unpack('<I', bytes(u.mem_read(b + o, 4)))[0]
u.mem_write(0x1941c0, struct.pack('<H', 0x100))
KTAB = 0x16a38c
ents = [struct.unpack('<I', bytes(u.mem_read(KTAB + 0x3c + 12 * i, 4)))[0] for i in range(7)]
def key(i, dur=3):
    p = KTAB + 0x3a + 12 * i
    u.mem_write(p, struct.pack('<H', dur))
    s.call(ents[i], p)
def zoom(): return s.call(syms["zoom_x1000"] | 1)

JOB = s.alloc(0x28, bytes(0x28))
def job(ch=0, in_w=1920, in_h=1080, out_w=864, out_h=480):
    """one frame's scaler job, run by the firmware's own code (0xCD19)"""
    j = struct.pack('<B3xIIIIIIII', ch, in_w, in_h, out_w, out_h, 0, 0x1000000, 0, 0) + bytes(4)
    u.mem_write(JOB, j)
    s.call(0xcd19, JOB)
    b = 0xd1400000 if ch else SC
    return rd(0x10, b), rd(0x14, b), rd(0x18, b), rd(0x1c, b)

fx0, fy0, sx0, sy0 = job()
check(abs(fx0 - (1920 << 16) // 864) < 4 and sx0 == 0 and sy0 == 0,
      f"1x: the firmware's own steps ({fx0 / 65536:.3f}, {fy0 / 65536:.3f}), starts 0")
key(5)
fx, fy, sx, sy = job()
check(zoom() == 1875, f"UP: 1.9x ({zoom()})")
check(abs(fx * 1875 / 1000 - fx0) < 64, f"1.9x: step divided by 1.875 ({fx / 65536:.3f})")
check(abs((sx >> 16) * 2 + fx * 864 / 65536 - 1920) <= 2, f"1.9x: centred horizontally (start {sx >> 16})")
check(abs((sy >> 16) * 2 + fy * 480 / 65536 - 1080) <= 2, f"1.9x: centred vertically (start {sy >> 16})")
f2 = job()
check(f2 == (fx, fy, sx, sy), "every frame's job gets the same window (the reset does not undo it)")
for _ in range(5): key(5)
fx, fy, sx, sy = job()
check(zoom() == 4000 and abs(fx * 4 - fx0) < 8, f"UP x5: stops at 4x (step {fx / 65536:.3f})")
c = job(ch=1)
check(c[0] < fx0 and c[2] > 0, "the other scaler channel, same size: zoomed too")
p6 = job(out_w=1024, out_h=600)
check(p6[2] > 0, "a 1024x600 preview job: zoomed too")
w = job(out_w=848, out_h=480)
check(w[2] == 0 and w[3] == 0, "848x480 (WVGA video): untouched")
big = job(out_w=1920, out_h=1080)
check(big[2] == 0 and big[3] == 0 and abs(big[0] - 0x10000) < 4, "a full-size job (photo / video sizes): untouched")
u.mem_write(0x1941c0, struct.pack('<H', 0x102))
p = job()
check(p[0] == fx0 and p[2] == 0, "playback: 1x (zoom kept for later)")
u.mem_write(0x1941c0, struct.pack('<H', 0x100))
check(job()[0] < fx0 and zoom() == 4000, "back in the live view: 4x again")
for _ in range(6): key(4)
check(job() == (fx0, fy0, 0, 0) and zoom() == 1000, "DOWN back to 1x: the firmware's values")
key(5)
key(4, 40)
check(zoom() == 1875, "hold DOWN: not a zoom step (freeze)")
lv.cfg(11, 1)
lv.show(1)
check(job() == (fx0, fy0, 0, 0) and zoom() == 1000, "setting Off: 1x")
lv.cfg(11, 0)
key(5); lv.show(1)
Live.image(lv.show(1)).save(os.path.splitext(path)[0] + "_zoom.png")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
