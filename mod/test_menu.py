#!/usr/bin/env python3
"""test_menu.py - our menu engine (menu.c), driven key by key with the real firmware (menusim).

    python mod/test_menu.py build_full.bin [--ref other_full.bin]

Checks the tab order, our Tools items (open, move, apply, cancel), that stock items still apply
through the firmware, that MODE on the last tab leaves the menu, and our defaults.
With --ref, also runs key sequences on both images and requires identical frames on the stock
tabs (use a build of the previous version, or one with MENU_TOOLS 0 for a full comparison)."""
import hashlib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from menusim import MenuSim  # noqa: E402

ok = True


def check(c, msg):
    global ok
    print(("ok   " if c else "FAIL ") + msg)
    ok &= bool(c)


def cfg(m, slot):
    syms = {l.split()[1]: int(l.split()[0], 16) for l in open(m.path + ".syms")}
    return m.s.call(syms["cfg_get"] | 1, slot)


def title_of(m):
    """which tab chip is active: x of the accent chip in the header row"""
    fr = bytes(m.u.mem_read(m.frame, 1024 * 600 * 2))
    y = 150
    xs = [x for x in range(150, 600) if struct.unpack_from('<H', fr, (y * 1024 + x) * 2)[0] == 0x5E5F]
    return min(xs) if xs else -1


