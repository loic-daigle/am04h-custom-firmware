import struct
#!/usr/bin/env python3
"""test_remote.py - IR remote keys through the key map, and the USB menu (features/remote.c,
sdk/system.c hk_usb_menu / hk_keymode).

    python mod/test_remote.py out/FW_full.bin"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from live import Live, KTAB  # noqa: E402

fails = 0
def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok

path = sys.argv[1]
lv = Live(path)
u, s, syms = lv.u, lv.s, lv.syms
def zoom(): return s.call(syms["zoom_x1000"] | 1)
def remote(name):
    n = len(lv.sent)
    s.call(syms[name] | 1, 1)
    return [hex(m) for m in lv.sent[n:]]

lv.state(0x100); lv.cfg(11, 0)
m = remote("hk_remote_up")
check(zoom() == 1000 and m != [], f"live view, no preview job seen: remote UP goes through the key map, then its stock action ({m})")
lv.cfg(11, 1)
m = remote("hk_remote_up")
check(zoom() == 1000 and m != [], f"zoom off: remote UP does what it always did ({m})")
lv.cfg(11, 0)
lv.state(0x103)
m = remote("hk_remote_up")
check(m != [] and zoom() == 1000, f"in a menu: remote UP moves (stock action, {m})")
m = remote("hk_remote_play")
check("0x7001" in m, f"in a menu: remote Play = OK ({m})")

# USB menu: the loop's key table (mode 5) has no UP / DOWN / OK on this microscope's keys
lv.state(0x100)
u.mem_write(syms["usb_menu"], struct.pack('<I', 1))
s.call(lv.hk_keymode, 5)
ents = [struct.unpack('<I', bytes(u.mem_read(KTAB + 0x30 + 12 * i, 4)))[0] for i in range(7)]
check(all(ents[i] for i in (3, 4, 5)), "USB menu: front OK / DOWN / UP have a handler")
lv.keys = ents
m = lv.key(5)
check(any(x in ("0x7004", "0x702b") for x in map(hex, m)), f"USB menu: front UP moves ({[hex(x) for x in m]})")
m = lv.key(4)
check(any(x in ("0x7002", "0x702c") for x in map(hex, m)), f"USB menu: front DOWN moves ({[hex(x) for x in m]})")
check(zoom() == 1000, "USB menu: UP / DOWN are not zoom steps")
ref = remote("hk_remote_ok")                   # the remote's camera button: selects on the device
m = [hex(x) for x in lv.key(3)]
check(m and m == ref, f"USB menu: front OK does what the remote's camera button does ({m})")
m = remote("hk_remote_play")
check(m and m == ref, f"USB menu: remote Play = OK ({m})")
lv.cfg(0, 0)                                   # crosshair on
img = lv.show(1)
cx = struct.unpack('<H', img[(300 * 1024 + 512) * 2:(300 * 1024 + 512) * 2 + 2])[0]
base = struct.unpack('<H', lv.img[(300 * 1024 + 512) * 2:(300 * 1024 + 512) * 2 + 2])[0]
check(cx == base, "USB menu / USB mode: no crosshair or zoom pill drawn")
u.mem_write(syms["usb_menu"], struct.pack('<I', 0))
img = lv.show(1)
cx = struct.unpack('<H', img[(300 * 1024 + 512) * 2:(300 * 1024 + 512) * 2 + 2])[0]
check(cx != base, "back in the live view: crosshair again")
# record from the remote: a second record code within 3 s is ignored
lv.state(0x100)
first = remote("hk_remote_rec")
again = remote("hk_remote_rec")
check(first != [] and again == [], f"remote record: acts once, a repeat right after is ignored ({first}, {again})")
log = [s.call(syms["cfg_get"] | 1, k) for k in (23, 24)]
check(log == [0, 0], f"a key press writes nothing to the settings (a flash save during a recording shut the device down) ({log})")

# front OK in the video state: always a tap (stock ignores a release after > 24 scan ticks there)
lv = Live(path)
lv.state(0x100)
m = [hex(x) for x in lv.key(3, 30)]
check(m == ["0x7029", "0x7001"], f"OK held 30 ticks in the video state toggles recording, like a tap ({m})")
lv.state(0x101)
m = [hex(x) for x in lv.key(3, 30)]
check(m == ["0x7001"], f"photo state: a longer OK keeps its stock meaning, not made a tap ({m})")

# a second OK within 3 s of a start / stop is ignored (a stop takes up to 2 s)
lv = Live(path); lv.state(0x100)
TICK = 0x18aa14 + 0x30
t0 = struct.unpack("<I", bytes(lv.u.mem_read(TICK, 4)))[0]
a = [hex(x) for x in lv.key(3, 3)]
b = [hex(x) for x in lv.key(3, 3)]
lv.u.mem_write(TICK, struct.pack("<I", t0 + 3100))
c = [hex(x) for x in lv.key(3, 3)]
check("0x7001" in a and b == [] and "0x7001" in c, f"OK: start, an immediate second press ignored, one 3 s later goes through ({a}, {b}, {c})")

# the key task raises itself above the video tasks, once (it went 1.5 s without running)
from unicorn.arm_const import UC_ARM_REG_R0 as PR0, UC_ARM_REG_R1 as PR1
lv = Live(path); prio = []
lv.s.stub(0x47cf8, lambda uc: (prio.append((uc.reg_read(PR0), uc.reg_read(PR1))), 0)[1])
for _ in range(3): lv.s.call(lv.syms["hk_keyscan"] | 1)
check(prio == [(0, 7)], f"vTaskPrioritySet(itself, 7), once ({prio})")

# OK while recording: the display task runs the stock key scan too (the key task ran every
# 0.6-1.7 s then; the scan needs 2 readings in a row). ADC: idle 0, OK 2360 (device log)
TICK = 0x18aa14 + 0x30
def tap(recording, who, ms=150, step=50):
    lv = Live(path); u, s, syms = lv.u, lv.s, lv.syms
    lv.state(0x100); u.mem_write(0x16a3a8, bytes([recording]))
    t = struct.unpack("<I", bytes(u.mem_read(TICK, 4)))[0] + 10000
    n = len(lv.sent)
    seq = [0] * 6 + [2360] * (ms // step) + [0] * 12
    for i, adc in enumerate(seq):
        t += step
        u.mem_write(TICK, struct.pack("<I", t)); u.mem_write(KTAB, struct.pack("<H", adc << 4))
        f = who if who != "both" else ("rec_keyscan", "hk_keyscan")[i % 2]
        s.call(syms[f] | 1)
    return [hex(m) for m in lv.sent[n:]]
m = tap(1, "rec_keyscan")
check(m == ["0x7029", "0x7001"], f"recording: a 150 ms OK tap seen by the display task alone stops it ({m})")
m = tap(1, "rec_keyscan", ms=100)
check(m == ["0x7029", "0x7001"], f"...also a quick 100 ms tap ({m})")
m = tap(1, "both", step=25)
check(m == ["0x7029", "0x7001"], f"both tasks scanning: one tap, one toggle ({m})")
m = tap(0, "rec_keyscan")
check(m == [], f"not recording: the display task does not scan (the key task does, as before) ({m})")

# "Saving..." from an accepted stop until the timer stops being red, then "Saved!" for 2 s
# (osd.c). What the pill shows, drawn through hk_timer like the OSD does.
from live import W, H
def pill(lv, red):
    u, s = lv.u, lv.s
    T = s.alloc(8, bytes([5, 12, 0, 0, 0, 0, 0, 0]))
    u.mem_write(lv.fr, lv.img); s.call(lv.syms["hk_timer"], lv.fr, T, 0, 0, red)
    if lv.u.mem_read(lv.syms["stop_on"], 1)[0] and red: return "Saving"
    if s.call(lv.syms["rec_saved"] | 1) and not red: return "Saved"
    return "timer" if red else "none"
def wait(lv, ms):
    t = struct.unpack("<I", bytes(lv.u.mem_read(TICK, 4)))[0]; lv.u.mem_write(TICK, struct.pack("<I", t + ms))
lv = Live(path); u, s, syms = lv.u, lv.s, lv.syms
lv.state(0x100); u.mem_write(0x16a3a8, b"\x01")
seq = [pill(lv, 1)]
lv.key(3, 3); seq.append(pill(lv, 1)); wait(lv, 800); seq.append(pill(lv, 1))
wait(lv, 50); seq.append(pill(lv, 0)); wait(lv, 2100); seq.append(pill(lv, 0))
wait(lv, 1500); lv.key(3, 3)                        # OK again: a start (0x16A3A8 still set)
seq.append(pill(lv, 0)); wait(lv, 300); seq.append(pill(lv, 1))
check(seq == ["timer", "Saving", "Saving", "Saved", "none", "none", "timer"],
      f"OK stop: Saving... -> Saved! (2 s) -> nothing; the next OK (a start) shows the timer, not Saving ({seq})")
lv = Live(path); u, s, syms = lv.u, lv.s, lv.syms
lv.state(0x100)
pill(lv, 1); s.call(syms["hk_remote_rec"] | 1, 1)
a1 = pill(lv, 1); wait(lv, 10500); a2 = pill(lv, 1)
check(a1 == "Saving" and a2 == "timer", f"remote stop: Saving... too, never more than 10 s ({a1}, {a2})")

# the stock OSD skips the timer call for a moment during a stop: the pill is drawn per frame,
# so "Saving..." stays until "Saved!" (device: it vanished in between)
lv = Live(path); u, s, syms = lv.u, lv.s, lv.syms
lv.state(0x100)
pill(lv, 1); lv.key(3, 3); wait(lv, 1200)
def present_region(lv):
    lv.u.mem_write(lv.fr, lv.img); lv.s.call(lv.syms["hk_present"], 0, lv.fr)
    o = 2 * (20 * W + 400); return bytes(lv.u.mem_read(lv.fr + o, 2 * 220)), lv.img[o:o + 2 * 220]
drawn, bg = present_region(lv)
check(drawn != bg and lv.u.mem_read(lv.syms["stop_on"], 1)[0] == 1, "no timer call for 1.2 s after the stop: Saving... still drawn every frame")
a = pill(lv, 0); drawn, bg = present_region(lv)
check(a == "Saved" and drawn != bg, "then Saved! drawn every frame")
wait(lv, 2100); drawn, bg = present_region(lv)
check(drawn == bg, "and gone 2 s later")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
