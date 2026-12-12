#!/usr/bin/env python3
"""test_zoom.py - digital zoom (features/zoom.c), with a simulated preview scaler.

The real preview set-up (0x88C1) runs, so our hooks learn the job and put their interrupt in
front of the firmware's; the interrupt is raised through the real dispatcher 0x548E9. The camera
picture is made from a large board image through the scaler registers the simulated hardware
has taken (on a run bit 0 -> 1). A restart without a reset in between (the firmware never does
that) is flagged. Also: the flash save before the first zoom, and a hang (zoomed, or right after
going back to 1x) undone by the key task, zoom then not available.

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


def run(kind, zoom_setting=0):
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
    s.stub(0x12874, lambda uc: saves.append(uc.mem_read(0x193b6c + 0x180 + 8 + 19, 1)[0]) or 0)   # config to flash
    lv.saves = saves
    lv.state(0x100); lv.cfg(11, zoom_setting)
    s.call(0x88c1, 0, 0, 2, 0, 0, 0x400, 0x258)         # the display task's preview set-up
    hw = {"latched": (rd(0x10), rd(0x14), rd(0x18), rd(0x1c)), "reset": False, "prev0": rd(0)}
    hw["outside"] = []
    hw["over"] = []
    hw["f34"] = []
    hw["dirty"] = False
    hw["midframe"] = []
    def on_write(uc, access, addr, size, value, ud):    # the simulated hardware
        if SC + 0x10 <= addr <= SC + 0x1c:                 # window inside the picture after each write?
            r = {o: struct.unpack('<I', bytes(uc.mem_read(SC + o, 4)))[0] for o in (0x08, 0x0c, 0x10, 0x14, 0x18, 0x1c, 0x20, 0x24)}
            r[addr - SC] = value
            for st, so, sz, iz in ((0x10, 0x18, 0x08, 0x20), (0x14, 0x1c, 0x0c, 0x24)):
                if r[so] + r[st] * ((r[sz] & 0x1fff) + 1) > (((r[iz] & 0x1fff) + 1) << 16) + 0x10000:
                    hw["outside"].append((hex(addr), {hex(k): hex(v) for k, v in r.items()}))
            return
        if addr != SC:
            return
        if value & 4:
            hw["reset"] = True
            hw["dirty"] = False
        if not value & 1 and hw["prev0"] & 1:
            hw["dirty"] = True                             # stopped while a frame runs (continuous mode)
        if value & 1 and not hw["prev0"] & 1 and hw["dirty"]:
            hw["midframe"].append(hex(value))              # restarted without a reset: the firmware never does
        rising = value & 1 and not hw["prev0"] & 1
        hw["prev0"] = value
        if rising and (kind == "A" or (kind == "B" and hw["reset"])):
            hw["latched"] = tuple(struct.unpack('<I', bytes(uc.mem_read(SC + o, 4)))[0] for o in (0x10, 0x14, 0x18, 0x1c))
            hw["reset"] = False
            f34 = struct.unpack('<I', bytes(uc.mem_read(SC + 0x34, 4)))[0]
            hw["f34"].append((hw["latched"][0], f34))
            if min(hw["latched"][:2]) < 0x8000:            # more than 2x enlargement: lag / broken on the device
                hw["over"].append(tuple(hex(v) for v in hw["latched"][:2]))
    u.hook_add(UC_HOOK_MEM_WRITE, on_write, begin=SC, end=SC + 0x24)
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
    def zway(): return s.call(syms["cfg_get"] | 1, 19)
    return lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq


def zoom(s, syms): return s.call(syms["zoom_x1000"] | 1)


lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq = run("A")
base = hw["latched"]
fw34 = struct.unpack('<I', bytes(u.mem_read(SC + 0x34, 4)))[0]     # after the firmware's set-up
check(cb != 0x8569 and cb & 1, f"our interrupt is in front of the firmware's ({cb:#x})")
frames(3)
check(lv.orig_seen[-3:] == [0x10] * 3, f"every frame, the firmware's own handler runs with its flags ({[hex(x) for x in lv.orig_seen[-3:]]})")
lv.key(5); frames(3)
check(lv.saves[:1] == [3], f"before the first zoom ever, 'hung' is saved to flash ({lv.saves})")
fx = hw["latched"][0]
check(abs(fx * 1875 / 1000 - base[0]) < 64 and hw["latched"][2] > 0, f"UP: the picture is zoomed 1.9x at the next frame (step {fx / 65536:.3f})")
frames(32)
check(zway() == 2, f"frames keep coming: marked as working (CFG_ZWAY {zway()})")
for _ in range(4):
    lv.key(5); frames(2)
fx, fy = hw["latched"][:2]
check(zoom(s, syms) == 2500 and abs(fx * 2.5 - base[0]) < 8 and len(lv.saves) == 1, f"UP x4: stops at 2.5x, each level right away, no more flash writes (step {fx / 65536:.3f})")
check(fx >= 0x8000 and fy >= 0x8000, f"never more than 2x enlargement on either axis (x {fx / 65536:.3f}, y {fy / 65536:.3f}; on the device 4x x 0.47 froze, 3x y 0.439 lagged and broke on the way out)")
lv.state(0x102); frames(3)
check(hw["latched"] == base, "playback: the firmware's values")
lv.state(0x100); frames(3)
check(hw["latched"][0] < base[0], "back in the live view: zoomed again")
lv.u.mem_write(0x16a3a8, b"\x01")
m = lv.key(4); frames(2)
check(hw["latched"][0] < base[0] and m != [], "while recording: no zoom change, DOWN does what it always did")
lv.u.mem_write(0x16a3a8, b"\x00")
for _ in range(5): lv.key(4)
frames(3)
check(hw["latched"] == base and zoom(s, syms) == 1000, "DOWN to 1x: the firmware's values")
lv.key(5); frames(2); lv.key(5); frames(2); lv.key(5); frames(2); lv.key(4); frames(2); lv.key(4); frames(2); lv.key(4); frames(2)
bad = [(hex(st), hex(f)) for st, f in hw["f34"] if f != (fw34 if st > 0x10000 else 0)]
check(fw34 != 0 and any(st > 0x10000 for st, f in hw["f34"]) and any(st <= 0x10000 for st, f in hw["f34"]),
      f"the firmware's set-up turns the downscale filter on at 1x (+0x34 = {fw34:#x}); both kinds of step seen")
check(bad == [], f"the filter is always what the firmware's set-up uses for that step: off at 1.0 or below ({bad[:2]})")
check(hw["midframe"] == [], f"the scaler is never restarted without a reset, as the firmware does (stays out of a half-run frame) ({hw['midframe'][:1]})")
check(hw["over"] == [], f"the scaler is never asked for more than 2x enlargement ({hw['over'][:1]})")
check(hw["outside"] == [], f"in and out, the window never leaves the sensor picture, even between two writes ({hw['outside'][:1]})")

# a hang after a change: frames stop, the key task puts the firmware's values back
lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq = run("A")
base = hw["latched"]
frames(3)
lv.key(5)
lv.show(1); tick(33); irq()                              # the change is made at this boundary
check(rd(0x10) < base[0], "hang test: the change was written")
s.call(syms["zoom_watchdog"] | 1)
tick(700)                                                  # ...and no frame since
s.call(syms["zoom_watchdog"] | 1)
check(rd(0x10) == base[0] and rd(0x18) == 0 and rd(0) & 1, "hang: firmware's values back and the channel running")
check(zway() == 3 and zoom(s, syms) == 1000, f"hang: zoom marked not available (CFG_ZWAY {zway()})")
frames(3); n = len(hw["f34"])
lv.key(5); frames(5)
check(len(hw["f34"]) == n and rd(0x10) == base[0], "after a hang, UP does not touch the scaler again")
lv.cfg(19, 4); frames(2)
check(zoom(s, syms) == 1000, "the earlier method's 'hung' (4) counts as hung too")

# the device froze with black lines right after going back to 1x: the watchdog covers that too
lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq = run("A")
base = hw["latched"]
frames(3)
lv.key(5); frames(3)
for _ in range(40):
    frames(1); s.call(syms["zoom_watchdog"] | 1)
check(zway() == 2, f"1x hang test: zoomed, working (CFG_ZWAY {zway()})")
lv.key(4)
lv.show(1); tick(33); irq()                              # back to 1x at this boundary
check(rd(0x10) == base[0], "1x hang test: back to 1x written")
s.call(syms["zoom_watchdog"] | 1)
u.mem_write(SC, struct.pack('<I', rd(0) & ~1))           # ...and the scaler is stuck (no interrupts)
tick(700)
s.call(syms["zoom_watchdog"] | 1)
check(rd(0) & 1 and rd(0x10) == base[0] and rd(0x18) == 0, "freeze right after going back to 1x: the key task restarts the scaler with the firmware's values")
check(zway() == 3, f"...and zoom marked not available (CFG_ZWAY {zway()})")
frames(3); n = len(hw["f34"])
for _ in range(40):
    frames(1); s.call(syms["zoom_watchdog"] | 1)
check(zway() == 3 and zoom(s, syms) == 1000, "nothing more happens while frames keep coming at 1x")

# Zoom off in Tools: the stock scaler path, no wrapper at all (recording trouble check)
lv, u, s, syms, rd, hw, frames, zway, cb, tick, irq = run("A", zoom_setting=1)
check(cb < 0x70000 and cb != (syms["ps_isr0"] if "ps_isr0" in syms else 0), f"zoom off: the firmware's own interrupt handler, nothing of ours in front ({cb:#x})")
frames(3); lv.key(5); frames(3)
check(zoom(s, syms) == 1000 and rd(0x10) == hw["latched"][0], "zoom off: UP does not touch the scaler")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
