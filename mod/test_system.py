"""Emulator tests of the SDK system hooks on a built image.

   python mod/test_system.py FW_full.bin out.png

1. frame hook: the real firmware display function 0x81BC shows a fake camera frame in the video
   state; our hook (called by its `bl` at 0x8278) must draw the overlays and still queue the frame.
2. key hook: the real key-table setup (via our hk_keymode) must leave every handler wrapped, and a
   wrapped key must still run the original firmware handler (its message is captured) and reach
   the features.
3. settings: cfg_set writes our block at 0x193B6C+0x180 and marks the config dirty.
Fails (exit 1) on any emulation error or failed check."""
import sys, struct, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from screens import boot
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2
from PIL import Image

KTAB = 0x16a38c


def bl_target(code, at):
    h1, h2 = struct.unpack_from('<HH', code, at)
    s = (h1 >> 10) & 1; j1 = (h2 >> 13) & 1; j2 = (h2 >> 11) & 1
    off = (s << 24) | ((1 ^ (j1 ^ s)) << 23) | ((1 ^ (j2 ^ s)) << 22) | ((h1 & 0x3FF) << 12) | ((h2 & 0x7FF) << 1)
    if s: off -= 1 << 25
    return at + 4 + off


def main(path, out):
    s = boot(path)
    u = s.u
    code = bytes(u.mem_read(0, 0xBA4A4))
    ok = True
    def check(c, msg):
        nonlocal ok
        print(("ok   " if c else "FAIL ") + msg)
        ok &= bool(c)

    hk_present = bl_target(code, 0x8278) | 1
    hk_keymode = bl_target(code, 0xfb72) | 1
    check(0xB4B50 <= hk_present < 0xBA4A0 and 0xB4B50 <= hk_keymode < 0xBA4A0, "hooks point into the cave")

    queued = []
    def qpush(uc):
        queued.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))
        return 0
    s.stub(0x6cf8, qpush)
    sent = []
    s.stub(0x1d8, lambda uc: sent.append(uc.reg_read(UC_ARM_REG_R1)) or 0)   # msg to the state task

    # fake camera frame: soft gradient
    W, H = 1024, 600
    img = bytearray()
    for y in range(H):
        row = bytearray()
        for x in range(W):
            r, g, b = 40 + x * 150 // W, 60 + y * 120 // H, 90
            v = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
            row += struct.pack('<H', v)
        img += row
    fr = s.alloc(W * H * 2, bytes(img))
    # display state: LCD mode, our frame is one of the display frames (no copy needed)
    u.mem_write(0x169d48, b"\x01")
    u.mem_write(0x169dd8, struct.pack('<5I', fr, 0, 0, 0, 0))
    u.mem_write(0x1941c0, struct.pack('<H', 0x100))

    s.call(0x81bd, fr, 2, max_insn=300_000_000)          # real firmware: show frame type 2
    check(queued and queued[-1] == (0x169e28, fr), "0x81BC queued the frame through our hook")
    shot1 = bytes(u.mem_read(fr, W * H * 2))
    cx = struct.unpack_from('<H', shot1, (300 * W + 512 + 40) * 2)[0]
    check(cx > 0xE000, f"crosshair arm drawn (pixel {cx:#06x})")

    # keys: set up the table through the hook, check it is wrapped
    s.call(hk_keymode, 1)
    ents = [struct.unpack('<2I', bytes(u.mem_read(KTAB + 0x30 + 12 * i, 8))) for i in range(7)]
    wrapped = [e for e in ents if 0xB4B50 <= e[0] < 0xBA4A0]
    check(len(wrapped) == sum(1 for e in ents if e[0]), f"all {len(wrapped)} key handlers wrapped")
    s.call(hk_keymode, 1)                                  # again: must not wrap twice
    ents2 = [struct.unpack('<2I', bytes(u.mem_read(KTAB + 0x30 + 12 * i, 8))) for i in range(7)]
    check(ents2 == ents, "re-wrapping is idempotent")
    # press key 4 (DOWN) in the photo state (its stock handler sends 0x702C then 0x7002);
    # zoom (which takes short UP/DOWN in the live view) off for this
    _cs = [int(l.split()[0], 16) | 1 for l in open(path + ".syms") if l.split()[1] == "cfg_set"]
    if _cs: s.call(_cs[0], 11, 1)
    u.mem_write(0x1941c0, struct.pack('<H', 0x101))
    p = KTAB + 0x3a + 12 * 4
    u.mem_write(p, struct.pack('<H', 3))
    s.call(ents[4][0], p)
    check(0x702c in sent, f"original key handler ran (messages {[hex(m) for m in sent]})")

    # next frame
    u.mem_write(fr, bytes(img))
    s.call(0x81bd, fr, 2, max_insn=300_000_000)
    shot2 = bytes(u.mem_read(fr, W * H * 2))

    # settings
    cfg_set = None
    # find cfg_set through the ELF-free route: the menu does not use it, so call by scanning the map
    mp = path + ".syms"
    if os.path.exists(mp):
        for line in open(mp):
            v, name = line.split()
            if name == "cfg_set":
                cfg_set = int(v, 16) | 1
    if cfg_set:
        s.call(cfg_set, 0, 1)
        blk = bytes(u.mem_read(0x193b6c + 0x180, 9))
        check(blk[:4] == b"MODC" and blk[8] == 1 and u.mem_read(0x193b6c + 0x44, 1)[0] == 1, "cfg_set stored + dirty")
        u.mem_write(fr, bytes(img))
        s.call(0x81bd, fr, 2, max_insn=300_000_000)
        cx = struct.unpack_from('<H', bytes(u.mem_read(fr, W * H * 2)), (300 * W + 512 + 40) * 2)[0]
        check(cx < 0xE000, "crosshair off after cfg_set(0, 1)")
    else:
        print("skip settings (no .syms file)")

    # keys through the wrapped handlers, exactly like the key scanner calls them
    def key(i, dur):
        n = len(sent)
        pp = KTAB + 0x3a + 12 * i
        u.mem_write(pp, struct.pack('<H', dur))
        s.call(ents[i][0], pp)
        return sent[n:]
    def show():
        u.mem_write(fr, bytes(img))
        s.call(0x81bd, fr, 2, max_insn=300_000_000)
        return bytes(u.mem_read(fr, W * H * 2))
    u.mem_write(0x1941c0, struct.pack('<H', 0x100))
    if cfg_set: s.call(cfg_set, 0, 0)
    TICK = 0x18aa14 + 0x30
    def tick(dt):
        t = struct.unpack('<I', bytes(u.mem_read(TICK, 4)))[0]
        u.mem_write(TICK, struct.pack('<I', (t + dt) & 0xffffffff))
    m = key(5, 40)
    check(0x7008 not in m, f"hold UP is the firmware's again, no menu shortcut ({[hex(x) for x in m]})")
    m = key(4, 3)
    check(0x702c in m, "other keys reach the firmware")
    s.call(cfg_set, 11, 0)
    m = key(4, 3)
    check(0x702c in m, "zoom on, no preview job seen yet: short DOWN in the live view does what it always did")

    # live-view status icons: battery, photo mode, SD, record dot visible; hi-res from the pack
    bits = (1 << 4) | (1 << 5) | (1 << 16) | (1 << 10)
    u.mem_write(0x169d48 + 0x18, struct.pack('<3I', bits, 0, 0))
    u.mem_write(0x169d48 + 0x82, b"\xff")
    shot5 = show()
    def dark_or_white(x, y):
        v = struct.unpack_from('<H', shot5, (y * W + x) * 2)[0]
        return v
    # battery slot 4 at (974,553) 32 px -> 48 px at x = 1024-(1024-974-32)*1.5-48 = 949, y = 600-(600-553-32)*1.5-48 = 529
    bat = sum(1 for y in range(529, 577) for x in range(949, 997)
              if struct.unpack_from('<H', shot5, (y * W + x) * 2)[0] in (0xF79E,) or
                 struct.unpack_from('<H', shot5, (y * W + x) * 2)[0] < 0x1000)
    check(bat > 150, f"hi-res battery icon drawn ({bat} icon px)")
    u.mem_write(0x169d48 + 0x82, b"\x00")

    # freeze: real copy path (camera buffer -> display frame from the pool); DMA copy stubbed
    def dma(uc):
        src, dst, n = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        uc.mem_write(dst, bytes(uc.mem_read(src, n)))
        return 0
    s.stub(0x2b348, dma)
    u.mem_write(0x169dd8, struct.pack('<5I', 0, 0, 0, 0, 0))     # camera buffer is not a display frame
    cam = fr                                                      # reuse: now just a camera buffer
    pool0 = [b for b in struct.unpack('<4I', bytes(u.mem_read(0x169DEC, 16))) if b]
    def cam_show(fill):
        frames = (pool0 + [q[1] for q in queued[-4:]])[-4:]       # the display task gives frames back
        u.mem_write(0x169DEC, struct.pack('<5I', *(list(dict.fromkeys(frames)) + [0] * 5)[:5]))
        u.mem_write(cam, struct.pack('<H', fill) * (W * H))
        n = len(queued)
        s.call(0x81bd, cam, 2, max_insn=300_000_000)
        f = queued[-1][1]
        return struct.unpack_from('<H', bytes(u.mem_read(f + (100 * W + 300) * 2, 2)))[0]
    u.mem_write(0x169d48 + 0x82, b"\x00")
    check(cam_show(0x1234) == 0x1234, "camera frame copied to the display frame")
    tick(2000)
    m = key(4, 40)
    check(m == [], "hold DOWN swallowed (freeze)")
    a = cam_show(0x1111); b = cam_show(0x2222)
    check(a == 0x1111 and b == 0x1111, f"frozen picture kept ({a:#x}, {b:#x})")
    tick(800); key(4, 40)
    a = cam_show(0x4444)
    check(a == 0x1111, "DOWN still held (repeat): stays frozen, no toggle")
    tick(2000); key(4, 40)                                       # released, held again later
    c = cam_show(0x3333)
    check(c == 0x3333, f"unfrozen ({c:#x})")

    # scale: calibration from the menu action, then the bar, then measuring
    syms = {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}
    u.mem_write(0x169dd8, struct.pack('<5I', fr, 0, 0, 0, 0))
    u.mem_write(0x1941c0, struct.pack('<H', 0x100))
    def pxl(b, x, y): return struct.unpack_from('<H', b, (y * W + x) * 2)[0]
    def accent(v): return (v >> 11) < 16 and ((v >> 5) & 63) > 40 and (v & 31) > 25
    s.call(syms["scale_calibrate"] | 1, 2)                       # 5 mm
    cal1 = show()
    check(accent(pxl(cal1, 412, 300)) and accent(pxl(cal1, 612, 300)), "calibration lines 200 px apart")
    tick(2000); m = key(5, 3)
    check(m == [], "UP moves the line, swallowed")
    for _ in range(6): tick(100); key(5, 3)                      # pressed quickly: faster
    tick(2000)
    cal2 = show()
    xs = [x for x in range(520, 1000) if accent(pxl(cal2, x, 300))]
    gap = (xs[0] - 512) * 2 if xs else 0
    check(gap > 260, f"fast presses accelerate (gap now ~{gap} px)")
    m = key(3, 3)
    check(m == [], "OK saves the calibration (swallowed)")
    blk = bytes(u.mem_read(0x193b6c + 0x180 + 8, 10))
    p16 = blk[8] | blk[9] << 8
    check(abs(p16 * 5 / 16 - gap) <= 2, f"saved {p16 / 16:.1f} px/mm for {gap} px over 5 mm")
    m = key(3, 3)
    check(m != [], "after saving, OK is the firmware's again")
    s.call(cfg_set, 6, 0)
    bar = show()
    check(pxl(bar, 512, 574) > 0xE000, "scale bar drawn at the bottom centre")
    s.call(cfg_set, 6, 2)
    meas1 = show(); tick(2000); key(4, 3); meas2 = show()
    l1 = [x for x in range(600, 1000) if pxl(meas1, x, 300) > 0xE000]
    l2 = [x for x in range(600, 1000) if pxl(meas2, x, 300) > 0xE000]
    check(l1 and l2 and l2[0] < l1[0], f"measure: DOWN brings the calipers closer ({l1[:1]} -> {l2[:1]})")
    m = key(4, 40)
    check(m == [], "measure: hold DOWN still freezes")
    m = key(4, 40)                                  # unfreeze again
    m = key(5, 40)
    check(m == [], "measure: a held UP is ignored (key map row)")
    tick(2000); key(4, 40); tick(2000)
    s.call(syms["scale_calibrate"] | 1, 0)
    show(); m = key(2, 3)
    check(m == [], "MODE cancels a calibration (swallowed, menu not opened)")
    cancelled = show()
    check(not accent(pxl(cancelled, 512 - 1, 150)), "calibration lines gone after cancel")
    s.call(cfg_set, 6, 1)
    def png2(b):
        im = Image.new('RGB', (W, H)); pp = im.load()
        for y in range(H):
            for x in range(W):
                v = struct.unpack_from('<H', b, (y * W + x) * 2)[0]
                pp[x, y] = ((v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)
        return im
    sh = Image.new("RGB", (W, H * 3 + 20), (255, 255, 255))
    for i, b in enumerate((cal2, bar, meas2)): sh.paste(png2(b), (0, i * (H + 10)))
    sh.save(os.path.splitext(out)[0] + "_scale.png")

    # idle (screen saver / auto off): held at 0 while recording or playing, on HDMI, frozen, calibrating
    seen = []
    s.stub(0xfbf0, lambda uc: seen.append(struct.unpack('<I', bytes(uc.mem_read(0x1936dc, 4)))[0]) or 0)
    def idle(rec=0, disp=1):
        u.mem_write(0x1936dc, struct.pack('<I', 5000))
        u.mem_write(0x16a3a8, bytes([rec])); u.mem_write(0x169d48, bytes([disp]))
        s.call(syms["hk_idle"] | 1)
        return seen[-1]
    tick(5000)
    check(idle() == 5000, "idle time counts when nothing is going on")
    check(idle(rec=1) == 0, "recording / playing a video: idle time held (no screen saver, no auto off)")
    check(idle(disp=3) == 0, "on HDMI: idle time held")
    s.call(syms["sys_keep_awake"] | 1)
    check(idle() == 0, "a feature asked to stay awake (frozen picture, calibration)")
    tick(2500)
    check(idle() == 5000, "2 s later without a new request: counting again")
    why = lambda: u.mem_read(syms["dbg_idle_why"], 1)[0]
    idle(rec=1); w1 = why(); idle(disp=3); w2 = why()
    check((w1, w2) == (1, 2), f"the readout names the rule that held it (recording {w1}, HDMI {w2})")
    u.mem_write(0x1936dc, struct.pack('<I', 5000)); u.mem_write(0x16a426, b"\0\0"); u.mem_write(0x16a52c, b"\1")
    s.call(syms["idle_activity"] | 1, 1)
    check(struct.unpack('<I', bytes(u.mem_read(0x1936dc, 4)))[0] == 0 and u.mem_read(0x16a426, 1)[0] == 3,
          "activity (motion), screen dark: idle time 0, the idle task asked to wake the screen")
    u.mem_write(0x1936dc, struct.pack('<I', 5000)); u.mem_write(0x16a426, b"\1\0"); u.mem_write(0x16a52c, b"\0")
    s.call(syms["idle_activity"] | 1, 1)
    check(struct.unpack('<I', bytes(u.mem_read(0x1936dc, 4)))[0] == 0 and u.mem_read(0x16a426, 1)[0] == 1,
          "activity (motion), screen on: idle time 0, the key task's press state left alone (a press was lost)")
    u.mem_write(0x169d48, b"\x01"); u.mem_write(0x16a3a8, b"\x00")

    # hold UP in a menu: fast repeat through the stock handler, no extra step on release
    tbl = struct.unpack('<8I', bytes(u.mem_read(0xa2984, 32)))
    s.stub(0xf7e8, lambda uc: 0)                       # the stock scan itself: not needed here
    u.mem_write(0x1941c0, struct.pack('<H', 0x103))
    def scan(adc, dt):
        tick(dt)
        u.mem_write(0x1936ea, struct.pack('<H', adc))           # the scanner's held-key value
        u.mem_write(KTAB, struct.pack('<H', 0x9000))             # ADC now on the battery channel
        n = len(sent)
        s.call(syms["hk_keyscan"] | 1)
        if len(sent) > n: s.call(syms["sys_menu_moved"] | 1)      # the menu handles the step
        return sent[n:]
    up_adc = tbl[1 + 5]                                # table: [count?, key0..key6] -> nearest value
    got = scan(up_adc, 20)
    for _ in range(14): got += scan(up_adc, 20)        # 300 ms held
    check(0x7004 not in got, f"held UP < 0.4 s: no repeat yet ({[hex(x) for x in got]})")
    got = []
    for _ in range(50): got += scan(up_adc, 20)        # 0.3 -> 1.3 s
    n1 = got.count(0x7004)
    got = []
    for _ in range(60): got += scan(up_adc, 20)        # 1.3 -> 2.5 s
    got = []
    for _ in range(50): got += scan(up_adc, 20)        # 2.5 -> 3.5 s
    n3 = got.count(0x7004)
    check(5 <= n1 <= 8 and n3 >= 20, f"held UP in a menu: repeats, faster after 2.5 s ({n1} then {n3} steps/s)")
    s.call(syms["sys_menu_moved"] | 1)
    m = key(5, 12)                                     # the stock release event of that hold
    check(m == [], "release after a fast repeat: swallowed (no extra step)")
    scan(0, 200)
    m = key(5, 3)
    check(0x7004 in m, "next short UP press works normally")
    u.mem_write(0x1941c0, struct.pack('<H', 0x100))
    got = []
    for _ in range(60): got += scan(up_adc, 20)
    check(0x7004 not in got, "outside menus: no repeat (stock behaviour)")
    scan(0, 200)

    # IR remote: a key counts as activity; Play is OK in the menus, playback elsewhere
    calls = []
    s.stub(0x1035c, lambda uc: calls.append("ok") or 0)
    s.stub(0x103bc, lambda uc: calls.append("play") or 0)
    s.stub(0x266dc, lambda uc: 0)
    u.mem_write(0x1936dc, struct.pack('<I', 9000))
    s.call(syms["hk_remote_log"] | 1, 0, 6)
    check(struct.unpack('<I', bytes(u.mem_read(0x1936dc, 4)))[0] == 0, "IR remote key resets the screen saver / auto off time")
    u.mem_write(0x1941c0, struct.pack('<H', 0x103)); s.call(syms["hk_remote_play"] | 1, 1)
    u.mem_write(0x1941c0, struct.pack('<H', 0x100)); s.call(syms["hk_remote_play"] | 1, 1)
    check(calls == ["ok", "play"], f"IR remote Play: OK in the menus, playback in the live view ({calls})")

    # after an SD update the stock updater marks the settings invalid (0x55) and saves: ours keeps them
    saved = []
    s.stub(0x12874, lambda uc: saved.append(uc.mem_read(0x193b6c + 6, 1)[0]) or 0)
    u.mem_write(0x193b6c + 6, b"\x55")
    s.call(syms["hk_upgrade_save"] | 1, 0, 0, 0, 0)
    check(saved == [0xEE], f"settings saved as valid after an update (mark {saved})")

    # power off: once 0x14355 has started (its first call is hooked), no overlay on the logo
    s.stub(0x123a4, lambda uc: 0)
    u.mem_write(0x169dd8, struct.pack('<5I', fr, 0, 0, 0, 0))
    u.mem_write(0x1941c0, struct.pack('<H', 0x100))
    if cfg_set: s.call(cfg_set, 0, 0)
    before = show()
    s.stub(0x5a750, ret=0xffffffff)             # the SD log's file open (features/sdlog.c): no card here
    s.call(syms["hk_poweroff"] | 1, 0, 0, 0, 0)
    after = show()
    px = lambda b: struct.unpack_from('<H', b, (300 * W + 512 + 40) * 2)[0]
    check(px(before) > 0xE000 and px(after) < 0xE000, "no crosshair once power off started")

    # picture: frame 1 (crosshair) and frame 2 (HUD) side by side, halves
    def png(b):
        im = Image.new('RGB', (W, H))
        px = im.load()
        for y in range(H):
            for x in range(W):
                v = struct.unpack_from('<H', b, (y * W + x) * 2)[0]
                px[x, y] = ((v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)
        return im
    sheet = Image.new("RGB", (W, H * 3 + 20), (255, 255, 255))
    sheet.paste(png(shot1), (0, 0)); sheet.paste(png(shot2), (0, H + 10)); sheet.paste(png(shot5), (0, 2 * H + 20))
    sheet.save(out)
    errs = [l for l in s.log if 'rror' in l or 'fail' in l.lower()]
    print("firmware log:", [l.strip() for l in s.log][-8:])
    print("ALL OK" if ok else "FAILED")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
