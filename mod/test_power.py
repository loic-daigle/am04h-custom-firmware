#!/usr/bin/env python3
"""test_power.py - why the device last powered off (features/offlog.c): the power-off hook reads
who called it from the stack; the four power-off messages (0x7006) note why; "after USB" within
5 s of the USB screen; Setup > Version shows it. And no power-off right after unplugging in
PC camera mode (features/idle.c hk_pwrkey_up), through the real peripheral routine.

    python mod/test_power.py out/FW_full.bin"""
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
TICK = 0x18aa14 + 0x30
BUF = 0x30000000
u.mem_map(BUF, 0x1000)
def ticks(): return struct.unpack('<I', bytes(u.mem_read(TICK, 4)))[0]
def tick(dt): u.mem_write(TICK, struct.pack('<I', (ticks() + dt) & 0xffffffff))
def cfg(): return s.call(syms["cfg_get"] | 1, 20)
def info():
    r = s.call(syms["off_info"] | 1, BUF)
    return bytes(u.mem_read(BUF, 64)).split(b"\0")[0].decode() if r else None

def power_off(site):
    """the firmware's power-off routine, as called from `site`: our hook at 0x1435A sees the
    stack 0x14355 has built (8 registers + 0x28 bytes), the caller's return address at +0x44"""
    stack = [0] * 18
    stack[0x44 // 4] = site + 4 | 1
    s.call(syms["hk_poweroff"] | 1, 0, 0, 0, 0, *stack)
    u.mem_write(syms["shutting_down"], struct.pack('<I', 0))
def post(name):
    n = len(lv.sent)
    s.call(syms[name] | 1, 0x1234, 0x7006, 0, 0, 1)
    return lv.sent[n:] == [0x7006]

check(info() is None, "nothing recorded yet: no line on the Version page")
for name, code, text in (("hk_off_key", 1, "power key"), ("hk_off_idle", 2, "auto power off"),
                         ("hk_off_gsensor", 3, "G-sensor timer"), ("hk_off_battery", 4, "low battery")):
    sent = post(name)
    tick(200)
    power_off(0x1be8c)                                   # the USB loop's handler of 0x7006, for one
    check(sent and cfg() == code and info() == f"Last power off: {text}",
          f"{name}: the power-off message still goes out; at power off its reason is saved ({cfg():#x}, {info()!r})")
for site, text in ((0x107f8, "HDMI unplugged"), (0x1c6d0, "power key"), (0x12fb2, "firmware update"),
                   (0x1c272, "from 0x1C272")):
    power_off(site)
    check(info() == f"Last power off: {text}", f"called straight from {site:#x}: {info()!r}")
tick(5000)
power_off(0x185c8)                                       # the message's handler, but no message lately
check(info() == "Last power off: from 0x185C8", f"a handler of the message without a recent one: kept as its address ({info()!r})")
u.mem_write(syms["usb_left"], struct.pack('<I', ticks() | 1))      # the USB screen just ended
tick(1000)
post("hk_off_battery"); tick(100); power_off(0x1777a)
check(cfg() == 0x84 and info() == "Last power off: low battery, after USB", f"1 s after the USB screen: marked 'after USB' ({info()!r})")
tick(6000)
post("hk_off_idle"); power_off(0x1f558)
check(cfg() == 2, f"6 s after: not marked ({cfg():#x})")

# Unplugging in PC camera mode: the real peripheral routine 0x10075 in USB mode (0x1936E1 set),
# with the power line (GPIO 0x1D) in, then out. Stock: "Power key OFF" (0x7006) ~32 scans later.
def unplug(usb_screen, left_ago=None, flag_cleared_at=None, scans=120):
    lv2 = Live(path); u2, s2, sy2 = lv2.u, lv2.s, lv2.syms
    line = [1]
    s2.stub(0x2b5c8, lambda uc: line[0])        # GPIO read
    s2.stub(0x471bc, lambda uc: 0)               # queue post (the peripheral messages)
    u2.mem_write(0x1936e1, b"\x01"); u2.mem_write(0x1936e8, b"\x02")
    u2.mem_write(0x16a698, b"\x01\x00"); u2.mem_write(0x16a52c, b"\x00")
    u2.mem_write(sy2["usb_menu"], struct.pack('<I', 1 if usb_screen else 0))
    t = struct.unpack('<I', bytes(u2.mem_read(TICK, 4)))[0] + 100000
    u2.mem_write(TICK, struct.pack('<I', t))
    if left_ago is not None:
        u2.mem_write(sy2["usb_left"], struct.pack('<I', (t - left_ago) | 1))
    for _ in range(60): s2.call(0x10075)         # cable in (USB mode)
    line[0] = 0
    off = None
    for i in range(scans):
        if flag_cleared_at == i: u2.mem_write(0x1936e1, b"\x00")   # the live view's 0x7018 handler
        k = len(lv2.sent); s2.call(0x10075)
        if 0x7006 in lv2.sent[k:] and off is None: off = i
    return off

off = unplug(usb_screen=False)
check(off is not None and 20 <= off <= 40, f"stock path reproduced: unplugged in USB mode, 'Power key OFF' {off} scans later")
check(unplug(usb_screen=True) is None, "unplugged while the USB screen still runs: no power off")
check(unplug(usb_screen=False, left_ago=500) is None, "just after the USB screen ended: no power off")
check(unplug(usb_screen=False, left_ago=500, flag_cleared_at=20) is None, "...and once the live view clears the USB-mode flag, nothing more")
check(unplug(usb_screen=False, left_ago=11000) is not None, "USB-mode flag still set 11 s later: the stock power-off comes back (never stuck on)")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
