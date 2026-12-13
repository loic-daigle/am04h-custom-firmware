import struct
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
NAMES = {1: "power key", 2: "auto power off", 3: "G-sensor timer", 4: "low battery",
         5: "HDMI unplugged", 6: "power key", 7: "firmware update", 15: "other"}
def info():
    """the saved reason (settings slot 20), as a line of text"""
    v = cfg()
    if not v: return None
    return "Last power off: " + NAMES[v & 0x7f] + (", after USB" if v & 0x80 else "")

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

check(info() is None, "nothing recorded yet")
for name, code, text in (("hk_off_key", 1, "power key"), ("hk_off_idle", 2, "auto power off"),
                         ("hk_off_gsensor", 3, "G-sensor timer"), ("hk_off_battery", 4, "low battery")):
    sent = post(name)
    tick(200)
    power_off(0x1be8c)                                   # the USB loop's handler of 0x7006, for one
    check(sent and cfg() == code and info() == f"Last power off: {text}",
          f"{name}: the power-off message still goes out; at power off its reason is saved ({cfg():#x}, {info()!r})")
for site, text in ((0x107f8, "HDMI unplugged"), (0x1c6d0, "power key"), (0x12fb2, "firmware update"),
                   (0x1c272, "other")):
    power_off(site)
    check(info() == f"Last power off: {text}", f"called straight from {site:#x}: {info()!r}")
tick(5000)
power_off(0x185c8)                                       # the message's handler, but no message lately
check(info() == "Last power off: other", f"a handler of the message without a recent one: 'other' ({info()!r})")
u.mem_write(syms["usb_left"], struct.pack('<I', ticks() | 1))      # the USB screen just ended
tick(1000)
post("hk_off_battery"); tick(100); power_off(0x1777a)
check(cfg() == 0x84 and info() == "Last power off: low battery, after USB", f"1 s after the USB screen: marked 'after USB' ({info()!r})")
tick(6000)
post("hk_off_idle"); power_off(0x1f558)
check(cfg() == 2, f"6 s after: not marked ({cfg():#x})")

# Unplugging in PC camera mode: the real peripheral routine 0x10075 in USB mode (0x1936E1 set),
# with the power line (GPIO 0x1D) in, then out, 33 ms per scan. As on the device: the mode was
# picked long before (the menu loop ended then), USB mode is still set. Stock: "Power key OFF"
# (0x7006) ~32 scans after the cable comes out.
def unplug(flag_cleared_at=None, scans=120, menu_loop=False):
    lv2 = Live(path); u2, s2, sy2 = lv2.u, lv2.s, lv2.syms
    line = [1]
    s2.stub(0x2b5c8, lambda uc: line[0])        # GPIO read
    s2.stub(0x471bc, lambda uc: 0)               # queue post (the peripheral messages)
    u2.mem_write(0x1936e1, b"\x01"); u2.mem_write(0x1936e8, b"\x02")
    u2.mem_write(0x16a698, b"\x01\x00"); u2.mem_write(0x16a52c, b"\x00")
    t = [struct.unpack('<I', bytes(u2.mem_read(TICK, 4)))[0] + 100000]
    u2.mem_write(sy2["usb_menu"], struct.pack('<I', 1 if menu_loop else 0))
    if not menu_loop:
        u2.mem_write(sy2["usb_left"], struct.pack('<I', (t[0] - 60000) | 1))   # PC camera picked 1 min ago
    def scan():
        t[0] += 33; u2.mem_write(TICK, struct.pack('<I', t[0]))
        k = len(lv2.sent); s2.call(0x10075)
        return 0x7006 in lv2.sent[k:]
    for _ in range(60): scan()                   # cable in (USB mode)
    line[0] = 0
    off = None
    for i in range(scans):
        if flag_cleared_at == i:                  # the live view takes over (0x7018 handler -> 0x13518)
            if "--stock" in sys.argv: s2.call(0x13519)
            else: s2.call(sy2["hk_usb_end"] | 1, 0, 0, 0, 0)
        if scan() and off is None: off = i
    return off

# why recordings stop: each recorder stop / failure message is logged (newest first, 4 kept)
def rec():
    r = s.call(syms["rec_info"] | 1, BUF)
    return bytes(u.mem_read(BUF, 64)).split(b"\0")[0].decode() if r else None
check(rec() is None, "no recording stop logged yet: no line")
s.stub(0x266dc, lambda uc: 0)
for fmt in (0xa5234, 0xa4e0c):                            # REC_STOP message, then "Video Record Stop"
    s.call(syms["hk_reclog"] | 1, fmt, 0, 0, 0)
s.call(syms["hk_reclog"] | 1, 0xa4fbc, 0, 0, 0)          # another message: not a stop reason
check(rec() == "Record log: 1 11", f"recorder messages logged, newest first; other prints ignored ({rec()!r})")
for fmt in (0xa4f18, 0xa5034, 0xa4ea4, 0xa5164):
    s.call(syms["hk_reclog"] | 1, fmt, 0, 0, 0)
check(rec() == "Record log: 16 70 13 8", f"only the last four kept; record fail with no encoder step known is 70 ({rec()!r})")

