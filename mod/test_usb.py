#!/usr/bin/env python3
"""test_usb.py - USB a second time without restarting (features/usbfix.c, features/idle.c):
the PC camera's bus-event handler never arms the watchdog on "suspend", the default handler is
back when the session ends, the USB screen never gets frame address 0, and starting the controller
on cable in never waits forever (the firmware's own PHY recovery first, then "start failed").

    python mod/test_usb.py out/FW_full.bin"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from live import Live  # noqa: E402
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ  # noqa: E402

fails = 0
def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok

path = sys.argv[1]
CB4 = 0x16e6b0 + 0x40
WDT = 0xd0000028

def fresh():
    lv = Live(path)
    u = lv.u
    wd = []
    try:
        u.mem_map(0xd0000000, 0x1000)
    except Exception:
        pass
    u.hook_add(UC_HOOK_MEM_WRITE, lambda uc, acc, a, sz, v, d: wd.append(v), begin=WDT, end=WDT + 3)
    lv.s.stub(0x266dc, lambda uc: 0)                    # printf
    return lv, u, lv.s, lv.syms, wd

# the stock handler: "suspend" (event 5) arms the watchdog for an immediate reset
lv, u, s, syms, wd = fresh()
s.call(0x41991, 5, 0, 0, 0)
check(0x8003 in wd, f"stock PC camera handler: suspend writes 0x8003 to the watchdog ({[hex(v) for v in wd]})")

# ours: the PC camera driver installs its handler through our hook
lv, u, s, syms, wd = fresh()
s.call(syms["hk_uvc_set_events"] | 1, 4, 0x41991, 0, 0)
cb = struct.unpack('<I', bytes(u.mem_read(CB4, 4)))[0]
check(cb not in (0, 0x41991) and (cb & ~1) == (syms["uvc_events"] & ~1), f"PC camera start: bus events go through our wrapper ({cb:#x})")
into = []
u.hook_add(UC_HOOK_CODE, lambda uc, a, sz, d: into.append(1), begin=0x41990, end=0x41990)
s.call(cb, 5, 0, 0, 0)
check(not wd and not into, "suspend: not passed on, the watchdog untouched")
s.call(cb, 6, 0, 0, 0)
check(len(into) == 1 and not wd, "resume (and every other event): passed to the camera's handler")
s.call(syms["hk_uvc_set_events"] | 1, 0, 0x40a65, 0, 0)
check(struct.unpack('<I', bytes(u.mem_read(0x16e6b0 + 0xc, 4)))[0] == 0x40a65, "other callbacks it installs: unchanged")

# the session ends (the live view takes over): default handler again, USB-session flag off
u.mem_write(0x16a698, b"\x01")
for a in (0x12464, 0x471bc, 0x1d8): s.stub(a, lambda uc: 0)
s.call(syms["hk_usb_end"] | 1, 0, 0, 0, 0)
cb = struct.unpack('<I', bytes(u.mem_read(CB4, 4)))[0]
check(cb == 0x3e545 and u.mem_read(0x16a698, 1)[0] == 0, f"session over: default bus-event handler (0x3E545) and USB-session flag off ({cb:#x})")

# the USB screen's frame: normal, and with the pool empty
lv, u, s, syms, wd = fresh()
pool = struct.unpack('<5I', bytes(u.mem_read(0x169dec, 20)))
f = s.call(syms["hk_usb_frame"] | 1, 0x169dec)
check(f == pool[0], f"free frame available: that one, at once ({f:#x})")
u.mem_write(0x169dec, b"\0" * 20)                      # every frame in use
slept = []
s.stub(0x48290, lambda uc: slept.append(1) or 0)
f = s.call(syms["hk_usb_frame"] | 1, 0x169dec, max_insn=200_000_000)
check(f == 0x1800000 == pool[0] and len(slept) >= 1000, f"pool empty: waits ~2 s, then a pool frame, never 0 ({f:#x}, {len(slept)} waits)")


# starting the controller on cable in (0x223DC): never waits forever
USBC = 0xd1100080
def start_case(finishes):
    """finishes: None = the reset never completes; False = only after the PHY recovery; True = at once"""
    lv, u, s, syms, wd = fresh()
    try:
        u.mem_map(0xd1100000, 0x1000)
    except Exception:
        pass
    ok = [finishes is True]
    started, steps = [], []
    s.stub(0x57d70, lambda uc: started.append(1) or 0x55)   # the firmware's start (past its own reset)
    s.stub(0xffec, lambda uc: steps.append("phy reset") or 0)
    s.stub(0x22b44, lambda uc: steps.append("phy on") or ok.__setitem__(0, finishes is not None) or 0)
    s.stub(0x46454, lambda uc: 0)                             # sleep
    def on_read(uc, acc, a, sz, v, d):                        # the hardware clears its reset bit
        cur = struct.unpack('<I', bytes(uc.mem_read(USBC, 4)))[0]
        if ok[0] and cur & 0x40000:
            uc.mem_write(USBC, struct.pack('<I', cur & ~0x40000))
    u.hook_add(UC_HOOK_MEM_READ, on_read, begin=USBC, end=USBC + 3)
    return s.call(syms["hk_usb_start"] | 1, max_insn=50_000_000), started, steps

r, started, steps = start_case(True)
check(r == 0x55 and started == [1] and steps == [], f"controller resets normally: the firmware's start runs at once ({r:#x})")
r, started, steps = start_case(False)
check(r == 0x55 and started == [1] and steps == ["phy reset", "phy on"], f"reset stuck (after a session): the firmware's own recovery, then it starts ({steps})")
r, started, steps = start_case(None)
check(r == 0xffffffff and not started and len(steps) == 6, f"reset never finishes: 3 recoveries, then 'start failed' (handled by the firmware), no endless wait ({r:#x})")

# after a session (hk_usb_end ran), the next start resets the PHY first, once
lv, u, s, syms, wd = fresh()
try:
    u.mem_map(0xd1100000, 0x1000)
except Exception:
    pass
steps = []
for a in (0x12464, 0x471bc, 0x1d8, 0x46454): s.stub(a, lambda uc: 0)
s.stub(0x57d70, lambda uc: steps.append("start") or 0x55)
s.stub(0xffec, lambda uc: steps.append("phy reset") or 0)
s.stub(0x22b44, lambda uc: steps.append("phy on") or 0)
def clear_reset(uc, acc, a, sz, v, d):
    cur = struct.unpack('<I', bytes(uc.mem_read(USBC, 4)))[0]
    if cur & 0x40000: uc.mem_write(USBC, struct.pack('<I', cur & ~0x40000))
u.hook_add(UC_HOOK_MEM_READ, clear_reset, begin=USBC, end=USBC + 3)
s.call(syms["hk_usb_start"] | 1)
check(steps == ["start"], f"first connection after power-on: as stock, no extra PHY reset ({steps})")
s.call(syms["hk_usb_end"] | 1, 0, 0, 0, 0)
steps.clear(); s.call(syms["hk_usb_start"] | 1)
check(steps == ["phy reset", "phy on", "start"], f"replug after a session: the firmware's PHY recovery first ({steps})")
steps.clear(); s.call(syms["hk_usb_start"] | 1)
check(steps == ["start"], f"...only once per session ({steps})")

# Tools > PC camera screen (features/pcview.c): the live picture stays on the screen
def pc_run(setting, mode=0):
    lv = Live(path); s, syms = lv.s, lv.syms
    posts = s.posted                                       # the emulator's own record of 0x8C88 posts
    del posts[:]
    s.stub(0x17c38, lambda uc: 0)
    s.stub(0x13518, lambda uc: 0)
    s.call(syms["cfg_set"] | 1, 27, setting)
    lv.u.mem_write(0x16a5b1, bytes([mode]))
    s.call(syms["hk_pc_mode"] | 1, 0, 0x107)
    started = [p for p in posts if p[0] == 0x65000000]
    n = len(posts)
    s.call(syms["hk_usb_end"] | 1, 0, 0, 0, 0)
    s.call(syms["hk_usb_end"] | 1, 0, 0, 0, 0)
    return started, [p for p in posts[n:] if p[0] == 0x65000000]
st, end = pc_run(1)
check(st == [(0x65000000, 0)], f"Live: PC camera mode starts the screen preview, in the live view's mode ({st})")
check(end == [(0x65000000, 6)], f"Live: stopped once when PC camera ends, before the next mode starts its own ({end})")
st, end = pc_run(1, mode=2)
check(st == [(0x65000000, 2)], f"the preview mode byte is followed ({st})")
st, end = pc_run(0)
check(st == [] and end == [], f"Off: stock behaviour, nothing posted ({st}, {end})")

print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
