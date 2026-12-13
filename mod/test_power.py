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
s.stub(0x45590, lambda uc: 0)                             # audio task: no memory at all for its buffers
check(s.call(syms["hk_aud_alloc"] | 1, 0x60000) == 0xffffffff and rec().startswith("Record log: 20 75"),
      f"audio buffer allocation failure is logged as 20 ({rec()!r})")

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

if "hk_noaudio" in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "hooks.py")).read().split("hk_pack_setup / hk_noaudio kept")[0]:
    # No audio, both halves (features/encstep.c)
    lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
    H = struct.unpack("<I", bytes(u.mem_read(0x15c538, 4)))[0]   # the main file's encoder handle
    check(s.call(syms["hk_pack_setup"] | 1, H, 0, 0, 0) == 0, "packer set-up (real 0x91B4) still succeeds")
    ctx = struct.unpack("<I", bytes(u.mem_read(H + 4, 4)))[0]
    check(struct.unpack("<I", bytes(u.mem_read(H, 4)))[0] == 0x15ca34, "packer function table pointer untouched (the first build broke it: crash at record start)")
    check(ctx and u.mem_read(ctx + 1, 1)[0] == 0 and u.mem_read(ctx, 1)[0] == 3, "packer context: audio format 0 (no audio track), the rest untouched")
    lv2 = Live(path); H2 = struct.unpack("<I", bytes(lv2.u.mem_read(0x15c538, 4)))[0]; lv2.s.call(0x91b5, H2, 0, 0, 0)
    c2 = struct.unpack("<I", bytes(lv2.u.mem_read(H2 + 4, 4)))[0]
    check(lv2.u.mem_read(c2 + 1, 1)[0] == 1, "...where stock sets 1 (PCM)")
    aud = struct.unpack("<I", bytes(u.mem_read(0x15c530, 4)))[0]
    st = struct.unpack("<I", bytes(u.mem_read(0x15c52c + 8, 4)))[0]
    u.mem_write(aud, struct.pack("<I", 1))
    s.stub(0x9448, lambda uc: 0)
    s.call(syms["hk_noaudio"] | 1)
    check(struct.unpack("<I", bytes(u.mem_read(aud, 4)))[0] == 0, "preview start: audio marked off")
    started = []
    s.stub(0xe0b8, lambda uc: (started.append(1), 0)[1])
    u.mem_write(st + 4, struct.pack("<I", 0x100))
    check(s.call(0x936d) == 0 and not started, "the real encoder start succeeds without starting audio")

# Video file tags (features/encstep.c hk_meta): only artist "Digital Microscope", no Generalplus
lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
tags = []
from unicorn.arm_const import UC_ARM_REG_R1 as TR1, UC_ARM_REG_R2 as TR2
def cstr(a): return bytes(u.mem_read(a, 40)).split(b"\0")[0]
s.stub(0x44f88, lambda uc: (tags.append((cstr(uc.reg_read(TR1)), cstr(uc.reg_read(TR2)))), 0)[1])
check(s.call(syms["hk_meta"] | 1, 0x1f00000) == 0 and tags == [(b"\xa9ART", b"Digital Microscope")], f"video tags: artist Digital Microscope only ({tags})")
lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
H = struct.unpack("<I", bytes(u.mem_read(0x15c538, 4)))[0]; s.call(0x91b5, H, 0, 0, 0)
ctx = struct.unpack("<I", bytes(u.mem_read(H + 4, 4)))[0]
check(s.call(syms["hk_meta"] | 1, ctx) == 0, "...through the real tag adder 0x44F88 on a real packer context")

