#!/usr/bin/env python3
"""test_zoom.py - digital zoom (features/zoom.c), with a simulated preview scaler.

The real preview set-up (0x88C1) runs, so our hooks learn the job and put their interrupt in
front of the firmware's. The camera picture is then made from a large board image through the
scaler registers the "hardware" has taken. Three kinds of hardware are simulated, because the
device's behaviour is not known yet:
  A    takes new steps when the run bit goes 0 -> 1
  B    takes them only after a reset pulse (bit 2)
  none never takes them
For each, the zoom must find the way by itself (or say it is not available) and leave the
firmware's values when nothing works. Also: a hang after a change is undone by the key task.

    python mod/test_zoom.py out/FW_full.bin"""
import os, sys, struct
import numpy as np
from unicorn import UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_R0
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from live import Live  # noqa: E402

fails = 0
def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok

path = sys.argv[1]
SC = 0xd1300000
TICK = 0x18aa14 + 0x30
rng = np.random.default_rng(3)
g = rng.integers(0, 64, (1080 // 6 + 1, 1920 // 6 + 1)).astype(np.uint16)
G = np.kron(g, np.ones((6, 6), np.uint16))[:1080, :1920]
BOARD = (G >> 1) << 11 | G << 5 | (G >> 2)
X, Y = np.meshgrid(np.arange(1024, dtype=np.int64), np.arange(600, dtype=np.int64))


def run(kind):
    lv = Live(path)
    u, s, syms = lv.u, lv.s, lv.syms
    for b in (0xd1300000, 0xd1400000):
        try:
            u.mem_map(b, 0x1000)
        except Exception:
            pass
    def rd(o): return struct.unpack('<I', bytes(u.mem_read(SC + o, 4)))[0]
    def tick(dt):
        t = struct.unpack('<I', bytes(u.mem_read(TICK, 4)))[0]
        u.mem_write(TICK, struct.pack('<I', (t + dt) & 0xffffffff))
    u.mem_write(0x16e594 + 0x18, struct.pack('<II', 1920, 1080))
    saves = []
    s.stub(0x12874, lambda uc: saves.append(uc.mem_read(0x193b6c + 0x180 + 8 + 13, 1)[0]) or 0)   # config to flash
    lv.saves = saves
    lv.state(0x100); lv.cfg(11, 0)
    s.call(0x88c1, 0, 0, 2, 0, 0, 0x400, 0x258)         # the display task's preview set-up
    hw = {"latched": (rd(0x10), rd(0x14), rd(0x18), rd(0x1c)), "reset": False, "prev0": rd(0)}
    def on_write(uc, access, addr, size, value, ud):    # the simulated hardware
        if addr != SC:
            return
        if value & 4:
            hw["reset"] = True
        rising = value & 1 and not hw["prev0"] & 1
        hw["prev0"] = value
        if rising and (kind == "A" or (kind == "B" and hw["reset"])):
            hw["latched"] = tuple(struct.unpack('<I', bytes(uc.mem_read(SC + o, 4)))[0] for o in (0x10, 0x14, 0x18, 0x1c))
            hw["reset"] = False
    u.hook_add(UC_HOOK_MEM_WRITE, on_write, begin=SC, end=SC + 3)
    cb = struct.unpack('<I', bytes(u.mem_read(0x18ad84 + 0x10, 4)))[0]
    orig_seen = []
    s.stub(0x8568, lambda uc: orig_seen.append(uc.reg_read(UC_ARM_REG_R0)) or 0)   # the firmware's handler
    lv.orig_seen = orig_seen
    def irq():
        """the real dispatcher 0x548E9(ch): status bit 6 (buffer B done) -> flags 0x10"""
        u.mem_write(SC + 0x84, struct.pack('<I', 0x40))
        s.call(0x548e9, 0)
    def frames(n):
        for _ in range(n):
            fx, fy, sx, sy = hw["latched"]
            px = np.clip((sx + X * fx) >> 16, 0, 1919)
            py = np.clip((sy + Y * fy) >> 16, 0, 1079)
            lv.img = BOARD[py, px].astype('<u2').tobytes()
            lv.show(1)
            tick(33)
            irq()                                          # frame done: the scaler's interrupt
    def zway(): return s.call(syms["cfg_get"] | 1, 13)
    return lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq


def zoom(s, syms): return s.call(syms["zoom_x1000"] | 1)


for kind, want in (("A", 1), ("B", 2), ("none", 3)):
    lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq = run(kind)
    base = hw["latched"]
    check(cb != 0x8569 and cb & 1, f"[{kind}] our interrupt is in front of the firmware's ({cb:#x})")
    frames(3)
    check(lv.orig_seen[-3:] == [0x10] * 3, f"[{kind}] every frame, the firmware's own handler runs with its flags ({[hex(x) for x in lv.orig_seen[-3:]]})")
    for _ in range(4):                                     # UP until a way is found (or not)
        lv.key(5)
        frames(12)
    check(lv.saves[:1] == [4], f"[{kind}] before the first try, 'way A failed' is saved to flash ({lv.saves})")
    check(zway() == want, f"[{kind}] the zoom found {('way A', 'way B', 'no way')[want - 1]} by itself (CFG_ZWAY {zway()})")
    if want in (1, 2):
        z = zoom(s, syms)
        fx, fy, sx, sy = hw["latched"]
        check(abs(fx * z / 1000 - base[0]) < 64 and sx > 0, f"[{kind}] the picture is zoomed {z / 1000}x (step {fx / 65536:.3f}, start {sx >> 16})")
        lv.state(0x102); frames(4)
        check(hw["latched"] == base, f"[{kind}] playback: the firmware's values")
        lv.state(0x100); frames(4)
        check(hw["latched"][0] < base[0], f"[{kind}] back in the live view: zoomed again")
        for _ in range(5): lv.key(4)
        frames(4)
        check(hw["latched"] == base and zoom(s, syms) == 1000, f"[{kind}] DOWN to 1x: the firmware's values")
    else:
        check(hw["latched"] == base and rd(0x10) == base[0] and rd(0x18) == 0, "[none] nothing works: the scaler holds the firmware's values")
        check(zoom(s, syms) == 1000, "[none] zoom stays at 1x (scale bar unaffected)")
        m = lv.key(5)
        check(m != [], "[none] UP does what it always did")

# a hang after a change: frames stop, the key task puts the firmware's values back
lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq = run("A")
base = hw["latched"]
frames(3)
lv.key(5)
lv.show(1); tick(33); irq()                              # the change is made at this boundary
check(rd(0x10) < base[0], "hang test: the change was written")
tick(700)                                                  # ...and no frame since
s.call(syms["zoom_watchdog"] | 1)
check(rd(0x10) == base[0] and rd(0x18) == 0 and rd(0) & 1, "hang: firmware's values back and the channel running")
check(zway() == 4, f"hang with way A: way B is tried next (CFG_ZWAY {zway()})")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
