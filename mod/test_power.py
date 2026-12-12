#!/usr/bin/env python3
"""test_power.py - why the device last powered off (features/offlog.c): each of the firmware's
four power-off posts (0x7006) saves its reason, "after USB" within 5 s of the USB screen, and
Setup > Version shows it.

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

check(info() is None, "nothing recorded yet: no line on the Version page")
for name, code, text in (("hk_off_key", 1, "power key"), ("hk_off_idle", 2, "auto power off"),
                         ("hk_off_gsensor", 3, "G-sensor timer"), ("hk_off_battery", 4, "low battery")):
    n = len(lv.sent)
    s.call(syms[name] | 1, 0x1234, 0x7006, 0, 0, 1)
    check(lv.sent[n:] == [0x7006] and cfg() == code and info() == f"Last power off: {text}",
          f"{name}: the firmware's power-off message still goes out, reason saved ({cfg():#x}, {info()!r})")
tick(10000)
u.mem_write(syms["usb_left"], struct.pack('<I', ticks() | 1))      # the USB screen just ended
tick(1000)
s.call(syms["hk_off_battery"] | 1, 0x1234, 0x7006, 0, 0, 1)
check(cfg() == 0x84 and info() == "Last power off: low battery, after USB", f"1 s after the USB screen: marked 'after USB' ({info()!r})")
tick(6000)
s.call(syms["hk_off_idle"] | 1, 0x1234, 0x7006, 0, 0, 1)
check(cfg() == 2, f"6 s after: not marked ({cfg():#x})")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
