#!/usr/bin/env python3
"""test_motion.py - the motion detector (features/motion.c) on the real display path.
A PCB picture is shown frame after frame (250 ms apart): unchanged, with sensor-like noise,
brighter / darker as a whole (light, auto exposure), slowly drifting, then with something moving
in it. Only the last should count as activity (idle time reset, dark screen woken).

    python mod/test_motion.py out/FW_full.bin"""
import os, sys, struct
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from live import Live, W, H  # noqa: E402

fails = 0
def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok

path = sys.argv[1]
lv = Live(path)
u, s = lv.u, lv.s
u.mem_write(0x1941c0, struct.pack('<H', 0x100))
lv.cfg(0, 1)                                   # crosshair off (it does not matter, it is static)
TICK = 0x18aa14 + 0x30
rng = np.random.default_rng(1)
base = np.frombuffer(lv.img, dtype='<u2').reshape(H, W).copy()

def rgb(a):
    r = (a >> 11) & 31; g = (a >> 5) & 63; b = a & 31
    return r.astype(int), g.astype(int), b.astype(int)
def pack(r, g, b):
    return ((np.clip(r, 0, 31) << 11) | (np.clip(g, 0, 63) << 5) | np.clip(b, 0, 31)).astype('<u2')
def gain(a, k):
    r, g, b = rgb(a); return pack((r * k).astype(int), (g * k).astype(int), (b * k).astype(int))
def noise(a, sd):
    r, g, b = rgb(a)
    n = rng.normal(0, sd, a.shape)
    return pack((r + n / 8).astype(int), (g + n / 4).astype(int), (b + n / 8).astype(int))

def step(img, ms=250):
    t = struct.unpack('<I', bytes(u.mem_read(TICK, 4)))[0]
    u.mem_write(TICK, struct.pack('<I', (t + ms) & 0xffffffff))
    u.mem_write(0x1936dc, struct.pack('<I', 5000))     # some idle time already counted
    u.mem_write(0x16a426, b"\0\0")
    u.mem_write(0x16a52c, b"\1")                      # screen dark (screen saver)
    lv.img = img.tobytes()
    lv.show(1)
    return struct.unpack('<I', bytes(u.mem_read(0x1936dc, 4)))[0] == 0

def run(frames):
    return sum(step(f) for f in frames)

run([base] * 3)                                         # reference
check(run([base] * 8) == 0, "still picture: no motion")
check(run([noise(base, 6) for _ in range(12)]) == 0, "sensor grain (noise sd 6/255): no motion")
check(run([gain(base, k) for k in (1.15, 1.3, 1.3, 0.8, 0.7, 1.0)]) == 0, "whole picture brighter / darker (light, exposure): no motion")
slow = 0
xs = np.linspace(0, 1, W)[None, :]
for i in range(120):                                    # light shifting across the board over 30 s
    r, g, b = rgb(base)
    k = 1 - 0.3 * (i / 120) * xs
    slow += step(pack((r * k).astype(int), (g * k).astype(int), (b * k).astype(int)))
check(slow == 0, f"light slowly shifting across the picture over 30 s: absorbed ({slow} triggers)")
run([base] * 20)
moved = np.roll(base, 12, axis=1)                       # the board moved 12 px
check(step(moved), "board moved: motion (idle time reset)")
check(struct.unpack('<H', bytes(u.mem_read(0x16a426, 2)))[0] == 3, "motion wakes a dark screen (key-seen count set)")
run([moved] * 4)
hand = moved.copy(); hand[150:330, 300:420] = 0x4208     # a finger / tool entering
check(step(hand), "something entering the view: motion")
lv.cfg(10, 1)
check(not step(base), "setting Off: no motion detection")
lv.cfg(10, 2)
run([base] * 2)
check(run([noise(base, 6) for _ in range(8)]) == 0, "Show: the readout does not trigger itself")
step(np.roll(base, 20, axis=0))
Live.image(lv.show(1)).save(os.path.splitext(path)[0] + "_motion.png")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
