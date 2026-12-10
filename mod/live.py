"""live.py - run the firmware's real live-view display path (0x81BC) in the emulator, with a
fake camera image, so overlays / status icons / the mod menu can be seen and tested on the PC.

    lv = Live("out/FW_full.bin")
    lv.cfg(CFG_GRID, 1); lv.icons(4, 5, 16); lv.key(4, 40)    # battery, photo, SD; hold UP
    lv.png(lv.show(), "live.png")
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from screens import boot  # noqa: E402
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1  # noqa: E402
from PIL import Image  # noqa: E402

W, H = 1024, 600
KTAB = 0x16a38c


def bl_target(code, at):
    h1, h2 = struct.unpack_from('<HH', code, at)
    s = (h1 >> 10) & 1; j1 = (h2 >> 13) & 1; j2 = (h2 >> 11) & 1
    off = (s << 24) | ((1 ^ (j1 ^ s)) << 23) | ((1 ^ (j2 ^ s)) << 22) | ((h1 & 0x3FF) << 12) | ((h2 & 0x7FF) << 1)
    if s: off -= 1 << 25
    return at + 4 + off


def camera_image(kind="gradient"):
    """A stand-in for the camera picture: soft gradient, or a 'PCB' (green board, pads, traces)."""
    im = Image.new("RGB", (W, H))
    px = im.load()
    for y in range(H):
        for x in range(W):
            if kind == "pcb":
                g = 70 + (x * 7 + y * 3) % 23
                c = (20, g, 40)
                if (x // 60 + y // 60) % 5 == 0 and 10 < x % 60 < 50 and 15 < y % 60 < 45:
                    c = (200, 170, 90)                       # pads
                if abs((x - 2 * y) % 140) < 4:
                    c = (40, 120, 60)                        # traces
            else:
                c = (40 + x * 150 // W, 60 + y * 120 // H, 90)
            px[x, y] = c
    raw = bytearray()
    for r, g, b in im.getdata():
        raw += struct.pack('<H', (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3))
    return bytes(raw)


class Live:
    def __init__(self, path, camera="pcb"):
        self.s = s = boot(path)
        self.u = u = s.u
        code = bytes(u.mem_read(0, 0xBA4A4))
        self.hk_keymode = bl_target(code, 0xfb72) | 1
        self.sent, self.queued = [], []
        s.stub(0x6cf8, lambda uc: self.queued.append(uc.reg_read(UC_ARM_REG_R1)) or 0)
        s.stub(0x1d8, lambda uc: self.sent.append(uc.reg_read(UC_ARM_REG_R1)) or 0)
        self.img = camera_image(camera)
        self.fr = s.alloc(W * H * 2, self.img)
        u.mem_write(0x169d48, b"\x01")
        u.mem_write(0x169dd8, struct.pack('<5I', self.fr, 0, 0, 0, 0))
        self.state(0x100)
        s.call(self.hk_keymode, 1)
        self.keys = [struct.unpack('<I', bytes(u.mem_read(KTAB + 0x30 + 12 * i, 4)))[0] for i in range(7)]
        syms = path + ".syms"
        self.syms = {l.split()[1]: int(l.split()[0], 16) for l in open(syms)} if os.path.exists(syms) else {}

    def state(self, st):
        self.u.mem_write(0x1941c0, struct.pack('<H', st))

    def cfg(self, slot, value):
        self.s.call(self.syms["cfg_set"] | 1, slot, value)

    def icons(self, *slots):
        """Make these stock OSD slots visible (4 battery full, 5 photo, 6 video, 10 record, 16 SD...)."""
        bits = [0, 0, 0]
        for i in slots: bits[i >> 5] |= 1 << (i & 31)
        self.u.mem_write(0x169d48 + 0x18, struct.pack('<3I', *bits))
        self.u.mem_write(0x169d48 + 0x82, b"\xff" if slots else b"\x00")

    def recording(self, h, m, sec):
        """Show the recording timer (h:m:s) like during a recording."""
        self.u.mem_write(0x169d48 + 0x118, struct.pack("<I", 1))
        self.u.mem_write(0x169d48 + 0xc, bytes([h, m, sec, 0]))

    def stamp(self, mode=1, fmt=0):
        """Date stamp mode (1 date + time, 2 time) and date format (0 Y/M/D, 1 D/M/Y, 2 M/D/Y)."""
        self.u.mem_write(0x169d48 + 0x11c, struct.pack('<I', mode))
        self.u.mem_write(0x193b6c + 0x35, bytes([fmt]))

    def badges(self, *makers):
        """Run the firmware's text badge makers (0x1E125 video resolution, 0x18029 photo
        resolution, 0x181C1 photo count) and register them like the display task does."""
        n = len(self.s.posted)
        for fn in makers:
            self.s.call(fn | 1, 0, max_insn=50_000_000)
        for a, rec in self.s.posted[n:]:
            if a == 0x53000000:
                self.s.call(0x6b35, rec)

    def message(self, sid, color=0xFFFF):
        """Show a stock message box (0x13064: string id, colour) like the display task does."""
        n = len(self.s.posted)
        self.s.call(0x13065, sid, color, max_insn=50_000_000)
        for a, rec in self.s.posted[n:]:
            if a == 0x50000000:
                self.s.call(0x6b05, rec)

    def key(self, i, dur=3):
        """Press key i (dur < 40) or hold it (dur = 40), through the wrapped firmware handler."""
        n = len(self.sent)
        p = KTAB + 0x3a + 12 * i
        self.u.mem_write(p, struct.pack('<H', dur))
        self.s.call(self.keys[i], p)
        return self.sent[n:]

    def show(self, frames=1):
        for _ in range(frames):
            self.u.mem_write(self.fr, self.img)
            self.s.call(0x81bd, self.fr, 2, max_insn=300_000_000)
        return bytes(self.u.mem_read(self.fr, W * H * 2))

    @staticmethod
    def image(b):
        im = Image.new('RGB', (W, H))
        im.putdata([(((v >> 11) & 31) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3)
                    for v in struct.unpack('<%dH' % (W * H), b)])
        return im