def main(path, ref=None):
    MenuSim.path = path
    # tabs: video -> Tools -> Setup -> leave
    m = MenuSim(path, 0x100)
    m.path = path
    xs = [title_of(m)]
    m.key("MODE"); xs.append(title_of(m))
    m.key("MODE"); xs.append(title_of(m))
    check(len(set(xs)) == 3 and xs == sorted(xs), f"3 tabs, chip moves right {xs}")
    m.key("MODE")
    check(m.exited and m.state()[2] == 0x100, "MODE on the last tab leaves to the video state")

    # Tools: grid (row 1): OK opens, DOWN moves, OK applies; MODE cancels
    m = MenuSim(path, 0x100); m.path = path
    g0 = cfg(m, 1)
    m.key("DOWN"); m.key("MODE"); m.key("DOWN"); m.key("OK"); m.key("DOWN"); m.key("OK")
    check(cfg(m, 1) == (g0 + 1) % 3, f"Tools > Grid applied ({g0} -> {cfg(m, 1)})")
    m.key("OK"); m.key("DOWN"); m.key("MODE")
    check(cfg(m, 1) == (g0 + 1) % 3, "MODE closes the options without changing")
    m.key("DOWN"); m.key("UP")
    check(m.state()[1] == 0xFF and not m.exited, "back on the page")

    # Tools > Calibrate scale (row 6) > 5 mm: an action, then the menu closes with one MODE message
    m = MenuSim(path, 0x100); m.path = path
    from unicorn.arm_const import UC_ARM_REG_R1
    msgs = []
    m.s.stub(0x1d8, lambda uc: msgs.append(uc.reg_read(UC_ARM_REG_R1)) or 0)
    m.key("DOWN"); m.key("MODE")
    for _ in range(6): m.key("DOWN")
    m.key("OK"); m.key("DOWN"); m.key("DOWN"); m.key("OK")
    check(cfg(m, 7) == 2, f"Calibrate scale: 5 mm chosen (slot {cfg(m, 7)})")
    check(msgs == [0x7008], f"one MODE message posted to close the menu ({[hex(x) for x in msgs]})")
    m.key("MODE")                                  # that message, handled by the menu loop
    check(m.exited and m.state()[2] == 0x100, "the menu closes from the Tools tab, back to video")

    # firmware settings run by our code: exposure previews live, MODE puts it back, OK keeps it
    m = MenuSim(path, 0x100); m.path = path
    ev = lambda: m.u.mem_read(0x193b6c + 0x15, 1)[0]
    live = []
    from unicorn.arm_const import UC_ARM_REG_R0 as R0
    m.s.stub(0x368f0, lambda uc: live.append(uc.reg_read(R0)) or 0)
    e0 = ev()
    m.key("DOWN"); m.key("DOWN"); m.key("OK"); m.key("DOWN")
    check(ev() == (e0 + 1) % 13 and live[-1:] == [(e0 + 1) % 13], f"Exposure: moving previews live ({e0} -> {ev()}, sensor {live})")
    m.key("MODE")
    check(ev() == e0 and live[-1] == e0, "MODE restores the exposure")
    m.key("OK"); m.key("DOWN"); m.key("DOWN"); m.key("OK")
    check(ev() == (e0 + 2) % 13, f"OK keeps the new exposure ({ev()})")
    fr = bytes(m.u.mem_read(m.frame, 1024 * 600 * 2))
    # Setup > Light frequency (row 4) applies to the sensor through 0x3D451
    m = MenuSim(path, 0x100); m.path = path
    lf = []
    m.s.stub(0x3d450, lambda uc: lf.append(uc.reg_read(R0)) or 0)
    f0 = m.u.mem_read(0x193b6c + 0x22, 1)[0]
    m.key("DOWN"); m.key("MODE"); m.key("MODE")
    for _ in range(4): m.key("DOWN")
    m.key("OK"); m.key("DOWN"); m.key("OK")
    f1 = m.u.mem_read(0x193b6c + 0x22, 1)[0]
    check(f1 == 1 - f0 and lf == [f1], f"Light frequency applied to the sensor ({f0} -> {f1}, {lf})")
    # White balance (Video row 2): previews through 0x36AF1, stored in config 0x3E
    m = MenuSim(path, 0x100); m.path = path
    wb = []
    m.s.stub(0x36af0, lambda uc: wb.append(uc.reg_read(R0)) or 0)
    m.key("DOWN"); m.key("DOWN"); m.key("DOWN"); m.key("OK")
    for _ in range(3): m.key("DOWN")
    m.key("OK")
    w = m.u.mem_read(0x193b6c + 0x3e, 1)[0]
    check(w == 3 and wb[-1] == 3, f"White balance: Tungsten applied live and stored (0x3E = {w}, AWB calls {wb})")
    syms = {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}
    m.s.call(syms["hk_video_wb"] | 1, 1)
    check(wb[-1] == 3, "video mode start applies the chosen white balance (stock forced auto)")
    m.png("/tmp/wb_card.png", (300, 120, 760, 440))

    # Photo size: honest labels in our option card
    m = MenuSim(path, 0x101); m.path = path
    m.key("OK")
    m.png("/tmp/photo_res.png", (380, 130, 720, 420))

    # while DOWN is held (repeat state as the key task sets it): long lists jump after 2.5 s and
    # stop at the end instead of wrapping around
    m = MenuSim(path, 0x101); m.path = path
    sy = {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}
    m.key("DOWN"); m.key("OK")                                  # Resolution list (9 values)
    res = lambda: m.u.mem_read(0x193b6c + 0x0f, 1)[0]
    r0 = res()
    t = struct.unpack('<I', bytes(m.u.mem_read(0x18aa14 + 0x30, 4)))[0]
    m.u.mem_write(sy["rep_key"], struct.pack('<i', 4)); m.u.mem_write(sy["rep_fired"], struct.pack('<i', 1))
    m.u.mem_write(sy["rep_t0"], struct.pack('<I', (t - 3000) & 0xffffffff))
    m.key("DOWN"); m.key("DOWN"); m.key("DOWN"); m.key("DOWN")
    m.u.mem_write(sy["rep_key"], struct.pack('<i', -1)); m.u.mem_write(sy["rep_fired"], struct.pack('<i', 0))
    m.key("OK")
    check(res() == 8, f"held DOWN: jumps 3 at a time, stops on the last value ({r0} -> {res()})")

    # stock item through our page: Video > Date stamp (row 2) -> second option
    m = MenuSim(path, 0x100); m.path = path
    before = m.u.mem_read(0x193b6c, 0x60)
    m.key("DOWN"); m.key("DOWN"); m.key("DOWN"); m.key("OK"); m.key("DOWN"); m.key("OK")
    after = m.u.mem_read(0x193b6c, 0x60)
    diff = [hex(i) for i in range(0x60) if before[i] != after[i]]
    check(diff != [], f"stock Date stamp applied by the firmware (config bytes {diff})")

    # our defaults on "Default setting" / first boot: firmware reset + our values, our block zeroed
    syms = {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}
    m = MenuSim(path, 0x100)
    m.u.mem_write(0x193b6c + 0x180, b"MODC" + bytes(12))
    m.s.call(syms["hk_defaults"] | 1, max_insn=200_000_000)
    c = bytes(m.u.mem_read(0x193b6c, 0x200))
    check((c[0x22], c[0x12], c[0x34], c[0x0b], c[0x44]) == (1, 0, 0, 0, 1),
          f"our defaults applied (60 Hz {c[0x22]}, date stamps {c[0x12]}/{c[0x34]}, quality {c[0x0b]})")
    check(c[0x00] == 1 and c[0x0f] == 6, "firmware factory values still loaded (English, 2MHD photos)")
    check(c[0x180:0x184] != b"MODC" or not any(c[0x184:0x190]), "Tools settings back to their defaults")

    # safety net: a stray "open the menu" while leaving the menu (prev state 0x103) must still give
    # a working menu (stock: never ready -> every key and power off re-queued forever)
    m = MenuSim(path, 0x103)
    check(m.u.mem_read(0x194234, 1)[0] == 1, "menu opened from the menu is ready (keys work)")
    m.key("DOWN"); m.key("MODE"); m.key("MODE"); m.key("MODE")
    check(m.exited and m.state()[2] == 0x100, f"and leaves to the live view (state {m.state()[2]:#x})")

    if ref:
        seqs = {
            'video': (0x100, ['DOWN', 'DOWN', 'DOWN', 'DOWN', 'UP', 'OK', 'DOWN', 'OK', 'DOWN', 'UP', 'OK', 'MODE']),
            'photo': (0x101, ['DOWN'] * 9 + ['UP', 'UP', 'OK', 'DOWN', 'DOWN', 'OK']),
            'playback': (0x102, ['DOWN', 'OK', 'DOWN', 'OK', 'DOWN', 'OK', 'DOWN', 'DOWN', 'OK', 'MODE']),
        }
        for name, (prev, keys) in seqs.items():
            a, b = MenuSim(ref, prev), MenuSim(path, prev)
            same = True
            for k in keys:
                a.key(k); b.key(k)
                h = [hashlib.md5(bytes(x.u.mem_read(x.frame, 1024 * 600 * 2))).hexdigest() for x in (a, b)]
                if h[0] != h[1]:
                    same = False
                    break
            check(same, f"{name}: same frames as {os.path.basename(ref)}")
    print("ALL OK" if ok else "FAILED")
    return ok


if __name__ == "__main__":
    ref = sys.argv[sys.argv.index("--ref") + 1] if "--ref" in sys.argv else None
    sys.exit(0 if main(sys.argv[1], ref) else 1)
