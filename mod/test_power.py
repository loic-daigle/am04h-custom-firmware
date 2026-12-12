#!/usr/bin/env python3
"""test_power.py - why the device last powered off (features/offlog.c): the power-off hook reads
who called it from the stack; the four power-off messages (0x7006) note why; "after USB" within
5 s of the USB screen; Setup > Version shows it.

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
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