# Video file dates (features/movfile.c hk_mov_time): the clock instead of 2002-10-29 03:32:30
import datetime
lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
tm = s.alloc(32, bytes(32)); s.call(0x450a1, tm)
sec, mi, hr, day, mon, yr = struct.unpack("<6i", bytes(u.mem_read(tm, 24)))
buf = s.alloc(8, bytes(8))
s.call(syms["hk_mov_time"] | 1, buf, 0xB9E3B1CE, 4)
got = struct.unpack(">I", bytes(u.mem_read(buf, 4)))[0]
want = int((datetime.datetime(yr, mon, day, hr, mi, sec) - datetime.datetime(1904, 1, 1)).total_seconds())
check(got == want, f"video dates: the clock {yr}-{mon:02}-{day:02} {hr:02}:{mi:02}:{sec:02}, big-endian, seconds since 1904 ({got:#x})")
s.call(syms["hk_mov_time"] | 1, buf, 0x3E8, 4)
check(struct.unpack(">I", bytes(u.mem_read(buf, 4)))[0] == 0x3E8, "any other value written unchanged (time scale 1000)")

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

# Audio buffers (features/audmem.c): one 396 KB block, or six 66 KB pieces when the heap is in pieces
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0 as AR0, UC_ARM_REG_PC as APC, UC_ARM_REG_LR as ALR
lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
rd = lambda a: struct.unpack("<I", bytes(u.mem_read(a, 4)))[0]
def heap_free():
    cur, tot = rd(0x1769b0 + 8), 0
    while rd(cur):
        tot += rd(cur) - rd(cur + 4); cur = rd(cur)
    return tot
aud = rd(0x15c530)
bufs = lambda: [rd(aud + 0x18 + 4 * i) for i in range(6)]
f0 = heap_free()
check(s.call(syms["hk_aud_alloc"] | 1, 0x101f0) == 0, "audio buffers: allocated")
b = bufs()
check(all(b[i + 1] - b[i] == 0x101f0 for i in range(5)), "room for one block: six consecutive buffers, as stock")
s.call(0x9969)
check(heap_free() == f0 and bufs() == [0] * 6, "freed by the firmware's own 0x9968")
big_fails = [True]
def no_big(uc, a, sz, ud):
    if big_fails[0] and uc.reg_read(AR0) > 0x20000:
        uc.reg_write(AR0, 0); uc.reg_write(APC, uc.reg_read(ALR))
u.hook_add(UC_HOOK_CODE, no_big, begin=0x45590, end=0x45590)
check(s.call(syms["hk_aud_alloc"] | 1, 0x101f0) == 0, "no 396 KB piece: still allocated")
b = bufs()
check(all(b) and len(set(b)) == 6 and any(b[i + 1] - b[i] != 0x101f0 for i in range(5)), f"...as six separate buffers ({[hex(x) for x in b]})")
s.call(0x9969)
check(heap_free() == f0 and bufs() == [0] * 6, "0x9968 frees all six (nothing leaked)")
s.call(syms["hk_aud_alloc"] | 1, 0x101f0); s.call(0x9969)
check(heap_free() == f0, "and again: no leak over repeated recordings")

# Recording start gives the menu icons' memory back (device: the audio's 396 KB found no room)
lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
rd = lambda a: struct.unpack("<I", bytes(u.mem_read(a, 4)))[0]
def free_total():
    cur, tot = rd(0x1769b0 + 8), 0
    while rd(cur):
        tot += rd(cur) - rd(cur + 4); cur = rd(cur)
    return tot
OUT = 0x1f00000
for key, typ in ((0x544C0000, 1), (0x544C0001, 1), (0x12B62C, 3)):    # 2 menu icons, the playback pill
    s.call(syms["asset_t"] | 1, key, typ, OUT)
before = free_total()
s.stub(0x936c, lambda uc: 0)
s.call(syms["hk_enc5"] | 1, 0, 0, 0)
after = free_total()
s.call(syms["asset_t"] | 1, 0x12B62C, 3, OUT); still = free_total()
check(after - before >= 2 * 4608, f"menu icons freed at recording start (+{after - before} B)")
check(still == after, "live-view / OSD icons (type 3) stay cached: no new allocation")
s.call(syms["asset_t"] | 1, 0x544C0002, 1, OUT)
b2 = free_total()
s.stub(0x1274c, lambda uc: 0)
s.call(syms["hk_menu_exit"] | 1, 0, 0, 0, 0)
check(free_total() - b2 >= 4608, "leaving the menus gives the menu icons back too")