# "Record fail": which step of video_encode_start (0x9C54) failed is stored as 70 + step
s.stub(0xe0b8, lambda uc: 0xffffffff)                     # audio start fails inside encoder start...
# encoder start (0x936C) replaced by: push {lr}; ldr r3, =hk_enc6; blx r3; r0 = -1; pop {pc}
lv.u.mem_write(0x936c, struct.pack("<6HI", 0xb500, 0x4b02, 0x4798, 0x2000, 0x3801, 0xbd00, syms["hk_enc6"] | 1))
r = s.call(syms["hk_enc5"] | 1, 0, 0, 0)
check(r == 0xffffffff, "the wrapped step's own result is passed back unchanged")
s.call(syms["hk_reclog"] | 1, 0xa4ea4, 0, 0, 0)
check(rec().startswith("Record log: 76 "), f"...the innermost step is kept: audio start, 76 ({rec()!r})")
s.stub(0x936c, lambda uc: 0xffffffff)
s.call(syms["hk_reclog"] | 1, 0x82e80, 0, 0, 0)           # "[%s] OSMbox ack Fail!!!"
s.call(syms["hk_enc5"] | 1, 0, 0, 0)
s.call(syms["hk_reclog"] | 1, 0xa4ea4, 0, 0, 0)
check(rec().startswith("Record log: 75 17 76"), f"a new attempt starts clean; mailbox ack failure (17), then 75 ({rec()!r})")
s.stub(0x9914, lambda uc: 0xffffffff)                     # audio task: buffer allocation fails
s.call(syms["hk_aud_alloc"] | 1, 0x60000, 0, 0)
check(rec().startswith("Record log: 20 75"), f"audio buffer allocation failure is 20 ({rec()!r})")

if "--stock" in sys.argv:
    off = unplug()
    check(off is not None and 20 <= off <= 40, f"stock path reproduced: unplugged in PC camera mode, 'Power key OFF' {off} scans later")
    off = unplug(flag_cleared_at=5)
    check(off is not None, f"stock: even with the live view back first, it still powers off ({off} scans): the USB-session flag stays set")
else:
    check(unplug() is None, "PC camera mode (picked a minute ago), cable out: no power off within 4 s")
    check(unplug(menu_loop=True) is None, "cable out while the USB menu itself is up: no power off")
    check(unplug(flag_cleared_at=5, scans=420) is None, "live view back after unplugging: the USB session is over, no power off at all (14 s)")
    check(unplug(flag_cleared_at=25, scans=420) is None, "...also if the live view takes 0.8 s to come back")
    off = unplug(scans=420)
    check(off is not None and off * 33 > 10000, f"USB-mode flag still set after 10 s: the stock power-off comes back, never stuck on ({off} scans)")

# No audio: the microscope has no microphone; recording must not start the audio task
lv = Live(path); s, syms = lv.s, lv.syms
aud = struct.unpack("<I", bytes(lv.u.mem_read(0x15c530, 4)))[0]
st = struct.unpack("<I", bytes(lv.u.mem_read(0x15c52c + 8, 4)))[0]
lv.u.mem_write(aud, struct.pack("<I", 1))                 # what preview start (0x9B20) leaves
s.stub(0x9448, lambda uc: 0)
s.call(syms["hk_noaudio"] | 1)
check(struct.unpack("<I", bytes(lv.u.mem_read(aud, 4)))[0] == 0, "encoder preview start: audio marked off")
calls = []
s.stub(0xe0b8, lambda uc: (calls.append(1), 0)[1])
lv.u.mem_write(st + 4, struct.pack("<I", 0x100))          # encoder already running, audio not started
r = s.call(0x936d)
check(r == 0 and not calls, f"encoder start succeeds without starting audio (r={r:#x}, audio starts={len(calls)})")
lv.u.mem_write(aud, struct.pack("<I", 1)); lv.u.mem_write(st + 4, struct.pack("<I", 0x100))
s.call(0x936d)
check(calls, "(control: with audio marked on, the stock path starts audio)")
lv.u.mem_write(st + 4, struct.pack("<I", 0x100))
stops = []
s.stub(0xe1b8, lambda uc: (stops.append(1), 0)[1])
s.call(0x94e5)
check(not stops, "stop: no audio stop when audio never started")

# Free memory on the Version page (features/memstat.c): the allocator's block list, walked
lv = Live(path); s, syms = lv.s, lv.syms
rd = lambda a: struct.unpack("<I", bytes(lv.u.mem_read(a, 4)))[0]
def walk():
    cur, tot, big = rd(0x1769b0 + 8), 0, 0
    while rd(cur):
        g = rd(cur) - rd(cur + 4); tot += g; big = max(big, g); cur = rd(cur)
    return tot, big
def mem():
    buf = 0x1f00000                                       # scratch in RAM, past the heap blocks in use
    s.call(syms["mem_info"] | 1, buf)
    return bytes(lv.u.mem_read(buf, 64)).split(b"\0")[0].decode()
mb = lambda b: f"{(b >> 10) >> 10}.{((b >> 10) & 1023) * 10 >> 10}"
t, b = walk()
check(mem() == f"RAM free {mb(t)} MB, block {mb(b)}", f"matches a walk of the block list ({mem()!r})")
p = s.call(0x454fd, 1 << 20)                              # the firmware's own malloc, 1 MB
t2, b2 = walk()
check(p and t - t2 >= 1 << 20 and mem() == f"RAM free {mb(t2)} MB, block {mb(b2)}", f"follows a 1 MB allocation ({mem()!r})")
s.stub(0x936c, lambda uc: 0)
s.call(syms["hk_enc5"] | 1, 0, 0, 0)
check(mem() == f"RAM free {mb(t2)} MB, rec block {mb(b2)}", f"after a recording starts: its largest free block ({mem()!r})")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
