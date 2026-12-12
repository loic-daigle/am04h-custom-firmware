#!/usr/bin/env python3
"""test_dashcam.py - dashcam behaviours turned off (features/dashcam.c), through the firmware's
own routines: the loop-recording deleter, the timed deleter, HDMI unplug, parking mode, the
auto-record decision at power-on. With --stock (a build without dashcam.c) each check is
expected to show the stock behaviour instead, which proves the test reaches it.

    python mod/test_dashcam.py out/FW_full.bin [--stock]"""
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
STOCK = "--stock" in sys.argv
def want(ours, what_ours, what_stock):
    return (not ours, what_stock) if STOCK else (ours, what_ours)
CFG = 0x193b6c

def fresh():
    lv = Live(path)
    return lv, lv.u, lv.s, lv.syms

def files_present(u):
    """16 videos MOVI0000..0015 in the firmware's file index (0x16A744: next index, bitmap)"""
    u.mem_write(0x16a744, struct.pack('<H', 0))
    u.mem_write(0x16a744 + 4, struct.pack('<H', 0xffff))

# 1. a new video file asks for room for a whole segment (0x1FB1C, from four places)
def bl_target(u, at):
    h, l = struct.unpack('<HH', bytes(u.mem_read(at, 4)))
    S = (h >> 10) & 1; imm10 = h & 0x3ff; J1 = (l >> 13) & 1; J2 = (l >> 11) & 1; imm11 = l & 0x7ff
    I1 = 1 - (J1 ^ S); I2 = 1 - (J2 ^ S)
    off = (S << 24) | (I1 << 23) | (I2 << 22) | (imm10 << 12) | (imm11 << 1)
    if S: off -= 1 << 25
    return at + 4 + off
lv, u, s, syms = fresh()
if STOCK:
    u.mem_write(CFG + 0x23, b"\x01")                   # loop recording on
    files_present(u)
    deleted = []
    s.stub(0x5a668, lambda uc: 0)
    s.stub(0x5a8e8, lambda uc: (uc.mem_write(uc.reg_read(__import__("unicorn").arm_const.UC_ARM_REG_R1), b"\0\0"), 0)[1])
    s.stub(0x5a974, lambda uc: deleted.append(1) or 0)
    s.stub(0x13064, lambda uc: 0)
    s.call(0x1fb1d, 64 << 20)
    check(bool(deleted), f"stock: not enough room for a segment, loop on: old videos deleted ({len(deleted)})")
else:
    sites = [bl_target(u, a) for a in (0x20582, 0x20a02, 0x20b02, 0x20b14)]
    check(all(t == (syms["hk_room"] & ~1) for t in sites), "all four 'make room' calls go to the plain room check (the deleter is never called)")
    free = [0]
    def ret_free(uc):
        uc.reg_write(__import__("unicorn").arm_const.UC_ARM_REG_R1, free[0] >> 32)
        return free[0] & 0xffffffff
    s.stub(0x5a668, ret_free)
    icon = []
    s.stub(0x13064, lambda uc: icon.append(1) or 0)
    need = 1800 << 20                                    # a 10-minute segment and reserve
    free[0] = 500 << 20
    r = s.call(syms["hk_room"] | 1, need)
    check(r == 0 and not icon, f"500 MB free, segment needs 1.8 GB: records (the old 'off' path stopped after 2 s) ({r:#x})")
    free[0] = 3 << 30
    check(s.call(syms["hk_room"] | 1, need) == 0, "plenty free: records")
    free[0] = 20 << 20
    r = s.call(syms["hk_room"] | 1, need)
    check(r == 0xffffffff and icon, f"20 MB free: refuses with the card-full icon, deletes nothing ({r:#x})")

