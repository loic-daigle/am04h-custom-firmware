#!/usr/bin/env python3
"""test_zoom.py - digital zoom (features/zoom.c).

The firmware sets the preview job up once per mode (0x88C1, through 0x54ABD, hooked: 864x480 on
the device, channel learned from the call), then the scaler runs it by itself. On every live
frame our code programs that channel through the firmware's setters. The scaler registers are
mapped and checked after the real display path ran.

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

CH1 = 0xd1400000
FX0, FY0 = (1920 << 16) // 864, (1080 << 16) // 480
def setup(ch=1, out_w=864, out_h=480):
    """the mode start: the firmware sets the preview job up once (0x88C1), through 0x54ABD"""
    b = CH1 if ch else SC
    u.mem_write(b + 0x20, struct.pack('<II', 1919, 1079))     # input size (0x54A98)
    u.mem_write(b + 0x18, struct.pack('<II', 0, 0))           # starts (0x54AF9 / 0x54B15)
    s.call(syms["hk_scale_steps"] | 1, ch, FX0, out_w, FY0, out_h)   # also writes the output size
    u.mem_write(b, struct.pack('<I', 2 << 30))                         # continuous mode (0x550A5)
def regs(b=CH1): return rd(0x10, b), rd(0x14, b), rd(0x18, b), rd(0x1c, b)
def show(): lv.show(1)

# the device also sets up a 1024x600 job on channel 0 that only runs once (mode 0)
u.mem_write(SC + 0x20, struct.pack('<II', 1919, 1079))
s.call(syms["hk_scale_steps"] | 1, 0, 0x1e000, 1024, 0x1cccc, 600)
setup()
show()
check(regs() == (FX0, FY0, 0, 0), "1x: the firmware's preview job untouched")
key(5); show()
fx, fy, sx, sy = regs()
check(zoom() == 1875, f"UP: 1.9x ({zoom()})")
check(abs(fx * 1875 / 1000 - FX0) < 64, f"1.9x: the preview channel's step divided by 1.875 ({fx / 65536:.3f})")
check(abs((sx >> 16) * 2 + fx * 864 / 65536 - 1920) <= 2, f"1.9x: centred horizontally (start {sx >> 16})")
check(abs((sy >> 16) * 2 + fy * 480 / 65536 - 1080) <= 2, f"1.9x: centred vertically (start {sy >> 16})")
check(rd(0x10, SC) == 0x1e000 and rd(0x18, SC) == 0, "the one-shot 1024x600 job on channel 0 is left alone")
for _ in range(5): key(5)
show()
check(zoom() == 4000 and abs(regs()[0] * 4 - FX0) < 8, f"UP x5: stops at 4x (step {regs()[0] / 65536:.3f})")
setup(); show()
check(regs()[0] < FX0 and regs()[2] > 0, "the firmware sets the job up again (mode change): zoom applied again")
u.mem_write(0x1941c0, struct.pack('<H', 0x102)); show()
check(regs() == (FX0, FY0, 0, 0), "playback: the firmware's values back (zoom kept for later)")
u.mem_write(0x1941c0, struct.pack('<H', 0x100)); show()
check(regs()[0] < FX0 and zoom() == 4000, "back in the live view: 4x again")
s.call(syms["hk_scale_steps"] | 1, 0, 0x10000, 1280, 0x10000, 720)
show()
check(regs()[0] < FX0, "a 1280x720 job (PC camera / video size) is not taken for the preview")
# a photo job set up on the same channel: never touched while it is there
u.mem_write(CH1 + 0x08, struct.pack('<II', 1919, 1079)); u.mem_write(CH1 + 0x10, struct.pack('<IIII', 0x10000, 0x10000, 0, 0))
show()
check(regs() == (0x10000, 0x10000, 0, 0), "a photo job on the preview channel: left exactly as the firmware set it")
setup(); show()
for _ in range(6): key(4)
show()
check(regs() == (FX0, FY0, 0, 0) and zoom() == 1000, "DOWN back to 1x: the firmware's values")
key(5)
key(4, 40)
check(zoom() == 1875, "hold DOWN: not a zoom step (freeze)")
lv.cfg(11, 1)
show()
check(regs() == (FX0, FY0, 0, 0) and zoom() == 1000, "setting Off: 1x")
lv.cfg(11, 0)
key(5); show()
Live.image(lv.show(1)).save(os.path.splitext(path)[0] + "_zoom.png")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