# Firmware log to the SD card (features/sdlog.c): lines copied, written out after a recording event
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2
lv = Live(path); s, syms, u = lv.s, lv.syms, lv.u
s.call(syms["sdlog_tick"] | 1)                            # first key-task tick: the ring is made
ops, written = [], bytearray()
def cstr(a): return bytes(u.mem_read(a, 64)).split(b"\0")[0].decode()
s.stub(0x5a750, lambda uc: (ops.append(("open", cstr(uc.reg_read(UC_ARM_REG_R0)), uc.reg_read(UC_ARM_REG_R1))), 3)[1])
s.stub(0x5a6cc, lambda uc: (ops.append(("lseek", uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R2))), 0)[1])
def wr(uc):
    n = uc.reg_read(UC_ARM_REG_R2); written.extend(bytes(u.mem_read(uc.reg_read(UC_ARM_REG_R1), n))); ops.append(("write", n)); return n
s.stub(0x5a9e8, wr)
s.stub(0x5a1ac, lambda uc: (ops.append(("close", uc.reg_read(UC_ARM_REG_R0))), 0)[1])
BUF, FMT = 0x1f00000, 0x1f00200
u.mem_write(FMT, b"Video Record Fail\r\n\0")
n = s.call(syms["hk_logline"] | 1, BUF, 0x200, FMT, 0)
check(n == 19 and cstr(BUF) == "Video Record Fail\r\n", f"the firmware's line is formatted as before ({n}, {cstr(BUF)!r})")
s.call(syms["sdlog_tick"] | 1)
check(ops == [], "nothing written without a recording event")
s.call(syms["rec_note"] | 1, 7)
lv.u.mem_write(0x16a3a8, b"\1")                         # still recording: wait
s.call(syms["sdlog_tick"] | 1)
check(ops == [], "not while recording")
lv.u.mem_write(0x16a3a8, b"\0")
s.call(syms["sdlog_tick"] | 1)
txt = written.decode(errors="replace")
check([o[0] for o in ops] == ["open", "lseek", "write", "close"] and ops[0][1:] == ("C:\\RECLOG.TXT", 0x402) and ops[1][2] == 2,
      f"after the recording: C:\\RECLOG.TXT opened to append, written, closed ({ops})")
check("power on (custom firmware" in txt and "] Video Record Fail\n" in txt and "\r" not in txt, f"the text: header, timestamped line ({txt!r})")
ops.clear(); written.clear()
s.call(syms["sdlog_flush"] | 1)
check(ops == [], "nothing new: no write")
# mic ADC settle (0x2C55C): a 200 ms sleep, not the 0x30E64 busy-wait (5.6 s on the device)
from unicorn.arm_const import UC_ARM_REG_R0 as R0, UC_ARM_REG_R2 as R2
lv = Live(path); s, syms = lv.s, lv.syms
slept, busy = [], []
s.stub(0x48290, lambda uc: (slept.append(uc.reg_read(R0)), 0)[1])
s.stub(0x30e64, lambda uc: (busy.append(1), 0)[1])
for arg in (0, 1):
    s.call(0x2c55d, arg)
check(slept == [200, 200] and not busy, f"the real 0x2C55C (both paths) sleeps 200 ms, no busy-wait ({slept}, {len(busy)})")
waits = []
s.stub(0x4752c, lambda uc: (waits.append(uc.reg_read(R2)), 1)[1])
s.call(syms["hk_aud_ackwait"] | 1, 0, 0, 5000, 0)
check(waits == [15000], f"the wait for the audio start's reply: 15 s ({waits})")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