# 2. the storage task's timed deleter 0x1FF78
lv, u, s, syms = fresh()
files_present(u)
SV = 0x16b83c
u.mem_write(SV + 0x2e2, b"\x01"); u.mem_write(SV + 0x2e6, b"\0\0\0")
u.mem_write(SV + 0x2f0, struct.pack('<I', 200))      # threshold 200 MB
deleted = []
s.stub(0x5a668, lambda uc: 0)
s.stub(0x5a8e8, lambda uc: (uc.mem_write(uc.reg_read(__import__("unicorn").arm_const.UC_ARM_REG_R1), b"\0\0"), 0)[1])
s.stub(0x5a974, lambda uc: deleted.append(1) or 0)
for a in (0x5a9ac, 0x3e324, 0x3e408, 0x5a130, 0x58cb0): s.stub(a, lambda uc: 0)
s.call(0x1ff79)
check(bool(deleted) if STOCK else not deleted,
      "stock: low space, the timer's deleter removes the oldest video" if STOCK else
      "low space: the timer's deleter deletes nothing (takes its 'enough room' path)")

# 3. HDMI unplugged: the peripheral task's HDMI check 0x10769, debounced 16 scans
lv, u, s, syms = fresh()
KT = 0x16a38c
offs = []
s.stub(0x14354, lambda uc: offs.append(1) or 0)       # power off (stock path calls it directly)
s.stub(0x2b5e0, lambda uc: 0)
pin = [1]
s.stub(0x2b5c8, lambda uc: pin[0])
u.mem_write(0x16a607, b"\0")
u.mem_write(KT + 0x10a, b"\x01\0\x01")                 # was in: debounced state, count, last
pin[0] = 0
n = len(lv.sent)
for _ in range(20): s.call(0x10769)
sent = [hex(m) for m in lv.sent[n:]]
check(("0x703c" in sent and bool(offs)) if STOCK else ("0x703c" in sent and not offs),
      f"stock: HDMI unplugged: 'HDMI removed' sent, then powered off ({sent})" if STOCK else
      f"HDMI unplugged: 'HDMI removed' sent (back to the screen), no power off ({sent})")

# 4. parking mode armed at power off with the setting's level: always off (0)
lv, u, s, syms = fresh()
lv_arg = []
s.stub(0x38388, lambda uc: lv_arg.append(uc.reg_read(__import__("unicorn").arm_const.UC_ARM_REG_R0)) or 0)
if not STOCK:
    s.call(syms["hk_park"] | 1, 3)
    check(lv_arg == [0], f"parking armed at power off: level 3 in the settings, 0 (off) given ({lv_arg})")
bl = struct.unpack('<HH', bytes(u.mem_read(0x144d2, 4)))
def bl_target(at):
    h, l = struct.unpack('<HH', bytes(u.mem_read(at, 4)))
    S = (h >> 10) & 1; imm10 = h & 0x3ff; J1 = (l >> 13) & 1; J2 = (l >> 11) & 1; imm11 = l & 0x7ff
    I1 = 1 - (J1 ^ S); I2 = 1 - (J2 ^ S)
    off = (S << 24) | (I1 << 23) | (I2 << 22) | (imm10 << 12) | (imm11 << 1)
    if S: off -= 1 << 25
    return at + 4 + off
for at, name, stock in ((0x144d2, "hk_park", 0x38388), (0x1097a, "hk_rear_poll", 0x10510)):
    t = bl_target(at)
    check(t == stock if STOCK else t == (syms[name] & ~1),
          f"{at:#x} calls {t:#x} ({'stock' if t == stock else name})")

# 5. power-on: woken by the G-sensor (flag 0x16E3B0), power line low: record or not (0xFE21)
lv, u, s, syms = fresh()
s.stub(0x2b5c8, lambda uc: 0)
u.mem_write(0x16e3b0, b"\x01")
r = s.call(0xfe21)
check(r == 2 if STOCK else r != 2, f"stock: woken by a bump: 2 = start recording ({r})" if STOCK else
      f"woken by a bump: not 2, so no recording at power-on ({r})")

# defaults: loop recording and parking off after a settings reset
if not STOCK:
    lv, u, s, syms = fresh()
    u.mem_write(CFG + 0x23, b"\x03"); u.mem_write(CFG + 0x0d, b"\x02")
    s.call(syms["hk_defaults"] | 1, 0, 0, 0, 0)
    check(u.mem_read(CFG + 0x23, 1)[0] == 0 and u.mem_read(CFG + 0x0d, 1)[0] == 0, "settings reset: loop recording and parking off")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
